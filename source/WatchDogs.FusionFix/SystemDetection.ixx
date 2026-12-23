module;

#include "stdafx.h"
#include <dxgi.h>
#include <wrl/client.h>
#pragma comment(lib, "dxgi.lib")

export module SystemDetection;

// The game looks at the computer while its splash is up: the display modes, the memory and a score of the graphics
// card, and a score of the processor for the first graphics quality. It waits on its main thread.
//
// DxDiag answers two of the questions. It examines the whole computer first, for seconds each time, and is asked again
// for each graphics adapter and each score. Windows and DXGI answer the same questions at once.
//
// The score of the processor is the speed of four tests, each run for 3 seconds. The game keeps it in the profile. The
// speed shows after a fraction of that. Other work can only slow a test down: the best of a few short runs counts.
namespace HardwareCheck
{
    // GearDisplayAdapter, clear when it is filled
    constexpr ptrdiff_t desktopWidth = 48;
    constexpr ptrdiff_t desktopHeight = 52;
    constexpr ptrdiff_t desktopBits = 56;
    constexpr ptrdiff_t desktopRefreshRate = 60;
    constexpr ptrdiff_t displayMemory = 72;     // bytes, in 32 bits

    // How long each test of the processor runs, in microseconds
    constexpr uint32_t testDuration = 100000;
    constexpr int testRuns = 3;

    // The graphics card's own memory and what it can share, in megabytes
    uint64_t GetDisplayMemory(std::wstring_view display)
    {
        Microsoft::WRL::ComPtr<IDXGIFactory> factory;
        if (FAILED(CreateDXGIFactory(IID_PPV_ARGS(&factory))))
            return 0;

        Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
        for (UINT a = 0; SUCCEEDED(factory->EnumAdapters(a, &adapter)); a++)
        {
            Microsoft::WRL::ComPtr<IDXGIOutput> output;
            for (UINT o = 0; SUCCEEDED(adapter->EnumOutputs(o, &output)); o++)
            {
                DXGI_OUTPUT_DESC outputDesc;
                DXGI_ADAPTER_DESC adapterDesc;
                if (SUCCEEDED(output->GetDesc(&outputDesc)) && display == outputDesc.DeviceName && SUCCEEDED(adapter->GetDesc(&adapterDesc)))
                    return (adapterDesc.DedicatedVideoMemory >> 20) + (adapterDesc.SharedSystemMemory >> 20);
            }
        }
        return 0;
    }

    // The desktop's mode and the memory of the display with this index; an adapter without a display stays as it is
    bool GetDisplayDevice(uint8_t* adapter, uint32_t index)
    {
        DISPLAY_DEVICEW device{ sizeof(device) };
        for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &device, 0); i++)
        {
            if (!(device.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) || index-- != 0)
                continue;

            DEVMODEW mode{ .dmSize = sizeof(mode) };
            if (!EnumDisplaySettingsW(device.DeviceName, ENUM_CURRENT_SETTINGS, &mode))
                return false;
            *reinterpret_cast<uint32_t*>(adapter + desktopWidth) = mode.dmPelsWidth;
            *reinterpret_cast<uint32_t*>(adapter + desktopHeight) = mode.dmPelsHeight;
            *reinterpret_cast<uint32_t*>(adapter + desktopBits) = mode.dmBitsPerPel;
            *reinterpret_cast<uint32_t*>(adapter + desktopRefreshRate) = mode.dmDisplayFrequency;
            *reinterpret_cast<uint32_t*>(adapter + displayMemory) = static_cast<uint32_t>(GetDisplayMemory(device.DeviceName) << 20);
            break;
        }
        return true;
    }

    // What DxDiag says on Windows 10 and later. The game only checks for 10 or higher.
    bool GetDirectXVersion(uint32_t* major, uint32_t* minor, char* letter)
    {
        *major = 12;
        *minor = 0;
        *letter = ' ';
        return true;
    }

    using ProcessorSpeeds = std::array<float, 4>;
    SafetyHookInline shTestProcessor{};
    ProcessorSpeeds* TestProcessor(ProcessorSpeeds* speeds)
    {
        *speeds = {};
        for (int run = 0; run < testRuns; run++)
        {
            ProcessorSpeeds current;
            shTestProcessor.unsafe_fastcall<ProcessorSpeeds*>(&current);
            std::ranges::transform(*speeds, current, speeds->begin(), [](float best, float speed) { return (std::max)(best, speed); });
        }
        return speeds;
    }

    SafetyHookInline shGetDisplayDevice{};
    SafetyHookInline shGetDirectXVersion{};

    void Hook()
    {
        auto module = GetModuleHandleW(L"systemdetection64.dll");

        // DxDiag_DisplayDevices
        auto pattern = hook::module_pattern(module, "48 8B C4 55 41 54 41 55 41 56 41 57 48 8D A8 38 FF FF FF 48 81 EC A0 01 00 00");
        shGetDisplayDevice = safetyhook::create_inline(pattern.get_first(), GetDisplayDevice);

        // DxDiag_SystemInfo
        pattern = hook::module_pattern(module, "40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC B0 00 00 00 48 8D 6C 24 40 48 C7 45 48 FE FF FF FF 48 89 9D C8 00 00 00");
        shGetDirectXVersion = safetyhook::create_inline(pattern.get_first(), GetDirectXVersion);

        // The four tests of the processor
        pattern = hook::module_pattern(module, "48 C7 43 F0 C0 C6 2D 00");
        for (size_t i = 0; i < 4; i++)
            injector::WriteMemory(pattern.get(i).get<void>(4), testDuration, true);
        pattern = hook::module_pattern(module, "48 8B C4 55 41 54 41 55 41 56 41 57 48 8D 68 A1 48 81 EC F0 00 00 00 48 C7 45 F7 FE FF FF FF 48 89 58 10");
        shTestProcessor = safetyhook::create_inline(pattern.get_first(), TestProcessor);
    }
}

class SystemDetection
{
public:
    SystemDetection()
    {
        // The game loads it and asks right after its own code is unpacked
        CallbackHandler::RegisterModuleLoadCallback(L"systemdetection64.dll", HardwareCheck::Hook);
    }
} SystemDetection;
