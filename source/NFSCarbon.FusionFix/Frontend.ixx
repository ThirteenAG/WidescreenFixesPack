module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>

export module Frontend;

import ComVars;
import Resolution;
import Input;

// The front end is made for 4:3 and wider. On narrower screens it's scaled down to fit the width.
namespace FrontEndFit
{
    float fScale = 1.0f;
}

// Movies
namespace
{
    struct MovieQuad
    {
        float x0, y0, x1, y1, z;
        float u0, v0, u1, v1;
    };


    // The 2:1 movies hold a 16:9 picture in their 4:3 frame; the EA logos and the EA Sports adverts fill theirs
    bool HasWidePicture(const char* name, int frameWidth, int frameHeight)
    {
        if (!name || frameWidth != frameHeight * 2)
            return false;
        for (auto filled : { "ea_bumper", "eahd_bumper", "madden", "nbalive", "nhl", "tiger" })
        {
            if (_strnicmp(name, filled, strlen(filled)) == 0)
                return false;
        }
        return true;
    }

    bool OriginalMovieSize(int frameWidth, int frameHeight)
    {
        return frameWidth == 1024 && frameHeight == 512;
    }

    bool pictureInBars{};

    // Sample the outer eighths while the decoded frame is still locked.
    void SampleMovie(const uint32_t* pixels, int width, int height)
    {
        static const auto& movieMode = FixSettings().Int("MAIN.FMVWidescreenMode");
        if (pictureInBars || movieMode == 0 || !pixels || width <= 0 || height < 16 ||
            (width >= height * 1.6f && !OriginalMovieSize(width, height)))
            return;

        for (int row = 0; row < 6; ++row)
        {
            int inset = height * (1 + 2 * (row / 2)) / 48;
            int y = row % 2 ? height - 1 - inset : inset;
            for (int col = 0; col < 8; ++col)
            {
                int x = width * (2 * col + 1) / 16;
                auto pixel = pixels[y * width + x];
                if ((pixel & 0xFF) > 24 || ((pixel >> 8) & 0xFF) > 24 || ((pixel >> 16) & 0xFF) > 24)
                {
                    pictureInBars = true;
                    return;
                }
            }
        }
    }

    void FitMovie(uintptr_t renderObject, MovieQuad& quad, int frameWidth, int frameHeight, const char* name)
    {
        // Object transform in canvas units, copied to the render object by the game
        auto matrix = reinterpret_cast<const float*>(renderObject + 0x30);
        float objectWidth = std::fabs(matrix[0]);
        float objectHeight = std::fabs(matrix[5]);
        if (objectWidth < 1.0f || objectHeight < 1.0f)
            return;

        // The texture info has no size before the first frame of a movie; the game's movies are 1024x512
        if (frameWidth <= 0 || frameHeight <= 0 || frameWidth > 8192 || frameHeight > 8192)
        {
            frameWidth = 1024;
            frameHeight = 512;
        }

        float aspect = GetAspectRatio();
        float canvasWidth = std::max(480.0f * aspect, 640.0f);

        // Small movie objects keep their menu layout.
        bool fullScreen = objectWidth >= 600.0f && objectHeight >= 400.0f;
        if (!fullScreen)
            return;

        bool original = OriginalMovieSize(frameWidth, frameHeight);
        bool anamorphic = original || frameWidth < frameHeight * 1.6f;
        float contentAspect = anamorphic ? 4.0f / 3.0f : float(frameWidth) / float(frameHeight);

        // Original keeps the whole movie in the game's centred 4:3 area at the height of the movie object, which leaves
        // the game's room for subtitles. Fill uses the whole screen.
        static const auto& movieMode = FixSettings().Int("MAIN.FMVWidescreenMode");
        float boxWidth = canvasWidth;
        float boxHeight = canvasWidth / aspect;
        if (movieMode == 0)
        {
            boxHeight = std::min(boxHeight, objectHeight);
            boxWidth = std::min(boxWidth, boxHeight * 4.0f / 3.0f);
        }

        // Fill: a 16:9 picture between the black bars of a 4:3 movie is zoomed past the bars, as far as the screen
        // is wider than 4:3. Movies whose picture fills the frame are shown whole.
        float crop = 0.0f;
        if (movieMode != 0 && anamorphic && !pictureInBars && (!original || HasWidePicture(name, frameWidth, frameHeight)))
        {
            float visibleAspect = std::clamp(boxWidth / boxHeight, 4.0f / 3.0f, 16.0f / 9.0f);
            crop = 0.5f * (1.0f - (4.0f / 3.0f) / visibleAspect);
            contentAspect = visibleAspect;
        }

        // The movie at its own aspect, black bars around it
        float width = boxWidth;
        float height = boxWidth / contentAspect;
        if (height > boxHeight)
        {
            height = boxHeight;
            width = boxHeight * contentAspect;
        }

        float halfX = 0.5f * width / objectWidth;
        float halfY = 0.5f * height / objectHeight;
        quad.x0 = -halfX;
        quad.y0 = -halfY;
        quad.x1 = halfX;
        quad.y1 = halfY;

        // Texture coordinates may be flipped vertically
        float v = quad.v1 - quad.v0;
        quad.v0 += v * crop;
        quad.v1 -= v * crop;

        // Black bars around a full screen movie; this is only drawn while one plays
        if (auto device = Direct3DDevice.get())
            device->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    }
}

namespace FE
{
    namespace Object
    {
        void  (__cdecl* SetCenter)(void* FEObject, float X, float Y) = nullptr;
        void  (__cdecl* GetCenter)(void* FEObject, float* X, float* Y) = nullptr;
        void* (__cdecl* FindObject)(const char* pkg_name, int obj_hash) = nullptr;
    }
}

namespace cFEng
{
    std::optional<float> fHudAspectRatioConstraint;
    float fWidescreenHudOffset = 120.0f;

    std::unordered_map<void*, std::pair<float, float>> originalCenterCache;

    void** mInstance = nullptr;

    static void* s_currentLeftGroup = nullptr;
    static void* s_currentRightGroup = nullptr;

    injector::hook_back<void(__fastcall*)(void*, void*, int, char const*, int)> hbQueuePackageMessage;
    void __fastcall QueuePackageMessage(void* instance, void* edx, int MessageHash, char const* packageName, int a4)
    {
        hbQueuePackageMessage.fun(instance, edx, MessageHash, packageName, a4);

        void* leftGroup = FE::Object::FindObject(packageName, 0x1603009E);
        void* rightGroup = FE::Object::FindObject(packageName, 0x5D0101F1);

        if (leftGroup && leftGroup != s_currentLeftGroup)
        {
            originalCenterCache.erase(s_currentLeftGroup);
            s_currentLeftGroup = leftGroup;
        }

        if (rightGroup && rightGroup != s_currentRightGroup)
        {
            originalCenterCache.erase(s_currentRightGroup);
            s_currentRightGroup = rightGroup;
        }

        if (leftGroup)
        {
            auto it = originalCenterCache.find(leftGroup);
            if (it == originalCenterCache.end())
            {
                float x = 0.0f, y = 0.0f;
                FE::Object::GetCenter(leftGroup, &x, &y);
                originalCenterCache[leftGroup] = { x, y };
                it = originalCenterCache.find(leftGroup);
            }

            const auto& [origX, origY] = it->second;
            FE::Object::SetCenter(leftGroup, origX - fWidescreenHudOffset, origY);
        }

        if (rightGroup)
        {
            auto it = originalCenterCache.find(rightGroup);
            if (it == originalCenterCache.end())
            {
                float x = 0.0f, y = 0.0f;
                FE::Object::GetCenter(rightGroup, &x, &y);
                originalCenterCache[rightGroup] = { x, y };
                it = originalCenterCache.find(rightGroup);
            }

            const auto& [origX, origY] = it->second;
            FE::Object::SetCenter(rightGroup, origX + fWidescreenHudOffset, origY);
        }
    }
}

namespace FEngHud
{
    bool bUpdateFEngHud = false;
    std::atomic<bool> layoutChanged{ false };

    struct MinimapOriginal
    {
        float originalX;
    };

    static std::unordered_map<void*, MinimapOriginal> originalMinimapCache;
    static void* s_lastMinimapPtr = nullptr;

    SafetyHookInline shSetWideScreenMode = {};
    void __fastcall SetWideScreenMode(void* _this, void* edx)
    {
        // A new HUD starts in the 4:3 state, with its minimap at the package's position; the game shifts it on its
        // first update. Every HUD (each race and free roam has its own) is seen here before that, so its own
        // unshifted position is known when the HUD constraint changes while it's shown
        {
            uint8_t* pThis = reinterpret_cast<uint8_t*>(_this);
            void* minimap = reinterpret_cast<void*>(*reinterpret_cast<uint32_t*>(pThis + 820));
            if (minimap && !*(pThis + 833))
            {
                if (minimap != s_lastMinimapPtr)
                {
                    originalMinimapCache.clear();
                    s_lastMinimapPtr = minimap;
                }
                originalMinimapCache[minimap].originalX = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(minimap) + 180);
            }
        }

        if (bUpdateFEngHud)
        {
            uint8_t* pThis = reinterpret_cast<uint8_t*>(_this);

            uint8_t* pCachedState = pThis + 833;

            bool isWidescreen = *pCachedState;

            constexpr int kEnableHash = 0x62ED04EC;
            constexpr int kDisableHash = 0x53EC068C;

            int messageHash = isWidescreen ? kEnableHash : kDisableHash;
            cFEng::QueuePackageMessage(*cFEng::mInstance, 0, messageHash, *reinterpret_cast<char**>(pThis + 44), 0);

            void* minimap = reinterpret_cast<void*>(*reinterpret_cast<uint32_t*>(pThis + 820));
            if (!minimap)
            {
                bUpdateFEngHud = false;
                return shSetWideScreenMode.unsafe_fastcall(_this, edx);
            }

            if (minimap != s_lastMinimapPtr)
            {
                originalMinimapCache.clear();
                s_lastMinimapPtr = minimap;
            }

            auto it = originalMinimapCache.find(minimap);
            if (it == originalMinimapCache.end())
            {
                MinimapOriginal orig;
                orig.originalX = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(minimap) + 180);
                originalMinimapCache.emplace(minimap, orig);
                it = originalMinimapCache.find(minimap);
            }

            const float origX = it->second.originalX;
            const float offset = isWidescreen ? -cFEng::fWidescreenHudOffset : 0.0f;
            const float newX = origX + offset;

            *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(minimap) + 180) = newX;

            {
                uint32_t child144 = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(minimap) + 144);
                if (child144)
                {
                    uintptr_t dataPtr = *reinterpret_cast<uintptr_t*>(child144 + 44);
                    *reinterpret_cast<float*>(dataPtr + 28) = newX;
                }
            }

            {
                uint32_t child140 = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(minimap) + 140);
                if (child140)
                {
                    uintptr_t dataPtr = *reinterpret_cast<uintptr_t*>(child140 + 44);
                    *reinterpret_cast<uint32_t*>(dataPtr + 28) = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(minimap) + 180);
                }
            }
            bUpdateFEngHud = false;
        }

        return shSetWideScreenMode.unsafe_fastcall(_this, edx);
    }
}

class Frontend
{
public:
    Frontend()
    {
        WFP::onInitEvent() += []()
        {
            cFEng::fHudAspectRatioConstraint = ParseWidescreenHudOffset(FixSettings().String("MAIN.HudAspectRatioConstraint"));

            // Some sort buttons lack the transition back to white after their pressed animation.
            {
                auto scriptLoaded = hook::pattern("81 7B 30 B3 44 17 00 75 06 8B 47 0C 89 58 54");
                static auto SortButtonScript = safetyhook::create_mid(scriptLoaded.get_first(), [](SafetyHookContext& regs)
                {
                    constexpr uint32_t SortLeft = 0xC51DE7DB, SortRight = 0x017C879B;
                    auto script = reinterpret_cast<uint8_t*>(regs.ebx);
                    if (*reinterpret_cast<uint32_t*>(script + 0x30) != bStringHash("PRESSED"))
                        return;

                    auto object = *reinterpret_cast<FEObject**>(regs.edi + 0x0C);
                    auto& nextScript = *reinterpret_cast<uint32_t*>(script + 0x18);
                    if (object->Type == FE_Image && (object->NameHash == SortLeft || object->NameHash == SortRight) && !nextScript)
                        nextScript = bStringHash("OFF");
                });
            }

            //HUD
            {
                static ProtectedGameRef<float> fHudScaleX;
                fHudScaleX.SetAddress(*hook::pattern("D8 0D ? ? ? ? D8 25 ? ? ? ? D9 5C 24 20 D9 46 04 D8 0D ? ? ? ? D8 25 ? ? ? ? D9 E0").count(1).get(0).get<float*>(2));

                static ProtectedGameRef<float> fWorldMapHudPosX;
                fWorldMapHudPosX.SetAddress(*hook::pattern("D8 05 ? ? ? ? 89 44 24 18 D9 44 24 18").count(1).get(0).get<float*>(2));

                static ProtectedGameRef<float> fFEHudPosX;
                fFEHudPosX.SetAddress(*hook::pattern("D8 25 ? ? ? ? 8D 46 34 50 D9 5C 24 20").count(1).get(0).get<float*>(2));

                static ProtectedGameRef<float> fRenderRaceRouteHudPosX;
                fRenderRaceRouteHudPosX.SetAddress(*hook::pattern("D8 05 ? ? ? ? D9 5C 24 7C D9 86 B8 00 00 00 D8 05 ? ? ? ? D9 9C 24 80 00 00 00").count(1).get(0).get<float*>(2));

                static ProtectedGameRef<float> fPiPUCAPPosition;
                fPiPUCAPPosition.SetAddress(hook::pattern("68 ? ? ? ? 52 E8 ? ? ? ? A1 ? ? ? ? ? ? 83 C4").count(1).get(0).get<float>(1));

                static std::vector<ProtectedGameRef<float>> hudPosXRefs;

                for (size_t i = 0; i < 4; i++)
                {
                    float* ptr = hook::pattern("C7 ? ? ? ? 00 00 00 00 A0 43 C7 ? ? ? ? 00 00 00 00 70 43").count(4).get(i).get<float>(7);

                    ProtectedGameRef<float> fTemp;
                    fTemp.SetAddress(ptr);
                    hudPosXRefs.push_back(std::move(fTemp));
                }

                for (size_t i = 0; i < 2; i++)
                {
                    float* ptr = hook::pattern("C7 ? ? ? 00 00 A0 43 C7 ? ? ? 00 00 70 43").count(2).get(i).get<float>(4);
                    ProtectedGameRef<float> fTemp;
                    fTemp.SetAddress(ptr);
                    hudPosXRefs.push_back(std::move(fTemp));
                }

                // The HUD's offset to the screen's sides, or to the sides of the box of MAIN.HudAspectRatioConstraint
                static auto UpdateWidescreenHudOffset = [](int Width, int Height)
                {
                    cFEng::fWidescreenHudOffset = -CalculateWidescreenOffset(static_cast<float>(Width), static_cast<float>(Height), 640.0f, 480.0f);
                    if (cFEng::fHudAspectRatioConstraint.has_value() && std::isfinite(*cFEng::fHudAspectRatioConstraint))
                    {
                        float value = cFEng::fHudAspectRatioConstraint.value();
                        value = std::min(std::clamp(value, 4.0f / 3.0f, 32.0f / 9.0f), static_cast<float>(Width) / static_cast<float>(Height));
                        cFEng::fWidescreenHudOffset = -CalculateWidescreenOffset(static_cast<float>(Height) * value, static_cast<float>(Height), 640.0f, 480.0f);
                    }

                    fPiPUCAPPosition = ((((320.0f + cFEng::fWidescreenHudOffset) / 320.0f) - 1.042f) / -2.0f);

                    FEngHud::bUpdateFEngHud = true;
                    FEngHud::layoutChanged = true;
                };

                onResChange() += [](int Width, int Height)
                {
                    fHudScaleX = (1.0f / static_cast<float>(Width) * (static_cast<float>(Height) / 480.0f)) * 2.0f;

                    float fHudPosX = 640.0f / (640.0f * fHudScaleX);
                    fWorldMapHudPosX = fHudPosX;
                    fFEHudPosX = fHudPosX;
                    fRenderRaceRouteHudPosX = (fHudPosX - 320.0f) + 384.0f; //mini_map_route fix

                    for (auto& ref : hudPosXRefs)
                        ref = fHudPosX;

                    UpdateWidescreenHudOffset(Width, Height);
                };

                // Changed while the game runs: the HUD is moved again the next time it's updated
                FixSettings().OnChange("MAIN.HudAspectRatioConstraint", []
                {
                    cFEng::fHudAspectRatioConstraint = ParseWidescreenHudOffset(FixSettings().String("MAIN.HudAspectRatioConstraint"));
                    auto [Width, Height] = GetRes();
                    if (Width > 0 && Height > 0)
                        UpdateWidescreenHudOffset(Width, Height);
                });

                WFP::onGameProcessEvent() += []()
                {
                    if (FEngHud::layoutChanged.exchange(false) && cFEng::pInstance && *cFEng::pInstance)
                        cFEng::MakeLoadedPackagesDirty(*cFEng::pInstance, 0);
                };

                // Widescreen HUD
                uint32_t* dword_5DC508 = hook::pattern("0F 95 C1 3A C1 75 2B 8B 0D ? ? ? ? 3B CE").count(1).get(0).get<uint32_t>(1);
                injector::WriteMemory<uint8_t>(dword_5DC508, 0x94, true);
                uint32_t* dword_5D52B3 = hook::pattern("0F 95 C0 3A C8 0F 84 C7 00 00 00 84 C0 88 86 41 03 00 00").count(1).get(0).get<uint32_t>(1);
                injector::WriteMemory<uint8_t>(dword_5D52B3, 0x94, true);
                uint32_t* dword_5B6BAE = hook::pattern("74 07 68 ? ? ? ? EB 05 68 ? ? ? ? E8 ? ? ? ? 8B ? ? ? ? ? 8B E8 8B 03 83 C4 04").count(1).get(0).get<uint32_t>(0);
                injector::WriteMemory<uint8_t>(dword_5B6BAE, 0x75, true);
                uint32_t* dword_5B6B5B = hook::pattern("74 07 68 ? ? ? ? EB 05 68 ? ? ? ? E8 ? ? ? ? 8B ? ? ? ? ? 89 44 24 14 8B 03 83 C4 04").count(1).get(0).get<uint32_t>(0);
                injector::WriteMemory<uint8_t>(dword_5B6B5B, 0x75, true);

                //PiP/rearview mirror
                uint32_t* dword_750DE7 = hook::pattern("68 CD CC 8C 3E 68 33 33 33 3F 8D 54 24 10 68 F4 FD D4 3C 52").count(1).get(0).get<uint32_t>(1);
                injector::WriteMemory<float>(dword_750DE7, 0.2799999714f, true);
                uint32_t dword_750DF5 = (uint32_t)dword_750DE7 + 14;
                injector::WriteMemory<float>(dword_750DF5, -0.1649999917f, true);

                // The mirror and picture-in-picture quads are made for 4:3; they're narrowed like the HUD and, on
                // screens narrower than 4:3, shrunk with the front end like their frames
                auto pattern = hook::pattern("D9 5E 4C 89 46 5C 5E 5B C3");
                struct MirrorFix
                {
                    void operator()(injector::reg_pack& regs)
                    {
                        float fScaleY = FrontEndFit::fScale;
                        float fScaleX = ((4.0f / 3.0f) / GetAspectRatio()) * fScaleY;
                        for (uintptr_t vertex = 0; vertex < 4; vertex++)
                        {
                            auto position = reinterpret_cast<float*>(regs.esi + vertex * 0x18);
                            position[0] *= fScaleX;
                            position[1] *= fScaleY;
                        }
                    }
                }; injector::MakeInline<MirrorFix>(pattern.get_first(6)); //750C23
                injector::WriteMemory(pattern.get_first(6 + 5), 0x90C35B5E, true); //pop esi pop ebx ret

                pattern = hook::pattern("E8 ? ? ? ? 8B 46 ? 55 50 E8 ? ? ? ? 8A 44 24");
                FE::Object::SetCenter = (decltype(FE::Object::SetCenter))injector::GetBranchDestination(pattern.get_first()).as_int();

                pattern = hook::pattern("E8 ? ? ? ? 8B 54 24 ? 8B 44 24 ? 52 50 56 E8 ? ? ? ? 83 C4 ? 5E C2 ? ? 8B 51");
                FE::Object::GetCenter = (decltype(FE::Object::GetCenter))injector::GetBranchDestination(pattern.get_first()).as_int();

                pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? 50 57 68 ? ? ? ? 8B CD");
                FE::Object::FindObject = (decltype(FE::Object::FindObject))injector::GetBranchDestination(pattern.get_first()).as_int();

                pattern = hook::pattern("E8 ? ? ? ? 8B B6 ? ? ? ? 85 F6 0F 84 ? ? ? ? ? ? ? ? ? ? 8B 86");
                cFEng::mInstance = *pattern.get_first<void**>(-9);
                cFEng::hbQueuePackageMessage.fun = injector::MakeCALL(pattern.get_first(), cFEng::QueuePackageMessage, true).get();

                pattern = hook::pattern("E8 ? ? ? ? 8B B6 ? ? ? ? 85 F6 74 ? ? ? ? ? ? ? 8B 86");
                cFEng::hbQueuePackageMessage.fun = injector::MakeCALL(pattern.get_first(), cFEng::QueuePackageMessage, true).get();

                pattern = hook::pattern("E8 ? ? ? ? 8B 8E ? ? ? ? 41 0B FB");
                FEngHud::shSetWideScreenMode = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), FEngHud::SetWideScreenMode);

                pattern = hook::pattern("D8 25 ? ? ? ? D9 96 ? ? ? ? 74");
                injector::WriteMemory(pattern.get_first(2), &cFEng::fWidescreenHudOffset, true);

                pattern = hook::pattern("D8 05 ? ? ? ? D9 96 ? ? ? ? 74");
                injector::WriteMemory(pattern.get_first(2), &cFEng::fWidescreenHudOffset, true);

                // The render target's size: a resizable window keeps its back buffer and scales it to the window
                static auto TargetSize = []() -> std::pair<int, int>
                {
                    IDirect3DSurface9* target = nullptr;
                    if (auto device = Direct3DDevice.get(); device && SUCCEEDED(device->GetRenderTarget(0, &target)) && target)
                    {
                        D3DSURFACE_DESC desc{};
                        target->GetDesc(&desc);
                        target->Release();
                        return { int(desc.Width), int(desc.Height) };
                    }
                    return GetRes();
                };

                // Black sides that keep the picture at 16:9 on wider screens
                static auto DrawPillarboxes = []()
                {
                    auto [Width, Height] = TargetSize();
                    float pillar = static_cast<float>(Width) * 0.5f * (1.0f - (16.0f / 9.0f) / GetAspectRatio());
                    if (pillar > 0.0f)
                    {
                        D3DRECT rects[2];
                        rects[0].x1 = 0;
                        rects[0].y1 = 0;
                        rects[0].x2 = static_cast<LONG>(pillar);
                        rects[0].y2 = Height;
                        rects[1].x1 = Width - static_cast<LONG>(pillar);
                        rects[1].y1 = 0;
                        rects[1].x2 = Width;
                        rects[1].y2 = Height;
                        Direct3DDevice->Clear(2, rects, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
                    }
                };

                static bool bInLoadingScreen = false;
                pattern = hook::pattern("89 46 ? 89 4E ? 8B 0D ? ? ? ? 50");
                static auto ELoadingScreenOn = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    bInLoadingScreen = true;
                });

                pattern = hook::pattern("89 46 ? 8B 0D ? ? ? ? 50");
                static auto ELoadingScreenOff = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    bInLoadingScreen = false;
                });

                pattern = hook::pattern("88 5E ? 89 5E ? E8 ? ? ? ? 83 C4 ? E8");
                static auto SplashScreenCtor = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    bInLoadingScreen = true;
                    Input::OnSplashScreen(true);
                });

                pattern = hook::pattern("8B 46 ? 85 C0 C7 44 24 ? ? ? ? ? 74 ? 89 44 24");
                static auto SplashScreenDtor = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    bInLoadingScreen = false;
                    Input::OnSplashScreen(false);
                });

                WFP::onEndScene() += []()
                {
                    if (bInLoadingScreen)
                        DrawPillarboxes();
                };

                // Cutscene borders. The in-game cutscenes (NIS: race intros, canyon duel intros and other scenes in
                // the game's engine) set a letterbox height on the camera (+0xDC, a part of the screen height),
                // animated with the scene. The console versions draw a black bar of that height at the top and at
                // the bottom of the screen; the PC version draws none. MAIN.CutsceneBorders: 0 off (the whole
                // picture, hor+), 1 letterbox (the consoles' bars), 2 pillarbox (16:9 on wider screens), 3 both.
                // The bars go after the world and before the front end (the frame's front end pass), while an NIS
                // runs (its singleton is set).
                static const int* pCutsceneBorders = &FixSettings().Int("MAIN.CutsceneBorders");
                static const int* pAnimatedBorders = &FixSettings().Int("MAIN.AnimatedCutsceneBorders");
                auto nis = hook::pattern("E8 ? ? ? ? 89 2D ? ? ? ? C7 07");
                auto frontEndPass = hook::pattern("FF 91 00 01 00 00 8B 0D ? ? ? ? E8");
                auto letterbox = hook::pattern("8B 81 9C 00 00 00 8B 15 ? ? ? ? 83 C0 70 83 FA 03");
                static void** pNISInstance = *nis.get_first<void**>(7);
                // The scene's camera mover sets the letterbox of its camera (+0x1C)
                static uint8_t* LetterboxCamera = nullptr;
                static SafetyHookInline shUpdateLetterbox = {};
                shUpdateLetterbox = safetyhook::create_inline(letterbox.get_first(-1), static_cast<void(__fastcall*)(uint8_t*, void*, int)>([](uint8_t* mover, void*, int take)
                {
                    shUpdateLetterbox.unsafe_thiscall(mover, take);
                    LetterboxCamera = *reinterpret_cast<uint8_t**>(mover + 0x1C);
                }));
                static auto CutsceneBordersHook = safetyhook::create_mid(frontEndPass.get_first(6), [](SafetyHookContext& regs)
                {
                    constexpr float FullHeight = 0.125f;
                    int mode = *pCutsceneBorders;
                    if (!*pNISInstance)
                    {
                        LetterboxCamera = nullptr;
                        return;
                    }
                    if (mode == 0)
                        return;
                    float height = LetterboxCamera ? *reinterpret_cast<float*>(LetterboxCamera + 0xDC) : 0.0f;
                    if (!std::isfinite(height) || height < 0.0f)
                        height = 0.0f;

                    if ((mode == 1 || mode == 3) && height > 0.0f)
                    {
                        auto [Width, Height] = TargetSize();
                        height = std::min(*pAnimatedBorders ? height : std::max(height, FullHeight), 0.45f);
                        auto bar = static_cast<LONG>(static_cast<float>(Height) * height + 0.5f);
                        if (bar > 0 && Width > 0)
                        {
                            D3DRECT rects[2] = { { 0, 0, Width, bar }, { 0, Height - bar, Width, Height } };
                            Direct3DDevice->Clear(2, rects, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
                        }
                    }
                    if (mode == 2 || mode == 3)
                        DrawPillarboxes();
                });

            }

            // Movies: widescreen subtitle placement and the widescreen movie checks
            {
                uint32_t* dword_5AB6D7 = hook::pattern("74 3C ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? 68 D1 BC D5 FF").count(1).get(0).get<uint32_t>(0);
                injector::WriteMemory<uint8_t>(dword_5AB6D7, 0xEB, true);

                uint32_t* dword_5BB818 = hook::pattern("74 6A 8B CE E8 ? ? ? ? 84 C0 75 5F 68 ? ? ? ? 68").count(1).get(0).get<uint32_t>(0);
                injector::MakeNOP(dword_5BB818, 2, true);
                uint32_t* dword_5BD4A1 = hook::pattern("74 0D 68 ? ? ? ? E8 ? ? ? ? 5E 59 C3").get_first<uint32_t>(0);
                injector::MakeNOP(dword_5BD4A1, 2, true);
            }


            // Dialog backgrounds, fades and dividers are 1200 canvas units wide. Some are offset by ten.
            auto fitBackdrop = [](SafetyHookContext& regs)
            {
                float width = 480.0f * GetAspectRatio();
                if (width <= 1200.0f)
                    return;

                auto matrix = reinterpret_cast<const D3DMATRIX*>(regs.ebx + 0x30);
                if (std::abs(std::abs(matrix->_11) - 1200.0f) > 0.01f || std::abs(matrix->_12) > 0.01f)
                    return;

                auto quad = reinterpret_cast<float*>(regs.esp);
                float half = (width * 0.5f + std::abs(matrix->_41 - 320.0f)) / 1200.0f;
                quad[0] = -half;
                quad[2] = half;
            };
            auto image = hook::pattern("68 00 00 80 3F 68 00 00 00 3F 68 00 00 00 3F 68 00 00 00 BF 68 00 00 00 BF 8B CB E8 ? ? ? ? 8B 54 24 14 8B CB 89 53 14");
            auto gradient = hook::pattern("68 00 00 80 3F 68 00 00 00 3F 68 00 00 00 3F 68 00 00 00 BF 68 00 00 00 BF 8B CB E8 ? ? ? ? 8B 94 24 8C 00 00 00 8B CB 89 53 14");
            static auto RenderImageHook = safetyhook::create_mid(image.get_first(27), fitBackdrop);
            static auto RenderGradientHook = safetyhook::create_mid(gradient.get_first(27), fitBackdrop);

            // RenderMovie: the movie quad's corners and texture coordinates are pushed for the render
            // object setup call, the render object is in ebx; the movie texture is set right after. The FE movie
            // object (first argument) holds the movie's name at +0x24
            auto pattern = hook::pattern("68 00 00 80 3F 68 00 00 00 3F 68 00 00 00 3F 68 00 00 00 BF 68 00 00 00 BF 8B CB E8 ? ? ? ? 8B CB C7 43 14");
            static uintptr_t MovieTexture = *pattern.get_first<uintptr_t>(37);
            static auto RenderMovieHook = safetyhook::create_mid(pattern.get_first(27), [](SafetyHookContext& regs)
            {
                auto movieObject = *reinterpret_cast<uintptr_t*>(regs.ebp + 8);
                FitMovie(regs.ebx, *reinterpret_cast<MovieQuad*>(regs.esp), *reinterpret_cast<int16_t*>(MovieTexture + 0x28), *reinterpret_cast<int16_t*>(MovieTexture + 0x2A), *reinterpret_cast<const char**>(movieObject + 0x24));
            });

            auto createMovie = hook::pattern("8D 4D 10 51 8B C8 89 45 28 E8 ? ? ? ? 8B 74 24 2C 0F AF 74 24 30");
            static auto createMovieHook = safetyhook::create_mid(createMovie.get_first(), [](SafetyHookContext&)
            {
                pictureInBars = false;
            });

            auto uploadMovie = hook::pattern("8B 4C 24 3C 8B 41 10 8B 10 83 C4 24 6A 00 50 FF 52 50");
            static auto uploadMovieHook = safetyhook::create_mid(uploadMovie.get_first(), [](SafetyHookContext& regs)
            {
                auto args = reinterpret_cast<const uintptr_t*>(regs.esp);
                SampleMovie(reinterpret_cast<const uint32_t*>(args[6]), args[4], args[5]);
            });

            {
                // The front end's render passes share one identity transform, built on the stack; it's scaled
                // before the first pass gets it
                auto transformSite = hook::pattern("8B 0D ? ? ? ? 8B 01 6A 00 53 8D 54 24 ? 52 FF 50 08");
                static auto FrontEndTransformHook = safetyhook::create_mid(transformSite.get_first(8),[](SafetyHookContext& regs)
                {
                    auto transform = reinterpret_cast<D3DMATRIX*>(regs.esp + 0x30);
                    transform->_11 *= FrontEndFit::fScale;
                    transform->_22 *= FrontEndFit::fScale;
                });

                onResChange() += [](int Width, int Height)
                {
                    FrontEndFit::fScale = std::min(1.0f, (static_cast<float>(Width) / static_cast<float>(Height)) / (4.0f / 3.0f));
                };
            }

            //Mouse cursor
            //uint32_t* dword_9E8F84 = *hook::pattern("D8 0D ? ? ? ? DA 74 24 10 DA 64 24 14 E8 ? ? ? ? 89 46 08").count(1).get(0).get<uint32_t*>(2);
            //injector::WriteMemory<float>(dword_9E8F84, (float)Screen.Height, true);

            //Autosave icon
            {
                uint32_t* dword_5CD4B0 = *hook::pattern("FF 24 85 ? ? ? ? 8B 0D ? ? ? ? 8B 11 6A 00 FF 92 98 00 00 00").count(1).get(0).get<uint32_t*>(3);
                injector::WriteMemory(dword_5CD4B0 + 2, hook::pattern("8B CE E8 ? ? ? ? 8B 0D ? ? ? ? 8B F1 E8").count(1).get(0).get<uint32_t*>(0), true);

            }

            //EA HD
            {
                uint32_t* dword_9D51D8 = *hook::pattern("6A 01 6A 14 68 ? ? ? ? 8B CE").get_first<uint32_t*>(5);
                uint32_t* dword_5BB83B = hook::pattern("68 ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? 83 C4 08 85 C0").get(4).get<uint32_t>(1);
                injector::WriteMemory(dword_5BB83B, dword_9D51D8, true);
                auto pattern = hook::pattern("68 ? ? ? ? E8 ? ? ? ? 5E 59 C3");
                uint32_t* dword_5BD4A3 = pattern.get(1).get<uint32_t>(1);
                injector::WriteMemory(dword_5BD4A3, dword_9D51D8, true);
                uint32_t* dword_5BD4B0 = pattern.get(2).get<uint32_t>(1);
                injector::WriteMemory(dword_5BD4B0, dword_9D51D8, true);
                injector::WriteMemory(hook::pattern("68 ? ? ? ? E8 ? ? ? ? 8B 4E 0C 50 51").count(3).get(2).get<uint32_t>(1), 0, true);

            }

            //World map cursor
            {
                uint32_t* dword_570DCD = hook::pattern("75 33 D9 44 24 14 D8 5C 24 08 DF E0 F6 C4 41").get_first<uint32_t>(0);
                injector::MakeNOP(dword_570DCD, 2, true);
                uint32_t* dword_570DDC = hook::pattern("7A 24 D9 44 24 18 D8 5C 24 04 DF E0").get_first<uint32_t>(0);
                injector::MakeNOP(dword_570DDC, 2, true);

            }
        };
    }
} Frontend;
