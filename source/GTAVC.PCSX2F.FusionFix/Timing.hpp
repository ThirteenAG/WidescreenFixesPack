#pragma once
#include "ps2/patches.hpp"

namespace
{
    namespace timing
    {
        struct Site { uintptr_t address; uint32_t expected; };
        constexpr Site flashes[] = {
            { 0x2D9E7C, 0x30420008 }, { 0x2D9ED8, 0x30420008 }, { 0x2D9F30, 0x30420008 },
            { 0x2DA024, 0x30420004 }, { 0x2DA080, 0x30420008 }, { 0x2DA1D0, 0x30420004 },
            { 0x2DA31C, 0x30630004 }, { 0x2DA3B8, 0x30630004 }, { 0x2DB4F4, 0x30630004 },
            { 0x2DB70C, 0x30630004 }, { 0x2DBB78, 0x30630008 }, { 0x311F40, 0x30420001 }
        };
        // Both running-script timers and the active on-screen clock convert
        // the time step to whole milliseconds independently.
        constexpr Site clocks[] = {
            { 0x210A14, 17 }, { 0x210A74, 18 }, { 0x2BBCFC, 10 }
        };
        // LUI/ORI pairs in CPed::FinishLaunchCB. The two locomotion
        // blends each have a base speed and an animation coefficient.
        struct Launch { uintptr_t address; uint32_t high, low; };
        constexpr Launch launch[] = {
            { 0x19FEE0, 0x3C023DCC, 0x3442CCCD },
            { 0x19FF00, 0x3C023D4C, 0x3443CCCC },
            { 0x19FF0C, 0x3C023E2E, 0x3442147B },
            { 0x19FF3C, 0x3C023D8F, 0x34435C29 },
            { 0x19FF48, 0x3C023DCC, 0x3442CCCD }
        };
        // CVehicle::ProcessDelayedExplosion truncates timestep * 1000/60.
        // At normal speed this consumes 27 ticks at 30 Hz but only 13 twice
        // at 60 Hz. Split the whole-step count by frame parity, as in III.
        // The native branch at 1872D0 still joins the saturating subtraction.
        constexpr uint32_t originalTicks[] = {
            0x3C034F00, 0x44830000, 0x00000000, 0x46011042, 0x46010036,
            0x00000000, 0x45010005, 0x30A6FFFF, 0x46000864, 0x44040800
        };
        constexpr uint32_t splitTicks[] = {
            0x8F83EFFC, 0x30630001, // lw v1, frameCounter(gp), andi v1, v1, 1
            0x30A6FFFF, 0x46011042, // old count in a2, mul.s f1, f2, f1
            0x46010840, 0x46000864, // add.s f1, f1, f1, cvt.w.s f1, f1
            0x44040800, 0x00000000, // mfc1 a0, f1
            0x00832021, 0x00042042  // addu a0, a0, v1, srl a0, a0, 1
        };
        static_assert(sizeof(originalTicks) == sizeof(splitTicks));
        constexpr unsigned tickPairs = sizeof(splitTicks) / (2 * sizeof(uint32_t));
        using Collect = void(uintptr_t, uintptr_t, int);
        pcsx2::GameFunction<Collect> collect;
        pcsx2::GameCallback<Collect> waitCallback;

        void WaitParameters(uintptr_t script, uintptr_t ip, int count)
        {
            collect(script, ip, count);
            // WAIT stores game time + parameter at script + 7C. Preserve
            // cinematic deadlines on the native 33 ms grid at normal speed.
            const float step = *reinterpret_cast<const float*>(0x4BAB64);
            auto& ms = *reinterpret_cast<int32_t*>(0x59D440);
            if (Letterbox() && step > 0.8167f && step < 0.85f && ms > 0 && ms <= INT32_MAX - 32)
                ms = ((ms + 32) / 33) * 33;
        }

        using AddAnimation = uintptr_t(uintptr_t, int, int);
        pcsx2::GameFunction<AddAnimation> addAnimation;
        pcsx2::GameCallback<AddAnimation> startCallback;

        uintptr_t StartMovement(uintptr_t clump, int group, int id)
        {
            const auto association = addAnimation(clump, group, id);
            // The one-shot start precedes both walk and sprint cycles.
            // At 60 Hz the cycle takes over two half steps too early.
            if (association && id == 4)
            {
                auto& speed = *reinterpret_cast<float*>(association + 0x20);
                if (speed == 1.0f)
                    speed = 13.0f / 14.0f;
            }
            return association;
        }

        pcsx2::GameFunction<void(uintptr_t)> automobile;
        pcsx2::GameCallback<void(uintptr_t)> controlCallback;

        void AutomobileControl(uintptr_t car)
        {
            // Match both initial response and sustained stopping distance.
            // Two half steps apply the brake earlier than one native step.
            static uintptr_t lastCar;
            static uint32_t lastFrame;
            const float step = *reinterpret_cast<const float*>(0x4BAB64);
            const auto handling = *reinterpret_cast<const uintptr_t*>(car + 0x120);
            if (!handling || (*reinterpret_cast<const uint8_t*>(car + 0x48) >> 3) != 0 ||
                *reinterpret_cast<const float*>(car + 0x1F4) < 0.95f || step < 0.81f || step > 0.86f)
                return automobile(car);
            auto& grip = *reinterpret_cast<float*>(handling + 0xA4);
            const float saved = grip;
            const auto frame = *reinterpret_cast<const uint32_t*>(0x4BAB6C);
            const bool held = lastCar == car && frame - lastFrame == 1;
            lastCar = car;
            lastFrame = frame;
            grip = saved * (held ? 1.014f : 0.62f);
            automobile(car);
            grip = saved;
        }

        using Fire = int(uint32_t*, uintptr_t, uintptr_t);
        pcsx2::GameFunction<Fire> fire;
        pcsx2::GameCallback<Fire> rifleCallback;

        int RifleFire(uint32_t* weapon, uintptr_t player, uintptr_t source)
        {
            const int result = fire(weapon, player, source);
            // The Ruger fires when the game clock passes its 149 ms
            // deadline. At normal speed that takes five native updates.
            // Keep the deadline between the ninth and tenth half steps.
            const float step = *reinterpret_cast<const float*>(0x4BAB64);
            const uint32_t now = *reinterpret_cast<const uint32_t*>(0x4BAB54);
            if (weapon[0] == 27 && weapon[4] - now == 149 && step > 0.81f && step < 0.86f)
                weapon[4] = now + 158;
            return result;
        }

        struct WeaponInfo
        {
            uint8_t data[0x38];
            float start, end, fireTime;
            float secondaryStart, secondaryEnd, secondaryFireTime;
            uint8_t tail[0x14];
        };
        static_assert(sizeof(WeaponInfo) == 100);
        using Info = const WeaponInfo*(int);
        pcsx2::GameFunction<Info> weaponInfo;
        pcsx2::GameCallback<Info> attackCallback;

        const WeaponInfo* AttackInfo(int type)
        {
            const auto* info = weaponInfo(type);
            if (type != 33)
                return info;
            // Minigun frames 11 to 12 span one native update. The loop
            // restarts only after passing its end. Put that threshold
            // halfway between the first and second half steps.
            static WeaponInfo minigun;
            minigun = *info;
            minigun.end = minigun.start + 1.5f / 60.0f;
            minigun.secondaryEnd = minigun.secondaryStart + 1.5f / 60.0f;
            return &minigun;
        }

        constexpr unsigned count = 13 + tickPairs + sizeof(launch) / sizeof(*launch) + sizeof(flashes) / sizeof(*flashes) + sizeof(clocks) / sizeof(*clocks);
        pcsx2::Patch changes[count];
        pcsx2::GameFunction<void()> updateTimer;
        pcsx2::GameCallback<void()> timerCallback;
        bool available;
        volatile uint32_t scriptMilliseconds;
        float remainder;

        void Tick()
        {
            updateTimer();
            if (!changes[1].enabled())
                return;
            // Each hardware millisecond is 294912 cycles. The native
            // conversion discards the fractional part on every tick.
            const float delta = float(*reinterpret_cast<const uint32_t*>(0x4BAB4C)) *
                *reinterpret_cast<const float*>(0x4BAB60) / 294912.0f;
            if (delta > 0 && delta < 60 && !*reinterpret_cast<const uint8_t*>(0x4BA2D8))
            {
                remainder += delta - int(delta);
                if (remainder >= 1.0f)
                {
                    remainder -= 1.0f;
                    ++*reinterpret_cast<uint32_t*>(0x4BAB54);
                    ++*reinterpret_cast<uint32_t*>(0x4BAB58);
                }
            }
            const auto elapsed = *reinterpret_cast<const uint32_t*>(0x4BAB54) -
                *reinterpret_cast<const uint32_t*>(0x4BAB5C);
            scriptMilliseconds = elapsed < 61 ? elapsed : 60;
        }

        int menuRate;

        void UpdateLimit()
        {
            if (!available)
                return;
            const bool sixty = menuRate && Menu() ? menuRate == 60 : changes[1].enabled();
            if (sixty == changes[0].enabled())
                return;
            const auto status = sixty ? changes[0].enable() : changes[0].disable();
            if (status != PCSX2_HOOK_OK)
                Rejected(status);
        }

        void Set(bool sixty)
        {
            if (!available || sixty == changes[1].enabled())
                return;
            for (unsigned i = 1; i < count; ++i)
            {
                auto status = sixty ? changes[i].enable() : changes[i].disable();
                if (status != PCSX2_HOOK_OK)
                {
                    while (i > 1)
                    {
                        --i;
                        if (sixty) changes[i].disable();
                        else changes[i].enable();
                    }
                    return Rejected(status);
                }
            }
            remainder = 0;
            scriptMilliseconds = 0;
        }

        bool Install()
        {
            auto word = [](uintptr_t a) { return *reinterpret_cast<const uint32_t*>(a); };
            if (word(0x277B8C) != 0x28420002 || word(0x308D7C) != 0x2402003C ||
                word(0x30ACA8) != 0x2404001E || word(0x2C8DD0) != 0x3084000F ||
                word(0x19FF98) != 0x3C024108 || !Calls(0x19FFA4, 0x28E330) ||
                !Calls(0x277BA4, 0x2A3870))
                return false;
            if (!Calls(0x35B59C, 0x159AE0) || weaponInfo.bind(0x159AE0) != PCSX2_HOOK_OK ||
                attackCallback.bind(AttackInfo) != PCSX2_HOOK_OK)
                return false;
            if (!Calls(0x1CF120, 0x158700) || !Calls(0x1CF458, 0x158700) ||
                fire.bind(0x158700) != PCSX2_HOOK_OK || rifleCallback.bind(RifleFire) != PCSX2_HOOK_OK)
                return false;
            if (!Calls(0x1D0D30, 0x129E40) || word(0x1D0D34) != 0x24060004 ||
                addAnimation.bind(0x129E40) != PCSX2_HOOK_OK || startCallback.bind(StartMovement) != PCSX2_HOOK_OK)
                return false;
            if (word(0x4B3038) != 0x1674C0 || word(0x15DA24) != 0x3C024334 ||
                automobile.bind(0x1674C0) != PCSX2_HOOK_OK || controlCallback.bind(AutomobileControl) != PCSX2_HOOK_OK)
                return false;
            if (word(0x15D728) != 0x3C023E4C || word(0x15D72C) != 0x3443CCCD ||
                !Calls(0x15D700, 0x27B7F0) || !Calls(0x20A1BC, 0x211BF0) || word(0x1872D0) != 0x10000008 ||
                word(0x1872D4) != 0x30A3FFFF ||
                std::memcmp(reinterpret_cast<const void*>(0x1872A8), originalTicks, sizeof(originalTicks)) ||
                collect.bind(0x211BF0) != PCSX2_HOOK_OK || waitCallback.bind(WaitParameters) != PCSX2_HOOK_OK)
                return false;
            for (auto site : flashes)
                if (word(site.address) != site.expected)
                    return false;
            for (auto site : clocks)
                if (word(site.address) != 0x46000864 ||
                    word(site.address + 4) != (0x44000800 | (site.expected << 16)))
                    return false;

            for (auto site : launch)
                if (word(site.address) != site.high || word(site.address + 4) != site.low)
                    return false;

            unsigned index = 0;
            auto patch = [&](uintptr_t address, uint32_t value)
            {
                return changes[index++].create(injector::detail::backend, address, &value, 1) == PCSX2_HOOK_OK;
            };
            // Wait one vertical blank and keep the radio name for two seconds.
            if (!patch(0x277B8C, 0x28420001) || !patch(0x308D7C, 0x24020078) ||
                !patch(0x30ACA8, 0x2404003C) ||
                // As in III, gravity precedes displacement. Halving the
                // step adds 70 * 0.008 * (50 / 60) / 2 to effective impulse.
                // Nearest single LUI to 8.5 - 0.233 is 8.25.
                !patch(0x19FF98, 0x3C024104) ||
                // Phone proximity is tested once per 16 frames at 30 Hz.
                !patch(0x2C8DD0, 0x3084001F))
                return false;
            for (auto site : flashes)
                if (!patch(site.address, site.expected + (site.expected & 0xFFFF)))
                    return false;
            // The flat jump lands on step 18 at 30 Hz and 35 at 60 Hz
            // after the vertical correction. Preserve the 30 Hz distance.
            for (auto site : launch)
            {
                uint32_t bits = (site.high << 16) | (site.low & 0xFFFF);
                float speed;
                std::memcpy(&speed, &bits, sizeof(speed));
                speed *= 36.0f / 35.0f;
                std::memcpy(&bits, &speed, sizeof(bits));
                const uint32_t pair[] = {
                    (site.high & 0xFFFF0000) | (bits >> 16),
                    (site.low & 0xFFFF0000) | (bits & 0xFFFF)
                };
                if (changes[index++].create(injector::detail::backend, site.address, pair, 2) != PCSX2_HOOK_OK)
                    return false;
            }
            const auto address = reinterpret_cast<uintptr_t>(&scriptMilliseconds);
            for (auto site : clocks)
            {
                const uint32_t reg = site.expected;
                // lui reg, hi(address) followed by lw reg, lo(address)(reg)
                const uint32_t pair[] = {
                    0x3C000000 | reg << 16 | ((address + 0x8000) >> 16),
                    0x8C000000 | reg << 21 | reg << 16 | (address & 0xFFFF)
                };
                if (changes[index++].create(injector::detail::backend, site.address, pair, 2) != PCSX2_HOOK_OK)
                    return false;
            }
            // Matching the native input decay alone (0.2202041) leaves
            // the car behind during turn-in at 60 Hz. Use 0.236 for
            // the player input blend at +2D0, measured with the lock below.
            constexpr uint32_t steering[] = { 0x3C023E71, 0x3443A9FC };
            if (changes[index++].create(injector::detail::backend, 0x15D728, steering, 2) != PCSX2_HOOK_OK)
                return false;
            // Scale the automobile steering lock by 180/169 at 60 Hz.
            // Player input only. Traffic uses its own steering calculation.
            if (!patch(0x15DA24, 0x3C024329) || !patch(0x4B3038, controlCallback.address()))
                return false;
            if (!patch(0x1D0D30, 0x0C000000u | (startCallback.address() >> 2)))
                return false;
            if (!patch(0x20A1BC, 0x0C000000u | (waitCallback.address() >> 2)))
                return false;
            if (!patch(0x35B59C, 0x0C000000u | (attackCallback.address() >> 2)))
                return false;
            const uint32_t rifleCall = 0x0C000000u | (rifleCallback.address() >> 2);
            if (!patch(0x1CF120, rifleCall) || !patch(0x1CF458, rifleCall))
                return false;
            for (unsigned i = 0; i < tickPairs; ++i)
                if (changes[index++].create(injector::detail::backend, 0x1872A8 + i * 8,
                                            splitTicks + 2 * i, 2) != PCSX2_HOOK_OK)
                    return false;
            updateTimer.bind(0x2A3870);
            timerCallback.bind(Tick);
            injector::MakeCALL(0x277BA4, timerCallback.address());
            available = true;
            return true;
        }
    }

    auto& gameplayRate = timing::changes[1];
    pcsx2::GameFunction<void()> suspendClock, resumeClock;
    pcsx2::GameCallback<void()> loadStart, loadEnd;
    char previousLimit;

    void StartIsland()
    {
        suspendClock();
        previousLimit = FrameLimitUnthrottle;
        if (console::ps2settings::boolean(settings[7], true))
            FrameLimitUnthrottle = 1;
    }

    void FinishIsland()
    {
        FrameLimitUnthrottle = previousLimit;
        resumeClock();
    }

    pcsx2::GameFunction<void(const float*)> loadScene;
    pcsx2::GameCallback<void(const float*)> sceneCallback;

    void LoadScene(const float* position)
    {
        const auto previous = FrameLimitUnthrottle;
        if (console::ps2settings::boolean(settings[7], true))
            FrameLimitUnthrottle = 1;
        loadScene(position);
        FrameLimitUnthrottle = previous;
    }

    void InstallTiming()
    {
        // Script LOAD_SCENE collects a position between timer stop and update.
        if (Calls(0x36D1F8, 0x2A3700) && Calls(0x36D20C, 0x2E8A40) && Calls(0x36D214, 0x2A3870))
        {
            loadScene.bind(0x2E8A40);
            sceneCallback.bind(LoadScene);
            injector::MakeCALL(0x36D20C, sceneCallback.address());
        }
        else
            std::strcpy(OSDText[2], "Vice City scene loading differs");
        if (!timing::Install())
            std::strcpy(OSDText[2], "Vice City frame limiter differs");
        if (Calls(0x2ED1F8, 0x2A3810) && Calls(0x2ED4CC, 0x2A3790))
        {
            suspendClock.bind(0x2A3810);
            resumeClock.bind(0x2A3790);
            loadStart.bind(StartIsland);
            loadEnd.bind(FinishIsland);
            injector::MakeCALL(0x2ED1F8, loadStart.address());
            injector::MakeCALL(0x2ED4CC, loadEnd.address());
        }
        else
            std::strcpy(OSDText[2], "Vice City island loading differs");
    }
}
