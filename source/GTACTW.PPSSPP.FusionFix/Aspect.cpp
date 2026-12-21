#include "Game.hpp"
#include "Shared/Console/Debug/Config.hpp"
#ifdef WFP_CONSOLE_DEBUG
#include "Debug.hpp"
#endif
#include <cmath>
#include <cstdlib>

namespace ctw
{
    namespace
    {
        SafetyMipsInline cameraBuilder;
        injector::hook_back<void(void*)> buildCamera;
        // Story scenes (application 54) keep the native angle; the FOV factor is for
        // gameplay.
        float TangentScale()
        {
            float scale = targetAspect < nativeAspect ? nativeAspect / targetAspect : 1.0f;
            if (!CutsceneApp())
#ifdef WFP_CONSOLE_DEBUG
                scale *= debug::overrideScale ? debug::overrideScale : fovFactor;
#else
                scale *= fovFactor;
#endif
            return scale;
        }
        void BuildCamera(void* object)
        {
            RefreshAspect();
            const auto camera = reinterpret_cast<uintptr_t>(object);
            // This native camera owns both the GE matrix and fixed-point frustum
            // limits. Changing its Q12 aspect lets the engine update them together.
            // The builder reads it back as a signed 16-bit value (0x088559AC: the
            // int16 cast before "(+272 * aspect) >> 12", stored to a halfword), so
            // 8:1 (32768) wrapped negative. Keep both the aspect and that product in
            // int16 range; +272 holds the last value derived from the unchanged FOV.
            int aspect = int(targetAspect * 4096.0f + 0.5f);
            if (aspect < 1024)
                aspect = 1024;
            if (aspect > 32767)
                aspect = 32767;
            const int factor = std::abs(int(at<int16_t>(camera + 272)));
            if (factor > 4096 && aspect > (32767 << 12) / factor)
                aspect = (32767 << 12) / factor;
            at<int>(camera + 88) = aspect;
            // The vertical half angle is kept as Q12 sine (+80) and cosine (+84); the
            // builder derives the projection and the frustum planes from them. Narrow
            // screens open the vertical angle so the native horizontal view stays
            // (Vert+), and gameplay views get the FOV factor. The native pair is put
            // back after the build, so the game's own zoom values stay unchanged.
            const float tangentScale = TangentScale();
            // Each camera has its own cached projection. Refresh it whenever the
            // engine builds that camera, including when the scale returns to 1.0.
            at<uint8_t>(camera + 106) = 1;
            auto& pitch = at<int16_t>(camera + 0x12C);
            const int16_t nativePitch = pitch;
            pitch = DrivingCameraPitch(camera, tangentScale);

            auto& sine = at<int>(camera + 80);
            auto& cosine = at<int>(camera + 84);
            const int nativeSine = sine, nativeCosine = cosine;
            if (tangentScale != 1.0f && nativeCosine > 0)
            {
                const float tangent = float(nativeSine) / float(nativeCosine) * tangentScale;
                const float scaledCosine = 1.0f / std::sqrt(1.0f + tangent * tangent);
                sine = int(tangent * scaledCosine * 4096.0f + 0.5f);
                cosine = int(scaledCosine * 4096.0f + 0.5f);
            }

#ifdef WFP_CONSOLE_DEBUG
            {
                debug::View view(camera);
                buildCamera.fun(object);
            }
#else
            buildCamera.fun(object);
#endif
            sine = nativeSine;
            cosine = nativeCosine;
            pitch = nativePitch;
        }
    }
    // Upper bound below 8:1 so the Q12 camera aspect fits a signed halfword.
    inline constexpr float maximumAspect = 32767.0f / 4096.0f;
    void RefreshAspect()
    {
        if (automaticAspect)
            targetAspect = console::bounded(console::portable::Aspect(), 0.5f, maximumAspect, nativeAspect);
    }
    void ReadAspectSettings()
    {
        char ratio[64]{};
        automaticAspect = true;
        if (SettingText("MAIN", "ForceAspectRatio", ratio, sizeof(ratio)))
        {
            char* end{};
            const float width = std::strtof(ratio, &end);
            if (end != ratio && std::isfinite(width) && width > 0)
            {
                float divisor = 1.0f;
                if (*end == ':')
                {
                    const char* height = end + 1;
                    divisor = std::strtof(height, &end);
                    if (end == height)
                        divisor = 0.0f;
                }
                if (!*end && std::isfinite(divisor) && divisor > 0 && std::isfinite(width / divisor))
                {
                    targetAspect = console::bounded(width / divisor, 0.5f, maximumAspect, nativeAspect);
                    automaticAspect = false;
                }
            }
        }
        RefreshAspect();
        fovFactor = console::bounded(SettingFloat("MAIN", "FOVFactor", 1.0f), 0.5f, 2.0f, 1.0f);
    }
    void InstallAspect()
    {
        ReadAspectSettings();
#ifndef NDEBUG
        logger.WriteF("Camera builder %08X words %08X %08X previous %08X", unsigned(Address<0x088559AC>()), injector::ReadMemory<uint32_t>(Address<0x088559AC>()), injector::ReadMemory<uint32_t>(Address<0x088559AC>() + 4), injector::ReadMemory<uint32_t>(Address<0x088559AC>() - 4));
#endif
        cameraBuilder = safetymips::create_inline(Address<0x088559AC>(), BuildCamera);
        buildCamera.fun = cameraBuilder.original<void (*)(void*)>();
    }
}
