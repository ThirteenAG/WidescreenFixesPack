module;

#include "stdafx.h"
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include "FixSettings.hpp"

export module Mouse;

#ifdef ASI_OVERLAY
import Overlay;
#endif

// The mouse is read through DirectInput, buffered, once a frame, up to 256 events at a time. A mouse that reports 8000
// times a second sends more than that in a frame of 30 frames a second: the rest piled up and the camera trailed
// further and further behind the mouse, and once the buffer of the device (256 events as well) was full, movement was
// lost. The buffer holds a second of reports at 8000 Hz instead, and each read takes everything that is waiting, with
// the movement of each axis between two button events added up into one event: the game gets the same movement and
// the same button order in a few events.
namespace PCMouse
{
    constexpr uint32_t BufferSize = 8192;

    HRESULT __stdcall GetDeviceData(IDirectInputDevice8A* device, DWORD objectDataSize, DIDEVICEOBJECTDATA* data, DWORD* inOut, DWORD flags)
    {
        if ((flags & DIGDD_PEEK) || !data || objectDataSize != sizeof(DIDEVICEOBJECTDATA))
            return device->GetDeviceData(objectDataSize, data, inOut, flags);

        // X, Y and the wheel, in the order of the data format of the mouse
        static const DWORD Axes[] = { DIMOFS_X, DIMOFS_Y, DIMOFS_Z };
        DIDEVICEOBJECTDATA pending[std::size(Axes)]{};
        bool hasPending[std::size(Axes)]{};

        const DWORD capacity = *inOut;
        DWORD count = 0;

        auto flush = [&]()
        {
            for (size_t i = 0; i < std::size(Axes); i++)
            {
                if (hasPending[i])
                {
                    data[count++] = pending[i];
                    hasPending[i] = false;
                }
            }
        };

        HRESULT result = DI_OK;
        DIDEVICEOBJECTDATA chunk[256];
        while (true)
        {
            // never more than what fits, if every event read were a button and the axes were still to come
            if (capacity < count + std::size(Axes) + 1)
                break;
            const DWORD requested = (std::min)(DWORD(std::size(chunk)), DWORD(capacity - count - std::size(Axes)));
            DWORD read = requested;

            const HRESULT hr = device->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), chunk, &read, flags);
            if (FAILED(hr))
            {
                if (count == 0 && !hasPending[0] && !hasPending[1] && !hasPending[2])
                {
                    *inOut = 0;
                    return hr;
                }
                break;
            }
            if (hr != DI_OK)
                result = hr;

            for (DWORD i = 0; i < read; i++)
            {
                const auto& event = chunk[i];
                const auto axis = std::find(std::begin(Axes), std::end(Axes), event.dwOfs);
                if (axis != std::end(Axes))
                {
                    auto& sum = pending[axis - std::begin(Axes)];
                    if (!hasPending[axis - std::begin(Axes)])
                    {
                        sum = event;
                        hasPending[axis - std::begin(Axes)] = true;
                    }
                    else
                    {
                        sum.dwData = DWORD(int32_t(sum.dwData) + int32_t(event.dwData));
                        sum.dwTimeStamp = event.dwTimeStamp;
                        sum.dwSequence = event.dwSequence;
                    }
                }
                else
                {
                    flush();
                    data[count++] = event;
                }
            }

            if (read < requested || hr == DI_BUFFEROVERFLOW)
                break;
        }

        flush();
#ifdef ASI_OVERLAY
        int x = 0, y = 0;
        for (DWORD i = 0; i < count; ++i)
        {
            if (data[i].dwOfs == DIMOFS_X)
                x += int32_t(data[i].dwData);
            if (data[i].dwOfs == DIMOFS_Y)
                y += int32_t(data[i].dwData);
        }
        if (LADebug::Mouse(x, y))
            count = 0;
#endif
        *inOut = count;
        return result;
    }
}

// Walking and driving: the game cut the movement of a frame off at 200 counts, multiplied it by the length of the frame and
// let a spring follow the result, so fast turns came out short and the view arrived a third of a second late. The turn
// per count stays the game's own at its 30 FPS; the whole of it is made in the frame the mouse moves. Aiming had only the
// length of the frame in it. The right stick keeps the limits and the spring, and so do the views of someone who sits.
namespace MouseLook
{
    constexpr float FrameTime = 1.0f / 30.0f;

    std::atomic<float> sensitivity{ 1.0f };
    // The turn waiting in the camera came from the mouse
    bool fromMouse = false;
    uintptr_t withoutSpring = 0;

    float Factor(float frameTime)
    {
        return frameTime > 0.0f ? FrameTime / frameTime * sensitivity.load(std::memory_order_relaxed) : 0.0f;
    }

    void Scale(SafetyHookContext& regs, float frameTime)
    {
        const float scale = Factor(frameTime);
        regs.xmm0.f32[0] *= scale;
        regs.xmm1.f32[0] *= scale;
    }

    void Init()
    {
        const auto update = []()
        {
            sensitivity.store(FixSettings().Float("MAIN.MouseSensitivity"), std::memory_order_relaxed);
        };
        FixSettings().OnChange("MAIN.MouseSensitivity", update);
        update();

        // InputContextActorOnFoot::UpdateStationaryFreeLook, edi = the context. After the read of the axes
        auto pattern = hook::pattern("80 BF 48 01 00 00 00 0F 84 BD 00 00 00 A1 ? ? ? ? 80 78 35 00");
        static auto FootSourceHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            fromMouse = *reinterpret_cast<uint8_t*>(regs.edi + 0x148) != 0;
        });

        // xmm1, xmm2 = x and y within the limits, both still whole on the stack
        pattern = hook::pattern("F3 0F 10 40 40 0F 5A C0 F2 0F 59 05 ? ? ? ? 66 0F 5A C0 0F 5A C9 F3 0F 5A E0");
        static auto FootLimitHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            regs.xmm1.f32[0] = *reinterpret_cast<float*>(regs.esp + 0x08);
            regs.xmm2.f32[0] = *reinterpret_cast<float*>(regs.esp + 0x0C);
        });

        // xmm1 = the turn within its limit, whole on the stack, xmm0 = the pitch
        pattern = hook::pattern("5E F3 0F 11 0B F3 0F 11 43 04 8B C3 5B 83 C4 10 C2 0C 00");
        static auto FootTurnHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (!fromMouse)
                return;
            regs.xmm1.f32[0] = *reinterpret_cast<float*>(regs.esp + 0x08);
            Scale(regs, *reinterpret_cast<float*>(regs.esp + 0x20));
        });

        // InputContextVehicle::GetFreeLook, the same in a car
        pattern = hook::pattern("80 BF 48 02 00 00 00 0F 84 ? ? ? ? A1 ? ? ? ? 80 78 35 00");
        static auto CarSourceHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            fromMouse = *reinterpret_cast<uint8_t*>(regs.edi + 0x248) != 0;
        });

        // xmm1, xmm3 = x and y within the limits
        pattern = hook::pattern("F3 0F 10 87 64 02 00 00 F3 0F 10 50 40");
        static auto CarLimitHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            regs.xmm1.f32[0] = *reinterpret_cast<float*>(regs.esp + 0x08);
            regs.xmm3.f32[0] = *reinterpret_cast<float*>(regs.esp + 0x0C);
        });

        pattern = hook::pattern("8D B7 FC 01 00 00 D9 1C 24 E8 ? ? ? ? D9 E0 D8 4C 24 18 D9 5C 24 0C F3 0F 10 44 24 0C 80 7C 24 1C 00 74 07 0F 57 05 ? ? ? ? F3 0F 10 4C 24 08 5E F3 0F 11 0B");
        static auto CarTurnHook = safetyhook::create_mid(pattern.get_first(50), [](SafetyHookContext& regs)
        {
            if (fromMouse)
                Scale(regs, *reinterpret_cast<float*>(regs.esp + 0x18));
        });

        // AimAssistant::UpdateStickInput, ebp = the turn per second at +28h, mouse only
        pattern = hook::pattern("D9 06 D9 5D 28 D9 46 04 D9 5D 2C 5F 5E 5D 5B 83 C4 08");
        static auto AimHook = safetyhook::create_mid(pattern.get_first(11), [](SafetyHookContext& regs)
        {
            const float scale = Factor(*reinterpret_cast<float*>(regs.esp + 0x20));
            *reinterpret_cast<float*>(regs.ebp + 0x28) *= scale;
            *reinterpret_cast<float*>(regs.ebp + 0x2C) *= scale;
        });

        // LookModifier3::UpdateSprungRotation: the branch for a camera that has just been cut to takes the whole turn at once
        pattern = hook::pattern("8B 87 90 00 00 00 83 C0 10 8A 40 64 84 C0 0F 85");
        withoutSpring = injector::ReadRelativeOffset(pattern.get_first(16)).as_int();
        static auto SpringHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            const auto turn = reinterpret_cast<const float*>(regs.edi + 0xA0);
            if (!fromMouse || (turn[0] == 0.0f && turn[1] == 0.0f))
                return;
            fromMouse = false;
            regs.eip = withoutSpring;
        });
    }
}

class Mouse
{
public:
    Mouse()
    {
        WFP::onInitEvent() += []()
        {
            // The DIPROPDWORD of DIPROP_BUFFERSIZE, set on the mouse after its data format and cooperative level
            auto pattern = hook::pattern("C7 44 24 14 14 00 00 00 C7 44 24 18 10 00 00 00 C7 44 24 1C 00 00 00 00 C7 44 24 20 00 00 00 00 C7 44 24 24 00 01 00 00");
            injector::WriteMemory<uint32_t>(pattern.get_first(36), PCMouse::BufferSize, true);

            // PCMouse::Update: IDirectInputDevice8::GetDeviceData into its array of 256 events
            pattern = hook::pattern("56 8D 54 24 2C 52 8D 54 24 48 52 C7 44 24 34 00 01 00 00 8B 08 6A 14 50 8B 41 28 FF D0 85 C0 0F 85");
            injector::MakeCALL(pattern.get_first(24), PCMouse::GetDeviceData, true);

            MouseLook::Init();
        };
    }
} Mouse;
