module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Resolution;

import ComVars;
import PostFX;

using FEString = void;

struct Res
{
    int width;
    int height;
    int refreshRate;
};

std::vector<Res> ResList;
std::unordered_map<int, std::string> ResListText;
std::vector<int> ResListHashes;
std::vector<int> dwSupportedResolutionsArray;
std::vector<int> dwSupportedRefreshRateArray;
int cachedWidth = 0, cachedHeight = 0;

// Resizable window: the back buffer follows the window's client size until a resolution is picked in the menu
int WindowWidth = 0, WindowHeight = 0;      // 0: the racing resolution
int BufferWidth = 0, BufferHeight = 0;      // the size of the last device reset
bool InSizeMove = false;
bool WindowResetRequested = false;         // a reset to the window's size waits for the next frame
uint8_t* ResetPending = nullptr;            // the game resets the device with the racing resolution at the next frame

namespace DALOptions
{
    SafetyHookInline shIncScreenRes = {};
    void __fastcall IncScreenRes(void* _this, void* edx, int a2, int actionId)
    {
        int* pCurrentIndex = reinterpret_cast<int*>(*reinterpret_cast<uintptr_t*>(*pOptions) + 108);
        int currentIndex = *pCurrentIndex;

        constexpr int kDecrementAction = 0x9120409E;
        constexpr int kIncrementAction = 0xB5971BF1;

        int delta = 0;
        bool shouldChangeIndex = false;

        if (actionId == kDecrementAction)
        {
            delta = -1;
            shouldChangeIndex = true;
        }
        else if (actionId == kIncrementAction)
        {
            delta = 1;
            shouldChangeIndex = true;
        }

        if (shouldChangeIndex)
        {
            int kNumResolutions = (int)ResList.size();

            do
            {
                currentIndex += delta;

                if (currentIndex < 0)
                    currentIndex = kNumResolutions - 1;
                else if (currentIndex >= kNumResolutions)
                    currentIndex = 0;
            } while (!dwSupportedResolutionsArray[currentIndex]);

            *pCurrentIndex = currentIndex;
        }

        reinterpret_cast<uint8_t*>(_this)[42] = 1;
        uintptr_t* vtable = *reinterpret_cast<uintptr_t**>(_this);

        using NotifyFn = void (__thiscall*)(void* _this, int actionId);
        NotifyFn notifyChanged = reinterpret_cast<NotifyFn>(vtable[14]);
        notifyChanged(_this, actionId);

        using UpdateFn = void(__thiscall*)(void* _this);
        UpdateFn update = reinterpret_cast<UpdateFn>(vtable[3]);
        update(_this);
    }
}

void __stdcall GetResolution(int* outWidth, int* outHeight)
{
    if (!outWidth || !outHeight)
        return;

    if (WindowWidth > 0 && WindowHeight > 0)
    {
        *outWidth = WindowWidth;
        *outHeight = WindowHeight;
    }
    else if (g_RacingResolution < 0 || g_RacingResolution >= (int)ResList.size())
    {
        auto desktopRes = GetDesktopRes();
        *outWidth = std::get<0>(desktopRes);
        *outHeight = std::get<1>(desktopRes);
    }
    else
    {
        *outWidth = ResList[g_RacingResolution].width;
        *outHeight = ResList[g_RacingResolution].height;
    }
}

SafetyHookInline shsub_6C27D0 = {};
void __stdcall GetRacingResolution(int* outWidth, int* outHeight)
{
    GetResolution(outWidth, outHeight);
    BufferWidth = *outWidth;
    BufferHeight = *outHeight;
    cachedWidth = *outWidth;
    cachedHeight = *outHeight;
    onResChange().executeAll(*outWidth, *outHeight);
}

SafetyHookInline shsub_6C28B0 = {};
void __stdcall sub_6C28B0(int* outWidth, int* outHeight)
{
    return GetRacingResolution(outWidth, outHeight);
}

SafetyHookInline shSetDefaultVideoOptions = {};
void __cdecl SetDefaultVideoOptions()
{
    int racingResolution = g_RacingResolution;
    shSetDefaultVideoOptions.unsafe_ccall();
    g_RacingResolution = racingResolution;
}

SafetyHookInline shGetLocalizedString = {};
char* __cdecl GetLocalizedString(int hash)
{
    return shGetLocalizedString.unsafe_ccall<char*>(hash);
}

SafetyHookInline shGetLocalizedWideString = {};
char __cdecl GetLocalizedWideString(wchar_t* out, int size, int hash)
{
    auto ret = shGetLocalizedWideString.unsafe_ccall<char>(out, size, hash);

    if (!ret)
    {
        if (auto it = ResListText.find(hash); it != ResListText.end())
        {
            std::wstring ws(it->second.begin(), it->second.end());
            wcscpy_s(out, std::min(size, int(ws.size()) + 1), ws.c_str());
            return 1;
        }
    }

    return ret;
}

SafetyHookInline shsub_6DB0D0 = {};
void __cdecl sub_6DB0D0()
{
    shsub_6DB0D0.unsafe_ccall();

    if (dwWindowedMode)
    {
        int Width, Height;
        GetRacingResolution(&Width, &Height);

        WindowedModeWrapper::GameHWND = hWnd;
        // The buffer took the window's size: the window stays where the player put it
        if (WindowWidth > 0)
        {
            GetWindowRect(hWnd, WindowRect.get_ptr());
            return;
        }

        auto monitor = WindowedModeWrapper::WindowMonitor();
        int deskW = monitor.rcMonitor.right - monitor.rcMonitor.left;
        int deskH = monitor.rcMonitor.bottom - monitor.rcMonitor.top;
        int windowW = Width;
        int windowH = Height;
        int left, top;

        LONG style = GetWindowLong(hWnd, GWL_STYLE);
        LONG exStyle = GetWindowLong(hWnd, GWL_EXSTYLE);

        if (style & WS_CAPTION)
        {
            // Expand outer size so client rect = Width x Height
            RECT rect = { 0, 0, Width, Height };
            WindowedModeWrapper::AdjustFrame(&rect, style, FALSE, exStyle);
            windowW = rect.right - rect.left;
            windowH = rect.bottom - rect.top;

            // Center by client area
            left = monitor.rcMonitor.left + (deskW - Width) / 2 + rect.left;
            top = monitor.rcMonitor.top + (deskH - Height) / 2 + rect.top;
        }
        else
        {
            left = monitor.rcMonitor.left + (deskW - windowW) / 2;
            top = monitor.rcMonitor.top + (deskH - windowH) / 2;
        }

        WindowRect->left = left;
        WindowRect->top = top;
        WindowRect->right = left + windowW;
        WindowRect->bottom = top + windowH;

        SetWindowPos(hWnd, HWND_NOTOPMOST, WindowRect->left, WindowRect->top, WindowRect->right - WindowRect->left, WindowRect->bottom - WindowRect->top, SWP_SHOWWINDOW);
    }
}

// A resized resizable window: the device is reset to its client size
void FollowWindow(HWND window)
{
    if (!WindowedModeWrapper::bEnableWindowResize || !ResetPending || !Direct3DDevice.get() || IsIconic(window))
        return;
    RECT client{};
    if (!GetClientRect(window, &client) || client.right <= 0 || client.bottom <= 0)
        return;
    if (client.right == BufferWidth && client.bottom == BufferHeight)
        return;
    WindowWidth = client.right;
    WindowHeight = client.bottom;
    WindowResetRequested = true;
}

SafetyHookInline shWndProc = {};
LRESULT __stdcall WndProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    LRESULT result = 0;
    if (DeveloperOverlay::Message(hWnd, Msg, wParam, lParam, result))
        return result;
    onWindowMessage().executeAll(hWnd, Msg, wParam, lParam);

    switch (Msg)
    {
        case WM_ACTIVATE:
        {
            // The game pauses its sound here when the window loses focus
            if (LOWORD(wParam) == WA_INACTIVE && !FixSettings().Bool("MAIN.PauseOnFocusLoss"))
                return DefWindowProc(hWnd, Msg, wParam, lParam);
        }
        break;
        case WM_SYSKEYDOWN:
        {
            if (dwWindowedMode && wParam == VK_MENU)
                return 0;
        }
        break;
        case WM_SETCURSOR:
        {
            if (dwWindowedMode && LOWORD(lParam) != HTCLIENT)
                return DefWindowProc(hWnd, Msg, wParam, lParam);
        }
        break;
        case WM_SIZE:
        {
            // Minimizing reports a zero size
            if (wParam != SIZE_MINIMIZED && LOWORD(lParam) > 0 && HIWORD(lParam) > 0)
            {
                cachedWidth = LOWORD(lParam);
                cachedHeight = HIWORD(lParam);
                onResChange().executeAll(cachedWidth, cachedHeight);
                // Maximize and restore; dragging the border waits for its end
                if (!InSizeMove)
                    FollowWindow(hWnd);
            }
        }
        break;
        case WM_ENTERSIZEMOVE:
            InSizeMove = true;
            break;
        case WM_EXITSIZEMOVE:
            InSizeMove = false;
            FollowWindow(hWnd);
            break;
    }

    return shWndProc.unsafe_stdcall<LRESULT>(hWnd, Msg, wParam, lParam);
}

export std::pair<int, int> GetRes()
{
    return { cachedWidth, cachedHeight };
}

export float GetAspectRatio()
{
    auto [Width, Height] = GetRes();
    if (Width <= 0 || Height <= 0)
        return 16.0f / 9.0f;
    return static_cast<float>(Width) / static_cast<float>(Height);
}

class Resolution
{
public:
    Resolution()
    {
        WFP::onInitEvent() += []()
        {
            for (const auto& res : GetResolutionsList(false))
            {
                auto [width, height, refresh] = res;
                ResList.push_back({ width, height, refresh });
                auto label = std::format("{}x{}", width, height);
                auto hash = bStringHash(std::format("OPT_VO_PC_RES_{}X{}", width, height).c_str());
                ResListText[hash] = label;
                ResListHashes.push_back(hash);
                dwSupportedResolutionsArray.push_back(1);
                dwSupportedRefreshRateArray.push_back(refresh);
            }

            auto pattern = hook::pattern("89 1D ? ? ? ? 89 1D ? ? ? ? 89 1D ? ? ? ? 89 1D ? ? ? ? 89 1D ? ? ? ? 89 1D ? ? ? ? 89 1D ? ? ? ? 89 1D ? ? ? ? 89 1D ? ? ? ? 89 1D ? ? ? ? 89 1D ? ? ? ? 89 1D");
            auto pSupportedResolutionsArray = *pattern.get_first<void*>(2);
            auto pSupportedRefreshRateArray = *pattern.get_first<void*>(8);

            pattern = hook::pattern("8B 1C 85 ? ? ? ? 85 DB");
            injector::AdjustPointer(pattern.get_first(), dwSupportedResolutionsArray.data(), pSupportedResolutionsArray, pSupportedResolutionsArray);

            pattern = hook::pattern("8B 0C 85 ? ? ? ? 85 C9 75 ? 85 C0");
            injector::AdjustPointer(pattern.get_first(), dwSupportedResolutionsArray.data(), pSupportedResolutionsArray, pSupportedResolutionsArray);

            pattern = hook::pattern("8B 0C 85 ? ? ? ? 85 C9 75 ? 48");
            injector::AdjustPointer(pattern.get_first(), dwSupportedResolutionsArray.data(), pSupportedResolutionsArray, pSupportedResolutionsArray);

            pattern = hook::pattern("8B 0C 85 ? ? ? ? 8B 54 24 ? ? ? C2");
            injector::AdjustPointer(pattern.count_hint(2).get(0).get<void*>(), dwSupportedRefreshRateArray.data(), pSupportedRefreshRateArray, pSupportedRefreshRateArray);
            injector::AdjustPointer(pattern.count_hint(2).get(1).get<void*>(), dwSupportedRefreshRateArray.data(), pSupportedRefreshRateArray, pSupportedRefreshRateArray);

            pattern = hook::pattern("8B 04 95 ? ? ? ? 8B 4C 24 ? 8B 54 24 ? 50 51 52 E8 ? ? ? ? 83 C4 ? 33 FF");
            injector::AdjustPointer(pattern.get_first(), dwSupportedRefreshRateArray.data(), pSupportedRefreshRateArray, pSupportedRefreshRateArray);

            pattern = hook::pattern("8B 0C BD ? ? ? ? 8B 54 24");
            injector::AdjustPointer(pattern.get_first(), dwSupportedRefreshRateArray.data(), pSupportedRefreshRateArray, pSupportedRefreshRateArray);

            pattern = hook::pattern("8B 04 95 ? ? ? ? ? ? ? 8B 54 24");
            injector::AdjustPointer(pattern.get_first(), dwSupportedRefreshRateArray.data(), pSupportedRefreshRateArray, pSupportedRefreshRateArray);

            pattern = hook::pattern("8B 14 8D ? ? ? ? 8B 0D");
            injector::AdjustPointer(pattern.get_first(), dwSupportedRefreshRateArray.data(), pSupportedRefreshRateArray, pSupportedRefreshRateArray);

            pattern = hook::pattern("8B 2C 8D ? ? ? ? 8B 7C 24 ? B8 ? ? ? ? 8D 56 ? 8D 4C 24 ? 89 54 24");
            injector::AdjustPointer(pattern.get_first(), dwSupportedRefreshRateArray.data(), pSupportedRefreshRateArray, pSupportedRefreshRateArray);

            pattern = hook::pattern("8B 04 95 ? ? ? ? 8B 4C 24 ? 8B 54 24 ? 50 51 52 E8 ? ? ? ? 83 C4 ? E8");
            injector::AdjustPointer(pattern.get_first(), dwSupportedRefreshRateArray.data(), pSupportedRefreshRateArray, pSupportedRefreshRateArray);

            pattern = hook::pattern("A1 ? ? ? ? 56 57 8B 7C 24 ? 81 FF");
            DALOptions::shIncScreenRes = safetyhook::create_inline(pattern.get_first(), DALOptions::IncScreenRes);

            // The default graphics settings for the detected hardware also reset the racing resolution. Other mods
            // and modified executables change that function's body, so it's hooked at its start.
            pattern = hook::pattern("A1 ? ? ? ? 83 EC 40 53 56 BE 01 00 00 00 57 33 FF 3B C6 89 3D");
            shSetDefaultVideoOptions = safetyhook::create_inline(pattern.get_first(), SetDefaultVideoOptions);

            // The Level of Detail slider also moves the Racing Resolution option to the first or second resolution
            pattern = hook::pattern("C7 41 6C 00 00 00 00 83 BB 48 01 00 00 03 7E 0D 8B 93 44 01 00 00 C7 42 6C 01 00 00 00");
            injector::MakeJMP(pattern.get_first(), pattern.get_first(29), true);

            pattern = hook::pattern("A1 ? ? ? ? 83 F8 ? 0F 87 ? ? ? ? FF 24 85 ? ? ? ? 8B 44 24 ? 8B 4C 24 ? ? ? ? ? ? ? ? ? ? ? ? ? C2");
            shsub_6C27D0 = safetyhook::create_inline(pattern.count_hint(2).get(0).get<void*>(), GetRacingResolution);
            shsub_6C28B0 = safetyhook::create_inline(pattern.count_hint(2).get(1).get<void*>(), sub_6C28B0);

            pattern = hook::pattern("E8 ? ? ? ? 50 6A ? 6A ? 68 ? ? ? ? 6A ? 68 ? ? ? ? 56 E8 ? ? ? ? 83 C4 ? 32 C0 5E C3");
            shGetLocalizedString = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), GetLocalizedString);

            pattern = hook::pattern("E8 ? ? ? ? 83 C4 ? 84 C0 8D 6C 24 ? 75 ? 8B 6E ? 8B 56");
            shGetLocalizedWideString = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), GetLocalizedWideString);

            // The Racing Resolution option's text: after the switch over the game's own six resolutions
            pattern = hook::pattern("8B 15 ? ? ? ? 8B 0A 8B 49 6C 33 C0 83 F9 05 77 ? FF 24 8D");
            static auto GetLocg_RacingResolution = safetyhook::create_mid(pattern.get_first(0x41), [](SafetyHookContext& regs)
            {
                int* pCurrentIndex = reinterpret_cast<int*>(*reinterpret_cast<uintptr_t*>(*pOptions) + 108);
                int currentIndex = *pCurrentIndex;

                if (g_RacingResolution < 0 || g_RacingResolution >= (int)ResList.size())
                    return;

                regs.eax = ResListHashes[currentIndex];
            });

            pattern = hook::pattern("6A ? 68 ? ? ? ? 6A ? 6A ? 68 ? ? ? ? 51 FF D6");
            static auto RacingResolutionSet = safetyhook::create_mid(pattern.count_hint(6).get(4).get<void*>(7), [](SafetyHookContext& regs)
            {
                int index = g_RacingResolution;
                if (index >= 0 && index < (int)ResList.size())
                {
                    static int packed = 0;
                    int width = ResList[index].width;
                    int height = ResList[index].height;
                    // Pack width and height as shorts into an int, and set sign bit as flag: (width << 16) | height | 0x80000000
                    packed = (width << 16) | (height & 0xFFFF) | 0x80000000;
                    *(int**)(regs.esp + 0) = &packed;
                }
            });

            pattern = hook::pattern("8B 44 24 ? 8D 4C 24 ? 51 68 ? ? ? ? 8D 54 24 ? 52 6A ? 68 ? ? ? ? 50 89 7C 24 ? 89 7C 24 ? FF D6 8B 44 24");
            static auto RacingResolutionGet = safetyhook::create_mid(pattern.count_hint(13).get(9).get<void*>(0), [](SafetyHookContext& regs)
            {
                int packed = g_RacingResolution;
                int index = -1;
                if (packed & 0x80000000) // Sign bit set, it's packed
                {
                    int width = (packed & 0x7FFF0000) >> 16;
                    int height = packed & 0xFFFF;
                    for (size_t i = 0; i < ResList.size(); ++i)
                    {
                        if (ResList[i].width == width && ResList[i].height == height)
                        {
                            index = (int)i;
                            break;
                        }
                    }
                }
                // If not packed or not found, default to desktop resolution index
                if (index == -1)
                {
                    auto [deskW, deskH] = GetDesktopRes();
                    for (size_t i = 0; i < ResList.size(); ++i)
                    {
                        if (ResList[i].width == deskW && ResList[i].height == deskH)
                        {
                            index = (int)i;
                            break;
                        }
                    }
                    if (index == -1) index = 0; // Fallback to 0 if desktop resolution not in list
                }
                g_RacingResolution = index;
            });

            pattern = hook::pattern("E8 ? ? ? ? C6 05 ? ? ? ? ? 39 2D ? ? ? ? 89 2D");
            ResetPending = *pattern.get_first<uint8_t*>(7);
            // A reset the game asked for (a resolution picked in the menu) ends following the window. The window's
            // reset waits while the device is lost (a display mode change), which the game resets itself.
            static auto ResetRequestHook = safetyhook::create_mid(hook::pattern("A0 ? ? ? ? 84 C0 74 59 E8").get_first(), [](SafetyHookContext& regs)
            {
                if (*ResetPending)
                {
                    WindowWidth = WindowHeight = 0;
                    WindowResetRequested = false;
                }
                else if (auto device = Direct3DDevice.get(); WindowResetRequested && device && SUCCEEDED(device->TestCooperativeLevel()))
                {
                    WindowResetRequested = false;
                    *ResetPending = 1;
                }
            });
            shsub_6DB0D0 = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), sub_6DB0D0);

            // The message loop waits for messages (the game stops) while the window isn't active and nothing loads.
            // In window modes the cursor is hidden there too.
            pattern = hook::pattern("8B 15 ? ? ? ? 8B 82 ? ? ? ? 8B C8 C1 E9 ? F6 C1 ? 75 ? C1 E8 ? A8 ? 75 ? 39 1D ? ? ? ? 74 ? 6A 01");
            static const auto* pauseOnFocusLoss = &FixSettings().Int("MAIN.PauseOnFocusLoss");
            static uintptr_t PeekMessages = reinterpret_cast<uintptr_t>(pattern.get_first(0x25));
            static auto FocusHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (dwWindowedMode)
                    WindowedModeWrapper::ShowCursor_Hook(FALSE);
                if (!*pauseOnFocusLoss)
                    regs.eip = PeekMessages;
            });
            FixSettings().OnChange("MAIN.PauseOnFocusLoss", []()
            {
                auto window = hWnd.get();
                if (!window)
                    return;
                bool active = !FixSettings().Bool("MAIN.PauseOnFocusLoss") || GetForegroundWindow() == window;
                PostMessage(window, WM_ACTIVATE, active ? WA_ACTIVE : WA_INACTIVE, 0);
                PostMessage(window, WM_NULL, 0, 0);
            });

            pattern = hook::pattern("C7 44 24 ? ? ? ? ? 89 5C 24 ? 89 5C 24 ? FF D6 68");
            shWndProc = safetyhook::create_inline(*pattern.get_first<void*>(4), WndProc);

            onResChange() += [](int Width, int Height)
            {
                if (cFEng::pInstance && *cFEng::pInstance)
                    cFEng::MakeLoadedPackagesDirty(*cFEng::pInstance, 0);
            };
        };
    }
} Resolution;