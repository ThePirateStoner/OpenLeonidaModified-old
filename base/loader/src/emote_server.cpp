#include "ol_loader/emote_server.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <vector>

#include <sys/stat.h>

#include "emote_png.hpp"
#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

bool isSafeRelative(const char *path) {
    if (!path || path[0] == '\0' || path[0] == '/') {
        return false;
    }
    for (size_t i = 0; path[i] != '\0'; i++) {
        if (path[i] == '.' && path[i + 1] == '.') {
            return false;
        }
    }
    return true;
}

bool dirExists(const std::string &path) {
    struct stat st = {};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

std::string trimCString(const char *buf, size_t cap) {
    size_t n = 0;
    while (n < cap && buf[n] != '\0') {
        n++;
    }
    return {buf, n};
}

} // namespace

EmoteServer::EmoteServer(const Process &process, uint64_t box, std::string folder)
    : process_(process), box_(box), folder_(std::move(folder)) {
    mkdir(folder_.c_str(), 0777);
}

template <typename T> bool EmoteServer::write(size_t place, const T &value) const {
    return process_.write(box_ + place, bytesOf(value));
}

void EmoteServer::poll() {
    if (!folderChecked_) {
        checkFolder();
    }
    pollClip();
    pollIcons();
    pollAudio();
}

void EmoteServer::checkFolder() {
    folderChecked_ = true;
    const bool ready = dirExists(folder_ + "/poses");
    const auto state = ready ? EmoteBox::AssetsState::Ready : EmoteBox::AssetsState::Missing;
    static_cast<void>(write(offsetof(EmoteBox, assetsState), state));
    log(ready ? "emotes: assets found in " : "emotes: missing assets folder ", folder_.c_str());
}

void EmoteServer::pollClip() {
    const auto req = process_.read<uint32_t>(box_ + offsetof(EmoteBox, clipRequest));
    if (!req || *req == clipSeen_) {
        return;
    }
    char nameBuf[sizeof(EmoteBox::clipName)] = {};
    if (!process_.readBytes(box_ + offsetof(EmoteBox, clipName),
                            {reinterpret_cast<uint8_t *>(nameBuf), sizeof(nameBuf)})) {
        return;
    }
    const std::string name = trimCString(nameBuf, sizeof(nameBuf));
    uint32_t size = 0;
    if (isSafeRelative(name.c_str())) {
        const std::string path = folder_ + "/poses/" + name + ".vian";
        if (FILE *file = std::fopen(path.c_str(), "rb")) {
            std::fseek(file, 0, SEEK_END);
            const long len = std::ftell(file);
            std::fseek(file, 0, SEEK_SET);
            if (len > 0 && static_cast<uint64_t>(len) <= EmoteBox::maxClipBytes) {
                std::vector<uint8_t> data(static_cast<size_t>(len));
                if (std::fread(data.data(), 1, data.size(), file) == data.size() &&
                    process_.write(box_ + offsetof(EmoteBox, clipData), data)) {
                    size = static_cast<uint32_t>(data.size());
                }
            } else {
                log("emotes: clip too large or empty: ", name.c_str());
            }
            std::fclose(file);
        }
    }
    if (size == 0) {
        log("emotes: missing clip ", name.c_str());
    }
    static_cast<void>(write(offsetof(EmoteBox, clipSize), size));
    clipSeen_ = *req;
    static_cast<void>(write(offsetof(EmoteBox, clipAnswer), clipSeen_));
}

void EmoteServer::pollIcons() {
    const auto req = process_.read<uint32_t>(box_ + offsetof(EmoteBox, iconRequest));
    if (!req || *req == iconSeen_) {
        return;
    }
    char ids[EmoteBox::iconSlots][40] = {};
    if (!process_.readBytes(box_ + offsetof(EmoteBox, iconIds),
                            {reinterpret_cast<uint8_t *>(ids), sizeof(ids)})) {
        return;
    }
    uint8_t valid[EmoteBox::iconSlots] = {};
    std::vector<uint8_t> rgba(EmoteBox::iconBytes);
    for (uint32_t i = 0; i < EmoteBox::iconSlots; ++i) {
        const std::string id = trimCString(ids[i], sizeof(ids[i]));
        if (!id.empty() && isSafeRelative(id.c_str())) {
            const std::string path = folder_ + "/rdr/" + id + "/icon.png";
            if (decodePngIconRgba(path.c_str(), rgba.data(), EmoteBox::iconSize) &&
                process_.write(box_ + offsetof(EmoteBox, iconRgba) + (static_cast<size_t>(i) * EmoteBox::iconBytes),
                               rgba)) {
                valid[i] = 1U;
            }
        }
    }
    static_cast<void>(write(offsetof(EmoteBox, iconValid), valid));
    iconSeen_ = *req;
    static_cast<void>(write(offsetof(EmoteBox, iconAnswer), iconSeen_));
}

void EmoteServer::pollAudio() {
    const auto wanted = process_.read<EmoteBox::AudioWanted>(box_ + offsetof(EmoteBox, audioWanted));
    if (!wanted) {
        return;
    }
    if (answer_.seq != wanted->seq) {
        startAudio(*wanted);
    }
    if (song_) {
        fillAudio(wanted->read);
    }
}

void EmoteServer::startAudio(const EmoteBox::AudioWanted &wanted) {
    answer_.seq = wanted.seq;
    written_ = wanted.read;
    static_cast<void>(write(offsetof(EmoteBox, audioWritten), written_));
    song_.reset();
    loopPath_.clear();
    inLoop_ = false;
    repeatLoop_ = wanted.loop != 0;

    if (wanted.stop != 0) {
        tellAudio(EmoteBox::AudioState::Stopped);
        return;
    }
    const std::string intro = trimCString(wanted.introPath, sizeof(wanted.introPath));
    const std::string loop = trimCString(wanted.loopPath, sizeof(wanted.loopPath));
    if (!loop.empty() && isSafeRelative(loop.c_str())) {
        loopPath_ = folder_ + "/" + loop;
    }
    if (!intro.empty() && isSafeRelative(intro.c_str())) {
        song_ = Song::open(folder_ + "/" + intro);
        inLoop_ = false;
    }
    if (!song_ && !loopPath_.empty()) {
        song_ = Song::open(loopPath_);
        inLoop_ = true;
    }
    if (!song_) {
        log("emotes: cannot open audio intro=", intro.c_str(), " loop=", loop.c_str());
        tellAudio(EmoteBox::AudioState::Failed);
        return;
    }
    tellAudio(EmoteBox::AudioState::Playing);
}

bool EmoteServer::openNextSegment() {
    if (!inLoop_ && !loopPath_.empty()) {
        song_ = Song::open(loopPath_);
        inLoop_ = true;
        return song_.has_value();
    }
    if (inLoop_ && repeatLoop_ && !loopPath_.empty()) {
        song_ = Song::open(loopPath_);
        return song_.has_value();
    }
    return false;
}

void EmoteServer::fillAudio(uint32_t framesRead) {
    auto ready = static_cast<int32_t>(written_ - framesRead);
    if (ready < 0) {
        written_ = framesRead;
        ready = 0;
    }
    const size_t wanted = EmoteBox::ringSize - static_cast<uint32_t>(ready);
    if (wanted == 0) {
        return;
    }
    std::vector<SoundFrame> frames(wanted);
    size_t filled = 0;
    int transitions = 0;
    while (filled < wanted && song_) {
        const size_t got = song_->read(std::span<SoundFrame>(frames).subspan(filled));
        filled += got;
        if (filled < wanted) {
            if (transitions++ >= 4 || !openNextSegment()) {
                song_.reset();
                break;
            }
        }
    }
    frames.resize(filled);
    if (!writeFrames(frames)) {
        song_.reset();
        tellAudio(EmoteBox::AudioState::Failed);
        return;
    }
    if (!song_) {
        tellAudio(EmoteBox::AudioState::Ended);
    }
}

bool EmoteServer::writeFrames(std::span<const SoundFrame> frames) {
    const uint32_t place = written_ % EmoteBox::ringSize;
    const size_t first = std::min<size_t>(frames.size(), EmoteBox::ringSize - place);
    const auto writePart = [this](size_t at, std::span<const SoundFrame> part) {
        const Bytes bytes(reinterpret_cast<const uint8_t *>(part.data()), part.size_bytes());
        return part.empty() || process_.write(box_ + offsetof(EmoteBox, audioRing) + (at * sizeof(SoundFrame)), bytes);
    };
    if (!writePart(place, frames.first(first)) || !writePart(0, frames.subspan(first))) {
        return false;
    }
    written_ += static_cast<uint32_t>(frames.size());
    return write(offsetof(EmoteBox, audioWritten), written_);
}

void EmoteServer::tellAudio(EmoteBox::AudioState state) {
    answer_.state = state;
    static_cast<void>(write(offsetof(EmoteBox, audioAnswer), answer_));
}

} // namespace ol::loader
