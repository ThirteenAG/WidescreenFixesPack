module;

#include <stdafx.h>
#include "common.h"
#include "FixSettings.hpp"

export module Misc;

import Skeleton;
import Frontend;
import Camera;
import Entity;
import Vehicle;
import Timer;
import Draw;

namespace
{
    struct CameraShakeOptions
    {
        bool enabled;
        float minSpeed, intensity;
    };

    CameraShakeOptions cameraShake{};
    bool speedFOV = false;
}

#ifdef ASI_OVERLAY
extern "C" void UpdateDebugCamera(CMatrix& matrix);
#endif

injector::hook_back<void(__fastcall*)(CCamera*, void*)> hbCalculateDerivedValues;
void __fastcall CalculateDerivedValues(CCamera* camera, void* edx)
{
    if (cameraShake.enabled)
        CCamera::UpdatePlayerVehicleSpeedBlur(camera, cameraShake.minSpeed, cameraShake.intensity);
#ifdef ASI_OVERLAY
    UpdateDebugCamera(camera->GetMatrix());
#endif
    return hbCalculateDerivedValues.fun(camera, edx);
}

static void InstallVCSCamShake()
{
    // Convert km/h and percent into the camera's native units.
    cameraShake = { ReadFixSetting("MISC.VCSCamShake", 0) != 0, ReadFixSetting("MISC.VCSCamShakeMinSpeed", 117) / 180.0f,
        ReadFixSetting("MISC.VCSCamShakeIntensity", 100) / 100.0f };
    static bool installed = false;
#ifndef ASI_OVERLAY
    if (!cameraShake.enabled)
        return;
#endif
    if (installed)
        return;
    installed = true;
    auto pattern = hook::pattern("E8 ? ? ? ? FF B4 24 ? ? ? ? E8 ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? D9 58 30");
    hbCalculateDerivedValues.fun = injector::MakeCALL(pattern.get_first(), CalculateDerivedValues, true).get();
}

static void InstallCarSpeedDependantFOV()
{
    speedFOV = ReadFixSetting("MISC.CarSpeedDependantFOV", 1) != 0;
    static bool installed = false;
    if (installed || !speedFOV)
        return;
    installed = true;
    auto pattern = hook::pattern("C7 83 ? ? ? ? ? ? ? ? 80 7B");
    injector::MakeNOP(pattern.get_first(), 10, true);
    static auto Process_Cam_On_A_String_Hook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        constexpr auto DefaultFOV = 70.0f;
        auto cam = (CCam*)regs.ebx;

        // Off: the game's fixed field of view (the instruction this replaces)
        if (!speedFOV || cam->ResetStatics)
        {
            cam->FOV = DefaultFOV;
        }
        else if (cam->CamTargetEntity)
        {
            CVehicle* car = (CVehicle*)cam->CamTargetEntity;

            float forwardSpeed = DotProduct(car->GetForward(), car->m_vecMoveSpeed);

            if (forwardSpeed > 0.4f)
                cam->FOV += (forwardSpeed - 0.4f) * CTimer::ms_fTimeStep;

            if (cam->FOV > DefaultFOV)
                cam->FOV = pow(0.98f, CTimer::ms_fTimeStep) * (cam->FOV - DefaultFOV) + DefaultFOV;

            if (cam->FOV > DefaultFOV + 30.0f)
                cam->FOV = DefaultFOV + 30.0f;
        }
    });
}

class Misc
{
public:
    Misc()
    {
        WFP::onGameInitEvent() += []()
        {
            // Text Outline applies after a restart; the camera settings while the game runs
            ReplaceTextShadowWithOutline = FixSettings().Int("MISC.ReplaceTextShadowWithOutline");

            auto pattern = hook::pattern("83 D8 ? ? ? 89 44 24 ? 50 ? ? ? ? ? ? ? E9");
            static auto SubtitlesHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                CFont::Details->dropColor = { 0, 0, 0, 0xFF };
                CFont::Details->dropShadowPosition = 2;
            });

            if (ReplaceTextShadowWithOutline)
            {
                auto pattern = hook::pattern("6A 32 6A 64 6A 64 6A 64 E8");
                injector::WriteMemory<uint8_t>(pattern.count(1).get(0).get<uint32_t>(1), 0x00, true); // cursor shadow alpha 0x4A35A2

                pattern = hook::pattern("E8 ? ? ? ? 8B 85 08 01 00 00 83 C4 0C 3D FF 00 00 00");
                injector::MakeNOP(pattern.count(1).get(0).get<uint32_t>(0), 5, true); //menu title shadows 0x49E30E

                // radio shadow 0x5FA1A5
                pattern = hook::pattern("68 ? ? ? ? 6A ? 6A ? 6A ? E8 ? ? ? ? 8D 44 24 ? 50 E8 ? ? ? ? ? ? ? ? ? ? 59 53");
                injector::WriteMemory(pattern.get_first(1), 0x00000000, true);
                static auto RadioHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    CFont::Details->dropColor = { 0, 0, 0, 0xFF };
                    CFont::Details->dropShadowPosition = 2;
                });
            }

            // CPopulation::PlaceGangMembersInCircle: the first member is the leader the others must see. Without ground
            // under him he isn't created, and the next one was checked against a position that was never set, which
            // crashed the game. The first member created leads now: cmp index, 0 -> test created, created (ebp)
            constexpr std::array<uint8_t, 5> NoneCreated = { 0x85, 0xED, 0x0F, 0x1F, 0x00 };
            pattern = hook::pattern("83 7C 24 14 00 DD DA D9 03");
            injector::WriteMemory(pattern.get_first(), NoneCreated, true);
            pattern = hook::pattern("83 7C 24 14 00 75 04 B1 01 EB 22");
            injector::WriteMemory(pattern.get_first(), NoneCreated, true);
            pattern = hook::pattern("83 7C 24 14 00 D9 EE 75 04 B2 01");
            injector::WriteMemory(pattern.get_first(), NoneCreated, true);

            // The camera settings' hooks are installed the first time they're turned on
            InstallCarSpeedDependantFOV();
            OnSettingChange("MISC.CarSpeedDependantFOV", []() { InstallCarSpeedDependantFOV(); });
            InstallVCSCamShake();
            for (const auto id : { "MISC.VCSCamShake", "MISC.VCSCamShakeMinSpeed", "MISC.VCSCamShakeIntensity" })
                OnSettingChange(id, InstallVCSCamShake);
        };
    }
} Misc;