#pragma once

#include <string_view>

#include "ol_loader/game.hpp"

/* What can only be changed while the game starts: how large it draws its picture before that is made 4K. The game works
 * it out once, from a table in its data, and then makes all its pictures to fit. */

namespace ol::loader {

enum class StartState : uint8_t {
    Done,    /* the table is as wanted */
    NotYet,  /* it is not there yet */
    Refused, /* not what is expected there, or it cannot be written */
};

/* The scale that goes with the settings file of the menu; the game's own when nothing is chosen. */
float wantedScale(std::string_view settings);

/* Changes the scale at `table`. `write` gets the address and the bytes. */
StartState setScale(const Process &process, uint64_t table, float scale,
                    bool (*write)(const Process &process, uint64_t address, Bytes bytes));

/* Whether the table has this scale, or cannot be read. Changes nothing. */
bool isScaleSet(const Process &process, uint64_t table, float scale);

} // namespace ol::loader
