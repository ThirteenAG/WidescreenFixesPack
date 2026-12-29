module;

#include <stdafx.h>
#include <intrin.h>
#include <minidx8/d3d8.h>
#include "FixSettings.hpp"
#include "Shared/SilentHill/Display.hpp"

export module Widescreen;

import ComVars;
import Camera;

// Presentation at any resolution and aspect ratio.
//
// The game draws all 2D through vertex shaders whose constants map the PS2's 512x448 screen (and a 640x480 space
// for text and screen effects) to the screen. The released fix squeezed those constants once, so everything 2D
// became 4:3 - including effects that are positioned from the 3D view or sample the whole screen, which it then
// had to switch off (the darkness ribbons, decals and blood stains) or widen by guessing. Here each batch of 2D
// gets the right constants when it is drawn: the interface, text, menus and pictures stay in a centred 4:3 area,
// while world-anchored effects, screen-copy effects (blur, depth of field, glow, film, map zoom), full-screen fades
// and backdrops cover the whole screen, and masks that covered the PS2 screen (peep holes, the door scope) get black
// sides, so the world doesn't show beside them (#556). The mouse hit areas follow the 4:3 menus (#554).
//
// The 3D view widens (Hor+). Cutscene borders preserve the original shot; turning them off fills the screen Hor+.
// Movies keep their shape. The files are 4:3 with a widescreen picture between black bars: the picture fills the screen.

namespace
{
    struct
    {
        int32_t Width = 0, Height = 0;
        float Aspect = 4.0f / 3.0f;
        float Scale = 1.0f;     // aspect / (4:3)
    } Screen;

    int CinematicBars = 3;
    float FOVFactor = 1.0f;
    float HudAspectRatioConstraint = 0.0f;
    bool FramingCleared = false;
    float InterfaceX() { return 1.0f / std::max(1.0f, Screen.Scale); }
    float InterfaceY() { return std::min(1.0f, Screen.Scale); }
    std::array<void*, 4> HudSprites{};
    SafetyHookInline HudSpriteHook;
    SafetyHookMid HudCircleHook;
    SafetyHookMid ItemSlotBegin, ItemSlotEnd, ItemCursorHooks[2];
    float ItemSlotX = 0.0f;

    void ReadFramingSettings()
    {
        CinematicBars = std::clamp(FixSettingNumber("MAIN.CutsceneBorders", 3), 0, 3);
        FOVFactor = FixSettingNumber("MAIN.FOVFactor", 1.0f);
        const auto aspect = ParseWidescreenHudOffset(FixSettings().Get("MAIN.HudAspectRatioConstraint"));
        HudAspectRatioConstraint = aspect && std::isfinite(*aspect) && *aspect > 0.0f ? *aspect : 0.0f;
    }

    float HudOffset()
    {
        const float requested = HudAspectRatioConstraint;
        const float ratio = requested > 0.0f ? ClampHudAspectRatio(requested, Screen.Aspect) : Screen.Aspect;
        return 256.0f * (std::max(1.0f, ratio / (4.0f / 3.0f)) - 1.0f);
    }

    uintptr_t __cdecl HudSprite(void* sprite, int mode)
    {
        if (!sprite || mode != 2 || std::find(HudSprites.begin(), HudSprites.end(), sprite) == HudSprites.end())
            return HudSpriteHook.ccall<uintptr_t>(sprite, mode);
        const float offset = HudOffset();
        if (offset == 0.0f)
            return HudSpriteHook.ccall<uintptr_t>(sprite, mode);
        auto x = reinterpret_cast<float*>(static_cast<uint8_t*>(sprite) + 0x30);
        const float original = *x;
        *x = original - offset;
        const auto result = HudSpriteHook.ccall<uintptr_t>(sprite, mode);
        *x = original;
        return result;
    }



    // 2D vertex shader constants: c2/c3 for the 512x448 space, c94/c95 for the 640x480 space
    struct Constants
    {
        float c2[4], c3[4], c94[4], c95[4];
    } Native, Interface;
    bool HaveConstants = false;
    bool InterfaceSet = false;

    IDirect3DDevice8* Device()
    {
        return SHDisplay::Get().device;
    }

    void Apply(const Constants& set)
    {
        auto device = Device();
        if (!device)
            return;
        device->SetVertexShaderConstant(2, set.c2, 1);
        device->SetVertexShaderConstant(3, set.c3, 1);
        device->SetVertexShaderConstant(94, set.c94, 1);
        device->SetVertexShaderConstant(95, set.c95, 1);
        InterfaceSet = &set == &Interface;
    }

    // The game's own constants, read back once it set them; the interface set squeezes x into the 4:3 area
    SafetyHookInline ConstantsHook;
    void __cdecl SetConstants()
    {
        ConstantsHook.ccall<void>();
        auto device = Device();
        if (!device)
            return;
        device->GetVertexShaderConstant(2, Native.c2, 1);
        device->GetVertexShaderConstant(3, Native.c3, 1);
        device->GetVertexShaderConstant(94, Native.c94, 1);
        device->GetVertexShaderConstant(95, Native.c95, 1);
        Interface = Native;
        const float s = InterfaceX(), t = InterfaceY();
        Interface.c2[0] = Native.c2[0] * s;
        Interface.c3[0] = Native.c3[0] * s;
        Interface.c94[0] = Native.c94[0] * s;
        Interface.c95[0] = Native.c95[0] * s;
        Interface.c2[1] = Native.c2[1] * t;
        Interface.c3[1] = Native.c3[1] * t;
        Interface.c94[1] = Native.c94[1] * t;
        Interface.c95[1] = Native.c95[1] * t;
        HaveConstants = true;
        Apply(Interface);
    }

    // Batches drawn with the native (full screen) constants, by the game's call site
    std::vector<uintptr_t> ScreenCallSites;
    std::vector<IDirect3DBaseTexture8**> ScreenTextures;     // slots of pScreenCopyTexture and aRenderTargetTextures
    IDirect3DSurface8* BackBuffer = nullptr;

    bool RenderingToScreenTexture()
    {
        auto device = Device();
        IDirect3DSurface8* target = nullptr;
        if (!device || FAILED(device->GetRenderTarget(&target)) || !target)
            return false;
        target->Release();
        return BackBuffer && target != BackBuffer;
    }

    bool ClearOutside(float left, float top, float right, float bottom)
    {
        auto device = Device();
        if (!device || !BackBuffer || RenderingToScreenTexture())
            return false;
        D3DSURFACE_DESC surface{};
        if (FAILED(BackBuffer->GetDesc(&surface)))
            return false;
        const LONG width = LONG(surface.Width), height = LONG(surface.Height);
        const LONG x0 = std::clamp(LONG(std::ceil(left)), 0L, width);
        const LONG x1 = std::clamp(LONG(std::floor(right)), 0L, width);
        const LONG y0 = std::clamp(LONG(std::ceil(top)), 0L, height);
        const LONG y1 = std::clamp(LONG(std::floor(bottom)), 0L, height);
        D3DRECT borders[] = { { 0, 0, x0, height }, { x1, 0, width, height },
            { 0, 0, width, y0 }, { 0, y1, width, height } };
        D3DVIEWPORT8 previous{}, full{ 0, 0, DWORD(width), DWORD(height), 0.0f, 1.0f };
        if (FAILED(device->GetViewport(&previous)))
            return false;
        if (FAILED(device->SetViewport(&full)))
            return false;
        for (const auto& border : borders)
        {
            if (border.x2 > border.x1 && border.y2 > border.y1)
                device->Clear(1, &border, D3DCLEAR_TARGET, 0xFF000000, 1.0f, 0);
        }
        device->SetViewport(&previous);
        return true;
    }

    bool ClearBox(float visible)
    {
        const auto& display = SHDisplay::Get();
        const float width = float(display.backBufferWidth), height = float(display.backBufferHeight);
        const float boxWidth = std::min(width, height * (4.0f / 3.0f));
        const float boxHeight = boxWidth * 0.75f * visible;
        return ClearOutside((width - boxWidth) * 0.5f, (height - boxHeight) * 0.5f,
            (width + boxWidth) * 0.5f, (height + boxHeight) * 0.5f);
    }

    void ClearFraming();

    // The flush's two vertex batches: {prim, used, count} headers 12 bytes apart, 280000 bytes of 28 byte vertices
    // {x, y, z, w, colour, u, v} each

    uintptr_t LensSite = 0;

    // The door scope's lens shows the screen copy: the 4:3 lens samples the middle of the widened picture
    void FixLensUVs()
    {
        if (!aFlushBatchCounts.is_initialized() || Screen.Scale <= 1.0f)
            return;
        for (int batch = 0; batch < 2; ++batch)
        {
            auto count = (*aFlushBatchCounts)[batch].count;
            auto vertex = (*aFlushBatchVertices)[batch].data();
            if (!count)
                continue;
            float centre = vertex[5];       // a fan around the lens centre
            for (uint32_t i = 0; i < count; ++i, vertex += 7)
                vertex[5] = centre + (vertex[5] - centre) / Screen.Scale;
        }
    }

    SafetyHookInline FlushHook;
    void __cdecl Flush(int a0, int a1, int a2, int a3, int a4, int a5, int a6, IDirect3DBaseTexture8* texture, int a8, int a9,
        IDirect3DBaseTexture8* texture2, int a11, int a12, int mode)
    {
        auto site = reinterpret_cast<uintptr_t>(_ReturnAddress());
        uint8_t space = uint8_t(mode);
        bool screen = false;
        if (HaveConstants && space != 3)
        {
            screen = space == 2 || std::find(ScreenCallSites.begin(), ScreenCallSites.end(), site) != ScreenCallSites.end();
            if (!screen && space == 1)
            {
                for (auto slot : ScreenTextures)
                {
                    if (*slot && (*slot == texture || *slot == texture2))
                    {
                        screen = true;
                        break;
                    }
                }
            }
            if (!screen)
                screen = RenderingToScreenTexture();
        }
        if (screen)
            Apply(Native);
        else if (HaveConstants && !InterfaceSet)
            Apply(Interface);
        if (site == LensSite)
            FixLensUVs();
        if (!screen)
            ClearFraming();
        FlushHook.ccall<void>(a0, a1, a2, a3, a4, a5, a6, texture, a8, a9, texture2, a11, a12, mode);
        if (screen)
            Apply(Interface);
    }

    // Masks that hid the whole PS2 screen (the wall hole, the door scope, the Water Prison peep holes) are 4:3
    // sprites drawn outside the flush: the sides are cleared to black after them (#556)
    void BlackSides()
    {
        ClearBox(1.0f);
    }

    SafetyHookInline PeepHook, PrisonPeepHook;
    int __cdecl Peep(int hole)
    {
        int result = PeepHook.ccall<int>(hole);
        BlackSides();
        return result;
    }
    int __cdecl PrisonPeep(uint8_t* object)
    {
        int result = PrisonPeepHook.ccall<int>(object);
        if (*reinterpret_cast<void**>(object + 0x408))
            BlackSides();
        return result;
    }

    // Cinematic bars: sprites drawn full width
    void(__cdecl* DrawCinemaBars)() = nullptr;
    void __cdecl CinemaBars()
    {
        ClearFraming();
        if (HaveConstants)
            Apply(Native);
        DrawCinemaBars();
        if (HaveConstants)
            Apply(Interface);
    }

    // The darkening of the scene behind an item's description: a sprite of the whole screen
    int(__cdecl* DrawItemBackdrop)(void* sprite, int mode) = nullptr;
    int __cdecl ItemBackdrop(void* sprite, int mode)
    {
        if (HaveConstants)
            Apply(Native);
        const int result = DrawItemBackdrop(sprite, mode);
        if (HaveConstants)
            Apply(Interface);
        return result;
    }

    // Cutscene framing: the camera's zoom
    SafetyHookInline ProjectionHook;
    constexpr float VisibleWithBars = 329.0f / 448.0f;

    // Scenes played in the background leave the camera to the player: the game draws no bars in them
    bool Cutscene()
    {
        return (nSceneFlags & 1) && !bBackgroundScene;
    }

    void ClearFraming()
    {
        if (FramingCleared || !Cutscene())
            return;
        const int mode = bSceneWithoutBars ? CinematicBars & 2 : CinematicBars;
        if (!mode)
            return;
        const auto& display = SHDisplay::Get();
        const float width = float(display.backBufferWidth), height = float(display.backBufferHeight);
        const float boxWidth = std::min(width, height * (4.0f / 3.0f));
        const float visible = (mode & 1) ? VisibleWithBars : 1.0f;
        const float side = (mode & 2) ? std::max(0.0f, (width - boxWidth) * 0.5f) : 0.0f;
        const float top = std::max(0.0f, (height - boxWidth * 0.75f * visible) * 0.5f);
        FramingCleared = ClearOutside(side, top, width - side, height - top);
    }

    void SetZoom(float zoom)
    {
        if (RenderCamera->fZoom != zoom)
        {
            RenderCamera->fZoom = zoom;
            RenderCamera->nFlags |= 1;
        }
    }

    float BaseZoom()
    {
        const bool contained = Cutscene() && CinematicBars;
        return contained ? 1.0f / std::max(1.0f, Screen.Scale) : 1.0f / Screen.Scale;
    }

    float GameplayZoom()
    {
        const float base = BaseZoom();
        if (!IsGameplayView() || nGameMode != 0)
            return base;
        const int state = *reinterpret_cast<int32_t*>(aPlayerStatus->data() + 0xC4);
        if (state == 3 || state == 4 || state == 5 || (*aMoveIntent)[0x50 / 4] != 0.0f)
            return base;
        const float factor = std::isfinite(FOVFactor) ? std::clamp(FOVFactor, 0.5f, 2.0f) : 1.0f;
        if (factor == 1.0f)
            return base;
        const float angle = RenderCamera->fAngle;
        const float tangent = std::tan(angle * 0.5f);
        if (!std::isfinite(tangent) || tangent <= 0.0f)
            return base;
        // The native perspective builder uses m00 = zoom / tan(horizontal / 2).
        constexpr float tan75 = 3.7320508075688772f;
        const float maximum = std::max(1.0f, base * tan75 / tangent);
        return base / std::min(factor, maximum);
    }

    int __cdecl ApplyProjection()
    {
        if (pCurrentCamera.is_initialized() && pCurrentCamera == reinterpret_cast<uint8_t*>(RenderCamera.get_ptr()))
            SetZoom(GameplayZoom());
        return ProjectionHook.ccall<int>();
    }

    // Movies: the picture between the black bars of the 4:3 file, fitted whole into the screen. The credits use the
    // full height of their file, so they stay 4:3.
    struct MovieRows
    {
        float Top, Bottom;
    };

    constexpr std::array<MovieRows, 14> MoviePictures
    {{
        { 64.0f, 402.0f }, { 66.0f, 416.0f }, { 53.0f, 405.0f }, { 53.0f, 405.0f }, { 53.0f, 405.0f }, { 53.0f, 405.0f },
        { 0.0f, 480.0f }, { 64.0f, 417.0f }, { 64.0f, 417.0f }, { 64.0f, 417.0f }, { 64.0f, 417.0f }, { 64.0f, 417.0f },
        { 64.0f, 417.0f }, { 64.0f, 417.0f },
    }};

    GameRef<uint32_t> nMovie;
    void(__cdecl* Quad2D)(float, float, float, float, float, float, float, float, int, int) = nullptr;
    void __cdecl MovieQuad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, int top, int bottom)
    {
        const float width = (x1 - x0) * float(Screen.Width) / 640.0f * InterfaceX();
        const float height = (y1 - y0) * float(Screen.Height) / 480.0f * InterfaceY();
        if (width > 0.0f && height > 0.0f && std::isfinite(width) && std::isfinite(height))
        {
            MovieRows picture{ 0.0f, 480.0f };
            // On a 4:3 or narrower screen the file fits as it is, with room for the subtitles below the picture
            if (Screen.Scale > 1.0f && nMovie < MoviePictures.size())
                picture = MoviePictures[nMovie];
            const float pictureHeight = height * (picture.Bottom - picture.Top) / 480.0f;
            const float scale = std::min(float(Screen.Width) / width, float(Screen.Height) / pictureHeight);
            const float halfX = (x1 - x0) * scale * 0.5f, halfY = (y1 - y0) * scale * 0.5f;
            const float centreY = 240.0f + (240.0f - (picture.Top + picture.Bottom) * 0.5f) * scale;
            x0 = 320.0f - halfX; x1 = 320.0f + halfX;
            y0 = centreY - halfY; y1 = centreY + halfY;
            ClearOutside((float(Screen.Width) - width * scale) * 0.5f, (float(Screen.Height) - pictureHeight * scale) * 0.5f,
                (float(Screen.Width) + width * scale) * 0.5f, (float(Screen.Height) + pictureHeight * scale) * 0.5f);
        }
        Quad2D(x0, y0, x1, y1, u0, v0, u1, v1, top, bottom);
    }

    // Mouse: menus are drawn in the 4:3 area
    SafetyHookInline CursorHook, SetCursorHook, HitRectFHook, HitRectIHook, PreviousPageHook, NextPageHook;
    void(__cdecl* GetCursor)(float*, float*) = nullptr;

    // Menus are squeezed into the 4:3 area: a menu x maps to 256 + (x - 256) / scale across the screen's 512
    float ToInterface(float x) { return 256.0f + (x - 256.0f) / InterfaceX(); }
    float FromInterface(float x) { return 256.0f + (x - 256.0f) * InterfaceX(); }
    float ToInterfaceY(float y) { return 224.0f + (y - 224.0f) / InterfaceY(); }
    float FromInterfaceY(float y) { return 224.0f + (y - 224.0f) * InterfaceY(); }

    void __cdecl MenuCursor(float* x, float* y)
    {
        CursorHook.ccall<void>(x, y);
        if (x)
            *x = ToInterface(*x);
        if (y)
            *y = ToInterfaceY(*y);
    }

    void __cdecl SetMenuCursor(double x, double y)
    {
        SetCursorHook.ccall<void>(double(FromInterface(float(x))), double(FromInterfaceY(float(y))));
    }

    int __cdecl HitRectF(float* rect)
    {
        float r[4] = { FromInterface(rect[0]), FromInterfaceY(rect[1]), rect[2] * InterfaceX(), rect[3] * InterfaceY() };
        return HitRectFHook.ccall<int>(r);
    }

    int __cdecl HitRectI(int32_t* rect)
    {
        int32_t r[4] = { int32_t(std::lround(FromInterface(float(rect[0])))), int32_t(std::lround(FromInterfaceY(float(rect[1])))),
            int32_t(std::lround(rect[2] * InterfaceX())), int32_t(std::lround(rect[3] * InterfaceY())) };
        return HitRectIHook.ccall<int>(r);
    }

    bool CursorIn(float x0, float y0, float w, float h)
    {
        float x = 0, y = 0;
        MenuCursor(&x, &y);
        return x >= x0 && x < x0 + w && y >= y0 && y < y0 + h;
    }
}

namespace
{
    // Values that follow the resolution: the 3D view's Hor+ zoom and aspect, the soft shadow blur offsets and the
    // game's display size
    float* NativeZoom = nullptr;
    float* NativeAspect = nullptr;
    std::vector<std::pair<float*, float>> BlurTaps;     // offset, its value at 640x480
    std::vector<int32_t*> WidthWrites, HeightWrites;    // immediates of the game's display size writes

    void SetScreen(int32_t width, int32_t height)
    {
        Screen.Width = width;
        Screen.Height = height;
        Screen.Aspect = float(width) / float(height);
        Screen.Scale = Screen.Aspect / (4.0f / 3.0f);
        if (NativeZoom)
        {
            injector::WriteMemory<float>(NativeZoom, 1.0f / Screen.Scale, true);
            injector::WriteMemory<float>(NativeAspect, 0.78125f / Screen.Scale, true);
        }
        const float k = std::max(1.0f, float(height) / 480.0f);
        for (auto [offset, value] : BlurTaps)
            injector::WriteMemory<float>(offset, value * k, true);
        for (auto immediate : WidthWrites)
            injector::WriteMemory(immediate, width, true);
        for (auto immediate : HeightWrites)
            injector::WriteMemory(immediate, height, true);
    }

    // The Resolution row of the options lists the monitor's resolutions (only the desktop's in a borderless window).
    // A choice applies when the options are accepted, through the game's own resolution change.
    constexpr int MaxModes = 100;
    constexpr int CustomModeSlots = 3;
    std::vector<std::pair<int32_t, int32_t>> Modes;
    std::array<int32_t, MaxModes> ModeMessages{};
    std::array<std::array<uint16_t, 24>, MaxModes> ModeText{};
    int FirstCustomMode = 0;
    int CurrentMode = 0;
    bool RowChanged = false;
    std::pair<int32_t, int32_t> LastResolutionSettings;
    uint8_t* SavedResolution = nullptr;     // the options block's Resolution byte
    constexpr int32_t ResolutionMessage = 0x7F00;
    SafetyHookInline MessageHook, ApplyChoiceHook;
    SafetyHookMid ApplyModeHook;
    int(__cdecl* NativeRow)(uint8_t*) = nullptr;
    int32_t* ChoiceGate[2] = {};

    void SetModeLabel(int index)
    {
        auto [width, height] = Modes[index];
        const auto label = std::format("{}x{}", width, height);
        auto text = ModeText[index].begin();
        for (size_t i = 0; i < label.size(); ++i)
        {
            // Tighten longer labels to leave room for the native arrows.
            if (i && label.size() > 7)
                *text++ = 0xFC02;
            *text++ = uint16_t(256 - uint8_t(label[i]));
        }
        *text++ = 0xFFFF;
        *text = 0x8000;
        ModeMessages[index] = ResolutionMessage + index;
    }

    const uint16_t* __cdecl Message(int bank, int id)
    {
        if (bank == 0 && id >= ResolutionMessage && id < ResolutionMessage + int(Modes.size()))
            return ModeText[id - ResolutionMessage].data();
        return MessageHook.ccall<const uint16_t*>(bank, id);
    }

    int __cdecl ModeCount()
    {
        return int(Modes.size());
    }

    int __cdecl ResolutionRow(uint8_t* options)
    {
        const auto before = options[32];
        int result = NativeRow(options);
        if (options[32] != before)
            RowChanged = true;
        return result;
    }

    // The accepted options: their choice becomes the resolution to apply, unless the row wasn't changed
    int __cdecl ApplyChoice(int choice)
    {
        if (!RowChanged)
            choice = CurrentMode;
        if ((*ChoiceGate[0] || *ChoiceGate[1]) && choice >= 0 && choice < int(Modes.size()))
            nResolutionRequest = choice;
        return choice;
    }

    int ModeIndex(int32_t width, int32_t height)
    {
        auto it = std::find(Modes.begin(), Modes.end(), std::pair{ width, height });
        return it == Modes.end() ? -1 : int(it - Modes.begin());
    }

    int AddCustomMode(int32_t width, int32_t height)
    {
        int index = int(Modes.size());
        if (index < FirstCustomMode + CustomModeSlots)
            Modes.emplace_back(width, height);
        else
        {
            index = FirstCustomMode;
            while (index == CurrentMode || (RowChanged && index == *SavedResolution))
                ++index;
            Modes[index] = { width, height };
        }
        SetModeLabel(index);
        return index;
    }

    std::pair<int32_t, int32_t> ReadResolutionSettings()
    {
        return { FixSettingNumber("MAIN.ResX", 0), FixSettingNumber("MAIN.ResY", 0) };
    }

    void SetupResolutions()
    {
        LastResolutionSettings = ReadResolutionSettings();
        if (SHDisplay::Get().mode == SHDisplay::Mode::Borderless)
            Modes = { { Screen.Width, Screen.Height } };
        else
        {
            std::vector<std::string> list;
            GetResolutionsList(list);
            for (auto& entry : list)
            {
                int32_t width = 0, height = 0;
                if (sscanf_s(entry.c_str(), "%dx%d", &width, &height) == 2 && width > 0 && height > 0 &&
                    width <= 16384 && height <= 16384 && ModeIndex(width, height) < 0)
                    Modes.emplace_back(width, height);
            }
            // The options keep the choice in a signed byte.
            while (Modes.size() > MaxModes - CustomModeSlots)
                Modes.erase(Modes.begin() + (Modes.front() == std::pair{ Screen.Width, Screen.Height } ? 1 : 0));
        }
        FirstCustomMode = int(Modes.size());
        for (int index = 0; index < FirstCustomMode; ++index)
            SetModeLabel(index);
        CurrentMode = ModeIndex(Screen.Width, Screen.Height);
        if (CurrentMode < 0)
            CurrentMode = AddCustomMode(Screen.Width, Screen.Height);

        auto lookup = hook::pattern("56 8B 74 24 08 85 F6 7D 06 8B 44 24 0C");
        auto resolutionRow = hook::pattern("89 BF A8 00 00 00 C7 87 AC 00 00 00 ? ? ? ? 89 9F F8 00 00 00");
        // The count's start differs in the GOG version (a fixed six)
        auto count = hook::pattern("3D 00 04 00 00 77 2B 74 20 3D 80 02 00 00");
        auto choice = hook::pattern("A1 ? ? ? ? 85 C0 75 09 A1 ? ? ? ? 85 C0 74 51 8B 44 24 04 83 F8 05 77 48 FF 24 85");
        auto apply = hook::pattern("56 57 E8 ? ? ? ? 8B 0D ? ? ? ? 8B 15 ? ? ? ? 8B 35 ? ? ? ? 8B 3D ? ? ? ? 48 3B CA 0F 84");
        auto config = hook::pattern("B8 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 A1 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 8B 54 24 04");

        // The row: its value messages, its count and its input
        auto row = *resolutionRow.get_first<uint32_t*>(12);
        injector::WriteMemory(&row[3], uint32_t(reinterpret_cast<uintptr_t>(ModeMessages.data())), true);
        NativeRow = reinterpret_cast<decltype(NativeRow)>(row[0]);
        injector::WriteMemory(&row[0], uint32_t(reinterpret_cast<uintptr_t>(&ResolutionRow)), true);
        injector::MakeJMP(count.get_first(-7), &ModeCount, true);
        // The GOG version moves the options' arrows aside for its 16:9 sizes (a choice above 2); the arrows stay where
        // the other versions keep them (the sixth choice only), the labels are tightened to fit instead
        if (bGOG)
        {
            for (auto signature : { "80 3D ? ? ? ? 02 7E 18 A1", "80 3D ? ? ? ? 02 7E 14 85 F6" })
                injector::WriteMemory<uint16_t>(hook::pattern(signature).get_first(6), 0x7505, true);       // == 5, jne
        }
        // Its help text getter picks one message per native resolution (all the same): the first for every choice
        auto help = reinterpret_cast<uint8_t*>(row[6]);
        const auto helpMessage = **reinterpret_cast<int32_t**>(help + 10);
        injector::WriteMemory<uint8_t>(help, 0xB8, true);      // mov eax, message; ret
        injector::WriteMemory(help + 1, helpMessage, true);
        injector::WriteMemory<uint8_t>(help + 5, 0xC3, true);
        MessageHook = safetyhook::create_inline(lookup.get_first(), &Message);

        // The accepted choice and the game's resolution change
        ChoiceGate[0] = *choice.get_first<int32_t*>(1);
        ChoiceGate[1] = *choice.get_first<int32_t*>(10);
        ApplyChoiceHook = safetyhook::create_inline(choice.get_first(), &ApplyChoice);
        nResolutionRequest.SetAddress(*apply.get_first<int32_t*>(9));
        nResolutionApplied.SetAddress(*apply.get_first<int32_t*>(15));
        nResolutionRequest = CurrentMode;
        nResolutionApplied = CurrentMode;
        auto start = reinterpret_cast<uintptr_t>(apply.get_first());
        auto modeSwitch = hook::range_pattern(start, start + 0x40, "83 F9 05 0F 87");
        ApplyModeHook = safetyhook::create_mid(modeSwitch.get_first(), [](SafetyHookContext& regs)
        {
            const int index = std::clamp(int(regs.ecx), 0, int(Modes.size()) - 1);
            nDisplayWidth = Modes[index].first;
            nDisplayHeight = Modes[index].second;
            regs.ecx = 6;       // past the native six cases
            RowChanged = false;
        });

        // The options open on the current resolution
        SavedResolution = *config.get_first<uint8_t*>(1) + 32;
        SHDisplay::OnPresent().push_back([]()
        {
            if (!RowChanged)
                *SavedResolution = uint8_t(CurrentMode);

            const auto requested = ReadResolutionSettings();
            if (requested == LastResolutionSettings)
                return;
            LastResolutionSettings = requested;
            if (SHDisplay::Get().mode == SHDisplay::Mode::Borderless)
                return;
            auto [width, height] = requested;
            if (width <= 0 || height <= 0)
                std::tie(width, height) = GetDesktopRes();
            if (width <= 0 || height <= 0 || width > 16384 || height > 16384)
                return;
            int index = ModeIndex(width, height);
            if (index < 0 && SHDisplay::Get().mode == SHDisplay::Mode::Windowed)
                index = AddCustomMode(width, height);
            // Selecting the applied size also cancels a queued resize.
            if (index >= 0)
                nResolutionRequest = index;
        });

        // A new size takes effect once the device has it, and is kept in the settings
        SHDisplay::OnDeviceReady().push_back([](IDirect3DDevice8*)
        {
            const auto& display = SHDisplay::Get();
            const int32_t width = int32_t(display.backBufferWidth), height = int32_t(display.backBufferHeight);
            if (width <= 0 || height <= 0 || (width == Screen.Width && height == Screen.Height))
                return;
            SetScreen(width, height);
            *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(RenderCamera.get_ptr()) + 0x48) = 0.78125f / Screen.Scale;
            RenderCamera->nFlags |= 1;
            const auto index = ModeIndex(width, height);
            if (index >= 0)
                CurrentMode = index;
            else if (display.mode == SHDisplay::Mode::Borderless && Modes.size() == 1)
            {
                Modes.front() = { width, height };
                SetModeLabel(0);
                CurrentMode = 0;
            }
            else
                CurrentMode = AddCustomMode(width, height);
            if (SHDisplay::Get().mode != SHDisplay::Mode::Borderless && ReadResolutionSettings() == LastResolutionSettings)
            {
                auto [desktopWidth, desktopHeight] = GetDesktopRes();
                const bool desktop = width == desktopWidth && height == desktopHeight;
                LastResolutionSettings = { desktop ? 0 : width, desktop ? 0 : height };
                FixSettings().Set("MAIN.ResX", std::to_string(LastResolutionSettings.first));
                FixSettings().Set("MAIN.ResY", std::to_string(LastResolutionSettings.second));
            }
        });
    }
}

class Widescreen
{
public:
    Widescreen()
    {
        WFP::onInitEvent() += []()
        {
            ReadFramingSettings();
            auto indicator = hook::pattern("57 33 C0 B9 26 00 00 00 BF ? ? ? ? F3 AB 6A 02 68 ? ? ? ? A3 ? ? ? ? A2");
            auto gauge = hook::pattern("A0 ? ? ? ? 83 EC 08 A8 04 0F 84 ? ? ? ? A1 ? ? ? ? 85 C0 0F 84");
            auto drawSprite = hook::pattern("8B 44 24 08 83 F8 03 77 ? 56 FF 24 85 ? ? ? ? 53 8B 5C 24 0C");
            const auto start = reinterpret_cast<uintptr_t>(gauge.get_first());
            auto sprites = hook::range_pattern(start, start + 0x14E, "6A 00 6A 01 56 6A 02 68 ? ? ? ? E8 ? ? ? ?");
            auto circle = hook::range_pattern(start, start + 0x14E, "DB 05 ? ? ? ? D8 05 ? ? ? ? D9 1C 24 E8 ? ? ? ? 83 C4 0C");
            HudSprites[0] = *indicator.get_first<void*>(9);
            for (size_t i = 0; i < 3; ++i)
                HudSprites[i + 1] = *sprites.get(i).get<void*>(8);
            HudSpriteHook = safetyhook::create_inline(drawSprite.get_first(), &HudSprite);
            HudCircleHook = safetyhook::create_mid(circle.get_first(15), [](SafetyHookContext& regs)
            {
                auto x = reinterpret_cast<float*>(regs.esp);
                *x -= HudOffset();
            });
            // The quick item bar: each slot (its item and the selection frame) is drawn from the slot's position,
            // moved to the side for the draw only
            auto slots = hook::pattern("BE ? ? ? ? BF 0A 00 00 00 8D A4 24 00 00 00 00 56 E8 ? ? ? ? 83 C4 04 81 C6 B0 00 00 00 4F");
            ItemSlotBegin = safetyhook::create_mid(slots.get_first(17), [](SafetyHookContext& regs)
            {
                auto x = reinterpret_cast<float*>(regs.esi + 0x30);
                ItemSlotX = *x;
                *x = ItemSlotX - HudOffset();
            });
            ItemSlotEnd = safetyhook::create_mid(slots.get_first(23), [](SafetyHookContext& regs)
            {
                *reinterpret_cast<float*>(regs.esi + 0x30) = ItemSlotX;
            });
            // The selection frame takes the selected slot's place (48 * slot + 41) when the bar opens or the item is used
            auto cursorOpen = hook::pattern("8D 04 76 C1 E0 04 83 C0 29 89 44 24 08");
            auto cursorUse = hook::pattern("8D 0C 40 C1 E1 04 83 C1 29 89 4C 24 00");
            ItemCursorHooks[0] = safetyhook::create_mid(cursorOpen.get_first(6), [](SafetyHookContext& regs)
            {
                regs.eax -= uintptr_t(std::lround(HudOffset()));
            });
            ItemCursorHooks[1] = safetyhook::create_mid(cursorUse.get_first(6), [](SafetyHookContext& regs)
            {
                regs.ecx -= uintptr_t(std::lround(HudOffset()));
            });
            if (!HudSpriteHook || !HudCircleHook || !ItemSlotBegin || !ItemSlotEnd || !ItemCursorHooks[0] || !ItemCursorHooks[1])
                std::terminate();

            // The move intent, player status and game mode are bound in Init
            SHDisplay::OnPresent().push_back([]()
            {
                FramingCleared = false;
                ReadFramingSettings();
            });

            std::tie(Screen.Width, Screen.Height) = ReadResolutionSettings();
            if (SHDisplay::Get().mode == SHDisplay::Mode::Borderless || Screen.Width <= 0 || Screen.Height <= 0 || Screen.Width > 16384 || Screen.Height > 16384)
                std::tie(Screen.Width, Screen.Height) = GetDesktopRes();
            if (Screen.Width <= 0 || Screen.Height <= 0)
                std::tie(Screen.Width, Screen.Height) = std::make_tuple(640, 480);
            Screen.Aspect = float(Screen.Width) / float(Screen.Height);
            Screen.Scale = Screen.Aspect / (4.0f / 3.0f);

            // Resolution: the game's display size writes all give the screen's
            auto size = hook::pattern("A1 ? ? ? ? 8B 0D ? ? ? ? 6A 00 50 51 E8");
            auto height = hook::pattern("8B 0D ? ? ? ? 89 44 24 1C 39");
            nDisplayWidth.SetAddress(*size.get_first<int32_t*>(7));
            nDisplayHeight.SetAddress(*height.get_first<int32_t*>(2));
            for (auto [variable, value] : { std::pair{ &nDisplayWidth, Screen.Width }, std::pair{ &nDisplayHeight, Screen.Height } })
            {
                auto address = variable->get_ptr();
                auto signature = pattern_str(0xC7, 0x05, to_bytes(address));
                // get_first stops scanning after one match; use a fresh pattern for all writes.
                hook::pattern(signature).get_first();
                auto writes = hook::pattern(signature);
                for (size_t i = 0; i < writes.size(); ++i)
                {
                    auto immediate = writes.get(i).get<int32_t>(6);
                    (variable == &nDisplayWidth ? WidthWrites : HeightWrites).push_back(immediate);
                    injector::WriteMemory(immediate, value, true);
                }
                *variable = value;
            }

            // Hor+: the vertical field of view stays, the horizontal one widens
            // The GOG version jumps to its own fixed 16:9 zoom in place of the zoom's push; the push is put back
            auto fov = hook::pattern("83 C4 14 68 ? ? ? ? E8 ? ? ? ? ? ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? 68 00 00 48 42");
            auto aspect = hook::pattern("C7 46 48 ? ? ? ? C7 46 44");
            RenderCamera.SetAddress(*fov.get_first<RenderCameraData*>(4));
            injector::MakeNOP(fov.get_first(8), 5, true);
            injector::WriteMemory<uint8_t>(fov.get_first(13), 0x68, true);
            NativeZoom = fov.get_first<float>(14);
            NativeAspect = aspect.get_first<float>(3);
            injector::WriteMemory<float>(NativeZoom, 1.0f / Screen.Scale, true);
            injector::WriteMemory<float>(NativeAspect, 0.78125f / Screen.Scale, true);

            // Cutscene framing, every frame where the game applies its camera
            auto sceneFlags = hook::pattern("A1 ? ? ? ? 83 E0 01 C3 90 90 90 90 90 90 90 55 8B EC 83 EC 1C");
            auto gameCamera = hook::pattern("68 ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 50 E8 ? ? ? ? 83 C4 10 E9");
            // nSceneFlags is bound in Init
            auto target = injector::GetBranchDestination(gameCamera.get_first(39)).as_int();
            auto apply = hook::range_pattern(target, target + 15, "68 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ?").get_first<uint8_t>();
            pCurrentCamera.SetAddress(*reinterpret_cast<uint8_t***>(apply + 11));
            ProjectionHook = safetyhook::create_inline(apply, &ApplyProjection);

            // The native cinematic bars on or off
            auto barFlags = hook::pattern("A1 ? ? ? ? 85 C0 74 ? 6A 02 68").count(2);
            aCinemaBarFlags[0].SetAddress(*barFlags.get(0).get<int32_t*>(1));
            aCinemaBarFlags[1].SetAddress(*barFlags.get(1).get<int32_t*>(1));
            static int32_t Gates[2] = {};
            for (int i = 0; i < 2; ++i)
                injector::WriteMemory(barFlags.get(i).get<void>(1), &Gates[i], true);
            SHDisplay::OnPresent().push_back([]()
            {
                for (int i = 0; i < 2; ++i)
                    Gates[i] = (CinematicBars & 1) ? aCinemaBarFlags[i].get() : 0;
            });
            auto bars = hook::pattern("E8 ? ? ? ? C7 05 ? ? ? ? 00 00 00 00 E8 ? ? ? ? E8 ? ? ? ? 6A 01 E8");
            DrawCinemaBars = reinterpret_cast<decltype(DrawCinemaBars)>(injector::GetBranchDestination(bars.get_first()).as_int());
            injector::MakeCALL(bars.get_first(), &CinemaBars, true);
            auto itemBackdrop = hook::pattern("6A 00 6A 42 6A 02 68 ? ? ? ? E8 ? ? ? ? 6A 02 68 ? ? ? ? E8");
            DrawItemBackdrop = reinterpret_cast<decltype(DrawItemBackdrop)>(injector::GetBranchDestination(itemBackdrop.get_first(23)).as_int());
            injector::MakeCALL(itemBackdrop.get_first(23), &ItemBackdrop, true);

            // 2D constants per batch
            auto constants = hook::pattern("83 EC 48 E8 ? ? ? ? D9 5C 24 00 E8 ? ? ? ? D9 5C 24 04 E8");
            auto flush = hook::pattern("A1 ? ? ? ? 8B 0D ? ? ? ? 03 C1 83 EC 10 85 C0 75 04 83 C4 10 C3");
            ConstantsHook = safetyhook::create_inline(constants.get_first(), &SetConstants);
            FlushHook = safetyhook::create_inline(flush.get_first(), &Flush);
            SHDisplay::OnBeforeReset().push_back([](IDirect3DDevice8*)
            {
                if (BackBuffer)
                {
                    BackBuffer->Release();
                    BackBuffer = nullptr;
                }
                HaveConstants = false;
            });
            SHDisplay::OnDeviceReady().push_back([](IDirect3DDevice8* device)
            {
                if (BackBuffer)
                    BackBuffer->Release();
                BackBuffer = nullptr;
                device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &BackBuffer);
            });

            // Screen-sized textures: the screen copy and the game's render targets
            auto copy = hook::pattern("83 EC 14 A1 ? ? ? ? 8B 0D ? ? ? ? 8D 54 24 00 52 89 44 24 10 A1");
            pScreenCopyTexture.SetAddress(*copy.get_first<IDirect3DBaseTexture8**>(0x18));
            ScreenTextures.push_back(pScreenCopyTexture.get_ptr());
            auto targets = hook::pattern("8B 44 24 04 85 C0 7C 0D 83 F8 02 7D 08 8B 04 85");
            aRenderTargetTextures.SetAddress(*targets.get_first<IDirect3DBaseTexture8**>(0x10));
            for (int i : { 0, 1, 11, 12, 13, 14 })      // 6E8E44, 6E8E48, 6E8E70 .. 6E8E7C
                ScreenTextures.push_back(&(*aRenderTargetTextures)[i]);

            // World-anchored effects and full-screen backdrops, by their call into the batch flush
            static const std::pair<const char*, int> Sites[] =
            {
                { "E8 ? ? ? ? 83 C4 5C C6 05 ? ? ? ? 00 B8", 0 },                    // darkness object: cap fan
                { "E8 ? ? ? ? 83 C4 5C C6 05 ? ? ? ? 00 A1", 0 },                    // world decals
                { "50 51 52 C6 05 ? ? ? ? 01 E8", 10 },                              // blood stains
            };
            for (auto [signature, offset] : Sites)
            {
                auto site = hook::pattern(signature);
                ScreenCallSites.push_back(reinterpret_cast<uintptr_t>(site.get_first(offset + 5)));
            }
            // Calls into the flush inside whole functions: darkness ribbons, light halos, the light grid, the
            // 512x448 fade, and the document viewer's black backdrop (its first batch; the page itself stays 4:3)
            auto flushAddress = reinterpret_cast<uintptr_t>(flush.get_first());
            auto addCalls = [&](const char* signature, size_t size, int count, const char* requiredCall)
            {
                auto start = hook::pattern(signature);
                auto from = reinterpret_cast<uintptr_t>(start.get_first());
                auto required = hook::range_pattern(from, from + size, requiredCall).get_first<uint8_t>();
                auto requiredAddress = reinterpret_cast<uintptr_t>(required);
                auto displacement = static_cast<uint32_t>(flushAddress - requiredAddress - 5);
                hook::range_pattern(requiredAddress, requiredAddress + 5, pattern_str(0xE8, to_bytes(displacement))).get_first();
                auto calls = hook::range_pattern(from, from + size, "E8 ? ? ? ?");
                int found = 0;
                for (size_t i = 0; i < calls.size() && found < count; ++i)
                {
                    auto at = calls.get(i).get<uint8_t>(0);
                    if (injector::GetBranchDestination(at, true).as_int() != flushAddress)
                        continue;
                    ScreenCallSites.push_back(reinterpret_cast<uintptr_t>(at + 5));
                    ++found;
                }
            };
            addCalls("55 8B EC 83 E4 F0 83 EC 64 D9 45 18", 0x377, 8, "E8 ? ? ? ? 8B 8C 24 C8 00 00 00 33 4D 04 83 C4 5C C6 05"); // darkness ribbons
            addCalls("55 8B EC 83 E4 F0 81 EC 34 01 00 00 A0 ? ? ? ? 84 C0 53 56 57 0F 85", 0x6E4, 8, "E8 ? ? ? ? 8B BC 24 CC 00 00 00 83 C4 60 C6 05"); // light halos
            addCalls("55 8B EC 83 E4 F0 81 EC A4 00 00 00 8B 45 0C 99 B9 03 00 00 00 F7 F9", 0x2E7, 8, "E8 ? ? ? ? 83 C4 60 C6 05 ? ? ? ? 00 B8 01 00 00 00"); // light halos
            addCalls("55 8B EC 83 E4 F0 83 EC 44 53 56 33", 0x281, 8, "E8 ? ? ? ? 8B 44 24 64 8B 7C 24 60 8B 54 24 68 83 C4 38"); // light grid
            addCalls("E8 ? ? ? ? 8B 44 24 0C 50 50 68 00 00 80 3F 68 00 00 80 3F 68 00 00 80 3F 68 00 00 80 3F E8 ? ? ? ? 89 44 24 24", 0x81, 8, "E8 ? ? ? ? 83 C4 60"); // fade
            addCalls("8B 44 24 04 0F B7 80 10 04 00 00 83 EC 10 83 F8 06 0F 8C", 0x2CA, 1, "E8 ? ? ? ? 83 C4 60 68 DF F1 03 F0 E8"); // document backdrop

            // The wobbling grid behind the Options and the other in-game menus covers the whole screen
            auto backdrop = hook::pattern("6A 01 6A 00 68 0D 00 03 00 6A 00 68 5B 01 00 00 6A 00 6A 44 E8");
            ScreenCallSites.push_back(reinterpret_cast<uintptr_t>(backdrop.get_first(25)));

            // Peep holes and the door scope
            aFlushBatchCounts.SetAddress(*flush.get_first<uint8_t*>(7));
            aFlushBatchVertices.SetAddress(*flush.get_first<uint8_t*>(7) + 0x18);
            auto lens = hook::pattern("68 01 10 03 00 6A 00 68 14 01 00 00 6A 00 68 88 00 00 00 E8");
            LensSite = reinterpret_cast<uintptr_t>(lens.get_first(24));
            auto peep = hook::pattern("E8 ? ? ? ? 85 C0 74 24 D9 05 ? ? ? ? D8 0D ? ? ? ? D9 1D ? ? ? ? D9 05 ? ? ? ? D8 0D ? ? ? ? D9 1D ? ? ? ? 56 8B 74 24 08 85 F6 75 05");
            PeepHook = safetyhook::create_inline(peep.get_first(), &Peep);
            auto prison = hook::pattern("55 8B EC 83 E4 F0 83 EC 74 8B 45 08 53 56 57 8B B8 08 04 00 00");
            PrisonPeepHook = safetyhook::create_inline(prison.get_first(), &PrisonPeep);

            // Movies
            auto movie = hook::pattern("E8 ? ? ? ? 8B 14 B5 ? ? ? ? A1");
            Quad2D = reinterpret_cast<decltype(Quad2D)>(injector::GetBranchDestination(movie.get_first()).as_int());
            injector::MakeCALL(movie.get_first(), &MovieQuad, true);
            auto movieIndex = hook::pattern("8B 15 ? ? ? ? 69 D2 04 01 00 00 D9 82");
            nMovie.SetAddress(*movieIndex.get_first<uint32_t*>(2));

            // Mouse
            auto cursor = hook::pattern("83 EC 18 DB 05 ? ? ? ? 8B 0D ? ? ? ? 8D 44 24 08 50 D9 5C 24 04");
            auto setCursor = hook::pattern("83 EC 18 8B 0D ? ? ? ? 33 C0 56 89 44 24 04 89 44 24 08");
            auto hitF = hook::pattern("83 EC 10 8B 0D ? ? ? ? 53 55 56 57 8D 44 24 10 50 51 FF 15");
            auto hitI = hook::pattern("83 EC 20 8B 0D ? ? ? ? 53 55 56 57 8D 44 24 10 50 51 FF 15");
            auto pages = hook::pattern("83 EC 14 8B 0D ? ? ? ? 53 55 56 57 8D 44 24 14 50 51 FF 15 ? ? ? ? DB 44 24 1C D9 05 ? ? ? ? D8 C9").count(2);
            CursorHook = safetyhook::create_inline(cursor.get_first(), &MenuCursor);
            SetCursorHook = safetyhook::create_inline(setCursor.get_first(), &SetMenuCursor);
            HitRectFHook = safetyhook::create_inline(hitF.get_first(), &HitRectF);
            HitRectIHook = safetyhook::create_inline(hitI.get_first(), &HitRectI);
            // The options page arrows, in the 512x448 space
            PreviousPageHook = safetyhook::create_inline(pages.get(0).get<void>(0), static_cast<int(__cdecl*)()>([]() -> int
            {
                return CursorIn(33.6f, 39.2f, 48.0f, 28.0f) ? 1 : 0;
            }));
            NextPageHook = safetyhook::create_inline(pages.get(1).get<void>(0), static_cast<int(__cdecl*)()>([]() -> int
            {
                return CursorIn(429.6f, 39.2f, 48.0f, 28.0f) ? 1 : 0;
            }));

            // Soft shadow blur offsets in pixels: scaled with the resolution
            auto taps = hook::pattern("8B 0D ? ? ? ? 05 A8 00 00 00 89 44 24 20 89 08 D9 05").count(4);
            float k = std::max(1.0f, float(Screen.Height) / 480.0f);
            for (size_t i = 0; i < 4; ++i)
            {
                for (auto x : { *taps.get(i).get<float*>(2), *taps.get(i).get<float*>(0x13) })
                {
                    BlurTaps.emplace_back(x, *x);
                    injector::WriteMemory<float>(x, *x * k, true);
                }
            }

            SetupResolutions();
        };
    }
} Widescreen;
