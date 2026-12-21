module;

#include <stdafx.h>
#ifdef ASI_OVERLAY
#include <minidx8/d3d8.h>
#include "overlay/OverlayD3D8.hpp"
#include "overlay/DebugPage.hpp"
#include <intrin.h>
#include <chrono>
#endif

export module DeveloperOverlay;

#ifdef ASI_OVERLAY
import GameplayCamera;

namespace
{
    using FlyCamera = asi_debug::FreeCamera;
    asi_overlay::D3D8Overlay overlay;
    SafetyHookInline presentHook;
    IDirect3DDevice8* current = nullptr;

    HRESULT WINAPI Present(IDirect3DDevice8* device, const RECT* source, const RECT* dest, HWND window, const RGNDATA* dirty)
    {
        if (device == current)
        {
            HMODULE module = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&Present), &module);
            overlay.Present(device, module, source);
        }
        return presentHook.unsafe_stdcall<HRESULT>(device, source, dest, window, dirty);
    }

    std::atomic<float> speed{ 1.0f };
    SafetyHookInline sceneHook;
    void (__thiscall* resetInput)(void*) = nullptr;

    using namespace PTGameplayCamera;
    using Vector = asi_debug::Vector;
    SafetyHookInline loadHook;
    int (__thiscall* moveActor)(void*, void*, Vector, int, int, int, int) = nullptr;
    void (__thiscall* processEvent)(void*, void*, void*, void*) = nullptr;
    int (__thiscall* exec)(void*, const wchar_t*, void*) = nullptr;
    void** logDevice = nullptr;
    std::optional<Vector> player, destination;
    void* playerClass = nullptr;
    void* invincible = nullptr;
    void* stealth = nullptr;
    bool godMode = false, hidden = false;
    struct Command
    {
        const wchar_t* name;
        const char* label;
        void* function = nullptr;
    };
    Command commands[] =
    {
        { L"Invincible", "Invincible" },
        { L"Stealth", "Stealth diagnostics" },
        { L"Health", "Restore health" },
        { L"Ammo", "Refill ammo" }
    };
    void* pendingCommand = nullptr;
    const wchar_t* pendingMap = nullptr;

    // Draw and Present run on the game thread. Resolve the pawn again before applying a request.
    void UpdatePlayer(void* controller, void* pawn)
    {
        auto cls = Read<void*>(controller, 36);
        if (playerClass != cls)
        {
            playerClass = cls;
            invincible = Property(cls, L"bInvincible", L"BoolProperty");
            stealth = Property(cls, L"bDebugStealth", L"BoolProperty");
            for (auto& command : commands)
                command.function = nullptr;
            unsigned count = 0;
            for (auto field = Read<void*>(cls, 60); field && ++count <= 2048; field = Read<void*>(field, 48))
            {
                if (!Type(field, L"Function") || Read<uint16_t>(field, 96) || Read<uint16_t>(field, 100))
                    continue;
                for (auto& command : commands)
                    if (Leaf(field) == command.name)
                        command.function = field;
            }
        }
        if (auto function = std::exchange(pendingCommand, nullptr))
        {
            uint8_t params{};
            processEvent(controller, function, &params, nullptr);
        }
        godMode = invincible && Flag(controller, invincible);
        hidden = stealth && Flag(controller, stealth);
        if (auto target = std::exchange(destination, std::nullopt))
        {
            if (auto level = Read<void*>(pawn, 188))
                moveActor(level, pawn, *target, 0, 0, 0, 0);
        }
        player = Read<Vector>(pawn, 332);
    }

    void* __fastcall LoadMap(void* engine, void*, void* url, void* error)
    {
        FlyCamera::Set(false);
        player.reset();
        destination.reset();
        pendingCommand = nullptr;
        pendingMap = nullptr;
        playerClass = nullptr;
        asi_debug::Menu::Spots().clear();
        return loadHook.unsafe_thiscall<void*>(engine, url, error);
    }

    void DrawDebug(asi_overlay::OverlayUI& ui)
    {
        asi_debug::DrawMenu(ui);
        if (player && ui.Section("Player"))
        {
            for (auto& command : commands)
            {
                if (!command.function || (&command == &commands[0] && !invincible) || (&command == &commands[1] && !stealth))
                    continue;
                bool* flag = &command == &commands[0] ? &godMode : &command == &commands[1] ? &hidden : nullptr;
                if (flag ? ui.Toggle(command.label, *flag) : ui.Button(command.label, nullptr, "Apply"))
                    pendingCommand = command.function;
            }
        }
        if (ui.Section("Level"))
        {
            static const std::vector<std::string> maps{ "Dili", "Paris", "Train" };
            static const wchar_t* travel[]{ L"OPEN 1_1_1_EMBASSY", L"OPEN 2_1_1_LAB", L"OPEN 2_2_1_Train" };
            static int index = 0;
            ui.Combo("Map", index, maps);
            if (ui.Button("Load map", "Leaves the current level without saving.", "Load"))
                pendingMap = travel[index];
        }
    }

    void* __fastcall Scene(void* node, void*, void* viewport, void* actor, float x, float y, float z, int pitch, int yaw, int roll, float fov)
    {
        // Only the primary Draw call. The other constructors also serve projection queries.
        if (reinterpret_cast<uintptr_t>(_ReturnAddress()) == callers[callers[0] ? 0 : 3] && viewport && !Read<int>(viewport, 336))
        {
            player.reset();
            auto controller = Read<void*>(viewport, 52);
            if (controller && Controller(controller) && !Flag(controller, contract.cinematic) && actor && actor == Value<void*>(controller, contract.pawn))
            {
                UpdatePlayer(controller, actor);
                using Clock = std::chrono::steady_clock;
                static auto last = Clock::now();
                const auto now = Clock::now();
                const float dt = std::chrono::duration<float>(now - last).count();
                last = now;
                constexpr float units = 65536.0f / 6.28318531f;
                const float p = pitch / units, w = yaw / units;
                asi_debug::Vector eye{ x, y, z }, up{ 0, 0, 1 };
                asi_debug::Vector forward{ std::cos(p) * std::cos(w), std::cos(p) * std::sin(w), std::sin(p) };
                if (FlyCamera::Update(dt, eye, forward, up))
                {
                    x = eye.x;
                    y = eye.y;
                    z = eye.z;
                    pitch = int(std::round(std::asin(std::clamp(forward.z, -1.0f, 1.0f)) * units));
                    yaw = int(std::round(std::atan2(forward.y, forward.x) * units));
                }
                static bool blocked = false;
                const bool block = overlay.BlocksInput() || FlyCamera::BlocksGameInput();
                if (!std::exchange(blocked, block) && block)
                {
                    if (auto input = Read<void*>(viewport, 100))
                        resetInput(input);
                }
            }
        }
        return sceneHook.unsafe_thiscall<void*>(node, viewport, actor, x, y, z, pitch, yaw, roll, fov);
    }
}

export namespace DeveloperOverlay
{
    float BeginTick(void* engine)
    {
        if (auto map = std::exchange(pendingMap, nullptr))
        {
            // Exec belongs to the engine's FExec base.
            exec(static_cast<uint8_t*>(engine) + 44, map, *logDevice);
        }
        return speed.load();
    }

    bool BlocksInput()
    {
        return overlay.BlocksInput() || FlyCamera::BlocksGameInput();
    }

    bool Message(HWND window, UINT msg, WPARAM wp, LPARAM lp, LRESULT& result)
    {
        FlyCamera::window = window;
        if (overlay.Message(window, msg, wp, lp, result))
            return true;
        result = 0;
        return FlyCamera::Message(msg, wp, lp);
    }

    void Attach(IDirect3DDevice8* device)
    {
        if (!device || current == device)
            return;
        if (current)
            overlay.ShutdownRenderer();
        current = device;
        if (!presentHook)
            presentHook = safetyhook::create_inline((*reinterpret_cast<void***>(device))[15], Present);
    }

    void Init()
    {
        FlyCamera::rightHanded = false;
        FlyCamera::speed = 300.0f;
        FlyCamera::maxSpeed = 3000.0f;
        asi_debug::Menu::SetSpeed({ [] { return speed.load(); }, [](float value) { speed = value; }, 0.1f });
        asi_debug::Menu::SetTeleport({
            [](Vector& position)
            {
                if (!player)
                    return false;
                position = *player;
                return true;
            },
            [](const Vector& position) { destination = position; } });
        asi_overlay::Overlay::AddPage("Debug", "Debug menu", DrawDebug, -100);
        auto engine = GetModuleHandleW(L"Engine.dll");
        auto core = GetModuleHandleW(L"Core.dll");
        logDevice = reinterpret_cast<void**>(GetProcAddress(core, "?GLog@@3PAVFOutputDevice@@A"));
        processEvent = reinterpret_cast<decltype(processEvent)>(GetProcAddress(core, "?ProcessEvent@UObject@@UAEXPAVUFunction@@PAX1@Z"));
        exec = reinterpret_cast<decltype(exec)>(GetProcAddress(engine, callers[0] ? "?Exec@UGameEngine@@UAEHPBGAAVFOutputDevice@@@Z" : "?Exec@UGameEngine@@UAEHPB_WAAVFOutputDevice@@@Z"));
        moveActor = reinterpret_cast<decltype(moveActor)>(GetProcAddress(engine, "?FarMoveActor@ULevel@@UAEHPAVAActor@@VFVector@@HHHH@Z"));
        loadHook = safetyhook::create_inline(GetProcAddress(engine, "?LoadMap@UGameEngine@@UAEPAVULevel@@ABVFURL@@AAVFString@@@Z"), LoadMap);
        resetInput = reinterpret_cast<decltype(resetInput)>(GetProcAddress(engine, "?ResetInput@UInput@@UAEXXZ"));
        sceneHook = safetyhook::create_inline(GetProcAddress(engine, "??0FCameraSceneNode@@QAE@PAVUViewport@@PAVAActor@@VFVector@@VFRotator@@M@Z"), Scene);
    }
}
#endif
