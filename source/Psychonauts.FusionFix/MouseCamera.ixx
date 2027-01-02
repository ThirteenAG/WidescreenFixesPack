module;

#include "stdafx.h"

export module MouseCamera;

// The follow and first person cameras treat the mouse like a stick: slow movement falls into the dead zone, the turn
// depends on the frame time and keeps swinging after the mouse stops. Here a movement turns the camera by its own angle
// in the frame it arrives. The speeds are the ones the game has at 60 frames per second; the stick is left as it is.
namespace PsychonautsMouseCamera
{
    constexpr float fAxis = 100.0f * 0.05f / 0.85f; // the game's stick value of one unit of mouse movement
    // The follow camera kept 62% (turning) and 83.5% (tilting) of its speed in every frame: the sum of a whole swing
    constexpr float fFollowTurn = fAxis / 80.0f * 0.62f / (1.0f - 0.62f);
    constexpr float fFollowTilt = fAxis / 500.0f * 0.835f / (1.0f - 0.835f);
    constexpr float fFirstPerson = fAxis / 45.0f;

    // The turning speed of the follow camera, with the part of the mouse in it for one frame only
    struct TurnSpeed
    {
        float added = 0.0f;
        float total = 0.0f;

        void Add(float& speed, float value)
        {
            added = value;
            total = speed += value;
        }

        void Remove(float& speed)
        {
            if (added != 0.0f && speed == total)
                speed -= added;
            added = 0.0f;
        }
    };

    TurnSpeed turnSpeed, tiltSpeed;
    float fMoveX = 0.0f, fMoveY = 0.0f; // movement of this frame, 0 outside the camera's update
    float fTurn = 0.0f, fTilt = 0.0f;
    bool bMoveUsed = false;
    uint8_t** ppGame = nullptr;

    // Values of the camera's update on the stack
    float& Local(SafetyHookContext& regs, uint32_t offset)
    {
        return *reinterpret_cast<float*>(regs.esp + 0xDB0 - offset);
    }

    uint8_t* Camera(SafetyHookContext& regs)
    {
        return *reinterpret_cast<uint8_t**>(regs.esp + 0xDB0 - 0x4);
    }

    GameRef<float> MouseMoveX, MouseMoveY;

    // The camera gets the player's input through the game's own checks: in menus and where a level holds the camera still,
    // it is empty. Slow movements, which the game rounds to nothing, get the smallest value to pass through them as well.
    SafetyHookInline shReadInput = {};
    int __cdecl ReadInput(int* input, int window, int* second)
    {
        const int result = shReadInput.unsafe_ccall<int>(input, window, second);
        if (input[1] == 0 && MouseMoveX != 0.0f)
            input[1] = MouseMoveX > 0.0f ? 1 : -1;
        if (input[2] == 0 && MouseMoveY != 0.0f)
            input[2] = MouseMoveY > 0.0f ? 1 : -1;
        return result;
    }

    SafetyHookInline shUpdate = {};
    void __fastcall Update(uint8_t* camera, void*, int* input, float time)
    {
        turnSpeed.Remove(*reinterpret_cast<float*>(camera + 0x594));
        tiltSpeed.Remove(*reinterpret_cast<float*>(camera + 0x9F4));
        if (!input || time <= 0.0f)
            return shUpdate.unsafe_thiscall<void>(camera, input, time);

        fMoveX = input[1] != 0 ? float(MouseMoveX) : 0.0f;
        fMoveY = input[2] != 0 ? float(MouseMoveY) : 0.0f;
        fTurn = fTilt = 0.0f;
        // The game's own dead zone must not swallow the movement
        const int stick[] = { input[1], input[2] };
        if (fMoveX != 0.0f)
            input[1] = fMoveX > 0.0f ? 100 : -100;
        if (fMoveY != 0.0f)
            input[2] = fMoveY > 0.0f ? 100 : -100;
        shUpdate.unsafe_thiscall<void>(camera, input, time);
        input[1] = stick[0];
        input[2] = stick[1];
        // A second update before the next read of the mouse must not turn the camera again
        if (bMoveUsed)
        {
            MouseMoveX = 0.0f;
            MouseMoveY = 0.0f;
        }
        bMoveUsed = false;
        fMoveX = fMoveY = 0.0f;
    }
}

export void InstallMouseCamera()
{
    using namespace PsychonautsMouseCamera;

    auto pattern = hook::pattern("55 8B EC 8B 45 08 D9 05 ? ? ? ? D9 18 8B 4D 0C D9 05 ? ? ? ? D9 19");
    MouseMoveX.SetAddress(*pattern.get_first<float*>(8));
    MouseMoveY.SetAddress(*pattern.get_first<float*>(19));

    pattern = hook::pattern("8B 0D ? ? ? ? 0F B6 91 AD 00 00 00 85 D2 74 0F");
    ppGame = *pattern.get_first<uint8_t**>(2);

    pattern = hook::pattern("55 8B EC 83 E4 F0 81 EC A8 0D 00 00 53 56 89 8C 24 AC 0D 00 00");
    shUpdate = safetyhook::create_inline(pattern.get_first(), Update);

    pattern = hook::pattern("55 8B EC 81 EC 5C 01 00 00 E8 ? ? ? ? E8 ? ? ? ? 8D 85 50 FF FF FF 50");
    shReadInput = safetyhook::create_inline(pattern.get_first(), ReadInput);

    // Follow camera: the mouse adds nothing to the speed that swings out
    pattern = hook::pattern("D9 84 24 A4 0D 00 00 D8 8C 24 B8 08 00 00 D8 8C 24 E0 0C 00 00");
    static auto TurnInput = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (fMoveX == 0.0f)
            return;
        auto& direction = Local(regs, 0x4F8);
        fTurn = fMoveX * fFollowTurn * direction;
        direction = 0.0f;
        bMoveUsed = true;
    });

    pattern = hook::pattern("D9 84 24 78 08 00 00 D8 8C 24 E0 0C 00 00 8B 8C 24 AC 0D 00 00");
    static auto TiltInput = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (fMoveY == 0.0f)
            return;
        fTilt = fMoveY * fFollowTilt * ((*ppGame)[0xAE] ? 1.0f : -1.0f);
        Local(regs, 0x538) = 0.0f;
        bMoveUsed = true;
    });

    // and turns by its own angle now, up to the game's limits
    pattern = hook::pattern("8B 94 24 AC 0D 00 00 81 C2 E0 09 00 00 52 8D 84 24 EC 05 00 00");
    static auto Turn = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (fTurn != 0.0f)
            turnSpeed.Add(*reinterpret_cast<float*>(Camera(regs) + 0x594), fTurn / Local(regs, 0xD0));
    });

    pattern = hook::pattern("8B 94 24 AC 0D 00 00 D9 82 F4 09 00 00 D8 8C 24 E0 0C 00 00");
    static auto Tilt = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (fTilt == 0.0f)
            return;
        const auto angle = *reinterpret_cast<float*>(Camera(regs) + 0x9F0);
        const auto turn = std::max(std::min(fTilt, Local(regs, 0x524) - angle), Local(regs, 0x50C) - angle);
        tiltSpeed.Add(*reinterpret_cast<float*>(Camera(regs) + 0x9F4), turn / Local(regs, 0xD0));
    });

    // First person
    pattern = hook::pattern("A1 ? ? ? ? 0F B6 88 AF 00 00 00 85 C9 74 14");
    static auto FirstPerson = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (fMoveY != 0.0f)
            Local(regs, 0xCA8) = -fMoveY * fFirstPerson;
        if (fMoveX != 0.0f)
            Local(regs, 0xCAC) = -fMoveX * fFirstPerson;
        bMoveUsed = true;
    });
}
