#include "vehicle/lp_extras.hpp"

#include "common/lp_common.hpp"
#include "vehicle/lp_looks.hpp"

using namespace ol;

bool alwaysRemoveTrackers;
bool removeLastSpawned;
bool lpShowSpeed;
int32_t lpSpeedUnit;

namespace {

Vehicle lpLastMade;
Vehicle lpLastTrailer;

void removeTracker(const Vehicle &vehicle) {
    menu::natives::vehicleTracker.call(vehicle, false);
    menu::natives::vehicleSetAlarm.call(vehicle, false);
}

/* The one the player is in, or the last one. */
template <void (*use)(const Vehicle &vehicle)> void withVehicle() {
    if (const Vehicle vehicle = Player::current().lastVehicle()) {
        use(vehicle);
    } else {
        showHelp("You have not used a vehicle yet, or it is gone.");
    }
}

void own(const Vehicle &vehicle) {
    constexpr int32_t open = 1;
    removeTracker(vehicle);
    menu::natives::vehicleLock.call(vehicle, open);
    menu::natives::vehicleOwner.call(vehicle, Player::current());
    menu::natives::playerAddVehicle.call(0, vehicle, true);
    showHelp("It is yours now. Drive it to a mod shop to keep it for good.");
}

void remove(const Vehicle &vehicle) {
    if (!vehicle.remove()) {
        showHelp("Get out of it first.");
    }
}

void drawSpeed(const Vehicle &vehicle) {
    constexpr TextBox box = {.x = 1720.0F, .y = 1960.0F, .width = 400.0F, .height = 90.0F, .align = Align::Center};
    constexpr float toUnit[] = {3.6F, 2.23694F};
    char number[16];
    char unit[16];
    TextWriter(number).append(static_cast<int32_t>(vehicle.speed() * toUnit[lpSpeedUnit]));
    TextWriter(unit).append(" ", lpSpeedUnitNames[lpSpeedUnit]);
    const TextSpan spans[] = {
        {.text = number, .size = 64, .color = 0xFFFFFF},
        {.text = unit, .size = 30, .color = 0xD2D2D2},
    };
    showOverlayText(box, spans);
}

bool isTrailer(const Vehicle &vehicle) {
    const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
    return info && info->kind == VehicleKind::Trailer;
}

void frame() {
    const Vehicle vehicle = lpCurrentVehicle();
    if (vehicle && lpShowSpeed) {
        drawSpeed(vehicle);
    }
}

constexpr Events events = {
    .vehicleEntered =
        [](const Vehicle &vehicle) {
            if (alwaysRemoveTrackers) {
                removeTracker(vehicle);
            }
        },
};

constexpr Setting settings[] = {
    {"lp_vehicle_trackers", alwaysRemoveTrackers, false},
    {"lp_vehicle_removes_old", removeLastSpawned, false},
    {"lp_vehicle_shows_speed", lpShowSpeed, false},
    {"lp_vehicle_speed_unit", lpSpeedUnit, lpSpeedUnitNames, 0},
};

constexpr Item items[] = {
    Section("Versions"),
    Submenu("Every version of a vehicle", versionsPage)
        .icon(icons::carKey)
        .about("All liveries and builds that the game has for each vehicle"),
    Section("Spawning"),
    removeLastSpawnedItem,
    Section("Ownership"),
    makeItMineItem,
    removeTrackerItem,
    alwaysRemoveTrackersItem,
    removeLastVehicleItem,
    Section("Speed"),
    lpShowSpeedItem,
    lpSpeedUnitItem,
};

} // namespace

void ownLastVehicle() {
    withVehicle<own>();
}

void removeTrackerFromLast() {
    withVehicle<removeTracker>();
}

void removeLastVehicle() {
    withVehicle<remove>();
}

void onLpVehicleSpawned(const Vehicle &vehicle) {
    if (!vehicle) {
        return;
    }
    if (isTrailer(vehicle)) {
        if (removeLastSpawned && lpLastTrailer) {
            lpLastTrailer.remove();
        }
        lpLastTrailer = vehicle;
        return;
    }
    const Vehicle old = lpLastMade;
    lpLastMade = vehicle;
    if (removeLastSpawned && old) {
        /* The player leaves it first, which may need some tries. */
        Scheduler::later({.seconds = 4.5F}, [old] { old.remove(); });
    }
}

const Feature vehicleLpFeature = {
    .settings = settings,
    .init =
        [] {
            lpLastMade = {};
            lpLastTrailer = {};
        },
    .frame = frame,
    .events = &events,
};

const Page vehicleLpPage = {.title = "More vehicle options", .items = items};
