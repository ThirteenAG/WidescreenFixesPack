module;

#include <stdafx.h>
#include "Shared/ControllerKeyboard.hpp"

export module Keyboard;

namespace ProfileKeyboard
{
    constexpr char Package[] = "UI_VirtualKeyboard.fng";

    // PC text input state. The active FEngTextInputObject is at +532.
    struct Field
    {
        char original[256], text[256];
        int length, mode, events, limit;
        bool active;
        void** owner;
    };

    // FEKeyboard screen. Cursor at +84, key buttons at +292, text buffer at +520.
    struct View
    {
        void** table;
        const char* name;
        char padding[76];
        int cursor, limit;
        bool replace, shift, caps, special;
        void* label;
        void* caret;
        void* letters[47];
        void* buttons[47];
        void* controls[5];
        void* controlButtons[5];
        char* text;
    };
    static_assert(offsetof(View, text) == 520 && offsetof(Field, owner) == 532);

    ControllerKeyboard::State state;
    Field* field;
    View* view;
    int* limit;
    int* open;
    char* heading;
    void (__cdecl* Show)(const char*, const char*, int, int);
    void (__cdecl* Pop)(const char*);
    char (__thiscall* Character)(Field*, int);
    void (__thiscall* Refresh)(View*);
    SafetyHookInline notify;
    void (__cdecl* Sound)(const char*, int);
    const char* (__cdecl* Localize)(unsigned);
    char (__thiscall* Letter)(View*, int);
    bool (__thiscall* Allowed)(Field*, int);
    void (__thiscall* Accept)(void*);
    SafetyHookInline typing;
    void* (__cdecl* Find)(const char*, unsigned);
    void (__cdecl* Hide)(void*);
    void (__cdecl* Reveal)(void*);
    void (__cdecl* Print)(void*, const char*, ...);
    void* entry;
    export enum class Icons { Xbox, PlayStation, Off };
    Icons style;
    bool specials, space;

    // The top row is shared. Only the 34 letter keys change on the special page.
    bool CanUseSpecials()
    {
        auto shift = view->shift;
        auto caps = view->caps;
        view->special = true;
        view->shift = false;
        bool any = false;
        for (bool upper : { false, true })
        {
            view->caps = upper;
            for (int i = 13; i < 47; ++i)
                any |= Allowed(field, uint8_t(Letter(view, i)));
        }
        view->special = false;
        view->shift = shift;
        view->caps = caps;
        return any;
    }

    void* selected;

    // Restore the console footer strings and replace only the JOY_EVENT tokens.
    void Footer()
    {
        bool ps = style == Icons::PlayStation;
        auto icon = [](unsigned hash, const char* texture)
        {
            auto object = Find(Package, hash);
            if (style == Icons::Off)
                Hide(object);
            else
            {
                Print(object, "$%s$", texture);
                Reveal(object);
            }
        };
        icon(0xC6F00A18, ps ? "BUTTON_SQUARE" : "BUTTON_X");
        icon(0x2A7D443D, ps ? "BUTTON_R2" : "BUTTON_RT");
        Reveal(Find(Package, 0xCA67C5A7));
        auto title = Find(Package, 0xBF8EC481);
        if (!specials)
        {
            Hide(title);
            Hide(Find(Package, 0x04C913F7));
        }
        else
        {
            icon(0x04C913F7, ps ? "BUTTON_L2" : "BUTTON_LT");
            Reveal(title);
        }
    }

    void Close(int key)
    {
        if (!view)
            return;
        if (key == 13 && !view->text[0])
        {
            Sound(Package, 19);
            return;
        }
        if (field->owner)
        {
            field->length = int(strlen(view->text));
            // The PC WM_CHAR handler appends without writing a terminator.
            memset(field->text, 0, sizeof(field->text));
            memcpy(field->text, view->text, field->length);
        }
        if (key)
            Sound(Package, key == 13 ? 24 : 10);
        view = nullptr;
        selected = nullptr;
        *open = 0;
        state.SetVisible(false);
        if (field->owner)
            Reveal(entry);
        Pop(Package);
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
                if (view)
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
                strcpy_s(view->text, 256, field->text);
                specials = CanUseSpecials();
                space = Allowed(field, 32);
                if (!space)
                    Hide(view->controls[4]);
                Footer();
                view->cursor = field->length;
                Refresh(view);
            }
            if ((!specials && msg == 0x5073EF13) ||
                (!space && msg == 0xC407210 && object == view->controlButtons[4]))
                return;
            if (msg == 0xABC08912 && object)
                selected = object;
            if (msg == 0xB5AF2461 || (msg == 0xC407210 && object == screen->controlButtons[1]))
                return Close(13);
            if (msg == 0x911AB364)
                return Close(27);
            if (msg == 0xC407210 && object)
            {
                auto i = std::find(std::begin(view->buttons), std::end(view->buttons), object);
                int c = i != std::end(view->buttons) ? uint8_t(Letter(view, int(i - view->buttons))) :
                    object == view->controlButtons[4] ? 32 : -1;
                if (c >= 0 && (!Allowed(field, c) || int(strlen(view->text)) >= view->limit))
                {
                    Sound(Package, 19);
                    return;
                }
            }
        }
        notify.unsafe_thiscall<void>(screen, msg, object, a, b);
    }

    export bool Pad(unsigned buttons)
    {
        return state.Sample(buttons);
    }

    export void Tick(bool usingPad, Icons icons)
    {
        auto edges = state.Press();
        if (style != icons)
        {
            style = icons;
            if (view)
                Footer();
        }
        if (view && edges)
        {
            if (edges & 0x2000)
                return Close(27);
            if (edges & 8)
                return Close(13);
            if (edges & 0xC00)
            {
                view->cursor = state.MoveCursor(view->cursor, edges, int(strlen(view->text)));
                Refresh(view);
            }
            if (edges & 0x101)
                return Notify(view, nullptr, 0x5073EF13, nullptr, 0, 0);
            auto button = edges & 0x8000 ? view->controlButtons[0] :
                space && (edges & 0x1000) ? view->controlButtons[4] :
                edges & 2 ? view->controlButtons[2] :
                edges & 0x200 ? view->controlButtons[3] :
                edges & 0x4000 ? selected : nullptr;
            if (button)
                return Notify(view, nullptr, 0xC407210, button, 0, 0);
        }
        if (view)
        {
            static int previous = -1;
            static bool blink;
            bool show = (GetTickCount64() / 450) % 2 == 0;
            if (edges || previous != view->cursor || blink != show)
            {
                previous = view->cursor;
                blink = show;
                if (blink)
                {
                    char display[257];
                    sprintf_s(display, "%.*s|%s", previous, view->text, view->text + previous);
                    auto original = std::exchange(view->text, display);
                    Refresh(view);
                    view->text = original;
                }
                else
                    Refresh(view);
            }
        }
        if (state.ShouldOpen(field->owner && field->active, usingPad))
        {
            auto parent = reinterpret_cast<const char**>(field->owner[1])[1];
            entry = Find(parent, 0x6042A783); // PC_NAME_ENTRY, only on the prompts for a name
            if (!entry)
                return;
            state.SetVisible(true);
            *limit = field->limit;
            limit[1] = 0; // FEKeyboard mode 0 keeps the native special character page.
            memset(limit + 2, 0, 256); // The constructor reads this buffer before its first notification.
            strncpy_s(heading, 256, Localize(0x22729437), _TRUNCATE);
            Hide(entry);
            Show(Package, parent, 255, 0);
        }
    }

    export void Init()
    {
        auto p = hook::pattern("A0 ? ? ? ? 84 C0 56 74 1A A1 ? ? ? ? 85 C0 74 11 8B 74 24 08 56 B9");
        field = *p.get_first<Field*>(25);
        Character = hook::pattern("8B D1 8A 82 10 02 00 00 84 C0 53 0F 84 98 00 00 00").get_first<std::remove_pointer_t<decltype(Character)>>();
        Show = hook::pattern("8B 0D ? ? ? ? 85 C9 74 1B 8B 44 24 10 8B 54 24 0C 50 8B 44 24 0C 52 8B 54 24 0C 50 52 6A 05").get_first<std::remove_pointer_t<decltype(Show)>>();
        auto pop = hook::pattern("8B 0D ? ? ? ? 85 C9 74 0A 8B 44 24 04 50 E8 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 90 56 8B 74 24 08 85 F6 57 8B 7C 24 10");
        Pop = reinterpret_cast<decltype(Pop)>(pop.get_first());
        Find = reinterpret_cast<decltype(Find)>(pop.get_first(32));
        Refresh = hook::pattern("81 EC 44 02 00 00 57 8B F9 8B 47 60 8B 50 1C").get_first<std::remove_pointer_t<decltype(Refresh)>>();
        auto init = hook::pattern("83 EC 24 53 55 56 57 68 ? ? ? ? 8B F1 BD 01 00 00 00 68");
        heading = *init.get_first<char*>(8);
        open = *init.get_first<int*>(26);
        limit = *init.get_first<int*>(70);
        Sound = reinterpret_cast<decltype(Sound)>(hook::pattern("8B 44 24 08 6B C0 1B 0F BE 80 ? ? ? ? 83 F8 FF").get_first());
        Localize = reinterpret_cast<decltype(Localize)>(hook::pattern("8B 54 24 04 E8 ? ? ? ? 85 C0 75 0A BA 63 6F 1A C0 E9").get_first());
        Letter = reinterpret_cast<decltype(Letter)>(hook::pattern("57 8B 7C 24 08 83 FF 0D 7D 5B 8A 41 5D").get_first());
        Allowed = reinterpret_cast<decltype(Allowed)>(hook::pattern("8A 81 10 02 00 00 84 C0 0F 84 88 00 00 00 8B 81 14 02 00 00").get_first());
        Accept = reinterpret_cast<decltype(Accept)>(hook::pattern("83 3D ? ? ? ? 06 56 8B F1 75 15 68 ? ? ? ? E8").get_first());
        typing = safetyhook::create_inline(Character, Type);
        notify = safetyhook::create_inline(hook::pattern("8B 44 24 04 3D 12 89 C0 AB 53 56 57 8B F1").get_first(), Notify);
        Hide = reinterpret_cast<decltype(Hide)>(hook::pattern("8B 44 24 04 85 C0 74 3C 8B 0D ? ? ? ? 85 C9 75 06 F6 40 1C 01 75").get_first());
        Reveal = reinterpret_cast<decltype(Reveal)>(hook::pattern("8B 44 24 04 85 C0 74 49 8B 0D ? ? ? ? 85 C9 75 06 F6 40 1C 01 74").get_first());
        Print = reinterpret_cast<decltype(Print)>(hook::pattern("8B 44 24 04 85 C0 74 14 8B 54 24 08 8D 4C 24 0C 51 52 50 E8").get_first());
    }
}
