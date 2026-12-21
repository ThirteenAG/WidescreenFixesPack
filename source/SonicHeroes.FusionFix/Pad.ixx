module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/ActivePad.hpp"
#include <string>
#include <vector>

export module Pad;

import Windowed;
#ifdef ASI_OVERLAY
import Camera;
#endif

// Controller names in the hints. The hint files hold every hint for each console: the GameCube text, the PlayStation 2
// text (its font draws the cross, circle, square and triangle) and the Xbox text, which the PC version shows. While a
// controller is the last device used, PlayStation names take the PlayStation 2 text, and Nintendo names the Xbox text
// with the letters of a Nintendo controller in the same places. Keys and the mouse bring back the game's own text.
// The file messages ("Save successful. Press A Button to continue.") name the button in the controller's family.
export namespace SonicPad
{
    enum class Family { Xbox, PlayStation, Nintendo };

    inline std::atomic<int> Selected{ 0 };
    inline std::atomic_bool PadLast{ false };
    inline ULONGLONG PadActive{};
    inline uint64_t (*LastActivity)(unsigned){};
    inline uint64_t SeenActivity{};
    inline PadInput::ActivePad Reader;

    inline ULONGLONG PadTime()
    {
        ULONGLONG time = PadActive;
        for (unsigned i = 0; LastActivity && i < XUSER_MAX_COUNT; ++i)
            time = std::max<ULONGLONG>(time, LastActivity(i));
        return time;
    }

    inline void Poll()
    {
        if (!LastActivity)
        {
            if (const auto xidi = GetModuleHandleW(L"Xidi.32.dll"))
                LastActivity = reinterpret_cast<decltype(LastActivity)>(GetProcAddress(xidi, "XidiGetLastControllerActivity"));
        }
        if (const auto time = PadTime(); time > SeenActivity)
        {
            SeenActivity = time;
            PadLast.store(true, std::memory_order_relaxed);
        }
        XINPUT_STATE state{};
        if (!Reader.Read(state))
            return;
        const auto& pad = state.Gamepad;
        const auto moved = [](SHORT value) { return std::abs(int(value)) > 12000; };
        if (pad.wButtons || pad.bLeftTrigger > 40 || pad.bRightTrigger > 40 || moved(pad.sThumbLX) || moved(pad.sThumbLY) ||
            moved(pad.sThumbRX) || moved(pad.sThumbRY))
        {
            PadActive = GetTickCount64();
            PadLast.store(true, std::memory_order_relaxed);
        }
    }

    inline LRESULT CALLBACK InputProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
#ifdef ASI_OVERLAY
        LRESULT result{};
        if (DeveloperOverlay::Message(window, message, wParam, lParam, result))
            return result;
#endif
        switch (message)
        {
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN:
            case WM_XBUTTONDOWN:
            case WM_MOUSEWHEEL:
                // Messages wait in the queue while movies and loading screens play: compare the time of the input
                if (PadLast.load(std::memory_order_relaxed) && int32_t(GetMessageTime() - DWORD(PadTime())) > 300)
                    PadLast.store(false, std::memory_order_relaxed);
                break;
            case WM_NCDESTROY:
                RemoveWindowSubclass(window, InputProcedure, 3);
                break;
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }

    // The family the hints show now
    inline Family Shown()
    {
        if (!PadLast.load(std::memory_order_relaxed))
            return Family::Xbox;
        switch (Selected.load(std::memory_order_relaxed))
        {
            case 2: return Family::PlayStation;
            case 3: return Family::Nintendo;
        }
        return Family::Xbox;
    }

    // The hint groups with a text per console: the GameCube text, then the PlayStation 2 text one group later (three
    // groups later in the second list), then the Xbox text
    inline const int16_t* GroupLists[2]{};
    inline uint8_t* XboxOffsets[2]{};
    inline constexpr uint8_t PlayStationOffset[2]{ 1, 3 }, XboxOffset[2]{ 2, 6 };

    inline bool XboxGroup(int group)
    {
        for (size_t list = 0; list < 2; ++list)
        {
            for (auto entry = GroupLists[list]; *entry != -1; ++entry)
            {
                if (group == *entry + XboxOffset[list])
                    return true;
            }
        }
        return false;
    }

    // The hints of the loaded file: entries of 12 bytes (group, number, text, ...) until a group 0
    struct Entry
    {
        int16_t group, number;
        char* text;
        int16_t time, next;
    };
    static_assert(sizeof(Entry) == 12);

    inline uintptr_t* HintManager{};
    inline Entry* LoadedHints{};
    inline std::vector<std::pair<char*, std::string>> XboxTexts;
    inline Family Applied = Family::Xbox;

    // The Xbox text's button letters in each language: "A button", "touche A", "A-Taste", "pulsante A", "botón A"
    inline bool ButtonLetter(const std::string& text, size_t at)
    {
        const auto before = [&](const char* word)
        {
            const size_t length = std::strlen(word);
            return at >= length && text.compare(at - length, length, word) == 0;
        };
        const auto after = [&](const char* word)
        {
            return text.compare(at + 1, std::strlen(word), word) == 0;
        };
        // Line breaks are written as a backslash and n in the hint files
        const bool lineStart = at >= 2 && text[at - 2] == '\\' && text[at - 1] == 'n';
        if (at > 0 && !lineStart && std::isalpha(static_cast<unsigned char>(text[at - 1])))
            return false;
        if (at + 1 < text.size() && std::isalpha(static_cast<unsigned char>(text[at + 1])))
            return false;
        return after(" button") || after(" Button") || after("-Taste") || after("-Knopf") || before("touche ") ||
            before("Touche ") || before("bouton ") || before("Bouton ") || before("pulsante ") || before("Pulsante ") ||
            before("bot\xF3n ") || before("Bot\xF3n ");
    }

    inline std::string Nintendo(std::string text)
    {
        for (size_t i = 0; i < text.size(); ++i)
        {
            char& c = text[i];
            if ((c == 'A' || c == 'B' || c == 'X' || c == 'Y' || c == 'Z') && ButtonLetter(text, i))
                c = c == 'A' ? 'B' : c == 'B' ? 'A' : c == 'X' ? 'Y' : c == 'Y' ? 'X' : 'R';
        }
        return text;
    }

    inline void UpdateHints()
    {
        const auto manager = *HintManager;
        auto hints = manager ? *reinterpret_cast<Entry**>(manager + 0x80) : nullptr;
        if (hints != LoadedHints)
        {
            // A new hint file: keep the Xbox texts as the game loaded them
            LoadedHints = hints;
            XboxTexts.clear();
            Applied = Family::Xbox;
            for (auto entry = hints; entry && entry->group != 0; ++entry)
            {
                if (XboxGroup(entry->group) && entry->text)
                    XboxTexts.emplace_back(entry->text, entry->text);
            }
        }
        const auto wanted = Shown() == Family::Nintendo ? Family::Nintendo : Family::Xbox;
        if (!hints || wanted == Applied)
            return;
        Applied = wanted;
        // Same letters, same length: the texts change in place
        for (auto& [text, original] : XboxTexts)
        {
            const auto shown = wanted == Family::Nintendo ? Nintendo(original) : original;
            std::memcpy(text, shown.c_str(), shown.size());
        }
    }

    inline void UpdateGroups()
    {
        const auto family = Shown();
        for (size_t list = 0; list < 2; ++list)
        {
            const uint8_t offset = family == Family::PlayStation ? PlayStationOffset[list] : XboxOffset[list];
            if (*XboxOffsets[list] != offset)
                injector::WriteMemory<uint8_t>(XboxOffsets[list], offset, true);
        }
    }

    // The text table: groups of text pointers
    inline wchar_t**** TextTable{};
    inline wchar_t** LoadedTexts{};
    // The Xbox texts of the file messages that name the A button ("Press A Button to continue"). Their PlayStation 2
    // texts name the circle, the PlayStation 2 version's confirm button; on PC the button in the A place confirms,
    // the cross on a PlayStation controller, so these name it.
    struct Message
    {
        int group, index;
        wchar_t* original = nullptr;
        std::wstring nintendo, playstation;
    };
#ifdef ASI_OVERLAY
    Message Messages[] =
#else
    inline Message Messages[] =
#endif
    {
        { 0, 11 }, { 0, 19 }, { 0, 31 }, { 0, 56 }, { 0, 62 }, { 0, 73 }, { 6, 4 },
    };
    inline Family AppliedMessages = Family::Xbox;

    // "A button" in the Xbox texts names the button by its letter
    inline std::wstring WithButton(std::wstring text, const wchar_t* button)
    {
        for (size_t at = text.find(L" A "); at != std::wstring::npos; at = text.find(L" A ", at + 1))
        {
            if (text.compare(at + 3, 6, L"button") == 0 || text.compare(at + 3, 6, L"Button") == 0)
                text.replace(at + 1, 1, button);
        }
        return text;
    }

    inline void UpdateMessages()
    {
        const auto table = TextTable ? *TextTable : nullptr;
        if (!table)
            return;
        const auto& first = Messages[0];
        const auto current = table[first.group][first.index];
        const bool known = current == first.original || current == first.nintendo.data() || current == first.playstation.data();
        if (table[0] != LoadedTexts || !known)
        {
            // A text table was loaded (the language): keep its texts as the game loaded them
            LoadedTexts = table[0];
            AppliedMessages = Family::Xbox;
            for (auto& message : Messages)
            {
                message.original = table[message.group][message.index];
                message.nintendo = WithButton(message.original, L"B");
                message.playstation = WithButton(message.original, L"Cross");
            }
        }
        const auto wanted = Shown();
        if (wanted == AppliedMessages)
            return;
        AppliedMessages = wanted;
        for (auto& message : Messages)
        {
            auto& text = table[message.group][message.index];
            if (wanted == Family::Nintendo)
                text = message.nintendo.data();
            else if (wanted == Family::PlayStation)
                text = message.playstation.data();
            else
                text = message.original;
        }
    }

    inline void Init()
    {
        const auto refresh = []()
        {
            Selected.store(std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3), std::memory_order_relaxed);
        };
        refresh();
        FixSettings().OnChange("MAIN.GamepadIcons", refresh);

        // The hint group a console's text comes from: groups in the first list take the Xbox text two groups on,
        // groups in the second list six groups on
        auto group = hook::pattern("8B 0D ? ? ? ? 66 83 F9 FF 74 19 BA ? ? ? ? 0F BF C9 3B C8 74 33 66 8B 4A 02 83 C2 02 66 83 F9 FF 75 EC "
            "8B 0D ? ? ? ? 66 83 F9 FF 74 21 BA ? ? ? ? 0F BF C9 3B C8 74 12 66 8B 4A 02 83 C2 02 66 83 F9 FF 75 EC C3 83 C0 02 C3 83 C0 06 C3");
        GroupLists[0] = *group.get_first<int16_t*>(13);
        GroupLists[1] = *group.get_first<int16_t*>(50);
        XboxOffsets[0] = group.get_first<uint8_t>(77);
        XboxOffsets[1] = group.get_first<uint8_t>(81);
        auto manager = hook::pattern("B9 84 00 00 00 E8 ? ? ? ? 89 04 24 85 C0 C7 44 24 0C 00 00 00 00 74 1A 50 E8 ? ? ? ? A3");
        HintManager = *manager.get_first<uintptr_t*>(32);
        auto texts = hook::pattern("8B D8 A3 ? ? ? ? E8 ? ? ? ? A3 ? ? ? ? 5B FF 05");
        TextTable = *texts.get_first<wchar_t****>(13);

        XINPUT_STATE state{};
        DWORD slot = 0;
        PadLast.store(PadInput::Read(state, slot), std::memory_order_relaxed);

        WFP::onGameProcessEvent() += []()
        {
            static HWND watched{};
            if (Windowed::Window && watched != Windowed::Window && SetWindowSubclass(Windowed::Window, InputProcedure, 3, 0))
                watched = Windowed::Window;
            Poll();
            UpdateGroups();
            UpdateHints();
            UpdateMessages();
        };
    }
}
