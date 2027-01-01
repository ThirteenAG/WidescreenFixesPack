module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "DeveloperOverlay.hpp"
#include "Shared/MaxPayne/ModernCamera.hpp"
#ifdef ASI_OVERLAY
#include "overlay/Overlay.hpp"
#endif

export module FreeCamera;

import ComVars;
import input;
import RawMouse;

// The camera follows three points of the player's character: where it starts from, and the line he aims along. They are
// turned around him after he updated, so the camera, its distance, its walls, rooms and the crosshair work as before.
namespace FreeCamera
{
    using namespace MaxPayneCamera;

    // X_Character
    constexpr ptrdiff_t Object = 0x1E, ShootDodging = 70, Airborne = 63, Aiming = 10, Dying = 7;
    constexpr ptrdiff_t CharacterInput = 0x2F9, Points = 0x49C;
    constexpr size_t PointCount = 4;
    constexpr ptrdiff_t WeaponArsenal = 0x398, SkinItems = 0x39C;
    // X_WeaponArsenal, one set for each hand
    constexpr ptrdiff_t WeaponSets = 12, WeaponSetSize = 621, WeaponSetCount = 2;
    // MaxPayne_GameMode
    constexpr ptrdiff_t PlayerCamera = 4212;
    // X_LevelRuntimeObject
    constexpr ptrdiff_t Rotation = 0x30, Position = 0x54, Room = 0x60;
    // X_LevelRuntimeRoom
    constexpr ptrdiff_t RoomToWorld = 0x5C;
    // X_CharacterInput
    constexpr ptrdiff_t Turn = 0x7A, Aim = 0x7E;
    // MaxPayne_PlayerInput, part of the game mode
    constexpr ptrdiff_t PlayerInput = 0x258, InputTurn = 0x19, InputAim = 0x1D, TurnedByScript = 0x2D;
    constexpr size_t ReadForwardBackward = 0, ReadLeftRight = 1, ReadAimUpDown = 18, ReadAimLeftRight = 19;

    SafetyHookInline shUpdate, shUpdateInput, shDrawCharacter, shDrawWeapon, shDrawSkinItem;
    float(__fastcall* GetUnscaledTime)(void* time, void* edx) = nullptr;
    void*(__fastcall* GetUseTrigger)(uint8_t* character, void* edx) = nullptr;

    std::atomic<bool> Enabled{ false };
    bool wasEnabled = false;
    State state;
    uint8_t* character = nullptr;
    float lean = 0.0f;
    std::array<float, PointCount * 3> points;
    bool pointsTurned = false;
    // The camera moves the view in this frame
    bool active = false;
    CloseUp closeUp;

    template<typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // The direction he faces, in the space all rooms share
    float BodyYaw(uint8_t* self)
    {
        auto forward = &Field<float>(self, Object + Rotation) + 6;
        auto room = Field<uint8_t*>(self, Object + Room);
        if (!room)
            return std::atan2(forward[0], forward[2]);
        auto world = &Field<float>(room, RoomToWorld);
        return std::atan2(forward[0] * world[0] + forward[1] * world[3] + forward[2] * world[6],
            forward[0] * world[2] + forward[1] * world[5] + forward[2] * world[8]);
    }

    void RestorePoints(uint8_t* self)
    {
        if (pointsTurned && self == character)
            std::copy(points.begin(), points.end(), &Field<float>(self, Points));
        pointsTurned = false;
    }

    void TurnPoints(uint8_t* self, float angle)
    {
        if (angle == 0.0f)
            return;
        auto values = &Field<float>(self, Points);
        std::copy_n(values, points.size(), points.begin());
        pointsTurned = true;
        auto center = &Field<float>(self, Object + Position);
        const float sine = std::sin(angle), cosine = std::cos(angle);
        for (size_t i = 0; i < points.size(); i += 3)
        {
            const float x = values[i] - center[0], z = values[i + 2] - center[2];
            values[i] = center[0] + x * cosine + z * sine;
            values[i + 2] = center[2] + z * cosine - x * sine;
        }
    }

    // From the space of a room to the one all rooms share
    std::array<float, 3> InWorld(uint8_t* room, const float* position)
    {
        if (!room)
            return { position[0], position[1], position[2] };
        auto world = &Field<float>(room, RoomToWorld);
        std::array<float, 3> result;
        for (size_t i = 0; i < result.size(); i++)
            result[i] = position[0] * world[i] + position[1] * world[3 + i] + position[2] * world[6 + i] + world[9 + i];
        return result;
    }

    bool IsSteering()
    {
        return active && character == MaxPayne_GameMode::GetPlayerCharacter();
    }

    bool IsTooClose()
    {
        auto camera = Field<uint8_t*>(MaxPayne_GameMode::pInstance, PlayerCamera);
        return closeUp.Update(InWorld(Field<uint8_t*>(camera, Room), &Field<float>(camera, Position)).data(),
            InWorld(Field<uint8_t*>(character, Object + Room), &Field<float>(character, Points)).data(), state.view - state.body);
    }

    void* __fastcall DrawCharacter(uint8_t* self, void* edx, bool first)
    {
        if (IsSteering() && self == character + Object && IsTooClose())
            return nullptr;
        return shDrawCharacter.unsafe_fastcall<void*>(self, edx, first);
    }

    void* __fastcall DrawWeapon(uint8_t* self, void* edx, bool first)
    {
        if (IsSteering())
        {
            auto weapons = Field<uint8_t*>(Field<uint8_t*>(character, WeaponArsenal), WeaponSets);
            if (self >= weapons && self < weapons + WeaponSetSize * WeaponSetCount && IsTooClose())
                return nullptr;
        }
        return shDrawWeapon.unsafe_fastcall<void*>(self, edx, first);
    }

    void* __fastcall DrawSkinItem(uint8_t* self, void* edx, bool first)
    {
        if (IsSteering())
        {
            auto items = Field<uint8_t*>(character, SkinItems);
            auto begin = Field<uint8_t**>(items, 8), end = Field<uint8_t**>(items, 12);
            if (std::find(begin, end, self) != end && IsTooClose())
                return nullptr;
        }
        return shDrawSkinItem.unsafe_fastcall<void*>(self, edx, first);
    }

    float Read(uint8_t* playerInput, size_t control)
    {
        auto table = *reinterpret_cast<float(__fastcall***)(void*, void*)>(playerInput);
        return table[control](playerInput, nullptr);
    }

    bool HasToFace(uint8_t* self)
    {
        using namespace MaxPayne_ConfiguredInput;
        for (auto control : { Shoot, BulletTime, DodgeModifier, DodgeLeft, DodgeRight, DodgeForward, DodgeBackward })
        {
            if (IsControlHeld(control))
                return true;
        }
        auto properties = self + X_Character::CHARACTER_PROPERTIES;
        if (properties[ShootDodging] || properties[Aiming] || MaxPayne_GameMode::IsSniperZooming() || IsControlHeld(SniperZoom))
            return true;
        // He uses what he stands in front of; when that is nothing, what is in the view
        return IsControlHeld(Use) && !GetUseTrigger(self, nullptr);
    }

    // The game creates him or restores him from a save: the view starts behind him again
    void Forget(uint8_t* self)
    {
        if (self != character)
            return;
        character = nullptr;
        active = pointsTurned = closeUp.hidden = false;
        lean = 0.0f;
    }

    void __fastcall Update(uint8_t* self, void* edx, void* time)
    {
        const bool enabled = Enabled.load(std::memory_order_relaxed);
        if ((!enabled && !wasEnabled) || self != MaxPayne_GameMode::GetPlayerCharacter())
            return shUpdate.unsafe_fastcall(self, edx, time);

        RestorePoints(self);
        auto playerInput = MaxPayne_GameMode::pInstance + PlayerInput;
        const float bodyYaw = BodyYaw(self);
        if (self != character || !wasEnabled)
            state.Reset(bodyYaw);
        character = self;
        active = false;

        // Scenes and scripts turn him themselves
        if (X_Crosshair::sm_bCameraPathRunning || playerInput[TurnedByScript])
        {
            shUpdate.unsafe_fastcall(self, edx, time);
            state.Reset(BodyYaw(self));
            wasEnabled = enabled;
            return;
        }

        const float unscaled = GetUnscaledTime(time, nullptr);
        if (unscaled > 0.0f)
        {
            auto properties = self + X_Character::CHARACTER_PROPERTIES;
            input = { .sampling = true, .time = unscaled };
            Frame frame{ .time = unscaled };
            frame.yaw = Read(playerInput, ReadAimLeftRight);
            const float pitch = Read(playerInput, ReadAimUpDown);
            const bool stillView = frame.yaw == 0.0f && !input.mouseMoved;
            frame.right = -Read(playerInput, ReadLeftRight);
            frame.ahead = Read(playerInput, ReadForwardBackward);
            frame.stick = stillView && input.stickSteers;
            frame.face = !enabled || HasToFace(self);
            frame.airborne = properties[Airborne] != 0;
            frame.helpless = properties[Dying] != 0;
            input.sampling = false;

            const float turn = state.Update(frame, bodyYaw);
            const float turning = state.free ? turn : frame.yaw;
            lean = std::abs(turning) > 0.3f * unscaled ? std::copysign(1.0e-6f, turning) : 0.0f;
            Field<float>(self, CharacterInput + Turn) = turn;
            Field<float>(self, CharacterInput + Aim) = pitch;
        }

        input.steering = state.free;
        shUpdate.unsafe_fastcall(self, edx, time);
        input.steering = false;
        TurnPoints(self, state.Finish(BodyYaw(self)));
        wasEnabled = enabled;
        active = enabled && !(self + X_Character::CHARACTER_PROPERTIES)[Dying];
    }

    // The game reads the mouse here for its next update, a frame late. The turn was already given to the character.
    void __fastcall UpdateInput(uint8_t* self, void* edx, void* time)
    {
        shUpdateInput.unsafe_fastcall(self, edx, time);
        if (!Enabled.load(std::memory_order_relaxed) || !MaxPayne_GameMode::pInstance || self != MaxPayne_GameMode::pInstance + PlayerInput || self[TurnedByScript])
            return;
        // The sign alone makes him lean into a turn
        Field<float>(self, InputTurn) = lean;
        Field<float>(self, InputAim) = 0.0f;
    }

    void Init()
    {
        // X_Character::update
        auto pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 81 EC 58 01 00 00 56 57 8B F9 89 7D D4 E8");
        shUpdate = safetyhook::create_inline(pattern.get_first(), Update);
        // MaxPayne_PlayerInput::update
        pattern = hook::pattern("55 8B EC 83 EC 44 53 57 8B F9 8B 4D 08 E8 ? ? ? ? D9 5D FC 8A 47 2D");
        GetUnscaledTime = reinterpret_cast<decltype(GetUnscaledTime)>(injector::GetBranchDestination(pattern.get_first(13)).as_int());
        shUpdateInput = safetyhook::create_inline(pattern.get_first(), UpdateInput);
        // X_Character::getUseTrigger
        pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 81 EC 1C 01 00 00 56 57 8B F9 8D 77 1E");
        GetUseTrigger = pattern.get_first<std::remove_pointer_t<decltype(GetUseTrigger)>>();
        // X_Character::load
        pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 81 EC FC 00 00 00");
        static auto LoadHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            Forget(reinterpret_cast<uint8_t*>(regs.ecx) - Object);
        });
        // X_Character::constructionCode
        pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 81 EC 08 01 00 00 8B 45 08");
        static auto CreateHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            Forget(reinterpret_cast<uint8_t*>(regs.ecx));
        });

        // getObjectToRender of X_Character, X_WeaponSet and X_SkinItem. Without an object nothing is drawn.
        pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 81 EC 80 00 00 00 53 56 8B F1 8D 4E E2");
        shDrawCharacter = safetyhook::create_inline(pattern.get_first(), DrawCharacter);
        pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 40 8B 81 BB 01 00 00");
        shDrawWeapon = safetyhook::create_inline(pattern.get_first(), DrawWeapon);
        pattern = hook::pattern("55 8B EC 6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 40 56 8B F1 8B 86 B6 01 00 00");
        shDrawSkinItem = safetyhook::create_inline(pattern.get_first(), DrawSkinItem);

        Enabled = FixSettings().Bool("MAIN.ModernCamera");
        FixSettings().OnChange("MAIN.ModernCamera", []()
        {
            Enabled = FixSettings().Bool("MAIN.ModernCamera");
        });

#ifdef ASI_OVERLAY
        asi_overlay::Overlay::AddPage("Debug", "Camera", [](asi_overlay::OverlayUI& ui)
        {
            constexpr float Degrees = 180.0f / Pi;
            auto player = MaxPayne_GameMode::GetPlayerCharacter();
            const bool scene = X_Crosshair::sm_bCameraPathRunning || (player && MaxPayne_GameMode::pInstance[PlayerInput + TurnedByScript]);
            ui.Value("Controlled by", !player ? "None" : !Enabled ? "Game" : scene ? "Scene" : state.free ? "Modern Camera, free" : "Modern Camera, facing the view");
            if (!player)
                return;
            ui.Value("View", std::format("{:.2f} degrees", state.view * Degrees));
            ui.Value("Max", std::format("{:.2f} degrees", BodyYaw(player) * Degrees));
            ui.Value("Faces the view for", std::format("{:.2f} s", state.facing));
            ui.Value("Drawn", closeUp.hidden ? "No, too close" : "Yes");
            ui.Value("Turning along", std::format("{:.1f} degrees per second", state.follow * Degrees));
        });
#endif
    }
}

class FreeCameraModule
{
public:
    FreeCameraModule()
    {
        WFP::onInitEvent() += []()
        {
            FreeCamera::Init();
        };
    }
} FreeCameraModule;
