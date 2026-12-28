#pragma once

#include "ol/ol.hpp"

/* The bag on the player's back that everybody sees. It is an object of its own: an item in the inventory alone is a bag
 * that nobody sees, and that gets in the way of picking things up. */
namespace worn_bag {

enum class Look : uint8_t {
    Shown,
    NoCar,  /* the game only hands out a bag at a vehicle, and none is near */
    Unseen, /* the game did not hand it out */
    NoBag,  /* there is none in the inventory either */
};

/* Has the game hand out a bag for the one in the inventory, unless it is there. Calls `done` right away or some seconds
 * later. The player must be on foot. With `mayWalk` they go to the trunk when it does not work at once. Call it once at a
 * time. */
void show(bool mayWalk, void (*done)(Look look));

/* After the bag in the inventory got a new id. */
void tieAgain();

void reset();

inline constexpr auto wornBagNeeds =
    ol::listOf<menu::natives::vehicleSetExtraItem, menu::natives::vehicleStorageTask, menu::natives::inventorySetItemOf,
               menu::natives::entityAttachedAt, ol::nearbyNeeds, ol::natives::pedStopTasks>;

} // namespace worn_bag
