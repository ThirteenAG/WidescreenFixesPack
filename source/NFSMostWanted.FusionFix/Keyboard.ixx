module;

#include <stdafx.h>
#include "Shared/ControllerKeyboard.hpp"

export module Keyboard;

import ComVars;

namespace ProfileKeyboard
{
    // FEngTextInputObject stores its wide working string at +256 and its owner at +1044.
    struct Field
    {
        char original[256];
        wchar_t text[256];
        int length;
        char converted[256];
        int mode, events, limit;
        bool active;
        void* owner;
    };

    // FEKeyboard stores the 45 button objects at +432 and their disable tracks at +612.
    struct View
    {
        char base[48];
        int cursor, limit;
        bool replace, shift, caps, special;
        void* label;
        void* caret;
        void* header;
        void* letters[45];
        void* shadows[45];
        void* buttons[45];
        void* disabled[45];
        char* text;
    };

    // Front-end keyboard parameters used by the package constructor.
    struct Parameters
    {
        char prefix[804];
        int limit, mode;
        char text[156];
    };
    static_assert(offsetof(Field, owner) == 1044 && offsetof(View, text) == 792);

    ControllerKeyboard::State state;
    Field* field;
    View* view;
    Parameters** parameters;
    void** manager;
    View** current;
    int* open;
    void (__thiscall* Push)(void*, const char*, int, int, char);
    void (__thiscall* Pop)(void*, int);
    void (__thiscall* Accept)(void*);
    bool (__thiscall* Allowed)(Field*, int);
    char (__thiscall* Letter)(View*, int);
    void (__cdecl* Track)(void*, unsigned, int);
    void (__thiscall* Refresh)(View*);
    SafetyHookInline typing, notify;
    constexpr unsigned Select = 0xC407210;
    constexpr unsigned DeleteKey = 0xDB3D597C;
    constexpr unsigned Caps = 0xD7AD0DD9;

    FEObject* (__cdecl* Find)(const char*, unsigned);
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

    void UpdateKeys()
    {
        for (int i = 0; i < 45; ++i)
            Track(view->disabled[i], Allowed(field, uint8_t(Letter(view, i))) ? 1483353 : 1877952, 1);
    }

    void Close(int key)
    {
        if (!view)
            return;
        if (key == 13 && !view->text[0])
        {
            notify.unsafe_thiscall<void>(view, Select, view, 0, 0);
            return;
        }
        field->length = int(strlen(view->text));
        std::fill_n(field->text, 256, wchar_t{});
        std::copy_n(view->text, field->length, field->text);
        state.SetVisible(false);
        view = nullptr;
        *current = nullptr;
        *open = 0;
        Pop(*manager, 1);
        if (key && field->owner)
        {
            if (key == 13)
                Accept(field->owner);
            else
                typing.unsafe_thiscall<char>(field, key);
        }
    }

    char __fastcall Type(Field* self, void*, int key)
    {
        if (state.visible)
        {
            if (key == 13 || key == 27)
            {
                Close(key);
                return 1;
            }
            state.typing = true;
            Close(0);
        }
        return typing.unsafe_thiscall<char>(self, key);
    }

    void __fastcall Notify(View* screen, void*, unsigned msg, void* object, int a, int b)
    {
        if (state.visible)
        {
            if (!view)
            {
                view = screen;
                view->replace = false;
                UpdateIcons();
                Refresh(view);
                UpdateKeys();
            }
            if (msg == 0xB5AF2461 || msg == 0xE1FDE1D1)
                return Close(13);
            if (msg == 0x911AB364)
                return Close(27);
            if (msg == 0xC1A6F000 || msg == 0xC519BFC4)
                return;
            if (msg == Select && object)
            {
                auto i = std::find(std::begin(view->buttons), std::end(view->buttons), object);
                if (i != std::end(view->buttons) && (!Allowed(field, uint8_t(Letter(view, int(i - view->buttons)))) ||
                    int(strlen(view->text)) >= view->limit))
                    object = view; // FEKeyboard plays its refusal sound for a non-key object.
            }
        }
        notify.unsafe_thiscall<void>(screen, msg, object, a, b);
        if (view && (msg == Caps || msg == Select))
            UpdateKeys();
    }

    // Keyboard.fng has no PC hit testing. Its three rows use the centered 480-unit canvas.
    export void Mouse(HWND window, UINT message, WPARAM, LPARAM position)
    {
        if (!view || message != WM_LBUTTONDOWN)
            return;
        RECT client{};
        if (!GetClientRect(window, &client) || !client.bottom)
            return;
        float scale = 480.0f / client.bottom;
        float x = (short(LOWORD(position)) - client.right * 0.5f) * scale;
        float y = short(HIWORD(position)) * scale;
        if (x >= -228 && x < 231 && y >= 172 && y < 270)
        {
            constexpr int first[] = { 15, 30, 0 };
            int row = y < 202 ? 0 : y < 236 ? 1 : 2;
            int column = int((x + 228) / 30.6f);
            if (column < 15)
                Notify(view, nullptr, Select, view->buttons[first[row] + column], 0, 0);
        }
        else if (x >= -228 && x < 231 && y >= 301 && y < 331)
        {
            if (x >= 79)
                return Close(13);
            Notify(view, nullptr, x < -74 ? Caps : DeleteKey, nullptr, 0, 0);
        }
        else if (x >= -280 && x <= -232 && y >= 124 && y <= 150)
            Notify(view, nullptr, x < -256 ? 0x5073EF13 : 0xD9FEEC59, nullptr, 0, 0);
    }

    export bool Pad(unsigned buttons, bool& allowSelect)
    {
        allowSelect = view && !state.latch;
        return state.Sample(buttons);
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
            if (edges & 8)
                return Close(13);
            unsigned message = edges & 0x8000 ? DeleteKey : edges & 0x400 ? 0x5073EF13 :
                edges & 0x800 ? 0xD9FEEC59 : edges & 0x103 ? Caps : 0;
            if (message)
                Notify(view, nullptr, message, nullptr, 0, 0);
        }
        if (state.ShouldOpen(field->active && field->owner && field->mode == 6, usingPad))
        {
            auto& args = **parameters;
            args.limit = field->limit;
            args.mode = 1;
            memset(args.text, 0, sizeof(args.text));
            for (int i = 0; i < field->length; ++i)
                args.text[i] = char(field->text[i]);
            state.SetVisible(true);
            Push(*manager, "Keyboard.fng", 0, 0, 0);
        }
    }

    export void Init()
    {
        auto close = hook::pattern("8B 0D ? ? ? ? 6A 01 E8 ? ? ? ? 5F C7 05 ? ? ? ? 00 00 00 00 C7 05 ? ? ? ? 00 00 00 00 5E C2 10 00");
        manager = *close.get_first<void**>(2);
        current = *close.get_first<View**>(16);
        open = *close.get_first<int*>(26);
        Pop = reinterpret_cast<decltype(Pop)>(injector::GetBranchDestination(close.get_first(8)).as_int());
        parameters = *hook::pattern("A1 ? ? ? ? 81 EC 20 08 00 00 53 55 56 05 2C 03 00 00").get_first<Parameters**>(1);
        field = *hook::pattern("50 51 56 B9 ? ? ? ? 89 7E 04 C7 46 08 00 00 00 00 E8").get_first<Field*>(4);
        // Push only (command 2). The sibling replace command also destroys the PC field owner.
        Push = reinterpret_cast<decltype(Push)>(hook::pattern("8B 4C 24 14 51 8B 0E 57 E8 ? ? ? ? 8B 3D ? ? ? ? 33 F6 8D A4 24").get_first(-100));
        Accept = reinterpret_cast<decltype(Accept)>(hook::pattern("83 3D ? ? ? ? 06 56 8B F1 75 2B 8B 0D ? ? ? ? 68 ? ? ? ? 68 00 01 00 00").get_first());
        Allowed = reinterpret_cast<decltype(Allowed)>(hook::pattern("8A 81 10 04 00 00 84 C0 0F 84 9B 00 00 00 8B 81 14 04 00 00").get_first());
        Letter = reinterpret_cast<decltype(Letter)>(hook::pattern("51 8B D1 8A 42 39 84 C0 8A 4A 3A 88 44 24 03").get_first());
        Find = reinterpret_cast<decltype(Find)>(hook::pattern("8B 44 24 04 85 C0 74 20 8B 0D ? ? ? ? 50 E8 ? ? ? ? 85 C0 74 10 8B 4C 24 08 51 8B C8 E8 ? ? ? ? 85 C0 75 02 33 C0 C3").get_first());
        Track = reinterpret_cast<decltype(Track)>(hook::pattern("57 8B 7C 24 08 85 FF 74 2D 8B 44 24 0C 56 50 8B CF").get_first());
        Refresh = reinterpret_cast<decltype(Refresh)>(hook::pattern("81 EC 80 01 00 00 56 8B F1 8B 46 3C 8B 50 1C").get_first());
        typing = safetyhook::create_inline(hook::pattern("56 8B F1 8A 86 10 04 00 00 84 C0 0F 84 9E 00 00 00").get_first(), Type);
        notify = safetyhook::create_inline(hook::pattern("8B 44 24 04 3D 61 24 AF B5 56 8B F1").get_first(), Notify);
    }
}
