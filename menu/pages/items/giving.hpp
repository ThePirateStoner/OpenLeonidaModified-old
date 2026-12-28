#pragma once

#include "items/worn_bag.hpp"

#include "ol/ol.hpp"

/* Gives the player an item, and first a stash bag when it only has a place in there and none is on their back. */
namespace giving {

enum class Outcome : uint8_t {
    Given,
    Some,    /* not all of them, as there is no more room */
    Refused, /* no room, for example */
    InBag,   /* given, but the game chose the stash bag, maybe one in a trunk */
    NoBag,   /* it needs a stash bag */
};

/* The game takes a request whole or not at all, so this asks for fewer until nothing more fits. Calls `done` with how many
 * arrived, right away, or some time later when a bag matters. Returns false while another one is on its way. */
using Done = void(ol::ItemId item, Outcome outcome, int32_t arrived);
bool start(ol::ItemId item, int32_t amount, Done *done);

/* Puts a new stash bag on the player's back when there is none, and has the game show it when a vehicle is near. Returns
 * false while something else is on its way. */
bool startBag(void (*done)(worn_bag::Look look));

/* Takes away the bag that version 1.28 put in a wrong place. Returns false while something else is on its way. */
enum class Stuck : uint8_t { None, Gone, Stays };
bool clearStuckBag(void (*done)(Stuck stuck));

/* What to tell the player unless it was simply given. */
const char *explain(Outcome outcome);

/* Forgets the one on its way. */
void reset();

} // namespace giving
