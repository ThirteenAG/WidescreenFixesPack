module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/PadInput.hpp"

export module Gamepad;

namespace
{
    std::atomic<uint64_t> LabelsRevision = 1;
    const wchar_t* (__cdecl* NativeLanguage)() = nullptr;

    std::string Language()
    {
        const auto selected = FixSettings().Get("MAIN.TextLanguage");
        if (!selected.empty() && selected != "auto")
            return selected;
        const auto native = NativeLanguage ? NativeLanguage() : nullptr;
        if (native)
        {
            if (!_wcsicmp(native, L"fre") || !_wcsicmp(native, L"fra")) return "fr";
            if (!_wcsicmp(native, L"deu")) return "de";
            if (!_wcsicmp(native, L"ita")) return "it";
            if (!_wcsicmp(native, L"spa") || !_wcsicmp(native, L"esp")) return "es";
        }
        return "en";
    }

    std::array<std::wstring, 20> Labels(PadInput::Family family, const std::string& language)
    {
        auto texts = FixSettings().GetTexts();
        texts.Select(language);
        const auto text = [&](const char* key)
        {
            return asi_settings::text::Widen(texts.Resolve(std::string("@padPrompt.") + key));
        };
        std::array<std::wstring, 20> names{ L"A", L"B", L"X", L"Y", L"LB", L"RB", L"LT", L"RT", L"Back", L"Start", L"LS", L"RS" };
        if (family == PadInput::Family::PlayStation)
            names = { text("cross"), text("circle"), text("square"), text("triangle"), L"L1", L"R1", L"L2", L"R2", L"Share", L"Options", L"L3", L"R3" };
        else if (family == PadInput::Family::Nintendo)
            names = { L"B", L"A", L"Y", L"X", L"L", L"R", L"ZL", L"ZR", L"-", L"+", text("leftStick"), text("rightStick") };
        const char* directions[] = { "dpad0", "dpad2", "dpad3", "dpad1" };
        for (size_t i = 0; i < std::size(directions); ++i)
            names[12 + i] = text(directions[i]);
        names[16] = text("leftStick") + L" X";
        names[17] = text("leftStick") + L" Y";
        names[18] = text("rightStick") + L" X";
        names[19] = text("rightStick") + L" Y";
        for (auto& name : names)
            name = L"(" + name + L")";
        return names;
    }
}

namespace
{
    // The loading screen tips and the co-op training popups name the PC inputs in every language. While the controller
    // was used last, these phrases name the controller's buttons of the default layout instead.
    struct Phrase
    {
        const wchar_t* text;
        const wchar_t* pad;
    };

    // Longer phrases first: a phrase is replaced before the shorter ones it contains
    constexpr Phrase Phrases[] = {
        // English
        { L"the CTRL button", L"{QI}" },
        { L"the ALT Button", L"{QI}" },
        { L"the directional keys", L"the left stick" },
        { L"the Co-op Move Key", L"{COOP}" },
        { L"the Left or Right Mouse Button", L"{FIRE} or {ALT}" },
        { L"the Right Mouse Button", L"{ALT}" },
        { L"the Mouse Buttons", L"{FIRE} and {ALT}" },
        { L"move the Mouse", L"move the right stick" },
        { L"use the Mouse", L"use the right stick" },
        // French
        { L"la touche CTRL enfoncée", L"{QI} enfoncé" },
        { L"sur la touche ALT", L"sur {QI}" },
        { L"les flèches directionnelles", L"le stick gauche" },
        { L"la touche de mouvement coopératif", L"{COOP}" },
        { L"maintenez le bouton gauche de la souris enfoncé", L"maintenez {ALT} enfoncé" },
        { L"en appuyant sur le bouton gauche de la souris", L"en appuyant sur {ALT}" },
        { L"le bouton gauche et le bouton droit de la souris", L"{FIRE} et {ALT}" },
        { L"des boutons de la souris", L"de {FIRE} et {ALT}" },
        { L"la souris gauche", L"le stick droit" },
        { L"la souris", L"le stick droit" },
        // German
        { L"die STRG-Taste", L"{QI}" },
        { L"die Pfeiltasten", L"den linken Stick" },
        { L"die Taste für Koop-Aktion", L"{COOP}" },
        { L"die rechte Maustaste", L"{ALT}" },
        { L"mit der rechten Maustaste", L"mit {ALT}" },
        { L"mit den Maustasten", L"mit {FIRE} und {ALT}" },
        { L"die Maus", L"den rechten Stick" },
        // Spanish
        { L"la tecla CTRL", L"{QI}" },
        { L"la tecla ALT", L"{QI}" },
        { L"las teclas de dirección", L"el stick izquierdo" },
        { L"la tecla de acción cooperativa", L"{COOP}" },
        { L"los botones izquierdo o derecho del ratón", L"{FIRE} o {ALT}" },
        { L"los botones del ratón", L"{FIRE} y {ALT}" },
        { L"el botón derecho del ratón", L"{ALT}" },
        { L"el ratón", L"el stick derecho" },
        // Italian
        { L"il tasto CTRL", L"{QI}" },
        { L"il tasto ALT", L"{QI}" },
        { L"i tasti direzionali", L"la levetta sinistra" },
        { L"il tasto di mossa cooperativa", L"{COOP}" },
        { L"il tasto destro e il tasto sinistro del mouse", L"{ALT} e {FIRE}" },
        { L"tasto destro e il tasto sinistro del mouse", L"{ALT} e {FIRE}" },
        { L"il tasto destro del mouse", L"{ALT}" },
        { L"i tasti del mouse", L"{FIRE} e {ALT}" },
        { L"il mouse", L"la levetta destra" },
    };

    // Quick Inventory, co-op move, Alternate Fire and Fire of the controller defaults (LB, RB, LT, RT)
    std::array<const wchar_t*, 4> ShoulderNames(PadInput::Family family)
    {
        if (family == PadInput::Family::PlayStation)
            return { L"L1", L"R1", L"L2", L"R2" };
        if (family == PadInput::Family::Nintendo)
            return { L"L", L"R", L"ZL", L"ZR" };
        return { L"LB", L"RB", L"LT", L"RT" };
    }

    std::wstring PadPhrase(std::wstring_view source, const wchar_t* pad)
    {
        const auto names = ShoulderNames(PadInput::ResolveFamily(ReadFixInt("MAIN.GamepadIcons")));
        constexpr const wchar_t* tokens[] = { L"{QI}", L"{COOP}", L"{ALT}", L"{FIRE}" };
        std::wstring text = pad;
        for (size_t i = 0; i < std::size(tokens); ++i)
        {
            for (auto at = text.find(tokens[i]); at != std::wstring::npos; at = text.find(tokens[i], at))
            {
                text.replace(at, wcslen(tokens[i]), names[i]);
                at += wcslen(names[i]);
            }
        }
        // The tips of some languages are written in capitals
        if (std::none_of(source.begin(), source.end(), [](wchar_t c) { return IsCharLowerW(c); }))
            LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_UPPERCASE, text.data(), int(text.size()), text.data(), int(text.size()), nullptr, nullptr, 0);
        else if (!source.empty() && IsCharUpperW(source.front()) && !text.empty())
            LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_UPPERCASE, text.data(), 1, text.data(), 1, nullptr, nullptr, 0);
        return text;
    }

    std::atomic<bool> PadLast{ false };
    std::atomic<uint64_t> SeenActivity{ 0 };
    uint64_t (*LastActivity)(unsigned int) = nullptr;
}

export namespace Gamepad
{
    void Init(const wchar_t* (__cdecl* nativeLanguage)())
    {
        NativeLanguage = nativeLanguage;
        for (auto id : { "MAIN.GamepadIcons", "MAIN.TextLanguage" })
            FixSettings().OnChange(id, []() { LabelsRevision.fetch_add(1, std::memory_order_release); });
        LabelsRevision.fetch_add(1, std::memory_order_release);
    }

    // The game's native key-name path already selects the binding it wants displayed.
    // Input and device ownership remain with the game and Xidi.
    const wchar_t* Label(std::wstring_view key)
    {
        if (!key.starts_with(L"Joy ") || key.size() < 5 || key.size() > 6)
            return nullptr;
        int button = 0;
        for (const auto c : key.substr(4))
        {
            if (c < L'0' || c > L'9')
                return nullptr;
            button = button * 10 + int(c - L'0');
        }
        if (button < 1 || button > 20)
            return nullptr;
        thread_local uint64_t revision = 0;
        thread_local std::map<std::pair<PadInput::Family, std::string>, std::array<std::wstring, 20>> labels;
        thread_local const std::array<std::wstring, 20>* current = nullptr;
        const auto wanted = LabelsRevision.load(std::memory_order_acquire);
        if (revision != wanted)
        {
            const int family = ReadFixInt("MAIN.GamepadIcons");
            const auto id = std::make_pair(PadInput::ResolveFamily(family), Language());
            auto found = labels.find(id);
            if (found == labels.end())
                found = labels.emplace(id, Labels(id.first, id.second)).first;
            current = &found->second;
            revision = wanted;
        }
        return (*current)[button - 1].c_str();
    }

    // Every frame: new controller input makes the controller the last device
    void Poll()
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

    // Keys and mouse buttons of the game window. The menu layout's Enter/Esc keys come at the time of the controller
    // input they stand for, so only input without controller input around it counts.
    void Input(UINT message)
    {
        switch (message)
        {
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN:
            case WM_XBUTTONDOWN:
            case WM_MOUSEWHEEL:
                if (PadLast.load(std::memory_order_relaxed) &&
                    int32_t(GetMessageTime() - DWORD(SeenActivity.load(std::memory_order_relaxed))) > 300)
                    PadLast.store(false, std::memory_order_relaxed);
                break;
        }
    }

    // Localized loading screen tips and co-op popups: the input names become the controller's while it was used last
    void LocalizedText(const wchar_t* key, wchar_t* text, size_t capacity)
    {
        if (!PadLast.load(std::memory_order_relaxed) || !key || !text || !*text)
            return;
        if (wcsncmp(key, L"Tip", 3) && wcsncmp(key, L"POPUPMESSAGE_", 13))
            return;
        std::wstring result = text;
        bool changed = false;
        for (const auto& phrase : Phrases)
        {
            const auto length = wcslen(phrase.text);
            for (size_t at = 0; at + length <= result.size();)
            {
                if (CompareStringOrdinal(result.c_str() + at, int(length), phrase.text, int(length), TRUE) != CSTR_EQUAL)
                {
                    ++at;
                    continue;
                }
                const auto replacement = PadPhrase(std::wstring_view(result).substr(at, length), phrase.pad);
                result.replace(at, length, replacement);
                at += replacement.size();
                changed = true;
            }
        }
        if (changed)
            wcsncpy_s(text, capacity, result.c_str(), _TRUNCATE);
    }
}
