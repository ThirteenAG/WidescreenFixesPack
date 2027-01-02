module;
#include <stdafx.h>

export module MouseCamera;

import Window;

// The camera follows the whole mouse movement and turns by the same angle at every frame rate
namespace JCMouseCamera
{
    constexpr float fCount = 1.0f / 64.0f; // the game's own value of one count
    constexpr float fFrame = 1.0f / 60.0f; // the speed of the mouse stays the one the game has at 60 frames per second

    uint8_t* pMouse = nullptr;
    uint8_t** ppTimer = nullptr;

    const LONG* Movement()
    {
        return reinterpret_cast<const LONG*>(pMouse + 0xA4);
    }

    // The game takes at most eight events of the mouse per frame and stops at 64 counts, so a fast mouse lost movement.
    // The state it reads in the same place has the whole movement since the last frame.
    SafetyHookInline shReadControl = {};
    bool __fastcall ReadControl(uint8_t* mouse, void*, const uint32_t* control, float* value)
    {
        const auto offset = *control & 0xFFF;
        if (offset > 4)
            return shReadControl.unsafe_thiscall<bool>(mouse, control, value);
        pMouse = mouse;
        // Movement made while another window is in front belongs to that window
        const auto counts = JCWindow::Focused() ? Movement()[offset / 4] : 0L;
        *value = std::max((*control & 0xF0000) == 0x20000 ? -counts : counts, 0L) * fCount;
        return *value > 0.0f;
    }

    // These cameras multiply their input by the frame time. That is right for a held key, but a mouse movement is a distance.
    injector::hook_back<double(__fastcall*)(void*, void*, int)> hbGetAction;
    double __fastcall GetLookAction(void* input, void* edx, int action)
    {
        const auto value = hbGetAction.fun(input, edx, action);
        const auto frameTime = *reinterpret_cast<const float*>(*ppTimer + 0x10);
        if (!pMouse || (!Movement()[0] && !Movement()[1]) || frameTime <= 0.0f)
            return value;
        return value * fFrame / frameTime;
    }

    // Walking, aiming and swimming: one frame could turn the camera only so far, so a fast mouse lost movement here too
    SafetyHookInline shTurn = {};
    void __fastcall Turn(uint8_t* camera, void*, float value)
    {
        *reinterpret_cast<float*>(camera + 0x130) += value * *reinterpret_cast<float*>(camera + 0x148);
        *reinterpret_cast<bool*>(camera + 0x128) = true;
    }

    SafetyHookInline shTilt = {};
    void __fastcall Tilt(uint8_t* camera, void*, float value)
    {
        *reinterpret_cast<float*>(camera + 0x12C) += value * *reinterpret_cast<float*>(camera + 0x144);
        *reinterpret_cast<bool*>(camera + 0x129) = true;
    }
}

export void InstallMouseCamera()
{
    using namespace JCMouseCamera;

    auto pattern = hook::pattern("8B 44 24 04 8B 00 8B D0 81 E2 FF 0F 00 00 83 FA FF 74 79");
    shReadControl = safetyhook::create_inline(pattern.get_first(), ReadControl);

    pattern = hook::pattern("8B 0D ? ? ? ? 83 C1 04 E8 ? ? ? ? D9 9D E8 FD FF FF 8D 45 08");
    ppTimer = *pattern.get_first<uint8_t**>(2);

    // Walking, aiming and swimming
    pattern = hook::pattern("55 8B EC 83 EC 08 89 4D F8 8B 45 F8 D9 45 08 D8 88 48 01 00 00 8B 4D F8 D8 81 30 01 00 00");
    shTurn = safetyhook::create_inline(pattern.get_first(), Turn);
    pattern = hook::pattern("55 8B EC 83 EC 08 89 4D F8 8B 45 F8 D9 45 08 D8 88 44 01 00 00 8B 4D F8 D8 81 2C 01 00 00");
    shTilt = safetyhook::create_inline(pattern.get_first(), Tilt);
    // The camera followed by 45% per frame and kept turning after the movement
    pattern = hook::pattern("C7 45 C8 66 66 E6 3E 8B 8D 3C FE FF FF D9 45 C8");
    injector::WriteMemory(pattern.get_first(3), 1.0f, true);

    // Mounted guns
    pattern = hook::pattern("8B 4A 44 E8 ? ? ? ? D8 45 DC D9 5D DC");
    hbGetAction.fun = injector::MakeCALL(pattern.get_first(3), GetLookAction).get();
    pattern = hook::pattern("8B 4A 44 E8 ? ? ? ? D8 6D DC D9 5D DC");
    injector::MakeCALL(pattern.get_first(3), GetLookAction);
    pattern = hook::pattern("8B 4A 44 E8 ? ? ? ? D8 45 E4 D9 5D E4");
    injector::MakeCALL(pattern.get_first(3), GetLookAction);
    pattern = hook::pattern("8B 4A 44 E8 ? ? ? ? D8 6D E4 D9 5D E4");
    injector::MakeCALL(pattern.get_first(3), GetLookAction);

    // In vehicles
    pattern = hook::pattern("E8 ? ? ? ? D9 E0 D9 9C 24 68 06 00 00");
    injector::MakeCALL(pattern.get_first(), GetLookAction);
    pattern = hook::pattern("E8 ? ? ? ? D8 84 24 68 06 00 00 DC C0");
    injector::MakeCALL(pattern.get_first(), GetLookAction);
    pattern = hook::pattern("E8 ? ? ? ? D9 E0 D9 9C 24 64 06 00 00");
    injector::MakeCALL(pattern.get_first(), GetLookAction);
    pattern = hook::pattern("E8 ? ? ? ? D8 84 24 64 06 00 00 DC C0");
    injector::MakeCALL(pattern.get_first(), GetLookAction);
    pattern = hook::pattern("E8 ? ? ? ? D9 E0 D9 9D 98 EC FF FF");
    injector::MakeCALL(pattern.get_first(), GetLookAction);
    pattern = hook::pattern("E8 ? ? ? ? D8 85 98 EC FF FF DC C0");
    injector::MakeCALL(pattern.get_first(), GetLookAction);
    pattern = hook::pattern("E8 ? ? ? ? D9 9D 94 EC FF FF 6A 03");
    injector::MakeCALL(pattern.get_first(), GetLookAction);
    pattern = hook::pattern("E8 ? ? ? ? D8 AD 94 EC FF FF DC C0");
    injector::MakeCALL(pattern.get_first(), GetLookAction);
}
