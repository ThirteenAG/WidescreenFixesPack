#include "Game.hpp"

// MAIN.LockRadioStation: every vehicle with a radio of its own choice plays the station the player listened to last.
// Police radios, the vehicles with a fixed station and stations set by missions stay as the game has them.
namespace lcs {
namespace {
constexpr uintptr_t audioManager = 0x42D0A0;
constexpr ptrdiff_t vehicleModel = 0x58, vehicleStation = 0x2A0;
// Ten stations, then off
constexpr uint64_t radioOff = 10;

int32_t remembered = -1;
uintptr_t tuned = 0;    // the player's vehicle whose radio was last set up

pcsx2::GameFunction<uintptr_t(uintptr_t)> findVehicleOfPlayer;
pcsx2::GameFunction<int(uintptr_t, uintptr_t)> usesPoliceRadio;
injector::hook_back<uint64_t (*)(uintptr_t)> getCarTuning, getNextCarTuning;
pcsx2::GameCallback<uint64_t(uintptr_t)> carTuningCallback, nextCarTuningCallback;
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
uint64_t CarTuning(uintptr_t music) {
    auto station = getCarTuning.fun(music);
    if (!settings.lockRadioStation) return station;
    const auto vehicle = findVehicleOfPlayer(audioManager);
    if (!vehicle || vehicle == tuned) return station;
    tuned = vehicle;
    // A vehicle whose 65 stands for another station, and the special radios, are left alone
    if (station > radioOff || station != *reinterpret_cast<const uint8_t*>(vehicle + vehicleStation) ||
        usesPoliceRadio(music, vehicle) || HasFixedStation(vehicle)) return station;
    if (remembered < 0) {
        remembered = int32_t(station);
        return station;
    }
    *reinterpret_cast<uint8_t*>(vehicle + vehicleStation) = uint8_t(remembered);
    return uint64_t(remembered);
}

// The player tuned the radio
uint64_t NextCarTuning(uintptr_t music) {
    const auto station = getNextCarTuning.fun(music);
    if (settings.lockRadioStation && station <= radioOff) remembered = int32_t(station);
    return station;
}
}
}

void lcs::InstallRadio() {
    findVehicleOfPlayer.bind(0x19E798);
    usesPoliceRadio.bind(0x16A298);
    carTuningCallback.bind(CarTuning);
    nextCarTuningCallback.bind(NextCarTuning);
    // cMusicManager::ServiceGameMode (0x1684D0)
    getCarTuning.fun = injector::MakeCALL(0x168B54, carTuningCallback.address()).get();
    getNextCarTuning.fun = injector::MakeCALL(0x168A34, nextCarTuningCallback.address()).get();
    // The player's vehicle (v0) as the service starts: none when the player is on foot
    playerVehicleHook = safetymips::create_mid(0x16850C, [](SafetyMipsContext& regs) {
        if (!regs.v0) tuned = 0;
    });
    // A mission's station for the player's vehicle (s2): it keeps it until the player gets out
    for (unsigned i = 0; i < 2; ++i) {
        scriptStationHooks[i] = safetymips::create_mid(i ? 0x168B10 : 0x1688B0, [](SafetyMipsContext& regs) {
            tuned = uintptr_t(regs.s2);
        });
    }
}
