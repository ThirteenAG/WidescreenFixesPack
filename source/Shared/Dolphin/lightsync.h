#pragma once
#include <stdafx.h>
#include <atomic>
#include <locale>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <thread>
#include <LEDEffects.h>

// Logitech LIGHTSYNC for the plugins for GameCube games in Dolphin: the player's health as the keyboard colour and a
// cardiogram, purple when poisoned, red while no game is played.

namespace DolphinLightSyncSdk
{
    inline constexpr wchar_t lightingSdk[] = L"sdk_legacy_led_x64.dll";
    inline decltype(&LoadLibraryW) loadLibrary;
    inline decltype(&std::locale::classic) classicLocale;
    // The MSVC x64 member call places the returned locale in a caller-provided buffer.
    inline std::locale* (*imbueStream)(std::ios*, void*, const std::locale*);

    template<class Number>
    inline std::ostream& (*writeNumber)(std::ostream*, Number);

    template<class Number>
    std::ostream& WriteProtocolNumber(std::ostream* stream, Number number)
    {
        // The SDK serializes its local port and hexadecimal integration ID with integer stream operators.
        // Give those SDK streams the classic locale so Dolphin's digit grouping stays out of the protocol.
        alignas(std::locale) std::byte previous[sizeof(std::locale)];
        std::destroy_at(imbueStream(static_cast<std::ios*>(stream), previous, &classicLocale()));
        return writeNumber<Number>(stream, number);
    }

    inline HMODULE WINAPI LoadLightingSdk(LPCWSTR path)
    {
        const auto library = loadLibrary(path);
        if (!library || library != GetModuleHandleW(lightingSdk))
            return library;

        const auto runtime = GetModuleHandleW(L"MSVCP140.dll");
        if (!runtime)
            return library;

        constexpr char shortOutput[] = "??6?$basic_ostream@DU?$char_traits@D@std@@@std@@QEAAAEAV01@G@Z";
        constexpr char longOutput[] = "??6?$basic_ostream@DU?$char_traits@D@std@@@std@@QEAAAEAV01@_K@Z";
        classicLocale = reinterpret_cast<decltype(classicLocale)>(GetProcAddress(runtime, "?classic@locale@std@@SAAEBV12@XZ"));
        imbueStream = reinterpret_cast<decltype(imbueStream)>(GetProcAddress(runtime,
            "?imbue@?$basic_ios@DU?$char_traits@D@std@@@std@@QEAA?AVlocale@2@AEBV32@@Z"));
        writeNumber<unsigned short> = reinterpret_cast<decltype(writeNumber<unsigned short>)>(GetProcAddress(runtime, shortOutput));
        writeNumber<uint64_t> = reinterpret_cast<decltype(writeNumber<uint64_t>)>(GetProcAddress(runtime, longOutput));
        if (classicLocale && imbueStream && writeNumber<unsigned short> && writeNumber<uint64_t>)
            IATHook::Replace(library, "MSVCP140.dll",
                std::forward_as_tuple(shortOutput, reinterpret_cast<void*>(&WriteProtocolNumber<unsigned short>)),
                std::forward_as_tuple(longOutput, reinterpret_cast<void*>(&WriteProtocolNumber<uint64_t>)));
        return library;
    }
}

class DolphinLightSync
{
public:
    enum class Health
    {
        Fine,
        Caution,
        LowCaution,
        Danger,
        Dead,
    };

    struct Condition
    {
        bool ownGame = false;           // one of the plugin's discs runs
        std::optional<Health> health;   // while the game is played
        bool poisoned = false;
    };

private:
    // One Dolphin can have several of these plugins, and only the first one gets the lighting library. Every plugin
    // reports its running game here, and the one with the library shows what is reported.
    struct Shared
    {
        std::atomic<bool> hasLibrary;
        std::atomic<HMODULE> plugin;    // whose game runs, null for the idle colour
        std::atomic<int> health;        // Health, -1 for the idle colour
        std::atomic<bool> poisoned;
    };

    static Shared& State()
    {
        static Shared& state = []() -> Shared&
        {
            const auto name = L"FusionFix.Dolphin.LightSync." + std::to_wstring(GetCurrentProcessId());
            const auto mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name.c_str());
            const auto view = mapping ? MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)) : nullptr;
            static Shared own{};
            return view ? *static_cast<Shared*>(view) : own;
        }();
        return state;
    }

    static void Report(const Condition& condition)
    {
        const auto self = module_path_detail::ThisModule();
        auto& state = State();
        if (condition.ownGame)
        {
            state.poisoned = condition.poisoned;
            state.health = condition.health ? int(*condition.health) : -1;
            state.plugin = self;
        }
        else
        {
            HMODULE expected = self;
            state.plugin.compare_exchange_strong(expected, nullptr);
        }
    }

    static Condition Reported()
    {
        const auto& state = State();
        const int health = state.health;
        Condition condition;
        condition.ownGame = state.plugin != nullptr;
        condition.poisoned = state.poisoned;
        if (condition.ownGame && health >= 0)
            condition.health = Health(health);
        return condition;
    }

    static void Show(const Condition& condition)
    {
        if (!condition.health)
        {
            LogiLedStopEffects();
            LEDEffects::SetLighting(52, 0, 0); //logo red
            return;
        }
        if (*condition.health == Health::Dead)
        {
            LEDEffects::SetLighting(26, 4, 4, false); //red
            LEDEffects::DrawCardiogram(100, 0, 0, 0, 0, 0, true);
            return;
        }

        if (condition.poisoned)
            LEDEffects::SetLighting(51, 4, 53, true, false); //purple
        else if (*condition.health == Health::Danger)
            LEDEffects::SetLighting(26, 4, 4, true, false); //red
        else if (*condition.health == Health::LowCaution)
            LEDEffects::SetLighting(100, 39, 13, true, false); //orange
        else if (*condition.health == Health::Caution)
            LEDEffects::SetLighting(52, 48, 0, true, false); //yellow
        else
            LEDEffects::SetLighting(0, 48, 0, true, false); //green

        if (*condition.health == Health::Fine)
            LEDEffects::DrawCardiogram(0, 100, 0, 0, 0, 0); //green
        else if (*condition.health == Health::Caution)
            LEDEffects::DrawCardiogram(67, 0, 0, 0, 0, 0); //orange
        else
            LEDEffects::DrawCardiogram(100, 0, 0, 0, 0, 0); //red
    }

    // The emulated memory can go away while the condition is read
    static bool Read(void (*read)(Condition&), Condition& condition)
    {
        __try
        {
            read(condition);
            return true;
        }
        __except ((GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION) ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            return false;
        }
    }

public:
    // read fills in the condition, ten times a second
    static void Start(void (*read)(Condition&))
    {
        // The signed SDK wrapper loads G HUB's library on its first initialization.
        const auto module = module_path_detail::ThisModule();
        DolphinLightSyncSdk::loadLibrary = &LoadLibraryW;
        if (module)
            IATHook::Replace(module, "KERNEL32.dll", std::forward_as_tuple("LoadLibraryW", reinterpret_cast<void*>(&DolphinLightSyncSdk::LoadLightingSdk)));

        LEDEffects::Inject([]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            Show(Reported());
        });
        if (LEDEffects::bLogiLedInitialized)
            State().hasLibrary = true;
        if (!State().hasLibrary)
            return;

        std::thread([read]()
        {
            while (true)
            {
                Condition condition;
                if (Read(read, condition))
                    Report(condition);
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }).detach();
    }
};
