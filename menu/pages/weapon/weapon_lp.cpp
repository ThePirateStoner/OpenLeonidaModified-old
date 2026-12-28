#include "weapon/weapon_lp.hpp"

using namespace ol;

namespace {

constexpr int32_t thrownAmount = 25;

int32_t amountFor(const WeaponInfo &info) {
    return info.kind == WeaponKind::Thrown ? thrownAmount : 0;
}

/* One weapon at a time, so that the game keeps up. */
class GivesAll {
  public:
    void start(bool gunsOnly) {
        if (task_) {
            return;
        }
        next_ = 0;
        given_ = 0;
        gunsOnly_ = gunsOnly;
        task_ = Scheduler::every({.frames = 3}, [] { giver.step(); });
    }

  private:
    static bool isGun(const WeaponInfo &info) { return info.kind <= WeaponKind::Thrown; }

    void step() {
        const List<const WeaponInfo> all = allWeapons();
        const Inventory inventory = Player::current().inventory();
        while (next_ < all.size()) {
            const WeaponInfo &info = all[next_++];
            if ((gunsOnly_ && !isGun(info)) || inventory.hasWeapon(info.weapon)) {
                continue;
            }
            given_ += inventory.giveWeapon(info.weapon, amountFor(info)) ? 1 : 0;
            return;
        }
        task_.cancel();
        static char text[48];
        showHelp(TextWriter(text).append("Weapons added: ", given_).text());
    }

    static GivesAll giver;
    Task task_;
    int32_t next_ = 0;
    int32_t given_ = 0;
    bool gunsOnly_ = false;

  public:
    static GivesAll &all() { return giver; }
};

constinit GivesAll GivesAll::giver;

constexpr int32_t mostListedWeapons = 200;
CatalogEntry dropEntries[mostListedWeapons];
CatalogGroup dropGroups[weaponKinds];

const WeaponInfo *infoOf(const CatalogEntry &entry) {
    return ol::infoOf(static_cast<Weapon>(entry.id));
}

const char *gameNameOf(const CatalogEntry &entry) {
    const WeaponInfo *info = infoOf(entry);
    return info ? nameOf(*info) : nullptr;
}

void chooseToDrop(const CatalogEntry &entry) {
    if (const WeaponInfo *info = infoOf(entry)) {
        dropWeapon(info->weapon, amountFor(*info));
    }
}

void openDropList(const Page & /*page*/) {
    static Catalog catalog;
    int32_t used = 0;
    for (int32_t kind = 0; kind < weaponKinds; kind++) {
        const int32_t first = used;
        for (const WeaponInfo &info : weaponsOf(static_cast<WeaponKind>(kind))) {
            if (used < mostListedWeapons) {
                dropEntries[used++] = {
                    .name = info.englishName, .id = static_cast<uint64_t>(info.weapon), .picture = info.picture};
            }
        }
        dropGroups[kind] = {
            .name = nameOf(static_cast<WeaponKind>(kind)),
            .icon = icons::gun,
            .entries = {&dropEntries[first], used - first},
        };
    }
    catalog = {.groups = dropGroups, .choose = chooseToDrop, .needs = needs<dropNeeds>, .gameNameOf = gameNameOf};
    catalog.open(dropWeaponPage);
}

constexpr Item items[] = {
    Section("Get weapons"),
    giveAllGunsItem,
    giveAllGunsAndToolsItem,
    Section("On the ground"),
    dropWeaponPageItem,
    dropWeaponInHandsItem,
};

} // namespace

void giveAllGunsOnly() {
    GivesAll::all().start(true);
}

void giveAllWeaponsAndTools() {
    GivesAll::all().start(false);
}

Page dropWeaponPage = {.title = "Put on the ground", .opened = openDropList, .keepsRows = true};

const Page weaponLpPage = {.title = "More weapons", .items = items};
