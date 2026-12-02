module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Pad;

// Controller names in the game's own texts: the Gamepad column of Options > Player Controls names the buttons instead
// of DirectInput numbers, and "Press ENTER to continue" names the confirm button while the controller was used last
export namespace THPS2Pad
{
    inline std::atomic<int> Family{ 0 };
    inline std::atomic<bool> PadLast{ false };
    inline std::atomic<uint64_t> SeenActivity{ 0 };
    inline uint64_t (*LastActivity)(unsigned int) = nullptr;
    inline SafetyHookMid ContinueHook;
    inline char Continue[96]{};
    inline int ContinueFamily = -1;
    inline const char* ContinueSource = nullptr;
    inline char BindingText[32]{};

    // DirectInput buttons of the bundled Xidi layout (StandardGamepad numbering): X A B LB Y RB LT RT Back Start LS RS
    inline const char* ButtonName(int button)
    {
        static constexpr const char* names[3][12] = {
            { "X", "A", "B", "LB", "Y", "RB", "LT", "RT", "BACK", "START", "LS", "RS" },
            { "SQUARE", "CROSS", "CIRCLE", "L1", "TRIANGLE", "R1", "L2", "R2", "SHARE", "OPTIONS", "L3", "R3" },
            { "Y", "B", "A", "L", "X", "R", "ZL", "ZR", "MINUS", "PLUS", "LS", "RS" },
        };
        if (button < 0 || button >= 12)
            return nullptr;
        return names[Family.load(std::memory_order_relaxed)][button];
    }

    inline void Poll()
    {
        if (!LastActivity)
        {
            const auto xidi = GetModuleHandleW(L"Xidi.32.dll");
            LastActivity = xidi ? reinterpret_cast<decltype(LastActivity)>(GetProcAddress(xidi, "XidiGetLastControllerActivity")) : nullptr;
            if (!LastActivity)
                return;
        }
        const auto time = LastActivity(0);
        if (time > SeenActivity.load(std::memory_order_relaxed))
        {
            SeenActivity.store(time, std::memory_order_relaxed);
            PadLast.store(true, std::memory_order_relaxed);
        }
    }

    // Keys and mouse buttons of the game window switch the prompts back to keys
    inline void Input(UINT message)
    {
        switch (message)
        {
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN:
            case WM_MOUSEWHEEL:
                Poll();
                if (PadLast.load(std::memory_order_relaxed) &&
                    int32_t(GetMessageTime() - DWORD(SeenActivity.load(std::memory_order_relaxed))) > 300)
                    PadLast.store(false, std::memory_order_relaxed);
                break;
        }
    }

    // The Gamepad column of the controls page: the binding's button name instead of its number. The game's own buffer
    // holds only the short number; the Control Select choices are stored right behind it, so the name gets its own.
    inline int __cdecl FormatBinding(char*, const char*, int button)
    {
        if (const auto name = ButtonName(button))
            return std::snprintf(BindingText, sizeof(BindingText), "%s", name);
        return std::snprintf(BindingText, sizeof(BindingText), "%d", button);
    }

    // "Press ENTER to continue" with the confirm button (A) in place of ENTER
    inline const char* ContinueText(const char* source)
    {
        Poll();
        if (!PadLast.load(std::memory_order_relaxed) || !source)
            return source;
        const int family = Family.load(std::memory_order_relaxed);
        if (family != ContinueFamily || source != ContinueSource)
        {
            ContinueFamily = family;
            ContinueSource = source;
            std::string text = source;
            const auto at = text.find("ENTER");
            if (at != std::string::npos)
                text.replace(at, 5, ButtonName(1));
            std::snprintf(Continue, sizeof(Continue), "%s", text.c_str());
        }
        return Continue;
    }

    inline void Init()
    {
        FixSettings().OnChange("MAIN.GamepadIcons", []()
        {
            const int set = std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3);
            Family.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);
        });
        const int set = std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3);
        Family.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);

        auto binding = hook::pattern("83 F8 FF 75 2B 0B C8 BF ? ? ? ? 33 C0 F2 AE F7 D1 2B F9 8B D1 8B F7 BF ? ? ? ? C1 E9 02 F3 A5 8B CA 83 E1 03 F3 A4 BE ? ? ? ? EB ? 50 68");
        injector::MakeCALL(binding.get_first(0x3B), FormatBinding, true);
        injector::WriteMemory<char*>(binding.get_first(0x44), BindingText, true);

        auto prompt = hook::pattern("A1 ? ? ? ? 6A 00 50 68 DE 00 00 00 68 00 01 00 00 E8");
        ContinueHook = safetyhook::create_mid(prompt.get_first(5), [](SafetyHookContext& regs)
        {
            regs.eax = reinterpret_cast<uintptr_t>(ContinueText(reinterpret_cast<const char*>(regs.eax)));
        });
    }
}
