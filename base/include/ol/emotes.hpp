#pragma once

#include "ol/native.hpp"
#include "ol/types.hpp"

namespace ol {

/*
 * Public bridge to the resident loader for VI-Emotes assets (`/data/openleonida/vi_emotes/`),
 * gapless intro+loop WAV playback via the game's hidden radio/headphones station (`0x3844b720`),
 * and radial wheel controller claiming.
 */
namespace emotes {

enum class AssetsState : uint8_t { Checking, Ready, Missing };
enum class AudioState : uint8_t { Stopped, Playing, Ended, Failed };

inline constexpr uint32_t maxClipBytes = 1536U * 1024U;

[[nodiscard]] AssetsState assetsState();

/* Asks the loader to read `poses/<name>.vian` into the shared transfer buffer. Only one request runs at a time. */
bool requestClip(const char *name);
[[nodiscard]] bool isClipPending();
[[nodiscard]] uint32_t clipRequestId();
[[nodiscard]] uint32_t clipAnswerId();
[[nodiscard]] const uint8_t *clipBytes(uint32_t &outSize);

/* Asks the loader to decode up to 8 wheel icon PNGs (`rdr/<id>/icon.png`) into 96x96 RGBA slots. */
void requestPageIcons(const char *const ids[8], int32_t count);
[[nodiscard]] bool iconsReady();
[[nodiscard]] uint32_t iconRequestId();
[[nodiscard]] uint32_t iconAnswerId();
[[nodiscard]] const uint8_t *iconRgba(int32_t slot, uint32_t &outSize);

/* Gapless intro -> loop WAV playback relative to `/data/openleonida/vi_emotes/` (e.g. "rdr/floss/intro.wav"). */
void playAudio(const char *introRel, const char *loopRel, bool loop);
void stopAudio();
void setAudioVolume(float volume); /* 0.0 .. 2.0 */
void setAudioPaused(bool paused);
void replaceStation(uint16_t number); /* 0 for none */
[[nodiscard]] AudioState audioState();
[[nodiscard]] uint32_t audioFramesRead();

/* Reserves buttons / right stick for the emote wheel (separate from the main menu and quick wheel). */
void setWheelClaim(uint32_t combo, uint32_t hiddenButtons, bool takesRightStick, bool isOpen);

} // namespace emotes

inline constexpr auto emoteAudioNeeds = listOf<addresses::soundBuffers, addresses::soundClock>;

} // namespace ol
