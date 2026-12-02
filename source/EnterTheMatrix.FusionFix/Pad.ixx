module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Pad;

// The Controls pages name a controller binding by its DirectInput button number ("Joy Button 3"). The bundled Xidi
// presents the controller with the standard button order and the d-pad as buttons 13 to 16, so the fix names those
// buttons after the controller's. The PC game binds no controller buttons by default; its default bindings (a new
// profile, Restore Defaults) get the console game's layout in the second column.
namespace Pad
{
    constexpr int FirstButton = -9;     // the game's code of Joy Button 1; Joy Button 16 is -24
    constexpr int ButtonCount = 16;

    const wchar_t* const Names[3][ButtonCount] =
    {
        { L"A", L"B", L"X", L"Y", L"LB", L"RB", L"LT", L"RT", L"Back", L"Start", L"LS", L"RS",
          L"D-pad Up", L"D-pad Down", L"D-pad Left", L"D-pad Right" },
        { L"Cross", L"Circle", L"Square", L"Triangle", L"L1", L"R1", L"L2", L"R2", L"Select", L"Start", L"L3", L"R3",
          L"D-pad Up", L"D-pad Down", L"D-pad Left", L"D-pad Right" },
        { L"B", L"A", L"Y", L"X", L"L", L"R", L"ZL", L"ZR", L"-", L"+", L"LS", L"RS",
          L"D-pad Up", L"D-pad Down", L"D-pad Left", L"D-pad Right" },
    };

    // The game's codes of the controller's buttons
    enum Code : int32_t
    {
        A = -9, B = -10, X = -11, Y = -12, LB = -13, RB = -14, LT = -15, RT = -16, Back = -17,
        LS = -19, RS = -20, DpadUp = -21, DpadDown = -22, DpadLeft = -23, DpadRight = -24,
    };

    // A binding row and its controller button; the table has two codes per row
    struct Default
    {
        int row;
        Code code;
    };

    // On foot: fire primary with punch (as the keyboard's first mouse button), jump, punch, kick, toggle weapon,
    // action, focus, strafe, zoom, weapon select; fire secondary and the weapon cycle keep the mouse
    constexpr Default OnFoot[] =
    {
        { 4, X }, { 6, A }, { 7, X }, { 8, B }, { 9, RS }, { 10, Y }, { 11, LB }, { 12, LT }, { 13, RT },
        { 14, DpadUp }, { 15, DpadDown }, { 18, Back },
    };
    // Driving: accelerate, brake, emergency brake, look right, left and behind, switch view, assist, fire
    constexpr Default Driving[] =
    {
        { 24, RT }, { 25, LT }, { 26, A }, { 27, RB }, { 28, LB }, { 29, Y }, { 30, Back }, { 31, X }, { 38, B },
    };
    // Hovercraft: accelerate, brake, switch view, fire cannon
    constexpr Default Hovercraft[] = { { 34, RT }, { 35, LT }, { 36, Back }, { 37, B } };

    SafetyHookInline OnFootHook, DrivingHook, HovercraftHook;

    template <SafetyHookInline& Hook, const auto& Table>
    int32_t* __cdecl SetDefaults(int32_t* bindings)
    {
        Hook.ccall<int32_t*>(bindings);
        for (const auto& entry : Table)
            bindings[2 * entry.row + 1] = entry.code;
        return bindings;
    }

    // Settings saved before the controller had defaults: a second-column slot that is empty or still holds the game's
    // own default gets the controller's
    void FillDefaults(int32_t* bindings)
    {
        std::array<int32_t, 78> original{};
        OnFootHook.ccall<int32_t*>(original.data());
        DrivingHook.ccall<int32_t*>(original.data());
        HovercraftHook.ccall<int32_t*>(original.data());
        const auto fill = [&](const auto& table)
        {
            for (const auto& entry : table)
            {
                auto& slot = bindings[2 * entry.row + 1];
                if ((slot == 0 || slot == original[2 * entry.row + 1]) && bindings[2 * entry.row] != entry.code)
                    slot = entry.code;
            }
        };
        fill(OnFoot);
        fill(Driving);
        fill(Hovercraft);
    }

    SafetyHookMid LoadHook;
    int32_t* Bindings = nullptr;

    std::atomic_int Family{};
    SafetyHookInline BindingNameHook;

    const wchar_t* __cdecl BindingName(int code)
    {
        const int button = FirstButton - code;
        if (button >= 0 && button < ButtonCount)
            return Names[Family.load(std::memory_order_relaxed)][button];
        return BindingNameHook.ccall<const wchar_t*>(code);
    }
}

class PadNames
{
public:
    PadNames()
    {
        WFP::onInitEvent() += []()
        {
            const auto refresh = []()
            {
                const int set = std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3);
                Pad::Family.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);
            };
            refresh();
            FixSettings().OnChange("MAIN.GamepadIcons", refresh);

            // The name of a binding code: keyboard scan codes, mouse buttons and wheel, controller buttons
            auto pattern = hook::pattern("55 8B EC 81 EC 18 01 00 00 8B 45 08 89 85 F0 FE FF FF 8B 8D F0 FE FF FF 83 C1 18");
            Pad::BindingNameHook = safetyhook::create_inline(pattern.get_first(), Pad::BindingName);

            // The default bindings of each Controls page; 1.2 checks a flag before them
            const bool v10 = !hook::pattern("55 8B EC 8B 45 08 C7 40 04 00 00 00 00 8B 4D 08 C7 41 0C 00 00 00 00 8B 55 08 C7 42 14").empty();
            const auto defaults = [v10](const char* body, const char* check)
            {
                return v10 ? hook::pattern(std::string("55 8B EC ") + body).get_first()
                    : hook::pattern(std::string("55 8B EC 6A 0F 68 ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? 83 C4 0C 85 C0 ") + check + " " + body).get_first();
            };
            Pad::OnFootHook = safetyhook::create_inline(defaults("8B 45 08 C7 40 04 00 00 00 00 8B 4D 08 C7 41 0C", "0F 85 ? ? ? ?"),
                Pad::SetDefaults<Pad::OnFootHook, Pad::OnFoot>);
            Pad::DrivingHook = safetyhook::create_inline(defaults("8B 45 08 C7 80 A4 00 00 00 00 00 00 00 8B 4D 08 C7 81 AC 00 00 00", "0F 85 ? ? ? ?"),
                Pad::SetDefaults<Pad::DrivingHook, Pad::Driving>);
            Pad::HovercraftHook = safetyhook::create_inline(defaults("8B 45 08 C7 80 B4 00 00 00 00 00 00 00 8B 4D 08 C7 81 BC 00 00 00", "75 ?"),
                Pad::SetDefaults<Pad::HovercraftHook, Pad::Hovercraft>);

            // The saved settings copied to the game's: the bindings
            auto load = v10 ? hook::pattern("68 38 01 00 00 8B 45 08 83 C0 4C 50 68 ? ? ? ? E8 ? ? ? ? 83 C4 0C")
                : hook::pattern("68 38 01 00 00 8B 4D 08 83 C1 4C 51 68 ? ? ? ? E8 ? ? ? ? 83 C4 0C");
            Pad::Bindings = *load.get_first<int32_t*>(13);
            Pad::LoadHook = safetyhook::create_mid(load.get_first(22), [](SafetyHookContext&)
            {
                Pad::FillDefaults(Pad::Bindings);
            });
        };
    }
} PadNames;
