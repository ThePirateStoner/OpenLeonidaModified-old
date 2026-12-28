#pragma once

#include "teleport/find_items.hpp"

/* Two kinds of finds need more than the mark. The game counts hoops in statistics of their own, and a watch, hat, mask or
 * pair of glasses only counts as owned when it is in a wardrobe. */

struct HoopCount {
    int32_t found = 0;  /* by the marks */
    int32_t scored = 0; /* by the statistics of each hoop */
    int32_t total = -1; /* what the game shows, -1 when it is not known */
};

/* Has the statistics agree with the marks. They only ever go up. */
HoopCount countHoops();

bool isHoop(uint32_t record);

/* For a find that was just marked. */
ItemGift giveGarmentOf(uint32_t record);

/* Does both for all that counts as found. It takes a while and tells the player how it went. While it runs, this stops
 * it. */
void repairFinds();

void updateFindRepair();

void resetFindRepair();

inline constexpr auto hoopNeeds = ol::listOf<menu::natives::statGet, menu::natives::statSet, menu::addresses::discoverables>;
inline constexpr auto garmentNeeds = ol::listOf<stash_bags::wardrobeNeeds, menu::addresses::discoverables>;
