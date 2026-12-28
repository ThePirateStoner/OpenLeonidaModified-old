#include "vehicle/vehicle.hpp"

#include "common/game_lists.hpp"
#include "common/spawned.hpp"
#include "vehicle/lp_extras.hpp"
#include "vehicle/tuning.hpp"

using namespace ol;

namespace {

bool spawnInside;
bool deletePrevious;
bool spawnInAir;
bool randomStyle;
bool customised;

Vehicle lastSpawned;
List<const VehiclePart> spawnedParts; /* for the vehicle that is loading */
Spawned<Vehicle, 8> shots;
Vec3 shotVelocity;

bool isAircraft(VehicleModel model) {
    const VehicleInfo *info = infoOf(model);
    return info && (info->kind == VehicleKind::Helicopter || info->kind == VehicleKind::Plane);
}

bool startsInAir(VehicleModel model) {
    return spawnInAir && spawnInside && isAircraft(model);
}

/* Some metres ahead of the player, and a bit above the ground, which a slope would otherwise hide a part of. */
VehicleRequest requestAhead(VehicleModel model, float distance) {
    constexpr Vec3 above = {.z = 1.0F};
    const Player player = Player::current();
    const Vec3 forward = player.forward();
    return {
        .model = model,
        .position = alongGround(player.position(), forward.horizontal() * distance) + above,
        .forward = forward,
    };
}

void startFlying(const Vehicle &vehicle) {
    constexpr float speed = 50.0F; /* metres per second */
    vehicle.startEngine();
    vehicle.setVelocity(vehicle.forward() * speed);
}

/* Tells the player when there is no new vehicle. */
void showResult(const Vehicle & /*vehicle*/, VehicleResult result) {
    if (result == VehicleResult::NotLoaded) {
        showHelp("The vehicle did not load. Try again.");
    } else if (result == VehicleResult::Refused) {
        showHelp("The game did not accept this vehicle.");
    }
}

void spawned(const Vehicle &vehicle, VehicleResult result) {
    showResult(vehicle, result);
    if (!vehicle) {
        return;
    }
    lastSpawned = vehicle;
    onLpVehicleSpawned(vehicle);
    if (spawnInside) {
        Player::current().enter(vehicle);
    }
    if (spawnedParts.size() > 0) {
        vehicle.wear(spawnedParts);
    } else if (customised) {
        customise(vehicle);
        if (menu::natives::entityWake.isKnown()) {
            menu::natives::entityWake.call(vehicle);
        }
    } else if (randomStyle) {
        paintRandomly(vehicle);
    }
    if (startsInAir(static_cast<VehicleModel>(vehicle.model()))) {
        startFlying(vehicle);
    }
}

void deleteLast() {
    if (!lastSpawned.remove()) {
        showHelp("Nothing to delete, or you are in it.");
    }
}

constexpr Setting settings[] = {
    {"spawn_inside", spawnInside, true},     {"delete_previous", deletePrevious, true},
    {"spawn_in_air", spawnInAir, false},     {"spawn_random_style", randomStyle, false},
    {"spawn_customised", customised, false},
};

namespace stats {

constexpr auto statNeeds =
    ol::listOf<menu::addresses::modelTable, menu::addresses::archetypePool, menu::addresses::handlingDataMgr,
               menu::addresses::handlingDefinition, menu::addresses::handlingEngine,
               menu::addresses::handlingTransmission, menu::addresses::handlingWheels,
               menu::addresses::handlingBody>;

struct Entry {
    uint32_t hash = 0;
    float topSpeed = 0.0F; /* m/s from transmission +0x9c */
    float power = 0.0F;    /* engine +0x20 */
    float mass = 0.0F;     /* body +0x08 */
    float brake = 0.0F;    /* wheels +0xb4 */
    float grip = 0.0F;     /* wheels +0x1f8 -> +0x24 */
};

constexpr int32_t maxEntries = 1280;
Entry table[maxEntries];
int32_t tableCount;
uintptr_t loadedFrom;

bool isLandVehicle(VehicleKind kind) {
    switch (kind) {
    case VehicleKind::Boat:
    case VehicleKind::Helicopter:
    case VehicleKind::Plane:
    case VehicleKind::Train:
    case VehicleKind::Trailer:
        return false;
    default:
        return true;
    }
}

void ensureTable() {
    const uintptr_t mgr = memory::readPointer(menu::addresses::handlingDataMgr.get());
    if (!mgr || mgr == loadedFrom) {
        return;
    }
    const uintptr_t list = memory::readPointer(mgr);
    const uint16_t rawCount = memory::read<uint16_t>(mgr + 8);
    const int32_t count = rawCount < maxEntries ? static_cast<int32_t>(rawCount) : maxEntries;
    if (!list || count <= 0) {
        return;
    }
    const uintptr_t defVt = menu::addresses::handlingDefinition.get();
    const uintptr_t engVt = menu::addresses::handlingEngine.get();
    const uintptr_t trnVt = menu::addresses::handlingTransmission.get();
    const uintptr_t whlVt = menu::addresses::handlingWheels.get();
    const uintptr_t bdyVt = menu::addresses::handlingBody.get();
    int32_t used = 0;
    for (int32_t i = 0; i < count; i++) {
        const uintptr_t def = memory::readPointer(list + (static_cast<uintptr_t>(i) * sizeof(uintptr_t)));
        if (!def || def < 0x10000 || memory::readPointer(def) != defVt) {
            continue;
        }
        const uint32_t secCount = memory::read<uint32_t>(def + 0x14);
        const uintptr_t secs = memory::readPointer(def + 0x18);
        if (!secs || secs < 0x10000 || secCount > 64) {
            continue;
        }
        Entry e = {.hash = memory::read<uint32_t>(def + 0x8)};
        for (uint32_t s = 0; s < secCount; s++) {
            const uintptr_t sp = memory::readPointer(secs + (static_cast<uintptr_t>(s) * sizeof(uintptr_t)));
            if (!sp || sp < 0x10000) {
                continue;
            }
            const uintptr_t vt = memory::readPointer(sp);
            if (vt == engVt) {
                e.power = memory::read<float>(sp + 0x20);
            } else if (vt == trnVt) {
                e.topSpeed = memory::read<float>(sp + 0x9c);
            } else if (vt == bdyVt) {
                e.mass = memory::read<float>(sp + 0x08);
            } else if (vt == whlVt) {
                e.brake = memory::read<float>(sp + 0xb4);
                const uintptr_t wl = memory::readPointer(sp + 0x1f8);
                if (wl >= 0x10000) {
                    e.grip = memory::read<float>(wl + 0x24);
                }
            }
        }
        table[used++] = e;
    }
    tableCount = used;
    loadedFrom = mgr;
}

const Entry *findHandling(uint64_t modelHash) {
    if (!modelHash || !areKnown(needs<statNeeds>)) {
        return nullptr;
    }
    const uintptr_t tbl = menu::addresses::modelTable.get();
    const uint32_t cap = memory::read<uint32_t>(tbl + 4);
    if (cap == 0) {
        return nullptr;
    }
    const uintptr_t bucket = tbl + ((modelHash % cap) * 0x58);
    const uint32_t cnt = memory::read<uint32_t>(bucket + 0x0c);
    const uintptr_t keys = memory::readPointer(bucket + 0x10);
    const uintptr_t idxs = memory::readPointer(bucket + 0x20);
    if (cnt == 0 || cnt > 128 || keys < 0x10000 || idxs < 0x10000) {
        return nullptr;
    }
    uint32_t modelIndex = 0x3fffff;
    for (uint32_t i = 0; i < cnt; i++) {
        if (memory::read<uint64_t>(keys + (static_cast<uintptr_t>(i) * 8)) == modelHash) {
            modelIndex = memory::read<uint32_t>(idxs + (static_cast<uintptr_t>(i) * 4)) & 0x3fffff;
            break;
        }
    }
    if (modelIndex == 0x3fffff) {
        return nullptr;
    }
    const uintptr_t pool = menu::addresses::archetypePool.get();
    const uintptr_t bitfield = memory::readPointer(pool + 0x20);
    const uintptr_t archArray = memory::readPointer(pool);
    const uint32_t stride = memory::read<uint32_t>(pool + 8);
    if (bitfield < 0x10000 || archArray < 0x10000 || stride == 0) {
        return nullptr;
    }
    if (((memory::read<uint8_t>(bitfield + (modelIndex >> 3)) >> (modelIndex & 7)) & 1) == 0) {
        return nullptr;
    }
    const uintptr_t arch = memory::readPointer(archArray + (static_cast<uintptr_t>(modelIndex) * stride));
    if (arch < 0x10000) {
        return nullptr;
    }
    const uint32_t handlingHash = memory::read<uint32_t>(arch + 0x68);
    if (handlingHash == 0) {
        return nullptr;
    }
    ensureTable();
    for (int32_t i = 0; i < tableCount; i++) {
        if (table[i].hash == handlingHash) {
            return &table[i];
        }
    }
    return nullptr;
}

float unit(float value, float min, float max) {
    if (value <= min) {
        return 0.0F;
    }
    return value >= max ? 1.0F : (value - min) / (max - min);
}

int32_t cardStats(const CatalogEntry &entry, CardStat *out, int32_t most) {
    if (most < mostCardStats) {
        return 0;
    }
    const VehicleModel model = vehicleOf(entry);
    const VehicleInfo *info = infoOf(model);
    if (!info || !isLandVehicle(info->kind)) {
        return 0;
    }
    const Entry *h = findHandling(static_cast<uint64_t>(model));
    if (!h || h->topSpeed <= 1.0F) {
        return 0;
    }
    const int32_t kmh = static_cast<int32_t>((h->topSpeed * 3.6F) + 0.5F);
    const float accelFill = (h->power > 0.0F && h->mass > 0.0F) ? unit(h->power / h->mass, 0.05F, 0.55F) : 0.0F;
    const float brakeFill = unit(h->brake, 0.10F, 0.70F);
    const float gripFill = unit(h->grip, 0.80F, 2.60F);

    out[0] = {.label = "Top speed", .fill = unit(h->topSpeed, 10.0F, 100.0F)};
    TextWriter(out[0].value).append(kmh, " km/h");
    out[1] = {.label = "Acceleration", .fill = accelFill};
    TextWriter(out[1].value).append(static_cast<int32_t>((accelFill * 100.0F) + 0.5F), "/100");
    out[2] = {.label = "Braking", .fill = brakeFill};
    TextWriter(out[2].value).append(static_cast<int32_t>((brakeFill * 100.0F) + 0.5F), "/100");
    out[3] = {.label = "Handling", .fill = gripFill};
    TextWriter(out[3].value).append(static_cast<int32_t>((gripFill * 100.0F) + 0.5F), "/100");
    return mostCardStats;
}

} // namespace stats

void openGroups(const Page & /*page*/) {
    static Catalog vehicles;
    vehicles = {
        .groups = vehicleGroups(),
        .choose = [](const CatalogEntry &entry) { spawnVehicle(vehicleOf(entry)); },
        .needs = needs<vehicleNeeds>,
        .cardStats = stats::cardStats,
    };
    vehicles.open(spawnPage);
}

constexpr Item optionItems[] = {
    Toggle("Spawn inside", spawnInside).about("You sit in every vehicle that you spawn"),
    Toggle("Aircraft spawn in the air", spawnInAir)
        .needs(needs<natives::entitySetVelocity, natives::vehicleKeepEngine, natives::vehicleStartEngine>)
        .about("They start 100 m up and already fly; needs Spawn inside"),
    Toggle("Delete previous spawn", deletePrevious)
        .about("The last vehicle you spawned goes away when you spawn a new one"),
    Toggle("Random style", randomStyle)
        .needs(needs<Vehicle::partNeeds>)
        .about("Every vehicle you spawn gets a random colour"),
    Toggle("Spawn customised", customised)
        .needs(needs<Vehicle::partNeeds>)
        .about("With random parts, a random colour and the best performance"),
    Action("Delete last spawned", deleteLast).needs(needs<Entity::removeNeeds>).about("Not while you sit in it"),
};

} // namespace

void spawnVehicle(VehicleModel model, const VehicleVariant &look, List<const VehiclePart> parts) {
    constexpr float distance = 6.0F; /* metres */
    constexpr Vec3 sky = {.z = 100.0F};
    VehicleRequest request = requestAhead(model, distance);
    request.look = look;
    if (startsInAir(model)) {
        request.inTheAir = true;
        request.position += sky;
    }
    if (!requestVehicle(request, spawned)) {
        return;
    }
    spawnedParts = parts;
    if (deletePrevious) {
        lastSpawned.remove();
    }
}

void spawnTrailer(VehicleModel model) {
    constexpr float distance = 10.0F; /* metres */
    requestVehicle(requestAhead(model, distance), showResult);
}

void shootVehicle(VehicleModel model, const Vec3 &from, const Vec3 &velocity) {
    const VehicleRequest request = {.model = model, .position = from, .forward = velocity, .inTheAir = true};
    const bool isAccepted = requestVehicle(request, [](const Vehicle &vehicle, VehicleResult /*result*/) {
        if (vehicle) {
            vehicle.setVelocity(shotVelocity);
            shots.add(vehicle);
        }
    });
    if (isAccepted) {
        shotVelocity = velocity;
    }
}

uint64_t hoveredModel;
uint32_t hoveredSince;

/* Pre-loads the highlighted vehicle after hovering briefly so pressing Cross spawns it faster. */
void preloadHoveredVehicle() {
    constexpr uint32_t hoverFrames = 15;
    if (!isMenuOpen() || !areKnown(needs<modelNeeds>)) {
        hoveredModel = 0;
        return;
    }
    const CatalogEntry *entry = selectedCatalogEntry();
    const auto model = entry ? static_cast<VehicleModel>(entry->id) : VehicleModel::None;
    if (!entry || !infoOf(model)) {
        hoveredModel = 0;
        return;
    }
    const uint64_t id = static_cast<uint64_t>(model);
    if (id != hoveredModel) {
        hoveredModel = id;
        hoveredSince = frameNumber();
        return;
    }
    if (frameNumber() - hoveredSince == hoverFrames && !isModelLoaded(id)) {
        requestModel(id);
    }
}

const Feature spawnFeature = {
    .settings = settings,
    .init =
        [] {
            lastSpawned = {};
            hoveredModel = 0;
            hoveredSince = 0;
            stats::loadedFrom = 0;
            stats::tableCount = 0;
        },
    .frame = preloadHoveredVehicle,
};

Page spawnPage = {.title = "Spawn Vehicle", .opened = openGroups, .keepsRows = true};

const Page spawnOptionsPage = {.title = "Spawn Options Menu", .items = optionItems};
