#pragma once

namespace world
{
    pcsx2::GameFunction<void()> initialiseGangs;
    pcsx2::Patch generatorCount, wheelSkid;
    pcsx2::GameCallback<void()> resetCallback;
    pcsx2::GameFunction<void(uintptr_t)> serviceMusic;
    pcsx2::GameFunction<uintptr_t()> findVehicle;
    pcsx2::GameCallback<void(uintptr_t)> radioCallback;
    uintptr_t previous;
    int station = -1;
    bool keepRadio;

    void Reset()
    {
        initialiseGangs();
        // ReInit clears emergency vehicle counts but leaves the previous game's
        // dispatch timestamps behind. The new game clock starts at zero.
        *reinterpret_cast<uint32_t*>(0x415F58) = 0;
        *reinterpret_cast<uint32_t*>(0x415F5C) = 0;
        // A mission can restrict a gang to a single model. New games start without overrides.
        for (unsigned i = 0; i < 9; ++i)
            *reinterpret_cast<int8_t*>(0x67D034 + i * 16) = -1;
        controls::follow = {};
        previous = 0;
        station = -1;
    }

    bool RegularRadio(uintptr_t vehicle)
    {
        if (!vehicle)
            return false;
        switch (*reinterpret_cast<int16_t*>(vehicle + 0x70))
        {
            case 107:
            case 116:
            case 117:
            case 120:
            case 122:
            case 123:
                return false;
            default:
                return true;
        }
    }

    void Radio(uintptr_t manager)
    {
        auto vehicle = (keepRadio || controls::reverseRadio) ? findVehicle() : 0;
        if (RegularRadio(vehicle))
        {
            auto& channel = *reinterpret_cast<uint8_t*>(vehicle + 0x258);
            if (keepRadio && vehicle != previous && station >= 0)
                channel = uint8_t(station);
            if (controls::reverseRadio && (channel <= 8 || channel == 10))
            {
                // Station 9 is police dispatch. The ordinary dial wraps through silence.
                channel = channel == 0 ? 10 : channel == 10 ? 8 : channel - 1;
                controls::reverseRadio = false;
            }
            if (keepRadio && (channel <= 8 || channel == 10))
                station = channel;
        }
        previous = vehicle;
        serviceMusic(manager);
    }

    void Install()
    {
        // ProcessWheel only initializes bAlreadySkidding once. Clear it in
        // the branch delay slot before testing the previous state of each
        // wheel. The nonzero path still sets it before applying traction loss.
        static constexpr uint32_t clearSkid = 0xA380AFE8; // sb zero, -0x5018(gp)
        if (wheelSkid.create(injector::detail::backend, 0x1BFB0C, &clearSkid, 1) != PCSX2_HOOK_OK ||
            wheelSkid.enable() != PCSX2_HOOK_OK)
            std::snprintf(OSDText[0], OSDStringSize, "GTA III wheel patch failed");

        // LHU can never produce a value less than -1. Test for the unlimited
        // count (0xFFFF) with XORI and retain the original decrement and bookkeeping.
        static constexpr uint32_t finite = 0x3861FFFF;
        if (generatorCount.create(injector::detail::backend, 0x2BEF94, &finite, 1) != PCSX2_HOOK_OK ||
            generatorCount.enable() != PCSX2_HOOK_OK)
            std::snprintf(OSDText[0], OSDStringSize, "GTA III generator patch failed");
        initialiseGangs.bind(0x322090);
        resetCallback.bind(Reset);
        injector::MakeCALL(0x27B2D8, resetCallback.address());
        serviceMusic.bind(0x2F7900);
        findVehicle.bind(0x2916A0);
        radioCallback.bind(Radio);
        injector::MakeCALL(0x2F871C, radioCallback.address());
    }
}
