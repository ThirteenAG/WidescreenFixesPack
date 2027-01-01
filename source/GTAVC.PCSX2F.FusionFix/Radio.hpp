#pragma once

namespace vc::radio
{
    pcsx2::GameFunction<uintptr_t(uintptr_t)> audioVehicle;
    pcsx2::GameCallback<uintptr_t(uintptr_t)> onEnter;
    pcsx2::GameFunction<int(uintptr_t)> change;
    pcsx2::GameCallback<int(uintptr_t)> onChange;
    pcsx2::GameFunction<int(uintptr_t)> lawEnforcement;
    pcsx2::GameCallback<int(uintptr_t)> checkRadio;
    int CheckRadio(uintptr_t car)
    {
        const int restricted = lawEnforcement(car);
        // The native handler adds one after the police and special radio
        // checks. Adding eight first steps back once modulo ten stations.
        if (!restricted && reverseRadio && car == vehicle() &&
            *reinterpret_cast<const int16_t*>(car + 0x54) != 0xD8)
        {
            auto& delta = *reinterpret_cast<unsigned*>(0x4BB044);
            delta = (delta + 8) % 10;
            reverseRadio = false;
        }
        return restricted;
    }

    int last = -1;
    uintptr_t tuned;
    bool keep;

    bool Ordinary(uintptr_t car)
    {
        if (!car)
            return false;
        // The constructor assigns fixed stations (including silence) to some
        // models. Police and mission-specific services choose their own audio.
        switch (*reinterpret_cast<const int16_t*>(car + 0x54))
        {
            case 0xD7: case 0xBB: case 0xAB: case 0xE7: case 0xC3: case 0xC2:
            case 0xBD: case 0x9B: case 0xA6: case 0xC1: case 0xA2: case 0xA3:
            case 0xCA: case 0xE3: case 0xDA: case 0xD8:
                return false;
        }
        return !lawEnforcement(car);
    }

    uintptr_t Enter(uintptr_t audio)
    {
        const auto car = audioVehicle(audio);
        // Audio can see the vehicle being entered at ped + 5B4 before
        // FindPlayerVehicle reports the player seated. Use its result here.
        if (!keep || tuned == car || !Ordinary(car))
            return car;
        auto& station = *reinterpret_cast<uint8_t*>(car + 0x238);
        if (station <= 9)
        {
            if (last < 0)
                last = station;
            else
                station = uint8_t(last);
            tuned = car;
        }
        return car;
    }

    int Change(uintptr_t manager)
    {
        const bool retuning = *reinterpret_cast<const int*>(0x4BB044) != 0;
        const int result = change(manager);
        if (keep && retuning && unsigned(result) <= 9 && Ordinary(vehicle()))
            last = result;
        return result;
    }

    void Install()
    {
        if (!Calls(0x30B328, 0x2393C0) ||
            !Calls(0x30B188, 0x309100) || !Calls(0x30B3AC, 0x186410))
        {
            std::strcpy(OSDText[2], "Vice City radio code differs");
            return;
        }
        audioVehicle.bind(0x2393C0);
        lawEnforcement.bind(0x186410);
        if (Calls(0x30AC54, 0x186410) && checkRadio.bind(CheckRadio) == PCSX2_HOOK_OK)
            injector::MakeCALL(0x30AC54, checkRadio.address());
        change.bind(0x309100);
        onEnter.bind(Enter);
        onChange.bind(Change);
        injector::MakeCALL(0x30B328, onEnter.address());
        injector::MakeCALL(0x30B188, onChange.address());
    }
}
