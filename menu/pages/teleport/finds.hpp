#pragma once

#include "ol/ol.hpp"

/* What the game remembers about everything that can be found: scans, cards, relics and more. This only reads it. */

struct Find {
    uint16_t entry;  /* in the list of places */
    uint32_t record; /* its number in the game */
};

/* Sorted by entry. */
extern const ol::List<const Find> allFinds;

/* Things of one kind whose records are known, but for most of them not which place each one belongs to. */
struct FindKind {
    const char *name;
    bool isWholeList; /* `name` is that of a list, and these are all its records */
    ol::List<const uint32_t> records;
    ol::List<const uint16_t> entries; /* the places */
};

extern const ol::List<const FindKind> findKinds;

/* Whether the player has found what is there. False too for a place that the game keeps no record of. */
bool isFound(const ol::CatalogEntry &entry);

/* Whether the game keeps a record of what is there, as far as the menu knows. */
bool hasFind(const ol::CatalogEntry &entry);

/* The number of its record, or 0. */
uint32_t recordOf(const ol::CatalogEntry &entry);

struct FindCount {
    int32_t found = 0;
    int32_t all = 0; /* 0 while no save is loaded */
};

FindCount countFinds();

/* Of these, how many the game has and how many are found. */
FindCount countFinds(ol::List<const uint32_t> records);

/* Call it in every frame. Calls `found` for each record that the game marks as found from now on, about a second later.
 * What was found before, or comes with a save that is loaded, does not count. */
void watchFinds(void (*found)(uint32_t record));

/* Starts over: the next look only learns what is found already. */
void resetFindWatch();

enum class Unlock : uint8_t {
    Done,
    Already, /* it was found before, or the game keeps no record of it */
    Skipped, /* the game has no function to mark this kind */
    Failed,  /* it is not what the menu expects, or it is still not found */
};

/* Has the game mark it as found, with everything that belongs to that. It cannot be undone. */
Unlock unlockFind(const ol::CatalogEntry &entry, bool showsMessage);

/* The same for a record that has no place. watchFinds does not tell about it. */
Unlock unlockRecord(uint32_t record, bool showsMessage);

inline constexpr auto unlockNeeds =
    ol::listOf<menu::addresses::discoverables, menu::addresses::findMark, menu::addresses::findMarkCounted>;
