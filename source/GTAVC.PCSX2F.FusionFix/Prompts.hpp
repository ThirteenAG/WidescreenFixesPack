#pragma once
#include "Shared/Console/RenderWareButtons.hpp"
#include "Shared/Console/PCButtonArtwork.hpp"

namespace
{
    namespace prompts
    {
        namespace pad = console::padbuttons;
        using namespace console::stories;
        using Button = pad::Button;
        using Raster = console::rwbuttons::Raster;
        using Glyph = void(int, float, float);
        using Texture = console::rwbuttons::Texture;
        pcsx2::GameFunction<Raster*(int, int, int, int)> create;
        pcsx2::GameFunction<uint8_t*(Raster*, int, int)> lock;
        pcsx2::GameFunction<Raster*(Raster*)> unlock;
        pcsx2::GameFunction<void(Texture**, const console::Rect*, const uint32_t*)> drawIcon;
        pcsx2::GameFunction<Glyph> drawChar;
        pcsx2::GameCallback<Glyph> glyph;
        pcsx2::GameCallback<Print> help;
        pcsx2::GameCallback<Lookup> footer;
        struct Icon
        {
            Texture texture;
            const uint8_t* source;
        };
        Icon cache[48];
        Texture* tokens[4];
        bool active;
        console::Rect boxes[4];
        bool placed[4];
        constexpr char16_t markers[] = u"@%&#";

        Texture* Picture(const uint8_t* data, unsigned width, unsigned content)
        {
            // Use RenderWare-owned pixels. The sprite draw only reads the
            // raster pointer. The cache stays valid across frontend opens.
            constexpr int side = 32;
            for (auto& icon : cache)
            {
                if (icon.source == data)
                    return &icon.texture;
                if (icon.source)
                    continue;
                auto& raster = icon.texture.raster;
                if (!raster)
                    raster = create(side, side, 32, 0x504);
                if (!raster)
                    return nullptr;
                auto pixels = lock(raster, 0, 5);
                if (!pixels)
                    return nullptr;
                const int stride = raster->stride;
                if (stride < 4 * side || stride > 4096)
                {
                    unlock(raster);
                    return nullptr;
                }
                for (unsigned y = 0; y < side; ++y)
                {
                    auto line = pixels + y * stride;
                    for (unsigned x = 0; x < side; ++x)
                    {
                        const unsigned i = data[(2 * y + 1) * width + (x * content + content / 2) / side];
                        const unsigned index = (i & ~24u) | ((i & 8) << 1) | ((i & 16) >> 1);
                        std::memcpy(line + 4 * x, data + width * 64 + index * 4, 4);
                    }
                }
                unlock(raster);
                icon.source = data;
                return &icon.texture;
            }
            return nullptr;
        }

        Texture* Resolve(Button button, uint8_t key)
        {
            if (vc::lastKeyboard)
            {
                const auto* art = console::pcbuttons::Find(key);
                return art ? Picture(art->data, art->width, art->contentWidth) : nullptr;
            }
            const int family = console::rwbuttons::Family(iconFamily);
            return family < 0 ? nullptr : Picture(pad::artwork[family][unsigned(button)], 64, 64);
        }

        void Character(int code, float x, float y)
        {
            if (active)
            {
                for (unsigned i = 0; i < 4; ++i)
                {
                    if (code != markers[i] - 32 || !tokens[i])
                        continue;
                    const float h = Menu() ? 14.0f : 17.0f;
                    const float w = h * 640 / (448 * nativeAspect);
                    boxes[i] = { x, y + h, x + w, y };
                    placed[i] = true;
                    return;
                }
            }
            drawChar(code, x, y);
        }

        bool Starts(const char16_t* text, const char16_t* prefix)
        {
            while (*prefix)
                if (*text++ != *prefix++)
                    return false;
            return true;
        }

        bool Contains(const char16_t* text, const char16_t* part)
        {
            for (; *text; ++text)
                if (Starts(text, part))
                    return true;
            return false;
        }

        void Help(const char16_t* text, float x, float y)
        {
            if (!text || !*text || *reinterpret_cast<const uint16_t*>(vc::pad + 0x6A))
                return print(text, x, y);
            // A driving tutorial can remain visible after dismounting.
            const bool drive = vc::vehicle() != 0 || Contains(text, u"handbrake") ||
                Contains(text, u"accelerate") || Contains(text, u"brake");
            const bool zoom = Contains(text, u"zoom");
            const bool target = Contains(text, u"target");
            const bool swap = vc::modern && !vc::lastKeyboard;
            const bool acceleration = drive && Contains(text, u"accelerate");
            const bool reverse = drive && Contains(text, u"brake");
            const bool fire = !drive && (Contains(text, u"fire") || Contains(text, u"attack"));
            struct Match { const char16_t* token; Action action; Button button; const char* replacement; };
            const Match map[] = {
                { u"~x~/", acceleration ? Accelerate : zoom ? ZoomOut : Sprint, swap && acceleration ? Button::R2 : Button::Cross, swap && acceleration ? "R2" : nullptr },
                { u"~q~*", reverse ? Brake : zoom ? ZoomIn : Jump, swap && reverse ? Button::L2 : Button::Square, swap && reverse ? "L2" : nullptr },
                { u"~t~\"", EnterVehicle, Button::Triangle, nullptr },
                { u"~o~|", drive ? VehicleFire : Attack, swap && fire ? Button::R2 : Button::Circle, swap && fire ? "R2" : nullptr },
                { u"L1", drive ? NextRadio : Phone, Button::L1, nullptr },
                { u"R1", drive ? Handbrake : Aim, swap && !drive ? Button::L2 : Button::R1, swap && !drive ? "L2" : nullptr },
                { u"L2", drive ? LookLeft : target ? PrevTarget : PrevWeapon, swap ? (drive ? Button::Square : Button::R1) : Button::L2, swap ? (drive ? "Square" : "R1") : nullptr },
                { u"R2", drive ? LookRight : target ? NextTarget : NextWeapon, swap ? (drive ? Button::Cross : Button::Circle) : Button::R2, swap ? (drive ? "Cross" : "Circle") : nullptr },
                { u"L3", drive ? Horn : Crouch, Button::L3, nullptr },
                { u"R3", drive ? Mission : LookBehind, Button::R3, nullptr },
                { u"SELECT", Camera, Button::Select, nullptr }
            };
            static char16_t buffer[256];
            unsigned used = 0, count = 0;
            std::memset(tokens, 0, sizeof(tokens));
            for (auto p = text; *p; )
            {
                if (used > 225)
                    return print(text, x, y);
                const Match* match = nullptr;
                for (const auto& item : map)
                    if (Starts(p, item.token)) { match = &item; break; }
                if (!match || count == 4)
                {
                    buffer[used++] = *p++;
                    continue;
                }
                auto key = vc::bindings.primary(match->action);
                const auto icon = Resolve(match->button, key);
                if (icon)
                {
                    tokens[count] = icon;
                    buffer[used++] = markers[count++];
                    buffer[used++] = ' ';
                }
                else
                {
                    char name[24]{};
                    if (vc::lastKeyboard)
                        KeyText(key, name);
                    auto label = vc::lastKeyboard ? name : match->replacement;
                    if (!label)
                    {
                        buffer[used++] = *p++;
                        continue;
                    }
                    while (*label) buffer[used++] = *label++;
                }
                for (auto word = match->token; *word; ++word) ++p;
            }
            buffer[used] = 0;
            flushText();
            std::memset(placed, 0, sizeof(placed));
            helpMessage = true;
            active = true;
            print(buffer, x, y);
            flushText();
            active = false;
            // A sprite changes the active raster, so submit only after the
            // game has finished the entire font bank.
            const uint32_t white = 0xFFFFFFFF;
            for (unsigned i = 0; i < count; ++i)
                if (placed[i])
                    drawIcon(&tokens[i], &boxes[i], &white);
            helpMessage = false;
        }

        pcsx2::GameCallback<Print> footerPrint;
        Texture* footerIcon;

        void PrintFooter(const char16_t* text, float x, float y)
        {
            if (footerIcon)
            {
                const uint32_t white = 0xFFFFFFFF;
                const console::Rect box{ x - 20, y + 11, x - 8, y };
                drawIcon(&footerIcon, &box, &white);
                footerIcon = nullptr;
                print(u"-", x, y);
            }
            else
                print(text, x, y);
        }

        const char16_t* Footer(uintptr_t object, const char* key)
        {
            const bool select = !std::strcmp(key, "FEI_BTX");
            const bool back = !std::strcmp(key, "FEI_BTT");
            footerIcon = Resolve(select ? Button::Cross : back ? Button::Triangle : Button::Start,
                select ? code::enter : back ? code::back : vc::bindings.primary(Pause));
            if (vc::lastKeyboard)
            {
                if (!std::strcmp(key, "FEI_BTX")) return u"Enter -";
                if (!std::strcmp(key, "FEI_BTT")) return u"Backspace -";
                if (!std::strcmp(key, "FEI_STA"))
                {
                    static char16_t label[32];
                    char name[24];
                    KeyText(vc::bindings.primary(Pause), name);
                    auto out = label;
                    for (auto s = name; *s; ++s) *out++ = *s;
                    *out++ = ' ';
                    *out++ = '-';
                    *out = 0;
                    return label;
                }
            }
            else if (iconFamily != 2)
            {
                if (!std::strcmp(key, "FEI_BTX")) return iconFamily == 3 ? u"B -" : u"A -";
                if (!std::strcmp(key, "FEI_BTT")) return iconFamily == 3 ? u"X -" : u"Y -";
            }
            return lookup(object, key);
        }

        pcsx2::GameCallback<Lookup> diagramLookup;
        pcsx2::GameCallback<Print> diagramPrint;
        Texture* diagramIcon;

        const char16_t* DiagramLabel(uintptr_t object, const char* key)
        {
            // These call sites belong to configuration one. Keep the
            // physical button at its original position on the drawing.
            struct Assignment
            {
                const char* original;
                Button button;
                Action classic;
                const char* replacement;
                Action modern;
            };
            static constexpr Assignment labels[] = {
                { "FEC_CWL", Button::L2, PrevWeapon, "FEC_TAR", Aim },
                { "FEC_TAR", Button::R1, Aim, "FEC_CWL", PrevWeapon },
                { "FEC_CWR", Button::R2, NextWeapon, "FEC_ATT", Attack },
                { "FEC_ATT", Button::Circle, Attack, "FEC_CWR", NextWeapon },
                { "FEC_LL", Button::L2, LookLeft, "FEC_BRA", Brake },
                { "FEC_BRA", Button::Square, Brake, "FEC_LL", LookLeft },
                { "FEC_LR", Button::R2, LookRight, "FEC_ACC", Accelerate },
                { "FEC_ACC", Button::Cross, Accelerate, "FEC_LR", LookRight },
                { "FEC_JUM", Button::Square, Jump, nullptr, Jump },
                { "FEC_RUN", Button::Cross, Sprint, nullptr, Sprint },
                { "FEC_ENV", Button::Triangle, EnterVehicle, nullptr, EnterVehicle },
                { "FEC_EXV", Button::Triangle, EnterVehicle, nullptr, EnterVehicle },
                { "FEC_HAB", Button::R1, Handbrake, nullptr, Handbrake },
                { "FEC_RSC", Button::L1, NextRadio, nullptr, NextRadio },
                { "FEC_FIR", Button::Circle, VehicleFire, nullptr, VehicleFire }
            };
            diagramIcon = nullptr;
            if (vc::lastKeyboard)
            {
                struct StickLabel { const char* key; Button button; Action action; const char* label; };
                constexpr StickLabel sticks[] = {
                    { "FEC_CR3", Button::L3, Crouch, "FEC_CRO" },
                    { "FEC_HO3", Button::L3, Horn, "FEC_HOR" },
                    { "FEC_LB4", Button::R3, LookBehind, "FEC_LBA" },
                    { "FEC_SM3", Button::R3, Mission, "FEC_SMT" }
                };
                for (const auto& entry : sticks)
                    if (!std::strcmp(key, entry.key))
                    {
                        diagramIcon = Resolve(entry.button, vc::bindings.primary(entry.action));
                        return lookup(object, entry.label);
                    }
            }
            for (const auto& entry : labels)
            {
                if (std::strcmp(key, entry.original))
                    continue;
                diagramIcon = Resolve(entry.button, vc::bindings.primary(vc::modern ? entry.modern : entry.classic));
                if (vc::modern && entry.replacement)
                    key = entry.replacement;
                break;
            }
            return lookup(object, key);
        }

        void DiagramText(const char16_t* text, float x, float y)
        {
            if (diagramIcon)
            {
                const uint32_t white = 0xFFFFFFFF;
                const float left = x < 320 ? x + 3 : x - 15;
                const console::Rect box{ left, y + 11, left + 12, y };
                drawIcon(&diagramIcon, &box, &white);
                diagramIcon = nullptr;
            }
            print(text, x, y);
        }

        void InstallDiagram()
        {
            struct Pair { uintptr_t get, draw; };
            constexpr Pair pairs[] = {
                { 0x26A74C, 0x26A768 }, { 0x26A924, 0x26A948 },
                { 0x26B668, 0x26B684 }, { 0x26B7F4, 0x26B818 },
                { 0x26A614, 0x26A630 }, { 0x26A644, 0x26A660 }, { 0x26A720, 0x26A73C },
                { 0x26A7AC, 0x26A7C8 }, { 0x26A7D8, 0x26A7F4 }, { 0x26A818, 0x26A834 },
                { 0x26A844, 0x26A860 }, { 0x26A874, 0x26A890 }, { 0x26A8A0, 0x26A8BC },
                { 0x26A8CC, 0x26A8E8 }, { 0x26B3C0, 0x26B3DC }, { 0x26B3F0, 0x26B40C },
                { 0x26B41C, 0x26B438 }, { 0x26B484, 0x26B4A0 }, { 0x26B4C8, 0x26B4E4 },
                { 0x26B514, 0x26B528 }, { 0x26B6C8, 0x26B6E4 }, { 0x26B6F4, 0x26B710 },
                { 0x26B720, 0x26B73C }, { 0x26B76C, 0x26B788 }, { 0x26B79C, 0x26B7B8 },
                { 0x26B828, 0x26B844 }
            };
            for (auto pair : pairs)
                if (!Calls(pair.get, 0x1964F0) || !Calls(pair.draw, 0x2D6250))
                    return;
            if (diagramLookup.bind(DiagramLabel) != PCSX2_HOOK_OK ||
                diagramPrint.bind(DiagramText) != PCSX2_HOOK_OK)
                return;
            for (auto pair : pairs)
            {
                injector::MakeCALL(pair.get, diagramLookup.address());
                injector::MakeCALL(pair.draw, diagramPrint.address());
            }
        }

        void Install()
        {
            constexpr uintptr_t sites[] = { 0x265468, 0x2654A4, 0x2654DC, 0x2657EC, 0x265838, 0x26586C };
            constexpr uintptr_t labels[] = { 0x265480, 0x2654B4, 0x2654EC, 0x2657FC, 0x265850, 0x265880 };
            for (auto site : labels)
                if (!Calls(site, 0x2D6250))
                    return;
            for (auto site : sites)
                if (!Calls(site, 0x1964F0))
                    return;
            if (!Calls(0x2DC864, 0x2D6250) || !Calls(0x2D7128, 0x2D7290) ||
                !Calls(0x131394, 0x3B3728) || !Calls(0x2D7FE0, 0x2DF630) ||
                *reinterpret_cast<uint32_t*>(0x3B3C70) != 0x30A300FF ||
                *reinterpret_cast<uint32_t*>(0x3B3CB0) != 0x27BDFFE0)
                return;
            if (drawChar.bind(0x2D7290) != PCSX2_HOOK_OK || glyph.bind(Character) != PCSX2_HOOK_OK ||
                help.bind(Help) != PCSX2_HOOK_OK || footer.bind(Footer) != PCSX2_HOOK_OK)
                return;
            if (footerPrint.bind(PrintFooter) != PCSX2_HOOK_OK)
                return;
            for (auto site : labels)
                injector::MakeCALL(site, footerPrint.address());
            create.bind(0x3B3728);
            lock.bind(0x3B3C70);
            unlock.bind(0x3B3CB0);
            drawIcon.bind(0x2DF630);
            InstallDiagram();
            injector::MakeCALL(0x2DC864, help.address());
            injector::MakeCALL(0x2D7128, glyph.address());
            for (auto site : sites)
                injector::MakeCALL(site, footer.address());
        }
    }
}
