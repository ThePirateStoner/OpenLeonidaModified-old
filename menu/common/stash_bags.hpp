#pragma once

#include "ol/entity.hpp"
#include "ol/inventory.hpp"
#include "ol/native.hpp"
#include "ol/offsets.hpp"
#include "ol/weapon_part.hpp"

/* Stash bag helpers ported from LeonidaPro's base/core/src/inventory.cpp using only public ol/ headers. */

namespace stash_bags {

inline constexpr ol::ItemId stashBag = static_cast<ol::ItemId>(0x8c703474);

/* The stash bags of Lucia and Jason, also those in trunks and homes. */
struct StashBags {
    int32_t all = 0;
    int32_t worn = 0;      /* on the back of this one */
    uint32_t slot = 0;     /* where the last one of them is */
    bool isSecond = false; /* whether the one on the back is in the second place while the first is free: no loot goes in */
    bool isStuck = false;  /* whether one is in the wrong place that version 1.28 used */
};

/* Drugs and jewelry only have a place inside a stash bag. Needs addresses::itemCatalog. */
bool goesInBag(ol::ItemId item);

StashBags stashBagsOf(const ol::Inventory &inventory);

/* An empty one, on the back; with giveItem it would land in a trunk. It arrives some frames later. Returns false when
 * there is one on the back, or the game refuses. */
bool giveStashBag(const ol::Inventory &inventory);

/* From the second place to the first. It is there some frames later, with a new id. */
bool moveBagFirst(const ol::Inventory &inventory);

/* The id of the bag on their back as scripts have it, or nothing. */
ol::Handle wornBagOf(const ol::Inventory &inventory);

/* Some frames later it is gone. Returns false when there is none, it has something in it, or the game refuses. */
bool removeStuckBag(const ol::Inventory &inventory);

/* Whose wardrobe. */
enum class Wearer : uint8_t { Jason, Lucia };

/* Whether a piece of clothing is in the wardrobe of Jason or Lucia. */
bool isInWardrobe(const ol::Inventory &inventory, Wearer whose, ol::ItemId piece);

/* Puts one there, where it arrives some frames later. Returns false when it is there already or refused. */
bool addToWardrobe(const ol::Inventory &inventory, Wearer whose, ol::ItemId piece, uint32_t slot);

inline constexpr auto moveNeeds =
    ol::listOf<menu::natives::inventoryMove, ol::addresses::inventoryOf, ol::addresses::entityObject>;
inline constexpr auto wardrobeNeeds = ol::Gun::partNeeds;

} // namespace stash_bags
