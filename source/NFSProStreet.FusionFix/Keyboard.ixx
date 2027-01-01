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
        struct Methods
        {
            void* slots[7];
            void (__thiscall* accept)(InputObject*);
            void (__thiscall* cancel)(InputObject*);
        }* methods;
        wchar_t text[156];
        char converted[320];
        Edit* edit;
        int delay;
    };

    struct View
    {
        char base[400];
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
    int (__thiscall* PlayerMask)(void*);
    void (__cdecl* SetTitle)(const char*, unsigned, unsigned);
    struct ScreenState
    {
        int mode, limit;
        const char* text;
        const char* title;
        View* screen;
    };
    ScreenState* package;
    void (__thiscall* Refresh)(Edit*);
    void (__cdecl* Free)(Edit*);
    struct CodeMenu
    {
        char base[64];
        int promo;
    };
    CodeMenu** codeMenu;
    unsigned title;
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
        char base[68];
        FEMinList objects;
        char padding[56];
        FEObject* focus;
    };
    Package* (__thiscall* FindPackage)(void*, const char*);
    bool playStation;
    std::vector<FEObject*> hidden;

    // The PC dialog is wider than Keyboard.fng. Keep its original visibility on return.
    void HideDialog()
    {
        for (auto node = static_cast<Package*>(parent->owner)->objects.head; node; node = node->next)
        {
            auto object = static_cast<FEObject*>(node);
            if (!(object->Flags & 1))
            {
                hidden.push_back(object);
                object->Flags |= 0x400001;
            }
        }
    }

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
            { "START", "XBOX_KEY_SPC", "PS_KEY_SPC" },
            { "SELECT", "XBOX_KEY_3", "PS_KEY_3" },
            { "L1", "XBOX_KEY_3", "PS_KEY_3" },
            { "R1", "XBOX_KEY_4", "PS_KEY_4" },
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
            notify.unsafe_thiscall<void>(view, DeleteKey, nullptr, 0, 0);
            return;
        }
        parent->cursor = input->edit->cursor;
        parent->replace = false;
        Free(input->edit);
        input->edit = parent;
        state.SetVisible(false);
        view = nullptr;
        package->screen = nullptr;
        Pop(*manager, 1);
        for (auto object : hidden)
            object->Flags = (object->Flags & ~1u) | 0x400000;
        hidden.clear();
        Refresh(parent);
        pending = key;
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
                HideDialog();
                input->edit->replace = false;
                SetTitle("Keyboard.fng", 0x59C69891, title);
                UpdateIcons();
            }
            if (msg == 0xB5AF2461 || msg == 0xE1FDE1D1)
                return;
            if (msg == 0x911AB364)
                return Close(27);
            if (parent->mode != 0 && (msg == 0xC1A6F000 || msg == 0xC519BFC4))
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
        if (x >= -175.5f && x < 175.5f && y >= 196 && y < 277)
        {
            constexpr int first[] = { 15, 30, 0 };
            int row = y < 223 ? 0 : y < 250 ? 1 : 2;
            int column = int((x + 175.5f) / 27.0f);
            if (column < 13)
                Notify(view, nullptr, Select, view->buttons[first[row] + column], 0, 0);
        }
        else if (x >= -179 && x < 179 && y >= 278 && y < 305)
        {
            if (x >= -14)
                return Close(13);
            Notify(view, nullptr, DeleteKey, nullptr, 0, 0);
        }
        else if (std::abs(x) >= 153 && std::abs(x) <= 181 && y >= 158 && y <= 188)
            Notify(view, nullptr, x < 0 ? 0x5073EF13 : 0xD9FEEC59, nullptr, 0, 0);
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
                        if (button->NameHash >= 0x670BAE50 && button->NameHash <= 0x670BAE56)
                            return Close(13);
                        bool erase = (button->NameHash >= 0x670BAE33 && button->NameHash <= 0x670BAE36) ||
                            button->NameHash == 0x670BAE4E || button->NameHash == 0x670BAE4F;
                        Notify(view, nullptr, erase ? DeleteKey : Select, button, 0, 0);
                    }
                }
                return;
            }
            if (edges & 8)
                return Close(13);
            unsigned message = edges & 0x8000 ? DeleteKey : edges & 0x400 ? 0x5073EF13 :
                edges & 0x800 ? 0xD9FEEC59 : edges & 0x1000 ? 0xC1A6F000 :
                (edges & 0x100) && parent->mode == 0 ? 0xC519BFC4 : edges & 0x103 ? Caps : 0;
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
                    input->methods->accept(input);
                else
                    input->methods->cancel(input);
            }
            return;
        }
        auto edit = input->edit;
        if (state.ShouldOpen(*dialog && edit && (edit->mode == 6 || (edit->mode == 0 && edit->limit == 26)) && input->delay >= 30, usingPad))
        {
            parent = edit;
            auto n = wcslen(input->text);
            std::copy_n(input->text, n, initial);
            initial[n] = 0;
            package->limit = edit->limit;
            package->mode = edit->mode;
            package->text = initial;
            package->title = nullptr;
            title = edit->mode == 6 ? 0x91681B6C : (*codeMenu)->promo ? 0xCB264EAD : 0x8926193C;
            state.SetVisible(true);
            Push(*static_cast<void**>(*manager), "Keyboard.fng", PlayerMask(*manager));
        }
    }

    export void Init()
    {
        auto setup = hook::pattern("8B 0D ? ? ? ? 85 C9 74 05 E9 ? ? ? ? 8B 0D ? ? ? ? 56 68 ? ? ? ? 8B F1 E8 ? ? ? ? 83 3D");
        dialog = *setup.get_first<Dialog**>(2);
        manager = *setup.get_first<void**>(17);
        Push = reinterpret_cast<decltype(Push)>(injector::GetBranchDestination(setup.get_first(90)).as_int());
        PlayerMask = reinterpret_cast<decltype(PlayerMask)>(injector::GetBranchDestination(setup.get_first(77)).as_int());
        InControl = reinterpret_cast<decltype(InControl)>(hook::pattern("8B 01 05 D8 00 00 00 74 14 8B 40 0C 85 C0 74 0D 83 78 20 00 75 0C 8B 40 08 85 C0 75 F3").get_first());
        auto keyboard = hook::pattern("A1 ? ? ? ? 8B 4F 04 8B 15 ? ? ? ? 6A 00 50 A1 ? ? ? ? 68 46 EF DE A2 68 48 86 4E B2 51 52 50 B9 ? ? ? ? E8");
        input = *keyboard.get_first<InputObject*>(36);
        package = *keyboard.get_first<ScreenState*>(10);
        codeMenu = *hook::pattern("8B 3D ? ? ? ? 6A 00 6A 00 6A 1A 68 3C 19 26 89 E8").get_first<CodeMenu**>(2);
        Free = reinterpret_cast<decltype(Free)>(injector::GetBranchDestination(hook::pattern("56 E8 ? ? ? ? 83 C4 04 5F C7 85 7C 02 00 00 00 00 00 00 C7 85 80 02 00 00").get_first(1)).as_int());
        SetTitle = reinterpret_cast<decltype(SetTitle)>(hook::pattern("8B 44 24 1C 85 C0 74 6F 8B 0D ? ? ? ? 50 E8 ? ? ? ? 85 C0 74 5F 8B 4C 24 20").get_first(-35));
        Pop = reinterpret_cast<decltype(Pop)>(hook::pattern("56 57 8B F1 8B 0E 6A 64 E8 ? ? ? ? 8B 4C 24 0C 85 C9 7E 04 3B C8").get_first());
        auto image = hook::pattern("8B 44 24 04 85 C0 74 26 ? ? ? ? ? ? 50 E8 ? ? ? ? 85 C0 74 16 8B 4C 24 08 51 8B C8 E8 ? ? ? ? 85 C0 74 06 83 78 18 01 74 02 33 C0");
        Find = reinterpret_cast<decltype(Find)>(image.get_first());
        FindPackage = reinterpret_cast<decltype(FindPackage)>(injector::GetBranchDestination(image.get_first(15)).as_int());
        Refresh = reinterpret_cast<decltype(Refresh)>(injector::GetBranchDestination(hook::pattern("8B CE 75 16 E8 ? ? ? ? 8B CE 8A D8 E8 ? ? ? ? 8A C3 5B 5F 5E C2 04 00").get_first(13)).as_int());
        typing = safetyhook::create_inline(hook::pattern("56 57 8B 7C 24 0C 85 FF 8B F1 75 07 5F 32 C0 5E C2 04 00 57 E8").get_first(), Type);
        notify = safetyhook::create_inline(hook::pattern("8B 44 24 04 3D 13 EF 73 50 57 8B F9 77 47 74 35 3D 10 72 40 0C").get_first(), Notify);
    }
}
