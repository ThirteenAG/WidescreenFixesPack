module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <LEDEffects.h>
#include <d3dx9.h>
#include <atomic>
#include <stdexcept>
#include "Shared/SplinterCell/PreferredAdapter.hpp"
#include "Shared/RainDroplets.hpp"

export module D3DDrv;

import ComVars;
import GUI;
import WidescreenHUD;
import Xidi;
import DeveloperOverlay;
import Movie;

namespace DeviceRecovery
{
    thread_local bool active = false;

    bool WaitForRetry(HWND window, ULONGLONG until)
    {
        while (IsWindow(window))
        {
            const auto now = GetTickCount64();
            if (now >= until)
                return true;
            MSG msg;
            if (!PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                if (MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(until - now), QS_ALLINPUT, MWMO_INPUTAVAILABLE) == WAIT_FAILED)
                    return false;
                continue;
            }
            if (msg.message == WM_QUIT)
            {
                PostQuitMessage(static_cast<int>(msg.wParam));
                return false;
            }
            if (msg.hwnd == window && (msg.message == WM_CLOSE ||
                (msg.message == WM_SYSCOMMAND && (msg.wParam & 0xFFF0) == SC_CLOSE)))
            {
                PostMessageW(window, msg.message, msg.wParam, msg.lParam);
                return false;
            }
            // There is no render device yet. The first successful Present will draw the client.
            if (msg.hwnd == window && msg.message == WM_PAINT)
                ValidateRect(window, nullptr);
            else
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        return false;
    }

    bool InFront(HWND window)
    {
        return GetForegroundWindow() == window && !IsIconic(window);
    }

    // A fullscreen device is only created for the window in front: each attempt for a window behind another one switches
    // the display mode and back, so repeated attempts made the screen flicker between the desktop and the game nonstop.
    // The window is asked to come to the front once and given up to 2 seconds before an attempt.
    void WaitForFront(HWND window)
    {
        if (!IsWindow(window) || InFront(window))
            return;
        if (IsIconic(window))
            ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
        const auto deadline = GetTickCount64() + 2000;
        active = true;
        while (!InFront(window))
        {
            const auto now = GetTickCount64();
            if (now >= deadline || !WaitForRetry(window, std::min(deadline, now + 50)))
                break;
        }
        active = false;
    }

    // The last failed creation: lost while another program holds the display in exclusive fullscreen
    HWND lostWindow = nullptr;

    bool Lost(HRESULT status)
    {
        return status == D3DERR_DEVICELOST || status == D3DERR_DEVICENOTRESET;
    }

    // A fullscreen retry only runs while the window is in front, a windowed one every 50 ms
    template <typename Create>
    void Retry(HWND window, HRESULT status, bool fullscreen, Create create)
    {
        const auto deadline = GetTickCount64() + 2000;
        active = true;
        while (Lost(status))
        {
            const auto now = GetTickCount64();
            if (now >= deadline || !WaitForRetry(window, std::min(deadline, now + 50)))
                break;
            if (fullscreen && !InFront(window))
                continue;
            status = create();
        }
        lostWindow = Lost(status) ? window : nullptr;
        active = false;
    }

    // Opening the game window tries every render device setting once and then uses the device unchecked. While the
    // display stays taken, the window waits half a second at a time and tries again.
    bool WaitToReopen()
    {
        if (!lostWindow)
            return false;
        active = true;
        const auto reopen = WaitForRetry(lostWindow, GetTickCount64() + 500);
        active = false;
        return reopen;
    }
}

export bool RecoveringDisplayDevice()
{
    return DeviceRecovery::active;
}

std::atomic<float> gVisibility{ 1.0f };
export int32_t gBlacklistIndicators = 0;
export FLTColor gColor = { 0 };
export uint32_t bLightSyncRGB;

// Ops Suit Light colours, in the order of the goggles light setting (0 keeps the game's own lights)
export constexpr std::array<uint32_t, 10> SuitLightColors =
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

// Sam's suit and goggle lights are the SCX_glow_materials of ESam_TEX. They draw the skin's diffuse texture, whose lenses
// are painted green, times an HSV colour: a surface pass added to the scene and a pass into the glow buffer.
// A colour multiply can't turn green texels red or blue, so with a chosen colour these draws use shaders that keep
// the texel's brightness and replace its hue.
using FGetHSVFn = float* (__cdecl*)(float* dest, uint32_t H, uint32_t S, uint32_t V);
FGetHSVFn FGetHSV = nullptr;
uint8_t*** NameEntries = nullptr;
const uint8_t* gSuitLight = nullptr;

const char* ObjectName(const uint8_t* object)
{
    auto entry = (*NameEntries)[*reinterpret_cast<const int32_t*>(object + 0x20)];
    return reinterpret_cast<const char*>(entry + 12);
}

// Every outfit has its own pair of lights in ESam_TEX: Sam_B_GLow / Sam_R_Glow (with mission variants), Sam_D_Binoc_Glow /
// Sam_D_Glow_Radio and SamC_Glow_Binoc / SamC_Glow_Radio. The beanie outfit of Bank and Seoul draws its goggles and suit lights
// with SamC_Glow_Radio alone.
bool IsSuitLight(const uint8_t* material)
{
    auto package = material;
    while (auto outer = *reinterpret_cast<const uint8_t* const*>(package + 0x18))
        package = outer;
    return _stricmp(ObjectName(package), "ESam_TEX") == 0;
}

void ApplyLightHsv(SafetyHookContext& regs, uintptr_t material, uintptr_t resume)
{
    if (reinterpret_cast<const uint8_t*>(material) != gSuitLight)
        return;

    const auto args = reinterpret_cast<const uint32_t*>(regs.esp);
    auto dest = reinterpret_cast<float*>(args[0]);
    if (gColor.empty())
    {
        FGetHSV(dest, args[1], args[2], args[3]);
    }
    else
    {
        const float brightness = static_cast<float>(args[3] & 0xFF) / 255.0f;
        dest[0] = gColor.R * brightness;
        dest[1] = gColor.G * brightness;
        dest[2] = gColor.B * brightness;
        dest[3] = 1.0f;
    }

    if (gBlacklistIndicators)
    {
        const float visibility = gVisibility.load(std::memory_order_relaxed);
        for (int i = 0; i < 4; i++)
            dest[i] *= visibility;
    }

    regs.eax = reinterpret_cast<uintptr_t>(dest);
    regs.eip = resume;
}

// The game's glow material shaders. Surface pass: tex t0; mul r0, t0, v0; mul_x4 r0, r0, c0.w
constexpr uint32_t SurfacePassShader[] = { 0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000005, 0x800F0000, 0xB0E40000, 0x90E40000,
    0x00000005, 0x820F0000, 0x80E40000, 0xA0FF0000, 0x0000FFFF };
// Glow buffer pass: tex t0; mul r0, t0, c0
constexpr uint32_t GlowPassShader[] = { 0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000005, 0x800F0000, 0xB0E40000, 0xA0E40000,
    0x0000FFFF };

// ps_2_0 replacements: hi/lo = max/min of the texel, peak = max of the colour, white = lo / 2 (the lens's hot core);
// rgb = colour * (hi - white) + white * peak, alpha = texel alpha * colour alpha. Surface pass: colour = v0, result * 4 * c0.w
constexpr uint32_t SurfacePassRecolor[] = { 0xFFFF0200, 0x05000051, 0xA00F0001, 0x3F000000, 0x40800000, 0x00000000, 0x00000000, 0x0200001F, 0x80000000,
    0x900F0000, 0x0200001F, 0x80000000, 0xB0030000, 0x0200001F, 0x90000000, 0xA00F0800, 0x03000042, 0x800F0000,
    0xB0E40000, 0xA0E40800, 0x0300000B, 0x80080001, 0x80550000, 0x80AA0000, 0x0300000B, 0x80080002, 0x80000000,
    0x80FF0001, 0x0300000A, 0x80010001, 0x80AA0000, 0x80550000, 0x0300000A, 0x80010002, 0x80000001, 0x80000000,
    0x03000005, 0x80080000, 0x80FF0000, 0x90FF0000, 0x04000004, 0x80010001, 0x80000002, 0xA1000001, 0x80FF0002,
    0x03000005, 0x80020001, 0x80000002, 0xA0000001, 0x0300000B, 0x80040001, 0x90550000, 0x90AA0000, 0x0300000B,
    0x80010002, 0x90000000, 0x80AA0001, 0x03000005, 0x80020001, 0x80550001, 0x80000002, 0x04000004, 0x80070000,
    0x90E40000, 0x80000001, 0x80550001, 0x02000001, 0x80020001, 0xA0550001, 0x03000005, 0x80010001, 0x80550001,
    0xA0FF0000, 0x03000005, 0x800F0000, 0x80E40000, 0x80000001, 0x02000001, 0x800F0800, 0x80E40000, 0x0000FFFF };
// Glow buffer pass: colour = c0
constexpr uint32_t GlowPassRecolor[] = { 0xFFFF0200, 0x05000051, 0xA00F0001, 0x3F000000, 0x00000000, 0x00000000, 0x00000000, 0x0200001F, 0x80000000,
    0xB0030000, 0x0200001F, 0x90000000, 0xA00F0800, 0x03000042, 0x800F0000, 0xB0E40000, 0xA0E40800, 0x0300000B,
    0x80080001, 0x80550000, 0x80AA0000, 0x0300000B, 0x80080002, 0x80000000, 0x80FF0001, 0x0300000A, 0x80010001,
    0x80AA0000, 0x80550000, 0x0300000A, 0x80010002, 0x80000001, 0x80000000, 0x03000005, 0x80080000, 0x80FF0000,
    0xA0FF0000, 0x04000004, 0x80010001, 0x80000002, 0xA1000001, 0x80FF0002, 0x03000005, 0x80020001, 0x80000002,
    0xA0000001, 0x0300000B, 0x80040001, 0xA0550000, 0xA0AA0000, 0x0300000B, 0x80010002, 0xA0000000, 0x80AA0001,
    0x03000005, 0x80020001, 0x80550001, 0x80000002, 0x04000004, 0x80070000, 0xA0E40000, 0x80000001, 0x80550001,
    0x02000001, 0x800F0800, 0x80E40000, 0x0000FFFF };

IDirect3DDevice9* RecolorDevice = nullptr;
IDirect3DPixelShader9* SurfacePassRecolorShader = nullptr;
IDirect3DPixelShader9* GlowPassRecolorShader = nullptr;

void ReleaseRecolorShaders()
{
    if (SurfacePassRecolorShader)
        SurfacePassRecolorShader->Release();
    if (GlowPassRecolorShader)
        GlowPassRecolorShader->Release();
    SurfacePassRecolorShader = nullptr;
    GlowPassRecolorShader = nullptr;
    RecolorDevice = nullptr;
}

IDirect3DPixelShader9* RecolorShader(IDirect3DDevice9* device, IDirect3DPixelShader9* shader)
{
    if (device != RecolorDevice)
    {
        ReleaseRecolorShaders();
        device->CreatePixelShader(reinterpret_cast<const DWORD*>(SurfacePassRecolor), &SurfacePassRecolorShader);
        device->CreatePixelShader(reinterpret_cast<const DWORD*>(GlowPassRecolor), &GlowPassRecolorShader);
        RecolorDevice = device;
    }

    uint32_t function[16]{};
    UINT size = 0;
    if (FAILED(shader->GetFunction(nullptr, &size)) || size > sizeof(function) || FAILED(shader->GetFunction(function, &size)))
        return nullptr;
    if (size == sizeof(SurfacePassShader) && std::memcmp(function, SurfacePassShader, size) == 0)
        return SurfacePassRecolorShader;
    if (size == sizeof(GlowPassShader) && std::memcmp(function, GlowPassShader, size) == 0)
        return GlowPassRecolorShader;
    return nullptr;
}

using DrawIndexedPrimitiveFn = HRESULT(__stdcall*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
DrawIndexedPrimitiveFn DrawIndexedPrimitiveOriginal = nullptr;
HRESULT __stdcall DrawIndexedPrimitiveHook(IDirect3DDevice9* device, D3DPRIMITIVETYPE type, INT baseVertex, UINT minIndex,
    UINT numVertices, UINT startIndex, UINT primitiveCount)
{
    IDirect3DPixelShader9* shader = nullptr;
    if (!gSuitLight || FAILED(device->GetPixelShader(&shader)) || !shader)
        return DrawIndexedPrimitiveOriginal(device, type, baseVertex, minIndex, numVertices, startIndex, primitiveCount);

    auto recolor = RecolorShader(device, shader);
    if (recolor)
        device->SetPixelShader(recolor);
    auto result = DrawIndexedPrimitiveOriginal(device, type, baseVertex, minIndex, numVertices, startIndex, primitiveCount);
    if (recolor)
        device->SetPixelShader(shader);
    shader->Release();
    return result;
}

// Draws a mesh section with an SCX_glow_material
SafetyHookInline shGlowMaterialDraw = {};
int __fastcall GlowMaterialDraw(uint8_t* renderer, void* edx, uint8_t* material, void* section)
{
    if (!gColor.empty() && !DrawIndexedPrimitiveOriginal)
    {
        auto device = *reinterpret_cast<IDirect3DDevice9**>(*reinterpret_cast<uint8_t**>(renderer + 0x1A4) + 0x4D3C);
        auto vtable = *reinterpret_cast<uintptr_t**>(device);
        DrawIndexedPrimitiveOriginal = reinterpret_cast<DrawIndexedPrimitiveFn>(vtable[82]);
        injector::WriteMemory(&vtable[82], &DrawIndexedPrimitiveHook, true);
    }

    gSuitLight = IsSuitLight(material) ? material : nullptr;
    auto result = shGlowMaterialDraw.unsafe_thiscall<int>(renderer, material, section);
    gSuitLight = nullptr;
    return result;
}

SafetyHookInline shsub_10C86280 = {};
int __fastcall sub_10C86280(int _this, void* edx, void* a2, int a3)
{
    static bool bOnce = false;

    if (!bOnce)
    {
        auto pDevice = *(IDirect3DDevice9**)(_this + 0x4D3C);
        IDirect3DSwapChain9* pSwapChain = nullptr;
        if (SUCCEEDED(pDevice->GetSwapChain(0, &pSwapChain)))
        {
            D3DPRESENT_PARAMETERS pp;
            if (SUCCEEDED(pSwapChain->GetPresentParameters(&pp)))
            {
                bIsWindowed = pp.Windowed;
                hGameWindow = pp.hDeviceWindow;
            }
            pSwapChain->Release();
        }
        bOnce = true;
    }

    //crashes
    //if (bIsWindowed)
    //{
    //    MSG msg;
    //    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE))
    //    {
    //        TranslateMessage(&msg);
    //        DispatchMessageA(&msg);
    //    }
    //}

    bPlayingVideo = true;
    auto ret = shsub_10C86280.unsafe_fastcall<int>(_this, edx, a2, a3);
    bPlayingVideo = false;
    return ret;
}

// UWindowsViewport::ResizeViewport set the resolution, in fullscreen or in a window
void OnResolutionChange(int32_t width, int32_t height, bool bFullscreen)
{
    if (width <= 0 || height <= 0 || (hGameWindow && IsIconic(hGameWindow)))
        return;

    const bool sizeChanged = width != Screen.Width || height != Screen.Height;
    bIsWindowed = !bFullscreen;
    Screen.Width = width;
    Screen.Height = height;
    Screen.fWidth = static_cast<float>(Screen.Width);
    Screen.fHeight = static_cast<float>(Screen.Height);
    Screen.fAspectRatio = (Screen.fWidth / Screen.fHeight);

    Screen.fHUDScaleX = (1.0f / Screen.fWidth * (Screen.fHeight / 480.0f)) * 2.0f;
    dword_1120B6BC = Screen.fHUDScaleX;
    Screen.fTextScaleX = ((4.0f / 3.0f) / Screen.fAspectRatio) * 2.0f;
    Screen.fHudOffset = Screen.fTextScaleX / 2.0f;
    Screen.nHudOffsetReal = static_cast<int32_t>(((480.0f * Screen.fAspectRatio) - 640.0f) / 2.0f);
    Screen.nScopeScale = static_cast<int32_t>(Screen.fWidth * (Screen.fAspectRatio / (4.0f / 3.0f)));


    // A repeated viewport notification must preserve the editor's size for the next start.
    if (sizeChanged && (bFullscreen || !bBorderless))
    {
        auto& settings = FixSettings();
        auto [DesktopResW, DesktopResH] = GetDesktopRes();
        if (Screen.Width != DesktopResW || Screen.Height != DesktopResH)
        {
            settings.Set("MAIN.ResX", std::to_string(Screen.Width));
            settings.Set("MAIN.ResY", std::to_string(Screen.Height));
        }
        else
        {
            settings.Set("MAIN.ResX", "0");
            settings.Set("MAIN.ResY", "0");
        }

        settings.Save();
    }

    RefreshHudConstraint();
}

void BeforePresent(SafetyHookContext& regs)
{
    UpdateXidiProfile();
    // No screen drops over the menus (the optic cable view is gameplay)
    RainDroplets::MenuOpen((CMenusManager::IsMainMenuDisplayed() && !CMenusManager::IsMenuDisplayed(Page::P_opticcable)) || bPluginsPageOpen);

    if ((CMenusManager::IsMainMenuDisplayed() && !CMenusManager::IsMenuDisplayed(Page::P_Briefing) &&
        !CMenusManager::IsMenuDisplayed(Page::P_LoadOut) && !CMenusManager::IsMenuDisplayed(Page::P_LoadOut2) &&
        !CMenusManager::IsMenuDisplayed(Page::P_CamControl) && !CMenusManager::IsMenuDisplayed(Page::P_Camera) &&
        !CMenusManager::IsMenuDisplayed(Page::P_opticcable) && !CMenusManager::IsMenuDisplayed(Page::P_MenuGameOver) &&
        (bIsInMenu && *bIsInMenu == 0)) || bQuickLoadingShown || bLoadingBarShown)
    {
        IDirect3DDevice9* pD3DDevice = (IDirect3DDevice9*)(regs.eax);

        const int W = Screen.Width;
        const int H = Screen.Height;

        constexpr float TARGET_ASPECT = 4.0f / 3.0f;

        float render_w = (float)W;
        float render_h = (float)H;

        // Fit 4:3 inside current resolution (letterbox or pillarbox)
        if ((float)W / (float)H > TARGET_ASPECT)
        {
            // Current screen is wider, pillarboxes on sides
            render_w = (float)H * TARGET_ASPECT;
        }
        else
        {
            // Current screen is taller or same, letterboxes top/bottom
            render_h = (float)W / TARGET_ASPECT;
        }

        // Center the render area
        const float x = ((float)W - render_w) * 0.5f;
        const float y = ((float)H - render_h) * 0.5f;

        const LONG left = (LONG)floor(x);
        const LONG right = (LONG)ceil(x + render_w);
        const LONG top = (LONG)floor(y);
        const LONG bottom = (LONG)ceil(y + render_h);

        const D3DCOLOR BLACK = D3DCOLOR_XRGB(0, 0, 0);

        // Left pillar
        if (left > 0)
        {
            D3DRECT r{ 0, 0, left, H };
            pD3DDevice->Clear(1, &r, D3DCLEAR_TARGET, BLACK, 1.0f, 0);
        }

        // Right pillar
        if (right < W)
        {
            D3DRECT r{ right, 0, W, H };
            pD3DDevice->Clear(1, &r, D3DCLEAR_TARGET, BLACK, 1.0f, 0);
        }

        // Top letterbox
        if (top > 0)
        {
            D3DRECT r{ 0, 0, W, top };
            pD3DDevice->Clear(1, &r, D3DCLEAR_TARGET, BLACK, 1.0f, 0);
        }

        // Bottom letterbox
        if (bottom < H)
        {
            D3DRECT r{ 0, bottom, W, H };
            pD3DDevice->Clear(1, &r, D3DCLEAR_TARGET, BLACK, 1.0f, 0);
        }

        // One-pixel safety overlap on right/bottom edges
        if (right < W)
        {
            D3DRECT r{ right - 1, 0, right, H };
            pD3DDevice->Clear(1, &r, D3DCLEAR_TARGET, BLACK, 1.0f, 0);
        }
        if (bottom < H)
        {
            D3DRECT r{ 0, bottom - 1, W, bottom };
            pD3DDevice->Clear(1, &r, D3DCLEAR_TARGET, BLACK, 1.0f, 0);
        }
    }
    DeveloperOverlay::Present(reinterpret_cast<IDirect3DDevice9*>(regs.eax));
}

export void InitD3DDrv()
{
    static std::atomic<int> movieMode{ 0 };
    ObserveFixSetting("MAIN.FMVWidescreenMode", asi_settings::detail::ParseInt, [](int value) { movieMode.store(value); });
    SCPreferredAdapter::Init(9);

    dword_1120B6BC.SetAddress(*hook::pattern("D9 1D ? ? ? ? 0F BF").count(1).get(0).get<float*>(2));
    dword_1120B6B0.SetAddress(*hook::pattern("8B 0D ? ? ? ? 85 C9 74 ? 8B 54 24 04 8B 82").count(1).get(0).get<uint32_t*>(2));
    auto pattern = hook::pattern("89 6B 58 89 7B 5C EB 0E");
    struct GetRes
    {
        void operator()(injector::reg_pack& regs)
        {
            *reinterpret_cast<uint32_t*>(regs.ebx + 0x58) = regs.ebp;
            *reinterpret_cast<uint32_t*>(regs.ebx + 0x5C) = regs.edi;
            OnResolutionChange(regs.ebp, regs.edi, true);
        }
    }; injector::MakeInline<GetRes>(pattern.get_first(0), pattern.get_first(6)); //<0x10CC622C, 0x10CC6232>

    pattern = hook::pattern("89 6B 50 89 7B 54 6A 00 68 00 10 00 00");
    struct GetResWindowed
    {
        void operator()(injector::reg_pack& regs)
        {
            *reinterpret_cast<uint32_t*>(regs.ebx + 0x50) = regs.ebp;
            *reinterpret_cast<uint32_t*>(regs.ebx + 0x54) = regs.edi;
            OnResolutionChange(regs.ebp, regs.edi, false);
        }
    }; injector::MakeInline<GetResWindowed>(pattern.get_first(0), pattern.get_first(6)); //<0x10CC623C, 0x10CC6242>

    // The movie quad receives pixel bounds and texture coordinates separately.
    pattern = hook::pattern("52 50 57 E8 ? ? ? ? 68 00 00 80 3F 68 00 00 80 3F 68 00 00 80 3F 68 00 00 80 3F 6A 2E 8B C8");
    static auto MovieFrameHook = safetyhook::create_mid(pattern.get_first(3), [](SafetyHookContext& regs)
    {
        auto movie = reinterpret_cast<const uint32_t*>(regs.esi);
        auto renderer = reinterpret_cast<const uint8_t*>(regs.edi);
        auto args = reinterpret_cast<float*>(regs.esp + sizeof(uint32_t));
        CTMovie::Rectangle rectangle{ args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7] };
        if (!CTMovie::Frame(rectangle, float(*reinterpret_cast<const int*>(renderer + 0x4898)),
            float(*reinterpret_cast<const int*>(renderer + 0x489C)), float(movie[0]), float(movie[1]), movieMode.load()))
            return;

        if (rectangle.left > 0.0f || rectangle.top > 0.0f)
        {
            auto device = *reinterpret_cast<IDirect3DDevice9* const*>(renderer + 0x4D3C);
            if (device)
                device->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
        }
        args[0] = rectangle.left;
        args[1] = rectangle.top;
        args[2] = rectangle.right;
        args[3] = rectangle.bottom;
        args[4] = rectangle.u0;
        args[5] = rectangle.v0;
        args[6] = rectangle.u1;
        args[7] = rectangle.v1;
    });

    pattern = hook::pattern("8B 44 24 04 81 EC 84 00 00 00 56");
    shsub_10C86280 = safetyhook::create_inline(pattern.get_first(0), sub_10C86280);

    // Both native SetRes paths assume creation succeeded. Return through their own failure epilogues.
    pattern = hook::pattern("FF 50 24 5F 5E 5D 5B C2 08 00");
    static const auto creationReturn = reinterpret_cast<uintptr_t>(pattern.get_first(3));
    // UD3DRenderDevice's device creation(parameters, window): before the first attempt, see DeviceRecovery::Retry
    pattern = hook::pattern("FF 15 ? ? ? ? 8B 54 24 14 8B 86 40 4D 00 00 8B 08 8D 9E 3C 4D 00 00");
    static auto BeforeCreateDeviceHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
    {
        auto parameters = *reinterpret_cast<D3DPRESENT_PARAMETERS**>(regs.esp + 0x14);
        if (!parameters->Windowed)
            DeviceRecovery::WaitForFront(reinterpret_cast<HWND>(regs.ebp));
    });

    pattern = hook::pattern("FF 51 40 8B 86 44 4D 00 00 33 DB 83 F8 02");
    static auto CreateDeviceHook = safetyhook::create_mid(pattern.get_first(3), [](SafetyHookContext& regs)
    {
        auto device = reinterpret_cast<IDirect3DDevice9**>(regs.esi + 0x4D3C);
        DeviceRecovery::lostWindow = nullptr;
        if (*device)
            return;

        auto d3d = *reinterpret_cast<IDirect3D9**>(regs.esi + 0x4D40);
        auto adapter = *reinterpret_cast<UINT*>(regs.esi + 0x46AC);
        auto window = reinterpret_cast<HWND>(regs.ebp);
        auto parameters = *reinterpret_cast<D3DPRESENT_PARAMETERS**>(regs.esp + 0x14);
        DeviceRecovery::Retry(window, static_cast<HRESULT>(regs.eax), !parameters->Windowed, [&]()
        {
            auto result = d3d->CreateDevice(adapter, D3DDEVTYPE_HAL, window,
                D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_PUREDEVICE, parameters, device);
            if (FAILED(result))
                result = d3d->CreateDevice(adapter, D3DDEVTYPE_HAL, window, D3DCREATE_SOFTWARE_VERTEXPROCESSING, parameters, device);
            return result;
        });
        if (!*device)
            regs.eip = creationReturn;
    });

    // The frame start creates a missing device, or resets a lost one, with SetRes and uses it unchecked. While another
    // program holds the display, creation fails; the frame is skipped as for a lost device and the next one tries again.
    pattern = hook::pattern("FF 50 68 E9 ? ? ? ? 5F 5E 5D 33 C0 5B 83 C4 18 C2 0C 00");
    static const auto skipFrame = reinterpret_cast<uintptr_t>(pattern.get_first(8));
    static auto ResetDeviceHook = safetyhook::create_mid(pattern.get_first(3), [](SafetyHookContext& regs)
    {
        if (!*reinterpret_cast<IDirect3DDevice9**>(regs.esi + 0x4D3C))
            regs.eip = skipFrame;
    });
    pattern = hook::pattern("8B 86 3C 4D 00 00 8B 10 50 FF 52 0C 85 C0");
    static auto MissingDeviceHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (!*reinterpret_cast<IDirect3DDevice9**>(regs.esi + 0x4D3C))
            regs.eip = skipFrame;
    });

    pattern = hook::pattern("8B 5C 24 3C 8B 46 60 85 C0 0F 85 ? ? ? ? 68");
    static const auto openRenderDevice = reinterpret_cast<uintptr_t>(pattern.get_first());
    pattern = hook::pattern("8A 8E 04 02 00 00 A1 ? ? ? ? 80 E1 01 F6 D9 1B C9 83 C1 06");
    static auto OpenWindowHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (!*reinterpret_cast<void**>(regs.esi + 0x60) && DeviceRecovery::WaitToReopen())
            regs.eip = openRenderDevice;
    });

    pattern = hook::pattern("5F 5D 5B 33 C0 5E 81 C4 80 00 00 00 C2 14 00");
    static const auto setResFailure = reinterpret_cast<uintptr_t>(pattern.get_first());
    pattern = hook::pattern("50 68 ? ? ? ? 8B CE E8 ? ? ? ? 68 00 00 03 00");
    static auto setResResult = safetyhook::create_mid(pattern.get_first(13), [](SafetyHookContext& regs)
    {
        if (!*reinterpret_cast<IDirect3DDevice9**>(regs.esi + 0x4D3C))
            regs.eip = setResFailure;
    });
    pattern = hook::pattern("5F 5D 5E 33 C0 5B 83 C4 68 C2 14 00 83 F8 FF");
    static const auto alternateFailure = reinterpret_cast<uintptr_t>(pattern.get_first());
    pattern = hook::pattern("50 8D 86 FC 4C 00 00 50 8B CE E8 ? ? ? ? 68 00 00 03 00");
    static auto alternateResult = safetyhook::create_mid(pattern.get_first(15), [](SafetyHookContext& regs)
    {
        if (!*reinterpret_cast<IDirect3DDevice9**>(regs.esi + 0x4D3C))
            regs.eip = alternateFailure;
    });

    // Every place the game releases its device (SetRes, a failed Reset, exit). References held here would keep the old
    // device alive, and a fullscreen one keeps the display, so the new fullscreen device couldn't be created.
    pattern = hook::pattern("8B 08 50 FF 51 08 C7 86 3C 4D 00 00 00 00 00 00");
    static std::array<SafetyHookMid, 4> ReleaseDeviceHooks;
    for (size_t i = 0; i < ReleaseDeviceHooks.size(); i++)
    {
        ReleaseDeviceHooks[i] = safetyhook::create_mid(pattern.count(4).get(i).get<void>(0), [](SafetyHookContext& regs)
        {
            auto device = reinterpret_cast<IDirect3DDevice9*>(regs.eax);
            if (device == RecolorDevice)
                ReleaseRecolorShaders();
            DeveloperOverlay::ReleaseDevice(device);
        });
    }

    // Shadow Quality picks 512, 1024 or 2048; the override replaces the size for every quality level.
    // The shadow map, its colour buffer, viewport and depth bias all read the size stored here.
    if (nShadowMapResolution > 0)
    {
        auto pattern = hook::pattern("8B 44 24 04 8B 54 24 08 89 81 BC 4C 00 00 89 91 C0 4C 00 00 C2 08 00");
        static auto ShadowMapSizeHook = safetyhook::create_mid(pattern.get_first(8), [](SafetyHookContext& regs)
        {
            regs.eax = nShadowMapResolution;
            regs.edx = nShadowMapResolution;
        });
    }

    if (bHardShadows)
    {
        // Shader Model 2.0 and 3.0 (also with High Quality Shadows) mix the sharp screen-space shadow
        // with a blurred copy by saturate(scale / (depth + bias) + offset); zero scale and offset keep it sharp.
        // The blur keeps the average darkness, so the sharp shadow is as dark as the soft one.
        // Shader Model 1.1 is left alone: its blur pyramid adds light to the shadows, so they would get darker.
        auto pattern = hook::pattern("C7 86 C8 07 00 00 9A 99 99 BE 89 8E CC 07 00 00");
        static auto ShadowBlurMixHook = safetyhook::create_mid(pattern.get_first(10), [](SafetyHookContext& regs)
        {
            *reinterpret_cast<float*>(regs.esi + 0x7C4) = 0.0f;
            *reinterpret_cast<float*>(regs.esi + 0x7C8) = 0.0f;
        });
    }

    // Goggles light colour
    if (!gColor.empty() || gBlacklistIndicators || bLightSyncRGB)
    {
        pattern = hook::pattern("8B 49 20 8B 15 ? ? ? ? 8B 0C 8A");
        NameEntries = *pattern.get_first<uint8_t***>(5);

        pattern = hook::pattern("81 EC F4 00 00 00 53 55 8B E9 83 7D 50 0B 56 8B B5 A4 01 00 00");
        shGlowMaterialDraw = safetyhook::create_inline(pattern.get_first(), GlowMaterialDraw);

        // The glow material's colour: surface pass with and without a projector, glow buffer pass
        pattern = hook::pattern("33 D2 8A 53 62 8D 4C 24 ? 50 33 C0 8A 43 61 52 50 51 E8 ? ? ? ? 8B 8E ? ? ? ? 8B 11 83 C4 10 BF 01 00 00 00");
        auto projected = pattern.get_first<uint8_t>(18);
        FGetHSV = reinterpret_cast<FGetHSVFn>(injector::GetBranchDestination(projected).as_int());
        static const auto projectedResume = reinterpret_cast<uintptr_t>(projected) + 5;
        static auto projectedHook = safetyhook::create_mid(projected, [](SafetyHookContext& regs)
        {
            ApplyLightHsv(regs, regs.ebx, projectedResume);
        });

        pattern = hook::pattern("33 D2 8A 53 62 8D 4C 24 ? 50 33 C0 8A 43 61 52 50 51 E8 ? ? ? ? 8B 8E ? ? ? ? 8B 11 83 C4 10 6A 01 50 6A 14 51");
        auto surface = pattern.get_first<uint8_t>(18);
        static const auto surfaceResume = reinterpret_cast<uintptr_t>(surface) + 5;
        static auto surfaceHook = safetyhook::create_mid(surface, [](SafetyHookContext& regs)
        {
            ApplyLightHsv(regs, regs.ebx, surfaceResume);
        });

        pattern = hook::pattern("33 D2 8A 55 62 33 C0 8A 45 61 68 FF 00 00 00 8D 4C 24 ? 52 50 51 E8 ? ? ? ? 8B 45 48 83 C4 10");
        auto glow = pattern.get_first<uint8_t>(22);
        static const auto glowResume = reinterpret_cast<uintptr_t>(glow) + 5;
        static auto glowHook = safetyhook::create_mid(glow, [](SafetyHookContext& regs)
        {
            ApplyLightHsv(regs, regs.ebp, glowResume);
        });
        if (!shGlowMaterialDraw || !projectedHook || !surfaceHook || !glowHook)
            throw std::runtime_error("Light color hooks unavailable");

        // Sample the native visibility before the HUD converts it to a pixel position.
        pattern = hook::pattern("D9 44 24 24 D8 15 ? ? ? ? DF E0 F6 C4 01 75 0A DD D8 D9 05");
        static const float maxVisibility = **pattern.get_first<const float*>(6);
        static auto VisibilityHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            const auto nativeVisibility = *reinterpret_cast<const float*>(regs.esp + 0x24);
            const auto visibility = std::clamp(nativeVisibility / maxVisibility, 0.0f, 1.0f);
            gVisibility.store(gBlacklistIndicators == 2 ? visibility : 1.0f - visibility, std::memory_order_relaxed);
        });
        if (!VisibilityHook)
            throw std::runtime_error("Visibility hook unavailable");

        if (bLightSyncRGB)
        {
            LEDEffects::Inject([]()
            {
                static float fPlayerVisibility = gVisibility.load(std::memory_order_relaxed);
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                auto gVisCmp = static_cast<float>(static_cast<int>(gVisibility.load(std::memory_order_relaxed) * 10.0f)) / 10.0f;
                auto fPlVisCmp = static_cast<float>(static_cast<int>(fPlayerVisibility * 10.0f)) / 10.0f;

                if (fPlVisCmp > gVisCmp)
                    fPlayerVisibility -= 0.05f;
                else if (fPlVisCmp < gVisCmp)
                    fPlayerVisibility += 0.05f;

                fPlayerVisibility = std::clamp(fPlayerVisibility, 0.0f, 1.0f);

                const auto color = gColor.empty() ? FLTColor(0x01FF01) : gColor;
                auto [R, G, B] = LEDEffects::RGBtoPercent(color.R * 255.0f, color.G * 255.0f, color.B * 255.0f, fPlayerVisibility);

                LEDEffects::SetLighting(R, G, B, false, false, true);
            });
        }
    }

    pattern = hook::pattern("8B 10 55 55 55 55");
    static auto FullscreenPresentHook = safetyhook::create_mid(pattern.get_first(), BeforePresent);

    pattern = hook::pattern("8B 86 3C 4D 00 00 8B 08 55 53 74 ? 8D 54 24 18 52 52 50 FF 51 44");
    static auto WindowedPresentHook = safetyhook::create_mid(pattern.get_first(6), BeforePresent);

}
