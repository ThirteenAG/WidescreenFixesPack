module;

#include <stdafx.h>
#include "Shared/PadInput.hpp"
#include "Shared/ControllerKeyboard.hpp"

export module Keyboard;

import Frontend;
import Hud;
import Xidi;

namespace
{
    namespace GUI = CondemnedMenuNative;
    GUI::Bindings api;
    ControllerKeyboard::State state;
    uintptr_t (__thiscall* render)(void*){};
    SafetyHookInline input, finish, mouse;
    constexpr int Columns = 10, Rows = 4;
    constexpr int Width = 27, Height = 22;
    constexpr wchar_t letters[] = L"1234567890qwertyuiopasdfghjkl-zxcvbnm._ ";
    constexpr wchar_t symbols[] = L"!@#$%&*()+=[]{}<>/\\:;'\"?,~|^_-\xE0\xE1\xE4\xE7\xE8\xE9\xF1\xF6\xFC ";
    static_assert(std::size(letters) == 41 && std::size(symbols) == 41);

    template<class T>
    T& Field(void* object, size_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    template<class R, class... Args>
    R Invoke(void* object, unsigned offset, Args... args)
    {
        auto method = Field<R(__thiscall*)(void*, Args...)>(*static_cast<void**>(object), offset);
        return method(object, args...);
    }

    // CMessageBox contains a CLTGUIWindow at 44 and holds pointers to its edit and OK controls.
    void* dialog{};
    void* edit{};
    void* keys[Rows * Columns + 1]{};
    RECT original{};
    int top{}, left{}, row{}, column{};
    bool shift{}, page{};
    int pending{ -1 }, closing{ -1 };

    bool Editing(void* box)
    {
        return Field<bool>(box, 1400) && Field<int>(box, 1396) == 2;
    }

    void Resize(void* box, int extra)
    {
        auto window = static_cast<uint8_t*>(box) + 44;
        POINT size{ original.right - original.left, original.bottom - original.top + extra };
        POINT pos{ original.left, original.top - extra / 2 };
        Invoke<void>(window, 64, &size);
        Invoke<void>(window, 52, &pos);
    }

    void Hide()
    {
        if (!dialog)
            return;
        Resize(dialog, 0);
        for (auto& key : keys)
            api.calls.Destroy(std::exchange(key, nullptr));
        dialog = edit = nullptr;
        pending = closing = -1;
        state.SetVisible(false);
    }

    wchar_t Character(int index)
    {
        auto ch = (page ? symbols : letters)[index];
        return shift ? wchar_t(towupper(ch)) : ch;
    }

    void Refresh()
    {
        for (int i = 0; i < Rows * Columns; ++i)
        {
            auto ch = Character(i);
            bool selected = i == row * Columns + column;
            wchar_t label[]{ selected ? L'[' : L' ', ch, selected ? L']' : L' ', 0 };
            api.calls.SetText(keys[i], ch == L' ' ? L"|_|" : label);
        }
        auto family = PadIcons();
        api.calls.SetText(keys[40], family == 2 ? L"L2 Aa   R2 #   Square <-   Options OK" :
            family == 3 ? L"ZL Aa   ZR #   Y <-   + OK" : L"LT Aa   RT #   X <-   Menu OK");
    }

    void Open(void* box)
    {
        auto window = static_cast<uint8_t*>(box) + 44;
        auto button = Field<void*>(box, 1388);
        dialog = box;
        edit = Field<void*>(box, 1384);
        original = Field<RECT>(window, 24);
        auto font = Field<GUI::Font>(button, 84);
        font.height = 16;
        auto scale = &Field<float>(button, 40);
        // Profile and save boxes leave different amounts of space below the buttons.
        int firstRow = Field<RECT>(button, 24).top + 30;
        int extra = firstRow + (Rows + 1) * Height + 8 - original.bottom;
        Resize(box, extra);
        left = (original.left + original.right - Columns * Width) / 2;
        top = firstRow - extra / 2;
        for (int i = 0; i <= Rows * Columns; ++i)
        {
            int x = left + i % Columns * Width;
            int y = top + i / Columns * Height;
            GUI::Create params{};
            params.rect = { x, y, x + (i == 40 ? Columns * Width : Width), y + Height };
            auto key = api.calls.MakeText(L" ", font, params);
            if (!key)
            {
                Hide();
                return;
            }
            keys[i] = key;
            api.At<void(__thiscall*)(void*, float*)>(GUI::Rva().textScale)(key, scale);
            for (size_t color : { 68, 72, 76 })
                Field<unsigned>(key, color) = Field<unsigned>(button, color);
        }
        row = 2;
        column = 0;
        shift = page = false;
        Refresh();
        state.SetVisible(true);
    }

    void __fastcall Finish(void* box, void*, int ok)
    {
        if (box == dialog)
            Hide();
        state.typing = false;
        finish.thiscall<void>(box, ok);
    }

    unsigned Buttons()
    {
        XINPUT_STATE snapshot{};
        DWORD slot{};
        if (!PadInput::Read(snapshot, slot))
            return 0;
        auto& pad = snapshot.Gamepad;
        auto b = pad.wButtons;
        unsigned keysDown = ((b & 15) << 4) | ((b & 0x300) << 2) | ((b & 0x4000) << 1) |
            (b & 0x3000) | ((b & 0x8000) >> 1) | ((b & 0x10) >> 4);
        if (pad.sThumbLX < -16000)
            keysDown |= 0x40;
        if (pad.sThumbLX > 16000)
            keysDown |= 0x80;
        if (pad.sThumbLY > 16000)
            keysDown |= 0x10;
        if (pad.sThumbLY < -16000)
            keysDown |= 0x20;
        if (pad.bLeftTrigger > 80 || b & XINPUT_GAMEPAD_LEFT_THUMB)
            keysDown |= 2;
        if (pad.bRightTrigger > 80)
            keysDown |= 4;
        return keysDown;
    }

    void Tick(void* box)
    {
        auto pad = Buttons();
        state.Sample(pad);
        auto edges = state.Press();
        if (state.ShouldOpen(Editing(box), PadUsedLast() || pad))
        {
            Open(box);
            return;
        }
        if (!dialog)
            return;
        // The menu mapper also sends Escape for B and Start. Keep it in this box until release.
        if (closing != -1)
        {
            if (!pad)
                Finish(box, nullptr, closing);
            return;
        }
        if (edges & 0x2001)
        {
            auto text = Invoke<const wchar_t*>(edit, 208);
            if (edges & 0x2000 || (text && *text))
                closing = !(edges & 0x2000);
            return;
        }
        int previous = row * Columns + column;
        if (edges & 6)
        {
            shift ^= bool(edges & 2);
            page ^= bool(edges & 4);
            Refresh();
        }
        row = state.Wrap(row + int(bool(edges & 0x20)) - int(bool(edges & 0x10)), Rows);
        column = state.Wrap(column + int(bool(edges & 0x80)) - int(bool(edges & 0x40)), Columns);
        if (edges & 0x8C00)
            Invoke<char>(edit, 108, edges & 0x8000 ? VK_BACK : edges & 0x400 ? VK_LEFT : VK_RIGHT, 0);
        if (pending >= 0 || (edges & 0x5000))
        {
            auto index = std::exchange(pending, -1);
            if (index >= 0)
            {
                row = index / Columns;
                column = index % Columns;
            }
            auto ch = edges & 0x4000 ? L' ' : Character(row * Columns + column);
            Invoke<char>(edit, 112, int(ch));
        }
        if (previous != row * Columns + column)
            Refresh();
    }

    uintptr_t __fastcall Render(void* box)
    {
        if (Editing(box) || state.latch || state.typing)
            Tick(box);
        if (dialog != box)
            return render(box);
        auto ok = Field<void*>(box, 1388);
        auto selected = std::exchange(Field<unsigned>(ok, 68), Field<unsigned>(ok, 72));
        auto result = render(box);
        Field<unsigned>(ok, 68) = selected;
        if (dialog == box)
        {
            ++CondemnedHud::menuDepth;
            for (int i = 0; i <= Rows * Columns; ++i)
            {
                api.Select(keys[i], i == row * Columns + column);
                Invoke<void>(keys[i], 16);
            }
            --CondemnedHud::menuDepth;
        }
        return result;
    }

    char __fastcall Input(void* box, void*, int key, int repeat)
    {
        if (Editing(box))
        {
            if (Buttons() || state.latch || closing != -1)
                return 1;
            if (dialog == box)
            {
                state.typing = true;
                Hide();
            }
        }
        return input.thiscall<char>(box, key, repeat);
    }

    char __fastcall Mouse(void* box, void*, int x, int y)
    {
        if (box == dialog)
        {
            auto scale = &Field<float>(keys[0], 40);
            int dx = int(x / scale[0]) - left;
            int dy = int(y / scale[1]) - top;
            if (dx >= 0 && dx < Columns * Width && dy >= 0 && dy < Rows * Height)
            {
                pending = dy / Height * Columns + dx / Width;
                return 1;
            }
        }
        return mouse.thiscall<char>(box, x, y);
    }

    struct Keyboard
    {
        Keyboard()
        {
            WFP::onGameInitEvent() += []()
            {
                auto module = GetModuleHandleW(L"GameClient.dll");
                api.Bind(module);
                auto at = [module](const char* pattern) { return hook::module_pattern(module, pattern).get_first(); };
                // Hud wraps CMessageBox::Render itself. Both interface paths call that wrapper.
                auto calls = hook::module_pattern(module, "8D 8E 8C 23 00 00 E8 ? ? ? ? 8B 0D ? ? ? ? 8B 11 FF 92");
                calls.count(2);
                render = reinterpret_cast<decltype(render)>(injector::GetBranchDestination(calls.get(0).get<void>(6)).as_int());
                for (int i = 0; i < 2; ++i)
                    injector::MakeCALL(calls.get(i).get<void>(6), Render, true);
                input = safetyhook::create_inline(at("56 8B F1 8A 86 78 05 00 00 84 C0 75 06 32 C0 5E C2 08 00 83 BE 74 05 00 00 02"), Input);
                finish = safetyhook::create_inline(at("56 8B F1 8A 86 78 05 00 00 84 C0 0F 84 ? ? ? ? 8B 46 2C 57"), Finish);
                mouse = safetyhook::create_inline(at("8A 81 78 05 00 00 84 C0 74 08 83 C1 2C 8B 01 FF 60 74"), Mouse);
            };
        }
    } keyboard;
}
