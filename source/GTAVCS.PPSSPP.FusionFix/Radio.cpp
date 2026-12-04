#include "Game.hpp"

// MAIN.LockRadioStation: every vehicle with a radio of its own choice plays the station the player listened to last.
// Police and taxi radios, the vehicles with a fixed station and stations set by missions stay as the game has them.
namespace vcsws {
namespace {
constexpr ptrdiff_t vehicleModel = 0x56, vehicleStation = 0x2B7, modelInfoStation = 0x29D;
// Nine stations, then off
constexpr uint32_t radioOff = 9;

int32_t remembered = -1;
uintptr_t tuned = 0;    // the player's vehicle whose radio was last set up

injector::hook_back<uint32_t(uintptr_t)> getCarTuning, getNextCarTuning;
injector::game_fn<uintptr_t()> findPlayerVehicle;
SafetyMipsMid playerVehicleHook, scriptStationHooks[2];

// CVehicle::SelectRadioStation: the station of the vehicle's model data, the bikers' bikes and the vehicles without
// a radio
bool HasFixedStation(uintptr_t vehicle) {
    const int model = *reinterpret_cast<const int16_t*>(vehicle + vehicleModel);
    switch (model) {
    case 231: case 232: case 275:
    case 174: case -943: case -957: case -971: case -972: case -984: case -1000:
        return true;
    default:
        break;
    }
    if (model < 0 || model >= *reinterpret_cast<const int*>(Address<0x8BB3B48>())) return false;
    const auto info = reinterpret_cast<const uintptr_t*>(*reinterpret_cast<const uintptr_t*>(Address<0x8BB1D78>()))[model];
    return info && *reinterpret_cast<const int8_t*>(info + modelInfoStation) >= 0;
}

// cMusicManager::GetCarTuning as the radio starts in the player's vehicle (getting in, after a pause)
uint32_t CarTuning(uintptr_t music) {
    auto station = getCarTuning.fun(music);
    if (!settings.lockRadioStation) return station;
    const auto vehicle = findPlayerVehicle();
    if (!vehicle || vehicle == tuned) return station;
    tuned = vehicle;
    // The menu's station (the vehicle's 111) and the special radios are left alone
    if (station > radioOff || station != *reinterpret_cast<const uint8_t*>(vehicle + vehicleStation) ||
        injector::cstd<int(uintptr_t, uintptr_t)>::call(Address<0x8889B04>(), music, vehicle) || HasFixedStation(vehicle))
        return station;
    if (remembered < 0) {
        remembered = int32_t(station);
        return station;
    }
    *reinterpret_cast<uint8_t*>(vehicle + vehicleStation) = uint8_t(remembered);
    return uint32_t(remembered);
}

// The player tuned the radio
uint32_t NextCarTuning(uintptr_t music) {
    const auto station = getNextCarTuning.fun(music);
    if (settings.lockRadioStation && station <= radioOff) remembered = int32_t(station);
    return station;
}
}

void InstallRadio() {
    findPlayerVehicle = reinterpret_cast<uintptr_t (*)()>(Address<0x89602C8>());
    // cMusicManager::ServiceGameMode
    getCarTuning.fun = injector::MakeCALL(Address<0x888C208>(), CarTuning).get();
    getNextCarTuning.fun = injector::MakeCALL(Address<0x888C068>(), NextCarTuning).get();
    // The player's vehicle (v0) as the service starts: none when the player is on foot
    playerVehicleHook = safetymips::create_mid(Address<0x888BB18>(), [](SafetyMipsContext& regs) {
        if (!regs.v0) tuned = 0;
    });
    // A mission's station for the player's vehicle (s3): it keeps it until the player gets out
    scriptStationHooks[0] = safetymips::create_mid(Address<0x888BEEC>(), [](SafetyMipsContext& regs) {
        tuned = uintptr_t(regs.s3);
    });
    scriptStationHooks[1] = safetymips::create_mid(Address<0x888C1CC>(), [](SafetyMipsContext& regs) {
        tuned = uintptr_t(regs.s3);
    });
}
}
