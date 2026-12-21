module;

#include <stdafx.h>
#include <stdexcept>
#include <mutex>
#include "FixSettings.hpp"
#include "overlay/Debug.hpp"

export module Camera;

import ComVars;
import Cinematics;
import CameraContracts;
import CameraFrame;

export struct CameraDebugState
{
    bool available = false, valid = false, gameplay = false, cinematic = false;
    bool sampled = false;
    uint64_t calls = 0;
    uintptr_t owner = 0;
    int kind = -1, mode = -1;
    float target = 0, current = 0, factor = 1;
};

namespace
{
    struct Context
    {
        uintptr_t viewport = 0;
        uintptr_t controller = 0;
        ULONGLONG updated = 0;
        bool gameplay = false;
        bool cinematic = false;
        float originalTarget = 0.0f;
        int kind = -1, mode = -1;
        float current = 0.0f;
    };
    std::array<Context, 8> Contexts;
    std::mutex ContextMutex;
    uintptr_t(__cdecl* GetEngine)() = nullptr;
    uintptr_t(__thiscall* GetActorCamera)(uintptr_t) = nullptr;
    SafetyHookInline SceneOne, SceneTwo, SceneTwoNearFar, SceneOneNearFar;
    SafetyHookMid TargetHook;
    std::atomic<float> Factor{ 1.0f };
    CameraDebugState LastSample;
    uint64_t TargetCalls = 0;

    float Multiplier()
    {
        return Factor.load();
    }

    // Only the views drawn to the window: the first one and the split screen view (engine +25Ch). The client also lists render
    // target views with the player's controller, like the 1024x1024 character of the gear screens, their angle is made for them.
    uintptr_t Viewport(uintptr_t controller, uintptr_t wanted = 0, uintptr_t cameraActor = 0)
    {
        const auto engine = GetEngine ? GetEngine() : 0;
        const auto client = engine ? *reinterpret_cast<const uintptr_t*>(engine + 0x44) : 0;
        const auto count = client ? *reinterpret_cast<const int32_t*>(client + 0x30) : 0;
        const auto views = client ? *reinterpret_cast<const uintptr_t* const*>(client + 0x2C) : nullptr;
        if ((!controller && !cameraActor) || !views || count <= 0 || count > int(Contexts.size()))
            return 0;
        const auto split = *reinterpret_cast<const uintptr_t*>(engine + 0x25C);
        for (int32_t i = 0; i < count; ++i)
        {
            const auto viewport = views[i];
            if (!viewport || (wanted && wanted != viewport) || (i != 0 && viewport != split))
                continue;
            const auto actor = *reinterpret_cast<const uintptr_t*>(viewport + 0x30);
            if (cameraActor)
            {
                if (actor && GetActorCamera && (*reinterpret_cast<const uint32_t*>(actor + 0x60) & (1u << 18)) && GetActorCamera(actor) == cameraActor)
                    return viewport;
            }
            else if (actor == controller)
                return viewport;
        }
        return 0;
    }

    float Aspect(uintptr_t viewport)
    {
        const auto width = *reinterpret_cast<const int32_t*>(viewport + 0x4A0);
        const auto height = *reinterpret_cast<const int32_t*>(viewport + 0x4A4);
        return width > 0 && height > 0 ? float(width) / height : CameraFrame::Reference;
    }

    // How much of the multiplier a camera gets. The game goes from one camera mode to the next with a blend, also between two that follow
    // the player, and a blend can start from another one that hasn't ended: it gets the share of the cameras it's between.
    float Share(uintptr_t entity)
    {
        const int kind = *reinterpret_cast<const int*>(entity + 8);
        if (CameraFrame::Blend(kind))
        {
            const auto from = Share(*reinterpret_cast<const uintptr_t*>(entity + 0x2C4));
            const auto to = Share(*reinterpret_cast<const uintptr_t*>(entity + 0x2C8));
            return std::lerp(from, to, std::clamp(*reinterpret_cast<const float*>(entity + 0x2D4), 0.0f, 1.0f));
        }
        return CameraFrame::Gameplay(kind, *reinterpret_cast<const int*>(entity + 12)) ? 1.0f : 0.0f;
    }

    void Target(SafetyHookContext& regs)
    {
        const auto camera = regs.esi;
        const auto owner = *reinterpret_cast<const uintptr_t*>(camera + 0x1C);
        const auto viewport = Viewport(0, 0, owner);
        const auto controller = viewport ? *reinterpret_cast<const uintptr_t*>(viewport + 0x30) : 0;
        const auto entity = *reinterpret_cast<const uintptr_t*>(camera + 0x2C);
        const int kind = entity ? *reinterpret_cast<const int*>(entity + 8) : -1;
        const int mode = entity ? *reinterpret_cast<const int*>(entity + 12) : -1;
        const bool cinematic = CameraFrame::Cinematic(kind, mode) || (controller && (*reinterpret_cast<const uint32_t*>(controller + 0x3A4) & 4));
        const float share = entity && !cinematic ? Share(entity) : 0.0f;
        const bool gameplay = share > 0.0f;
        auto& angle = *reinterpret_cast<float*>(regs.ebp - 4);
        const float originalTarget = angle;
        const auto now = GetTickCount64();
        {
            std::lock_guard lock(ContextMutex);
            LastSample.sampled = true;
            LastSample.calls = ++TargetCalls;
            LastSample.owner = owner;
            LastSample.kind = kind;
            LastSample.mode = mode;
            LastSample.target = originalTarget;
            LastSample.current = *reinterpret_cast<const float*>(camera + 0x34);
            if (!viewport || !entity)
                return;
            auto selected = std::find_if(Contexts.begin(), Contexts.end(), [&](const Context& context) { return context.viewport == viewport; });
            if (selected == Contexts.end())
                selected = std::min_element(Contexts.begin(), Contexts.end(), [](const Context& a, const Context& b) { return a.updated < b.updated; });
            *selected = { viewport, controller, now, gameplay, cinematic, originalTarget, kind, mode,
                *reinterpret_cast<const float*>(camera + 0x34) };
        }
        if (!gameplay)
            return;
        const auto aspect = Aspect(viewport);
        angle = std::lerp(angle, CameraFrame::Target(angle, Multiplier(), aspect), share);
    }

    Context Current(uintptr_t viewport, uintptr_t controller)
    {
        std::lock_guard lock(ContextMutex);
        for (const auto& context : Contexts)
        {
            if (context.viewport == viewport && context.controller == controller && context.updated)
                return context;
        }
        return {};
    }

    bool Cinematic(uintptr_t viewport)
    {
        if (!viewport)
            return false;
        const auto controller = *reinterpret_cast<const uintptr_t*>(viewport + 0x30);
        return Viewport(controller, viewport) &&
            (Current(viewport, controller).cinematic || (*reinterpret_cast<const uint32_t*>(controller + 0x3A4) & 4) != 0);
    }

    float Forward(uintptr_t viewport, float angle, bool updateCull)
    {
        if (!viewport)
            return angle;
        const auto controller = *reinterpret_cast<const uintptr_t*>(viewport + 0x30);
        if (!Viewport(controller, viewport))
            return angle;
        const auto aspect = Aspect(viewport);
        const bool nativeCorrection = *reinterpret_cast<const int32_t*>(viewport + 0x520) != 0;
        const auto context = Current(viewport, controller);
        const bool limit = context.gameplay;
        const auto result = Cinematics::Active() ?
            Cinematics::Angle(angle, aspect, nativeCorrection) :
            CameraFrame::SceneInput(angle, aspect, nativeCorrection, true, limit);
        if (updateCull && UpdateCameraCullBias && CameraFrame::Valid(angle, aspect))
        {
            const auto horizontal = nativeCorrection && aspect > CameraFrame::Reference ? CameraFrame::Horizontal(result, aspect) : result;
            const auto reference = CameraFrame::Valid(context.originalTarget, aspect) ? context.originalTarget : angle;
            UpdateCameraCullBias(std::max(1.0f, horizontal / reference));
        }
        return result;
    }

    // Free camera (Ctrl+B, Debug builds). The scene nodes of the first window view get its position and rotation; the game builds
    // several per frame (the view and its passes) from the same pose, they all get the same one.
    namespace FreeFly
    {
        constexpr float RotatorUnits = 65536.0f / 6.28318531f;
        struct Pose
        {
            float position[3];
            int32_t rotation[3];
        };
        Pose Input{}, Output{}; // the game's pose of this frame and what its nodes get
        thread_local Pose Copy{};
        SafetyHookInline TickHook;
        std::atomic<float> Speed{ 1.0f };
        std::mutex PendingMutex;
        std::optional<asi_debug::Vector> PendingTeleport;
        asi_debug::Vector PawnLocation{};
        bool HasPawn = false;

        uintptr_t FirstView()
        {
            const auto engine = GetEngine ? GetEngine() : 0;
            const auto client = engine ? *reinterpret_cast<const uintptr_t*>(engine + 0x44) : 0;
            const auto views = client ? *reinterpret_cast<const uintptr_t* const*>(client + 0x2C) : nullptr;
            return views && *reinterpret_cast<const int32_t*>(client + 0x30) > 0 ? views[0] : 0;
        }

        void Apply(uintptr_t viewport, uintptr_t& position, uintptr_t& rotation)
        {
            if (!viewport || viewport != FirstView() || !position || !rotation)
                return;
            Pose pose{};
            std::memcpy(pose.position, reinterpret_cast<const void*>(position), sizeof(pose.position));
            std::memcpy(pose.rotation, reinterpret_cast<const void*>(rotation), sizeof(pose.rotation));
            static LARGE_INTEGER frequency{}, last{};
            LARGE_INTEGER now{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            QueryPerformanceCounter(&now);
            const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
            // Once a frame: the nodes of one frame come within a few milliseconds of each other
            if (std::memcmp(&pose, &Input, sizeof(pose)) != 0 || !last.QuadPart || dt > 0.002f)
            {
                last = now;
                Input = pose;
                const float p = float(pose.rotation[0]) / RotatorUnits, w = float(pose.rotation[1]) / RotatorUnits;
                asi_debug::Vector at{ pose.position[0], pose.position[1], pose.position[2] };
                asi_debug::Vector forward{ std::cos(p) * std::cos(w), std::cos(p) * std::sin(w), std::sin(p) };
                asi_debug::Vector up{ 0.0f, 0.0f, 1.0f };
                if (!asi_debug::FreeCamera::Update(dt, at, forward, up))
                {
                    Output = pose;
                    return;
                }
                Output.position[0] = at.x;
                Output.position[1] = at.y;
                Output.position[2] = at.z;
                Output.rotation[0] = int32_t(std::asin(std::clamp(forward.z, -1.0f, 1.0f)) * RotatorUnits);
                Output.rotation[1] = int32_t(std::atan2(forward.y, forward.x) * RotatorUnits);
                Output.rotation[2] = 0;
            }
            if (std::memcmp(&Output, &Input, sizeof(Output)) == 0)
                return;
            Copy = Output;
            position = reinterpret_cast<uintptr_t>(Copy.position);
            rotation = reinterpret_cast<uintptr_t>(Copy.rotation);
        }

        // The player's pawn: viewport actor (player controller) +310h, location +9Ch
        uintptr_t PlayerPawn()
        {
            const auto viewport = FirstView();
            const auto controller = viewport ? *reinterpret_cast<const uintptr_t*>(viewport + 0x30) : 0;
            const auto pawn = controller ? *reinterpret_cast<const uintptr_t*>(controller + 0x310) : 0;
            return pawn != controller ? pawn : 0;
        }

        // UGameEngine::Tick(delta, real delta): game speed, and the teleport on the game thread through the pawn's virtual
        // SetLocation (+144h, as AActor::execSetLocation calls it)
        void __fastcall Tick(void* engine, void* edx, float delta, float realDelta)
        {
            {
                const auto pawn = PlayerPawn();
                std::lock_guard lock(PendingMutex);
                HasPawn = pawn != 0;
                if (pawn && PendingTeleport)
                {
                    using SetLocation = int(__thiscall*)(uintptr_t, const asi_debug::Vector*, int);
                    reinterpret_cast<SetLocation>((*reinterpret_cast<void***>(pawn))[0x144 / 4])(pawn, &*PendingTeleport, 0);
                }
                PendingTeleport.reset();
                if (pawn)
                    PawnLocation = *reinterpret_cast<const asi_debug::Vector*>(pawn + 0x9C);
            }
            const float speed = std::max(Speed.load(), 0.001f);
            TickHook.unsafe_thiscall<void>(engine, delta * speed, realDelta * speed);
        }

        void Init()
        {
            TickHook = safetyhook::create_inline(hook::get_pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 81 EC 24 01 00 00 53 56 57 A1 ? ? ? ? 33 C5 50 8D 45 F4 64 A3 00 00 00 00 8B F1 8B 86 E4"), Tick);
            asi_debug::FreeCamera::rightHanded = false;
            asi_debug::FreeCamera::speed = 400.0f;
            asi_debug::FreeCamera::maxSpeed = 8000.0f;
            asi_debug::Menu::SetTeleport({ [](asi_debug::Vector& position)
            {
                std::lock_guard lock(PendingMutex);
                position = PawnLocation;
                return HasPawn;
            }, [](const asi_debug::Vector& position)
            {
                std::lock_guard lock(PendingMutex);
                PendingTeleport = position;
            } });
            asi_debug::Menu::SetSpeed({ [] { return Speed.load(); }, [](float speed) { Speed = speed; } });
        }
    }

    uintptr_t __fastcall One(uintptr_t scene, void* edx, uintptr_t viewport, uintptr_t actor, uintptr_t position, uintptr_t rotation, float angle)
    {
        Cinematics::SceneScope shot(viewport, Cinematic(viewport));
        if constexpr (WFP::DeveloperOverlay)
            FreeFly::Apply(viewport, position, rotation);
        return SceneOne.fastcall<uintptr_t>(scene, edx, viewport, actor, position, rotation, Forward(viewport, angle, true));
    }

    uintptr_t __fastcall Two(uintptr_t scene, void* edx, uintptr_t viewport, uintptr_t actor, uintptr_t position, uintptr_t rotation, float angle, float secondary)
    {
        Cinematics::SceneScope shot(viewport, Cinematic(viewport));
        if constexpr (WFP::DeveloperOverlay)
            FreeFly::Apply(viewport, position, rotation);
        return SceneTwo.fastcall<uintptr_t>(scene, edx, viewport, actor, position, rotation,
            Forward(viewport, angle, true), Forward(viewport, secondary, false));
    }

    uintptr_t __fastcall TwoNearFar(uintptr_t scene, void* edx, uintptr_t viewport, uintptr_t actor, uintptr_t position, uintptr_t rotation, float angle, float secondary, float nearPlane, float farPlane)
    {
        Cinematics::SceneScope shot(viewport, Cinematic(viewport));
        if constexpr (WFP::DeveloperOverlay)
            FreeFly::Apply(viewport, position, rotation);
        return SceneTwoNearFar.fastcall<uintptr_t>(scene, edx, viewport, actor, position, rotation,
            Forward(viewport, angle, true), Forward(viewport, secondary, false), nearPlane, farPlane);
    }

    uintptr_t __fastcall OneNearFar(uintptr_t scene, void* edx, uintptr_t viewport, uintptr_t actor, uintptr_t position, uintptr_t rotation, float angle, float nearPlane, float farPlane)
    {
        Cinematics::SceneScope shot(viewport, Cinematic(viewport));
        if constexpr (WFP::DeveloperOverlay)
            FreeFly::Apply(viewport, position, rotation);
        return SceneOneNearFar.fastcall<uintptr_t>(scene, edx, viewport, actor, position, rotation,
            Forward(viewport, angle, true), nearPlane, farPlane);
    }
}

// The camera (CameraImpl, its owner at +1Ch) is the first player's: the only one, or the first view in split screen
export bool IsFirstPlayerCamera(uintptr_t camera)
{
    const auto engine = GetEngine ? GetEngine() : 0;
    const auto client = engine ? *reinterpret_cast<const uintptr_t*>(engine + 0x44) : 0;
    const auto views = client ? *reinterpret_cast<const uintptr_t* const*>(client + 0x2C) : nullptr;
    const auto owner = camera ? *reinterpret_cast<const uintptr_t*>(camera + 0x1C) : 0;
    return owner && views && *reinterpret_cast<const int32_t*>(client + 0x30) > 0 && views[0] && Viewport(0, views[0], owner) == views[0];
}

export CameraDebugState GetCameraDebugState()
{
    CameraDebugState state;
    state.available = bool(TargetHook) && bool(SceneOne) && bool(SceneTwo) && bool(SceneTwoNearFar) && bool(SceneOneNearFar);
    state.factor = Multiplier();
    std::lock_guard lock(ContextMutex);
    state.sampled = LastSample.sampled;
    state.calls = LastSample.calls;
    state.owner = LastSample.owner;
    state.kind = LastSample.kind;
    state.mode = LastSample.mode;
    state.target = LastSample.target;
    state.current = LastSample.current;
    const Context* selected = nullptr;
    for (const auto& context : Contexts)
    {
        if (context.updated && (!selected || context.viewport == GameViewport || context.updated > selected->updated))
        {
            selected = &context;
            if (context.viewport == GameViewport)
                break;
        }
    }
    if (selected)
    {
        state.valid = true;
        state.gameplay = selected->gameplay;
        state.cinematic = selected->cinematic;
        state.kind = selected->kind;
        state.mode = selected->mode;
        state.target = selected->originalTarget;
        state.current = selected->current;
    }
    return state;
}

export void InitCamera()
{
    auto target = hook::pattern("F3 0F 10 46 34 0F 57 E4 0F 2E C4 D9 5D FC 9F F6 C4 44");
    auto engine = hook::pattern("83 3D ? ? ? ? 00 75 09 A1 ? ? ? ? 85 C0 75 05 A1 ? ? ? ? C3");
    auto actorCamera = hook::pattern("80 79 4D 02 75 03 33 C0 C3 8B 81 A4 06 00 00 C3");
    // The DX11 and DX9 executables differ only in the helper call inside each constructor.
    const auto& contracts = hook::pattern(CameraContracts::DX11[0].pattern).empty() ? CameraContracts::DX9 : CameraContracts::DX11;
    std::array<void*, 4> constructors{};
    for (size_t i = 0; i < constructors.size(); ++i)
        constructors[i] = hook::pattern(contracts[i].pattern).get_first();
    GetEngine = reinterpret_cast<decltype(GetEngine)>(engine.get_first());
    GetActorCamera = reinterpret_cast<decltype(GetActorCamera)>(actorCamera.get_first());
    Cinematics::SetEngine(GetEngine);
    auto publish = []()
    {
        static std::mutex mutex;
        std::lock_guard lock(mutex);
        const auto text = FixSettings().Get("MAIN.FOVFactor");
        float value = 1.0f;
        std::from_chars(text.data(), text.data() + text.size(), value);
        Factor.store(std::isfinite(value) ? std::clamp(value, 0.5f, 2.0f) : 1.0f);
    };
    FixSettings().OnChange("MAIN.FOVFactor", publish);
    publish();
    SceneOne = safetyhook::create_inline(constructors[0], One);
    SceneTwo = safetyhook::create_inline(constructors[1], Two);
    SceneTwoNearFar = safetyhook::create_inline(constructors[2], TwoNearFar);
    SceneOneNearFar = safetyhook::create_inline(constructors[3], OneNearFar);
    TargetHook = safetyhook::create_mid(target.get_first(14), Target);
    if constexpr (WFP::DeveloperOverlay)
        FreeFly::Init();
}
