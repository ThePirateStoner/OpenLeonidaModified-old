#pragma once

#include "core/music_box.hpp"
#include "ol/types.hpp"

namespace ol {

/*
 * Shared-memory mailbox between the in-game core and the resident loader for VI-Emotes assets
 * under `/data/openleonida/vi_emotes/`. Only the loader can read files from the console.
 */
struct EmoteBox {
    static constexpr uint32_t rate = MusicBox::rate;
    static constexpr uint32_t ringSize = 8192; /* power of two, ~170 ms at 48 kHz */
    static constexpr uint32_t maxClipBytes = 1536U * 1024U;
    static constexpr uint32_t pathSize = 80;
    static constexpr uint32_t iconSize = 96;
    static constexpr uint32_t iconSlots = 8;
    static constexpr uint32_t iconBytes = iconSize * iconSize * 4U;

    enum class AssetsState : uint32_t { Checking = 0, Ready = 1, Missing = 2 };
    enum class AudioState : uint32_t { Stopped = 0, Playing = 1, Ended = 2, Failed = 3 };

    struct AudioWanted {
        uint32_t seq;       /* increments on every play/stop request */
        uint32_t stop;      /* 1 to stop, 0 to play */
        uint32_t loop;      /* 1 to repeat loopPath (or introPath when loopPath is empty) */
        uint32_t paused;    /* 1 while game is paused */
        uint32_t volumePct; /* 0..200 */
        uint32_t read;      /* ring frames read by the game's audio hook */
        char introPath[pathSize];
        char loopPath[pathSize];
    };

    struct AudioAnswer {
        uint32_t seq;
        AudioState state;
    };

    uint32_t assetsState; /* AssetsState */

    /* One-shot .vian clip transfer. Core sets clipName and bumps clipRequest; loader fills clipData/clipSize and
     * writes clipAnswer = clipRequest. */
    uint32_t clipRequest;
    uint32_t clipAnswer;
    uint32_t clipSize; /* 0 on failure */
    char clipName[64];

    /* Gapless intro -> loop WAV stream. */
    AudioWanted audioWanted;
    AudioAnswer audioAnswer;
    uint32_t audioWritten;
    SoundFrame audioRing[ringSize];

    uint32_t clipDataSizeReserved; /* unused alignment helper */
    uint8_t clipData[maxClipBytes];

    /* Wheel icon batch transfer (8 x 96x96 RGBA icons for the active radial page). */
    uint32_t iconRequest;
    uint32_t iconAnswer;
    uint8_t iconValid[iconSlots];
    char iconIds[iconSlots][40];
    uint8_t iconRgba[iconSlots][iconBytes];
};

} // namespace ol
