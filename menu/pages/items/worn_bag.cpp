#include "items/worn_bag.hpp"

#include "common/stash_bags.hpp"

using namespace ol;

namespace worn_bag {

namespace {

/* What the game itself gives a car that has a bag in its trunk. */
struct ExtraItem {
    uint64_t model = 0xcc8b2ec5037e818d;
    uint32_t carriedAs = 0xf381087c;
    uint32_t unknown1 = 0;
    int32_t unknown2[2] = {-1, -1};
    uint32_t unknown3[4] = {};
    uint32_t look = 0x49817119; /* with this one the game knows the bag as its own */
    uint32_t flags = 0;
};

static_assert(offsetof(ExtraItem, unknown2) == 0x10, "it must match the game");
static_assert(offsetof(ExtraItem, look) == 0x28, "it must match the game");
static_assert(sizeof(ExtraItem) == 0x30, "it must match the game");

constexpr uint32_t atOnce = 2; /* without the walk to the trunk */
constexpr uint32_t takeBag = 2;
constexpr uint32_t toVehicle = 2;

struct StorageTask {
    uint32_t flags = 0;
    uint32_t kind = takeBag;
    uint32_t unknown1[2] = {};
    Handle vehicle = {};
    uint32_t unknown2[5] = {};
    uint32_t target = toVehicle;
    uint32_t unknown3[10] = {};
};

static_assert(offsetof(StorageTask, vehicle) == 0x10, "it must match the game");
static_assert(offsetof(StorageTask, target) == 0x34, "it must match the game");
static_assert(sizeof(StorageTask) == 0x60, "it must match the game");

constexpr uint32_t backPoints[] = {0x831e3be5, 0xc9843c43}; /* on the body, for the first and the second bag */

constexpr float farthest = 12.0F;
constexpr float ticksPerSecond = 5.0F;
constexpr int32_t quickTicks = 15; /* 3 s */
constexpr int32_t walkTicks = 60;  /* 12 s */
constexpr int32_t settleTicks = 3; /* the game may move an item of its own first */

enum class Step : uint8_t { Quick, Walk, Tie };

Task task;
Step step;
bool walks;
bool isWalking; /* the bag came, or will come, from the trunk */
int32_t waited; /* until the bag was there */
int32_t ticks;
int32_t bagsBefore;
Entity car;
float carDistance;
void (*whenDone)(Look look);

int32_t hangsAt; /* 1 or 2, or 0 for nowhere */

Entity bagObject() {
    hangsAt = 0;
    for (const uint32_t point : backPoints) {
        hangsAt++;
        const auto object = menu::natives::entityAttachedAt.call<Handle>(Player::current(), point);
        if (object) {
            return Entity(object);
        }
    }
    hangsAt = 0;
    return {};
}

void findCar() {
    car = {};
    carDistance = farthest;
    eachNear(EntityKind::Vehicle, farthest, [](const Entity &entity) {
        const float distance = (entity.position() - Player::current().position()).length();
        if (distance < carDistance) {
            carDistance = distance;
            car = entity;
        }
    });
}

void finish(Look look, const char *what) {
    static char text[176];
    task.cancel();
    log(TextWriter(text)
            .append("bag to see: ", what, ", car at ", static_cast<int32_t>(carDistance), " m, hangs at ", hangsAt,
                    ", worn ", stash_bags::stashBagsOf(Player::current().inventory()).worn,
                    isWalking ? ", by walking" : ", at once", ", after ", waited, " ticks")
            .text());
    whenDone(look);
}

/* False when the game cannot do it here. */
bool ask(uint32_t flags) {
    alignas(16) static ExtraItem extra;
    alignas(16) static StorageTask order;
    alignas(16) static Handle nothing;
    extra = {};
    order = {.flags = flags, .vehicle = car.handle()};
    nothing = {};
    menu::natives::vehicleSetExtraItem.call(car, &extra, 1, 0);
    menu::natives::inventorySetItemOf.call(-1, Player::current(), &nothing); /* as the game does before */
    ticks = 0;
    return menu::natives::vehicleStorageTask.call<bool>(Player::current(), &order);
}

/* So that the game knows which item the object is: what is put down or stowed is then that one. */
void tie(const Entity &object) {
    alignas(16) static Handle id;
    const Inventory inventory = Player::current().inventory();
    id = stash_bags::wornBagOf(inventory);
    if (const InventoryData *all = inventory.data(); all && id) {
        menu::natives::inventorySetItemOf.call(all->owner, object, &id);
    }
}

void stopTask() {
    natives::pedStopTasks.call(Player::current(), 0, 0, 1, 1, 0);
}

void stepOn() {
    const Entity object = bagObject();
    ticks++;
    if (step == Step::Tie) {
        if (ticks < settleTicks) {
            return;
        }
        if (!object) {
            finish(Look::Unseen, "GONE AGAIN");
        } else if (stash_bags::stashBagsOf(Player::current().inventory()).worn != bagsBefore) {
            finish(Look::Shown, "shown, with a bag that was in the car"); /* the game did it all */
        } else {
            tie(object);
            if (walks && !isWalking) {
                stopTask(); /* else they still go to the trunk, for nothing */
            }
            finish(Look::Shown, "shown");
        }
    } else if (object) {
        waited = ticks;
        step = Step::Tie;
        ticks = 0;
    } else if (step == Step::Quick && ticks >= quickTicks) {
        step = Step::Walk;
        isWalking = walks;
        if (!walks || !ask(0)) {
            finish(Look::Unseen, walks ? "REFUSED" : "NOT AT ONCE");
        }
    } else if (ticks >= walkTicks) {
        stopTask();
        finish(Look::Unseen, "NOT SHOWN");
    }
}

} // namespace

void show(bool mayWalk, void (*done)(Look look)) {
    walks = mayWalk;
    isWalking = false;
    waited = 0;
    const Inventory inventory = Player::current().inventory();
    whenDone = done;
    carDistance = 0;
    bagsBefore = stash_bags::stashBagsOf(inventory).worn;
    if (bagsBefore == 0) {
        done(Look::NoBag);
        return;
    }
    if (!areKnown(needs<wornBagNeeds>)) {
        done(Look::Unseen);
        return;
    }
    if (bagObject()) {
        done(Look::Shown);
        return;
    }
    if (!Player::current().vehicle()) {
        findCar();
    }
    if (!car || Player::current().vehicle()) {
        finish(Look::NoCar, "NO CAR");
        return;
    }
    step = Step::Quick;
    if (!ask(atOnce)) {
        ticks = quickTicks; /* the other way is next */
    }
    task = Scheduler::every({.seconds = 1.0F / ticksPerSecond}, stepOn);
}

void tieAgain() {
    if (areKnown(needs<wornBagNeeds>)) {
        if (const Entity object = bagObject()) {
            tie(object);
        }
    }
}

void reset() {
    task.cancel();
}

} // namespace worn_bag
