module;
#include "stdafx.h"
#include "FixSettings.hpp"
#include <d3d9.h>
#include <bit>
#include <intrin.h>
#include <vector>
#include "RTTI.h"

export module Fixes;
import ComVars;

namespace
{
    SafetyHookMid particleHook;

    void FadeNearParticles(SafetyHookContext& regs)
    {
        const auto size = *reinterpret_cast<const float*>(regs.eax + 0x1C);
        const auto depth = *reinterpret_cast<const float*>(regs.esp + 0xCC);
        const auto sizeSquared = size * size;
        if (sizeSquared <= depth)
            return;

        // The PS2 sprite program fades by size squared over view depth,
        // then discards both triangles when the factor reaches zero.
        if (sizeSquared >= 2.0f * depth)
            regs.edi = 0;
        else
        {
            const auto alpha = uint32_t((regs.edi >> 24) * (2.0f - sizeSquared / depth));
            regs.edi = (regs.edi & 0x00FFFFFFu) | (alpha << 24);
        }
        // The first colour is already on the stack. The other five use EDI.
        *reinterpret_cast<uint32_t*>(regs.esp) = regs.edi;
    }

    SafetyHookMid colourHook;
    using ReadWordFn = uint32_t(__thiscall*)(void*);
    ReadWordFn ReadWord;

    // Unlit vertex colours on PS2 reach 1.94 times the texture. The PC files hold them
    // scaled down to 1.0 at the brightest channel, which makes lettering dark and flat.
    // Strengths are the brightest channel of the same colour on PS2, where 128 is 1.0.
    struct NeonColour
    {
        uint32_t colour;
        int strength;
    };
    constexpr NeonColour NeonColours[] =
    {
        { 0x33A8FF, 184 }, { 0x33A9FF, 184 }, { 0x3673FF, 200 }, { 0x46A7FF, 208 }, { 0x69A5FF, 200 },
        { 0x6BDAFF, 152 }, { 0x99CCFF, 200 }, { 0x9CC4FF, 160 }, { 0xBBEBFF, 208 }, { 0xFAA9FA, 128 }, { 0xFF3535, 216 },
        { 0xFF383A, 160 }, { 0xFF3860, 200 }, { 0xFF3A23, 160 }, { 0xFF4242, 152 }, { 0xFF4B9C, 152 }, { 0xFF4E38, 224 },
        { 0xFF564E, 144 }, { 0xFF6A7F, 152 }, { 0xFF738E, 152 }, { 0xFF8ED8, 224 }, { 0xFF960B, 232 }, { 0xFFA08E, 176 },
        { 0xFFACFF, 176 }, { 0xFFB1D4, 176 }, { 0xFFB774, 144 }, { 0xFFB968, 144 }, { 0xFFC025, 216 },
        { 0xFFCBD2, 232 }, { 0xFFD4A2, 240 }, { 0xFFDAE1, 232 }, { 0xFFF4ED, 192 },
    };

    constexpr GUID NeonTexture{ 0x5f0a5d0c, 0x8c1e, 0x4c0b, { 0x9b, 0x1d, 0x2e, 0x63, 0x77, 0x0a, 0x41, 0xd8 } };
    uintptr_t SimpleShader, LitShader, DecalShader;

    enum class NeonImage : int
    {
        None,
        Letters,
        Pictures
    };

    NeonImage GetNeonImage(std::string_view name)
    {
        return name == "g_text.tga" ? NeonImage::Letters : name.contains("neon") ? NeonImage::Pictures : NeonImage::None;
    }

    NeonImage GetNeonImage(void* shader)
    {
        if (!shader)
            return NeonImage::None;
        const auto table = Game::Field<uintptr_t>(shader, 0);
        if ((table != SimpleShader && table != DecalShader) || Game::Field<bool>(shader, 0x48))
            return NeonImage::None;
        auto resource = Game::Field<void*>(shader, 0x80);
        auto texture = resource ? Game::Field<IDirect3DTexture9*>(resource, 0x14) : nullptr;
        auto image = NeonImage::None;
        DWORD size = sizeof(image);
        if (texture)
            texture->GetPrivateData(NeonTexture, &image, &size);
        return image;
    }

    // Keeps 128 for 1.0, as the files of the lit materials do.
    uint32_t RestoreNeonColour(uint32_t colour, int white)
    {
        const auto brightest = std::max({ colour >> 16 & 0xFF, colour >> 8 & 0xFF, colour & 0xFF });
        const auto neon = std::ranges::find(NeonColours, colour & 0x00FFFFFFu, &NeonColour::colour);
        int strength = 248;
        if (neon != std::end(NeonColours))
            strength = neon->strength;
        else if (brightest < 255)
            return (colour & 0xFF000000u) | ((colour & 0x00FEFEFEu) >> 1);
        else if ((colour & 0x00FFFFFFu) == 0x00FFFFFFu)
            strength = white;

        auto channel = [&](int shift)
        {
            return ((colour >> shift & 0xFF) * strength / brightest) << shift;
        };
        return (colour & 0xFF000000u) | channel(16) | channel(8) | channel(0);
    }

    void LoadColours(SafetyHookContext& regs)
    {
        const std::string_view path{ reinterpret_cast<const char*>(regs.esi) };
        const bool map = path.starts_with("frontend/") && (path.ends_with("_All.p3d") || path.contains("_hudmap_"));
        auto material = Game::Field<void*>(*reinterpret_cast<void**>(regs.esp + 0x14), 8);
        auto shader = material ? Game::Field<void*>(material, 0xC) : nullptr;
        const auto neon = map ? NeonImage::None : GetNeonImage(shader);
        if (!map && neon == NeonImage::None)
            return;
        // White is 1.0 on the additive pictures of neon signs, and 1.94 on letters and on the other pictures.
        const int white = neon == NeonImage::Pictures && Game::Field<int>(shader, 0x18) == 2 ? 128 : 248;

        auto* stream = reinterpret_cast<void*>(regs.eax);
        auto** methods = *reinterpret_cast<void***>(stream);
        auto setColour = reinterpret_cast<void(__thiscall*)(void*, uint32_t, int)>(methods[11]);
        auto advance = reinterpret_cast<void(__thiscall*)(void*)>(methods[24]);

        // PS2 map colours are halved before packing into VIF V4_5.
        // Unpacking restores the high five bits and leaves the low three clear.
        while (regs.ebx)
        {
            const auto colour = ReadWord(reinterpret_cast<void*>(regs.esi));
            setColour(stream, !map ? RestoreNeonColour(colour, white) : (colour & 0xFF000000u) | ((colour & 0x00F0F0F0u) >> 1), 0);
            advance(stream);
            --regs.ebx;
        }
    }

    SafetyHookInline BeginSimpleHook, UpdateSimpleHook;

    // The game multiplies texture and colour. This doubles the product, which only a pixel shader can do.
    void UseNeonShader(void* shader)
    {
        // PS2 takes 100 as 1.0 for the daylight factor of letters without own light, and 128 for their colour.
        static constexpr float daylight = 100.0f / 128.0f;
        static IDirect3DPixelShader9* shaders[2][2];

        if (GetNeonImage(shader) == NeonImage::None)
            return;
        const bool clipped = Game::Field<bool>(Game::Field<void*>(shader, 0x10), 0x20D);
        const bool daylit = Game::Field<bool>(shader, 0x91);
        auto device = Game::Field<IDirect3DDevice9*>(Game::Field<void*>(shader, 0x14), 4);
        auto& neon = shaders[clipped][daylit];
        if (!neon)
        {
            // ps_1_1; def c0, factor; tex t0
            const auto factor = std::bit_cast<DWORD>(daylit ? daylight : 1.0f);
            std::vector<DWORD> code{ 0xFFFF0101, 0x51, 0xA00F0000, factor, factor, factor, factor, 0x42, 0xB00F0000 };
            // texkill t3, which clips reflections at the water
            if (clipped)
                code.insert(code.end(), { 0x41, 0xB00F0003 });
            // mul r0.rgb, v0, c0; mul_x2 r0.rgb, r0, t0; + mul r0.a, t0, v0
            code.insert(code.end(), { 0x05, 0x80070000, 0x90E40000, 0xA0E40000, 0x05, 0x81070000, 0x80E40000, 0xB0E40000,
                                      0x40000005, 0x80080000, 0xB0E40000, 0x90E40000, 0xFFFF });
            if (FAILED(device->CreatePixelShader(code.data(), &neon)))
                return;
        }
        device->SetPixelShader(neon);
    }

    int __fastcall BeginSimple(void* shader, void*, int pass)
    {
        const auto result = BeginSimpleHook.unsafe_thiscall<int>(shader, pass);
        UseNeonShader(shader);
        return result;
    }

    int __fastcall UpdateSimple(void* shader, void*)
    {
        const auto result = UpdateSimpleHook.unsafe_thiscall<int>(shader);
        UseNeonShader(shader);
        return result;
    }

    using LoadImageFn = void*(__thiscall*)(void*, void*, int, int);
    LoadImageFn LoadImage;

    struct Pixel
    {
        uint8_t b, g, r, a;
    };

    // Average in linear light. Transparent texels contribute coverage but no colour.
    Pixel Downsample(const Pixel& a, const Pixel& b, const Pixel& c, const Pixel& d, bool alpha)
    {
        const int weight = alpha ? a.a + b.a + c.a + d.a : 1020;
        if (!weight)
            return {};
        const float scale = 1.0f / weight;
        auto channel = [&](int x, int y, int z, int w)
        {
            const int sum = alpha ? x * x * a.a + y * y * b.a + z * z * c.a + w * w * d.a
                                  : (x * x + y * y + z * z + w * w) * 255;
            return uint8_t(std::sqrt(sum * scale) + 0.5f);
        };
        return { channel(a.b, b.b, c.b, d.b), channel(a.g, b.g, c.g, d.g),
                 channel(a.r, b.r, c.r, d.r), uint8_t((weight + 2) / 4) };
    }

    Pixel* Row(const D3DLOCKED_RECT& rect, UINT y)
    {
        return reinterpret_cast<Pixel*>(static_cast<uint8_t*>(rect.pBits) + y * rect.Pitch);
    }

    constexpr GUID GeneratedLevels{ 0xd3964781, 0x7d7a, 0x47c4, { 0x9c, 0xa2, 0xba, 0xb4, 0x52, 0x56, 0x9c, 0xec } };

    void FilterLevels(IDirect3DTexture9* texture)
    {
        D3DSURFACE_DESC desc{};
        if (!texture || texture->GetLevelCount() <= 1 || FAILED(texture->GetLevelDesc(0, &desc)) ||
            (desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_X8R8G8B8))
            return;
        const bool alpha = desc.Format == D3DFMT_A8R8G8B8;
        UINT width = desc.Width, height = desc.Height;
        const auto levels = texture->GetLevelCount();
        for (UINT level = 1; level < levels; ++level)
        {
            D3DLOCKED_RECT src{}, dst{};
            if (FAILED(texture->LockRect(level - 1, &src, nullptr, D3DLOCK_READONLY)))
                return;
            if (FAILED(texture->LockRect(level, &dst, nullptr, 0)))
            {
                texture->UnlockRect(level - 1);
                return;
            }

            const UINT dx = width > 1, dy = height > 1;
            width = std::max(1u, width / 2);
            height = std::max(1u, height / 2);
            for (UINT y = 0; y < height; ++y)
            {
                auto top = Row(src, y * 2);
                auto bottom = Row(src, y * 2 + dy);
                auto out = Row(dst, y);
                for (UINT x = 0; x < width; ++x)
                {
                    const UINT i = 2 * x;
                    out[x] = Downsample(top[i], top[i + dx], bottom[i], bottom[i + dx], alpha);
                }
            }
            texture->UnlockRect(level);
            texture->UnlockRect(level - 1);
        }
        if (alpha)
            texture->SetPrivateData(GeneratedLevels, &levels, sizeof(levels), 0);
    }

    // The images of signs are 1.35 gamma brighter on PC than the same images on PS2.
    void RestoreNeonImage(IDirect3DTexture9* texture, NeonImage image)
    {
        static const auto tones = []
        {
            std::array<uint8_t, 256> table{};
            for (int i = 0; i < 256; ++i)
                table[i] = uint8_t(255.0f * std::pow(i / 255.0f, 1.35f) + 0.5f);
            return table;
        }();

        D3DSURFACE_DESC desc{};
        D3DLOCKED_RECT rect{};
        if (!texture || FAILED(texture->GetLevelDesc(0, &desc)) || desc.Format != D3DFMT_A8R8G8B8 ||
            FAILED(texture->LockRect(0, &rect, nullptr, 0)))
            return;
        for (UINT y = 0; y < desc.Height; ++y)
        {
            auto row = Row(rect, y);
            for (UINT x = 0; x < desc.Width; ++x)
                row[x] = { tones[row[x].b], tones[row[x].g], tones[row[x].r], row[x].a };
        }
        texture->UnlockRect(0);
        texture->SetPrivateData(NeonTexture, &image, sizeof(image), 0);
    }

    SafetyHookMid BuilderHook;
    thread_local bool BuildLevels = false;

    // The decoder supplies the dimensions when it starts the first image.
    void SetLevelCount(SafetyHookContext& regs)
    {
        if (!BuildLevels)
            return;
        auto builder = reinterpret_cast<void*>(regs.esi);
        const auto width = *reinterpret_cast<UINT*>(regs.esp + 0x14);
        const auto height = regs.edi;
        if (width >= 4 && height >= 4 && std::has_single_bit(width) && std::has_single_bit(height))
            Game::Field<int>(builder, 0x24) = std::bit_width(std::max(width, height)) - 1;
    }

    void* __fastcall LoadTextureImage(void* handler, void*, void* stream, int size, int type)
    {
        // This call loads the first embedded image of a texture. Keep authored
        // chains and exclude font and interface atlases outside the material set.
        const std::string_view name(reinterpret_cast<const char*>(_AddressOfReturnAddress()) + 0x2C);
        const bool material = name.ends_with(".bmp") || name.ends_with(".tga") || name.ends_with(".BMP") || name.ends_with(".TGA");
        const bool generate = material && type == 1 && Game::Field<int>(handler, 0x98) == 0;
        const bool previous = std::exchange(BuildLevels, generate);
        auto image = LoadImage(handler, stream, size, type);
        BuildLevels = previous;
        if (generate && image)
        {
            auto resource = Game::Field<void*>(image, 0xC);
            if (resource)
            {
                auto texture = Game::Field<IDirect3DTexture9*>(resource, 0x14);
                if (const auto neon = GetNeonImage(name); neon != NeonImage::None)
                    RestoreNeonImage(texture, neon);
                FilterLevels(texture);
            }
        }
        return image;
    }

    SafetyHookMid MaterialHook;

    void FixMaterial(SafetyHookContext& regs)
    {
        auto shader = Game::Field<void*>(reinterpret_cast<void*>(regs.edi), 0xC);
        if (!shader) return;

        // The glow quads and neon tubes on signs and facades can face into the wall.
        // Use the material's two-sided flag and keep the normal night schedule.
        const std::string_view name{ reinterpret_cast<const char*>(regs.esp + 0x84) };
        if (name.starts_with("GlobalShader_g_bb_glow.tga_nightlight_") || (name.contains("neon") && name.contains("_lit0_")))
        {
            auto** methods = *reinterpret_cast<void***>(shader);
            auto setInt = reinterpret_cast<void(__thiscall*)(void*, uint32_t, int)>(methods[6]);
            setInt(shader, MAKEFOURCC('2', 'S', 'I', 'D'), 1);
        }

        // The alpha test and its reference value belong to the material, which is
        // loaded after the images. Match the top level's coverage at each distance.
        const auto table = Game::Field<uintptr_t>(shader, 0);
        if ((table != SimpleShader && table != LitShader && table != DecalShader) || !Game::Field<bool>(shader, 0x28))
            return;
        auto resource = Game::Field<void*>(shader, table == LitShader ? 0x90 : 0x80);
        if (!resource)
            return;
        auto texture = Game::Field<IDirect3DTexture9*>(resource, 0x14);
        DWORD levels = 0, size = sizeof(levels);
        if (!texture || FAILED(texture->GetPrivateData(GeneratedLevels, &levels, &size)))
            return;
        D3DSURFACE_DESC desc{};
        texture->GetLevelDesc(0, &desc);
        if (desc.Format != D3DFMT_A8R8G8B8 || desc.Usage || desc.Pool != D3DPOOL_MANAGED)
            return;
        const int cutoff = int(Game::Field<float>(shader, 0x34) * 255.0f) + 1;
        if (cutoff <= 0 || cutoff > 255)
            return;

        double coverage = 0.0;
        for (UINT level = 0; level < levels; ++level)
        {
            D3DLOCKED_RECT rect{};
            if (FAILED(texture->LockRect(level, &rect, nullptr, level ? 0 : D3DLOCK_READONLY)))
                return;
            std::array<int, 256> histogram{};
            for (UINT y = 0; y < desc.Height; ++y)
            {
                const auto row = Row(rect, y);
                for (UINT x = 0; x < desc.Width; ++x)
                    ++histogram[row[x].a];
            }
            const auto pixels = desc.Width * desc.Height;
            if (level == 0)
            {
                for (int i = cutoff; i <= 255; ++i)
                    coverage += histogram[i];
                coverage /= pixels;
            }
            else
            {
                const int target = int(coverage * pixels + 0.5);
                int passed = 0, threshold = cutoff, error = int(pixels);
                for (int i = 255; i > 0; --i)
                {
                    passed += histogram[i];
                    const int difference = std::abs(passed - target);
                    if (difference < error || (difference == error && std::abs(i - cutoff) < std::abs(threshold - cutoff)))
                    {
                        threshold = i;
                        error = difference;
                    }
                }
                if (threshold != cutoff)
                {
                    const float scale = float(cutoff) / threshold;
                    for (UINT y = 0; y < desc.Height; ++y)
                    {
                        auto row = Row(rect, y);
                        for (UINT x = 0; x < desc.Width; ++x)
                            row[x].a = uint8_t(std::min(255.0f, row[x].a * scale + 0.5f));
                    }
                }
            }
            texture->UnlockRect(level);
            desc.Width = std::max(1u, desc.Width / 2);
            desc.Height = std::max(1u, desc.Height / 2);
        }
        texture->FreePrivateData(GeneratedLevels);
    }

    void InstallMipmaps()
    {
        auto builder = hook::pattern("8B 56 28 3B D3 89 4E 04 0F 84 ? ? ? ? 83 FA 01 0F 84 ? ? ? ? 83 FA 04");
        BuilderHook = safetyhook::create_mid(builder.get_first(), SetLevelCount);
        SimpleShader = ScarfaceRTTI::FindVtable(".?AVd3dSimpleShader@pure3d@@");
        LitShader = ScarfaceRTTI::FindVtable(".?AVd3dSimpleCBVLitShader@pure3d@@");
        DecalShader = ScarfaceRTTI::FindVtable(".?AVd3dDecalShader@pure3d@@");
        const auto simple = reinterpret_cast<void**>(SimpleShader);
        BeginSimpleHook = safetyhook::create_inline(simple[15], BeginSimple);
        UpdateSimpleHook = safetyhook::create_inline(simple[25], UpdateSimple);
        auto material = hook::pattern("8B 94 24 88 04 00 00 8D 84 24 84 00 00 00 6A 00 50 89 3A E8");
        MaterialHook = safetyhook::create_mid(material.get_first(), FixMaterial);

        auto call = hook::pattern("8B E8 8B 44 24 18 75 12 8B 4C 24 14 50 51 55 8B CB E8 ? ? ? ? 8B F8 EB 12").get_first(17);
        LoadImage = reinterpret_cast<LoadImageFn>(injector::GetBranchDestination(call).as_int());
        injector::MakeCALL(call, LoadTextureImage, true);

        // Trilinear overrides the table. Otherwise use the nearest level for bilinear materials.
        auto filters = *hook::pattern("8B 0E 8D 54 6D 00 8B 04 95 ? ? ? ? 50 6A 07 57 56 FF 91 14 01 00 00").get_first<DWORD*>(9);
        injector::WriteMemory<DWORD>(filters + 3, D3DTEXF_POINT, true);
    }
}

namespace
{
    SafetyHookInline lightingHook;
    void* (__cdecl* FindObject)(uint32_t id);

    void* Renderable(void* object, size_t engineOffset, size_t handleOffset)
    {
        auto engine = Game::Field<void*>(object, engineOffset);
        auto handle = engine ? Game::Field<void*>(engine, handleOffset) : nullptr;
        if (!handle)
            return nullptr;

        auto renderable = Game::Field<void*>(handle, 4);
        return renderable && Game::Field<uint32_t>(renderable, 100) == Game::Field<uint32_t>(handle, 8) ? renderable : nullptr;
    }

    void* WeaponHolder(void* renderable)
    {
        constexpr uint32_t stateProp = 16;
        if (Game::Field<uint32_t>(renderable, 84) != stateProp)
            return nullptr;

        auto player = MainCharacter.get();
        if (!player)
            return nullptr;

        auto weapon = FindObject(Game::Field<uint32_t>(player, 688));
        if (!weapon || Game::Field<uint32_t>(weapon, 340) != Game::Field<uint32_t>(player, 16))
            return nullptr;

        return Renderable(weapon, 200, 200) == renderable ? Renderable(player, 428, 172) : nullptr;
    }

    int __fastcall ApplyLighting(void* manager, void*, void* renderable, int mode, bool night)
    {
        // The hand can cross a light volume boundary while the character stays inside.
        // Use the holder's light group and sample position for this draw only.
        if (auto character = WeaponHolder(renderable))
            renderable = character;
        return lightingHook.unsafe_thiscall<int>(manager, renderable, mode, night);
    }
}

// WeaponStatePropTemplate: side minimum at +0x60, maximum at +0x64.
// GetBarrelCreepSideMax in the shipped source returns the minimum by mistake.
float __fastcall GetBarrelCreepSideMax(void* weapon, void*)
{
    return Game::Field<float>(Game::Field<void*>(weapon, 0x150), 0x64);
}

class Fixes
{
public:
    Fixes()
    {
        WFP::onInitEvent() += []()
        {
            InstallMipmaps();
            auto colours = hook::pattern("F6 41 1C 20 0F 84 ? ? ? ? 8B CE E8 ? ? ? ? 8B 17 8B CF 8B D8 FF 52 10 85 DB 8B E8");
            ReadWord = reinterpret_cast<ReadWordFn>(injector::GetBranchDestination(colours.get_first(12)).as_int());
            colourHook = safetyhook::create_mid(colours.get_first(26), LoadColours);
            auto particle = hook::pattern("D8 64 24 18 D9 5C 24 6C FF 52 10 8B 06 8B 4C 24 4C 6A 00 68 00 00 80 3F");
            particleHook = safetyhook::create_mid(particle.get_first(8), FadeNearParticles);
            FindObject = hook::pattern("8B C2 25 FF 3F 00 00 3D 70 17 00 00 73 10 8B 0D").get_first<void*(__cdecl)(uint32_t)>(-12);
            auto lighting = hook::pattern("8B 4C 24 18 8B 01 8B 71 10 8D 54 24 08 52 FF 50 34 85 F6");
            lightingHook = safetyhook::create_inline(lighting.get_first(-14), ApplyLighting);
            auto& settings = FixSettings();
            auto bSkipIntro = settings.Bool("MAIN.SkipIntro");

            // ControllerDirectInput's constructor spins on DIERR_OTHERAPPHASPRIO while
            // unfocused, preventing the main thread from pumping window messages.
            // Keep the initial Acquire; Update already retries it once per frame and
            // stops on failure, so focus can be acquired normally after background startup.
            auto pattern = hook::pattern("FF 51 1C 3D 05 00 07 80 74 ED 8B 95 ? ? ? ? 03 D2 03 D2"); // 0x6DDB9B + 8
            injector::MakeNOP(pattern.get_first(8), 2);

            if (bSkipIntro)
            {
                auto pattern = hook::pattern("0F 85 ? ? ? ? 6A ? 6A ? 6A ? 6A ? 68 ? ? ? ? E8 ? ? ? ? 83 C4 ? 5E");
                injector::MakeNOP(pattern.get_first(), 6); // Legal
                pattern = hook::pattern("E8 ? ? ? ? 83 C4 20 5F 5E C7 45");
                injector::MakeNOP(pattern.get_first(), 5); // Movies.
            }
            // Let LookTutorial_InputX reach the start screen's pressed check.
            // The separate skip poll overwrites controller confirm with Enter's state.
            pattern = hook::pattern("39 5C 24 18 74 11 D9 44 24 1C D8 1D ? ? ? ? DF E0 F6 C4 05 7A 0A");
            injector::WriteMemory<uint8_t>(pattern.get_first(21), 0xEB, true); // jp -> jmp

            if (settings.Bool("MAIN.SkipPressStart"))
            {
                // The game goes past the start screen by itself once Start has been pressed in the session;
                // treat it as pressed. Running the profile check inside the start screen state instead
                // repeats it afterwards, and the profile then fails to load.
                pattern = hook::pattern("74 07 C7 46 68 00 00 00 00");
                injector::MakeNOP(pattern.get_first(), 2);
            }

            // First pushed argument is MAX; the second call still supplies MIN.
            auto recoilPattern = hook::pattern("E8 ? ? ? ? 51 8B CE ? ? ? E8 ? ? ? ? 51 8B 0D ? ? ? ? ? ? ? E8 ? ? ? ? ? ? ? ? ? ? 8B 0D");
            injector::MakeCALL(recoilPattern.get_first(), GetBarrelCreepSideMax, true);
        };
    }
} Fixes;
