module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module ScopeVision;

import ComVars;

// The lens of the scope has its own vision mode, LevelInfo.ScoutViewRenderType. The scripts still switch it on their
// own in the first release, later the buttons switch the player's mode and the lens copies it every frame.
namespace ScopeVision
{
    constexpr int SunglassesVision = 47;
    constexpr ptrdiff_t LensMode = 0x9D4;

    enum Token : uint8_t
    {
        EndFunctionParms = 0x16,
        VirtualFunction = 0x1B,
        IntConstByte = 0x2C,
        Nothing = 0x0B,
        ExtendedNative = 0x60,
    };

    // No script and no module uses this native
    constexpr int NativeIndex = 3600;

#pragma pack(push, 1)
    struct SwitchCall
    {
        uint8_t token;
        int name;
        uint8_t constant;
        uint8_t mode;
        uint8_t end;
    };
#pragma pack(pop)

    struct Frame
    {
        void* vtable;
        void* node;
        void* object;
        uint8_t* code;
    };

    using Native = void(__fastcall*)(uint8_t* object, void* edx, Frame& stack, void* result);

    std::atomic<bool> enabled = false;
    Native* natives = nullptr;
    int switchVisionMode = 0;
    SafetyHookInline shPostLoad = {};

    // The same button again gives the lens the mode of the rest of the picture
    void __fastcall SwitchLens(uint8_t* goggle, void* edx, Frame& stack, void* result)
    {
        const int mode = stack.code[1];
        stack.code += 3;

        if (!enabled)
        {
            SwitchCall call{ VirtualFunction, switchVisionMode, IntConstByte, uint8_t(mode), EndFunctionParms };
            auto code = stack.code;
            stack.code = (uint8_t*)&call.name;
            natives[VirtualFunction](goggle, edx, stack, result);
            stack.code = code;
            return;
        }

        auto level = *(uint8_t**)(goggle + 0x204);
        auto controller = *(uint8_t**)(goggle + 0x634);
        auto& lens = *(int*)(level + LensMode);
        lens = lens == mode ? *(int*)(controller + 0x74C) : mode;
    }

    void PatchSwitchMode(uint8_t* function)
    {
        auto code = *(uint8_t**)(function + 0x4C);
        auto size = *(int*)(function + 0x50);
        natives[NativeIndex] = SwitchLens;

        // The part for the scope is the first of two, each with a call for every mode
        int patched = 0;
        for (int i = 0; i + int(sizeof(SwitchCall)) <= size && patched < 3; i++)
        {
            auto call = (SwitchCall*)(code + i);
            if (call->token != VirtualFunction || call->constant != IntConstByte || call->end != EndFunctionParms || call->mode == SunglassesVision)
                continue;
            switchVisionMode = call->name;
            const uint8_t replacement[sizeof(SwitchCall)]
            {
                ExtendedNative + (NativeIndex >> 8), NativeIndex & 0xFF, IntConstByte, call->mode, EndFunctionParms, Nothing, Nothing, Nothing
            };
            memcpy(call, replacement, sizeof(replacement));
            i += sizeof(replacement) - 1;
            patched++;
        }
    }

    void __fastcall PostLoad(uint8_t* object, void* edx)
    {
        shPostLoad.unsafe_fastcall(object, edx);
        wchar_t buffer[256];
        if (std::wstring_view(UObject::GetFullName(object, edx, buffer)) == L"Function Echelon.EGoggle.SwitchMode")
            PatchSwitchMode(object);
    }
}

export void InitScopeVisionScript()
{
    using namespace ScopeVision;

    auto core = GetModuleHandle(L"Core");
    natives = (Native*)GetProcAddress(core, "?GNatives@@3PAP8UObject@@AEXAAUFFrame@@QAX@ZA");
    shPostLoad = safetyhook::create_inline(GetProcAddress(core, "?PostLoad@UStruct@@UAEXXZ"), PostLoad);
}

export void InitScopeVision()
{
    auto pattern = find_module_pattern(GetModuleHandle(L"Engine"), "89 91 D4 09 00 00 8B 87 04 02 00 00");
    static auto CopyRenderMode = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        const int lens = *(int*)(regs.ecx + ScopeVision::LensMode);
        if (ScopeVision::enabled && lens != ScopeVision::SunglassesVision && regs.edx != ScopeVision::SunglassesVision)
            regs.edx = lens;
    });

    ObserveFixSetting("GRAPHICS.ScopeVisionMode", asi_settings::detail::ParseBool, [](int value) { ScopeVision::enabled = value != 0; });
}
