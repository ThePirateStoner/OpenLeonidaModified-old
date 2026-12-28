#include "vehicle/vehicle.hpp"

#include "common/game_lists.hpp"

using namespace ol;

namespace {

bool keepTrailer;
Vehicle keptTow;
Vehicle keptTrailer;
uint32_t circleHeldAt;

bool hasTrailer(const Vehicle &vehicle) {
    return vehicle && menu::natives::vehicleHasTrailer.call<bool>(vehicle);
}

Vehicle nearestTrailer() {
    constexpr float reach = 30.0F; /* metres */
    static Vehicle nearest;
    static float best;
    nearest = {};
    best = reach;
    eachNear(EntityKind::Vehicle, reach, [](const Entity &entity) {
        const Player player = Player::current();
        const Vehicle vehicle = entity.asVehicle();
        const float distance = vehicle.distanceTo(player);
        if (distance < best && vehicle != player.lastVehicle() && vehicle.seatCount() == 0) {
            nearest = vehicle;
            best = distance;
        }
    });
    return nearest;
}

void showResult() {
    showHelp(hasTrailer(Player::current().lastVehicle()) ? "The trailer is on."
                                                         : "The trailer does not fit on this vehicle.");
}

void attach() {
    const Vehicle vehicle = Player::current().lastVehicle();
    if (!vehicle) {
        showHelp("Get into a vehicle first.");
        return;
    }
    if (hasTrailer(vehicle)) {
        showHelp("There is a trailer on this vehicle already.");
        return;
    }
    const Vehicle trailer = nearestTrailer();
    if (!trailer) {
        showHelp("There is no trailer close to you.");
        return;
    }
    menu::natives::vehicleAttachTrailer.call(vehicle, trailer, 0);
    keptTow = vehicle;
    keptTrailer = trailer;
    Scheduler::later({.frames = 30}, showResult);
}

void detach() {
    const Vehicle vehicle = Player::current().lastVehicle();
    keptTow = {};
    keptTrailer = {};
    if (hasTrailer(vehicle)) {
        menu::natives::vehicleDetachTrailer.call(vehicle);
    } else {
        showHelp("There is no trailer on this vehicle.");
    }
}

void frame() {
    constexpr uint32_t releaseFrames = 20;
    constexpr uint32_t checkFrames = 15;
    if (!keepTrailer || !areKnown(needs<menu::natives::vehicleAttachTrailer, menu::natives::vehicleHasTrailer>)) {
        return;
    }
    if (!isMenuOpen() && padInput().isHeld(buttons::circle)) {
        if (circleHeldAt == 0) {
            circleHeldAt = frameNumber();
        } else if (frameNumber() - circleHeldAt >= releaseFrames) {
            circleHeldAt = 0;
            if (keptTow && hasTrailer(keptTow)) {
                menu::natives::vehicleDetachTrailer.call(keptTow);
            }
            keptTow = {};
            keptTrailer = {};
            showHelp("Trailer released.");
        }
        return;
    }
    circleHeldAt = 0;
    if (frameNumber() % checkFrames != 0) {
        return;
    }
    if (keptTow && keptTrailer && !hasTrailer(keptTow)) {
        menu::natives::vehicleAttachTrailer.call(keptTow, keptTrailer, 0);
    }
}

constexpr Setting settings[] = {
    {"keep_trailer_attached", keepTrailer, false},
};

extern Page trailersPage;

void openTrailers(const Page & /*page*/) {
    static Catalog trailers;
    trailers = {
        .groups = vehicleGroups(),
        .choose = [](const CatalogEntry &entry) { spawnTrailer(vehicleOf(entry)); },
        .needs = needs<vehicleNeeds>,
    };
    trailers.openGroup(trailersPage, static_cast<int32_t>(VehicleKind::Trailer));
}

Page trailersPage = {.title = "Spawn a trailer", .opened = openTrailers};

constexpr Item items[] = {
    Action("Attach nearest trailer", attach)
        .needs(needs<menu::natives::vehicleAttachTrailer, menu::natives::vehicleHasTrailer, nearbyNeeds>)
        .about("A trailer within 30 m; not every vehicle can pull every trailer"),
    Action("Detach trailer", detach)
        .needs(needs<menu::natives::vehicleDetachTrailer, menu::natives::vehicleHasTrailer>),
    Toggle("Keep trailer attached", keepTrailer)
        .onChange([] {
            if (!keepTrailer) {
                keptTow = {};
                keptTrailer = {};
            }
        })
        .needs(needs<menu::natives::vehicleAttachTrailer, menu::natives::vehicleHasTrailer>)
        .about("Re-attaches the trailer if it breaks loose; hold Circle to release it"),
    Submenu("Spawn a trailer", trailersPage).about("Puts it 10 m in front of you"),
};

} // namespace

const Feature towingFeature = {
    .settings = settings,
    .init =
        [] {
            keptTow = {};
            keptTrailer = {};
            circleHeldAt = 0;
        },
    .frame = frame,
};

const Page towingPage = {.title = "Towing", .items = items};
