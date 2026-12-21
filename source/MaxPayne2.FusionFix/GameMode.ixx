module;

#include <stdafx.h>
#include "overlay/Debug.hpp"

export module GameMode;

import ComVars;
import e2mfc;

// Free camera (Ctrl+B, developer builds). The player camera's update places the level camera object (rotation rows
// right, up, forward; Y up). While flying that update is skipped and the object is turned and moved with the room
// tracking the game's own fly camera uses, so the rooms seen follow the camera. Game speed scales the frame time
// MaxPayne_GameMode::update gets.
namespace FreeFlight
{
    struct Vector3
    {
        float x, y, z;
    };

    SafetyHookInline UpdateHook;
    SafetyHookInline GameModeUpdateHook;
    std::atomic<float> Speed{ 1.0f };

    const float*(__fastcall* GetPosition)(void* object, void* edx) = nullptr;
    const float*(__fastcall* GetRotation)(void* object, void* edx) = nullptr;
    void*(__fastcall* GetCurrentRoom)(void* object, void* edx) = nullptr;
    void(__fastcall* SetRotation)(void* object, void* edx, const float* matrix) = nullptr;
    void(__fastcall* SetCurrentRoom)(void* object, void* edx, void* room, const float* position, const float* rotation) = nullptr;
    void(__fastcall* SetSecondaryRooms)(void* object, void* edx, void* room) = nullptr;
    void*(__fastcall* GetTracker)() = nullptr;
    void(__fastcall* TrackPrimaryRoom)(void* tracker, void* edx, void** room, const void* segment) = nullptr;
    void(__fastcall* LineSegment)(void* segment, void* edx, const Vector3* start, const Vector3* end) = nullptr;
    void(__fastcall* LineSegmentDestructor)(void* segment, void* edx) = nullptr;
    const float*(__fastcall* LineSegmentEnd)(const void* segment, void* edx) = nullptr;

    void __fastcall Update(void* camera, void* edx, void* target, void* time)
    {
        if (!asi_debug::FreeCamera::Active())
            UpdateHook.unsafe_fastcall(camera, edx, target, time);

        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        auto matrix = GetRotation(camera, nullptr);
        auto current = GetPosition(camera, nullptr);
        asi_debug::Vector position{ current[0], current[1], current[2] };
        asi_debug::Vector forward{ matrix[6], matrix[7], matrix[8] };
        asi_debug::Vector up{ 0.0f, 1.0f, 0.0f };
        if (!asi_debug::FreeCamera::Update(dt, position, forward, up))
            return;

        auto right = up.Cross(forward).Normalized();
        const float rotation[9] = { right.x, right.y, right.z, up.x, up.y, up.z, forward.x, forward.y, forward.z };
        SetRotation(camera, nullptr, rotation);

        // Follow the move through the rooms' portals, without collision
        Vector3 start{ current[0], current[1], current[2] };
        Vector3 end{ position.x, position.y, position.z };
        alignas(16) uint8_t segment[256]{};
        LineSegment(segment, nullptr, &start, &end);
        void* room = GetCurrentRoom(camera, nullptr);
        TrackPrimaryRoom(GetTracker(), nullptr, &room, segment);
        SetCurrentRoom(camera, nullptr, room, LineSegmentEnd(segment, nullptr), GetRotation(camera, nullptr));
        SetSecondaryRooms(camera, nullptr, room);
        LineSegmentDestructor(segment, nullptr);
    }

    void __fastcall GameModeUpdate(void* mode, void* edx, float frameTime)
    {
        GameModeUpdateHook.unsafe_fastcall(mode, edx, frameTime * Speed.load());
    }

    template<typename T>
    void Import(T& function, HMODULE module, const char* name)
    {
        function = reinterpret_cast<T>(GetProcAddress(module, name));
        if (!function)
            throw std::runtime_error(name);
    }

    void Init()
    {
        auto levelRuntime = GetModuleHandleW(L"X_LevelRuntimeMFC");
        auto physics = GetModuleHandleW(L"X_PhysicalSimulationMFC");
        Import(GetPosition, levelRuntime, "?getPosition@X_LevelRuntimeObjectBase@@QBEABV?$M_Vector3Template@M@@XZ");
        Import(GetRotation, levelRuntime, "?getRotation@X_LevelRuntimeObjectBase@@QBEABV?$M_Matrix3Template@M@@XZ");
        Import(GetCurrentRoom, levelRuntime, "?getCurrentRoom@X_LevelRuntimeObjectBase@@QBEPAVX_LevelRuntimeRoom@@XZ");
        Import(SetRotation, levelRuntime, "?setRotation@X_LevelRuntimeObjectBase@@QAEXABV?$M_Matrix3Template@M@@@Z");
        Import(SetCurrentRoom, levelRuntime, "?setCurrentRoomNoChecks@X_LevelRuntimeObjectBase@@QAEXPAVX_LevelRuntimeRoom@@ABV?$M_Vector3Template@M@@ABV?$M_Matrix3Template@M@@@Z");
        Import(SetSecondaryRooms, levelRuntime, "?setSecondaryRoomsNoChecks@X_LevelRuntimeObjectBase@@QAEXPAVX_LevelRuntimeRoom@@@Z");
        Import(GetTracker, levelRuntime, "?getInstance@X_RuntimeRoomTracker@@SIPAV1@XZ");
        Import(TrackPrimaryRoom, levelRuntime, "?trackPrimaryRoom@X_RuntimeRoomTracker@@QAEXAAPAVX_LevelRuntimeRoom@@ABVX_LineSegment@@@Z");
        Import(LineSegment, physics, "??0X_LineSegment@@QAE@ABV?$M_Vector3Template@M@@0@Z");
        Import(LineSegmentDestructor, physics, "??1X_LineSegment@@QAE@XZ");
        Import(LineSegmentEnd, physics, "?getEnd@X_LineSegment@@QBEABV?$M_Vector3Template@M@@XZ");

        // The player camera's update(target, time)
        UpdateHook = safetyhook::create_inline(hook::get_pattern("6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 81 EC E0 01 00 00 53 56 57 8B F1 68"), Update);
        // MaxPayne_GameMode::update(frame time)
        GameModeUpdateHook = safetyhook::create_inline(hook::get_pattern("64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 83 EC 64 55 56 8B F1 8B 86 E8 00 00 00"), GameModeUpdate);
        asi_debug::Menu::SetSpeed({ [] { return Speed.load(); }, [](float speed) { Speed = speed; } });
        asi_debug::FreeCamera::rightHanded = false;
    }
}

class GameMode
{
public:
    GameMode()
    {
        WFP::onInitEvent() += []()
        {
            // MP_GameMode render function, where the game view gets rendered
            auto pattern = hook::pattern("C6 86 48 01 00 00 01 FF 15 ? ? ? ? 8B 8E A0 10 00 00 FF 15");
            static auto MP_GameModeRenderHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs) //0x451B93
            {
                MP_GameMode::pInstance = (uint8_t*)regs.esi;
                bGameViewRendered = true;
                Cinematic::UpdateBorders(MP_GameMode::pInstance);
            });

            // MP_GameMode destructor. The game mode is deleted on quit, while the progress bar still draws.
            pattern = hook::pattern("C7 06 ? ? ? ? C7 46 19 ? ? ? ? C7 86 BE 00 00 00 ? ? ? ? C7 44 24 24 19 00 00 00");
            static auto MP_GameModeDestructorHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs) //0x46A412
            {
                if ((uint8_t*)regs.esi == MP_GameMode::pInstance)
                    MP_GameMode::pInstance = nullptr;
            });

            // Cutscene borders: every height multiplier read in MP_HUDMode's render function, which moves
            // subtitles clear of the letterbox bars and then draws them
            pattern = hook::pattern("8B 8E AE 00 00 00 33 DB 89 5C 24 ? E8"); // subtitle offset check
            injector::MakeCALL(pattern.get_first(12), Cinematic::GetBordersHeightMultiplier, true); //0x488A01
            pattern = hook::pattern("8B 8E AE 00 00 00 E8 ? ? ? ? D8 2D ? ? ? ? 8B 8E 07 02 00 00"); // subtitle offset
            injector::MakeCALL(pattern.get_first(6), Cinematic::GetBordersHeightMultiplier, true); //0x488A1D
            pattern = hook::pattern("FF 52 0C 8B 8E AE 00 00 00 E8"); // subtitle offset restore check
            injector::MakeCALL(pattern.get_first(9), Cinematic::GetBordersHeightMultiplier, true); //0x488B23
            pattern = hook::pattern("8B 8E AE 00 00 00 E8 ? ? ? ? D8 1D ? ? ? ? DF E0 F6 C4 05 0F 8A ? ? ? ? 8B 15"); // bars check
            injector::MakeCALL(pattern.get_first(6), Cinematic::GetBordersHeightMultiplier, true); //0x488C05
            pattern = hook::pattern("8B 8E AE 00 00 00 D9 5C 24 10 E8"); // bar height
            injector::MakeCALL(pattern.get_first(10), Cinematic::GetBordersHeightMultiplier, true); //0x488C68

            // MP_HUDMode's render function updates the fade layer right before drawing it
            pattern = hook::pattern("8B 8E F0 02 00 00 D9 1C 24 E8");
            static auto MaxPayne_HUDFadeLayerHook = safetyhook::create_mid(pattern.get_first(9), [](SafetyHookContext& regs) //0x4889F0
            {
                if (regs.ecx)
                    MaxPayne_HUDFadeLayer::pSprite = *(uint8_t**)(regs.ecx + 0xAD);
            });

            // Graphic novels: key toggles between the original framing and the whole page as large as the screen allows
            pattern = hook::pattern("56 57 8B F1 E8 ? ? ? ? 8B 7C 24 0C 8D 46 37 50 8D 4F 38 E8"); // MaxPayne_GraphicNovelPage::show
            MaxPayne_GraphicNovelPage::shShow = safetyhook::create_inline(pattern.get_first(), MaxPayne_GraphicNovelPage::show); //0x4862D0

            // Graphic novel cursor bounds, see UpdateCursorBounds
            pattern = hook::pattern("52 68 00 00 20 44 E8 ? ? ? ? 51 D9 1C 24 6A 00 E8 ? ? ? ? D9 5C 24 ? 8B 44 24 ? 50 68 00 00 F0 43 E8 ? ? ? ? 51 D9 1C 24 6A 00 E8"); // MP_GraphicNovelMode::update
            injector::MakeCALL(pattern.get_first(6), ClampCursorRight, true); //0x484FB5
            injector::MakeCALL(pattern.get_first(17), ClampCursorLeft, true);
            injector::MakeCALL(pattern.get_first(36), ClampCursorBottom, true);
            injector::MakeCALL(pattern.get_first(47), ClampCursorTop, true);

            // Post-processing (pain and bullet time): the scene is warped with a grid covering the render target
            pattern = hook::pattern("8B 8E 9C 00 00 00 52 68 ? ? ? ? E8");
            static auto PostProcessWarpHook = safetyhook::create_mid(pattern.get_first(12), [](SafetyHookContext& regs) //0x47AB87
            {
                KeepOriginalProjection(*(void**)(regs.ecx + 0x10));
            });

            if constexpr (WFP::DeveloperOverlay)
                FreeFlight::Init();
        };
    }
} GameMode;
