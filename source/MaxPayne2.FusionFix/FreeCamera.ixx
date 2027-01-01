module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "DeveloperOverlay.hpp"
#include "Shared/MaxPayne/ModernCamera.hpp"
#include "Shared/MaxPayne/SettingsMenu.hpp"
#ifdef ASI_OVERLAY
#include "overlay/Overlay.hpp"
#endif

export module FreeCamera;

import ComVars;
import x_inputmfc;

// The camera follows three points of the player's character: where it starts from, and the line he aims along. They are
// turned around him after he updated, so the camera, its distance, its walls, rooms and the crosshair work as before.
namespace FreeCamera
{
    using namespace MaxPayneCamera;
    using namespace MaxPayne_ConfiguredInput;

    // X_Character
    constexpr ptrdiff_t Object = 0x30, Points = 0x358, CharacterInput = 0x2D8;
    constexpr ptrdiff_t WeaponArsenal = 0x2DC, SkinItems = 0x2E0;
    constexpr size_t PointCount = 4;
    // X_WeaponArsenal, one set for each hand
    constexpr ptrdiff_t WeaponSets = 8, WeaponSetSize = 508, WeaponSetCount = 2;
    // P_Camera
    constexpr size_t GetCameraPosition = 8;
    // X_CharacterInput
    constexpr ptrdiff_t InputReader = 0x26B;
    // MP_PlayerInputReader
    constexpr ptrdiff_t InputTurn = 0x25, InputAim = 0x29, InputAir = 0x2D, LooksAtCharacter = 0x39;
    constexpr size_t ReadForward = 1, ReadBackward = 2, ReadLeft = 3, ReadRight = 4, ReadAimUpDown = 23, ReadAimLeftRight = 24, UpdateReader = 39;

    SafetyHookInline shBeforePhysics, shAfterPhysics, shUpdateReader, shDrawCharacter, shDrawWeapon, shDrawSkinItem;
    float(__fastcall* GetUnscaledTime)(void* time, void* edx) = nullptr;
    float*(__fastcall* GetTransform)(void* object, void* edx) = nullptr;
    bool(__fastcall* IsInCinematicMode)(void* character, void* edx) = nullptr;
    using Property = bool(__fastcall*)(void* properties, void* edx);
    Property IsShootDodging = nullptr, IsPrimaryAiming = nullptr, IsSecondaryAiming = nullptr, IsAirborne = nullptr, IsDying = nullptr, CanUse = nullptr;
    void** playerReaderTable = nullptr;

    std::atomic<bool> Enabled{ false };
    bool wasEnabled = false;
    // The camera moves the view in this frame
    bool active = false;
    State state;
    uint8_t* character = nullptr;
    float pendingTurn = 0.0f, pendingAim = 0.0f;
    std::array<float, PointCount * 3> points;
    bool pointsTurned = false;
    CloseUp closeUp;

    template<typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    float BodyYaw(uint8_t* self)
    {
        auto transform = GetTransform(self + Object, nullptr);
        return std::atan2(transform[6], transform[8]);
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
        auto center = GetTransform(self + Object, nullptr) + 9;
        const float sine = std::sin(angle), cosine = std::cos(angle);
        for (size_t i = 0; i < points.size(); i += 3)
        {
            const float x = values[i] - center[0], z = values[i + 2] - center[2];
            values[i] = center[0] + x * cosine + z * sine;
            values[i + 2] = center[2] + z * cosine - x * sine;
        }
    }

    // The camera of the picture drawn now: in a mirror he is always seen
    bool IsTooClose(void* camera)
    {
        if (!camera || IsDying(character + X_Character::CHARACTER_PROPERTIES, nullptr))
            return false;
        auto table = *reinterpret_cast<const float*(__fastcall***)(void*, void*)>(camera);
        return closeUp.Update(table[GetCameraPosition](camera, nullptr), &Field<float>(character, Points), state.view - state.body);
    }

    bool IsSteering()
    {
        return active && wasEnabled && character == MP_GameMode::GetPlayerCharacter();
    }

    void* __fastcall DrawCharacter(uint8_t* self, void* edx, bool first, void* camera)
    {
        if (IsSteering() && self == character + Object && IsTooClose(camera))
            return nullptr;
        return shDrawCharacter.unsafe_fastcall<void*>(self, edx, first, camera);
    }

    void* __fastcall DrawWeapon(uint8_t* self, void* edx, bool first, void* camera)
    {
        if (IsSteering())
        {
            // A character can be without weapons or items
            auto arsenal = Field<uint8_t*>(character, WeaponArsenal);
            auto weapons = arsenal ? Field<uint8_t*>(arsenal, WeaponSets) : nullptr;
            if (weapons && self >= weapons && self < weapons + WeaponSetSize * WeaponSetCount && IsTooClose(camera))
                return nullptr;
        }
        return shDrawWeapon.unsafe_fastcall<void*>(self, edx, first, camera);
    }

    void* __fastcall DrawSkinItem(uint8_t* self, void* edx, bool first, void* camera)
    {
        if (IsSteering())
        {
            if (auto items = Field<uint8_t*>(character, SkinItems))
            {
                auto begin = Field<uint8_t**>(items, 4), end = Field<uint8_t**>(items, 8);
                if (std::find(begin, end, self) != end && IsTooClose(camera))
                    return nullptr;
            }
        }
        return shDrawSkinItem.unsafe_fastcall<void*>(self, edx, first, camera);
    }

    template<typename T>
    T Read(uint8_t* reader, size_t control)
    {
        auto table = *reinterpret_cast<T(__fastcall***)(void*, void*)>(reader);
        return table[control](reader, nullptr);
    }

    // Nothing but the player's controls moves him: no scene, and he doesn't look at a character a script gave him
    uint8_t* GetPlayerReader(uint8_t* self)
    {
        auto input = Field<uint8_t*>(self, CharacterInput);
        auto reader = input ? Field<uint8_t*>(input, InputReader) : nullptr;
        if (!reader || *reinterpret_cast<void***>(reader) != playerReaderTable || reader[LooksAtCharacter])
            return nullptr;
        return X_Crosshair::sm_bCameraPathRunning || IsInCinematicMode(self, nullptr) ? nullptr : reader;
    }

    bool HasToFace(uint8_t* self)
    {
        for (auto control : { SHOOT, ATTACK, BULLETTIME, DODGEMODIFIER, DODGELEFT, DODGERIGHT, DODGEFORWARD, DODGEBACKWARD, SNIPERZOOM })
        {
            if (IsControlHeld(control))
                return true;
        }
        auto properties = self + X_Character::CHARACTER_PROPERTIES;
        for (auto property : { IsShootDodging, IsPrimaryAiming, IsSecondaryAiming })
        {
            if (property(properties, nullptr))
                return true;
        }
        // He uses what he stands in front of; when that is nothing, what is in the view
        return MP_GameMode::IsSniperZooming() || (IsControlHeld(USE) && !CanUse(properties, nullptr));
    }

    // The game creates him or restores him from a save: the view starts behind him again
    void Forget(uint8_t* self)
    {
        if (self != character)
            return;
        character = nullptr;
        active = pointsTurned = closeUp.hidden = false;
        pendingTurn = pendingAim = 0.0f;
    }

    void __fastcall BeforePhysics(uint8_t* self, void* edx, void* time)
    {
        const bool enabled = Enabled.load(std::memory_order_relaxed);
        if ((!enabled && !wasEnabled) || self != MP_GameMode::GetPlayerCharacter())
            return shBeforePhysics.unsafe_fastcall(self, edx, time);

        RestorePoints(self);
        const float bodyYaw = BodyYaw(self);
        if (self != character || !wasEnabled)
            state.Reset(bodyYaw);
        character = self;
        wasEnabled = enabled;
        auto reader = GetPlayerReader(self);
        active = reader != nullptr;
        const float unscaled = GetUnscaledTime(time, nullptr);
        pendingTurn = pendingAim = 0.0f;
        if (active && unscaled > 0.0f)
        {
            auto properties = self + X_Character::CHARACTER_PROPERTIES;
            input = { .sampling = true, .time = unscaled };
            Frame frame{ .time = unscaled };
            frame.yaw = Read<float>(reader, ReadAimLeftRight);
            pendingAim = Read<float>(reader, ReadAimUpDown);
            const bool stillView = frame.yaw == 0.0f && !input.mouseMoved;
            frame.right = float(Read<bool>(reader, ReadRight)) - float(Read<bool>(reader, ReadLeft));
            frame.ahead = float(Read<bool>(reader, ReadForward)) - float(Read<bool>(reader, ReadBackward));
            if (frame.right == 0.0f && frame.ahead == 0.0f)
                SampleStick(frame.right, frame.ahead);
            frame.stick = stillView && input.stickSteers;
            frame.face = !enabled || HasToFace(self);
            frame.airborne = IsAirborne(properties, nullptr);
            frame.helpless = IsDying(properties, nullptr);
            input.sampling = false;
            pendingTurn = state.Update(frame, bodyYaw);
        }
        input.steering = active && state.free;
        shBeforePhysics.unsafe_fastcall(self, edx, time);
        input.steering = false;
    }

    // The game updates him in steps of up to 0.11 seconds and reads the controls in each one
    void __fastcall UpdateInput(uint8_t* self, void* edx, void* time)
    {
        shUpdateReader.unsafe_fastcall(self, edx, time);
        if (!Enabled.load(std::memory_order_relaxed) || !active || !character || GetPlayerReader(character) != self)
            return;
        Field<float>(self, InputTurn) = std::exchange(pendingTurn, 0.0f);
        Field<float>(self, InputAim) = std::exchange(pendingAim, 0.0f);
        if (state.free && IsAirborne(character + X_Character::CHARACTER_PROPERTIES, nullptr))
        {
            Field<float>(self, InputAir) = -input.left;
            Field<float>(self, InputAir + 8) = input.forward;
        }
    }

    void __fastcall AfterPhysics(uint8_t* self, void* edx, void* time)
    {
        shAfterPhysics.unsafe_fastcall(self, edx, time);
        if (!wasEnabled || self != character || self != MP_GameMode::GetPlayerCharacter())
            return;
        if (active)
            TurnPoints(self, state.Finish(BodyYaw(self)));
        else
            state.Reset(BodyYaw(self));
    }

    void Init()
    {
        auto objects = GetModuleHandleW(L"X_GameObjectsMFC");
        auto level = GetModuleHandleW(L"X_LevelRuntimeMFC");
        auto properties = [&](const char* name)
        {
            return reinterpret_cast<Property>(GetProcAddress(objects, name));
        };
        IsShootDodging = properties("?isShootDodging@X_CharacterProperties@@QBE_NXZ");
        IsPrimaryAiming = properties("?isPrimaryAiming@X_CharacterProperties@@QBE_NXZ");
        IsSecondaryAiming = properties("?isSecondaryAiming@X_CharacterProperties@@QBE_NXZ");
        IsAirborne = properties("?isAirborne@X_CharacterProperties@@QBE_NXZ");
        IsDying = properties("?isDying@X_CharacterProperties@@QBE_NXZ");
        CanUse = properties("?getCanUse@X_CharacterProperties@@QBE_NXZ");
        IsInCinematicMode = properties("?isInCinematicMode@X_Character@@QBE_NXZ");
        GetTransform = reinterpret_cast<decltype(GetTransform)>(GetProcAddress(level, "?getTransform@X_LevelRuntimeObjectBase@@QBEABV?$M_Matrix4x3Template@M@@XZ"));
        GetUnscaledTime = reinterpret_cast<decltype(GetUnscaledTime)>(GetProcAddress(GetModuleHandleW(L"X_HelpersMFC"), "?getRelativeTimeUnscaled@X_TimeUpdate@@QBEMXZ"));

        playerReaderTable = reinterpret_cast<void**>(MaxPayneMenu::FindVTable(GetModuleHandleW(nullptr), ".?AVMP_PlayerInputReader@@"));
        shUpdateReader = safetyhook::create_inline(playerReaderTable[UpdateReader], UpdateInput);
        shBeforePhysics = safetyhook::create_inline(GetProcAddress(objects, "?updatePrePhysics@X_Character@@QAEXABVX_TimeUpdate@@@Z"), BeforePhysics);
        shAfterPhysics = safetyhook::create_inline(GetProcAddress(objects, "?updatePostPhysics@X_Character@@QAEXABVX_TimeUpdate@@@Z"), AfterPhysics);
        // X_Character::load
        auto pattern = hook::module_pattern(objects, "6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 81 EC 70 01 00 00");
        static auto LoadHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            Forget(reinterpret_cast<uint8_t*>(regs.ecx) - Object);
        });
        // Every constructor of X_Character
        pattern = hook::module_pattern(objects, "53 33 DB 56 8B F1 88 9E 08 01 00 00 89 9E 90 01 00 00");
        static auto CreateHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            Forget(reinterpret_cast<uint8_t*>(regs.ecx));
        });

        // A dodge can start before he turned to the view: its direction is meant from the view
        pattern = hook::module_pattern(objects, "C7 07 1F 00 00 00 E8 ? ? ? ? 8B C8 E8");
        static auto DodgeHook = safetyhook::create_mid(pattern.get_first(13), [](SafetyHookContext& regs)
        {
            if (!IsSteering() || reinterpret_cast<uint8_t*>(regs.ecx) != character + X_Character::CHARACTER_PROPERTIES)
                return;
            auto& direction = *reinterpret_cast<float*>(regs.esp);
            direction = std::fmod(direction - Wrap(state.view - BodyYaw(character)) + 4.0f * Pi, 2.0f * Pi);
        });

        // getObjectToRender of X_Character, X_WeaponSet and X_SkinItem. Without an object nothing is drawn.
        pattern = hook::module_pattern(objects, "51 57 8B F9 8A 87 2D 01 00 00 84 C0 74 ? 33 C0");
        shDrawCharacter = safetyhook::create_inline(pattern.get_first(), DrawCharacter);
        pattern = hook::module_pattern(objects, "83 EC 30 56 8B F1 8B 86 2C 01 00 00 85 C0 0F 84");
        shDrawWeapon = safetyhook::create_inline(pattern.get_first(), DrawWeapon);
        pattern = hook::module_pattern(objects, "83 EC 30 57 8B F9 8B 87 1C 01 00 00 85 C0 0F 84");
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
            auto player = MP_GameMode::GetPlayerCharacter();
            ui.Value("Controlled by", !player ? "None" : !Enabled ? "Game" : !active ? "Scene" : state.free ? "Modern Camera, free" : "Modern Camera, facing the view");
            if (!player)
                return;
            ui.Value("View", std::format("{:.2f} degrees", state.view * Degrees));
            ui.Value("Character", std::format("{:.2f} degrees", BodyYaw(player) * Degrees));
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
