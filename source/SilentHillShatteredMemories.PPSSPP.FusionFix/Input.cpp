#include "Game.hpp"
#include "Shared/Console/PspRightStick.hpp"
#include "Shared/Console/Debug/Config.hpp"
#ifdef WFP_CONSOLE_DEBUG
#include "Shared/Console/Debug/PortableView.hpp"
#endif
#include <algorithm>
#include <cmath>

// Dual analog controls: the left stick walks and sidesteps, the right stick
// turns Harry and aims his flashlight. The game's movement code still knows
// both; its controls just never fill in the sidestep.
namespace shsm
{
    namespace
    {
        // The game's actions, filled from its button and axis tables once per frame.
        struct Actions
        {
            float forward, sidestep, look, turn;
        };

        SafetyMipsInline actionHook, moveHook, turnHook, pitchHook;
        injector::hook_back<void(uintptr_t)> updateActions;
        injector::hook_back<void(uintptr_t, float*, float*, float*)> readMove, readTurn;
        injector::hook_back<uintptr_t(uintptr_t, uintptr_t, uintptr_t, bool, float, float)> updatePitch;
        Actions* actions;
        PspRightStick hostStick;
        float leftX, rightX, rightY;

        float Axis(uint8_t value)
        {
            return std::clamp((128.0f - float(value)) / 127.0f, -1.0f, 1.0f);
        }

        float Larger(float a, float b)
        {
            return std::fabs(a) >= std::fabs(b) ? a : b;
        }

        int ReadPad(SceCtrlData* pad, int count)
        {
            const int result = sceCtrlReadBufferPositive(pad, count);
            leftX = rightX = rightY = 0.0f;
#ifdef WFP_CONSOLE_DEBUG
            if (portable_view::sample() && result > 0)
            {
                pad->Buttons = 0;
                pad->Lx = pad->Ly = pad->Rsrv[0] = pad->Rsrv[1] = 128;
                return result;
            }
#endif
            if (result <= 0 || (pad->Buttons & PSP_CTRL_HOLD))
                return result;
            leftX = Axis(pad->Lx);
            hostStick.Poll(sceKernelGetSystemTimeLow());
            if (hostStick.Mapped())
            {
                rightX = Axis(pad->Rsrv[0]);
                rightY = Axis(pad->Rsrv[1]);
                return result;
            }
            // Without a right-stick binding in PPSSPP, the controller's right stick (Z and RZ).
            float x{}, y{};
            if (sceIoDevctl("kemulator:", 0x33, reinterpret_cast<void*>(11), 0, &x, sizeof(x)) >= 0 &&
                sceIoDevctl("kemulator:", 0x33, reinterpret_cast<void*>(14), 0, &y, sizeof(y)) >= 0 &&
                std::isfinite(x) && std::isfinite(y))
            {
                rightX = -std::clamp(x, -1.0f, 1.0f);
                rightY = std::clamp(y, -1.0f, 1.0f);
            }
            return result;
        }

        // Fixed views, puzzles and the phone camera take either stick.
        void UpdateActions(uintptr_t pad)
        {
            updateActions.fun(pad);
            actions->turn = Larger(actions->turn, rightX);
            actions->look = Larger(actions->look, rightY);
        }

        // Some of Harry's animations only go straight ahead; the left stick steers them.
        bool StraightOnly(uintptr_t player)
        {
            constexpr unsigned animation = 596, flags = 16, straight = 0x1000;
            return at<uint32_t>(at<uintptr_t>(at<uintptr_t>(player + animation)) + flags) & straight;
        }

        bool CanMove(uintptr_t player)
        {
            const auto method = at<uintptr_t>(player + 48) + 280;
            return injector::cstd<int(uintptr_t)>::call(at<uintptr_t>(method + 4), player + at<int16_t>(method)) != 0;
        }

        void ReadMove(uintptr_t player, float* sidestep, float* forward, float* amount)
        {
            readMove.fun(player, sidestep, forward, amount);
            if (!CanMove(player) || StraightOnly(player))
                return;
            const float x = leftX, y = actions->forward;
            const float length = std::sqrt(x * x + y * y);
            constexpr float deadzone = 0.35f;
            if (length < deadzone)
                return;
            *sidestep = x;
            *forward = y;
            *amount = std::min(length, 1.0f);
        }

        void ReadTurn(uintptr_t player, float* turn, float* look, float* amount)
        {
            const Actions native = *actions;
            actions->turn = StraightOnly(player) ? Larger(leftX, rightX) : rightX;
            actions->look = rightY;
            readTurn.fun(player, turn, look, amount);
            *actions = native;
        }

        uintptr_t UpdatePitch(uintptr_t camera, uintptr_t setup, uintptr_t zone, bool scripted, float time, float pitch)
        {
            const float native = actions->look;
            actions->look = rightY;
            const auto result = updatePitch.fun(camera, setup, zone, scripted, time, pitch);
            actions->look = native;
            return result;
        }
    } // namespace

    void InstallInput()
    {
        if (!dualAnalog)
            return;
        hostStick.Initialize(sceKernelGetSystemTimeLow());
        const auto input = injector::GetBranchDestination(sites::readMove + 0x40).as_int();
        actions = reinterpret_cast<Actions*>(Absolute(input, 0, 8));
        injector::MakeCALL(sites::readPad, ReadPad);
        actionHook = safetymips::create_inline(sites::updateActions, UpdateActions);
        moveHook = safetymips::create_inline(sites::readMove, ReadMove);
        turnHook = safetymips::create_inline(sites::readTurn, ReadTurn);
        pitchHook = safetymips::create_inline(sites::updatePitch, UpdatePitch);
        updateActions.fun = actionHook.original<decltype(updateActions.fun)>();
        readMove.fun = moveHook.original<decltype(readMove.fun)>();
        readTurn.fun = turnHook.original<decltype(readTurn.fun)>();
        updatePitch.fun = pitchHook.original<decltype(updatePitch.fun)>();
    }
} // namespace shsm
