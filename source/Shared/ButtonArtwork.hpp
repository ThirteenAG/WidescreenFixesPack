#pragma once

#include <windows.h>
#include <cstdint>
#include <span>

// The picture with the controller buttons, a DDS file inside the plugin: BUTTONS RCDATA in the fix's resources.rc
inline std::span<const uint8_t> ButtonArtwork()
{
    static const uint8_t anchor = 0;
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&anchor), &module);
    const HRSRC resource = FindResourceW(module, L"BUTTONS", MAKEINTRESOURCEW(10));
    return { static_cast<const uint8_t*>(LockResource(LoadResource(module, resource))), SizeofResource(module, resource) };
}
