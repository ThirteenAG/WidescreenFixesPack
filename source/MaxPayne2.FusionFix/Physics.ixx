module;

#include <stdafx.h>
#include <unordered_map>

export module Physics;

// On the frame a jump or a shootdodge leaves the ground, the game moves the character up at the average of no speed
// and the take-off speed and applies no gravity, so a jump rises half a frame of take-off speed higher than the
// physics alone would: 1.53 at 30 FPS, 1.47 at 60, 1.42 at 180. Gravity now waits the rest of half a 60 Hz frame of
// simulation time after a take-off on a shorter frame, so jumps keep their 60 FPS height at any frame rate and in
// slow motion.
namespace MaxPayne2Physics
{
    constexpr float ReferenceStep = 1.0f / 60.0f;

    SafetyHookInline MovementHook;
    float(__thiscall* GetAckdJumpingVelocity)(void*) = nullptr;
    void(__thiscall* SetAckdJumpingVelocity)(void*, float) = nullptr;
    float(__thiscall* GetGravity)(void*) = nullptr;
    float Step = 0.0f;
    std::unordered_map<void*, float> GravityDelay;

    float* __fastcall Movement(void* self, void* edx, float* a2, float* a3, float* a4, float time, char a6)
    {
        Step = time;
        return MovementHook.unsafe_fastcall<float*>(self, edx, a2, a3, a4, time, a6);
    }

    void __fastcall SetAckd(void* properties, void*, float velocity)
    {
        if (velocity > GetAckdJumpingVelocity(properties) + 0.001f && std::isfinite(Step) && Step > 0.0f)
        {
            if (Step < ReferenceStep)
                GravityDelay[properties] = (ReferenceStep - Step) * 0.5f;
            else
                GravityDelay.erase(properties);
        }
        SetAckdJumpingVelocity(properties, velocity);
    }

    float __fastcall Gravity(void* properties, void*)
    {
        float gravity = GetGravity(properties);
        auto found = GravityDelay.find(properties);
        if (found == GravityDelay.end())
            return gravity;
        if (!std::isfinite(Step) || Step <= 0.0f)
        {
            GravityDelay.erase(found);
            return gravity;
        }
        float delay = std::min(Step, found->second);
        found->second -= delay;
        if (found->second <= 0.0f)
            GravityDelay.erase(found);
        return gravity * (Step - delay) / Step;
    }
}

export void InitX_PhysicalSimulationMFC()
{
    using namespace MaxPayne2Physics;
    auto module = GetModuleHandleW(L"X_PhysicalSimulationMFC.dll");
    GetAckdJumpingVelocity = reinterpret_cast<decltype(GetAckdJumpingVelocity)>(
        GetProcAddress(module, "?getAckdJumpingVelocity@X_CharacterPhysicalProperties@@QBEMXZ"));
    SetAckdJumpingVelocity = reinterpret_cast<decltype(SetAckdJumpingVelocity)>(
        GetProcAddress(module, "?setAckdJumpingVelocity@X_CharacterPhysicalProperties@@QAEXM@Z"));
    GetGravity = reinterpret_cast<decltype(GetGravity)>(
        GetProcAddress(module, "?getGravity@X_CharacterPhysicalProperties@@QBEMXZ"));

    // The character's per-step movement, with its simulation time
    auto movement = hook::module_pattern(module, "55 8B EC 83 E4 F0 81 EC E4 00 00 00 53 56 57 8B F9 8B 8F A0 00 00 00 8B 01 8D 94 24 B0 00 00 00");
    MovementHook = safetyhook::create_inline(movement.get_first(), Movement); //0x10019690

    // The take-off: the acknowledged jumping velocity grows
    auto takeoff = hook::module_pattern(module, "8B 8F A4 00 00 00 D9 5C 24 0C 8B 54 24 0C 52 E8 ? ? ? ? D9 44 24 20");
    injector::MakeCALL(takeoff.get_first(15), SetAckd, true); //0x10019769

    // Gravity while airborne
    auto airborne = hook::module_pattern(module, "8B 8F A4 00 00 00 E8 ? ? ? ? D8 4D 14 C6 47 58 00");
    injector::MakeCALL(airborne.get_first(6), Gravity, true); //0x10019D34
}
