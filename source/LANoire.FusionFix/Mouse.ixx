module;

#include "stdafx.h"
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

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
        };
    }
} Mouse;
