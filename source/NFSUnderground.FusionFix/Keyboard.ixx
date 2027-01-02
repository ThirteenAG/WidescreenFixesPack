module;

#include <stdafx.h>
#include <Xinput.h>
#include "usercall.hpp"
#include "Shared/ControllerKeyboard.hpp"

export module Keyboard;

import ComVars;

namespace Keyboard
{
    using namespace usercall;

    // Global character capture. The two local editors use the buffer at editor + 0x1A4.
    struct Capture
    {
        char* buffer;
        int length, caret, active, limit;
        bool ignoreReturn;
        uint8_t reserved[2];
        bool extended;
    };

    Capture* capture{};
    char* localBuffer{};
    void* character{};
    void* renderObject{};
    bool objectInEcx{};
    void* playSound{};
    bool (__fastcall* special)(char){};
    ControllerKeyboard::State state;
    bool ps{}, shift{}, caps{};
    int row{}, column{};
    int click{ -1 };
    float panelOffset{};

    constexpr char letters[] = "`1234567890-=qwertyuiop[]\\asdfghjkl;'zxcvbnm,./";
    constexpr char upper[] = "~!@#$%^&*()_+QWERTYUIOP{}|ASDFGHJKL:\"ZXCVBNM<>?";
    constexpr int first[] = { 0, 13, 26, 37, 47, 51 };
    constexpr int Shift = 47, Caps = 48, Delete = 49, Done = 50;
    constexpr float pitch = 31.0f;

    float X(int r, int c)
    {
        return (c - (first[r + 1] - first[r] - 1) * 0.5f) * (r == 4 ? 98.0f : pitch);
    }

    float Y(int r)
    {
        return panelOffset + 12.0f + r * 29.0f;
    }

    bool Allowed(char ch)
    {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
            (capture->extended && special(ch));
    }

    bool Active()
    {
        return capture->active && capture->buffer && capture->buffer == localBuffer;
    }

    auto Editor()
    {
        return capture->buffer - 0x1A4;
    }

    void Sound(int id)
    {
        auto screen = *reinterpret_cast<MenuScreen**>(Editor());
        Call<reg::eax, reg::stack>(playSound, id, screen->PackageFilename);
    }

    void Type(int code)
    {
        Call<reg::eax>(character, code);
    }

    // The PC menu bar handles shortcuts outside the editor. Restore only objects we hid.
    void HidePrompts(bool hide)
    {
        static constexpr const char* names[] = {
            "NEXT_TEXT", "NEXT_GRAPHIC", "NEXT_HOTKEY",
            "QUIT_TEXT", "QUIT_GRAPHIC", "QUIT_HOTKEY",
            "BACK_TEXT", "BACK_GRAPHIC", "BACK_HOTKEY"
        };
        static FEObject* hidden[std::size(names)]{};
        auto package = CallAndRet<uintptr_t, reg::eax>(FEPkgMgr_FindPackage, "PC_menubar.fng");
        for (size_t i = 0; i < std::size(names); ++i)
        {
            auto object = package ? reinterpret_cast<FEObject*>(CallAndRet<uintptr_t, reg::edx, reg::ecx>(
                FEngFindObject, package, bStringHash(names[i]))) : nullptr;
            if (!hide)
            {
                if (object && object == hidden[i])
                    object->Flags = (object->Flags & ~1u) | 0x400000;
                hidden[i] = nullptr;
            }
            else if (object && !(object->Flags & 1))
            {
                hidden[i] = object;
                object->Flags |= 0x400001;
            }
        }
    }

    void Close()
    {
        HidePrompts(false);
        click = -1;
        state.SetVisible(false);
    }

    void Press(int key)
    {
        if (key == Done)
        {
            if (!capture->length)
            {
                Sound(10);
                return;
            }
            capture->caret = capture->length;
            capture->ignoreReturn = false;
            Type(13);
            Close();
            return;
        }
        if (key == Shift)
            shift = !shift;
        else if (key == Caps)
            caps = !caps;
        else if (key == Delete)
            Type(8);
        else
        {
            char ch = (shift != caps ? upper : letters)[key];
            if (!Allowed(ch) || capture->length >= capture->limit)
            {
                Sound(10);
                return;
            }
            Type(ch);
            shift = false;
        }
        Sound(11);
    }

    // FEObject render data. Positions are relative to the centre of the 640 by 480 canvas.
    struct Transform
    {
        int red, green, blue, alpha;
        float pivot[3], x, y, z, rotation[4], width, height, depth, uv[4];
    };

    struct Label : FEObject
    {
        uint8_t reserved[0x5C - sizeof(FEObject)];
        unsigned language;
        const wchar_t* text;
        int capacity, alignment, spacing, maxWidth;
    };
    static_assert(sizeof(Label) == 0x74);

    struct Drawing
    {
        uintptr_t renderer;
        unsigned font;
        Transform data{};
        Label image{}, label{};

        void Draw(FEObjType type, unsigned handle, float x, float y, float w, float h, unsigned color)
        {
            auto& object = type == FE_String ? label : image;
            data = { int(color & 255) * 2, int(color >> 8 & 255) * 2, int(color >> 16 & 255) * 2, int(color >> 24) * 2,
                {}, x, y, 0, { 0, 0, 0, 1 }, w, h, 1, { 0, 0, 1, 1 } };
            object.Type = type;
            object.Handle = handle;
            object.Flags = 0x2000002;
            object.pData = reinterpret_cast<uint8_t*>(&data);
            object.DataSize = sizeof(data);
            if (objectInEcx)
                Call<reg::ecx, reg::edi>(renderObject, &object, renderer);
            else
                Call<reg::eax, reg::edi>(renderObject, &object, renderer);
        }

        void Text(const wchar_t* text, float x, float y, float scale, unsigned color)
        {
            label.text = text;
            label.alignment = 5;
            label.maxWidth = 540;
            Draw(FE_String, font, x, y, scale, scale, color);
        }

        void Box(float x, float y, float w, float h, unsigned color)
        {
            Draw(FE_Image, bStringHash("WHITE16X16"), x, y, w, h, color);
        }

        void Icon(const char* xbox, const char* sony, float x, float y)
        {
            Draw(FE_Image, bStringHash(ps ? sony : xbox), x, y, 22, 22, 0xFFFFFFFF);
        }
    };

    void Draw(uintptr_t renderer)
    {
        if (!state.visible || !Active())
            return;
        auto label = *reinterpret_cast<FEObject**>(Editor() + 12);
        if (!label)
            return;
        static Drawing d;
        d.renderer = renderer;
        d.font = label->Handle;
        constexpr unsigned cyan = 0xFF61DFFB, white = 0xFFFFFFFF, dark = 0xFF041523;
        d.Box(0, panelOffset + 70, 422, 156, 0xED041120);
        d.Box(0, panelOffset - 8, 422, 1, cyan);
        d.Box(0, panelOffset + 148, 422, 1, cyan);
        for (int r = 0; r < 5; ++r)
        {
            for (int i = first[r]; i < first[r + 1]; ++i)
            {
                auto c = i - first[r];
                bool focus = r == row && c == column;
                auto x = X(r, c), y = Y(r);
                float width = r == 4 ? 93.0f : 28.0f;
                d.Box(x, y, width, 25, focus ? cyan : 0xCF164362);
                if (focus)
                    d.Box(x, y - 12, width, 1, white);
                if (i < Shift)
                {
                    char ch = (shift != caps ? upper : letters)[i];
                    // The font treats the caret as markup and has no dollar glyph.
                    wchar_t text[] = { ch == '^' || ch == '$' ? L'-' : wchar_t(ch), 0 };
                    d.Text(text, x, y, 0.94f, focus ? dark : Allowed(ch) ? white : 0xFF637989);
                }
                else
                {
                    if (i == Shift)
                        d.Icon("BUTTON_LT", "BUTTON_L2", x - 27, y);
                    if (i == Caps)
                        d.Icon("BUTTON_LS", "BUTTON_L3", x - 27, y);
                    if (i == Delete)
                        d.Icon("BUTTON_X", "BUTTON_SQUARE", x - 27, y);
                    if (i == Done)
                        d.Icon("BUTTON_MENU", "BUTTON_OPTIONS", x - 27, y);
                    auto text = i == Shift ? L"a A" : i == Caps ? L"AA" : i == Delete ? L"<-" : L"OK";
                    d.Text(text, x + 12, y, 0.85f, focus ? dark : (i == Shift && shift) || (i == Caps && caps) ? cyan : white);
                }
            }
        }
    }

    export void Mouse(HWND window, UINT msg, WPARAM, LPARAM pos)
    {
        if (!state.visible)
            return;
        if (msg == WM_CHAR)
        {
            state.typing = true;
            Close();
            return;
        }
        if (msg != WM_LBUTTONDOWN && msg != WM_MOUSEMOVE)
            return;
        RECT rect{};
        if (!GetClientRect(window, &rect) || !rect.bottom)
            return;
        float scale = 480.0f / rect.bottom;
        float x = (short(LOWORD(pos)) - rect.right * 0.5f) * scale;
        float y = short(HIWORD(pos)) * scale - 240.0f;
        for (int r = 0; r < 5; ++r)
        {
            if (std::abs(y - Y(r)) > 13)
                continue;
            for (int c = 0; c < first[r + 1] - first[r]; ++c)
            {
                if (std::abs(x - X(r, c)) > (r == 4 ? 47 : 14))
                    continue;
                row = r;
                column = c;
                if (msg == WM_LBUTTONDOWN)
                    click = first[r] + c;
                return;
            }
        }
    }

    export bool Block()
    {
        return state.visible || state.latch;
    }

    export void Tick(const XINPUT_GAMEPAD& pad, bool usingPad, bool playStation)
    {
        unsigned buttons = pad.wButtons;
        if (pad.sThumbLX < -16000)
            buttons |= 4;
        if (pad.sThumbLX > 16000)
            buttons |= 8;
        if (pad.sThumbLY > 16000)
            buttons |= 1;
        if (pad.sThumbLY < -16000)
            buttons |= 2;
        if (pad.bLeftTrigger > 100)
            buttons |= 0x400;
        // Repeat directions, backspace and the caret buttons only.
        unsigned repeatable = ((buttons & 15) << 4) | ((buttons & 0x300) << 2) | ((buttons & XINPUT_GAMEPAD_X) << 1);
        state.Sample(repeatable | ((buttons & 0xF0) >> 4) | ((buttons & 0x400) >> 2) | (buttons & 0x3000));
        auto edges = state.Press();
        if (state.ShouldOpen(Active(), usingPad))
        {
            shift = caps = false;
            row = 2;
            column = 0;
            state.SetVisible(true);
            HidePrompts(true);
            return;
        }
        if (!state.visible)
            return;
        if (!Active())
        {
            Close();
            return;
        }
        ps = playStation;
        if (edges & XINPUT_GAMEPAD_B)
        {
            Type(27);
            Close();
        }
        else if (click >= 0)
            Press(std::exchange(click, -1));
        else if (edges & 1)
            Press(Done);
        else if (edges & 0x8000)
            Press(Delete);
        else if (edges & XINPUT_GAMEPAD_A)
            Press(first[row] + column);
        else if (edges & 0x100)
            Press(Shift);
        else if (edges & 4)
            Press(Caps);
        else if (edges & 0xC00)
            capture->caret = state.MoveCursor(capture->caret, edges, capture->length);
        else if (edges & 0xF0)
        {
            edges >>= 4;
            float x = X(row, column);
            row = state.Wrap(row + int(bool(edges & 2)) - int(bool(edges & 1)), 5);
            int count = first[row + 1] - first[row];
            column = std::clamp(int(std::round((x - X(row, 0)) / (row == 4 ? 98.0f : pitch))), 0, count - 1);
            column = state.Wrap(column + int(bool(edges & 8)) - int(bool(edges & 4)), count);
            Sound(edges & 5 ? 10 : 11);
        }
    }

    export void Init()
    {
        static auto profile = hook::pattern("C6 05 ? ? ? ? 01 E8 ? ? ? ? 5E C3").get_first<uint8_t>();
        static auto save = hook::pattern("C7 87 5C 02 00 00 58 32 E9 34 88 1D ? ? ? ? E8").get_first<uint8_t>();
        character = hook::pattern("53 8A D8 A1 ? ? ? ? 85 C0 0F 84 ? ? ? ? A0 ? ? ? ? 84 C0 74 ? 80 FB 0D").get_first();
        special = reinterpret_cast<decltype(special)>(hook::pattern("83 EC 38 C6 44 24 00 20 C6 44 24 01 2E C6 44 24 02 2C").get_first());
        playSound = hook::pattern("? 8B ? 39 ? ? ? ? ? ? 74 14 33 C0 8B FF 39 ? ? ? ? ? 74 08 83 C0 08 83 F8 70").get_first();
        auto render = hook::pattern("83 FD 07 56 B8 00 00 00 02 75 03 09 ? 1C").get_first<uint8_t>();
        objectInEcx = render[12] == 0x41;
        renderObject = render - (objectInEcx ? 5 : 7);
        capture = reinterpret_cast<Capture*>(*reinterpret_cast<uintptr_t*>(static_cast<uint8_t*>(character) + 4) - offsetof(Capture, active));
        auto start = find_pattern("8B 86 EC 01 00 00 53 BB 01 00 00 00 A3 ? ? ? ? 8D 86 A4 01 00 00",
            "8B 86 EC 01 00 00 A3 ? ? ? ? 8D 86 A4 01 00 00 C6 86 9C 01 00 00 01").get_first();
        static auto begin = safetyhook::create_mid(start, [](SafetyHookContext& regs)
        {
            auto caller = *reinterpret_cast<uint8_t**>(regs.esp);
            // PC_LoadSave keeps the selected slot index at screen + 0x54.
            panelOffset = 0.0f;
            if (caller == save + 21)
            {
                auto screen = reinterpret_cast<uint8_t*>(regs.esi - 0x68);
                if (*reinterpret_cast<int*>(screen + 0x54) >= 3)
                    panelOffset = -178.0f;
            }
            localBuffer = caller == profile + 12 || caller == save + 21 ? reinterpret_cast<char*>(regs.esi + 0x1A4) : nullptr;
        });

        auto end = find_pattern("83 EB 08 81 FB ? ? ? ? 0F 8D ? ? ? ? 5F 5E 5D 5B C2 04 00",
            "83 EE 08 81 FE ? ? ? ? 7D ? 5F 5E 5B C2 04 00");
        static auto draw = safetyhook::create_mid(end.get_first(objectInEcx ? 11 : 15), [](SafetyHookContext& regs)
        {
            Draw(regs.edi);
        });
    }
}
