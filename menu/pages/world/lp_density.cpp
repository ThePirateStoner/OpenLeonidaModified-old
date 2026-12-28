#include "world/lp_density.hpp"

#include "common/entity_extra.hpp"
#include "common/lp_common.hpp"

using namespace ol;

int32_t lpTrafficLimitPercent = lpDensityRange.initial;
int32_t lpPeopleLimitPercent = lpDensityRange.initial;

namespace {

bool wasTrafficLimited;
bool wasPeopleLimited;

float partOf(int32_t percent) {
    return static_cast<float>(percent) / 100.0F;
}

/* The native only holds for one frame, and the game starts that over before it looks. These two limits stay: the first is
 * for one kind of vehicle on the streets and the second for the other, moving and parked. */
void thinOutTraffic() {
    constexpr uintptr_t second = 0x8;
    const bool isLimited = lpTrafficLimitPercent < lpDensityRange.max;
    if (!isLimited && !wasTrafficLimited) {
        return;
    }
    const uintptr_t place = menu::addresses::trafficLimits.get();
    const float part = partOf(lpTrafficLimitPercent);
    const uintptr_t limits[] = {place, place + second};
    for (const uintptr_t limit : limits) {
        const auto now = memory::read<float>(limit);
        if (now >= 0.0F && now <= 1.0F && now != part) {
            memory::write<float>(limit, part);
        }
    }
    if (isLimited) {
        menu::natives::trafficDensity.call(part);
    }
    wasTrafficLimited = isLimited;
}

/* The limits only count for what the game adds from then on, so this also takes away what is there. Always the same
 * vehicles for a percentage, or the street would go on emptying. */
class Thinner {
  public:
    void update() {
        constexpr uint32_t lookEvery = 15; /* frames */
        constexpr uint32_t takeEvery = 2;
        if (lpTrafficLimitPercent >= lpDensityRange.max || !areKnown(needs<nearbyNeeds, Entity::removeNeeds>)) {
            count_ = 0;
            return;
        }
        if (lpIsEvery(lookEvery)) {
            look();
        } else if (count_ > 0 && lpIsEvery(takeEvery)) {
            take(found_[--count_]);
        }
    }

    [[nodiscard]] int32_t taken() const { return taken_; }

  private:
    struct Found {
        uintptr_t object;
        uint32_t number;
    };

    static constexpr int32_t most = 7;      /* until the next look */
    static constexpr float nearest = 25.0F; /* metres: not right before the player's eyes */
    static constexpr float farthest = 250.0F;

    static bool isExtra(uintptr_t object) {
        const Entity vehicle = Player::current().lastVehicle();
        const uint32_t origin = entityOriginOf(object);
        const bool isStreetLife = origin >= 1 && origin <= 5;
        const uint32_t mixed = (entityNumberOf(object) * 0x9e3779b1U) >> 16U;
        return isStreetLife && object != vehicle.object() &&
               static_cast<int32_t>(mixed % 100U) >= lpTrafficLimitPercent &&
               objectPosition(object).distance(Player::current().position()) > nearest;
    }

    void look() {
        static Thinner *self;
        self = this;
        count_ = 0;
        eachObjectNear(EntityKind::Vehicle, farthest, [](uintptr_t object) {
            if (self->count_ < most && isExtra(object)) {
                self->found_[self->count_++] = {.object = object, .number = entityNumberOf(object)};
            }
        });
    }

    /* It may have gone since then, or be another one. */
    void take(const Found &found) {
        for (const uintptr_t object : EntityList(EntityKind::Vehicle)) {
            if (object == found.object && entityNumberOf(object) == found.number && isExtra(object)) {
                taken_ += removeObject(object) ? 1 : 0;
                return;
            }
        }
    }

    Found found_[most] = {};
    int32_t count_ = 0;
    int32_t taken_ = 0;
};

Thinner thinner;

/* The most people who just live there. Those of missions and the police do not count. */
void limitPeople() {
    constexpr uint64_t table = 0x20;
    constexpr uint64_t mostPeople = 0x5c;
    constexpr int32_t usual = 300;
    constexpr int32_t fewest = 5;
    const uintptr_t place = memory::follow(menu::addresses::gameLimits.get(), table, mostPeople);
    if (place == 0) {
        return;
    }
    const auto now = memory::read<int32_t>(place);
    const int32_t wanted = clamp(usual * lpPeopleLimitPercent / 100, fewest, usual);
    if (now >= fewest && now <= usual && now != wanted) {
        memory::write<int32_t>(place, wanted);
    }
}

void thinOutPeople() {
    const bool isLimited = lpPeopleLimitPercent < lpDensityRange.max;
    if (!isLimited && !wasPeopleLimited) {
        return;
    }
    limitPeople();
    if (isLimited) {
        const float part = partOf(lpPeopleLimitPercent);
        menu::natives::peopleDensity.call(part);
        menu::natives::streetPeopleDensity.call(part);
        menu::natives::scenarioDensity.call(part);
    }
    wasPeopleLimited = isLimited;
}

void frame() {
    if (areKnown(needs<lpTrafficDensityNeeds>)) {
        thinOutTraffic();
    }
    thinner.update();
    if (areKnown(needs<lpPeopleDensityNeeds>)) {
        thinOutPeople();
    }
}

constexpr Setting settings[] = {
    {"lp_traffic_limit", lpTrafficLimitPercent, lpDensityRange},
    {"lp_people_limit", lpPeopleLimitPercent, lpDensityRange},
};

constexpr Item items[] = {
    Number("Traffic limit", lpTrafficLimitPercent, lpDensityRange, "%")
        .needs(needs<lpTrafficDensityNeeds>)
        .about("Patches traffic limits and thins existing street-life vehicles"),
    Number("People limit", lpPeopleLimitPercent, lpDensityRange, "%")
        .needs(needs<lpPeopleDensityNeeds>)
        .about("Caps ambient pedestrian limits down to 100% or fewer"),
};

} // namespace

const Feature lpDensityFeature = {
    .settings = settings,
    .init =
        [] {
            wasTrafficLimited = false;
            wasPeopleLimited = false;
        },
    .frame = frame,
};

const Page lpDensityPage = {.title = "Density limits", .items = items};
