#pragma once
#include <windows.h>
#include <cstdint>

namespace MaxPayneOverlay
{
    // The Direct3D 8 device and the window of the game
    void Draw(void* device, HWND window);
    void Release();
    bool BlocksInput();
    void Gamepad(uint16_t buttons, int8_t x, int8_t y);
    void Mouse(const uint8_t* state);
}
