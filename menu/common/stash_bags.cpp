#include "common/stash_bags.hpp"

#include "ol/entity.hpp"
#include "ol/inventory.hpp"
#include "ol/memory.hpp"
#include "ol/native.hpp"
#include "ol/offsets.hpp"
#include "ol/weapon_part.hpp"

using namespace ol;

namespace stash_bags {

namespace {

enum class ItemGroup : uint32_t {
    None = 0,
    Attachment = 0xc38fd3ef, /* of a gun */
    Look = 0x2740fceb,       /* of a gun */
    Garment = 0xc2286f01,    /* in one colour */
    Body = 0xb9b40a57,       /* hair, tattoos, nails and so on */
    Loot = 0xfe403402,       /* drugs and jewelry, for a stash bag */
};

/* Must match base/core/include/core/item_catalog.hpp. */
struct CatalogItem {
    uint32_t id;
    uint8_t unknown1[0x4];
    uintptr_t type;
    uint8_t unknown2[0x8];
    ItemGroup group;
    uint8_t unknown3[0xc];
    uint64_t model;
    uint8_t unknown4[0x8];
    uintptr_t tags;
    uint16_t tagCount;
    uint8_t unknown5[0x26];
};

static_assert(offsetof(CatalogItem, group) == 0x18, "the item catalog must match the game");
static_assert(offsetof(CatalogItem, model) == 0x28, "the item catalog must match the game");
static_assert(offsetof(CatalogItem, tags) == 0x38, "the item catalog must match the game");
static_assert(sizeof(CatalogItem) == 0x68, "the item catalog must match the game");

class ItemCatalogView {
  public:
    ItemCatalogView()
        : catalog_(memory::readPointer(addresses::itemCatalog.get())),
          items_(catalog_ ? memory::readPointer(catalog_ + 0x58) : 0),
          size_(items_ ? memory::read<uint16_t>(catalog_ + 0x60) : 0) {}

    [[nodiscard]] CatalogItem find(uint32_t id) const {
        uint32_t first = 0;
        uint32_t end = size_;
        while (first < end) {
            const uint32_t middle = first + ((end - first) / 2);
            const CatalogItem found = memory::read<CatalogItem>(items_ + (middle * sizeof(CatalogItem)));
            if (found.id == id) {
                return found;
            }
            if (found.id < id) {
                first = middle + 1;
            } else {
                end = middle;
            }
        }
        return {};
    }

  private:
    uintptr_t catalog_;
    uintptr_t items_;
    uint32_t size_;
};

constexpr uint32_t mostItems = 1024;  /* of one person */
constexpr uint32_t mostChildren = 64; /* of one item */

struct OwnedItem {
    uint8_t unknown1[0x8];
    uintptr_t children;
    uint16_t childCount;
    uint8_t unknown2[0xe];
    uint64_t id[2];
    uintptr_t parent; /* what it is in, 0 for the root of all */
    uintptr_t info;
    WeaponSlot slot;
    uint32_t state;
};

static_assert(offsetof(OwnedItem, id) == 0x20, "items must match the game");
static_assert(offsetof(OwnedItem, info) == 0x38, "items must match the game");

uint32_t itemOf(const OwnedItem &owned) {
    return memory::read<uint32_t>(owned.info + 0x8);
}

template <typename Visit> bool visitItems(uintptr_t items, uint32_t count, uint32_t most, Visit visit) {
    for (uint32_t i = 0; items != 0 && i < count && i < most; i++) {
        const uintptr_t address = memory::readPointer(items + (i * sizeof(uintptr_t)));
        if (address != 0 && visit(memory::read<OwnedItem>(address))) {
            return true;
        }
    }
    return false;
}

template <typename Visit> bool visitChildren(const OwnedItem &of, Visit visit) {
    return visitItems(of.children, of.childCount, mostChildren, visit);
}

constexpr uint32_t customised = 0x644afcbe; /* the reason for a change, which the game does not announce */

/* An id as scripts have it, with the halves of each number swapped. */
struct ScriptId {
    uint32_t parts[4] = {};
};

ScriptId scriptIdOf(const OwnedItem &item) {
    return {
        .parts =
            {
                static_cast<uint32_t>(item.id[0] >> 32U),
                static_cast<uint32_t>(item.id[0]),
                static_cast<uint32_t>(item.id[1] >> 32U),
                static_cast<uint32_t>(item.id[1]),
            },
    };
}

bool isAccepted(uint32_t request) {
    return request != 0 && request != memory::read<uint32_t>(addresses::noRequest.get());
}

struct ChangeClass {
    uint64_t unknown[2];
    uint64_t id;
};

constexpr ChangeClass additionClass = {.unknown = {}, .id = 0xd21b3990df027728};
constexpr ChangeClass removalClass = {.unknown = {}, .id = 0x5c1d1191fbc36cf7};

struct Addition {
    const ChangeClass *type = &additionClass;
    uint32_t reason = customised;
    uint32_t unknown1[6] = {};
    uint32_t item = 0;
    int32_t amount = 1;
    ScriptId parent = {};
    WeaponSlot slot = WeaponSlot::None;
    uint32_t unknown2[2] = {};
    uintptr_t unknown3 = 0;
};

struct Removal {
    const ChangeClass *type = &removalClass;
    uint32_t reason = customised;
    uint32_t unknown[2] = {};
    uint32_t item = 0;
    ScriptId id = {};
    int64_t amount = 1;
};

static_assert(offsetof(Addition, item) == 0x24, "changes must match the game");
static_assert(offsetof(Addition, slot) == 0x3c, "changes must match the game");
static_assert(sizeof(Addition) == 0x50, "changes must match the game");
static_assert(offsetof(Removal, id) == 0x18, "changes must match the game");
static_assert(sizeof(Removal) == 0x30, "changes must match the game");

class InventoryChange {
  public:
    explicit InventoryChange(const Inventory &inventory) {
        if (const InventoryData *all = inventory.data(); all && areKnown(needs<Gun::partNeeds>)) {
            number_ = natives::inventoryChangeBegin.call<int32_t>(all->owner, customised, -1);
        }
    }

    void add(uint32_t item, const OwnedItem &holder, WeaponSlot slot) {
        static Addition change;
        if (number_ >= 0) {
            change = {.item = item, .parent = scriptIdOf(holder), .slot = slot};
            natives::inventoryChangeAdd.call(number_, &change);
            isEmpty_ = false;
        }
    }

    void remove(const OwnedItem &item) {
        static Removal change;
        if (number_ >= 0) {
            change = {.item = itemOf(item), .id = scriptIdOf(item)};
            natives::inventoryChangeAdd.call(number_, &change);
            isEmpty_ = false;
        }
    }

    [[nodiscard]] bool commit() const {
        if (number_ < 0) {
            return false;
        }
        const auto request = natives::inventoryChangeCommit.call<uint32_t>(number_);
        return isEmpty_ || isAccepted(request);
    }

  private:
    bool isEmpty_ = true;
    int32_t number_ = -1;
};

/* Of every look. */
constexpr uint32_t bags[] = {static_cast<uint32_t>(stashBag), 0x0f8b3aa4, 0x1d37d4e9, 0x352a05e1, 0x48af2ceb,
                             0x5e735873, 0x7b719277, 0x8f43b903, 0x970d49ae, 0xae2777e2, 0xbd1414a3, 0xcaf9b06e,
                             0xdffcda74, 0xeac6f008, 0xfae51158};

bool isBag(uint32_t item) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const uint32_t bag : bags) {
        if (bag == item) {
            return true;
        }
    }
    return false;
}

/* Everything of Lucia and Jason is in one tree. Its root has a place for a bag that is NOT the one on their back: version
 * 1.28 put bags there, which nobody sees and the game does not count. */
constexpr uint32_t rootItem = 0x48c58e62;
constexpr uint32_t characterItem = 0x4f31c2d3;                      /* in the root, one for each of them */
constexpr uint32_t bagHolderItem = 0xadd53a2d;                      /* in a character. It has places for two bags */
constexpr auto backSlot = static_cast<WeaponSlot>(0x2a0de6f6);      /* in the holder */
constexpr auto secondSlot = static_cast<WeaponSlot>(0x42ed18b0);
constexpr auto stuckSlot = static_cast<WeaponSlot>(0x018917f9);

/* Goes up from what they carry to an item of this kind. Without info when they are not in that tree. */
OwnedItem ownerOf(const InventoryData *all, uint32_t kind) {
    constexpr int32_t mostSteps = 8;
    if (!all || all->count == 0) {
        return {};
    }
    auto item = memory::read<OwnedItem>(memory::readPointer(all->items));
    for (int32_t i = 0; i < mostSteps && item.parent != 0 && itemOf(item) != kind; i++) {
        item = memory::read<OwnedItem>(item.parent);
    }
    return item.info != 0 && itemOf(item) == kind ? item : OwnedItem{};
}

OwnedItem rootOf(const InventoryData *all) {
    return ownerOf(all, rootItem);
}

constexpr uint32_t wardrobeItem = 0x350bcc77; /* in a character, with a few hundred pieces */
constexpr auto jasonSlot = static_cast<WeaponSlot>(0xd07c7f8d); /* in the root */
constexpr auto luciaSlot = static_cast<WeaponSlot>(0xdea71bfa);

OwnedItem wardrobeOf(const InventoryData *all, Wearer whose) {
    const WeaponSlot wanted = whose == Wearer::Lucia ? luciaSlot : jasonSlot;
    const OwnedItem root = rootOf(all);
    OwnedItem character = {};
    OwnedItem found = {};
    visitItems(root.children, root.childCount, mostItems, [&](const OwnedItem &item) {
        const bool isWanted = item.slot == wanted && itemOf(item) == characterItem;
        character = isWanted ? item : character;
        return isWanted;
    });
    visitItems(character.children, character.childCount, mostItems, [&](const OwnedItem &item) {
        const bool isWanted = itemOf(item) == wardrobeItem;
        found = isWanted ? item : found;
        return isWanted;
    });
    return found;
}

bool containsItem(const OwnedItem &wardrobe, ItemId piece) {
    return visitItems(wardrobe.children, wardrobe.childCount, mostItems,
                      [&](const OwnedItem &item) { return itemOf(item) == static_cast<uint32_t>(piece); });
}

/* What holds the bags on their back, without info when it is not known. A character has more than 64 items. */
OwnedItem bagHolderOf(const InventoryData *all) {
    const OwnedItem character = ownerOf(all, characterItem);
    OwnedItem found = {};
    visitItems(character.children, character.childCount, mostItems, [&](const OwnedItem &item) {
        if (itemOf(item) != bagHolderItem) {
            return false;
        }
        found = item;
        return true;
    });
    return found;
}

/* The bag in the second place when the first is free, else without info. */
OwnedItem secondBag(const OwnedItem &holder) {
    OwnedItem found = {};
    const bool isFirstTaken = visitChildren(holder, [&](const OwnedItem &item) {
        if (item.slot == secondSlot && isBag(itemOf(item))) {
            found = item;
        }
        return item.slot == backSlot;
    });
    return isFirstTaken ? OwnedItem{} : found;
}

int32_t bagsIn(const OwnedItem &holder) {
    int32_t count = 0;
    visitChildren(holder, [&](const OwnedItem &item) {
        count += isBag(itemOf(item)) ? 1 : 0;
        return false;
    });
    return count;
}

/* Without info when there is none. */
OwnedItem stuckBag(const OwnedItem &root) {
    OwnedItem found = {};
    visitChildren(root, [&](const OwnedItem &item) {
        if (item.slot != stuckSlot || !isBag(itemOf(item))) {
            return false;
        }
        found = item;
        return true;
    });
    return found;
}

struct BagSearch {
    StashBags found;
    int32_t left = 4000; /* items to look at */
};

void searchBags(const OwnedItem &in, int32_t depth, BagSearch &search) {
    visitItems(in.children, in.childCount, mostItems, [&](const OwnedItem &item) {
        if (isBag(itemOf(item))) {
            search.found.all++;
            search.found.slot = static_cast<uint32_t>(item.slot);
        } else if (depth > 0 && item.childCount > 0) {
            searchBags(item, depth - 1, search);
        }
        return --search.left <= 0;
    });
}

} // namespace

bool goesInBag(ItemId item) {
    return addresses::itemCatalog.isKnown() && ItemCatalogView().find(static_cast<uint32_t>(item)).group == ItemGroup::Loot;
}

StashBags stashBagsOf(const Inventory &inventory) {
    constexpr int32_t depth = 6; /* a bag in a trunk is at 5 */
    const InventoryData *all = inventory.data();
    const OwnedItem root = rootOf(all);
    BagSearch search;
    searchBags(root, depth, search);
    search.found.isStuck = stuckBag(root).info != 0;
    const OwnedItem holder = bagHolderOf(all);
    search.found.worn = bagsIn(holder);
    search.found.isSecond = secondBag(holder).info != 0;
    return search.found;
}

bool moveBagFirst(const Inventory &inventory) {
    static ScriptId bagId;
    static ScriptId holderId;
    static uint32_t request[4];
    const InventoryData *all = inventory.data();
    if (!all) {
        return false;
    }
    const OwnedItem holder = bagHolderOf(all);
    const OwnedItem bag = secondBag(holder);
    if (bag.info == 0) {
        return false;
    }
    bagId = scriptIdOf(bag);
    holderId = scriptIdOf(holder);
    return menu::natives::inventoryMove.call<bool>(all->owner, all->owner, &bagId, 1, &holderId, backSlot, &request);
}

Handle wornBagOf(const Inventory &inventory) {
    Handle found = {};
    visitChildren(bagHolderOf(inventory.data()), [&](const OwnedItem &item) {
        if (!isBag(itemOf(item))) {
            return false;
        }
        found = __builtin_bit_cast(Handle, scriptIdOf(item));
        return true;
    });
    return found;
}

bool giveStashBag(const Inventory &inventory) {
    const OwnedItem holder = bagHolderOf(inventory.data());
    if (holder.info == 0 || bagsIn(holder) > 0) {
        return false;
    }
    InventoryChange change(inventory);
    change.add(static_cast<uint32_t>(stashBag), holder, backSlot);
    return change.commit();
}

bool removeStuckBag(const Inventory &inventory) {
    const OwnedItem bag = stuckBag(rootOf(inventory.data()));
    if (bag.info == 0 || bag.childCount > 0) {
        return false;
    }
    InventoryChange change(inventory);
    change.remove(bag);
    return change.commit();
}

bool isInWardrobe(const Inventory &inventory, Wearer whose, ItemId piece) {
    return containsItem(wardrobeOf(inventory.data(), whose), piece);
}

bool addToWardrobe(const Inventory &inventory, Wearer whose, ItemId piece, uint32_t slot) {
    const OwnedItem wardrobe = wardrobeOf(inventory.data(), whose);
    if (wardrobe.info == 0 || containsItem(wardrobe, piece)) {
        return false;
    }
    InventoryChange change(inventory);
    change.add(static_cast<uint32_t>(piece), wardrobe, static_cast<WeaponSlot>(slot));
    return change.commit();
}

} // namespace stash_bags
