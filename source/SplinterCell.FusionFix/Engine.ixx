module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/SplinterCell/ViewportMouse.hpp"
#include "Shared/SplinterCell/AxisCommands.hpp"
#include <queue>
#include <functional>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Shared/CursorConfinement.hpp"

export module Engine;

import ComVars;
#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif
import WidescreenHUD;
import Gamepad;
import CutsceneFrame;
import GameplayCamera;

namespace
{
    std::atomic<float> GameplayFovFactor{ 1.0f };
    std::atomic<bool> WidescreenScope{ false };
}

// Forward declaration for the softbody fixed timestep update
// Implemented later in the AESoftBodyActor namespace
namespace AESoftBodyActor { void AdvanceFixedTimestep(float deltaTime); }

namespace UInput
{
    uint8_t(__fastcall* GetKey)(void* uInput, void* edx, const wchar_t* a2, int a3) = nullptr;
    void* gUInput = nullptr;
    int(__fastcall* FindKeyName)(void*, void*, const wchar_t*, int*) = nullptr;
    int joyZ = -1, joyV = -1;
    thread_local float lookSpeed = 1.0f;

    struct LookAxisScope
    {
        explicit LookAxisScope(int key)
            : previous(std::exchange(lookSpeed, 1.0f))
        {
            if (key >= 0 && (key == joyZ || key == joyV))
            {
                lookSpeed = std::clamp(FixSettings().Float("MAIN.GamepadCameraSpeed"), 0.25f, 3.0f);
                if (key == joyV && FixSettings().Bool("MAIN.InvertGamepadY"))
                    lookSpeed = -lookSpeed;
            }
        }

        ~LookAxisScope()
        {
            lookSpeed = previous;
        }

        float previous;
    };

    SafetyHookInline shProcess, shDirectAxis, shExecInputCommands, shSetKey;

    void __fastcall SetKey(void* input, void* edx, const wchar_t* command, const wchar_t* oldKey)
    {
        if (!Gamepad::KeepCustomBinding(command))
            shSetKey.unsafe_fastcall(input, edx, command, oldKey);
    }

    int __fastcall Process(void* input, void* edx, void* output, int key, int action, int flags, float value)
    {
#ifdef ASI_OVERLAY
        if (DeveloperOverlay::BlocksInput() && action != 2)
            return 1;
#endif
        constexpr int axisAction = 4;
        const LookAxisScope scope(action == axisAction ? key : -1);
        return shProcess.unsafe_fastcall<int>(input, edx, output, key, action, flags, value);
    }

    void __fastcall DirectAxis(void* input, void* edx, int key, float value, float deltaTime)
    {
#ifdef ASI_OVERLAY
        if (DeveloperOverlay::BlocksInput())
            return;
#endif
        const LookAxisScope scope(key);
        shDirectAxis.unsafe_fastcall(input, edx, key, value, deltaTime);
    }

    void __fastcall ExecInputCommands(void* input, void* edx, const wchar_t* commands, void* output)
    {
        if (!commands || lookSpeed == 1.0f)
            return shExecInputCommands.unsafe_fastcall(input, edx, commands, output);
        // The engine applies Speed after its deadzone. Scale the command without changing the saved binding.
        const auto scaled = SCPadAxis::ScaleCommands(commands, lookSpeed);
        shExecInputCommands.unsafe_fastcall(input, edx, scaled.c_str(), output);
    }

    SafetyHookInline shInit = {};
    void __fastcall Init(void* uInput, void* edx, void* uViewport)
    {
        gUInput = uInput;
        gViewport = uViewport;
        shInit.unsafe_fastcall(uInput, edx, uViewport);
        FindKeyName(uInput, nullptr, L"JoyZ", &joyZ);
        FindKeyName(uInput, nullptr, L"JoyV", &joyV);
    }
}

namespace FCanvasUtil
{
    void(__fastcall* DrawTile)(void* _this, uint32_t EDX, float, float, float, float, float, float, float, float, float, void*, FColor);
}

void __fastcall FCanvasUtilDrawTileHook(void* _this, uint32_t EDX, float X, float Y, float SizeX, float SizeY, float U, float V, float SizeU, float SizeV, float unk1, void* Texture, FColor Color)
{
    bool bIsMainMenu = UObject::GetState(L"EPCConsole") == L"UWindow";

    static FColor ColBlack; ColBlack.RGBA = 0xFF000000;

    if (!bIsMainMenu)
    {
        const float fZoomScopeBorders = (Screen.fHeight * (4.0f / 3.0f)) / (640.0f / 188.0f);
        const float fStickyCamera = (Screen.fHeight * (4.0f / 3.0f)) / (640.0f / 43.0f);
        const float fOpticCable = (Screen.fHeight * (4.0f / 3.0f)) / (640.0f / 30.0f);
        const float fOpticMic = (Screen.fHeight * (4.0f / 3.0f)) / (640.0f / 163.0f);

        // Widescreen Scope: the sniper scope's corner pieces go to the screen edges instead of the 4:3 edges
        if (WidescreenScope.load())
        {
            const float width43 = Screen.fHeight * (4.0f / 3.0f);
            if (X == 0.0f && FloatEqual(SizeX, fZoomScopeBorders))
                return FCanvasUtil::DrawTile(_this, EDX, X, Y, SizeX, SizeY, U, V, SizeU, SizeV, unk1, Texture, Color);
            if (FloatEqual(X, width43 - fZoomScopeBorders) && FloatEqual(SizeX, width43))
                return FCanvasUtil::DrawTile(_this, EDX, X + Screen.fHudOffset * 2.0f, Y, SizeX + Screen.fHudOffset * 2.0f, SizeY, U, V, SizeU, SizeV, unk1, Texture, Color);
        }

        if (X == 0.0f && (FloatEqual(SizeX, fZoomScopeBorders) || FloatEqual(SizeX, fStickyCamera) ||
            FloatEqual(SizeX, fOpticCable) || FloatEqual(SizeX, fOpticMic)))
        {
            FCanvasUtil::DrawTile(_this, EDX, 0.0f, Y, Screen.fHudOffset, SizeY, U, V, SizeU, SizeV, unk1, nullptr, ColBlack);
            FCanvasUtil::DrawTile(_this, EDX, Screen.fWidth - Screen.fHudOffset - 1.0f, Y, Screen.fWidth, SizeY, U, V, SizeU, SizeV, unk1, nullptr, ColBlack);
        }
    }

    const float fExpectedHeight = Screen.fHeight * (4.0f / 3.0f);

    if (X == 0.0f && FloatEqual(SizeX, fExpectedHeight))
    {
        if ((Color.R == 0x40 && Color.G == 0x00 && Color.B == 0x00) || (Color.R == 0x80 && Color.G == 0x80 && Color.B == 0x80)) //mission failed red screen
        {
            if (!bIsMainMenu)
            {
                FCanvasUtil::DrawTile(_this, EDX, X, Y, SizeX + Screen.fHudOffset + Screen.fHudOffset, SizeY, U, V, SizeU, SizeV, unk1, Texture, Color);
                return;
            }
        }
        else if ((Color.R == 0x00 && Color.G == 0x40 && Color.B == 0x00)) //mission passed green screen
        {
            if (!bIsMainMenu)
            {
                FCanvasUtil::DrawTile(_this, EDX, X, Y, SizeX + Screen.fHudOffset + Screen.fHudOffset, SizeY, U, V, SizeU, SizeV, unk1, Texture, Color);
                return;
            }
        }
        else
        {
            FCanvasUtil::DrawTile(_this, EDX, 0.0f, Y, Screen.fHudOffset, SizeY, U, V, SizeU, SizeV, unk1, Texture, ColBlack);
            FCanvasUtil::DrawTile(_this, EDX, SizeX + Screen.fHudOffset, Y, SizeX + Screen.fHudOffset + Screen.fHudOffset + 1.0f, SizeY + 1.0f, U, V, SizeU, SizeV, unk1, Texture, ColBlack);
        }
    }

    X += Screen.fHudOffset;
    SizeX += Screen.fHudOffset;

    return FCanvasUtil::DrawTile(_this, EDX, X, Y, SizeX, SizeY, U, V, SizeU, SizeV, unk1, Texture, Color);
}

namespace UGameEngine
{
    SafetyHookInline shDisplaySplash = {};
    void __fastcall DisplaySplash(void* UGameEngine, void* edx, int a2)
    {
        bDisplayingSplash = true;
        shDisplaySplash.unsafe_fastcall(UGameEngine, edx, a2);
        bDisplayingSplash = false;
    }

    SafetyHookInline shDisplaySplashProgress = {};
    void __fastcall DisplaySplashProgress(void* UGameEngine, void* edx, float a2)
    {
        bDisplayingSplash = true;
        shDisplaySplashProgress.unsafe_fastcall(UGameEngine, edx, a2);
        bDisplayingSplash = false;
    }

    SafetyHookInline shTick = {};
    void __fastcall Tick(void* UGameEngine, void* edx, float deltaTime)
    {
#ifdef ASI_OVERLAY
        deltaTime *= DeveloperOverlay::BeginTick(UGameEngine);
#endif
        RefreshHudConstraint();
        WFP::onGameProcessEvent().executeAll();
        if (hGameWindow)
            CursorConfinement::Frame(hGameWindow);

        // Update the shared softbody fixed timestep once per frame
        // All cloth actors use the same substep count and interpolation alpha
        AESoftBodyActor::AdvanceFixedTimestep(deltaTime);

        while (!UWindowsViewport::deferredCauseInputEvent.empty())
        {
            UWindowsViewport::deferredCauseInputEvent.front()();
            UWindowsViewport::deferredCauseInputEvent.pop();
        }

        if (Screen.bRawInputMouse)
        {
            const HWND active = UWindowsViewport::RawMouseFeed && GetForegroundWindow() == hGameWindow ? hGameWindow : nullptr;
            ViewportMouse::Bind(active);
            const auto move = ViewportMouse::movement.Take();
            if (active && !ViewportMouse::nativeFrame && (move.x || move.y))
                UWindowsViewport::RawMouseFeed(static_cast<int>(std::clamp<int64_t>(move.x, INT_MIN, INT_MAX)),
                    static_cast<int>(std::clamp<int64_t>(move.y, INT_MIN, INT_MAX)));
            ViewportMouse::nativeFrame = false;
        }

        return shTick.unsafe_fastcall(UGameEngine, edx, deltaTime);
    }
}

namespace UCanvas
{
    SafetyHookInline shSetClip = {};
    void __fastcall SetClip(void* uCanvas, void* edx, float a2, float a3)
    {
        uint32_t n_offsetX1 = static_cast<uint32_t>(a2);
        uint32_t n_offsetX2 = static_cast<uint32_t>(a3);

        if (n_offsetX1 == 640 && n_offsetX2 == 480)
        {
            a2 = (480.0f * Screen.fAspectRatio);
        }

        return shSetClip.unsafe_fastcall(uCanvas, edx, a2, a3);
    }
}

// Softbody FPS fixes
namespace AESoftBodyActor
{
    constexpr uintptr_t kSoftBodyMember      = 0x2A8;
    constexpr uintptr_t kVertCountOff        = 0x98;
    constexpr uintptr_t kVertArrayOff        = 0x94;
    constexpr uintptr_t kVertStride          = 0x48;
    constexpr uintptr_t kVertPosOff          = 0x04;
    constexpr uintptr_t kSmoothStateOff      = 0x158;
    constexpr uintptr_t kSoftBodyTickVtblOff          = 0x84;
    constexpr uintptr_t kSoftBodyUpdateBuffersOff     = 0x74;
    constexpr uintptr_t kSoftBodyUpdateAttachmentsOff = 0xB8;
    constexpr uintptr_t kSoftBodyUpdateBoundsOff      = 0xBC;

    constexpr float kFixedDt = 1.0f / 30.0f;
    constexpr float kMinDt = 1.0f / 1000.0f; // Engine originally clamped dt at 1/200s, widened to 1/1000s

    // Address patched in UESoftBody::Update to force fixed timestep
    float fFrameDelta = kFixedDt;

    using AActorTickFn = int(__fastcall*)(void* self, void* edx, float dt, int tickType);
    AActorTickFn AActorTick = nullptr;

    // Global accumulator (advanced once per engine tick)
    // All cloth actors in a frame share the same substep count and interpolation alpha
    float gAccumulator       = 0.0f;
    int   gSubstepsThisFrame = 0;
    float gAlpha             = 0.0f;

    void AdvanceFixedTimestep(float deltaTime)
    {
        float dt = deltaTime;
        if (!(dt > 0.0f) || dt < kMinDt) dt = kMinDt;

        gAccumulator += dt;
        gSubstepsThisFrame = 0;
        while (gAccumulator >= kFixedDt)
        {
            gAccumulator -= kFixedDt;
            ++gSubstepsThisFrame;
        }
        gAlpha = gAccumulator / kFixedDt;
    }

    struct SbState
    {
        std::vector<float> back;    // t - 1/30
        std::vector<float> front;   // t
        int   nVerts      = 0;
        bool  initialized = false;
    };

    // Cleared between levels by UGameEngineLoadGameHook
    std::unordered_map<void*, SbState> states;

    static inline void CaptureAll(void* vBase, int n, std::vector<float>& dst)
    {
        if (static_cast<int>(dst.size()) < n * 3) dst.assign(n * 3, 0.0f);
        const uintptr_t base = reinterpret_cast<uintptr_t>(vBase);
        for (int i = 0; i < n; ++i)
        {
            const float* p = reinterpret_cast<const float*>(base + static_cast<size_t>(i) * kVertStride + kVertPosOff);
            dst[i * 3 + 0] = p[0];
            dst[i * 3 + 1] = p[1];
            dst[i * 3 + 2] = p[2];
        }
    }

    static inline void RestoreAll(void* vBase, int n, const std::vector<float>& src)
    {
        const uintptr_t base = reinterpret_cast<uintptr_t>(vBase);
        for (int i = 0; i < n; ++i)
        {
            float* p = reinterpret_cast<float*>(base + static_cast<size_t>(i) * kVertStride + kVertPosOff);
            p[0] = src[i * 3 + 0];
            p[1] = src[i * 3 + 1];
            p[2] = src[i * 3 + 2];
        }
    }

    static inline void LerpAll(void* vBase, int n,
                               const std::vector<float>& a,
                               const std::vector<float>& b,
                               float t)
    {
        const uintptr_t base = reinterpret_cast<uintptr_t>(vBase);
        for (int i = 0; i < n; ++i)
        {
            float* p = reinterpret_cast<float*>(base + static_cast<size_t>(i) * kVertStride + kVertPosOff);
            p[0] = a[i * 3 + 0] + t * (b[i * 3 + 0] - a[i * 3 + 0]);
            p[1] = a[i * 3 + 1] + t * (b[i * 3 + 1] - a[i * 3 + 1]);
            p[2] = a[i * 3 + 2] + t * (b[i * 3 + 2] - a[i * 3 + 2]);
        }
    }

    static inline void RunOneSubstep(void* softBody)
    {
        *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(softBody) + kSmoothStateOff) = kFixedDt;

        auto vtbl = *reinterpret_cast<uintptr_t**>(softBody);
        using TickFn = void(__fastcall*)(void*);
        TickFn fn = reinterpret_cast<TickFn>(vtbl[kSoftBodyTickVtblOff / sizeof(uintptr_t)]);
        fn(softBody);
    }

    // Run UpdateBuffers after interpolation so the rendered cloth uses interpolated positions
    // UpdateAttachments and UpdateBounds keep attachments and culling bounds in sync
    static inline void SyncRenderToCurrentPositions(void* softBody)
    {
        auto vtbl = *reinterpret_cast<uintptr_t**>(softBody);
        using VoidFn = void(__fastcall*)(void*);
        VoidFn buffers = reinterpret_cast<VoidFn>(vtbl[kSoftBodyUpdateBuffersOff     / sizeof(uintptr_t)]);
        VoidFn attach  = reinterpret_cast<VoidFn>(vtbl[kSoftBodyUpdateAttachmentsOff / sizeof(uintptr_t)]);
        VoidFn bounds  = reinterpret_cast<VoidFn>(vtbl[kSoftBodyUpdateBoundsOff      / sizeof(uintptr_t)]);
        attach (softBody);
        bounds (softBody);
        buffers(softBody);
    }

    SafetyHookInline shTick = {};
    int __fastcall Tick(void* self, void* edx, float deltaTime, int tickType)
    {
        void* softBody = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(self) + kSoftBodyMember);
        if (!softBody)
            return shTick.unsafe_fastcall<int>(self, edx, deltaTime, tickType);

        const int   n     = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(softBody) + kVertCountOff);
        void* const vBase = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(softBody) + kVertArrayOff);

        if (!vBase || n <= 0)
            return shTick.unsafe_fastcall<int>(self, edx, deltaTime, tickType);

        SbState& st = states[softBody];

        if (!st.initialized || st.nVerts != n)
        {
            st.nVerts = n;
            st.back.assign(n * 3, 0.0f);
            st.front.assign(n * 3, 0.0f);
            CaptureAll(vBase, n, st.back);
            RunOneSubstep(softBody);
            CaptureAll(vBase, n, st.front);
            st.initialized = true;
        }

        RestoreAll(vBase, n, st.front);

        for (int i = 0; i < gSubstepsThisFrame; ++i)
        {
            st.back = st.front;
            RunOneSubstep(softBody);
            CaptureAll(vBase, n, st.front);
        }

        LerpAll(vBase, n, st.back, st.front, gAlpha);

        SyncRenderToCurrentPositions(softBody);

        if (AActorTick)
            return AActorTick(self, edx, deltaTime, tickType);

        // Temporarily use a null SoftBody so AActor::Tick skips SoftBody updates
        *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(self) + kSoftBodyMember) = nullptr;
        int ret = shTick.unsafe_fastcall<int>(self, edx, deltaTime, tickType);
        *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(self) + kSoftBodyMember) = softBody;
        return ret;
    }
}

// Animated texture FPS fixes
namespace UTexture
{
    constexpr uintptr_t kMaxFrameRateOff = 0xA8;
    constexpr uintptr_t kAccumulatorOff  = 0xAC;

    constexpr float kStep = 1.0f / 30.0f;

    SafetyHookInline shTick = {};
    void __fastcall Tick(void* self, void* edx, float deltaSeconds)
    {
        const float maxFrameRate = *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(self) + kMaxFrameRateOff);

        if (maxFrameRate != 0.0f || !(deltaSeconds > 0.0f))
            return shTick.unsafe_fastcall(self, edx, deltaSeconds);

        float& accumulator = *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(self) + kAccumulatorOff);
        accumulator += deltaSeconds;

        if (accumulator >= kStep)
        {
            accumulator -= kStep;
            if (accumulator > kStep)
                accumulator = kStep;
            shTick.unsafe_fastcall(self, edx, deltaSeconds);
        }
    }
}

#if _DEBUG
SafetyHookInline shFindAxisName = {};
float* __fastcall FindAxisName(void* UInput, void* edx, void* AActor, const wchar_t* a3)
{
    auto ret = shFindAxisName.unsafe_fastcall<float*>(UInput, edx, AActor, a3);

    if (std::wstring_view(a3) == L"aMouseX")
    {
        return ret;
    }
    else if (std::wstring_view(a3) == L"aMouseY")
    {
        return ret;
    }

    return ret;
}
#endif

// Sam's suit and goggle lights are EGlow materials in ETexCharacter.Sam. Each one draws part of a face or body
// texture unlit in the scene (Material) and again into the glow buffer (GlowMaterial). Both are pointed at a copy of
// that texture where every texel keeps its brightness and takes the chosen hue, so the light and its glow match.
namespace SuitLights
{
    // Blacklist suit light colours at full brightness, in menu order (setting values 1..10)
    constexpr uint32_t kColors[] =
    {
        0x37FF4F, // Classic Green
        0xFFB137, // Topaz
        0xFF3737, // Voron Red
        0x3766FF, // Navy
        0xFF3795, // Pink
        0xB137FF, // Violet
        0xFFFFFF, // White
        0xF3FF37, // Gold
        0xFFB137, // Amber
        0x37E0FF, // Ghost Blue
    };

    // The original lights peak at about 80% brightness; lift them so the brightest texels reach the full colour
    constexpr float kIntensityGain = 1.25f;

    constexpr uintptr_t kObjectOuterOff      = 0x18;
    constexpr uintptr_t kModifierMaterialOff = 0x4C;
    constexpr uintptr_t kGlowMaterialOff     = 0x50;

    constexpr uintptr_t kTexFormatOff        = 0x4C;
    constexpr uintptr_t kTexUClampModeOff    = 0x4D;
    constexpr uintptr_t kTexVClampModeOff    = 0x4E;
    constexpr uintptr_t kTexUSizeOff         = 0x58;
    constexpr uintptr_t kTexVSizeOff         = 0x5C;
    constexpr uintptr_t kTexFlagsOff         = 0x90;
    constexpr uintptr_t kTexMipsOff          = 0xB0;
    constexpr uintptr_t kMipLazyLoaderOff    = 0x10;
    constexpr uintptr_t kMipLazyArchiveOff   = 0x14;
    constexpr uintptr_t kMipDataOff          = 0x1C;
    constexpr uintptr_t kMipDataNumOff       = 0x20;

    constexpr uint8_t TEXF_DXT1  = 3;
    constexpr uint8_t TEXF_RGBA8 = 5;
    constexpr uint8_t TEXF_DXT3  = 7;
    constexpr uint8_t TEXF_DXT5  = 8;

    // Upload the new data like UGameEngine::LoadTgaTexture does
    constexpr uint32_t kTexRealtimeFlags = 0x60;

    uint32_t gColor = 0;
    void* TextureClass = nullptr;
    void** GError = nullptr;
    int(__fastcall* IsA)(void* object, void* edx, void* cls) = nullptr;
    const wchar_t* (__fastcall* GetName)(void* object, void* edx) = nullptr;
    void* (__cdecl* GetTransientPackage)() = nullptr;
    void* (__cdecl* StaticConstructObject)(void* cls, void* outer, int name, uint32_t flags, void* objectTemplate, void* error, int subobjectRoot) = nullptr;
    void(__fastcall* AddToRoot)(void* object, void* edx) = nullptr;
    void(__fastcall* TextureInit)(void* texture, void* edx, int width, int height) = nullptr;
    void(__fastcall* TexturePostLoad)(void* texture, void* edx) = nullptr;

    std::unordered_map<std::wstring, void*> coloredBySource;
    std::unordered_set<void*> colored;

    // Lazy loader vtable: [0] Load, [1] Unload
    void CallMipLoader(uint8_t* mip, int index)
    {
        auto loader = mip + kMipLazyLoaderOff;
        (*reinterpret_cast<void(__fastcall***)(void*, void*)>(loader))[index](loader, nullptr);
    }

    bool LoadMipData(uint8_t* mip)
    {
        if (*reinterpret_cast<int*>(mip + kMipDataNumOff) != 0 || !*reinterpret_cast<void**>(mip + kMipLazyArchiveOff))
            return false;
        CallMipLoader(mip, 0);
        return true;
    }

    void DecodeColorBlock(const uint8_t* block, bool alwaysFourColors, uint32_t* out)
    {
        const uint32_t c0 = block[0] | (block[1] << 8);
        const uint32_t c1 = block[2] | (block[3] << 8);
        uint32_t r[4], g[4], b[4], a[4] = { 255, 255, 255, 255 };
        r[0] = (c0 >> 11) * 255 / 31; g[0] = ((c0 >> 5) & 63) * 255 / 63; b[0] = (c0 & 31) * 255 / 31;
        r[1] = (c1 >> 11) * 255 / 31; g[1] = ((c1 >> 5) & 63) * 255 / 63; b[1] = (c1 & 31) * 255 / 31;
        if (alwaysFourColors || c0 > c1)
        {
            r[2] = (2 * r[0] + r[1]) / 3; g[2] = (2 * g[0] + g[1]) / 3; b[2] = (2 * b[0] + b[1]) / 3;
            r[3] = (r[0] + 2 * r[1]) / 3; g[3] = (g[0] + 2 * g[1]) / 3; b[3] = (b[0] + 2 * b[1]) / 3;
        }
        else
        {
            r[2] = (r[0] + r[1]) / 2; g[2] = (g[0] + g[1]) / 2; b[2] = (b[0] + b[1]) / 2;
            r[3] = g[3] = b[3] = a[3] = 0;
        }
        const uint32_t bits = block[4] | (block[5] << 8) | (block[6] << 16) | (block[7] << 24);
        for (int i = 0; i < 16; i++)
        {
            const uint32_t index = (bits >> (2 * i)) & 3;
            out[i] = (a[index] << 24) | (r[index] << 16) | (g[index] << 8) | b[index];
        }
    }

    void DecodeAlphaBlock(const uint8_t* block, uint8_t format, uint32_t* out)
    {
        for (int i = 0; i < 16; i++)
        {
            uint32_t alpha = 0;
            if (format == TEXF_DXT3)
                alpha = ((block[i / 2] >> ((i & 1) * 4)) & 15) * 17;
            else
            {
                const uint32_t a0 = block[0], a1 = block[1];
                uint64_t bits = 0;
                for (int k = 0; k < 6; k++)
                    bits |= uint64_t(block[2 + k]) << (8 * k);
                const uint32_t index = (bits >> (3 * i)) & 7;
                if (index == 0)
                    alpha = a0;
                else if (index == 1)
                    alpha = a1;
                else if (a0 > a1)
                    alpha = ((8 - index) * a0 + (index - 1) * a1) / 7;
                else if (index < 6)
                    alpha = ((6 - index) * a0 + (index - 1) * a1) / 5;
                else
                    alpha = index == 6 ? 0 : 255;
            }
            out[i] = (out[i] & 0x00FFFFFF) | (alpha << 24);
        }
    }

    bool Decode(uint8_t format, const uint8_t* data, int dataSize, int width, int height, std::vector<uint32_t>& pixels)
    {
        pixels.assign(width * height, 0);
        if (format == TEXF_RGBA8)
        {
            if (dataSize < width * height * 4)
                return false;
            memcpy(pixels.data(), data, width * height * 4);
            return true;
        }

        if (format != TEXF_DXT1 && format != TEXF_DXT3 && format != TEXF_DXT5)
            return false;
        const int blockSize = format == TEXF_DXT1 ? 8 : 16;
        const int blocksX = (width + 3) / 4, blocksY = (height + 3) / 4;
        if (dataSize < blocksX * blocksY * blockSize)
            return false;

        for (int by = 0; by < blocksY; by++)
        {
            for (int bx = 0; bx < blocksX; bx++)
            {
                const uint8_t* block = data + (by * blocksX + bx) * blockSize;
                uint32_t texels[16];
                DecodeColorBlock(block + blockSize - 8, format != TEXF_DXT1, texels);
                if (format != TEXF_DXT1)
                    DecodeAlphaBlock(block, format, texels);
                for (int i = 0; i < 16; i++)
                {
                    const int x = bx * 4 + (i & 3), y = by * 4 + i / 4;
                    if (x < width && y < height)
                        pixels[y * width + x] = texels[i];
                }
            }
        }
        return true;
    }

    uint32_t Tint(uint32_t texel)
    {
        const uint32_t r = (texel >> 16) & 255, g = (texel >> 8) & 255, b = texel & 255;
        const float intensity = std::min(1.0f, std::max({ r, g, b }) / 255.0f * kIntensityGain);
        auto channel = [&](int shift) { return static_cast<uint32_t>(((gColor >> shift) & 255) * intensity + 0.5f) << shift; };
        return (texel & 0xFF000000) | channel(16) | channel(8) | channel(0);
    }

    void* MakeColoredCopy(uint8_t* source)
    {
        const std::wstring key = GetName(source, nullptr);
        if (auto it = coloredBySource.find(key); it != coloredBySource.end())
            return it->second;

        const uint8_t format = source[kTexFormatOff];
        const int width = *reinterpret_cast<int*>(source + kTexUSizeOff);
        const int height = *reinterpret_cast<int*>(source + kTexVSizeOff);
        auto mip = *reinterpret_cast<uint8_t**>(source + kTexMipsOff);
        if (!mip || width <= 0 || height <= 0)
            return nullptr;

        // The renderer streams the source data in and out on its own; leave it as it was found
        const bool loaded = LoadMipData(mip);
        std::vector<uint32_t> pixels;
        const bool decoded = Decode(format, *reinterpret_cast<uint8_t**>(mip + kMipDataOff), *reinterpret_cast<int*>(mip + kMipDataNumOff), width, height, pixels);
        if (loaded)
            CallMipLoader(mip, 1);
        if (!decoded)
            return nullptr;
        for (auto& texel : pixels)
            texel = Tint(texel);

        auto texture = static_cast<uint8_t*>(StaticConstructObject(TextureClass, GetTransientPackage(), 0, 0, nullptr, *GError, 0));
        texture[kTexFormatOff] = TEXF_RGBA8;
        texture[kTexUClampModeOff] = source[kTexUClampModeOff];
        texture[kTexVClampModeOff] = source[kTexVClampModeOff];
        TextureInit(texture, nullptr, width, height);
        TexturePostLoad(texture, nullptr);
        auto newMip = *reinterpret_cast<uint8_t**>(texture + kTexMipsOff);
        LoadMipData(newMip);
        memcpy(*reinterpret_cast<void**>(newMip + kMipDataOff), pixels.data(), pixels.size() * 4);
        *reinterpret_cast<uint32_t*>(texture + kTexFlagsOff) |= kTexRealtimeFlags;

        // Shared by every level that loads the same light texture
        AddToRoot(texture, nullptr);
        coloredBySource.emplace(key, texture);
        colored.insert(texture);
        return texture;
    }

    bool IsSamGlow(uint8_t* glow)
    {
        auto group = *reinterpret_cast<void**>(glow + kObjectOuterOff);
        auto package = group ? *reinterpret_cast<void**>(static_cast<uint8_t*>(group) + kObjectOuterOff) : nullptr;
        return package && _wcsicmp(GetName(group, nullptr), L"Sam") == 0 && _wcsicmp(GetName(package, nullptr), L"ETexCharacter") == 0;
    }

    void Recolor(uint8_t* glow)
    {
        auto& material = *reinterpret_cast<void**>(glow + kModifierMaterialOff);
        auto& glowMaterial = *reinterpret_cast<void**>(glow + kGlowMaterialOff);
        if ((!material || colored.contains(material)) && (!glowMaterial || colored.contains(glowMaterial)))
            return;
        if (!IsSamGlow(glow))
            return;

        for (void** slot : { &material, &glowMaterial })
        {
            if (*slot && !colored.contains(*slot) && IsA(*slot, nullptr, TextureClass))
            {
                if (auto copy = MakeColoredCopy(static_cast<uint8_t*>(*slot)))
                    *slot = copy;
            }
        }
    }

    // Called for every material D3DDrv sets up; returns the EGlow modifier of the material, if any
    SafetyHookInline shRetreiveGlowModifier = {};
    void* __cdecl RetreiveGlowModifier(void* material)
    {
        auto glow = shRetreiveGlowModifier.ccall<uint8_t*>(material);
        if (glow)
            Recolor(glow);
        return glow;
    }

    void Init()
    {
        const int choice = FixSettings().Int("BONUS.GogglesLightColor");
        if (choice <= 0 || choice > static_cast<int>(std::size(kColors)))
            return;

        // Normalise to full brightness so a dimmer table entry keeps its hue
        const uint32_t color = kColors[choice - 1];
        const uint32_t peak = std::max({ (color >> 16) & 255, (color >> 8) & 255, color & 255 });
        for (int shift : { 16, 8, 0 })
            gColor |= std::min(255u, ((color >> shift) & 255) * 255 / std::max(peak, 1u)) << shift;

        auto core = GetModuleHandle(L"Core");
        auto engine = GetModuleHandle(L"Engine");
        TextureClass = GetProcAddress(engine, "?PrivateStaticClass@UTexture@@0VUClass@@A");
        GError = reinterpret_cast<void**>(GetProcAddress(core, "?GError@@3PAVFOutputDeviceError@@A"));
        IsA = reinterpret_cast<decltype(IsA)>(GetProcAddress(core, "?IsA@UObject@@QBEHPAVUClass@@@Z"));
        GetName = reinterpret_cast<decltype(GetName)>(GetProcAddress(core, "?GetName@UObject@@QBEPBGXZ"));
        GetTransientPackage = reinterpret_cast<decltype(GetTransientPackage)>(GetProcAddress(core, "?GetTransientPackage@UObject@@SAPAVUPackage@@XZ"));
        StaticConstructObject = reinterpret_cast<decltype(StaticConstructObject)>(GetProcAddress(core, "?StaticConstructObject@UObject@@SAPAV1@PAVUClass@@PAV1@VFName@@K1PAVFOutputDevice@@H@Z"));
        AddToRoot = reinterpret_cast<decltype(AddToRoot)>(GetProcAddress(core, "?AddToRoot@UObject@@QAEXXZ"));
        TextureInit = reinterpret_cast<decltype(TextureInit)>(GetProcAddress(engine, "?Init@UTexture@@UAEXHH@Z"));
        TexturePostLoad = reinterpret_cast<decltype(TexturePostLoad)>(GetProcAddress(engine, "?PostLoad@UTexture@@UAEXXZ"));
        if (!TextureClass || !GError || !IsA || !GetName || !GetTransientPackage || !StaticConstructObject || !AddToRoot || !TextureInit || !TexturePostLoad)
            throw std::runtime_error("Suit light exports not found");

        shRetreiveGlowModifier = safetyhook::create_inline(GetProcAddress(engine, "?RetreiveGlowModifier@UEGlow@@SAPAV1@PAVUMaterial@@@Z"), RetreiveGlowModifier);
    }
}

export void InitEngine()
{
    auto publish = []()
    {
        static std::mutex mutex;
        std::lock_guard lock(mutex);
        auto& settings = FixSettings();
        const auto text = settings.Get("MAIN.FOVFactor");
        float factor = 1.0f;
        std::from_chars(text.data(), text.data() + text.size(), factor);
        GameplayFovFactor.store(std::isfinite(factor) ? factor : 1.0f);
        WidescreenScope.store(settings.Get("MAIN.ScopeWidescreenMode") == "1");
    };
    for (const char* key : { "MAIN.FOVFactor", "MAIN.ScopeWidescreenMode" })
        FixSettings().OnChange(key, publish);
    publish();

    auto pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "68 ? ? ? ? 50 8D 8C 24 ? ? ? ? FF 15 ? ? ? ? 8B C8 FF 15 ? ? ? ? 50 8D 4C 24 ? FF 15 ? ? ? ? 6A 00");
    a_sav = *pattern.get_first<const wchar_t*>(1);

    //HUD
    InitWidescreenHUD();

    SuitLights::Init();

    auto hudScaleRefs = hook::module_pattern(GetModuleHandle(L"Engine"), "D8 C9 D8 0D");
    if (hudScaleRefs.size() != 9)
        throw std::runtime_error("HUD-scale references not found");
    auto flt_104E9F78 = *hudScaleRefs.get(0).get<float*>(4);
    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), pattern_str(0xD8, 0xC9, 0xD8, 0x0D, to_bytes(flt_104E9F78)));
    if (pattern.size() != 4)
        throw std::runtime_error("HUD-scale signatures not found");
    for (size_t i = 0; i < 4; ++i)
    {
        injector::WriteMemory<float*>(pattern.get(i).get<float*>(4), &Screen.HUDScaleX, true); //(DWORD)Engine + 0x1E9F78
    }

    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "8B ? 94 00 00 00 E8");
    FCanvasUtil::DrawTile = (decltype(FCanvasUtil::DrawTile))injector::GetBranchDestination(pattern.count(1).get(0).get<uintptr_t>(6), true).as_int();

    injector::MakeCALL(pattern.count(1).get(0).get<uintptr_t>(6), FCanvasUtilDrawTileHook, true); //(uint32_t)Engine + 0xC8ECE

    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "8B ? 94 00 00 00 52 E8");
    if (pattern.size() != 2)
        throw std::runtime_error("HUD tile signatures not found");
    injector::MakeCALL(pattern.get(0).get<uint32_t>(7), FCanvasUtilDrawTileHook, true); //(uint32_t)Engine + 0xC9B7C
    injector::MakeCALL(pattern.get(1).get<uint32_t>(7), FCanvasUtilDrawTileHook, true); //(uint32_t)Engine + 0xC9DE1

    // Keep gameplay factors on the owned main camera and its matching projection helpers.
    SCGameplayCamera::fullNameSource = &UObject::GetFullName;
    const std::pair<const char*, int> cameraCallers[] =
    {
        { "8B 54 24 48 89 41 04 8B 44 24 3C 50 56 89 51 08 8D 4C 24 64 E8 ? ? ? ? 8B 56 34", 20 },
        { "89 6F 08 89 06 89 4E 04 8D 8C 24 48 01 00 00 89 56 08 8B 54 24 44 52 53 E8 ? ? ? ?", 24 },
        { "89 6F 08 89 06 89 4E 04 8D 8C 24 54 01 00 00 89 56 08 8B 54 24 60 52 53 E8 ? ? ? ?", 24 },
    };
    for (size_t i = 0; i < std::size(cameraCallers); ++i)
    {
        auto call = hook::module_pattern(GetModuleHandle(L"Engine"), cameraCallers[i].first).get_first<void>(cameraCallers[i].second);
        SCGameplayCamera::callers[i] = reinterpret_cast<uintptr_t>(call) + 5;
    }
#ifdef ASI_OVERLAY
    DeveloperOverlay::Init();
#endif

    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "8B CB 89 42 ? 89 72");
    static auto FCameraSceneNodeCtorHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        auto& fov = *(float*)(regs.ebx + 0x200);
        if (UObject::GetState(L"EchelonMainHUD") == L"s_Cinematic")
        {
            fov = SCCutscene::FOV(fov, Screen.fAspectRatio);
            return;
        }
        float factor = SCGameplayCamera::Factor(reinterpret_cast<void*>(regs.ebx), *reinterpret_cast<uintptr_t*>(regs.esp + 0x16C), GameplayFovFactor.load());
        // The factor widens up to 150 degrees across: on very wide screens anything wider breaks the picture up
        constexpr float kMaxFactorFOV = 150.0f;
        const float base = std::clamp(AdjustFOV(fov, Screen.fAspectRatio), 1.0f, 179.0f);
        fov = std::clamp(base * factor, 1.0f, std::max(base, kMaxFactorFOV));
    });

    // Resolution overrides
    static auto newSETRES = L"SETRES 000x000"; // Final video resolution switch to 640x480
    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "68 ? ? ? ? 8B 01 FF 10 68 00 00 80 3F");
    injector::WriteMemory<const wchar_t*>(pattern.get_first<const wchar_t*>(1), newSETRES, true);

    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "68 ? ? ? ? 50 FF D5 83 C4 08 85 C0 75 28 84 5E 58 74 23 8B 0D ? ? ? ? 8B 51 48 8B 42 30 8B 00 8D 48 30 A1 ? ? ? ? 8B 00 50 68 ? ? ? ? E9 1F 01 00 00");
    a640x480 = *pattern.get_first<const wchar_t*>(1);

    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "68 ? ? ? ? 50 FF D5 83 C4 08 85 C0 75 09");
    a800x600 = *pattern.get_first<const wchar_t*>(1);

    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "68 ? ? ? ? 50 FF D5 83 C4 08 85 C0 75 28 84 5E 58 74 23 8B 0D ? ? ? ? 8B 51 48 8B 42 30 8B 00 8D 48 30 A1 ? ? ? ? 8B 00 50 68 ? ? ? ? E9 AE 00 00 00");
    a1024x768 = *pattern.get_first<const wchar_t*>(1);

    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "68 ? ? ? ? 50 FF D5 83 C4 08 85 C0 75 25");
    a1280x1024 = *pattern.get_first<const wchar_t*>(1);

    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "68 ? ? ? ? 50 FF D5 83 C4 08 85 C0 8A 46 58");
    a1600x1200 = *pattern.get_first<const wchar_t*>(1);

    {
        injector::scoped_unprotect unprotect{ const_cast<wchar_t*>(a640x480), (ResList[0].second.size() + 1) * sizeof(wchar_t) };
        wcscpy_s(const_cast<wchar_t*>(a640x480), ResList[0].second.size() + 1, ResList[0].second.c_str());
    }

    {
        injector::scoped_unprotect unprotect{ const_cast<wchar_t*>(a800x600), (ResList[1].second.size() + 1) * sizeof(wchar_t) };
        wcscpy_s(const_cast<wchar_t*>(a800x600), ResList[1].second.size() + 1, ResList[1].second.c_str());
    }

    {
        injector::scoped_unprotect unprotect{ const_cast<wchar_t*>(a1024x768), (ResList[2].second.size() + 1) * sizeof(wchar_t) };
        wcscpy_s(const_cast<wchar_t*>(a1024x768), ResList[2].second.size() + 1, ResList[2].second.c_str());
    }

    {
        injector::scoped_unprotect unprotect{ const_cast<wchar_t*>(a1280x1024), (ResList[3].second.size() + 1) * sizeof(wchar_t) };
        wcscpy_s(const_cast<wchar_t*>(a1280x1024), ResList[3].second.size() + 1, ResList[3].second.c_str());
    }

    {
        injector::scoped_unprotect unprotect{ const_cast<wchar_t*>(a1600x1200), (ResList[4].second.size() + 1) * sizeof(wchar_t) };
        wcscpy_s(const_cast<wchar_t*>(a1600x1200), ResList[4].second.size() + 1, ResList[4].second.c_str());
    }

    // LOD
    if (!IsEnhanced())
    {
        pattern = find_module_pattern(GetModuleHandle(L"Engine"), "0F 84 ? ? ? ? 8B 47 24 8D 8C 24 90 00 00 00");
        injector::WriteMemory<uint16_t>(pattern.get_first<uint16_t>(0), 0xE990, true); // jz -> jmp
    }

    // Prevent fake backdrops from rendering in thermal vision
    pattern = find_module_pattern(GetModuleHandle(L"Engine"), "8B 44 24 2C 85 C0 0F 8E ? ? ? ? 8B 43 04 8B 48 34 8B 81 04 04 00 00 83 F8 05");
    static auto ThermalFakeBackdropHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        constexpr int32_t  REN_ThermalVision = 10;
        constexpr uint32_t PF_FakeBackdrop   = 0x00000080; // EPolyFlags::PF_FakeBackdrop

        uintptr_t sceneNode = regs.ebx; // FSceneNode*
        uintptr_t surf      = regs.edi; // FBspSurf*
        if (!sceneNode || !surf)
            return;

        uintptr_t viewport = *(uintptr_t*)(sceneNode + 0x04);
        if (!viewport)
            return;

        uintptr_t actor = *(uintptr_t*)(viewport + 0x34);
        if (!actor)
            return;

        int32_t  rendMap   = *(int32_t*)(actor + 0x404); // AActor::RendMap
        uint32_t polyFlags = *(uint32_t*)(surf + 0x04);  // FBspSurf::PolyFlags

        if (rendMap == REN_ThermalVision && (polyFlags & PF_FakeBackdrop))
            *(uint32_t*)(regs.esp + 0x2C) = 0;
    });

    // Fix thermal vision grain scaling at high resolutions
    static auto ThermalGrainScaleHeight = [](SafetyHookContext& regs)
    {
        float blended = (float)regs.eax + (480.0f - (float)regs.eax) * Screen.fGrainScale;
        regs.eax = (uint32_t)blended;
    };

    static auto ThermalGrainScaleWidth = [](SafetyHookContext& regs)
    {
        uint32_t height = *(uint32_t*)(regs.edx + 0x80); // UViewport screen height
        if (height == 0)
            return;

        uint32_t origWidth = regs.eax;
        uint32_t scaledWidth = (uint32_t)((uint64_t)origWidth * 480ull / height); // width * 480 / height
        if (scaledWidth < 1u)
            scaledWidth = 1u;

        float blended = (float)origWidth + ((float)scaledWidth - (float)origWidth) * Screen.fGrainScale;

        uint32_t eff = (uint32_t)blended;
        regs.eax = eff < 1u ? 1u : eff;
    };

    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "8B 82 80 00 00 00 99 F7 F9 8D 4C 24 30");
    if (pattern.size() != 2)
        throw std::runtime_error("Thermal-grain signatures not found");
    {
        static auto ThermalGrainHeightHook0 = safetyhook::create_mid(pattern.get(0).get<void>(0x06), ThermalGrainScaleHeight);
        static auto ThermalGrainWidthHook0  = safetyhook::create_mid(pattern.get(0).get<void>(0x3C), ThermalGrainScaleWidth);
    }
    {
        static auto ThermalGrainHeightHook1 = safetyhook::create_mid(pattern.get(1).get<void>(0x06), ThermalGrainScaleHeight);
        static auto ThermalGrainWidthHook1  = safetyhook::create_mid(pattern.get(1).get<void>(0x3C), ThermalGrainScaleWidth);
    }

    // Thermal vision noise grain FPS fix
    VisionNoiseGrain::Init();
    {
        // Noise grain TexMatrix random rotation (appFrand angle)
        auto patternAngle = hook::module_pattern(GetModuleHandle(L"Engine"), "89 4A 4C FF 15 ? ? ? ? A1");
        // Noise grain TexMatrix random UV offset (appFrand V/U)
        auto patternUV = hook::module_pattern(GetModuleHandle(L"Engine"), "D9 5C 24 28 FF 15 ? ? ? ? D8 4C 24 28 51 D9 1C 24 FF 15 ? ? ? ?");

        static constexpr float(__cdecl* kAngleFns[2])() = { VisionNoiseGrain::HeldFrand<2, 0>, VisionNoiseGrain::HeldFrand<3, 0> };
        static constexpr float(__cdecl* kVFns[2])()     = { VisionNoiseGrain::HeldFrand<2, 1>, VisionNoiseGrain::HeldFrand<3, 1> };
        static constexpr float(__cdecl* kUFns[2])()     = { VisionNoiseGrain::HeldFrand<2, 2>, VisionNoiseGrain::HeldFrand<3, 2> };

        if (patternAngle.size() != 2 || patternUV.size() != 2)
            throw std::runtime_error("Thermal-noise signatures not found");
        for (size_t i = 0; i < 2; ++i)
        {
            VisionNoiseGrain::RedirectCallSite(reinterpret_cast<uintptr_t>(patternAngle.get(i).get<void>(0x03)), kAngleFns[i]); // rotation angle
            VisionNoiseGrain::RedirectCallSite(reinterpret_cast<uintptr_t>(patternUV.get(i).get<void>(0x04)), kVFns[i]);        // V offset
            VisionNoiseGrain::RedirectCallSite(reinterpret_cast<uintptr_t>(patternUV.get(i).get<void>(0x12)), kUFns[i]);        // U offset
        }
    }

    if (bSkipIntro)
    {
        pattern = find_module_pattern(GetModuleHandle(L"Engine"), "75 ? A1 ? ? ? ? 85 C0 75 ? 68 00 00 80 3F");
        injector::WriteMemory<uint8_t>(pattern.get_first<uint8_t>(0), 0xEB, true); // jz -> jmp

        pattern = find_module_pattern(GetModuleHandle(L"Engine"), "75 ? 39 3D ? ? ? ? 75");
        injector::WriteMemory<uint8_t>(pattern.get_first<uint8_t>(0), 0xEB, true); // jz -> jmp
    }

    pattern = find_module_pattern(GetModuleHandle(L"Engine"), "8B 0D ? ? ? ? 56 8B 74 24 10");
    static auto VideoPlaybackStartHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (*(int32_t*)(regs.esp + 4) == 0 && *(int32_t*)(regs.esp + 8) == 0)
            bPlayingVideo = true;
        else
            bGadgetVideoIsPlaying = true;
    });

    pattern = find_module_pattern(GetModuleHandle(L"Engine"), "8B C1 56 8B 74 24 0C");
    static auto VideoPlaybackEndHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        bPlayingVideo = false;
        bGadgetVideoIsPlaying = false;
    });

    pattern = find_module_pattern(GetModuleHandle(L"Engine"), "8B 55 00 6A 01 8B CD FF 52 ? 6A 00");
    static auto PressStartToContinueHook1 = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        bPressStartToContinue = true;
    });

    pattern = find_module_pattern(GetModuleHandle(L"Engine"), "A1 ? ? ? ? 83 38 00 74 ? C7 85 B4 01 00 00 01 00 00 00");
    static auto PressStartToContinueHook2 = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        bPressStartToContinue = false;
    });

    if (bSkipPressStartToContinue)
    {
        pattern = find_module_pattern(GetModuleHandle(L"Engine"), "75 ? ? ? ? ? ? 8B CD FF 52 ? 6A 00");
        injector::WriteMemory<uint8_t>(pattern.get_first<uint8_t>(0), 0xEB, true); // jz -> jmp
    }

    UInput::GetKey = (decltype(UInput::GetKey))GetProcAddress(GetModuleHandle(L"Engine"), "?GetKey@UInput@@UAEEPBGH@Z");
    const auto engine = GetModuleHandleW(L"Engine.dll");
    UInput::FindKeyName = reinterpret_cast<decltype(UInput::FindKeyName)>(GetProcAddress(engine, "?FindKeyName@UInput@@UBEHPBGAAW4EInputKey@@@Z"));
    UInput::shSetKey = safetyhook::create_inline(GetProcAddress(engine, "?SetKey@UInput@@UAEXPBG0@Z"), UInput::SetKey);
    UInput::shProcess = safetyhook::create_inline(GetProcAddress(engine,
        "?Process@UInput@@UAEHAAVFOutputDevice@@W4EInputKey@@W4EInputAction@@HM@Z"), UInput::Process);
    UInput::shDirectAxis = safetyhook::create_inline(GetProcAddress(engine,
        "?DirectAxis@UInput@@UAEXW4EInputKey@@MM@Z"), UInput::DirectAxis);
    UInput::shExecInputCommands = safetyhook::create_inline(GetProcAddress(engine,
        "?ExecInputCommands@UInput@@MAEXPBGAAVFOutputDevice@@@Z"), UInput::ExecInputCommands);
    UInput::shInit = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"Engine"), "?Init@UInput@@UAEXPAVUViewport@@@Z"), UInput::Init);

    UGameEngine::shDisplaySplash = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"Engine"), "?DisplaySplash@UGameEngine@@UAEXH@Z"), UGameEngine::DisplaySplash);
    UGameEngine::shDisplaySplashProgress = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"Engine"), "?DisplaySplashProgress@UGameEngine@@UAEXM@Z"), UGameEngine::DisplaySplashProgress);
    UGameEngine::shTick = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"Engine"), "?Tick@UGameEngine@@UAEXM@Z"), UGameEngine::Tick);

    UCanvas::shSetClip = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"Engine"), "?SetClip@UCanvas@@UAEXMM@Z"), UCanvas::SetClip);

    UTexture::shTick = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"Engine"), "?Tick@UTexture@@UAEXM@Z"), UTexture::Tick);

    pattern = find_module_pattern(GetModuleHandle(L"Engine"), "8B 85 40 01 00 00 6A 00 8B 48 18");
    static auto UGameEngineLoadGameHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        UObject::objectStates.clear();
        UIntOverrides::ClearCache();
        UFloatOverrides::ClearCache();
        UByteOverrides::ClearCache();
        UNameOverrides::ClearCache();
        UObjectOverrides::ClearCache();
        UArrayOverrides::ClearCache();
        AESoftBodyActor::states.clear();
    });

    // Softbody FPS fixes
    {
        auto sbActorTick = find_module_pattern(GetModuleHandle(L"Engine"),
            "56 8B F1 8B 8E A8 02 00 00 85 C9 74 08 8B 01 FF 90 84 00 00 00");

        auto sbUpdate = find_module_pattern(GetModuleHandle(L"Engine"),
            "56 8B F1 57 8B 46 5C 8B 48 6C D9 81 5C 05 00 00 D8 15");

        {
            AESoftBodyActor::AActorTick = reinterpret_cast<AESoftBodyActor::AActorTickFn>(
                GetProcAddress(GetModuleHandle(L"Engine"), "?Tick@AActor@@UAEHMW4ELevelTick@@@Z"));

            AESoftBodyActor::shTick = safetyhook::create_inline(sbActorTick.get_first(), AESoftBodyActor::Tick);

            uintptr_t fld = reinterpret_cast<uintptr_t>(sbUpdate.get_first(10));
            injector::WriteMemory<uint8_t>(fld + 1, 0x05, true);
            injector::WriteMemory<uintptr_t>(fld + 2, reinterpret_cast<uintptr_t>(&AESoftBodyActor::fFrameDelta), true);

            uintptr_t clampLow = *sbUpdate.get_first<uintptr_t>(18);
            injector::WriteMemory<float>(clampLow, AESoftBodyActor::kMinDt, true);
        }
    }

    // Buffered shadows: the shadow buffer texture matrix puts the compared depth in 24-bit integer units (z * 16777215,
    // bias * -16777216), which only the hardware of the time understood. Current drivers compare in 0..1, so every
    // receiver ends up behind the stored depth. Use the same matrix in 0..1 units.
    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "D9 40 38 D8 0D ? ? ? ? D9 5C 24 34");
    static float fShadowBufferBiasScale = -1.0f;
    injector::WriteMemory<float*>(pattern.get_first<float*>(5), &fShadowBufferBiasScale, true);

    pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "DB 44 24 18 68 FF FF 7F 4B");
    injector::WriteMemory<float>(pattern.get_first<float>(5), 1.0f, true);

    #if _DEBUG
    shFindAxisName = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"Engine"), "?FindAxisName@UInput@@MBEPAMPAVAActor@@PBG@Z"), FindAxisName);
    #endif
}
