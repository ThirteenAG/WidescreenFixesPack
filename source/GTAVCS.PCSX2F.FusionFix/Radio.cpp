#include "Game.hpp"

// MAIN.LockRadioStation: every vehicle with a radio of its own choice plays the station the player listened to last.
// Police and taxi radios, the vehicles with a fixed station and stations set by missions stay as the game has them.
namespace vcs {
namespace {
constexpr uintptr_t audioManager = 0x514A90;
constexpr uintptr_t modelInfoPtrs = 0x486518, numModelInfos = 0x4CD10C;
constexpr ptrdiff_t vehicleModel = 0x56, vehicleStation = 0x2BA, modelInfoStation = 0x29D;
// Nine stations, then off
constexpr uint64_t radioOff = 9;

int32_t remembered = -1;
uintptr_t tuned = 0;    // the player's vehicle whose radio was last set up

pcsx2::GameFunction<uintptr_t(uintptr_t)> findVehicleOfPlayer;
pcsx2::GameFunction<int(uintptr_t, uintptr_t)> usesPoliceRadio;
injector::hook_back<uint64_t (*)(uintptr_t)> getCarTuning, getNextCarTuning;
pcsx2::GameCallback<uint64_t(uintptr_t)> carTuningCallback, nextCarTuningCallback;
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
    if (model < 0 || model >= *reinterpret_cast<const int*>(numModelInfos)) return false;
    const auto info = reinterpret_cast<const uintptr_t*>(*reinterpret_cast<const uintptr_t*>(modelInfoPtrs))[model];
    return info && *reinterpret_cast<const int8_t*>(info + modelInfoStation) >= 0;
}

// cMusicManager::GetCarTuning as the radio starts in the player's vehicle (getting in, after a pause)
uint64_t CarTuning(uintptr_t music) {
    auto station = getCarTuning.fun(music);
    if (!settings.lockRadioStation) return station;
    const auto vehicle = findVehicleOfPlayer(audioManager);
    if (!vehicle || vehicle == tuned) return station;
    tuned = vehicle;
    // The menu's station (the vehicle's 111) and the special radios are left alone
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

void vcs::InstallRadio() {
    findVehicleOfPlayer.bind(0x1B5768);
    usesPoliceRadio.bind(0x18BA10);
    carTuningCallback.bind(CarTuning);
    nextCarTuningCallback.bind(NextCarTuning);
    // cMusicManager::ServiceGameMode (0x189AD0)
    getCarTuning.fun = injector::MakeCALL(0x18A150, carTuningCallback.address()).get();
    getNextCarTuning.fun = injector::MakeCALL(0x18A024, nextCarTuningCallback.address()).get();
    // The player's vehicle (v0) as the service starts: none when the player is on foot
    playerVehicleHook = safetymips::create_mid(0x189B1C, [](SafetyMipsContext& regs) {
        if (!regs.v0) tuned = 0;
    });
    // A mission's station for the player's vehicle (s2): it keeps it until the player gets out
    for (unsigned i = 0; i < 2; ++i) {
        scriptStationHooks[i] = safetymips::create_mid(i ? 0x18A10C : 0x189EB4, [](SafetyMipsContext& regs) {
            tuned = uintptr_t(regs.s2);
        });
    }
}
