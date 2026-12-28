#include "vehicle/lp_looks.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

/* Every ready-made version of each vehicle: a page with the kinds, one with the vehicles, and one with the versions. */

namespace {

constexpr int32_t mostShown = 80;     /* vehicles of one kind */
constexpr int32_t mostVersions = 160; /* of one vehicle */

int32_t shownKind;
VehicleModel shownModel;

Item kindItems[vehicleKinds];
char kindLabels[vehicleKinds][40];
Page kindPages[vehicleKinds];
Item vehicleItems[mostShown];
char vehicleLabels[mostShown][64];
Page vehiclePages[mostShown];
Item versionItems[mostVersions];

uint32_t vehicleKindIcon(VehicleKind kind) {
    switch (kind) {
    case VehicleKind::Super:
    case VehicleKind::Sports: return icons::carSport;
    case VehicleKind::Pickup:
    case VehicleKind::OffRoad: return icons::pickup;
    case VehicleKind::Van: return icons::van;
    case VehicleKind::Motorcycle: return icons::motorcycle;
    case VehicleKind::Bicycle: return icons::bicycle;
    case VehicleKind::Truck:
    case VehicleKind::Trailer: return icons::truck;
    case VehicleKind::Service: return icons::bus;
    case VehicleKind::Emergency: return icons::ambulance;
    case VehicleKind::Boat: return icons::boat;
    case VehicleKind::Helicopter: return icons::helicopter;
    case VehicleKind::Plane: return icons::plane;
    case VehicleKind::Train: return icons::train;
    default: return icons::carSide;
    }
}

/* The ones there is room for. */
List<const LpVehicleLook> versionsOf(const VehicleInfo &info) {
    const List<const LpVehicleLook> all = lpLooksOf(static_cast<uint64_t>(info.model));
    return {all.begin(), clamp(all.size(), 0, mostVersions)};
}

List<const VehicleInfo> shownVehicles(int32_t kind) {
    const List<const VehicleInfo> all = vehiclesOf(static_cast<VehicleKind>(kind));
    return {all.begin(), clamp(all.size(), 0, mostShown)};
}

void spawn(const Item &item) {
    spawnVehicle(shownModel, item.context<LpVehicleLook>().variant);
}

void openVehicle(const Page &page) {
    const VehicleInfo &info = shownVehicles(shownKind)[static_cast<int32_t>(&page - vehiclePages)];
    const List<const LpVehicleLook> versions = versionsOf(info);
    shownModel = info.model;
    for (int32_t i = 0; i < versions.size(); i++) {
        versionItems[i] = Action(versions[i].name, spawn).with(&versions[i]).needs(needs<vehicleNeeds>);
    }
}

void openKind(const Page &page) {
    shownKind = static_cast<int32_t>(&page - kindPages);
    const List<const VehicleInfo> vehicles = shownVehicles(shownKind);
    for (int32_t i = 0; i < vehicles.size(); i++) {
        const VehicleInfo &info = vehicles[i];
        const int32_t versions = versionsOf(info).size();
        TextWriter(vehicleLabels[i]).append(info.englishName, " (", versions, ")");
        vehiclePages[i] = {
            .title = info.englishName, .items = {versionItems, versions}, .opened = openVehicle, .keepsRows = true};
        vehicleItems[i] = Submenu(vehicleLabels[i], vehiclePages[i]).with(&info);
    }
}

void openKinds(const Page & /*page*/) {
    for (int32_t i = 0; i < vehicleKinds; i++) {
        const auto kind = static_cast<VehicleKind>(i);
        const int32_t vehicles = shownVehicles(i).size();
        TextWriter(kindLabels[i]).append(nameOf(kind), " (", vehicles, ")");
        kindPages[i] = {
            .title = nameOf(kind),
            .items = {vehicleItems, vehicles},
            .opened = openKind,
            .picture = [](const Item &item) { return item.context<VehicleInfo>().picture; },
            .keepsRows = true,
        };
        kindItems[i] = Submenu(kindLabels[i], kindPages[i]).icon(vehicleKindIcon(kind));
    }
}

} // namespace

const Page versionsPage = {.title = "Every version", .items = kindItems, .opened = openKinds};
