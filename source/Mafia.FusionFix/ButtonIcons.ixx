module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"
#include <atomic>
#include <fstream>

export module ButtonIcons;

import ComVars;
import Controller;
import PostFX;

// Pad button icons in the controls menu, drawn from Mafia.FusionFix/buttons.dds
export namespace MafiaIcons
{
    std::atomic<bool> iconFamilyChanged{ true };
    SafetyHookInline nameHook, measureHook, drawHook;
    IDirect3DDevice9* textureDevice = nullptr;
    IDirect3DTexture9* texture = nullptr;
    DWORD lastAttempt = 0;
    constexpr unsigned char marker = 0x1F;
    size_t fontBanks = 0; // Offset of the first font in the font object

    std::atomic<bool> atlasAvailable{ false };

    void ReleaseAtlas()
    {
        atlasAvailable.store(false);
        if (texture) texture->Release();
        texture = nullptr;
        textureDevice = nullptr;
        lastAttempt = 0;
    }

    void UpdateAtlas()
    {
        auto device = GetDevice9();
        if (device != textureDevice)
        {
            ReleaseAtlas();
            textureDevice = device;
        }
        if (!device || texture) return;
        const auto now = GetTickCount();
        if (lastAttempt && now - lastAttempt < 1000) return;
        lastAttempt = now;
        auto path = GetThisModulePath() / L"Mafia.FusionFix" / L"buttons.dds";
        std::ifstream file(path, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        constexpr uint32_t width = 512, height = 1024;
        if (data.size() != 128 + width * height || std::memcmp(data.data(), "DDS ", 4) ||
            *reinterpret_cast<const uint32_t*>(data.data() + 12) != height ||
            *reinterpret_cast<const uint32_t*>(data.data() + 16) != width ||
            std::memcmp(data.data() + 84, "DXT5", 4)) return;
        if (FAILED(device->CreateTexture(width, height, 1, 0, D3DFMT_DXT5, D3DPOOL_MANAGED, &texture, nullptr))) return;
        D3DLOCKED_RECT lock{};
        if (FAILED(texture->LockRect(0, &lock, nullptr, 0)))
        {
            texture->Release(); texture = nullptr;
            return;
        }
        for (uint32_t row = 0; row < height / 4; ++row)
            std::memcpy(static_cast<uint8_t*>(lock.pBits) + row * lock.Pitch, data.data() + 128 + row * width * 4, width * 4);
        if (FAILED(texture->UnlockRect(0)))
        {
            texture->Release();
            texture = nullptr;
            return;
        }
        atlasAvailable.store(true);
    }

    struct Label
    {
        std::string plain;
        std::vector<std::pair<size_t, unsigned int>> icons;
    };

    Label Parse(const char* text, const char* end)
    {
        Label result;
        if (!text) return result;
        const auto start = reinterpret_cast<uintptr_t>(text);
        const auto limit = reinterpret_cast<uintptr_t>(end);
        const size_t bound = limit > start ? std::min<size_t>(limit - start, 4096) : 4096;
        const size_t length = strnlen(text, bound);
        result.plain.assign(text, length);
        for (size_t index = 0; index + 2 < length; ++index)
        {
            const unsigned int code = static_cast<unsigned char>(text[index + 1]);
            if (static_cast<unsigned char>(text[index]) != marker || static_cast<unsigned char>(text[index + 2]) != marker || code < 'A' || code >= 'A' + 27) continue;
            const auto icon = code - 'A';
            result.icons.emplace_back(index, icon);
            result.plain.replace(index, 3, 3, ' ');
            index += 2;
        }
        return result;
    }

    // The icon of a pad binding (buttons, D-pad, stick axes); 27 when there's none
    unsigned int Icon(const MafiaPad::Binding& binding)
    {
        if (binding.type != 3) return 27;
        const auto button = binding.code;
        if (button >= 0x100 && button < 0x10C)
        {
            constexpr unsigned int buttons[] = { 0, 1, 2, 3, 4, 5, 6, 7, 10, 11, 8, 9 };
            return buttons[button - 0x100];
        }
        if (button >= 0x200)
        {
            switch (button & 0xF)
            {
                case 1: return 12;
                case 2: return 15;
                case 4: return 13;
                case 8: return 14;
                default: return 16;
            }
        }
        switch (button)
        {
            case 0: return 21;
            case 1: return 20;
            case 2: return 7;
            case 5: return 6;
            case 3: return 26;
            case 4: return 25;
        }
        return 27;
    }

    const std::array<std::array<char, 4>, 27>& Labels()
    {
        static const auto labels = []()
        {
            std::array<std::array<char, 4>, 27> values{};
            for (unsigned int index = 0; index < values.size(); ++index)
                values[index] = { static_cast<char>(marker), static_cast<char>('A' + index), static_cast<char>(marker), 0 };
            return values;
        }();
        return labels;
    }

    const char* __fastcall Name(uintptr_t object, void*, uintptr_t binding)
    {
        if (!binding || !atlasAvailable.load()) return nameHook.unsafe_thiscall<const char*>(object, binding);
        const auto original = binding;
        const auto mapped = MafiaPad::ForBinding(binding);
        if (mapped) binding = reinterpret_cast<uintptr_t>(mapped);
        else if (MafiaPad::ActiveLayout() && Field<uint16_t>(original, 4) == 3) return "";
        if (Field<uint16_t>(binding, 4) != 3) return nameHook.unsafe_thiscall<const char*>(object, original);
        const unsigned int icon = Icon(*reinterpret_cast<const MafiaPad::Binding*>(binding));
        if (icon >= 27) return nameHook.unsafe_thiscall<const char*>(object, original);
        if (mapped && Field<uint16_t>(original, 4) != 3)
        {
            static std::array<std::string, MafiaPad::ActionCount> combined;
            const auto index = (original - MafiaPad::profileBindings) / sizeof(MafiaPad::Binding);
            const char* native = nameHook.unsafe_thiscall<const char*>(object, original);
            combined[index] = native && *native ? std::string(native).substr(0, 96) + " / " : "";
            combined[index] += Labels()[icon].data();
            return combined[index].c_str();
        }
        return Labels()[icon].data();
    }

    // Tutorial hints that name the default keys: the keys become the pad buttons of the same actions while the pad
    // is the device used last. Ids from the text database; "(Default: ...)" or "Action: key" in every language.
    struct Hint
    {
        uint32_t id;
        bool afterColon;
        std::array<MafiaPad::Action, 2> actions;
    };
    using enum MafiaPad::Action;
    constexpr Hint hints[] =
    {
        { 21930000, false, { Forwards, Forwards } }, { 21930002, false, { Jump, Jump } },
        { 21930004, false, { Use, Use } }, { 21930007, false, { Inventory, Inventory } },
        { 21930008, false, { Fire, Fire } }, { 21930009, false, { Reload, Reload } },
        { 21930010, false, { NextWeapon, PreviousWeapon } }, { 21930011, false, { HideWeapon, HideWeapon } },
        { 21930013, false, { DropWeapon, DropWeapon } }, { 21930020, true, { Accelerate, Accelerate } },
        { 21930021, true, { Brake, Brake } }, { 21930022, true, { SteerLeft, SteerLeft } },
        { 21930023, true, { SteerRight, SteerRight } }, { 21930024, true, { Handbrake, Handbrake } },
        { 21930025, false, { ManualGears, ManualGears } }, { 21930030, false, { Horn, Horn } },
        { 21930032, false, { Crouch, Left } }, { 21930040, false, { Objectives, Objectives } },
        { 21930041, false, { GearUp, GearDown } }, { 21930043, false, { SpeedLimiter, SpeedLimiter } },
    };
    struct HintText
    {
        std::string original;
        std::array<unsigned int, 2> icons{ 27, 27 };
        std::array<char, 1024> text{};
    };
    std::array<HintText, std::size(hints)> hintTexts;

    // Menu and screen lines that name the menu keys ("Enter-Select, Esc-Exit", "Press a key to continue"): the keys
    // become the pad's menu buttons (A accept, B back, X the inventory's drop and the car viewer's mode, Back the race
    // results' hide, Start pause, the D-pad) while the pad is the device used last
    struct KeyLine
    {
        uint32_t id;
        std::array<std::pair<const char*, unsigned int>, 2> keys;
        int screenKey = 0; // the key X stands for on the line's screen, when it isn't the default one
    };
    // Instead of a key's name, which is translated: the key in front of the hyphen of each "Key-Action" part
    constexpr const char* hyphenKey = "-";
    constexpr int DropKey = 45;
    constexpr KeyLine keyLines[] =
    {
        { 154, { { { hyphenKey, 0 }, { hyphenKey, 2 } } }, DropKey }, { 163, { { { hyphenKey, 0 }, { hyphenKey, 2 } } }, DropKey },
        { 177, { { { hyphenKey, 0 }, { hyphenKey, 1 } } } },
        { 559, { { { "H", 2 }, { nullptr, 0 } } } }, { 560, { { { "Cursor", 16 }, { "H", 2 } } } },
        { 718, { { { "<ESC>", 11 }, { nullptr, 0 } } } }, { 719, { { { "<F2>", 10 }, { nullptr, 0 } } } },
        { 1102, { { { "a key", 0 }, { nullptr, 0 } } } }, { 1107, { { { "a key", 0 }, { nullptr, 0 } } } },
    };
    struct KeyLineText
    {
        std::string original;
        bool pad = false;
        std::array<char, 512> text{};
    };
    std::array<KeyLineText, std::size(keyLines)> keyLineTexts;

    // The game copies a message line's text when it shows the line. The copy of a line that names keys is only a
    // reference (the marker and the number of the text), so drawing finds the text for the device used last.
    constexpr char lineMarker = 0x1E;
    SafetyHookInline addLineHook;
    const char* LineText(size_t line)
    {
        return line < hintTexts.size() ? hintTexts[line].text.data() : keyLineTexts[line - hintTexts.size()].text.data();
    }

    const char* Shown(const char* text)
    {
        if (!text) return text;
        if (*text == lineMarker) return LineText(text[1] - 'A');
        // A saved pad assignment ("Joy0 / button / +") has no effect with a layout: only the layout's button is shown
        if (MafiaPad::ActiveLayout() && atlasAvailable.load() && !std::strncmp(text, "Joy", 3) &&
            text[3] >= '0' && text[3] <= '9' && !std::strncmp(text + 4, " / ", 3))
        {
            const char* icon = std::strchr(text, marker);
            return icon ? Labels()[icon[1] - 'A'].data() : "";
        }
        return text;
    }

    void __fastcall AddLine(void* hud, void*, const char* text, uint32_t color)
    {
        for (size_t line = 0; line < hintTexts.size() + keyLineTexts.size(); ++line)
        {
            if (text != LineText(line)) continue;
            const char reference[] = { lineMarker, static_cast<char>('A' + line), 0 };
            return addLineHook.unsafe_thiscall<void>(hud, reference, color);
        }
        addLineHook.unsafe_thiscall<void>(hud, text, color);
    }

    double __fastcall Measure(void* fonts, void*, const char* text, float height, unsigned int font, const char* end)
    {
        if (const char* shown = Shown(text); shown != text)
        {
            text = shown;
            end = nullptr;
        }
        if (!text || !std::strchr(text, marker))
            return measureHook.unsafe_thiscall<double>(fonts, text, height, font, end);
        auto label = Parse(text, end);
        return measureHook.unsafe_thiscall<double>(fonts, label.plain.c_str(), height, font, nullptr);
    }

    struct Vertex
    {
        float x, y, z, rhw;
        uint32_t color;
        float u, v;
    };

    void DrawIcons(const std::vector<Vertex>& vertices)
    {
        if (vertices.empty() || !texture) return;
        IDirect3DStateBlock9* state = nullptr;
        auto device = textureDevice;
        if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &state))) return;
        device->SetVertexShader(nullptr);
        device->SetPixelShader(nullptr);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        device->SetRenderState(D3DRS_ZENABLE, FALSE);
        device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_LIGHTING, FALSE);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
        device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetTexture(0, texture);
        for (auto [state, value] : { std::pair{ D3DTSS_COLOROP, DWORD(D3DTOP_SELECTARG1) },
            { D3DTSS_COLORARG1, DWORD(D3DTA_TEXTURE) }, { D3DTSS_COLORARG2, DWORD(D3DTA_DIFFUSE) },
            { D3DTSS_ALPHAOP, DWORD(D3DTOP_MODULATE) }, { D3DTSS_ALPHAARG1, DWORD(D3DTA_TEXTURE) },
            { D3DTSS_ALPHAARG2, DWORD(D3DTA_DIFFUSE) } })
            device->SetTextureStageState(0, state, value);
        device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, static_cast<UINT>(vertices.size() / 3), vertices.data(), sizeof(Vertex));
        state->Apply();
        state->Release();
    }

    double __fastcall Draw(float* fonts, void*, const char* text, float x, float y, float width, float height,
        uint32_t color, unsigned char flags, unsigned int font, const char* end)
    {
        for (size_t index = 0; index < keyLineTexts.size(); ++index)
            if (keyLines[index].screenKey && text == keyLineTexts[index].text.data()) MafiaPad::screenKey = keyLines[index].screenKey;
        if (const char* shown = Shown(text); shown != text)
        {
            text = shown;
            end = nullptr;
        }
        if (!text || font >= 4 || !std::strchr(text, marker))
            return drawHook.unsafe_thiscall<double>(fonts, text, x, y, width, height, color, flags, font, end);
        auto label = Parse(text, end);
        const auto result = drawHook.unsafe_thiscall<double>(fonts, label.plain.c_str(), x, y, width, height, color, flags, font, nullptr);
        const auto bank = fonts + fontBanks / sizeof(float) + 1031 * font;
        const float size = height * bank[2];
        const auto measure = [&](const char* string)
        {
            return static_cast<float>(measureHook.unsafe_thiscall<double>(fonts, string, size, font, nullptr));
        };
        const float total = measure(label.plain.c_str());
        float scale = 1.0f;
        if (flags & 2) x += (width - total) * 0.5f;
        else if (flags & 4) x += width - total;
        else
        {
            if (flags & 8) x += height * 0.5f;
            if ((flags & 0x10) && total > 0)
                scale = std::min(1.0f, std::max(0.0f, width - ((flags & 8) ? height : 0.0f)) / total);
        }
        static int family = 0;
        if (iconFamilyChanged.exchange(false))
            family = std::clamp(std::atoi(FixSettings().Get("MAIN.GamepadIcons").c_str()), 1, 3) - 1;
        // Dark text stands on paper, where the Xbox set's light shapes don't show: the atlas has dark ones after the sets
        const bool onPaper = std::max({ color & 0xFF, color >> 8 & 0xFF, color >> 16 & 0xFF }) < 0x80;
        const int set = family == 0 && onPaper ? 3 : family;
        std::vector<Vertex> vertices;
        for (auto [position, icon] : label.icons)
        {
            const float advance = measure(label.plain.substr(0, position).c_str()) - measure("");
            const float cellWidth = size * 0.9f * scale;
            const float side = std::min(size, cellWidth);
            const float left = x + advance * scale + (cellWidth - side) * 0.5f - 0.5f;
            const float top = y - height * bank[6] + (size - side) * 0.5f - 0.5f;
            const float u = static_cast<float>(icon % 8) / 8.0f;
            const float v = static_cast<float>(set * 4 + icon / 8) / 16.0f;
            Vertex tl{ left, top, 0, 1, color, u, v }, tr = tl, bl = tl, br = tl;
            tr.x = br.x = left + side;
            bl.y = br.y = top + side;
            tr.u = br.u = u + 1.0f / 8.0f;
            bl.v = br.v = v + 1.0f / 16.0f;
            for (auto vertex : { tl, tr, bl, tr, br, bl }) vertices.push_back(vertex);
        }
        DrawIcons(vertices);
        return result;
    }

    void RefreshKeyLine(size_t index, bool textChanged = false)
    {
        auto& entry = keyLineTexts[index];
        const bool pad = MafiaPad::padLastUsed && atlasAvailable.load();
        if (!textChanged && pad == entry.pad) return;
        entry.pad = pad;
        std::string text = entry.original;
        if (pad)
        {
            size_t part = 0;
            for (const auto& [key, icon] : keyLines[index].keys)
            {
                if (!key) continue;
                if (key == hyphenKey)
                {
                    const auto hyphen = text.find('-', part);
                    if (hyphen == std::string::npos) break;
                    const auto last = text.find_last_not_of(' ', hyphen - 1);
                    text.replace(part, last + 1 - part, Labels()[icon].data());
                    const auto comma = text.find(", ", part);
                    if (comma == std::string::npos) break;
                    part = comma + 2;
                    continue;
                }
                const auto at = text.find(key);
                if (at != std::string::npos) text.replace(at, std::strlen(key), Labels()[icon].data());
            }
        }
        const size_t length = std::min(text.size(), entry.text.size() - 1);
        std::memcpy(entry.text.data(), text.data(), length);
        entry.text[length] = 0;
    }
    SafetyHookInline textHook, optionalTextHook;
    void RefreshHint(size_t index, bool textChanged = false)
    {
        auto& entry = hintTexts[index];
        std::array<unsigned int, 2> current{ 27, 27 };
        if (MafiaPad::padLastUsed && atlasAvailable.load())
        {
            for (size_t i = 0; i < current.size(); ++i)
            {
                const auto action = hints[index].actions[i];
                if (i && action == hints[index].actions[i - 1]) continue;
                if (const auto* binding = MafiaPad::PadBinding(action))
                    current[i] = Icon(*binding);
            }
        }
        if (!textChanged && current == entry.icons) return;
        entry.icons = current;
        std::string text = entry.original;
        std::string icons;
        for (auto icon : current)
        {
            if (icon >= 27) continue;
            if (!icons.empty()) icons += " / ";
            icons += Labels()[icon].data();
        }
        if (!icons.empty())
        {
            if (hints[index].afterColon)
            {
                const auto colon = text.rfind(':');
                if (colon != std::string::npos) text = text.substr(0, colon + 1) + " " + icons;
            }
            else
            {
                const auto open = text.rfind('(');
                const auto close = open == std::string::npos ? open : text.find(')', open);
                if (close != std::string::npos) text = text.substr(0, open + 1) + icons + text.substr(close);
            }
        }
        const size_t length = std::min(text.size(), entry.text.size() - 1);
        std::memcpy(entry.text.data(), text.data(), length);
        entry.text[length] = 0;
    }

    template<SafetyHookInline& Hook> const char* __fastcall Text(void* database, void*, uint32_t id)
    {
        const char* text = Hook.unsafe_thiscall<const char*>(database, id);
        if (!text || !*text) return text;
        for (size_t index = 0; index < std::size(hints); ++index)
        {
            if (hints[index].id != id) continue;
            auto& entry = hintTexts[index];
            const bool changed = entry.original != text;
            if (changed) entry.original = text;
            RefreshHint(index, changed);
            return entry.text.data();
        }
        for (size_t index = 0; index < std::size(keyLines); ++index)
        {
            if (keyLines[index].id != id) continue;
            auto& entry = keyLineTexts[index];
            const bool changed = entry.original != text;
            if (changed) entry.original = text;
            RefreshKeyLine(index, changed);
            return entry.text.data();
        }
        return text;
    }

    // A visible hint retains its buffer across device and binding changes.
    void Tick()
    {
        UpdateAtlas();
        for (size_t index = 0; index < hintTexts.size(); ++index)
            if (!hintTexts[index].original.empty()) RefreshHint(index);
        for (size_t index = 0; index < keyLineTexts.size(); ++index)
            if (!keyLineTexts[index].original.empty()) RefreshKeyLine(index);
    }

    void Install()
    {
        auto name = hook::pattern("53 55 8B 6C 24 0C 33 C0 56 8B F1 85 ED 0F 84 ? ? ? ? 8D 9E ? ? ? ? 57 B9 08 00 00 00 8B FB F3 AB 66 8B 45 04");
        if (name.empty()) // 1.0
            name = hook::pattern("56 57 8B 7C 24 0C 33 C0 85 FF 0F 84 ? ? ? ? 66 8B 47 04 83 F8 03 0F 87 ? ? ? ? FF 24 85 ? ? ? ? 33 C0 8A 47 06 3D DD 00 00 00");
        auto draw = hook::pattern("B8 E4 38 00 00 E8 ? ? ? ? 53 8B 9C 24 EC 38 00 00 85 DB 89 8C 24 9C 00 00 00");
        auto measure = hook::pattern("56 8B 74 24 08 85 F6 75 0A D9 05 ? ? ? ? 5E C2 10 00 8B 44 24 10 53 8B D0 57 C1 E2 07 03 D0");
        // The glyph height, bank[2], as the text drawing reads it
        auto glyphHeight = hook::pattern("D8 4E ? A8 06 D9 5C 24 14");
        if (!glyphHeight.empty())
            fontBanks = *glyphHeight.get_first<uint8_t>(2) - 2 * sizeof(float);
        else // 1.0 keeps other data in front of the fonts
            fontBanks = *hook::pattern("D8 8E ? ? ? ? A8 06 D9 5C 24 14").get_first<uint32_t>(2) - 2 * sizeof(float);
        measureHook = safetyhook::create_inline(measure.get_first(), Measure);
        drawHook = safetyhook::create_inline(draw.get_first(), Draw);
        nameHook = safetyhook::create_inline(name.get_first(), Name);
        auto addLine = hook::pattern("53 8B 5C 24 08 56 8B F1 85 DB 74 73 8B 8E ? ? ? ? 33 D2 83 F9 05 57 72 18");
        addLineHook = safetyhook::create_inline(addLine.get_first(), AddLine);
        // The text database lookups: the empty-string and the null-returning one
        auto text = hook::pattern("8B 51 04 B8 00 10 00 00 3B C2 76 0C D1 E8 75 F8 B8 ? ? ? ? C2 04 00");
        auto optionalText = hook::pattern("8B 51 04 B8 00 10 00 00 3B C2 76 09 D1 E8 75 F8 33 C0 C2 04 00");
        textHook = safetyhook::create_inline(text.get_first(), Text<textHook>);
        optionalTextHook = safetyhook::create_inline(optionalText.get_first(), Text<optionalTextHook>);
        WFP::onBeforeReset() += &ReleaseAtlas;
        FixSettings().OnChange("MAIN.GamepadIcons", []() { iconFamilyChanged.store(true); });
        FixSettings().Availability("MAIN.GamepadIcons", [](std::string_view value)
        {
            return value == "0" || atlasAvailable.load();
        });
    }
}
