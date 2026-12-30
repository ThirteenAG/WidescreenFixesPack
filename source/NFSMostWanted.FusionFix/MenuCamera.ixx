module;

#include <stdafx.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

export module MenuCamera;

import ComVars;

namespace
{
    template<typename T>
    T& Field(uintptr_t base, size_t offset)
    {
        return *reinterpret_cast<T*>(base + offset);
    }

    struct MouseObject
    {
        FEObject* object;
        float x, y;
        uint32_t flags;
    };

    struct Package
    {
        char pad[12];
        const char* name;
        char data[156];
        MouseObject* buttons;
        int count;

        bool OverControl() const
        {
            for (int i = 0; i < count; ++i)
            {
                if (buttons[i].flags & 1)
                    return true;
            }
            return false;
        }
    };

    Package* (__thiscall* TopPackage)(void*);
    using SetSpeed = void(__thiscall*)(uintptr_t, float);
    SetSpeed Horizontal, Vertical, Zoom;
    struct Mouse
    {
        int dx, dy, wheel;
        bool down;
    };
    GameRef<Mouse> mouse;
    GameRef<int> idleTimer, idleDelay;
    struct Pad
    {
        const void* device;
        std::chrono::steady_clock::time_point time;
        float x, y, left, right;
        bool lb, rb;
    } pad{};

    bool keyOut{}, keyIn{};
    float zoomSpeed{};
    bool zooming{};

    bool Active()
    {
        return hWnd == GetForegroundWindow() && std::chrono::steady_clock::now() - pad.time < std::chrono::milliseconds(100);
    }

    bool IsPreview(const char* name)
    {
        constexpr const char* screens[] =
        {
            "CustomizeMain.fng",
            "CustomizeCategory.fng",
            "CustomizeCategory_BACKROOM.fng",
            "CustomizeGenericTop.fng",
            "CustomizeGenericTop_BACKROOM.fng",
            "CustomizeParts.fng",
            "CustomizeParts_BACKROOM.fng",
            "CustomizePerformance.fng",
            "CustomizePerformance_BACKROOM.fng",
            "Decals.fng",
            "Decals_BACKROOM.fng",
            "Paint.fng",
            "Paint_BACKROOM.fng",
            "Rims.fng",
            "Rims_BACKROOM.fng",
            "Spoilers.fng",
            "Spoilers_BACKROOM.fng",
        };
        for (auto screen : screens)
        {
            if (!_stricmp(name, screen))
                return true;
        }
        return false;
    }

    // A screen left while zoomed gives the lens back within a moment instead of in one frame.
    void ReturnLens(float& scale, bool& returning, float seconds)
    {
        if (!returning)
            return;
        scale = std::pow(scale, std::exp(-10.0f * seconds));
        if (std::abs(scale - 1.0f) < 0.005f)
        {
            scale = 1.0f;
            returning = false;
        }
    }

    // Adjust the rendered lens only. The mover owns the position, pitch limits and scripted shots.
    void UpdateLens(SafetyHookContext& regs)
    {
        static Package* previous{};
        static uintptr_t camera{};
        static float scale{ 1.0f };
        static bool returning{};
        auto package = *cFEng::pInstance ? TopPackage(*cFEng::pInstance) : nullptr;
        bool scripted = !Field<int>(regs.esi, 128);
        if (camera != regs.esi)
            scale = 1.0f;
        if (package != previous || scripted)
            returning = scale != 1.0f;
        previous = package;
        camera = regs.esi;
        float seconds = Field<float>(regs.ebp, 8);
        if (!scripted && package && package->name && IsPreview(package->name) && hWnd == GetForegroundWindow())
        {
            float speed = Active() ? zoomSpeed : 0.0f;
            float wheel = mouse.get().wheel && !package->OverControl() ? float(mouse.get().wheel) / 120.0f : 0.0f;
            if (speed || wheel)
            {
                scale *= std::exp(speed * seconds * 0.85f - wheel * 0.12f);
                returning = false;
            }
        }
        ReturnLens(scale, returning, seconds);
        if (scale != 1.0f && regs.ecx)
        {
            float angle = float(regs.ecx);
            float adjusted = std::clamp(angle * scale, 14.0f * 65536.0f / 360.0f, 85.0f * 65536.0f / 360.0f);
            scale = adjusted / angle;
            regs.ecx = static_cast<uint32_t>(adjusted);
        }
    }

    void Orbit(uintptr_t mover, float x, float y)
    {
        Horizontal(mover, x);
        Vertical(mover, y);
        idleTimer = idleDelay.get();
    }

    void ZoomViewer(uintptr_t mover, bool enabled)
    {
        float speed = enabled && Active() ? zoomSpeed : 0.0f;
        if (speed || zooming)
        {
            if (!keyOut && !keyIn && !mouse.get().wheel)
                Zoom(mover, speed);
            zooming = speed != 0.0f;
        }
    }

    SafetyHookInline garageHook;
    int __fastcall Garage(uintptr_t garage, void* edx, unsigned message, int a, int b, int c)
    {
        constexpr unsigned ScreenTick = 0xC98356BA;
        auto& shot = Field<uint32_t>(garage, 116);
        auto previous = shot;
        auto result = garageHook.unsafe_fastcall<int>(garage, edx, message, a, b, c);
        if (message != ScreenTick)
            return result;

        static bool turning{}, dragging{}, held{};
        auto package = TopPackage(*cFEng::pInstance);
        auto mover = Field<uintptr_t>(garage, 76);
        auto& cursor = mouse.get();
        bool pressed = cursor.down && !held;
        held = cursor.down;
        if (!held || hWnd != GetForegroundWindow())
            dragging = false;

        // A new shot owns the mover again. Even a zero speed setter cancels a scripted shot.
        if (!mover || previous != shot)
        {
            turning = dragging = zooming = false;
            return result;
        }

        auto name = package && package->name ? package->name : "";
        bool preview = IsPreview(name);
        bool showcase = !_stricmp(name, "Showcase.fng");
        if (zoomSpeed || zooming)
            ZoomViewer(mover, showcase);
        if (pressed && hWnd == GetForegroundWindow())
            dragging = preview && !package->OverControl();

        float x{}, y{};
        if (preview && dragging)
        {
            // The mover integrates speed over time. Mouse deltas already cover a whole frame.
            float scale = float(SimRate) / 60.0f;
            x = float(cursor.dx) * scale;
            y = float(cursor.dy) * scale;
        }
        else if ((preview || showcase) && !held && Active())
        {
            x = -pad.x;
            y = -pad.y;
        }

        if (x || y)
            Orbit(mover, x, y);
        else if (turning && Field<int>(mover, 128) == 1 && !(showcase && held))
            Orbit(mover, 0.0f, 0.0f);
        turning = x || y || (showcase && held);
        return result;
    }

}

export namespace MenuCamera
{
    bool RaceMenuHasControl()
    {
        auto package = *cFEng::pInstance ? TopPackage(*cFEng::pInstance) : nullptr;
        if (!package || !package->name)
            return false;
        auto name = package->name;
        if (!_strnicmp(name, "WS_", 3))
            name += 3;
        return _strnicmp(name, "HUD_", 4) && _strnicmp(name, "FadeScreen", 10) && _strnicmp(name, "Loading", 7);
    }

    bool AtPauseMenu()
    {
        auto package = *cFEng::pInstance ? TopPackage(*cFEng::pInstance) : nullptr;
        return package && package->name && !_stricmp(package->name, "Pause_Main.fng");
    }

    // The movie screen can stay up between two movie player instances.
    bool MovieScreen()
    {
        auto package = *cFEng::pInstance ? TopPackage(*cFEng::pInstance) : nullptr;
        if (!package || !package->name)
            return false;
        auto name = package->name;
        if (!_strnicmp(name, "WS_", 3))
            name += 3;
        return !_stricmp(name, "FEAnyMovie.fng") || !_stricmp(name, "InGameAnyMovie.fng") ||
            !_stricmp(name, "MW_LS_AttractFMV.fng") || !_stricmp(name, "MW_LS_IntroFMV.fng") || !_stricmp(name, "LS_IntroFMV.fng");
    }

    void ReadKeys(const uint8_t* keys)
    {
        keyOut = keys[DIK_9] != 0;
        keyIn = keys[DIK_0] != 0;
    }

    void ReadPad(const void* device, float x, float y, const DIJOYSTATE2* state, bool separate)
    {
        // Match the front end's per-axis response after the controller dead zone.
        auto response = [](float axis)
        {
            return std::copysign(std::max(0.0f, std::abs(axis) - 0.3f) / 0.7f, axis);
        };
        x = response(x);
        y = response(y);
        float left = std::max(0.0f, (state->lZ - 32768) / 32767.0f);
        float right = separate ? std::max(0.0f, (state->lRz - 32768) / 32767.0f) : std::max(0.0f, (32767 - state->lZ) / 32767.0f);
        bool lb = (state->rgbButtons[4] & 0x80) != 0;
        bool rb = (state->rgbButtons[5] & 0x80) != 0;
        if (!pad.device || device == pad.device || x || y || left || right || lb || rb)
            pad = { device, std::chrono::steady_clock::now(), x, y, left, right, lb, rb };
    }

    void PollZoom(float* actions, int out, int in)
    {
        static Package* previous{};
        static bool ready{};
        zoomSpeed = 0.0f;
        auto package = *cFEng::pInstance ? TopPackage(*cFEng::pInstance) : nullptr;
        if (!actions || !package || !package->name || !Active())
        {
            previous = nullptr;
            return;
        }
        bool map = !_stricmp(package->name, "WorldMapMain.fng");
        bool preview = IsPreview(package->name);
        if (!map && !preview && _stricmp(package->name, "Showcase.fng"))
        {
            previous = nullptr;
            return;
        }

        // Require a release on entry and between map steps.
        if (package != previous)
            ready = false;
        previous = package;
        if (!preview && pad.lb && !keyOut)
            actions[out] = 0.0f;
        if (!preview && pad.rb && !keyIn)
            actions[in] = 0.0f;
        if (pad.left < 0.12f && pad.right < 0.12f)
            ready = true;
        if (!ready)
            return;

        if (!map)
            zoomSpeed = pad.left - pad.right;
        else if (std::abs(pad.left - pad.right) >= 0.5f)
        {
            actions[pad.left > pad.right ? out : in] = 1.0f;
            ready = false;
        }
    }

    bool UpdatePrompt(FEObject* object, bool controller, bool ps)
    {
        const char* texture;
        // The same textures also appear on tab and sort controls. Only replace these screen objects.
        switch (object->GUID)
        {
            case 0x00106889:
                texture = !controller ? "PC_ARROW_KEYS" : "SHOWCASE_STICK";
                break;
            case 0x001068C1:
                texture = !controller ? "PC_GREATERTHAN_LESSTHAN_KEYS" : (ps ? "PS_ZOOM" : "XBOX_ZOOM");
                break;
            case 0x00122BA5:
                texture = !controller ? "L1" : (ps ? "PS_LT" : "XBOX_LT");
                break;
            case 0x00122BA6:
                texture = !controller ? "R1" : (ps ? "PS_RT" : "XBOX_RT");
                break;
            default:
                return false;
        }
        auto handle = bStringHash(texture);
        if (object->Handle != handle)
        {
            object->Handle = handle;
            object->Flags |= 0x2400000;
        }
        return true;
    }

    void Init()
    {
        auto lens = hook::pattern("C1 E9 1F 03 CA 8B 56 1C 66 89 8A C4 00 00 00");
        static auto LensHook = safetyhook::create_mid(lens.get_first(8), UpdateLens);
        TopPackage = reinterpret_cast<decltype(TopPackage)>(hook::pattern("8B 40 0C 85 C0 74 0E 8B 48 20 85 C9 75 09 8B 40 08 85 C0 75 F2 33 C0 C3").get_first(-9));
        auto drag = hook::pattern("A1 ? ? ? ? A3 ? ? ? ? A0 ? ? ? ? 84 C0 5F 74 ? DB 05");
        idleDelay.SetAddress(*drag.get_first<int*>(1));
        idleTimer.SetAddress(*drag.get_first<int*>(6));
        mouse.SetAddress(*drag.get_first<Mouse*>(22));
        garageHook = safetyhook::create_inline(hook::pattern("56 8B F1 77 50 74 37 3D DC BB D4 0A 74 18").get_first(-9), Garage);
        Vertical = reinterpret_cast<SetSpeed>(hook::pattern("8B 54 24 04 C7 81 80 00 00 00 01 00 00 00 89 91 24 01 00 00 C2 04 00").get_first(-166));
        Horizontal = reinterpret_cast<SetSpeed>(hook::pattern("8B 54 24 04 C7 81 80 00 00 00 01 00 00 00 89 91 28 01 00 00 C2 04 00").get_first(-166));
        Zoom = reinterpret_cast<SetSpeed>(hook::pattern("8B 54 24 04 C7 81 80 00 00 00 01 00 00 00 89 91 20 01 00 00 C2 04 00").get_first(-166));
    }
}
