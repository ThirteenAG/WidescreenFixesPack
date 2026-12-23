module;

#ifdef ASI_OVERLAY
#include "stdafx.h"
#include "FixSettings.hpp"
#include <intrin.h>
#include <overlay/OverlayD3D11.hpp>
#include <overlay/DebugPage.hpp>
#include <overlay/shaders/Device11.hpp>
#pragma comment(lib, "version.lib")
#endif

export module DeveloperOverlay;

#ifdef ASI_OVERLAY
import Engine;

// The overlay's debug menu with the game's own functions. The menu draws just before the picture is shown, the game
// functions run at the start of the game's next frame.

namespace
{
    using Camera = asi_debug::FreeCamera;
    using Vector = asi_debug::Vector;

    asi_overlay::D3D11Overlay overlay;
    std::atomic<bool> passInput = false;

    bool BlocksGame()
    {
        return overlay.BlocksInput() || (Camera::Active() && !passInput.load());
    }

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    // Only the game's own reads are emptied, the camera reads the pad itself
    template<int Slot>
    struct Pad
    {
        static inline SafetyHookInline hook;

        static DWORD WINAPI Read(DWORD index, XINPUT_STATE* state)
        {
            auto result = hook.unsafe_stdcall<DWORD>(index, state);
            if (result == ERROR_SUCCESS && state && BlocksGame())
            {
                HMODULE caller = nullptr;
                GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(_ReturnAddress()), &caller);
                if (caller == GetModuleHandleW(nullptr))
                    state->Gamepad = {};
            }
            return result;
        }

        static void Attach(const wchar_t* name)
        {
            if (auto module = GetModuleHandleW(name))
                if (auto read = GetProcAddress(module, "XInputGetState"))
                    hook = safetyhook::create_inline(read, Read);
        }
    };

    constexpr wchar_t Property[] = L"SleepingDogs.FusionFix.Overlay";

    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto previous = reinterpret_cast<WNDPROC>(GetPropW(window, Property));
        LRESULT result = 0;
        if (overlay.Message(window, message, wParam, lParam, result))
            return result;
        if (Camera::Message(message, wParam, lParam))
            return message == WM_INPUT ? DefWindowProcW(window, message, wParam, lParam) : 0;
        if (message == WM_NCDESTROY)
            RemovePropW(window, Property);
        return CallWindowProcW(previous, window, message, wParam, lParam);
    }

    void BindWindow(HWND window)
    {
        if (GetPropW(window, Property))
            return;
        SetPropW(window, Property, reinterpret_cast<HANDLE>(GetWindowLongPtrW(window, GWLP_WNDPROC)));
        SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WindowProc));
        Camera::window = window;
    }

    // What the menu asked for, done at the start of the next frame
    std::mutex requestLock;
    std::vector<std::function<void()>> requests;

    void Request(std::function<void()> action)
    {
        std::lock_guard lock(requestLock);
        requests.push_back(std::move(action));
    }

    struct Matrix
    {
        float m[4][4];
    };

    GameRef<uint8_t*> pPlayer;
    GameRef<uint8_t*> pDirector;

    uint8_t* PlayerObject()
    {
        return pPlayer;
    }

    // A game object keeps its components in a fixed order
    uint8_t* Component(uint8_t* object, size_t index)
    {
        constexpr size_t Components = 0x68;
        constexpr size_t HolderSize = 0x10;
        return Engine::Field<uint8_t*>(Engine::Field<uint8_t*>(object, Components), index * HolderSize);
    }

    constexpr size_t HealthIndex = 6;
    constexpr size_t OccupantIndex = 44;

    using CurrentVehicleFn = uint8_t* (*)(uint8_t* occupant);
    CurrentVehicleFn CurrentVehicle = nullptr;

    Matrix& Transform(uint8_t* object)
    {
        constexpr size_t TransformNode = 0x58;
        constexpr size_t WorldTransform = 0x80;
        return Engine::Field<Matrix>(Engine::Field<uint8_t*>(object, TransformNode), WorldTransform);
    }

    // The player, or the vehicle around the player
    uint8_t* Mover()
    {
        auto player = PlayerObject();
        if (!player)
            return nullptr;
        auto occupant = Component(player, OccupantIndex);
        auto vehicle = occupant ? CurrentVehicle(occupant) : nullptr;
        return vehicle ? vehicle : player;
    }

    void (*Teleport)(uint8_t* object, const Matrix* transform) = nullptr;

    void Move(const Vector& to)
    {
        auto mover = Mover();
        if (!mover)
            return;
        alignas(16) Matrix transform = Transform(mover);
        transform.m[3][0] = to.x;
        transform.m[3][1] = to.y;
        transform.m[3][2] = to.z;
        Teleport(mover, &transform);
    }

    // The camera the picture is drawn from
    void (*LookAt)(void* camera, const Vector* eye, const Vector* target, const Vector* up) = nullptr;
    constexpr size_t CameraData = 0x50;
    constexpr size_t View = 0x40;
    constexpr size_t Placement = 0x80;

    SafetyHookInline shUpdateViews{};
    void UpdateViews(float delta)
    {
        static LARGE_INTEGER last{}, frequency{};
        static uint8_t* moved = nullptr;
        static Matrix gameView[2]{}, ownView{};

        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&frequency);
        const float elapsed = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        uint8_t* director = pDirector;
        auto component = director ? Engine::Field<uint8_t*>(director, CameraData) : nullptr;
        if (component)
        {
            auto camera = component + CameraData;
            auto& view = Engine::Field<Matrix[2]>(camera, View);
            // The game leaves the camera alone while it is paused: put its own view back first
            if (moved == camera && !memcmp(&view[0], &ownView, sizeof(ownView)))
                memcpy(&view, &gameView, sizeof(gameView));
            memcpy(&gameView, &view, sizeof(gameView));
            moved = nullptr;

            auto& placement = Engine::Field<Matrix>(camera, Placement);
            Vector position{ placement.m[3][0], placement.m[3][1], placement.m[3][2] };
            Vector forward{ -placement.m[2][0], -placement.m[2][1], -placement.m[2][2] };
            Vector up{ 0.0f, 0.0f, 1.0f };
            if (Camera::Update(elapsed, position, forward, up))
            {
                const Vector target = position + forward;
                LookAt(camera, &position, &target, &up);
                ownView = view[0];
                moved = camera;
            }
        }
        shUpdateViews.unsafe_call<void>(delta);
    }

    // Clock and weather
    uint8_t* (*TimeOfDay)() = nullptr;
    void (*SetTime)(void* manager, float seconds, bool quantize) = nullptr;
    void (*SetWeather)(void* manager, float state) = nullptr;
    void (*LockWeather)(void* manager, bool lock) = nullptr;
    constexpr size_t TimeRate = 0x20;
    constexpr size_t Seconds = 0x24;
    constexpr size_t WeatherState = 0x34;
    constexpr size_t NormalTimeRate = 0xDC;

    std::atomic<bool> weatherLocked = false;

    // Game statistics by their number
    enum Stat
    {
        Money = 62,
    };

    uint8_t* (*Statistics)() = nullptr;
    int (*GetStatistic)(void* statistics, int stat) = nullptr;
    void (*AddMoney)(void* statistics, int amount) = nullptr;

    uint8_t* (*Police)() = nullptr;
    void (*SetHeatLevel)(void* police, int level, int reason) = nullptr;
    constexpr size_t HeatLevel = 0xEC;

    void (*CancelMission)() = nullptr;
    void (*RestartMission)() = nullptr;
    void (*RestoreCheckpoint)() = nullptr;

    // While the message about a failed mission is open these three leave a black screen
    uint8_t* (*Progression)() = nullptr;
    constexpr size_t ProgressionState = 0x18;
    bool MissionRunning()
    {
        constexpr int Running = 3;
        return Engine::Field<int>(Progression(), ProgressionState) == Running;
    }

    void RequestMission(void (*action)())
    {
        Request([action]()
        {
            if (MissionRunning())
                action();
        });
    }

    bool (*SetHealth)(void* health, int value, void* hit) = nullptr;
    constexpr size_t Health = 0x54;
    constexpr size_t MaximumHealth = 0x5C;
    constexpr size_t Invulnerable = 0x75;
    std::atomic<bool> keepInvulnerable = false;

    uint8_t* SpeedMetrics = nullptr;
    constexpr size_t DebugSpeed = 0x40;

    // Vehicles
    void* (*FindProperties)(const uint32_t* name) = nullptr;
    void* (*Spawn)(const uint32_t* name, const uint32_t* properties, const Matrix* transform, int priority, void* layer, void* owner) = nullptr;
    uint32_t (*HashText)(const char* text, uint32_t previous) = nullptr;

    constexpr const char* Vehicles[] = {
        "1100NAR01", "270DX01", "425MHC01", "600CoupeS01", "625MHC01", "625MHCGTS01", "625MHCTaxi01",
        "625MHCTaxiGreen01", "860MHC01", "AggressorArmoured", "AggressorSWAT", "Bisai01", "BisaiSecurity01",
        "Bismarck01", "Blast01", "CanZi", "CanZiRed", "Cheer01", "Citta", "CommercialBoat01", "CommercialBoatX01",
        "CopBike", "CopSUV", "CS750R", "CungSau", "CungSau02", "Dampfross01", "DampfrossAmbulance01",
        "DampfrossArmoured01", "DampfrossCargoBox01", "DampfrossCity01", "DampfrossCop01", "DampfrossSWAT01",
        "Drag97901", "DrifterGT01", "DX30501", "Enterprise01", "etalon01", "FireEngine01", "GoldCoast01", "Gopher01",
        "GreenGill01", "Guide01", "Hassha01", "Heli01", "jet620v01", "Klienod01", "klienodcop", "klienodcop02",
        "KyouKan01", "Leo01", "LeoCoastGuard01", "LeoPolice01", "Limo01", "LittleBear01", "Loewe01", "Lowin",
        "Mollusk01", "Movit", "Movit02", "MOViTCargo01", "MovitLow", "MovitRetro01", "MVR01", "NeoV01", "Odaiko01",
        "Prime8C01", "RedSiren01", "RidgeSport", "RidgeSportSWAT01", "sampan01", "Seaker01", "SES01", "Spanner01",
        "Sting01", "Sting02", "SuperLight01", "Taikai01", "Terre01", "Tuono01", "Velocita01", "Wangan_Undercover01",
        "WanganCop01", "WanganGSX01", "YunSong01",
    };

    void SpawnVehicle(std::string name)
    {
        auto player = PlayerObject();
        if (!player)
            return;
        static int number = 0;
        const uint32_t properties = HashText(("object-physical-vehicle-" + name).c_str(), ~0u);
        if (!FindProperties(&properties))
            return;
        const uint32_t object = HashText(std::format("FusionFixVehicle{}", ++number).c_str(), ~0u);
        // Beside the camera's view of the player: in front, turned the same way
        alignas(16) Matrix transform = Transform(player);
        constexpr float Distance = 5.0f;
        for (int i = 0; i < 3; ++i)
            transform.m[3][i] += transform.m[0][i] * Distance;
        transform.m[3][2] += 1.0f;
        constexpr int Unreferenced = 0;
        Spawn(&object, &properties, &transform, Unreferenced, nullptr, nullptr);
    }

    GameRef<bool> bDrawHud;

    void DrawGame(asi_overlay::OverlayUI& ui)
    {
        auto player = PlayerObject();
        if (ui.Section("Picture"))
        {
            bool drawHud = bDrawHud;
            if (ui.Toggle("Show HUD", drawHud, "Off hides the HUD and the game's menus."))
                bDrawHud = drawHud;
        }

        if (ui.Section("Player"))
        {
            auto health = player ? Component(player, HealthIndex) : nullptr;
            if (!health)
                ui.Value("Player", "No player");
            else
            {
                const float maximum = Engine::Field<float>(health, MaximumHealth);
                float share = maximum > 0.0f ? Engine::Field<float>(health, Health) / maximum : 0.0f;
                if (ui.Percent("Health", share, 0.01f, 1.0f))
                    Request([share]()
                    {
                        if (auto object = PlayerObject())
                            if (auto target = Component(object, HealthIndex))
                                SetHealth(target, int(share * Engine::Field<float>(target, MaximumHealth)), nullptr);
                    });
                bool invulnerable = keepInvulnerable;
                if (ui.Toggle("No damage", invulnerable, "The player can't be hurt."))
                {
                    keepInvulnerable = invulnerable;
                    if (!invulnerable)
                        Request([]()
                        {
                            if (auto object = PlayerObject())
                                if (auto target = Component(object, HealthIndex))
                                    Engine::Field<bool>(target, Invulnerable) = false;
                        });
                }
                ui.Value("Money", std::format("HK$ {}", GetStatistic(Statistics(), Money)));
                if (ui.Button("Add HK$ 10000", nullptr, "Add"))
                    Request([]() { AddMoney(Statistics(), 10000); });
            }
        }

        if (player && ui.Section("Police"))
        {
            int level = Engine::Field<int>(Police(), HeatLevel);
            static const std::vector<std::string> levels{ "None", "1 star", "2 stars", "3 stars", "4 stars", "5 stars" };
            if (ui.Combo("Heat", level, levels))
                Request([level]() { SetHeatLevel(Police(), level, 0); });
        }

        if (ui.Section("Mission"))
        {
            if (!MissionRunning())
                ui.Value("Mission", "Not running");
            else
            {
                if (ui.Button("Restart mission", "Starts the running mission again.", "Restart"))
                    RequestMission(RestartMission);
                if (ui.Button("Last checkpoint", "Goes back to the mission's last checkpoint.", "Load"))
                    RequestMission(RestoreCheckpoint);
                if (ui.Button("Cancel mission", "Ends the running mission.", "Cancel"))
                    RequestMission(CancelMission);
            }
        }

        if (player && ui.Section("Vehicles"))
        {
            static int chosen = 0;
            static const std::vector<std::string> names(std::begin(Vehicles), std::end(Vehicles));
            ui.Combo("Vehicle", chosen, names);
            if (ui.Button("Create vehicle", "Puts the vehicle in front of the player.", "Create"))
                Request([name = names[chosen]]() { SpawnVehicle(name); });
        }
    }

    SafetyHookInline shUpdateClocks{};
    void UpdateClocks(uint64_t time, uint32_t elapsed, bool counting, bool last)
    {
        std::vector<std::function<void()>> actions;
        {
            std::lock_guard lock(requestLock);
            actions.swap(requests);
        }
        for (auto& action : actions)
            action();
        if (keepInvulnerable)
            if (auto player = PlayerObject())
                if (auto health = Component(player, HealthIndex))
                    Engine::Field<bool>(health, Invulnerable) = true;
        shUpdateClocks.unsafe_call<void>(time, elapsed, counting, last);
    }

    GameRef<IDXGISwapChain*> pSwapChain;

    SafetyHookInline shShowPicture{};
    void ShowPicture(uint32_t interval)
    {
        IDXGISwapChain* chain = pSwapChain;
        BindWindow(Engine::hWindow);
        asi_overlay::shaders::Attach11(chain, true);
        {
            asi_overlay::shaders::OverlayPass pass;
            overlay.Present(chain, ThisModule());
        }
        passInput = Camera::PassesInput();
        shShowPicture.unsafe_call<void>(interval);
    }
}

export namespace DeveloperOverlay
{
    bool Open()
    {
        return overlay.BlocksInput();
    }

    bool BlockInput()
    {
        return BlocksGame();
    }

    void Mouse(int x, int y)
    {
        Camera::AddMouse(x, y);
    }

    void Init()
    {
        auto pattern = [](std::string_view bytes) { return hook::pattern(bytes); };

        auto swapChain = pattern("89 35 ? ? ? ? 89 3D ? ? ? ? 44 38 35");
        pSwapChain.SetAddress(Engine::Operand<IDXGISwapChain*>(swapChain.get_first(0x2D)));
        shShowPicture = safetyhook::create_inline(pattern("48 89 5C 24 08 57 48 83 EC 30 80 3D ? ? ? ? 00 8B F9").get_first(), ShowPicture);

        pPlayer.SetAddress(Engine::Operand<uint8_t*>(pattern("48 8B 05 ? ? ? ? C3 CC CC CC CC CC CC CC CC 48 8B 05 ? ? ? ? 4C 8B C9").get_first(3)));
        CurrentVehicle = pattern("48 8B 41 70 48 85 C0 74 ? 48 8B 40 28").get_first<uint8_t*(uint8_t*)>();
        Teleport = pattern("40 57 48 83 EC 40 48 C7 44 24 30 FE FF FF FF 48 89 5C 24 50 48 8B DA 48 8B F9 45 33 C0").get_first<void(uint8_t*, const Matrix*)>();

        auto updateViews = pattern("48 8B C4 57 48 81 EC 00 01 00 00 48 C7 44 24 20 FE FF FF FF 48 89 58 08 48 89 70 10");
        auto director = static_cast<uint8_t*>(injector::GetBranchDestination(updateViews.get_first(0x30)).get<void>());
        pDirector.SetAddress(Engine::Operand<uint8_t*>(director + 3));
        LookAt = pattern("48 89 5C 24 08 57 48 83 EC 20 48 8B F9 48 83 C1 40 E8").get_first<void(void*, const Vector*, const Vector*, const Vector*)>();
        shUpdateViews = safetyhook::create_inline(updateViews.get_first(), UpdateViews);

        auto clocks = pattern("40 56 57 41 56 48 83 EC 50 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 70 48 89 6C 24 78 0F 29 74 24 40");
        shUpdateClocks = safetyhook::create_inline(clocks.get_first(), UpdateClocks);

        TimeOfDay = pattern("40 53 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 8B 05 ? ? ? ? A8 01 75 ? 83 C8 01 89 05 ? ? ? ? 48 8D 1D ? ? ? ? 48 8B CB E8 ? ? ? ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 90 48 8B C3 EB ? 48 8D 05 ? ? ? ? 48 83 C4 30 5B C3 F3 0F 10 1D").get_first<uint8_t*()>();
        SetTime = pattern("40 57 48 83 EC 60 0F 29 7C 24 40").get_first<void(void*, float, bool)>();
        SetWeather = pattern("0F 57 C0 0F 2F C8 76 ? F3 0F 10 05 ? ? ? ? 0F 2F C8 72 ? F3 0F 11 41 34").get_first<void(void*, float)>();
        LockWeather = pattern("84 D2 74 ? 8B 41 40").get_first<void(void*, bool)>();

        Statistics = pattern("40 53 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 8B 05 ? ? ? ? 48 8D 1D ? ? ? ? A8 01 75 ? 83 C8 01 89 05 ? ? ? ? 48 8B CB E8 ? ? ? ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 90 48 8B 0D").get_first<uint8_t*()>();
        GetStatistic = pattern("48 8B 81 10 18 00 00 48 63 D2 8B 84 90 CC 02 00 00").get_first<int(void*, int)>();
        AddMoney = pattern("F6 81 48 18 00 00 01 75 68 48 8B 81 10 18 00 00 01 90 C4 03 00 00").get_first<void(void*, int)>();

        Police = pattern("40 53 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 8B 0D ? ? ? ? 48 8D 1D ? ? ? ? F6 C1 01 75 ? 83 C9 01 89 0D ? ? ? ? 48 8B CB E8 ? ? ? ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 90 48 89 1D ? ? ? ? 48 8B C3 48 83 C4 30 5B C3 CC 33 C0").get_first<uint8_t*()>();
        SetHeatLevel = pattern("48 89 5C 24 08 57 48 83 EC 30 8B 81 F0 00 00 00").get_first<void(void*, int, int)>();

        bDrawHud.SetAddress(Engine::Operand<bool>(pattern("0F B6 05 ? ? ? ? 80 A3 63 03 00 00 01").get_first(3)));
        CancelMission = pattern("40 53 48 83 EC 20 E8 ? ? ? ? 48 8B C8 48 8B D8 E8 ? ? ? ? 48 85 C0 74 ? 83 B8 0C 01 00 00 02 74 ? 41 B9 03 00 00 00").get_first<void()>();
        Progression = reinterpret_cast<uint8_t* (*)()>(injector::GetBranchDestination(reinterpret_cast<uint8_t*>(CancelMission) + 6).get<void>());
        RestartMission = pattern("40 53 48 83 EC 20 E8 ? ? ? ? 48 8B C8 48 8B D8 E8 ? ? ? ? 48 85 C0 74 ? 83 B8 0C 01 00 00 02 74 ? 48 8B D0").get_first<void()>();
        RestoreCheckpoint = pattern("48 83 EC 28 E8 ? ? ? ? 48 8B 88 F8 15 00 00").get_first<void()>();
        SetHealth = pattern("40 57 48 83 EC 40 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 58 48 89 74 24 60 0F 29 74 24 30 48 8B D9").get_first<bool(void*, int, void*)>();

        HashText = pattern("4C 8B C1 48 85 C9 74 ? 0F B6 01 84 C0 74 ? 4C 8D 0D ? ? ? ? 66 66 0F 1F 84 00 00 00 00 00 8B CA").get_first<uint32_t(const char*, uint32_t)>();
        FindProperties = pattern("48 89 4C 24 08 48 83 EC 38 48 8B 4C 24 40 E8 ? ? ? ? 48 89 44 24 20 48 8B 44 24 20 48 83 C4 38 C3 CC CC CC CC CC CC CC CC CC CC CC CC CC CC 48 89 54 24 10").get_first<void*(const uint32_t*)>();
        Spawn = pattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 48 8B D9 48 8B CA 41 8B F9").get_first<void*(const uint32_t*, const uint32_t*, const Matrix*, int, void*, void*)>();

        // Is the game paused by its editor: a flag of the game's clock
        constexpr size_t DebugPause = 0x44;
        auto speed = pattern("80 3D ? ? ? ? 00 74 ? 8B 05 ? ? ? ? 3B 81 30 07 00 00");
        SpeedMetrics = Engine::Operand<uint8_t>(speed.get_first(2), 1) - DebugPause;

        asi_debug::Menu::SetTeleport({ [](Vector& position)
        {
            auto mover = Mover();
            if (!mover)
                return false;
            auto& transform = Transform(mover);
            position = { transform.m[3][0], transform.m[3][1], transform.m[3][2] };
            return true;
        }, [](const Vector& position) { Request([position]() { Move(position); }); } });
        asi_debug::Menu::SetTime({
            []() { return Engine::Field<float>(TimeOfDay(), Seconds) / 3600.0f; },
            [](float hours) { Request([hours]() { SetTime(TimeOfDay(), hours * 3600.0f, true); }); },
            []() { return Engine::Field<float>(TimeOfDay(), TimeRate) == 0.0f; },
            [](bool stop) { Engine::Field<float>(TimeOfDay(), TimeRate) = stop ? 0.0f : Engine::Field<float>(TimeOfDay(), NormalTimeRate); } });
        asi_debug::Menu::SetWeather({ { "Changes by itself", "Clear", "Clouds", "Rain" }, []()
        {
            if (!weatherLocked)
                return 0;
            const float state = Engine::Field<float>(TimeOfDay(), WeatherState);
            return state < 0.5f ? 1 : state < 1.5f ? 2 : 3;
        }, [](int weather)
        {
            weatherLocked = weather != 0;
            Request([weather]()
            {
                LockWeather(TimeOfDay(), weather != 0);
                if (weather)
                    SetWeather(TimeOfDay(), float(weather - 1));
            });
        } });
        asi_debug::Menu::SetSpeed({
            []() { return Engine::Field<float>(SpeedMetrics, DebugSpeed); },
            [](float speed) { Engine::Field<float>(SpeedMetrics, DebugSpeed) = speed; } });

        asi_debug::AddMenuPage();
        asi_overlay::Overlay::AddPage("Debug", "Sleeping Dogs", DrawGame);
        Camera::UseOwnMouse();
        Pad<0>::Attach(L"xinput1_3.dll");
        Pad<1>::Attach(L"xinput1_4.dll");
        Pad<2>::Attach(L"xinput9_1_0.dll");
    }
}
#endif
