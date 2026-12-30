module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"

export module Frontend;

import ComVars;
import Resolution;

// The front end is made for 4:3 and wider. On narrower screens it's scaled down to fit the width.
namespace FrontEndFit
{
    float fScale = 1.0f;

    injector::hook_back<void(__cdecl*)(D3DMATRIX*, uint32_t)> hbSetTransform;
    void __cdecl SetTransform(D3DMATRIX* matrix, uint32_t view)
    {
        if (fScale == 1.0f)
            return hbSetTransform.fun(matrix, view);

        D3DMATRIX scaled = *matrix;
        scaled._11 *= fScale;
        scaled._22 *= fScale;
        return hbSetTransform.fun(&scaled, view);
    }
}

// Movies
namespace
{
    struct MovieQuad
    {
        float x0, y0, x1, y1, z;
        float u0, v0, u1, v1;
    };


    // The 2:1 movies hold a 16:9 picture in their 4:3 frame; the EA logo fills its frame
    bool HasWidePicture(const char* name, int frameWidth, int frameHeight)
    {
        return name && frameWidth == frameHeight * 2 && _strnicmp(name, "ealogo", 6) != 0;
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
        if (objectWidth < 1.0f || objectHeight < 1.0f || frameWidth <= 0 || frameHeight <= 0)
            return;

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

        // RenderMovie assumes power-of-two padding, but the texture matches the decoded frame.
        bool flipped = quad.v0 > quad.v1;
        quad.u1 = 1.0f;
        quad.v0 = flipped ? 1.0f - crop : crop;
        quad.v1 = flipped ? crop : 1.0f - crop;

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

namespace Minimap
{
    ProtectedGameRef<float> MinimapPivotX;
    ProtectedGameRef<float> MinimapDispX;

    struct OriginalPositions
    {
        float localX;
        float childX[5];
    };

    std::unordered_map<void*, OriginalPositions> originalCache;

    SafetyHookInline shAdjustForWidescreen = {};

    void __fastcall AdjustForWidescreen(void* _this, void* edx, char isWidescreen)
    {
        const float offset = isWidescreen ? -cFEng::fWidescreenHudOffset : cFEng::fWidescreenHudOffset;

        MinimapPivotX = isWidescreen ? -cFEng::fWidescreenHudOffset : 0.0f;
        MinimapDispX = isWidescreen ? -0.9375f : 0.9375f;

        if (!originalCache.empty() && originalCache.begin()->first != _this)
        {
            originalCache.clear();
        }

        auto it = originalCache.find(_this);
        if (it == originalCache.end())
        {
            OriginalPositions orig;

            orig.localX = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(_this) + 184);

            constexpr int kChildOffsets[5] = { 60, 64, 68, 72, 144 };
            for (int i = 0; i < 5; ++i)
            {
                uintptr_t childPtr = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(_this) + kChildOffsets[i]);
                uintptr_t dataPtr = *reinterpret_cast<uint32_t*>(childPtr + 44);
                orig.childX[i] = *reinterpret_cast<float*>(dataPtr + 28);
            }

            it = originalCache.emplace(_this, orig).first;
        }

        const auto& orig = it->second;

        *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(_this) + 184) = orig.localX + offset;

        constexpr int kChildOffsets[5] = { 60, 64, 68, 72, 144 };

        for (int i = 0; i < 5; ++i)
        {
            uintptr_t childPtr = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(_this) + kChildOffsets[i]);
            uintptr_t dataPtr = *reinterpret_cast<uint32_t*>(childPtr + 44);

            float* pChildX = reinterpret_cast<float*>(dataPtr + 28);
            *pChildX = orig.childX[i] + offset;
        }

        {
            uintptr_t childPtr = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(_this) + 144);
            uintptr_t dataPtr = *reinterpret_cast<uint32_t*>(childPtr + 44);

            *reinterpret_cast<uint32_t*>(dataPtr + 32) = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(_this) + 188);
        }
    }
}

namespace FEngHud
{
    bool bUpdateFEngHud = false;

    SafetyHookInline shSetWideScreenMode = {};
    void __fastcall SetWideScreenMode(void* _this, void* edx)
    {
        if (bUpdateFEngHud)
        {
            if (*(uint8_t*)((uintptr_t)_this + 816))
            {
                cFEng::QueuePackageMessage(*cFEng::mInstance, 0, 0x62ED04EC, *(char**)((uintptr_t)_this + 36), 0);
                if (*(void**)((uintptr_t)_this + 800))
                    Minimap::AdjustForWidescreen(*(void**)((uintptr_t)_this + 800), 0, 1);
            }
            else
            {
                cFEng::QueuePackageMessage(*cFEng::mInstance, 0, 0x53EC068C, *(char**)((uintptr_t)_this + 36), 0);
                if (*(void**)((uintptr_t)_this + 800))
                    Minimap::AdjustForWidescreen(*(void**)((uintptr_t)_this + 800), 0, 0);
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

            //HUD
            {
                static ProtectedGameRef<float> fHudScaleX;
                fHudScaleX.SetAddress(*hook::pattern("D8 0D ? ? ? ? D8 25 ? ? ? ? D9 5C 24 20 D9 46 04").count(1).get(0).get<float*>(2));

                static ProtectedGameRef<float> fFEHudPosX;
                // Some releases have this code twice, with the same value
                fFEHudPosX.SetAddress(*hook::pattern("D8 25 ? ? ? ? D9 5C 24 14 DB 05 ? ? ? ? D8 25 ? ? ? ? D9 5C 24 1C 74 20").get_first<float*>(2));

                // The front end's centre (320, 240) is written to the stack as immediates in several places. They and
                // the rear-view mirror's corners (x 190 and 450) follow the screen's centre.
                static std::vector<ProtectedGameRef<float>> FECentreX;
                auto centre = hook::pattern("C7 84 24 ? ? 00 00 00 00 A0 43 C7 84 24 ? ? 00 00 00 00 70 43");
                if (centre.size() != 6)
                    std::abort();
                for (size_t i = 0; i < centre.size(); ++i)
                    FECentreX.emplace_back().SetAddress(centre.get(i).get<float>(7));
                FECentreX.emplace_back().SetAddress(hook::pattern("C7 44 24 ? 00 00 A0 43 C7 44 24 ? 00 00 70 43").get_first<float>(4));

                struct MirrorCorner
                {
                    ProtectedGameRef<float> x;
                    float original;
                };
                static std::vector<MirrorCorner> MirrorCorners;
                auto mirror = hook::pattern("C7 44 24 ? 00 00 E1 43 C7 44 24 ? 00 00 98 41 C7 84 24");
                for (int offset : { 4, 23, 45, 67 })
                {
                    auto& corner = MirrorCorners.emplace_back();
                    corner.x.SetAddress(mirror.get_first<float>(offset));
                    corner.original = corner.x;
                }

                uint32_t* dword_57CB82 = hook::pattern("3A 55 34 0F 85 0B 02 00 00 A1").count(1).get(0).get<uint32_t>(0); // HUD
                uint32_t* dword_5696CB = hook::pattern("8A 41 34 38 86 30 03 00 00 74 52 84 C0").count(1).get(0).get<uint32_t>(0); // HUD
                uint32_t* dword_58D883 = hook::pattern("8A 40 34 5F 5E 5D 3B CB 5B 75 12").count(1).get(0).get<uint32_t>(0); // EA Trax
                uint32_t* dword_56885A = hook::pattern("38 48 34 74 31 8B 4E 38 68 7E 78 8E 90").count(1).get(0).get<uint32_t>(0); // Wrong Way Sign

                injector::WriteMemory<uint32_t>(dword_57CB82, 0x0F01FA80, true);
                injector::WriteMemory<uint32_t>(dword_5696CB, 0x389001B0, true);
                injector::WriteMemory<uint32_t>(dword_58D883, 0x5F9001B0, true);
                injector::WriteMemory<uint32_t>(dword_56885A, 0x7401F980, true);

                //Widescreen Splash
                auto pattern = hook::pattern("8B 46 10 8B 3D ? ? ? ? 53 50");
                injector::MakeNOP(pattern.get_first(-2), 2, true);
                // The choice between the widescreen and the 4:3 splash package (other choices have the same code)
                pattern = hook::pattern("E8 ? ? ? ? 84 C0 B8 ? ? ? ? 75 ? B8 ? ? ? ? C3");
                if (pattern.empty())
                {
                    (void)hook::pattern(pattern).get_first();
                    std::abort();
                }
                bool splashFound = false;
                for (size_t i = 0; i < pattern.size(); ++i)
                {
                    auto aWs_mw_ls_splas = *pattern.get(i).get<char*>(8);
                    auto aMw_ls_splash_0 = *pattern.get(i).get<char*>(15);
                    if (std::string_view(aMw_ls_splash_0) == "MW_LS_Splash.fng" && std::string_view(aWs_mw_ls_splas) == "WS_MW_LS_Splash.fng")
                    {
                        injector::WriteMemoryRaw(aMw_ls_splash_0, aWs_mw_ls_splas, strlen(aWs_mw_ls_splas), true);
                        splashFound = true;
                    }
                }
                if (!splashFound)
                    std::abort();
                uint32_t* dword_5A3142 = hook::pattern("68 ? ? ? ? 68 ? ? ? ? 51 E8 ? ? ? ? 83 C4 ? 3B FB").count(1).get(0).get<uint32_t>(6);
                injector::WriteMemory(dword_5A3142, 0xC4DF3FF2, true); //"CLICK to continue" (PC)

                //issue #343 HD Compatible For Optimal Gaming Logo
                pattern = hook::pattern("E8 ? ? ? ? 83 C4 0C E8 ? ? ? ? 85 C0 75 ? 8B 46");
                injector::MakeCALL(pattern.get_first(0), injector::GetBranchDestination(hook::get_pattern("E8 ? ? ? ? 8B 46 10 68 6D 44 CF 13"), true), true);

                pattern = hook::pattern("C7 05 ? ? ? ? ? ? ? ? C7 05 ? ? ? ? ? ? ? ? EB ? ? ? ? ? ? ? C7 05 ? ? ? ? ? ? ? ? C7 05 ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? 8B 41");
                Minimap::MinimapPivotX.SetAddress(*pattern.get_first<float*>(2));
                Minimap::MinimapDispX.SetAddress(*pattern.get_first<float*>(12));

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

                    FEngHud::bUpdateFEngHud = true;
                };

                onResChange() += [](int Width, int Height)
                {
                    fHudScaleX = (1.0f / static_cast<float>(Width) * (static_cast<float>(Height) / 480.0f)) * 2.0f;
                    float fHudPosX = 640.0f / (640.0f * fHudScaleX);
                    fFEHudPosX = fHudPosX;
                    for (auto& x : FECentreX)
                        x = fHudPosX;
                    for (auto& corner : MirrorCorners)
                        corner.x = corner.original - 320.0f + fHudPosX;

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

                pattern = hook::pattern("E8 ? ? ? ? 8B 56 ? 8B 46 ? 52 50 E8 ? ? ? ? 83 C4 ? 8B C6");
                FE::Object::SetCenter = (decltype(FE::Object::SetCenter))injector::GetBranchDestination(pattern.get_first()).as_int();

                pattern = hook::pattern("E8 ? ? ? ? ? ? ? ? ? ? ? ? 8B 97 ? ? ? ? 8D 44 24 ? 50 8D 4C 24 ? ? ? ? ? 51 52 E8");
                FE::Object::GetCenter = (decltype(FE::Object::GetCenter))injector::GetBranchDestination(pattern.get_first()).as_int();

                pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? 50 56 68 ? ? ? ? 8B CF E8 ? ? ? ? 5F 5E 5B C2");
                FE::Object::FindObject = (decltype(FE::Object::FindObject))injector::GetBranchDestination(pattern.get_first()).as_int();

                pattern = hook::pattern("8B 0D ? ? ? ? 83 C4 ? 50 E8 ? ? ? ? 8B 4C 24 ? 64 89 0D");
                cFEng::mInstance = *pattern.get_first<void**>(2);

                pattern = hook::pattern("E8 ? ? ? ? 0B FB 0F 84 ? ? ? ? 8B 8E ? ? ? ? 85 C9");
                FEngHud::shSetWideScreenMode = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), FEngHud::SetWideScreenMode);

                pattern = hook::pattern("E8 ? ? ? ? 5E C3 8B 46 ? 50");
                Minimap::shAdjustForWidescreen = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), Minimap::AdjustForWidescreen);

                pattern = hook::pattern("E8 ? ? ? ? 8B 8E ? ? ? ? 85 C9 74 ? 6A ? E8 ? ? ? ? 5E C3");
                cFEng::hbQueuePackageMessage.fun = injector::MakeCALL(pattern.count(2).get(0).get<void*>(0), cFEng::QueuePackageMessage, true).get();
                cFEng::hbQueuePackageMessage.fun = injector::MakeCALL(pattern.count(2).get(1).get<void*>(0), cFEng::QueuePackageMessage, true).get();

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
                pattern = hook::pattern("89 47 ? 89 44 24");
                static auto ELoadingScreenOn = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    bInLoadingScreen = true;
                });

                pattern = hook::pattern("C7 46 ? ? ? ? ? ? ? ? ? ? ? 8B 3D");
                static auto ELoadingScreenOff = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    bInLoadingScreen = false;
                });

                pattern = hook::pattern("88 5E ? 89 5E ? 89 9C 24");
                static auto SplashScreenCtor = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    bInLoadingScreen = true;
                });

                pattern = hook::pattern("8B F8 8D 44 24 ? 50 E8 ? ? ? ? 8B 4C 24 ? 89 4C 24 ? 83 C4 ? 8D 4C 24 ? C7 44 24 ? ? ? ? ? 89 5C 24");
                static auto SplashScreenDtor = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
                {
                    bInLoadingScreen = false;
                });

                WFP::onEndScene() += []()
                {
                    if (bInLoadingScreen)
                        DrawPillarboxes();
                };

                // Cutscene borders. The in-game cutscenes (NIS: race intros, pursuit and story scenes in the game's
                // engine) set a letterbox height on the player's camera (+0xC8, a part of the screen height),
                // animated with the scene. The console versions draw a black bar of that height at the top and
                // at the bottom of the screen; the PC version draws none. MAIN.CutsceneBorders: 0 off (the whole
                // picture, hor+), 1 letterbox (the consoles' bars), 2 pillarbox (16:9 on wider screens), 3 both.
                // The bars go after the world and before the front end (the frame's front end pass), while an NIS
                // runs (its singleton is set).
                static const int* pCutsceneBorders = &FixSettings().Int("MAIN.CutsceneBorders");
                static const int* pAnimatedBorders = &FixSettings().Int("MAIN.AnimatedCutsceneBorders");
                auto nis = hook::pattern("8D 47 48 89 1D ? ? ? ? C7 00");
                auto views = hook::pattern("6B C0 70 8D 80 ? ? ? ? 89 46 18 8B 40 40");
                auto frontEndPass = hook::pattern("FF 92 14 01 00 00 E8 ? ? ? ? 8B C8 E8");
                static void** pNISInstance = *nis.get_first<void**>(5);
                // The views (0x70 bytes each, the camera at +0x40); the player's is the second
                static uint8_t** pPlayerCamera = reinterpret_cast<uint8_t**>(*views.get_first<uint8_t*>(5) + 0x70 + 0x40);
                static auto CutsceneBordersHook = safetyhook::create_mid(frontEndPass.get_first(6), [](SafetyHookContext& regs)
                {
                    constexpr float FullHeight = 0.125f;
                    int mode = *pCutsceneBorders;
                    if (!*pNISInstance || mode == 0)
                        return;
                    auto camera = *pPlayerCamera;
                    float letterbox = camera ? *reinterpret_cast<float*>(camera + 0xC8) : 0.0f;
                    if (!std::isfinite(letterbox) || letterbox < 0.0f)
                        letterbox = 0.0f;

                    if ((mode == 1 || mode == 3) && letterbox > 0.0f)
                    {
                        auto [Width, Height] = TargetSize();
                        float height = std::min(*pAnimatedBorders ? letterbox : std::max(letterbox, FullHeight), 0.45f);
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


            // The compressed video stream must fit a complete keyframe, independently of the decoded texture.
            auto videoBuffer = hook::pattern("C7 44 24 60 00 00 0A 00 88 5C 24 70 89 5C 24 5C");
            injector::WriteMemory<uint32_t>(videoBuffer.get_first(4), 4 * 1024 * 1024, true);

            // cFEngRender::RenderMovie: the movie quad's corners and texture coordinates are pushed for
            // the render object setup call, the render object is in ebx and the movie texture at esp+0x48; the FE
            // movie object (first argument) holds the movie's name at +0x24
            auto pattern = hook::pattern("68 00 00 80 3F 68 00 00 00 3F 68 00 00 00 3F 68 00 00 00 BF 68 00 00 00 BF 8B CB E8 ? ? ? ? 8B 4C 24 18 89 4B 14");
            static auto RenderMovieHook = safetyhook::create_mid(pattern.get_first(27), [](SafetyHookContext& regs)
            {
                auto texture = *reinterpret_cast<uintptr_t*>(regs.esp + 0x48);
                auto movieObject = *reinterpret_cast<uintptr_t*>(regs.ebp + 8);
                if (texture)
                    FitMovie(regs.ebx, *reinterpret_cast<MovieQuad*>(regs.esp), *reinterpret_cast<int16_t*>(texture + 0x44), *reinterpret_cast<int16_t*>(texture + 0x46), *reinterpret_cast<const char**>(movieObject + 0x24));
            });

            auto createMovie = hook::pattern("C7 07 ? ? ? ? A1 ? ? ? ? 33 ED 3B C5 89 3D ? ? ? ? 75 78");
            static auto createMovieHook = safetyhook::create_mid(createMovie.get_first(), [](SafetyHookContext&)
            {
                pictureInBars = false;
            });

            auto uploadMovie = hook::pattern("8B 48 40 8B D1 57 8B 7C 24 0C C1 E9 02 F3 A5 8B CA 83 E1 03 F3 A4 A1");
            static auto uploadMovieHook = safetyhook::create_mid(uploadMovie.get_first(), [](SafetyHookContext& regs)
            {
                auto size = reinterpret_cast<const uint16_t*>(regs.eax + 0x44);
                SampleMovie(reinterpret_cast<const uint32_t*>(regs.esi), size[0], size[1]);
            });

            // The movies' brightness goes from 16 to 235, as in television pictures. The game's conversion to RGB takes
            // it for 0 to 255, which leaves black dark grey and white dim. Its tables, one entry of four 16 bit values
            // (blue, green, red, alpha) for each value of Y, Cb and Cr, are filled again for the real range.
            pattern = hook::pattern("BE ? ? ? ? BF ? ? ? ? BB ? ? ? ? 89 45 F8 EB 03");
            using Table = int16_t[256][4];
            static auto& Luma = **pattern.get_first<Table*>(1);
            static auto& Blue = **pattern.get_first<Table*>(6);
            static auto& Red = **pattern.get_first<Table*>(11);
            static SafetyHookInline MovieColorsHook;
            MovieColorsHook = safetyhook::create_inline(pattern.get_first(-10), +[]() -> int
            {
                const int result = MovieColorsHook.unsafe_ccall<int>();
                for (int i = 0; i < 256; i++)
                {
                    const float luma = static_cast<float>(i - 16) * 1.164384f;
                    const float chroma = static_cast<float>(i - 128);
                    Luma[i][0] = Luma[i][1] = Luma[i][2] = static_cast<int16_t>(std::lround(luma));
                    Blue[i][0] = static_cast<int16_t>(std::lround(chroma * 2.017232f));
                    Blue[i][1] = static_cast<int16_t>(std::lround(chroma * -0.391762f));
                    Red[i][1] = static_cast<int16_t>(std::lround(chroma * -0.812968f));
                    Red[i][2] = static_cast<int16_t>(std::lround(chroma * 1.596027f));
                }
                return result;
            });

            auto loc_6E6FB7 = hook::pattern("E8 ? ? ? ? ? ? 83 C4 ? 8B CB FF 50 ? 8B 43");
            FrontEndFit::hbSetTransform.fun = injector::MakeCALL(loc_6E6FB7.get_first(), FrontEndFit::SetTransform).get();

            auto loc_6E7011 = hook::pattern("E8 ? ? ? ? ? ? 83 C4 ? 8B CE FF 52 ? 8B 76");
            FrontEndFit::hbSetTransform.fun = injector::MakeCALL(loc_6E7011.get_first(), FrontEndFit::SetTransform).get();

            onResChange() += [](int Width, int Height)
            {
                FrontEndFit::fScale = std::min(1.0f, (static_cast<float>(Width) / static_cast<float>(Height)) / (4.0f / 3.0f));
            };
        };
    }
} Frontend;
