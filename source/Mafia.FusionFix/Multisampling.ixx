module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <minidx8/d3d8.h>

export module Multisampling;

import ComVars;

// Multisampling of the back buffer. The engine draws everything straight into the back buffer: the scene, the car
// mirrors, the HUD, the menus and the movies. It never reads it back, so the samples only have to be requested when the
// device is created or reset.
export namespace Multisampling
{
    IDirect3D8* Direct3D = nullptr;
    UINT Adapter = 0;
    D3DDEVTYPE DeviceType = D3DDEVTYPE_HAL;
    // What the engine asked for: Setup has its own antialiasing option
    uint32_t EngineSamples = 0, EngineSwapEffect = 0;
    int Applied = 0;

    int Requested()
    {
        static auto& setting = FixSettings().Int("GRAPHICS.MSAA");
        return setting;
    }

    // The setting changed since the device was created or reset
    bool Changed()
    {
        return Requested() != Applied;
    }

    bool Active()
    {
        return EnginePresentParameters->multisample > 1;
    }

    // Puts the highest number of samples up to the setting that the graphics card supports into the parameters
    void Apply(MafiaWindow::PresentParameters& parameters)
    {
        Applied = Requested();
        parameters.multisample = EngineSamples;
        parameters.swapEffect = EngineSwapEffect;
        for (int samples = Applied; samples > 1; samples /= 2)
        {
            const auto type = D3DMULTISAMPLE_TYPE(samples);
            if (FAILED(Direct3D->CheckDeviceMultiSampleType(Adapter, DeviceType, D3DFORMAT(parameters.format), parameters.windowed, type)) ||
                FAILED(Direct3D->CheckDeviceMultiSampleType(Adapter, DeviceType, D3DFORMAT(parameters.depthFormat), parameters.windowed, type)))
                continue;
            parameters.multisample = samples;
            // The only swap effect a multisampled back buffer can have
            parameters.swapEffect = D3DSWAPEFFECT_DISCARD;
            return;
        }
    }

    // The arguments of the engine's IDirect3D8::CreateDevice call
    void Create(void* direct3D, UINT adapter, uint32_t deviceType, MafiaWindow::PresentParameters& parameters)
    {
        Direct3D = static_cast<IDirect3D8*>(direct3D);
        Adapter = adapter;
        DeviceType = D3DDEVTYPE(deviceType);
        EngineSamples = parameters.multisample;
        EngineSwapEffect = parameters.swapEffect;
        Apply(parameters);
    }
}
