module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include "RTTI.h"
#include <d3d9.h>
#include <wrl/client.h>

export module CharacterBlood;

namespace
{
    using Microsoft::WRL::ComPtr;
    SafetyHookInline primitiveHook, hardwareHook;
    uintptr_t characterVtable = 0, textureVtable = 0;
    bool enabled = false, blood = false, highlights = false;
    ComPtr<IDirect3DPixelShader9> bloodPixelShader, highlightPixelShader;
    IDirect3DDevice9* shaderDevice = nullptr;
    bool unsupportedDevice = false;
    ULONGLONG nextPixelAttempt = 0;
    constexpr ULONGLONG shaderRetryMs = 500;
    struct VertexReplacement
    {
        ComPtr<IDirect3DVertexShader9> original, blood, highlight;
        bool unsupported = false;
        ULONGLONG nextAttempt = 0;
    };
    std::vector<VertexReplacement> replacements;
    constexpr UINT damageRegister = 128, damageRegisters = 32 * 3;
    struct Palette
    {
        // Three registers per joint match the original skin shader's index stride.
        std::array<float, damageRegisters * 4> constants{};
        bool damaged = false;
    };
    thread_local const Palette* currentPalette = nullptr;
    thread_local void* currentMaterial = nullptr;
    thread_local bool rendering = false;

    template<class T> T Field(const void* object, size_t offset)
    {
        return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(object) + offset);
    }

    int __fastcall DrawPrimitiveGroup(void* self, void*)
    {
        // PrimGroupSkinnedOptimized::Display (0x6A4E00), slot 8.
        // Read the source bytes, not the averaged m[15] produced by 0x6A45A0.
        Palette palette;
        auto state = Field<void*>(self, 80);
        auto bones = Field<void*>(self, 84);
        if (state && bones)
        {
            auto begin = Field<const uint32_t*>(bones, 8);
            auto end = Field<const uint32_t*>(bones, 12);
            const auto count = (reinterpret_cast<uintptr_t>(end) - reinterpret_cast<uintptr_t>(begin)) / sizeof(uint32_t);
            auto front = Field<const uint8_t*>(state, 20);
            auto back = Field<const uint8_t*>(state, 24);
            const auto total = Field<uint32_t>(state, 28);
            if (begin && end >= begin && count <= 32 && front && back)
            {
                for (size_t i = 0; i < count; ++i)
                {
                    if (begin[i] >= total) continue;
                    palette.constants[i * 12] = front[begin[i]] / 255.0f;
                    palette.constants[i * 12 + 1] = back[begin[i]] / 255.0f;
                    palette.damaged |= front[begin[i]] != 0 || back[begin[i]] != 0;
                }
            }
        }
        const auto previous = std::exchange(currentPalette, &palette);
        const auto result = primitiveHook.thiscall<int>(self);
        currentPalette = previous;
        return result;
    }

    int __fastcall DrawHardwareSkin(void* self, void*, void* material, void* buffer)
    {
        // d3dExtHardwareSkinning::Draw (0x650E10), slot 6.
        const auto previous = std::exchange(currentMaterial,
            material && Field<uintptr_t>(material, 0) == characterVtable ? material : nullptr);
        const auto result = hardwareHook.thiscall<int>(self, material, buffer);
        currentMaterial = previous;
        return result;
    }

    // ps_1_1: tex t0; mul r0, t0, v0
    constexpr DWORD bloodPixelCode[] = { D3DPS_VERSION(1, 1), 0x00000042, 0xB00F0000,
        0x00000005, 0x800F0000, 0xB0E40000, 0x90E40000, D3DSIO_END };

    // The base texture supplies the mask. TTEX is reserved for damage.
    constexpr DWORD highlightPixelCode[] = { D3DPS_VERSION(1, 1), D3DSIO_TEX, 0xB00F0000,
        D3DSIO_MUL, 0x800F0000, 0xB0FF0000, 0x90E40000, D3DSIO_END };

    // Both skin programs project r10 in view space and light r11 with -c9.
    // Keep the position before normalisation and use the unmodulated vertex colour.
    std::vector<DWORD> HighlightVertexCode(const std::vector<DWORD>& code)
    {
        static constexpr DWORD constants[] =
        {
            0x00000051, 0xA00F0007, 0x401C28F6, 0x41000000, 0x3E000000, 0x3E800000, // def c7, 2.44, 8, 0.125, 0.25
        };
        static constexpr DWORD position[] =
        {
            0x00000001, 0x800F0005, 0x80E4000A,                         // mov r5, r10
        };
        // PS2 0x6D3030 fades the contribution from 0.25 to zero over 6..8 units.
        // 0x76E478 raises the reflection dot product to 1 + 0.9 * 1.6 by scaling
        // the float bits around 1.0. LOGP and EXPP expose the exponent and mantissa.
        static constexpr DWORD lighting[] =
        {
            0x00000008, 0x80010000, 0x80E40005, 0x80E40005,             // dp3 r0.x, r5, r5
            0x00000007, 0x80010000, 0x80000000,                         // rsq r0.x, r0.x
            0x00000005, 0x80070005, 0x80E40005, 0x80000000,             // mul r5.xyz, r5, r0.x
            0x00000006, 0x80020000, 0x80000000,                         // rcp r0.y, r0.x
            0x00000002, 0x80020000, 0xA0550007, 0x81550000,             // add r0.y, c7.y, -r0.y
            0x00000005, 0x80020000, 0x80550000, 0xA0AA0007,             // mul r0.y, r0.y, c7.z
            0x0000000A, 0x80020000, 0x80550000, 0xA0FF0007,             // min r0.y, r0.y, c7.w
            0x0000000B, 0x80020000, 0x80550000, 0xA0000000,             // max r0.y, r0.y, c0.x
            0x00000008, 0x80010000, 0x80E4000B, 0xA0E40009,             // dp3 r0.x, r11, c9
            0x00000002, 0x80010000, 0x80000000, 0x80000000,             // add r0.x, r0.x, r0.x
            0x00000004, 0x80070001, 0x80E4000B, 0x80000000, 0xA1E40009, // mad r1.xyz, r11, r0.x, -c9
            0x00000008, 0x80010000, 0x80E40001, 0x80E40005,             // dp3 r0.x, r1, r5
            0x0000000B, 0x80010000, 0x80000000, 0xA0000000,             // max r0.x, r0.x, c0.x
            0x0000004F, 0x800F0001, 0x80000000,                         // logp r1, r0.x
            0x00000002, 0x80010001, 0x80000001, 0x80550001,             // add r1.x, r1.x, r1.y
            0x00000002, 0x80010001, 0x80000001, 0xA1550000,             // add r1.x, r1.x, -c0.y
            0x00000005, 0x80010001, 0x80000001, 0xA0000007,             // mul r1.x, r1.x, c7.x
            0x0000004E, 0x800F0002, 0x80000001,                         // expp r2, r1.x
            0x00000002, 0x80020002, 0x80550002, 0xA0550000,             // add r2.y, r2.y, c0.y
            0x00000005, 0x80010002, 0x80000002, 0x80550002,             // mul r2.x, r2.x, r2.y
            0x00000005, 0x80010002, 0x80000002, 0x80550000,             // mul r2.x, r2.x, r0.y
            0x0000000A, 0x800F0008, 0x80E40008, 0xA0550000,             // min r8, r8, c0.y
            0x00000005, 0xD00F0000, 0x80E40008, 0x80000002,             // mul oD0, r8, r2.x
        };
        auto out = code;
        auto colour = std::find(out.begin(), out.end(), 0xD00F0000u); // min oD0, r8, c0.y
        if (colour == out.end()) return {};
        // PS2 texture modulation uses 128 as unity. The additive pass uses the
        // vertex RGB directly, before the textured skin shader doubles it.
        static constexpr DWORD doubleDiffuse[] = { D3DSIO_ADD, 0x80070008, 0x80E40008, 0x80E40008 };
        auto first = colour - 1;
        if (std::ranges::ends_with(out.begin(), first, std::begin(doubleDiffuse), std::end(doubleDiffuse)))
            first -= std::size(doubleDiffuse);
        auto at = out.erase(first, colour + 3);
        out.insert(at, std::begin(lighting), std::end(lighting));
        auto projection = std::find(out.begin(), out.end(), 0xC0010000u); // dp4 oPos.x, r10, c2
        if (projection == out.end()) return {};
        out.insert(projection - 1, std::begin(position), std::end(position));
        out.insert(out.begin() + 1, std::begin(constants), std::end(constants));
        return out;
    }

    int SourceCount(DWORD opcode)
    {
        switch (opcode)
        {
        case D3DSIO_MOV: case D3DSIO_RCP: case D3DSIO_RSQ: case D3DSIO_EXP: case D3DSIO_LOG:
        case D3DSIO_LIT: case D3DSIO_FRC: case D3DSIO_EXPP: case D3DSIO_LOGP:
            return 1;
        case D3DSIO_ADD: case D3DSIO_SUB: case D3DSIO_MUL: case D3DSIO_DP3: case D3DSIO_DP4:
        case D3DSIO_MIN: case D3DSIO_MAX: case D3DSIO_SLT: case D3DSIO_SGE: case D3DSIO_DST:
        case D3DSIO_M4x4: case D3DSIO_M4x3: case D3DSIO_M3x4: case D3DSIO_M3x3: case D3DSIO_M3x2:
            return 2;
        case D3DSIO_MAD:
            return 3;
        default:
            return -1;
        }
    }

    std::vector<DWORD> BloodVertexCode(const DWORD* code, size_t count)
    {
        // Rewrites the vs_1_1 skin program as vs_2_0 token by token, so the palette at c128
        // fits without borrowing lighting/bone constants, and no shader compiler is needed.
        constexpr DWORD addressX = 0x80000000 | D3DSPR_ADDR << D3DSP_REGTYPE_SHIFT;
        // PS2 0x76CC18 selects the first palette bone's front/back damage by normal Z.
        // 0x76EAC8/0x76EB10 supply this value as the second texture pass's alpha.
        static constexpr DWORD damage[] =
        {
            0x03000005, 0x80010000, 0x90000002, 0xA0AA0000,                     // mul r0.x, v2.x, c0.z
            0x0200002E, 0xB0010000, 0x80000000,                                 // mova a0.x, r0.x
            0x0300000C, 0x80020000, 0x90AA0003, 0xA0000000,                     // slt r0.y, v3.z, c0.x
            0x03000002, 0x80040000, 0xA0550000, 0x81550000,                     // add r0.z, c0.y, -r0.y
            0x04000005, 0x80020000, 0x80550000, 0xA0002080, addressX,           // mul r0.y, r0.y, c128[a0.x].x
            0x05000004, 0xD0080000, 0x80AA0000, 0xA0552080, addressX, 0x80550000, // mad oD0.w, r0.z, c128[a0.x].y, r0.y
        };
        if (count < 2 || code[0] != D3DVS_VERSION(1, 1)) return {};
        std::vector<DWORD> out{ D3DVS_VERSION(2, 0) };
        for (size_t i = 1; i < count;)
        {
            const DWORD token = code[i];
            const DWORD opcode = token & D3DSI_OPCODE_MASK;
            if (token == D3DSIO_END)
            {
                out.insert(out.end(), std::begin(damage), std::end(damage));
                out.push_back(D3DSIO_END);
                return out;
            }
            if (opcode == D3DSIO_COMMENT)
            {
                i += 1 + ((token & D3DSI_COMMENTSIZE_MASK) >> D3DSI_COMMENTSIZE_SHIFT);
                continue;
            }
            const size_t at = out.size();
            out.push_back(opcode);
            if (opcode == D3DSIO_DCL || opcode == D3DSIO_DEF)
            {
                const size_t size = opcode == D3DSIO_DCL ? 2 : 5;
                if (i + 1 + size > count) return {};
                out.insert(out.end(), code + i + 1, code + i + 1 + size);
                i += 1 + size;
            }
            else if (opcode == D3DSIO_NOP)
            {
                ++i;
            }
            else
            {
                const int sources = SourceCount(opcode);
                if (sources < 0 || i + 2 + sources > count) return {};
                const DWORD dest = code[i + 1];
                const DWORD type = (dest & D3DSP_REGTYPE_MASK) >> D3DSP_REGTYPE_SHIFT |
                                   (dest & D3DSP_REGTYPE_MASK2) >> D3DSP_REGTYPE_SHIFT2;
                // vs_2_0 loads a0 with mova and names a0.x after every relative source.
                if (opcode == D3DSIO_MOV && type == D3DSPR_ADDR) out[at] = D3DSIO_MOVA;
                out.push_back(dest);
                for (int s = 0; s < sources; ++s)
                {
                    const DWORD source = code[i + 2 + s];
                    out.push_back(source);
                    if (source & D3DVS_ADDRMODE_RELATIVE) out.push_back(addressX);
                }
                i += 2 + sources;
            }
            // vs_2_0 instructions carry their length.
            out[at] |= DWORD(out.size() - at - 1) << D3DSI_INSTLENGTH_SHIFT;
        }
        return {};
    }

    VertexReplacement* GetVertex(IDirect3DDevice9* device, IDirect3DVertexShader9* shader)
    {
        if (!shader)
            return nullptr;
        auto entry = std::find_if(replacements.begin(), replacements.end(),
            [shader](const VertexReplacement& item) { return item.original.Get() == shader; });
        if (entry == replacements.end())
        {
            // Bound retained COM references without excluding shaders seen later.
            if (replacements.size() >= 16)
                replacements.erase(replacements.begin());
            replacements.emplace_back();
            entry = std::prev(replacements.end());
            entry->original = shader;
        }
        if (entry->blood || entry->highlight || entry->unsupported)
            return &*entry;
        const auto now = GetTickCount64();
        if (now < entry->nextAttempt)
            return nullptr;
        entry->nextAttempt = now + shaderRetryMs;
        UINT size = 0;
        if (FAILED(shader->GetFunction(nullptr, &size)))
            return nullptr;
        if (size && size <= 65536)
        {
            std::vector<DWORD> bytes((size + 3) / 4);
            if (FAILED(shader->GetFunction(bytes.data(), &size)))
                return nullptr;
            const auto hash = crc32(0, bytes.data(), size);
            if (hash == 0xD41E262E || hash == 0xDF075E41)
            {
                if (blood)
                {
                    const auto code = BloodVertexCode(bytes.data(), size / sizeof(DWORD));
                    if (!code.empty())
                        device->CreateVertexShader(code.data(), entry->blood.GetAddressOf());
                }
                if (highlights)
                {
                    const auto code = HighlightVertexCode(bytes);
                    if (!code.empty())
                        device->CreateVertexShader(code.data(), entry->highlight.GetAddressOf());
                }
                return &*entry;
            }
        }
        entry->unsupported = true;
        return nullptr;
    }

    struct SavedState
    {
        IDirect3DDevice9* device;
        ComPtr<IDirect3DVertexShader9> vertex;
        ComPtr<IDirect3DPixelShader9> pixel;
        ComPtr<IDirect3DBaseTexture9> texture;
        std::array<float, damageRegisters * 4> constants;
        static constexpr D3DRENDERSTATETYPE states[] = { D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND,
            D3DRS_DESTBLEND, D3DRS_BLENDOP, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC, D3DRS_ALPHATESTENABLE,
            D3DRS_COLORWRITEENABLE };
        std::array<DWORD, std::size(states)> values{};
        DWORD addressU = 0, addressV = 0;
        bool valid = false;
        bool saveDamage;
        SavedState(IDirect3DDevice9* d, bool damaged) : device(d), saveDamage(damaged)
        {
            if (FAILED(d->GetVertexShader(vertex.GetAddressOf())) || FAILED(d->GetPixelShader(pixel.GetAddressOf())) ||
                FAILED(d->GetTexture(0, texture.GetAddressOf())) ||
                (saveDamage && FAILED(d->GetVertexShaderConstantF(damageRegister, constants.data(), damageRegisters))) ||
                FAILED(d->GetSamplerState(0, D3DSAMP_ADDRESSU, &addressU)) ||
                FAILED(d->GetSamplerState(0, D3DSAMP_ADDRESSV, &addressV))) return;
            for (size_t i = 0; i < values.size(); ++i)
                if (FAILED(d->GetRenderState(states[i], &values[i]))) return;
            valid = true;
        }
        ~SavedState()
        {
            if (!valid) return;
            device->SetVertexShader(vertex.Get());
            device->SetPixelShader(pixel.Get());
            device->SetTexture(0, texture.Get());
            if (saveDamage)
                device->SetVertexShaderConstantF(damageRegister, constants.data(), damageRegisters);
            for (size_t i = 0; i < values.size(); ++i) device->SetRenderState(states[i], values[i]);
            device->SetSamplerState(0, D3DSAMP_ADDRESSU, addressU);
            device->SetSamplerState(0, D3DSAMP_ADDRESSV, addressV);
        }
    };
}

export namespace CharacterBlood
{
    bool IsEnabled() { return enabled; }

    bool Initialize()
    {
        auto& settings = FixSettings();
        blood = settings.Bool("GRAPHICS.RestoreCharacterBlood");
        highlights = settings.Bool("GRAPHICS.CharacterHighlights");
        if (!blood && !highlights) return false;
        characterVtable = ScarfaceRTTI::FindVtable(".?AVd3dCharacterShader@pure3d@@");
        textureVtable = ScarfaceRTTI::FindVtable(".?AVd3dTexture@pure3d@@");
        auto primitive = ScarfaceRTTI::FindVtable(".?AVPrimGroupSkinnedOptimized@pure3d@@");
        auto hardware = ScarfaceRTTI::FindVtable(".?AVd3dExtHardwareSkinning@pure3d@@");
        if (blood)
            primitiveHook = safetyhook::create_inline(*reinterpret_cast<void**>(primitive + 8 * sizeof(void*)), DrawPrimitiveGroup);
        hardwareHook = safetyhook::create_inline(*reinterpret_cast<void**>(hardware + 6 * sizeof(void*)), DrawHardwareSkin);
        enabled = true;
        return true;
    }

    bool EnsurePixelShaders(IDirect3DDevice9* device)
    {
        if (shaderDevice != device)
        {
            replacements.clear();
            bloodPixelShader.Reset(); highlightPixelShader.Reset();
            shaderDevice = device;
            unsupportedDevice = false;
            nextPixelAttempt = 0;
        }
        if ((blood && !bloodPixelShader) || (highlights && !highlightPixelShader))
        {
            const auto now = GetTickCount64();
            if (unsupportedDevice || now < nextPixelAttempt)
                return bloodPixelShader || highlightPixelShader;
            nextPixelAttempt = now + shaderRetryMs;
            D3DCAPS9 caps{};
            if (FAILED(device->GetDeviceCaps(&caps)))
                return false;
            unsupportedDevice = caps.PixelShaderVersion < D3DPS_VERSION(1, 1);
            if (unsupportedDevice) return false;
            if (blood && !bloodPixelShader && caps.VertexShaderVersion >= D3DVS_VERSION(2, 0) &&
                caps.MaxVertexShaderConst >= damageRegister + damageRegisters)
                device->CreatePixelShader(bloodPixelCode, bloodPixelShader.GetAddressOf());
            if (highlights && !highlightPixelShader)
                device->CreatePixelShader(highlightPixelCode, highlightPixelShader.GetAddressOf());
        }
        return true;
    }

    void Render(IDirect3DDevice9* device, const std::function<void()>& draw)
    {
        if (!enabled || rendering || !currentMaterial) return;
        const bool damaged = blood && currentPalette && currentPalette->damaged;
        if ((!highlights && !damaged) || !EnsurePixelShaders(device)) return;
        SavedState saved(device, damaged);
        if (!saved.valid) return;
        auto vertex = GetVertex(device, saved.vertex.Get());
        if (!vertex) return;
        rendering = true;
        struct Guard { ~Guard() { rendering = false; } } guard;
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
        device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_COLORWRITEENABLE, saved.values[7] & 7);
        if (vertex->highlight && highlightPixelShader && saved.texture &&
            SUCCEEDED(device->SetVertexShader(vertex->highlight.Get())) &&
            SUCCEEDED(device->SetPixelShader(highlightPixelShader.Get())))
        {
            device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
            device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
            draw();
        }
        if (!damaged || !vertex->blood || !bloodPixelShader) return;
        // d3dCharacterShader's TTEX setter (0x705440) retains the game's blood_spat.tga at +132.
        auto texture = Field<void*>(currentMaterial, 132);
        if (!texture || Field<uintptr_t>(texture, 0) != textureVtable) return;
        // Same preference order as d3dTexture::SetTexture (0x6561E0).
        auto bloodTexture = Field<IDirect3DBaseTexture9*>(texture, 20);
        if (!bloodTexture) bloodTexture = Field<IDirect3DBaseTexture9*>(texture, 24);
        if (!bloodTexture) bloodTexture = Field<IDirect3DBaseTexture9*>(texture, 16);
        if (!bloodTexture) return;
        auto damage = currentPalette->constants;
        const float opacity = 1.0f - std::clamp(Field<uint32_t>(currentMaterial, 56) / 255.0f, 0.0f, 1.0f);
        for (auto& value : damage) value *= opacity;
        if (FAILED(device->SetVertexShader(vertex->blood.Get())) || FAILED(device->SetPixelShader(bloodPixelShader.Get())) ||
            FAILED(device->SetTexture(0, bloodTexture)) ||
            FAILED(device->SetVertexShaderConstantF(damageRegister, damage.data(), damageRegisters))) return;
        device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        draw();
    }

    void Shutdown()
    {
        primitiveHook.reset(); hardwareHook.reset();
        replacements.clear(); bloodPixelShader.Reset(); highlightPixelShader.Reset(); shaderDevice = nullptr;
        enabled = false;
    }
}
