module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module ConsoleLighting;

import ComVars;

namespace ConsoleLighting
{
    // Every light's colour is multiplied with the level's Brightness, 1.0 on the console. The PC version uses the same
    // property for the display's gamma ramp, where 0.5 is neutral, so its lights ended up at half their strength.
    constexpr float ConsoleBrightness = 1.0f;
    constexpr float OriginalBrightness = 0.5f;

    float fLightBrightness = ConsoleBrightness;
    float fColorScale = 1.0f;

    SafetyHookInline shGetPointLuminosity{};

    // movss xmm, [level + offset] becomes movss xmm, [value], both are eight bytes long
    void ReadFrom(uint8_t* load, float* value)
    {
        const uint8_t reg = load[3] & 0x38;
        injector::WriteMemory<uint8_t>(load + 3, reg | 0x05, true);
        injector::WriteMemory<float*>(load + 4, value, true);
    }

    // The light on Sam that guards react to stays as it is in the PC version
    double __fastcall GetPointLuminosity(void* level, void* edx, void* point, void* actors, float radius, void* ignored, void* values)
    {
        fLightBrightness = OriginalBrightness;
        const double luminosity = shGetPointLuminosity.unsafe_fastcall<double>(level, edx, point, actors, radius, ignored, values);
        fLightBrightness = ConsoleBrightness;
        return luminosity;
    }
}

export void InitConsoleLights()
{
    using namespace ConsoleLighting;

    if (!FixSettings().Bool("GRAPHICS.ConsoleLighting"))
        return;

    auto engine = GetModuleHandle(L"Engine");
    hook::module_pattern(engine, "F3 0F 10 ? 5C 0A 00 00").count(7).for_each_result([](hook::pattern_match match)
    {
        ReadFrom(match.get<uint8_t>(), &fLightBrightness);
    });

    shGetPointLuminosity = safetyhook::create_inline(GetProcAddress(engine, "?GetPointLuminosity@ULevel@@UAEMAAVFVector@@AAV?$TArray@PAVAActor@@@@MPAVAActor@@PAV?$TArray@M@@@Z"), GetPointLuminosity);
}

export void InitConsoleColors()
{
    using namespace ConsoleLighting;

    if (!FixSettings().Bool("GRAPHICS.ConsoleLighting"))
        return;

    // The PC version colours the finished picture of some levels, most of them blue
    auto pattern = hook::module_pattern(GetModuleHandle(L"D3DDrv"), "F3 0F 10 80 14 0A 00 00 F3 0F 10 90 18 0A 00 00 F3 0F 10 98 1C 0A 00 00");
    for (int i = 0; i < 3; i++)
        ReadFrom(pattern.get_first<uint8_t>(i * 8), &fColorScale);
}
