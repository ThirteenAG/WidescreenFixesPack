#pragma once
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "dinput8.lib")

namespace dolphin
{
    inline bool blocked()
    {
        auto* ui = active.load();
        return ui && GetTickCount64() - lastPresent.load() < 500 && (ui->BlocksInput() || CameraControl::BlocksGameInput());
    }

    std::once_flag inputOnce;
    SafetyHookInline state, data;
    HRESULT WINAPI deviceState(IDirectInputDevice8W* device, DWORD bytes, void* buffer)
    {
        auto result = state.unsafe_call<HRESULT>(device, bytes, buffer);
        auto* ui = active.load();
        if (SUCCEEDED(result) && buffer && ui && (bytes == sizeof(DIMOUSESTATE) || bytes == sizeof(DIMOUSESTATE2)) &&
            CameraControl::Active() && !ui->IsOpen() && GetTickCount64() - lastPresent.load() < 500)
        {
            auto* mouse = static_cast<DIMOUSESTATE*>(buffer);
            CameraControl::AddMouse(mouse->lX, mouse->lY);
        }
        if (SUCCEEDED(result) && buffer && ui && blocked())
        {
            std::memset(buffer, 0, bytes);
            if (bytes == sizeof(DIJOYSTATE) || bytes == sizeof(DIJOYSTATE2))
                std::memset(static_cast<DIJOYSTATE*>(buffer)->rgdwPOV, 0xff, 4 * sizeof(DWORD));
        }
        return result;
    }

    HRESULT WINAPI deviceData(IDirectInputDevice8W* device, DWORD size, DIDEVICEOBJECTDATA* events,
        DWORD* count, DWORD flags)
    {
        auto result = data.unsafe_call<HRESULT>(device, size, events, count, flags);
        if (SUCCEEDED(result) && events && count && blocked())
        {
            // Dolphin resamples the complete joystick state on buffer overflow.
            *count = 0;
            return DI_BUFFEROVERFLOW;
        }
        return result;
    }

    template<int Index> struct Pad
    {
        static inline SafetyHookInline hook;
        static DWORD WINAPI get(DWORD index, XINPUT_STATE* pad)
        {
            auto result = hook.unsafe_call<DWORD>(index, pad);
            if (!drawing && result == ERROR_SUCCESS && blocked()) pad->Gamepad = {};
            return result;
        }
    };

    void installInput()
    {
        auto library = LoadLibraryW(L"xinput1_4.dll");
        if (!library) library = LoadLibraryW(L"xinput1_3.dll");
        if (library)
        {
            auto standard = GetProcAddress(library, "XInputGetState");
            auto extended = GetProcAddress(library, MAKEINTRESOURCEA(100));
            if (standard) Hook(Pad<0>::hook, standard, Pad<0>::get);
            if (extended && extended != standard) Hook(Pad<1>::hook, extended, Pad<1>::get);
        }
        ComPtr<IDirectInput8W> input;
        if (FAILED(DirectInput8Create(module, DIRECTINPUT_VERSION, IID_IDirectInput8W,
            reinterpret_cast<void**>(input.GetAddressOf()), nullptr))) return;
        ComPtr<IDirectInputDevice8W> keyboard;
        if (FAILED(input->CreateDevice(GUID_SysKeyboard, &keyboard, nullptr))) return;
        auto methods = *reinterpret_cast<void***>(keyboard.Get());
        Hook(state, methods[9], deviceState);
        Hook(data, methods[10], deviceData);
    }
}
