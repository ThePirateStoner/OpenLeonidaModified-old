#pragma once

#include <optional>
#include <span>
#include <string>

#include "core/emote_box.hpp"
#include "ol_loader/process.hpp"
#include "ol_loader/song.hpp"

namespace ol::loader {

/* Serves VI-Emotes `.vian` clip files, wheel PNG icons, and gapless intro+loop WAV streams via the hidden radio station. */
class EmoteServer {
  public:
    EmoteServer(const Process &process, uint64_t box, std::string folder);

    void poll();
    [[nodiscard]] bool isPlaying() const { return song_.has_value(); }

  private:
    template <typename T> bool write(size_t place, const T &value) const;

    void checkFolder();
    void pollClip();
    void pollIcons();
    void pollAudio();
    void startAudio(const EmoteBox::AudioWanted &wanted);
    void fillAudio(uint32_t framesRead);
    bool openNextSegment();
    bool writeFrames(std::span<const SoundFrame> frames);
    void tellAudio(EmoteBox::AudioState state);

    const Process &process_;
    uint64_t box_;
    std::string folder_;
    bool folderChecked_ = false;
    uint32_t clipSeen_ = 0;
    uint32_t iconSeen_ = 0;

    EmoteBox::AudioAnswer answer_ = {};
    std::string loopPath_;
    bool inLoop_ = false;
    bool repeatLoop_ = false;
    uint32_t written_ = 0;
    std::optional<Song> song_;
};

} // namespace ol::loader
