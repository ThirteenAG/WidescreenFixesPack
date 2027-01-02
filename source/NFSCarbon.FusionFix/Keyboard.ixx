module;

#include <stdafx.h>
#include "Shared/ControllerKeyboard.hpp"

export module Keyboard;

import ComVars;
import StaticText;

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
        char base[44];
        bool shift, caps;
        char alternate, reserved;
        FEObject* letters[45];
        FEObject* shadows[45];
        void* buttons[45];
    };

    static_assert(offsetof(View, buttons) == 408);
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

    void (__thiscall* UpdateVisuals)(View*);

    FEObject* trigger;
    FEObject* (__thiscall* FindObject)(Package*, unsigned);
    int (__cdecl* Print)(FEObject*, const char*, ...);
    void (__cdecl* SetScript)(FEObject*, unsigned, bool);
    FEObject* caseLetters[2];

    struct Group : FEObject
    {
        char padding[0x60 - sizeof(FEObject)];
        int count;
        FEObject* head;
        FEObject* tail;

        void Append(FEObject* object)
        {
            object->next = nullptr;
            object->prev = tail;
            if (tail)
                tail->next = object;
            else
                head = object;
            tail = object;
            ++count;
        }
    };

    // Use the letter key's focus scripts for the text only. The actual cursor stays on its key.
    void UpdateCase()
    {
        for (int i = 0; i < 2; ++i)
            if (caseLetters[i])
                SetScript(caseLetters[i], view->caps == (i == 0) ? 0x249DB7B7 : 0x7AB5521A, true);
    }

    void AddCaseKeys()
    {
        caseLetters[0] = caseLetters[1] = nullptr;
        auto keyboard = FindPackage(*manager, "Keyboard.fng");
        if (!keyboard || parent->mode != 5)
            return;

        // The last two groups on the number row contain only the background and a dark overlay.
        // Cloning both layers of A preserves the local offsets, font and shadow. The groups own them.
        for (int i = 0; i < 2; ++i)
        {
            auto group = static_cast<Group*>(FindObject(keyboard, 0x5727995E + i));
            if (!group || group->Type != FE_Group)
                continue;
            unsigned name = bStringHash(i ? "WFP_LOWER" : "WFP_UPPER");
            if (auto existing = FindObject(keyboard, name))
            {
                caseLetters[i] = existing;
                continue;
            }
            if (group->count != 2 || !group->tail || group->tail->Type != FE_Image)
                continue;
            auto shadow = NFSCStaticText::Clone(reinterpret_cast<uint8_t*>(view->shadows[15]));
            auto letter = NFSCStaticText::Clone(reinterpret_cast<uint8_t*>(view->letters[15]));
            if (!letter || !shadow)
            {
                NFSCStaticText::Destroy(shadow);
                NFSCStaticText::Destroy(letter);
                continue;
            }
            group->tail->Flags |= 1;
            for (auto layer : { shadow, letter })
            {
                auto text = reinterpret_cast<FEObject*>(layer);
                text->NameHash = layer == letter ? name : bStringHash(i ? "WFP_LOWER_SHADOW" : "WFP_UPPER_SHADOW");
                Print(text, "%c", i ? 'a' : 'A');
                group->Append(text);
            }
            caseLetters[i] = reinterpret_cast<FEObject*>(letter);
        }
        UpdateCase();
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
            { "START", "XBOX_KEY_4", "PS_KEY_4" },
            { "SELECT", "XBOX_KEY_3", "PS_KEY_3" },
            { "L1", "XBOX_L1", "PS_L1" },
            { "R1", "XBOX_R1", "PS_R1" },
        };
        // The three spare number tiles have no FEStrings. Use the first tile's
        // dark overlay for the trigger, keeping the key background underneath.
        trigger = parent->mode == 5 ? Find("Keyboard.fng", 0x8032987C) : nullptr;
        if (trigger)
        {
            trigger->Handle = bStringHash(playStation ? "PS_LT" : "XBOX_LT");
            trigger->Flags |= 0x2400000;
        }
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
                AddCaseKeys();
            }
            // The native Caps handler skips aliases even though their letter map has both cases.
            if (parent->mode == 5 && (msg == Caps || (msg == Select && object && object == screen->buttons[10])))
            {
                screen->shift = false;
                screen->caps = !screen->caps;
                UpdateVisuals(screen);
                return UpdateCase();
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
            if (row == 2 && column >= 10 && parent->mode == 5)
                return Notify(view, nullptr, Caps, nullptr, 0, 0);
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
        // The tile's animation sets its FEColor to translucent black.
        if (view && trigger && trigger->pData)
            std::fill_n(reinterpret_cast<uint32_t*>(trigger->pData), 4, 255u);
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
        auto print = hook::pattern("0F BE FB 57 68 ? ? ? ? 50 E8 ? ? ? ? 8B 0E 57 68 ? ? ? ? 51 E8");
        Print = reinterpret_cast<decltype(Print)>(injector::GetBranchDestination(print.get_first(10)).as_int());
        auto script = hook::pattern("8B 8E 68 01 00 00 F6 D8 6A 01 1B C0 25 67 05 06 00 05 59 A2 16 00 50 51 E8");
        SetScript = reinterpret_cast<decltype(SetScript)>(injector::GetBranchDestination(script.get_first(24)).as_int());
        UpdateVisuals = reinterpret_cast<decltype(UpdateVisuals)>(hook::pattern("89 7C 24 14 33 ED 8D B7 E4 00 00 00 55 8B CF E8 ? ? ? ? 8A D8").get_first(-9));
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
        FindObject = reinterpret_cast<decltype(FindObject)>(injector::GetBranchDestination(image.get_first(31)).as_int());
        Refresh = reinterpret_cast<decltype(Refresh)>(hook::pattern("81 EC 48 01 00 00 56 8B F1 8B 46 08 57 50 E8 ? ? ? ? 8B 46 04").get_first());
        typing = safetyhook::create_inline(hook::pattern("56 57 8B 7C 24 0C 85 FF 8B F1 74 0A 57 E8 ? ? ? ? 84 C0 75 07 5F 32 C0").get_first(), Type);
        notify = safetyhook::create_inline(hook::pattern("8B 44 24 04 3D C4 BF 19 C5 57 8B F9 0F 87").get_first(), Notify);
    }
}
