module;

#include <stdafx.h>
#include "Shared/ControllerKeyboard.hpp"

export module Keyboard;

import ComVars;

namespace ProfileKeyboard
{
    // FEKeyboardInput has one active edit at +636. Both screens share its wide buffer.
    struct Edit
    {
        bool replace;
        int mode;
        wchar_t* text;
        int capacity, limit;
        void* label;
        void* caret;
        int cursor, scroll;
        void* owner;
    };

    struct InputObject
    {
        void* methods;
        wchar_t text[156];
        char converted[320];
        Edit* edit;
        int delay;
    };

    struct View
    {
        char base[408];
        void* buttons[45];
    };

    static_assert(offsetof(InputObject, edit) == 636 && sizeof(Edit) == 40);

    ControllerKeyboard::State state;
    InputObject* input;
    Edit* parent;
    View* view;
    void** manager;
    void (__thiscall* Push)(void*, const char*, int);
    void (__thiscall* Pop)(void*, int);
    SafetyHookInline accept, cancel;
    void (__cdecl* SetTitle)(const char*, unsigned, unsigned);
    struct ScreenState
    {
        bool active;
        View* screen;
    };
    ScreenState* package;
    void (__thiscall* Refresh)(Edit*);
    void (__cdecl* Free)(Edit*);
    void (__cdecl* Configure)(int, int, int, int, const char*, int);
    char initial[156];
    bool dispatch;
    struct Dialog
    {
        struct Methods
        {
            void* destroy;
            void (__thiscall* message)(Dialog*, unsigned, void*, int, int);
        }* methods;
    };
    Dialog** dialog;
    int pending;
    bool (__thiscall* InControl)(void*, const char*);
    SafetyHookInline typing, notify;
    constexpr unsigned Select = 0xC407210;
    constexpr unsigned DeleteKey = 0xDB3D597C;
    constexpr unsigned Caps = 0xD7AD0DD9;

    FEObject* (__cdecl* Find)(const char*, unsigned);
    // FEPackage::SetCurrentButton stores the focused object at +140.
    struct Package
    {
        char base[140];
        FEObject* focus;
    };
    Package* (__thiscall* FindPackage)(void*, const char*);
    bool playStation;

    void UpdateIcons()
    {
        struct Icon
        {
            const char* name;
            const char* xbox;
            const char* ps;
        };
        constexpr Icon icons[] =
        {
            { "SQUARE", "XBOX_KEY_2", "PS_KEY_2" },
            { "CIRCLE", "XBOX_KEY_ESC", "PS_KEY_ESC" },
            { "START", "XBOX_KEY_4", "PS_KEY_4" },
            { "SELECT", "XBOX_KEY_3", "PS_KEY_3" },
            { "L1", "XBOX_L1", "PS_L1" },
            { "R1", "XBOX_R1", "PS_R1" },
        };
        for (auto& icon : icons)
        {
            if (auto image = Find("Keyboard.fng", bStringHash(icon.name)))
            {
                image->Handle = bStringHash(playStation ? icon.ps : icon.xbox);
                image->Flags |= 0x2400000;
            }
        }
    }

    void Close(int key)
    {
        if (!view || !input->edit || input->edit == parent)
            return;
        if (key == 13 && !input->text[0])
        {
            notify.unsafe_thiscall<void>(view, 0xB5AF2461u, nullptr, 0, 0);
            return;
        }
        parent->cursor = input->edit->cursor;
        parent->replace = false;
        Free(input->edit);
        input->edit = parent;
        state.SetVisible(false);
        view = nullptr;
        package->active = false;
        package->screen = nullptr;
        Pop(*manager, 1);
        Refresh(parent);
        pending = key;
    }

    // The PC dialog processes pad confirm independently of the focused package.
    void __fastcall Accept(InputObject* self)
    {
        if (!state.visible)
            accept.unsafe_thiscall<void>(self);
    }

    void __fastcall Cancel(InputObject* self)
    {
        if (!state.visible)
            cancel.unsafe_thiscall<void>(self);
    }

    char __fastcall Type(Edit* edit, void*, int key)
    {
        if (view && !dispatch && edit == input->edit)
        {
            state.typing = true;
            Close(0);
            edit = parent;
        }
        return typing.unsafe_thiscall<char>(edit, key);
    }

    void __fastcall Notify(View* screen, void*, unsigned msg, void* object, int a, int b)
    {
        if (state.visible)
        {
            if (!view)
            {
                view = screen;
                input->edit->replace = false;
                SetTitle("Keyboard.fng", 0x59C69891, parent->mode == 5 ? 0x91681B6C : 0x9BAB6A1F);
                UpdateIcons();
            }
            if (msg == 0xB5AF2461 || msg == 0xE1FDE1D1)
                return;
            if (msg == 0x911AB364)
                return Close(27);
            if (msg == 0xC1A6F000 || msg == 0xC519BFC4)
                return;
        }
        auto previous = std::exchange(dispatch, true);
        notify.unsafe_thiscall<void>(screen, msg, object, a, b);
        dispatch = previous;
    }

    // Keyboard.fng has no PC hit testing. Its three rows use the centered 480-unit canvas.
    export void Mouse(HWND window, UINT message, WPARAM key, LPARAM position)
    {
        if (view && message == WM_KEYDOWN && (key == VK_RETURN || key == VK_ESCAPE))
            return Close(int(key));
        if (!view || message != WM_LBUTTONDOWN)
            return;
        RECT client{};
        if (!GetClientRect(window, &client) || !client.bottom)
            return;
        float scale = 480.0f / client.bottom;
        float x = (short(LOWORD(position)) - client.right * 0.5f) * scale;
        float y = short(HIWORD(position)) * scale;
        if (x >= -222 && x < 214 && y >= 188 && y < 287)
        {
            constexpr int first[] = { 15, 30, 0 };
            int row = y < 220 ? 0 : y < 254 ? 1 : 2;
            int column = int((x + 223) / 34.0f);
            if (column < 15)
                Notify(view, nullptr, Select, view->buttons[first[row] + column], 0, 0);
        }
        else if (x >= -220 && x < 217 && y >= 290 && y < 318)
        {
            if (x >= -53)
                return Close(13);
            Notify(view, nullptr, DeleteKey, nullptr, 0, 0);
        }
        else if (x >= -290 && x <= -234 && y >= 156 && y <= 184)
            Notify(view, nullptr, x < -262 ? 0x5073EF13 : 0xD9FEEC59, nullptr, 0, 0);
    }

    export bool Pad(unsigned buttons, bool& allowNavigation)
    {
        allowNavigation = view && !state.latch;
        return state.Sample(buttons) || pending;
    }

    export void Tick(bool usingPad, bool ps)
    {
        if (playStation != ps)
        {
            playStation = ps;
            if (view)
                UpdateIcons();
        }
        auto edges = state.Press();
        if (view && edges)
        {
            if (edges & 0x2000)
                return Close(27);
            if (edges & 0x4000)
            {
                if (auto screen = FindPackage(*manager, "Keyboard.fng"))
                {
                    if (auto button = screen->focus)
                    {
                        // Each column in the footer has its own button.
                        if (button->NameHash >= 0x670BAE4F && button->NameHash <= 0x670BAE56)
                            return Close(13);
                        bool erase = (button->NameHash >= 0x670BAE33 && button->NameHash <= 0x670BAE36) ||
                            button->NameHash == 0x670BAE4E;
                        Notify(view, nullptr, erase ? DeleteKey : Select, button, 0, 0);
                    }
                }
                return;
            }
            if (edges & 8)
                return Close(13);
            unsigned message = edges & 0x8000 ? DeleteKey : edges & 0x400 ? 0x5073EF13 :
                edges & 0x800 ? 0xD9FEEC59 : edges & 0x103 ? Caps : 0;
            if (message)
                Notify(view, nullptr, message, nullptr, 0, 0);
        }
        // QueuePackagePop is asynchronous. Let the PC dialog regain control before notifying it.
        if (pending)
        {
            if (input->edit != parent || !*dialog)
                pending = 0;
            else if (InControl(*manager, static_cast<const char**>(parent->owner)[3]))
            {
                bool submit = std::exchange(pending, 0) == 13;
                // The screen advances the menu state. The input object ends text capture.
                auto screen = *dialog;
                screen->methods->message(screen, submit ? 0xB5AF2461 : 0x911AB364, nullptr, 0, 0);
                if (submit)
                    accept.unsafe_thiscall<void>(input);
                else
                    cancel.unsafe_thiscall<void>(input);
            }
            return;
        }
        auto edit = input->edit;
        if (state.ShouldOpen(*dialog && edit && (edit->mode == 5 || edit->mode == 6) && input->delay >= 30, usingPad))
        {
            parent = edit;
            auto n = wcslen(input->text);
            std::copy_n(input->text, n, initial);
            initial[n] = 0;
            Configure(0, 0, edit->limit, edit->mode, initial, 0);
            state.SetVisible(true);
            Push(*manager, "Keyboard.fng", 0);
        }
    }

    export void Init()
    {
        dialog = *hook::pattern("6A 15 6A 00 C7 44 24 1C 00 00 00 00 E8 ? ? ? ? 83 C4 0C 8B CE C7 05 ? ? ? ? 00 00 00 00").get_first<Dialog**>(24);
        InControl = reinterpret_cast<decltype(InControl)>(hook::pattern("8B 01 05 D8 00 00 00 74 15 8B 40 0C 85 C0 74 0E 8B 48 20 85 C9 75 0C 8B 40 08 85 C0 75 F2 32 C0 C2 04 00").get_first());
        input = *hook::pattern("68 46 EF DE A2 68 48 86 4E B2 51 52 50 B9 ? ? ? ? C7 44 24 2C").get_first<InputObject*>(14);
        auto confirm = hook::pattern("8B 0F 6A 00 6A FF 56 6A 00 68 12 87 5B DA E8 ? ? ? ? 8B 76 04 85 F6");
        manager = *confirm.get_first<void**>(-20);
        package = *hook::pattern("89 15 ? ? ? ? C6 05 ? ? ? ? 01 C3 CC CC CC CC CC CC").get_first<ScreenState*>(8);
        SetTitle = reinterpret_cast<decltype(SetTitle)>(injector::GetBranchDestination(hook::pattern("68 41 C3 5D FD 68 4C B4 AD 42 52 E8").get_first(11)).as_int());
        accept = safetyhook::create_inline(confirm.get_first(-36), Accept);
        Free = reinterpret_cast<decltype(Free)>(injector::GetBranchDestination(confirm.get_first(56)).as_int());
        cancel = safetyhook::create_inline(hook::pattern("8B 0F 6A 00 6A FF 56 6A 00 68 88 06 D3 C9 E8 ? ? ? ? 8B 76 04 85 F6").get_first(-36), Cancel);
        Configure = reinterpret_cast<decltype(Configure)>(hook::pattern("8B 44 24 04 8B 4C 24 08 8B 54 24 10 A3 ? ? ? ? 8B 44 24 0C 89 0D ? ? ? ? 8B 4C 24 14 89 15").get_first());
        Push = reinterpret_cast<decltype(Push)>(hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 83 3D ? ? ? ? 06 75 05 E8 ? ? ? ? 8B 0D ? ? ? ? 57 E8 ? ? ? ? 85 C0 74 07 8B 4C 24 10 89 48 2C 8B CE E8 ? ? ? ? 8B 0E 50 57 E8 5D").get_first());
        Pop = reinterpret_cast<decltype(Pop)>(hook::pattern("56 57 8B F1 8B 0E 6A 64 E8 ? ? ? ? 8B 4C 24 0C 85 C9 7E 04 3B C8").get_first());
        auto image = hook::pattern("8B 44 24 04 85 C0 74 26 8B 0D ? ? ? ? 50 E8 ? ? ? ? 85 C0 74 16 8B 4C 24 08 51 8B C8 E8 ? ? ? ? 85 C0 74 06 83 78 18 01 74 02 33 C0");
        Find = reinterpret_cast<decltype(Find)>(image.get_first());
        FindPackage = reinterpret_cast<decltype(FindPackage)>(injector::GetBranchDestination(image.get_first(15)).as_int());
        Refresh = reinterpret_cast<decltype(Refresh)>(hook::pattern("81 EC 48 01 00 00 56 8B F1 8B 46 08 57 50 E8 ? ? ? ? 8B 46 04").get_first());
        typing = safetyhook::create_inline(hook::pattern("56 57 8B 7C 24 0C 85 FF 8B F1 74 0A 57 E8 ? ? ? ? 84 C0 75 07 5F 32 C0").get_first(), Type);
        notify = safetyhook::create_inline(hook::pattern("8B 44 24 04 3D C4 BF 19 C5 57 8B F9 0F 87").get_first(), Notify);
    }
}
