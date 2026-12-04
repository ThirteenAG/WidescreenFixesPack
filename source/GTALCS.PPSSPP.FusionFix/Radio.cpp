#include "Game.hpp"

// MAIN.LockRadioStation: every vehicle with a radio of its own choice plays the station the player listened to last.
// Police radios, the vehicles with a fixed station and stations set by missions stay as the game has them.
namespace lcsws {
namespace {
constexpr ptrdiff_t vehicleModel = 0x58, vehicleStation = 0x2A0;
// Ten stations, then off
constexpr uint32_t radioOff = 10;

int32_t remembered = -1;
uintptr_t tuned = 0;    // the player's vehicle whose radio was last set up

injector::hook_back<uint32_t(uintptr_t)> getCarTuning, getNextCarTuning;
injector::game_fn<uintptr_t()> findPlayerVehicle;
SafetyMipsMid playerVehicleHook, scriptStationHooks[2];

// CVehicle's constructor: Lips 106 on the bikers' bikes, no radio in the RC toys, the Caddy, the Top Fun and the
// baggage tug
bool HasFixedStation(uintptr_t vehicle) {
    switch (*reinterpret_cast<const int16_t*>(vehicle + vehicleModel)) {
    case 202: case 207: case 208: case 213:
    case 169: case 182: case 211: case 212: case -999: case -963: case -955:
        return true;
    default:
        return false;
    }
}

// cMusicManager::GetCarTuning as the radio starts in the player's vehicle (getting in, after a pause)
uint32_t CarTuning(uintptr_t music) {
    auto station = getCarTuning.fun(music);
    if (!settings.lockRadioStation) return station;
    const auto vehicle = findPlayerVehicle();
    if (!vehicle || vehicle == tuned) return station;
    tuned = vehicle;
    // A vehicle whose 65 stands for another station, and the special radios, are left alone
    if (station > radioOff || station != *reinterpret_cast<const uint8_t*>(vehicle + vehicleStation) ||
        injector::cstd<int(uintptr_t, uintptr_t)>::call(Address<0x88BBEFC>(), music, vehicle) || HasFixedStation(vehicle))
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
    findPlayerVehicle = reinterpret_cast<uintptr_t (*)()>(Address<0x89D57B4>());
    // cMusicManager::ServiceGameMode
    getCarTuning.fun = injector::MakeCALL(Address<0x88BE3EC>(), CarTuning).get();
    getNextCarTuning.fun = injector::MakeCALL(Address<0x88BE2C0>(), NextCarTuning).get();
    // The player's vehicle (v0) as the service starts: none when the player is on foot
    playerVehicleHook = safetymips::create_mid(Address<0x88BDD5C>(), [](SafetyMipsContext& regs) {
        if (!regs.v0) tuned = 0;
    });
    // A mission's station for the player's vehicle (s3): it keeps it until the player gets out
    scriptStationHooks[0] = safetymips::create_mid(Address<0x88BE14C>(), [](SafetyMipsContext& regs) {
        tuned = uintptr_t(regs.s3);
    });
    scriptStationHooks[1] = safetymips::create_mid(Address<0x88BE3B0>(), [](SafetyMipsContext& regs) {
        tuned = uintptr_t(regs.s3);
    });
}
}
