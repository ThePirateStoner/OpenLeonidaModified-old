#pragma once

#include "ol/emotes.hpp"

namespace ol {

/* For a fresh core start. */
void resetEmotes();

/* Called from the game's audio hook for a playing sound. When emote audio is active on the replaced hidden
 * station (`emoteStationNumber()`), replaces that sound's samples with the gapless intro->loop WAV stream. */
bool playEmoteAudioInto(uintptr_t sound, int32_t channels, uint16_t *bufferIndices);

/* Pad claim hooks used by core.cpp alongside quick wheel. */
uint32_t emotePadCombo();
uint32_t emotePadButtons();
bool emotePadTakesRightStick();
bool isEmoteWheelClaiming();

} // namespace ol
