module;

#include <stdafx.h>
#include <dinput.h>
#include <deque>

export module Mouse;

// The game reads its DirectInput mouse once a frame, at most 64 buffered events, and drops all movement of a frame
// whose buffer overflowed: a 1000 Hz mouse already loses some, an 8000 Hz mouse most of it. The buffer is made large
// enough, and each read takes everything that came: the movement of a frame summed into one event per axis, the
// buttons and the wheel in their order.
export namespace SniperMouse
{
    using GetDeviceData = HRESULT(__stdcall*)(IDirectInputDevice8A*, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD);

    inline std::deque<DIDEVICEOBJECTDATA> pending;

    // In place of the game's GetDeviceData call
    inline HRESULT __stdcall Read(IDirectInputDevice8A* self, DWORD size, LPDIDEVICEOBJECTDATA data, LPDWORD count, DWORD flags)
    {
        const auto original = reinterpret_cast<GetDeviceData>((*reinterpret_cast<void***>(self))[10]);
        if (!data || !count || flags || size != sizeof(DIDEVICEOBJECTDATA))
            return original(self, size, data, count, flags);
        // Everything buffered, with the axes of this read summed
        DIDEVICEOBJECTDATA x{ DIMOFS_X }, y{ DIMOFS_Y };
        bool moved[2]{};
        DIDEVICEOBJECTDATA chunk[256];
        HRESULT result = DI_OK;
        for (;;)
        {
            DWORD got = DWORD(std::size(chunk));
            result = original(self, size, chunk, &got, 0);
            if (FAILED(result))
                break;
            for (DWORD i = 0; i < got; ++i)
            {
                auto& event = chunk[i];
                if (event.dwOfs == DIMOFS_X || event.dwOfs == DIMOFS_Y)
                {
                    auto& axis = event.dwOfs == DIMOFS_X ? x : y;
                    axis.dwData = DWORD(int(axis.dwData) + int(event.dwData));
                    axis.dwTimeStamp = event.dwTimeStamp;
                    axis.dwSequence = event.dwSequence;
                    moved[event.dwOfs == DIMOFS_Y] = true;
                }
                else
                    pending.push_back(event);
            }
            if (got < std::size(chunk))
                break;
        }
        if (FAILED(result) && pending.empty() && !moved[0] && !moved[1])
            return result;
        DWORD written = 0;
        const DWORD room = *count;
        for (int a = 0; a < 2 && written < room; ++a)
        {
            if (moved[a])
                data[written++] = a ? y : x;
        }
        while (written < room && !pending.empty())
        {
            data[written++] = pending.front();
            pending.pop_front();
        }
        *count = written;
        return DI_OK;
    }

    inline void Install()
    {
        auto buffer = hook::pattern("A1 ? ? ? ? 8D 54 24 08 52 6A 01 C7 44 24 10 14 00 00 00");
        auto read = hook::pattern("A1 ? ? ? ? 6A 14 C7 44 24 18 40 00 00 00 8B 08 50 FF 51 28");
        injector::WriteMemory<uint32_t>(buffer.get_first(40), 4096, true);
        // mov ecx, [eax]; push eax; call [ecx + 28h] -> push eax; call Read
        injector::WriteMemory<uint8_t>(read.get_first(15), 0x50, true);
        injector::MakeCALL(read.get_first(16), Read, true);
    }
}
