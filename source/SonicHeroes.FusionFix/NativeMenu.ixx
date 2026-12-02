module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "PluginsIcon.hpp"
#include "Shared/RWGTA/FixMenu.hpp"
#include "Shared/RainDroplets.hpp"
#include <commctrl.h>
#include <windowsx.h>
#pragma comment(lib, "comctl32.lib")

export module NativeMenu;

import ComVars;
import Canvas;
import Windowed;

// The Plugins page: a fourth hexagon, Plugins, on the Options screen, below Game Data on the line of the others. It
// opens a page laid out like the game's Language Setting: Plugins in the title bar, the hexagon in the corner, the
// page's name on the red tag, the rows as the game's selection bars with its menu font (the chosen bar lit and marked
// by the red arrows) and the help in the game's message window below. Everything is drawn with the game's own textures,
// font and 2D renderer right after the Options screen; it moves, accepts and goes back with the game's pad input
// (keyboard and pads alike) and its sounds. The pause menu has no Options: its Setting holds the camera mode and the
// pad buttons only.
namespace SonicMenu
{
    constexpr int Ours = 6;                 // the Plugins entry in the Options list (the game's entries are 1 to 5)
    constexpr int SelectState = 6;          // the Options screen's state that chooses a hexagon
    constexpr int HelpState = 4, SaveState = 12;
    constexpr int IdleState = 19;           // a state the Options screen doesn't handle
    constexpr size_t Slots = 6;
    constexpr uint32_t Up = 0x1000010, Down = 0x2000020, Left = 0x4000040, Right = 0x8000080;
    constexpr uint32_t Accept = 0x4001, Cancel = 0x6, Help = 0x8, PageUp = 0x100, PageDown = 0x200;
    constexpr int MoveSound = 0xE007, AcceptSound = 0xE008, BackSound = 0xE009;

    // The Options screen: +0x28 state, +0x34 animation time, +0x38 its scene, +0x70/+0x74 the loop of the animation,
    // +0x94 the chosen entry, +0x2CC its list (entries, +0x80 count, +0x84 index)
    template <typename T = uintptr_t>
    T& At(uintptr_t base, ptrdiff_t offset) { return *reinterpret_cast<T*>(base + offset); }

    // Canvas units of the screen: the Options screen's hexagons are 1:1 with their 256x256 texture, centred at
    // their interior (69.5, 74); the game's three run down to the left by (-99.7, +91.3)
    constexpr float HexCentreX = 69.5f, HexCentreY = 74.0f;
    constexpr float EntryX = 138.3f, EntryY = 423.5f;       // the fourth on that line
    constexpr float CornerX = 123.3f, CornerY = 157.7f;     // an opened entry's hexagon (Language Setting's)
    constexpr float LabelX = 52.0f, LabelY = 116.0f;        // the entry's name, as Vibration Setting's
    constexpr float ListLeft = 200.0f, ListRight = 616.0f, ListTop = 120.0f, RowStep = 40.0f, BarHeight = 30.0f;
    constexpr float TagY = 84.0f;
    constexpr float TitleY = 41.0f;                         // a submenu's name in the title bar
    constexpr float HelpLeft = 54.0f, HelpRight = 616.0f, HelpBottom = 472.0f;
    constexpr float RowScale = 0.9f, HelpScale = 0.85f, LabelScale = 1.7f;
    constexpr uint64_t SlideTime = 200;                     // ms the hexagon takes to its corner

    struct Api
    {
        uintptr_t* engine = nullptr;        // RwEngineInstance
        int(__cdecl* im2d)(int, Canvas::Im2DVertex*, int) = nullptr;
        uintptr_t(__cdecl* findTexture)(uintptr_t, const char*) = nullptr;
        uintptr_t(__cdecl* rasterCreate)(int, int, int, int) = nullptr;
        uint8_t*(__cdecl* rasterLock)(uintptr_t, int, int) = nullptr;
        int(__cdecl* rasterUnlock)(uintptr_t) = nullptr;
        int(__cdecl* stageState)(int, int, int) = nullptr;
        void* textBegin = nullptr;
        void* textCache = nullptr;
        void* textDraw = nullptr;
        void* textEnd = nullptr;
        void* sound = nullptr;
        void* repeat = nullptr;
        uintptr_t font = 0;                 // the frontend's message font
        uintptr_t* soundBank = nullptr;
        uintptr_t pads = 0;                 // 0x4C per pad, +8 the buttons pressed this frame
        int* player = nullptr;
        uintptr_t* config = nullptr;        // +0x13 the language
        uintptr_t* windowRasters = nullptr; // sel_on, sel_of, sel_ok, win_in, corner
        uintptr_t descriptor = 0;           // adv_option.one: +0x0C its textures
        int(__fastcall* update)(uintptr_t, void*) = nullptr;
        int(__fastcall* draw)(uintptr_t, void*) = nullptr;
    } api;

    struct Textures
    {
        uintptr_t dictionary = 0;
        uintptr_t hex = 0, lit = 0, arrow = 0, tag = 0, title = 0;
        std::vector<uintptr_t> labels, marks, icons;   // RwTexture*: +0 its raster
        uintptr_t clear = 0, icon = 0;                 // rasters made here
    } textures;

    struct State
    {
        bool open = false;
        size_t page = RWGTAMenu::Model::RootPage;
        MenuList::WheelNotches notches;
        std::atomic<int> wheel{ 0 };
        std::atomic<int> clicks{ 0 }, backClicks{ 0 };
        std::atomic<bool> moved{ false };
        std::atomic<int> mouseX{ 0 }, mouseY{ 0 };
        int lastX = -1, lastY = -1;         // the position the page last followed
        HWND window = nullptr;
        uint64_t menuTick = 0;
        uint64_t opened = 0;
        uint64_t updated = 0;
    } state;

    RWGTAMenu::Model model;

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    // MAIN.TextLanguage: Auto follows the game's language
    std::string Language()
    {
        auto language = FixSettings().String("MAIN.TextLanguage");
        if (!language.empty() && language != "auto")
            return language;
        switch (At<int8_t>(*api.config, 0x13))
        {
            case 2: return "fr";
            case 3: return "es";
            case 4: return "de";
            case 5: return "it";
            default: return "en";
        }
    }

    std::wstring Game(const std::string& utf8)
    {
        return asi_settings::text::Widen(utf8);
    }

    // The engine's render states and 2D
    void SetState(int which, uintptr_t value)
    {
        reinterpret_cast<int(__cdecl*)(int, uintptr_t)>(At(*api.engine, 0x20))(which, value);
    }

    uintptr_t GetState(int which)
    {
        uintptr_t value = 0;
        reinterpret_cast<int(__cdecl*)(int, uintptr_t*)>(At(*api.engine, 0x24))(which, &value);
        return value;
    }

    // Texture raster, the states the game's windows draw with (no depth, alpha blended, linear, clamped)
    constexpr int SavedStates[] = { 6, 8, 12, 10, 11, 9, 20, 3, 4, 14 };
    constexpr uintptr_t WindowStates[] = { 0, 0, 1, 5, 6, 2, 1, 3, 3, 0 };

    struct Batch
    {
        uintptr_t saved[std::size(SavedStates)]{};

        Batch()
        {
            for (size_t i = 0; i < std::size(SavedStates); ++i)
                saved[i] = GetState(SavedStates[i]);
            for (size_t i = 0; i < std::size(SavedStates); ++i)
                SetState(SavedStates[i], WindowStates[i]);
            api.stageState(0, 13, 3);
            api.stageState(0, 14, 3);
            ++Canvas::Active;
        }

        ~Batch()
        {
            --Canvas::Active;
            for (size_t i = 0; i < std::size(SavedStates); ++i)
                SetState(SavedStates[i], saved[i]);
            SetState(1, 0);
        }
    };

    // A textured quad on the 640x480 canvas; uv: top-left, bottom-left, top-right, bottom-right
    void Quad(uintptr_t raster, float x, float y, float w, float h, const float (&uv)[8], uint32_t colour = 0xFFFFFFFF)
    {
        const float z = At<float>(*api.engine, 0x18);
        const auto camera = At(*api.engine, 0);
        const float rhw = camera ? 1.0f / At<float>(camera, 0x80) : 1.0f;
        Canvas::Im2DVertex v[4]
        {
            { x, y, z, rhw, colour, uv[0], uv[1] },
            { x, y + h, z, rhw, colour, uv[2], uv[3] },
            { x + w, y, z, rhw, colour, uv[4], uv[5] },
            { x + w, y + h, z, rhw, colour, uv[6], uv[7] },
        };
        SetState(1, raster);
        api.im2d(4, v, 4);
    }

    void Picture(uintptr_t raster, float x, float y, float w, float h, float u1 = 1.0f, float v1 = 1.0f, uint32_t colour = 0xFFFFFFFF)
    {
        Quad(raster, x, y, w, h, { 0.0f, 0.0f, 0.0f, v1, u1, 0.0f, u1, v1 }, colour);
    }

    uintptr_t Raster(uintptr_t texture)
    {
        return texture ? At(texture, 0) : 0;
    }

    // The game's selection bar (as its windows draw it): two mirrored halves, the frame's ends from the texture's
    // edges and its middle stretched
    void Bar(uintptr_t raster, float x, float y, float w, float h)
    {
        const float u = w / 32.0f;
        Quad(raster, x, y, w * 0.5f, h, { 0.0f, 0.0f, 0.0f, 1.0f, u, 0.0f, u, 1.0f });
        Quad(raster, x + w * 0.5f, y, w * 0.5f, h, { u, 0.0f, u, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f });
    }

    // The game's message window: its corner in each corner of the box, the edges and inside stretched from it
    void Window(float x, float y, float w, float h)
    {
        const auto corner = api.windowRasters[4];
        const float u = w / 32.0f, v = h / 32.0f;
        const float hw = w * 0.5f, hh = h * 0.5f;
        Quad(corner, x, y, hw, hh, { 0.0f, 0.0f, 0.0f, v, u, 0.0f, u, v });
        Quad(corner, x + hw, y, hw, hh, { u, 0.0f, u, v, 0.0f, 0.0f, 0.0f, v });
        Quad(corner, x, y + hh, hw, hh, { 0.0f, v, 0.0f, 0.0f, u, v, u, 0.0f });
        Quad(corner, x + hw, y + hh, hw, hh, { u, v, u, 0.0f, 0.0f, v, 0.0f, 0.0f });
    }

    // The game's red arrow (pointing up in its texture), turned: 0 up, 1 right, 2 down, 3 left; centred on x, y
    void Arrow(float x, float y, int turn)
    {
        const auto raster = Raster(textures.arrow);
        constexpr float w = 26.0f, h = 15.0f;       // the arrow's part of its 32x16 texture
        constexpr float u = 26.0f / 32.0f, v = 15.0f / 16.0f;
        switch (turn)
        {
            case 0: Quad(raster, x - w * 0.5f, y - h * 0.5f, w, h, { 0.0f, 0.0f, 0.0f, v, u, 0.0f, u, v }); break;
            case 2: Quad(raster, x - w * 0.5f, y - h * 0.5f, w, h, { 0.0f, v, 0.0f, 0.0f, u, v, u, 0.0f }); break;
            // Sideways the texture's width runs down the quad
            case 1: Quad(raster, x - h * 0.5f, y - w * 0.5f, h, w, { 0.0f, v, u, v, 0.0f, 0.0f, u, 0.0f }); break;
            case 3: Quad(raster, x - h * 0.5f, y - w * 0.5f, h, w, { u, 0.0f, 0.0f, 0.0f, u, v, 0.0f, v }); break;
        }
    }

    // The game's message font: 24 units a line, glyph widths in its font data
    float GlyphWidth(wchar_t c)
    {
        const auto glyphs = At<const uint8_t*>(api.font, 4);
        const auto size = At<uint32_t>(api.font, 8);
        const auto count = At<uint32_t>(api.font, 12);
        if (!glyphs || !size)
            return 24.0f;
        uint32_t low = 0, high = count;
        while (low < high)
        {
            const uint32_t middle = (low + high) / 2;
            const auto code = *reinterpret_cast<const uint16_t*>(glyphs + size_t(middle) * size);
            if (code == c)
                return float(glyphs[size_t(middle) * size + 9]);
            if (code < c)
                low = middle + 1;
            else
                high = middle;
        }
        return 24.0f;
    }

    float Width(const std::wstring& text, float scale)
    {
        float width = 0.0f;
        for (const wchar_t c : text)
            width += GlyphWidth(c);
        return width * scale;
    }

    // The game's text and sound functions take their arguments in registers: thunks with the function first
    __declspec(naked) void __cdecl CallTextBegin(void*, uintptr_t)
    {
        __asm
        {
            mov eax, [esp + 8]
            call dword ptr [esp + 4]
            ret
        }
    }

    __declspec(naked) void __cdecl CallTextCache(void*, uintptr_t, const wchar_t*)
    {
        __asm
        {
            mov eax, [esp + 8]
            push dword ptr [esp + 12]
            call dword ptr [esp + 8]
            ret
        }
    }

    __declspec(naked) void __cdecl CallTextDraw(void*, const wchar_t*, uintptr_t, float, float, float, float, const uint8_t*)
    {
        __asm
        {
            mov eax, [esp + 8]
            push dword ptr [esp + 32]
            push dword ptr [esp + 32]
            push dword ptr [esp + 32]
            push dword ptr [esp + 32]
            push dword ptr [esp + 32]
            push dword ptr [esp + 32]
            call dword ptr [esp + 28]
            ret
        }
    }

    __declspec(naked) void __cdecl CallTextEnd(void*, uintptr_t)
    {
        __asm
        {
            push esi
            mov esi, [esp + 12]
            call dword ptr [esp + 8]
            pop esi
            ret
        }
    }

    __declspec(naked) uintptr_t __cdecl CallSound(void*, uintptr_t, int)
    {
        __asm
        {
            push esi
            push ebx
            mov esi, [esp + 16]
            mov ebx, [esp + 20]
            push 0
            push 0
            call dword ptr [esp + 20]
            pop ebx
            pop esi
            ret
        }
    }

    __declspec(naked) int __cdecl CallRepeat(void*, uintptr_t, uint32_t)
    {
        __asm
        {
            push edi
            mov eax, [esp + 12]
            mov edi, 12
            push 1
            push dword ptr [esp + 20]
            call dword ptr [esp + 16]
            pop edi
            ret
        }
    }

    void TextBegin() { CallTextBegin(api.textBegin, api.font); }
    void TextCache(const wchar_t* text) { CallTextCache(api.textCache, api.font, text); }
    void TextDraw(const wchar_t* text, float x, float y, float scale, const uint8_t* colour)
    {
        CallTextDraw(api.textDraw, text, api.font, x, y, scale, scale, colour);
    }
    void TextEnd() { CallTextEnd(api.textEnd, api.font); }

    // Text as the game's windows write it: a black shadow 2 units down and right, then the text
    void Text(const std::wstring& text, float x, float y, float scale, const uint8_t (&colour)[4], bool shadow = true)
    {
        if (text.empty())
            return;
        TextBegin();
        TextCache(text.c_str());
        if (shadow)
        {
            static const uint8_t black[4]{ 0, 0, 0, 255 };
            const uint8_t dark[4]{ 0, 0, 0, colour[3] };
            TextDraw(text.c_str(), x + 2.0f * scale, y + 2.0f * scale, scale, colour[3] == 255 ? black : dark);
        }
        TextDraw(text.c_str(), x, y, scale, colour);
        TextEnd();
    }

    void Sound(int id)
    {
        const auto bank = *api.soundBank;
        if (!bank)
            return;
        if (const auto played = CallSound(api.sound, bank, id))
        {
            At<int>(played, 0x0C) = 5;
            At<uint8_t>(played, 8) = 0;
            At<uint8_t>(played, 7) = 0;
            At<int>(played, 0x1C) = 0;
        }
    }

    uintptr_t Pad()
    {
        return api.pads + 0x4C * uintptr_t(*api.player);
    }

    uint32_t Pressed()
    {
        return At<uint32_t>(Pad(), 8);
    }

    // The game's held-button repeat of its menus (12 frames, then every frame)
    bool Repeat(uint32_t mask)
    {
        return CallRepeat(api.repeat, Pad(), mask) != 0;
    }

    // Mouse: the wheel, clicks and moves of the game's window, read on the game's thread
    LRESULT CALLBACK MouseProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        switch (message)
        {
            case WM_MOUSEWHEEL:
                if (state.open)
                    state.wheel += GET_WHEEL_DELTA_WPARAM(wParam);
                break;
            case WM_MOUSEMOVE:
                state.mouseX = GET_X_LPARAM(lParam);
                state.mouseY = GET_Y_LPARAM(lParam);
                state.moved = true;
                break;
            case WM_LBUTTONDOWN:
                state.mouseX = GET_X_LPARAM(lParam);
                state.mouseY = GET_Y_LPARAM(lParam);
                ++state.clicks;
                break;
            case WM_RBUTTONDOWN:
                ++state.backClicks;
                break;
            case WM_NCDESTROY:
                RemoveWindowSubclass(window, MouseProcedure, 2);
                if (state.window == window)
                    state.window = nullptr;
                break;
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }

    void WatchMouse()
    {
        const HWND window = Windowed::Window;
        if (window && state.window != window && SetWindowSubclass(window, MouseProcedure, 2, 0))
            state.window = window;
    }

    // The pointer in canvas units
    std::pair<float, float> Pointer()
    {
        RECT client{};
        if (!state.window || !GetClientRect(state.window, &client) || client.right <= 0 || client.bottom <= 0)
            return { -1.0f, -1.0f };
        const float x = float(state.mouseX) * Screen.fWidth / float(client.right);
        const float y = float(state.mouseY) * Screen.fHeight / float(client.bottom);
        return { (x - Canvas::OffsetX()) / Canvas::Scale(), (y - Canvas::OffsetY()) / Canvas::Scale() };
    }

    void LoadTextures()
    {
        const auto dictionary = At(api.descriptor, 0x0C);
        if (!dictionary || dictionary == textures.dictionary)
            return;
        textures.dictionary = dictionary;
        auto find = [&](const char* name) { return api.findTexture(dictionary, name); };
        textures.hex = find("option_007");
        textures.lit = find("option_031");
        textures.arrow = find("option_043");
        textures.tag = find("option_060");
        textures.title = find("option_004");
        textures.labels = { find("option_028"), find("option_034"), find("option_037") };
        textures.marks = { find("option_010") };
        textures.icons = { find("option_013"), find("option_016"), find("option_019"), find("option_022"), find("option_025") };

        // Rasters of our own, made once: a clear one and the Plugins emblem in the colour of the game's icons
        if (!textures.clear && (textures.clear = api.rasterCreate(4, 4, 32, 0x504)) != 0)
        {
            if (auto pixels = api.rasterLock(textures.clear, 0, 3))
            {
                const int stride = At<int>(textures.clear, 0x18);
                for (int y = 0; y < 4; ++y)
                    std::memset(pixels + y * stride, 0, 16);
                api.rasterUnlock(textures.clear);
            }
        }
        if (!textures.icon && (textures.icon = api.rasterCreate(PluginsIcon::Width, PluginsIcon::Height, 32, 0x504)) != 0)
        {
            if (auto pixels = api.rasterLock(textures.icon, 0, 3))
            {
                const int stride = At<int>(textures.icon, 0x18);
                for (int y = 0; y < PluginsIcon::Height; ++y)
                {
                    auto row = reinterpret_cast<uint32_t*>(pixels + y * stride);
                    for (int x = 0; x < PluginsIcon::Width; ++x)
                        row[x] = (uint32_t(PluginsIcon::Alpha[y * PluginsIcon::Width + x]) << 24) | 0xFF722A;
                }
                api.rasterUnlock(textures.icon);
            }
        }
    }

    bool HasEntry(uintptr_t screen)
    {
        const int count = At<int>(screen, 0x34C);
        for (int i = 0; i < count; ++i)
        {
            if (At<int>(screen, 0x2CC + 4 * i) == Ours)
                return true;
        }
        return false;
    }

    // The Plugins entry goes last in the Options list, so it follows Game Data down the line
    void AddEntry(uintptr_t screen)
    {
        const int count = At<int>(screen, 0x34C);
        if (count <= 0 || count >= 32 || HasEntry(screen))
            return;
        At<int>(screen, 0x2CC + 4 * count) = Ours;
        At<int>(screen, 0x34C) = count + 1;
    }

    // While Plugins is chosen the screen holds the first frame of Vibration Setting's loop with nothing of it lit
    // (see Draw); the game's own entries play their loops again when one of them is chosen
    void HoldAnimation(uintptr_t screen)
    {
        At<int>(screen, 0x70) = 1;
        At<int>(screen, 0x74) = 1;
        const auto scenes = At(At(screen, 0x38), 8);
        At<float>(screen, 0x34) = At<float>(scenes, 8 * 1 + 4);
    }

    std::vector<const RWGTAMenu::Row*> Shown()
    {
        model.Window(state.page).SetSlots(Slots);
        return model.Shown(state.page, false);
    }

    std::wstring PageTitle()
    {
        if (state.page == RWGTAMenu::Model::RootPage || state.page >= model.Pages().size())
            return Game(model.Text("menu.plugins"));
        return Game(model.Pages()[state.page].title);
    }

    void Open()
    {
        model.OpenMenu(ThisModule(), Language(), Slots);
        state.page = RWGTAMenu::Model::RootPage;
        state.notches.Clear();
        state.wheel = 0;
        state.clicks = 0;
        state.backClicks = 0;
        state.moved = false;
        state.lastX = state.mouseX;
        state.lastY = state.mouseY;
        state.opened = GetTickCount64();
        state.open = true;
    }

    void Close()
    {
        model.Close();
        state.open = false;
    }

    // Row geometry in canvas units
    float RowY(size_t slot)
    {
        return ListTop + RowStep * float(slot);
    }

    void Change(const RWGTAMenu::Row* row, int direction)
    {
        if (!row || RWGTAMenu::Model::Opens(*row) || !model.Enabled(*row, false))
            return;
        if (model.Change(*row, direction, false))
            Sound(MoveSound);
    }

    void Choose(const RWGTAMenu::Row* row)
    {
        if (!row)
            return;
        if (RWGTAMenu::Model::Opens(*row))
        {
            if (const auto target = model.Enter(*row); target != SIZE_MAX)
            {
                state.page = target;
                Sound(AcceptSound);
            }
        }
        else if (model.Enabled(*row, false))
        {
            model.Change(*row, 0, false);
            Sound(AcceptSound);
        }
    }

    void GoBack()
    {
        Sound(BackSound);
        const auto parent = model.Back(state.page);
        if (parent == SIZE_MAX)
            Close();
        else
            state.page = parent;
    }

    // The value of the selected row sits right in its bar, between the arrows
    struct ValueArrows
    {
        float left = 0.0f, right = 0.0f;
    };

    // A long value gets smaller to fit beside its label
    float ValueScale(const std::wstring& label, const std::wstring& value)
    {
        const float room = ListRight - 32.0f - (ListLeft + 18.0f + Width(label, RowScale) + 16.0f);
        const float width = Width(value, RowScale);
        return width > room && room > 0.0f ? std::max(0.6f, RowScale * room / width) : RowScale;
    }

    ValueArrows ArrowsOf(const std::wstring& value, float scale)
    {
        const float width = Width(value, scale);
        const float right = ListRight - 20.0f;
        return { right - width - 24.0f, right };
    }

    void Page(uintptr_t)
    {
        auto& window = model.Window(state.page);
        auto shown = Shown();
        const size_t before = window.Selected(), firstBefore = window.First(), pageBefore = state.page;
        const uint32_t pressed = Pressed();

        if (Repeat(Up)) window.Move(-1);
        if (Repeat(Down)) window.Move(1);
        // The triggers page through the list (Page Up/Down, Home and End are buttons of the game's keyboard layout)
        if (Repeat(PageUp)) window.Page(-1);
        if (Repeat(PageDown)) window.Page(1);
        for (int n = state.notches.Take(state.wheel.exchange(0)); n; n += n > 0 ? -1 : 1)
            window.Scroll(n > 0 ? -1 : 1);

        auto selected = [&]() -> const RWGTAMenu::Row*
        {
            const auto rows = Shown();
            const size_t slot = model.Window(state.page).Slot();
            return slot < rows.size() ? rows[slot] : nullptr;
        };

        // The pointer: over a bar it chooses that row (while it moves); a click accepts it, on the value arrows it
        // steps the value, on the scroll arrows it scrolls
        int clicks = state.clicks.exchange(0);
        // Windows also sends moves when nothing moved (a window shown under the pointer): only a new position counts
        bool moved = state.moved.exchange(false);
        if (moved)
        {
            const int mx = state.mouseX, my = state.mouseY;
            moved = mx != state.lastX || my != state.lastY;
            state.lastX = mx;
            state.lastY = my;
        }
        if (moved || clicks)
        {
            const auto [x, y] = Pointer();
            shown = Shown();
            int slot = -1;
            for (size_t s = 0; s < shown.size(); ++s)
            {
                if (x >= ListLeft && x <= ListRight && y >= RowY(s) && y <= RowY(s) + BarHeight)
                    slot = int(s);
            }
            const bool overUp = window.Above() && std::abs(x - (ListRight - 16.0f)) <= 16.0f && std::abs(y - (ListTop - 12.0f)) <= 10.0f;
            const bool overDown = window.Below() && std::abs(x - (ListRight - 16.0f)) <= 16.0f &&
                std::abs(y - (RowY(Slots - 1) + BarHeight + 12.0f)) <= 10.0f;
            if (moved && slot >= 0)
                window.Point(size_t(slot));
            for (; clicks > 0; --clicks)
            {
                if (overUp || overDown)
                {
                    window.Scroll(overUp ? -1 : 1);
                    continue;
                }
                if (slot < 0)
                    continue;
                window.Point(size_t(slot));
                const auto row = selected();
                if (row && !RWGTAMenu::Model::Opens(*row))
                {
                    const auto value = Game(model.Value(*row));
                    const auto arrows = ArrowsOf(value, ValueScale(Game(model.Label(*row)), value));
                    if (std::abs(x - arrows.left) <= 10.0f)
                    {
                        Change(row, -1);
                        continue;
                    }
                    if (std::abs(x - arrows.right) <= 10.0f)
                    {
                        Change(row, 1);
                        continue;
                    }
                }
                Choose(row);
            }
        }

        if (Repeat(Left)) Change(selected(), -1);
        if (Repeat(Right)) Change(selected(), 1);

        if ((pressed & Cancel) || state.backClicks.exchange(0) > 0)
        {
            GoBack();
            return;
        }
        if (pressed & Accept)
            Choose(selected());

        Shown();
        const auto& after = model.Window(state.page);
        if (state.page == pageBefore && (after.Selected() != before || after.First() != firstBefore))
            Sound(MoveSound);
    }

    // Clicks, wheel turns and moves made while the screen wasn't choosing (another screen, a submenu) don't count
    void DropMouse()
    {
        state.clicks = 0;
        state.backClicks = 0;
        state.wheel = 0;
        state.moved = false;
    }

    int __fastcall Update(uintptr_t screen, void* edx)
    {
        const uint64_t now = GetTickCount64();
        const bool fresh = now - state.updated < 100;
        state.updated = now;
        if (At<int>(screen, 0x28) != SelectState)
        {
            DropMouse();
            return api.update(screen, edx);
        }
        if (!fresh)
            DropMouse();

        AddEntry(screen);
        WatchMouse();
        auto idle = [&]()
        {
            At<int>(screen, 0x28) = IdleState;
            const int result = api.update(screen, edx);
            At<int>(screen, 0x28) = SelectState;
            return result;
        };

        if (state.open)
        {
            state.menuTick = GetTickCount64();
            Page(screen);
            HoldAnimation(screen);
            return idle();
        }

        const bool ours = At<int>(screen, 0x94) == Ours;
        state.wheel = 0;
        state.backClicks = 0;
        // A click on the Plugins hexagon opens it
        bool clicked = false;
        if (state.clicks.exchange(0) > 0)
        {
            const auto [x, y] = Pointer();
            clicked = std::abs(x - EntryX) <= 46.0f && std::abs(y - EntryY) <= 52.0f;
        }
        if ((ours && (Pressed() & Accept)) || clicked)
        {
            At<int>(screen, 0x94) = Ours;
            for (int i = 0; i < At<int>(screen, 0x34C); ++i)
            {
                if (At<int>(screen, 0x2CC + 4 * i) == Ours)
                    At<int>(screen, 0x2CC + 0x84) = i;
            }
            Sound(AcceptSound);
            Open();
            HoldAnimation(screen);
            return idle();
        }
        // The game has no help of Omochao's for Plugins
        if (ours && (Pressed() & Help))
        {
            HoldAnimation(screen);
            return idle();
        }
        const int result = api.update(screen, edx);
        if (At<int>(screen, 0x28) == SelectState && At<int>(screen, 0x94) == Ours)
            HoldAnimation(screen);
        return result;
    }

    void DrawHexagon(float centreX, float centreY, bool lit)
    {
        const float x = centreX - HexCentreX, y = centreY - HexCentreY;
        Picture(Raster(lit ? textures.lit : textures.hex), x, y, 256.0f, 256.0f);
        // The emblem a little above the middle of the hexagon, as the game's icons sit
        constexpr float w = 78.0f, h = 78.0f * PluginsIcon::Height / PluginsIcon::Width;
        Picture(textures.icon, centreX - w * 0.5f, centreY - h * 0.5f - 2.0f, w, h);
    }

    // Text in an outline of the game's font drawn around it (the screen's titles and tags are outlined); bold: the
    // letters drawn twice, a little apart
    void Outlined(const std::wstring& text, float x, float y, float scale, const uint8_t (&fill)[4], const uint8_t (&outline)[4],
        float radius, const uint8_t* shadow = nullptr, bool bold = false)
    {
        if (text.empty())
            return;
        TextBegin();
        TextCache(text.c_str());
        constexpr int Directions = 16;
        auto ring = [&](float cx, float cy, const uint8_t* colour)
        {
            for (int i = 0; i < Directions; ++i)
            {
                const float angle = float(i) * 6.2831853f / Directions;
                TextDraw(text.c_str(), cx + std::cos(angle) * radius, cy + std::sin(angle) * radius, scale, colour);
                if (bold)
                    TextDraw(text.c_str(), cx + 1.0f + std::cos(angle) * radius, cy + std::sin(angle) * radius, scale, colour);
            }
        };
        if (shadow)
            ring(x + radius, y + radius, shadow);
        ring(x, y, outline);
        TextDraw(text.c_str(), x, y, scale, fill);
        if (bold)
        {
            TextDraw(text.c_str(), x + 1.0f, y, scale, fill);
            TextDraw(text.c_str(), x + 0.5f, y + 0.5f, scale, fill);
        }
        TextEnd();
    }

    // The entry's name in the style of the screen's titles: white letters in a thick blue outline
    void Label(const std::wstring& text, float y)
    {
        static const uint8_t blue[4]{ 16, 16, 240, 255 }, white[4]{ 255, 255, 255, 255 }, shade[4]{ 0, 0, 80, 255 };
        Outlined(text, LabelX + 2.0f, y - 6.0f, LabelScale, white, blue, 3.5f, shade, true);
    }

    // The red tag of the list (Language Setting's), as wide as the page's name needs
    void Tag(const std::wstring& title)
    {
        const auto raster = Raster(textures.tag);
        constexpr float texW = 256.0f, height = 32.0f;
        constexpr float leftEnd = 36.0f, rightStart = 166.0f, rightEnd = 194.0f;   // texels of its ends
        const float textWidth = Width(title, 1.0f);
        const float body = std::max(120.0f, textWidth + 24.0f);
        const float width = leftEnd + body + (rightEnd - rightStart);
        const float x = (ListLeft + ListRight) * 0.5f - width * 0.5f;
        Quad(raster, x, TagY, leftEnd, height, { 0.0f, 0.0f, 0.0f, 1.0f, leftEnd / texW, 0.0f, leftEnd / texW, 1.0f });
        // A column of the tag before its text, stretched
        const float column = (leftEnd - 1.0f) / texW;
        Quad(raster, x + leftEnd, TagY, body, height, { column, 0.0f, column, 1.0f, column, 0.0f, column, 1.0f });
        Quad(raster, x + leftEnd + body, TagY, rightEnd - rightStart, height,
            { rightStart / texW, 0.0f, rightStart / texW, 1.0f, rightEnd / texW, 0.0f, rightEnd / texW, 1.0f });
        static const uint8_t white[4]{ 255, 255, 255, 255 }, red[4]{ 200, 40, 0, 255 };
        Outlined(title, x + leftEnd + (body - textWidth) * 0.5f - 6.0f, TagY + 32.0f - 24.0f - 3.0f, 1.0f, white, red, 1.5f);
    }

    std::vector<std::wstring> Wrap(const std::wstring& text, float width, float scale)
    {
        std::vector<std::wstring> lines;
        std::wstring line, word;
        auto flush = [&]()
        {
            if (word.empty())
                return;
            const auto candidate = line.empty() ? word : line + L" " + word;
            if (!line.empty() && Width(candidate, scale) > width)
            {
                lines.push_back(line);
                line = word;
            }
            else
                line = candidate;
            word.clear();
        };
        for (const wchar_t c : text)
        {
            if (c == L' ' || c == L'\n')
            {
                flush();
                if (c == L'\n' && !line.empty())
                {
                    lines.push_back(line);
                    line.clear();
                }
            }
            else
                word += c;
        }
        flush();
        if (!line.empty())
            lines.push_back(line);
        return lines;
    }

    void DrawPage()
    {
        static const uint8_t white[4]{ 255, 255, 255, 255 }, grey[4]{ 176, 176, 176, 255 }, dim[4]{ 112, 112, 112, 255 };
        // As the game's entries open: the hexagon moves to the corner, then the page shows
        const float t = std::min(1.0f, float(GetTickCount64() - state.opened) / float(SlideTime));
        const float ease = t * (2.0f - t);
        DrawHexagon(EntryX + (CornerX - EntryX) * ease, EntryY + (CornerY - EntryY) * ease, true);
        Label(Game(model.Text("menu.plugins")), TitleY);
        if (t < 1.0f)
            return;
        Tag(PageTitle());

        auto& window = model.Window(state.page);
        const auto shown = Shown();
        const size_t selectedSlot = window.Slot();
        for (size_t s = 0; s < shown.size(); ++s)
        {
            const auto row = shown[s];
            const bool selected = s == selectedSlot;
            const float y = RowY(s);
            Bar(api.windowRasters[selected ? 0 : 1], ListLeft, y, ListRight - ListLeft, BarHeight);
            const bool enabled = RWGTAMenu::Model::Opens(*row) || model.Enabled(*row, false);
            const auto& colour = !enabled ? dim : selected ? white : grey;
            const auto label = Game(model.Label(*row));
            const float textY = y + BarHeight - 24.0f * RowScale - 3.0f;
            const auto value = RWGTAMenu::Model::Opens(*row) ? std::wstring{} : Game(model.Value(*row));
            if (value.empty())
                Text(label, (ListLeft + ListRight - Width(label, RowScale)) * 0.5f, textY, RowScale, colour);
            else
            {
                Text(label, ListLeft + 18.0f, textY, RowScale, colour);
                const float scale = ValueScale(label, value);
                const auto arrows = ArrowsOf(value, scale);
                const float valueY = textY + 24.0f * (RowScale - scale) * 0.6f;
                Text(value, arrows.right - 12.0f - Width(value, scale), valueY, scale, colour);
                if (selected && enabled)
                {
                    Arrow(arrows.left, y + BarHeight * 0.5f, 3);
                    Arrow(arrows.right, y + BarHeight * 0.5f, 1);
                }
            }
        }
        // The selected bar is marked as the game marks its lists: an arrow above and below it
        if (selectedSlot < shown.size())
        {
            const float centre = (ListLeft + ListRight) * 0.5f;
            Arrow(centre, RowY(selectedSlot) - 5.0f, 0);
            Arrow(centre, RowY(selectedSlot) + BarHeight + 5.0f, 2);
        }
        // More rows above or below: the arrows at the list's right end
        if (window.Above())
            Arrow(ListRight - 16.0f, ListTop - 12.0f, 0);
        if (window.Below())
            Arrow(ListRight - 16.0f, RowY(Slots - 1) + BarHeight + 12.0f, 2);

        // Help of the selected row, or the restart notice, in the game's message window
        std::wstring help;
        if (selectedSlot < shown.size())
            help = Game(model.Help(*shown[selectedSlot]));
        if (model.RestartRequired())
            help += (help.empty() ? L"" : L"\n") + Game(model.Text("menu.restartwarning"));
        if (help.empty())
            return;
        // The window grows upwards with the lines, smaller text when they would reach the list
        float scale = HelpScale;
        auto lines = Wrap(help, HelpRight - HelpLeft - 32.0f, scale);
        if (lines.size() > 3)
        {
            scale = 0.75f;
            lines = Wrap(help, HelpRight - HelpLeft - 32.0f, scale);
        }
        const float top = HelpBottom - 24.0f * scale * float(lines.size()) - 26.0f;
        Window(HelpLeft, top, HelpRight - HelpLeft, HelpBottom - top);
        float y = top + 12.0f;
        for (const auto& line : lines)
        {
            Text(line, HelpLeft + 16.0f, y, scale, white);
            y += 24.0f * scale;
        }
    }

    int __fastcall Draw(uintptr_t screen, void* edx)
    {
        // The hexagons rest in place while one is chosen, while Omochao helps and while the game saves on leaving
        const int screenState = At<int>(screen, 0x28);
        const bool resting = screenState == SelectState || screenState == HelpState || screenState == SaveState ||
            screenState == SaveState + 1;
        if (!resting || !HasEntry(screen))
            return api.draw(screen, edx);
        LoadTextures();
        const bool ours = At<int>(screen, 0x94) == Ours;

        // While Plugins is chosen nothing of Vibration Setting is lit; while its page is open the hexagons, their
        // icons and names stay off the screen
        std::vector<std::pair<uintptr_t, uintptr_t>> swapped;
        auto swap = [&](uintptr_t texture, uintptr_t raster)
        {
            if (texture && raster)
            {
                swapped.emplace_back(texture, At(texture, 0));
                At(texture, 0) = raster;
            }
        };
        if (state.open)
        {
            swap(textures.hex, textures.clear);
            swap(textures.lit, textures.clear);
            swap(textures.title, textures.clear);
            for (auto t : textures.labels) swap(t, textures.clear);
            for (auto t : textures.marks) swap(t, textures.clear);
            for (auto t : textures.icons) swap(t, textures.clear);
        }
        else if (ours)
        {
            swap(textures.lit, Raster(textures.hex));
            for (auto t : textures.labels) swap(t, textures.clear);
            for (auto t : textures.marks) swap(t, textures.clear);
        }
        const int result = api.draw(screen, edx);
        for (auto it = swapped.rbegin(); it != swapped.rend(); ++it)
            At(it->first, 0) = it->second;

        if (!textures.hex || !textures.icon)
            return result;
        Batch batch;
        if (state.open)
            DrawPage();
        else
        {
            DrawHexagon(EntryX, EntryY, ours);
            if (ours)
                Label(Game(RWGTAMenu::PluginText(FixSettings(), Language(), "menu.plugins")), LabelY);
        }
        return result;
    }
}

export namespace SonicMenu
{
    void Init()
    {
        model.RememberRunningSettings(FixSettings());
        auto call = [](void* at) { return reinterpret_cast<void*>(injector::GetBranchDestination(at).as_int()); };

        auto im2d = hook::pattern("A1 ? ? ? ? FF 60 30 90");
        api.engine = *im2d.get_first<uintptr_t*>(1);
        api.im2d = reinterpret_cast<decltype(api.im2d)>(im2d.get_first());
        api.findTexture = reinterpret_cast<decltype(api.findTexture)>(hook::get_pattern("8B 44 24 04 53 83 C0 08"));
        api.rasterCreate = reinterpret_cast<decltype(api.rasterCreate)>(hook::get_pattern("A1 ? ? ? ? 8B 0D ? ? ? ? 56 8B 54 01 60 52 FF 90 44 01 00 00"));
        api.rasterLock = reinterpret_cast<decltype(api.rasterLock)>(hook::get_pattern("8B 44 24 08 8B 54 24 0C 8B 4C 24 04 25"));
        api.rasterUnlock = reinterpret_cast<decltype(api.rasterUnlock)>(hook::get_pattern("A1 ? ? ? ? 56 8B 74 24 08 6A 00 56 6A 00 FF 90 88"));
        api.stageState = reinterpret_cast<decltype(api.stageState)>(hook::get_pattern("8B 4C 24 04 8B 54 24 08 8B C1"));
        api.textBegin = hook::get_pattern("56 8B F0 8D 86 8C 22 00 00");
        api.textCache = hook::get_pattern("55 8B 6C 24 08 85 ED 56 8B F0 0F");
        api.textDraw = hook::get_pattern("83 EC 0C 85 C0 0F 84 ? ? ? ? 8B 4C 24 10 8B 91 84 22 00 00");
        api.textEnd = hook::get_pattern("8B 86 8C 22 00 00 50 6A 06");
        api.repeat = hook::get_pattern("8B 54 24 04 85 D2 55 8B");
        // The frontend's font, made when the frontend starts
        api.font = *hook::get_pattern<uintptr_t>("BE ? ? ? ? E8 ? ? ? ? 8B C6 E8 ? ? ? ? E8 ? ? ? ? 8B F7 C7 05", 1);
        // The Options screen's sounds and input
        auto sound = hook::pattern("8B 35 ? ? ? ? 85 F6 74 24 6A 00 6A 00 BB 07 E0 00 00 E8 ? ? ? ? 33 C9 3B C1 74 10 C7 40 0C 05 00 00 00 88 48 08 88 48 07 89 48 1C 89 AF 94 00 00 00");
        api.soundBank = *sound.get_first<uintptr_t*>(2);
        api.sound = call(sound.get_first(0x13));
        auto pad = hook::pattern("8B 4C D0 04 89 4F 34 A1 ? ? ? ? 8B D0 6B D2 4C F6 82");
        api.player = *pad.get_first<int*>(8);
        api.pads = *pad.get_first<uintptr_t>(0x13) - 8;
        api.config = *hook::get_pattern<uintptr_t*>("A1 ? ? ? ? 80 78 13 06 BB", 1);
        api.windowRasters = *hook::get_pattern<uintptr_t*>("8B 96 ? ? ? ? 52 50 E8 ? ? ? ? 83 C4 08 3B C3 74 08 8B 00 89 86", 0x18);
        api.descriptor = *hook::get_pattern<uintptr_t>("56 BE ? ? ? ? E8 ? ? ? ? 5E C3 CC CC CC 68 ? ? ? ? E8 ? ? ? ? 59 C3 CC CC CC CC "
            "6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 51 8B 15 ? ? ? ? B9 0C 04 00 00", 2);

        // The Options screen's class: its update and draw
        auto vtable = *hook::get_pattern<uintptr_t*>("C7 06 ? ? ? ? E8 ? ? ? ? C6 44 24 14 01 A1 ? ? ? ? 56 89 46 04 66 C7 46 1E 0C 04", 2);
        api.draw = reinterpret_cast<decltype(api.draw)>(vtable[2]);
        api.update = reinterpret_cast<decltype(api.update)>(vtable[11]);
        injector::WriteMemory(&vtable[2], &Draw, true);
        injector::WriteMemory(&vtable[11], &Update, true);

        // Rain Droplets keeps its drops off the page
        WFP::onGameProcessEvent() += []()
        {
            RainDroplets::MenuOpen(state.open && GetTickCount64() - state.menuTick < 250);
        };
    }
}
