#pragma once

#include "common/stash_bags.hpp"
#include "ol/ol.hpp"

/* Finds that are also an item: whoever picks one up can sell it. Marking the find alone gives nothing to sell. */

enum class SaleKind : uint8_t { Treasure, Meteorite, Doubloon, Card };

struct FindItem {
    uint32_t record;
    uint32_t item;
    SaleKind kind;
};

/* Sorted by record. */
extern const ol::List<const FindItem> findItems;

/* Watches, hats, glasses and masks. Whoever picks one up has it in the wardrobe. */
struct FindGarment {
    uint32_t record;
    uint32_t item;
    uint32_t slot; /* in the wardrobe */
    stash_bags::Wearer wearer;
};

/* Sorted by record. */
extern const ol::List<const FindGarment> findGarments;
extern const ol::List<const uint32_t> hoopRecords;

enum class ItemGift : uint8_t {
    None,    /* the find is no item, or they carry this one already */
    Given,   /* the game takes it. It arrives some frames later */
    Refused, /* no room, for example */
};

/* For a find that was just marked. */
ItemGift giveItemOf(uint32_t record);

/* Gives the items of all finds of this kind that the game counts as found, less what the player carries. It takes a while,
 * and tells the player how it went. While it runs, this stops it. */
void giveSaleItems(SaleKind kind);

/* Forgets what is on its way. */
void resetSaleItems();

inline constexpr auto saleNeeds = ol::listOf<ol::Inventory::itemNeeds, menu::addresses::discoverables>;
