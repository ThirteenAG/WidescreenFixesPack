module;

#include <stdafx.h>
#include <cstdint>
#include "common.h"
#include "Shared/RWGTA/RasterLockGuard.hpp"

export module Skeleton;

enum RsInputDeviceType : int
{
    rsKEYBOARD,
    rsMOUSE,
    rsPAD
};

enum RsEventStatus : int
{
    rsEVENTERROR,
    rsEVENTPROCESSED,
    rsEVENTNOTPROCESSED
};

enum RsEvent : int
{
    rsCAMERASIZE,
    rsCOMMANDLINE,
    rsFILELOAD,
    rsINITDEBUG,
    rsINPUTDEVICEATTACH,
    rsLEFTBUTTONDOWN,
    rsLEFTBUTTONUP,
    rsMOUSEMOVE,
    rsMOUSEWHEELMOVE,
    rsPLUGINATTACH,
    rsREGISTERIMAGELOADER,
    rsRIGHTBUTTONDOWN,
    rsRIGHTBUTTONUP,
    _rs_13,
    _rs_14,
    _rs_15,
    _rs_16,
    _rs_17,
    _rs_18,
    _rs_19,
    _rs_20,
    rsRWINITIALIZE,
    rsRWTERMINATE,
    rsSELECTDEVICE,
    rsINITIALIZE,
    rsTERMINATE,
    rsIDLE,
    rsFRONTENDIDLE,
    rsKEYDOWN,
    rsKEYUP,
    rsQUITAPP,
    rsPADBUTTONDOWN,
    rsPADBUTTONUP,
    rsPADANALOGUELEFT,
    rsPADANALOGUELEFTRESET,
    rsPADANALOGUERIGHT,
    rsPADANALOGUERIGHTRESET,
    rsPREINITCOMMANDLINE,
    rsACTIVATE,
};

using RsInputEventHandler = RsEventStatus(*)(RsEvent event, void* param);

struct RsInputDevice
{
    RsInputDeviceType inputDeviceType;
    bool              used;
    RsInputEventHandler inputEventHandler;
};

export struct RsGlobalType
{
    const char* appName;
    std::int32_t  width;
    std::int32_t  height;
    std::int32_t  maximumWidth;
    std::int32_t  maximumHeight;
    std::int32_t  maxFPS;
    bool          quit;
    void* ps;
    RsInputDevice keyboard;
    RsInputDevice mouse;
    RsInputDevice pad;
};

export GameRef<RsGlobalType> RsGlobal([]() -> RsGlobalType*
{
    auto pattern = hook::pattern("8B 0D ? ? ? ? 6A ? 6A ? 52");
    return *pattern.get_first<RsGlobalType*>(2);
});

export namespace CGeneral
{
    unsigned int (__cdecl* GetRandomNumber)() = nullptr;
}

export GameRef<IUnknown*> pD3D8Device;

class Skeleton
{
public:
    Skeleton()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("E8 ? ? ? ? 0F B7 C0 83 E0 ? 83 F8 ? 74");
            CGeneral::GetRandomNumber = (decltype(CGeneral::GetRandomNumber))injector::GetBranchDestination(pattern.get_first(0)).as_int();

            pattern = hook::pattern("A1 ? ? ? ? 53 ? ? 6A ? FF 74 24");
            pD3D8Device.SetAddress(*pattern.get_first<IUnknown**>(1));

            // The D3D8 driver's raster lock and unlock (see RasterLockGuard.hpp)
            static SafetyHookInline lock, unlock;
            auto& guard = RWGTA::RasterLockGuard::Get();
            pattern = hook::pattern("53 56 57 55 83 EC 60 8B 44 24 74 8B 5C 24 78 89 44 24 08 83 7B 04 00 74 0A 31 C0 83 C4 60 5D 5F 5E 5B C3 89 D8 89 1C 24 03 05");
            guard.extOffset = *pattern.get_first<int32_t*>(42);
            lock = safetyhook::create_inline(pattern.get_first(), RWGTA::RasterLockGuard::Lock);
            guard.lock = lock.original<RWGTA::RasterLockGuard::LockFn>();
            pattern = hook::pattern("53 56 57 55 83 EC 20 8B 74 24 38 83 7E 04 00 75 0F 31 C0 83 C4 20 5D 5F 5E 5B C3");
            unlock = safetyhook::create_inline(pattern.get_first(), RWGTA::RasterLockGuard::Unlock);
            guard.unlock = unlock.original<RWGTA::RasterLockGuard::UnlockFn>();
        };
    }
} Skeleton;