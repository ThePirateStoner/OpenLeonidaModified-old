#include "core/emotes.hpp"

#include "core/atomic.hpp"
#include "core/host.hpp"
#include "ol/memory.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

constexpr uint32_t blockSize = 256;

Atomic<uint16_t> replacedStation;
Atomic<bool> audioPaused;
Atomic<bool> audioActive;
Atomic<uint32_t> audioGainBits;
Atomic<uint32_t> padCombo;
Atomic<uint32_t> padButtons;
Atomic<bool> padStick;
Atomic<bool> wheelOpen;

Gate audioGate;
uint32_t lastClockCount;
SoundFrame audioBlock[blockSize];

EmoteBox &box() {
    return host()->shared->emotes;
}

template <typename T> T loadAtomic(const T &place) {
    T value;
    __atomic_load(&place, &value, __ATOMIC_ACQUIRE);
    return value;
}

template <typename T> void storeAtomic(T &place, T value) {
    __atomic_store_n(&place, value, __ATOMIC_RELEASE);
}

float gainValue() {
    return __builtin_bit_cast(float, audioGainBits.load());
}

float *samplesOf(uint16_t buffer) {
    constexpr uint16_t none = 0xffff;
    constexpr uintptr_t buffersAt = 0x28;
    constexpr size_t bufferSize = blockSize * sizeof(float);
    const uintptr_t first = memory::readPointer(memory::follow(addresses::soundBuffers.get(), buffersAt));
    const uintptr_t place = first + (static_cast<uintptr_t>(buffer) * bufferSize);
    const bool ok = buffer != none && first != 0 && memory::isReadable(place, bufferSize);
    return ok ? reinterpret_cast<float *>(place) : nullptr;
}

void readNextBlock() {
    EmoteBox &b = box();
    const uint32_t place = b.audioWanted.read;
    const auto ready = static_cast<int32_t>(loadAtomic(b.audioWritten) - place);
    const uint32_t size =
        audioPaused.load() ? 0U : static_cast<uint32_t>(clamp<int32_t>(ready, 0, static_cast<int32_t>(blockSize)));
    for (uint32_t i = 0; i < blockSize; ++i) {
        audioBlock[i] = i < size ? b.audioRing[(place + i) % EmoteBox::ringSize] : SoundFrame{};
    }
    storeAtomic(b.audioWanted.read, place + size);
}

} // namespace

void resetEmotes() {
    audioGate.reset();
    lastClockCount = 0;
    replacedStation.store(0);
    audioPaused.store(false);
    audioActive.store(false);
    audioGainBits.store(__builtin_bit_cast(uint32_t, 1.0F));
    padCombo.store(0);
    padButtons.store(0);
    padStick.store(false);
    wheelOpen.store(false);
}

bool playEmoteAudioInto(uintptr_t sound, int32_t channels, uint16_t *bufferIndices) {
    constexpr uintptr_t stationAt = 0x34;
    constexpr uintptr_t countAt = 0x1548;
    const uint16_t station = replacedStation.load();
    if (station == 0 || memory::read<uint16_t>(sound + stationAt) != station) {
        return false;
    }
    const Gate::Pass pass = audioGate.enter();
    const uintptr_t clock = memory::readPointer(addresses::soundClock.get());
    const uint32_t count = clock ? memory::read<uint32_t>(clock + countAt) : 0;
    const bool haveBlock = pass && count != lastClockCount && audioActive.load();
    if (haveBlock) {
        lastClockCount = count;
        readNextBlock();
    }
    const float gain = gainValue();
    constexpr float inv = 1.0F / 32768.0F;
    for (int32_t ch = 0; ch < channels; ++ch) {
        float *const samples = samplesOf(bufferIndices[ch]);
        if (!samples) {
            continue;
        }
        for (uint32_t i = 0; i < blockSize; ++i) {
            if (!haveBlock) {
                samples[i] = 0.0F;
                continue;
            }
            const float raw = channels == 1
                                  ? static_cast<float>(audioBlock[i].left + audioBlock[i].right) * (0.5F * inv)
                                  : static_cast<float>((ch % 2 == 0) ? audioBlock[i].left : audioBlock[i].right) * inv;
            float v = raw * gain;
            if (v > 1.0F) {
                v = 1.0F;
            } else if (v < -1.0F) {
                v = -1.0F;
            }
            samples[i] = v;
        }
    }
    return true;
}

uint32_t emotePadCombo() {
    return padCombo.load();
}

uint32_t emotePadButtons() {
    return padButtons.load();
}

bool emotePadTakesRightStick() {
    return padStick.load();
}

bool isEmoteWheelClaiming() {
    return wheelOpen.load();
}

namespace emotes {

AssetsState assetsState() {
    const uint32_t v = loadAtomic(box().assetsState);
    if (v == static_cast<uint32_t>(EmoteBox::AssetsState::Ready)) {
        return AssetsState::Ready;
    }
    if (v == static_cast<uint32_t>(EmoteBox::AssetsState::Missing)) {
        return AssetsState::Missing;
    }
    return AssetsState::Checking;
}

bool requestClip(const char *name) {
    if (!name || name[0] == '\0' || isClipPending()) {
        return false;
    }
    EmoteBox &b = box();
    TextWriter(b.clipName).append(name);
    storeAtomic(b.clipRequest, b.clipRequest + 1);
    return true;
}

bool isClipPending() {
    const EmoteBox &b = box();
    return loadAtomic(b.clipAnswer) != loadAtomic(b.clipRequest);
}

uint32_t clipRequestId() {
    return loadAtomic(box().clipRequest);
}

uint32_t clipAnswerId() {
    return loadAtomic(box().clipAnswer);
}

const uint8_t *clipBytes(uint32_t &outSize) {
    const EmoteBox &b = box();
    outSize = loadAtomic(b.clipSize);
    return outSize > 0 && outSize <= EmoteBox::maxClipBytes ? b.clipData : nullptr;
}

void requestPageIcons(const char *const ids[8], int32_t count) {
    EmoteBox &b = box();
    for (uint32_t i = 0; i < EmoteBox::iconSlots; ++i) {
        b.iconIds[i][0] = '\0';
        if (static_cast<int32_t>(i) < count && ids[i] && ids[i][0] != '\0') {
            TextWriter(b.iconIds[i]).append(ids[i]);
        }
    }
    storeAtomic(b.iconRequest, b.iconRequest + 1);
}

bool iconsReady() {
    const EmoteBox &b = box();
    return loadAtomic(b.iconAnswer) == loadAtomic(b.iconRequest);
}

uint32_t iconRequestId() {
    return loadAtomic(box().iconRequest);
}

uint32_t iconAnswerId() {
    return loadAtomic(box().iconAnswer);
}

const uint8_t *iconRgba(int32_t slot, uint32_t &outSize) {
    outSize = 0;
    if (slot < 0 || static_cast<uint32_t>(slot) >= EmoteBox::iconSlots) {
        return nullptr;
    }
    const EmoteBox &b = box();
    if (loadAtomic(b.iconValid[slot]) == 0U) {
        return nullptr;
    }
    outSize = EmoteBox::iconSize;
    return b.iconRgba[slot];
}

void playAudio(const char *introRel, const char *loopRel, bool loop) {
    EmoteBox &b = box();
    const bool hasIntro = introRel && introRel[0] != '\0';
    const bool hasLoop = loopRel && loopRel[0] != '\0';
    if (!hasIntro && !hasLoop) {
        stopAudio();
        return;
    }
    TextWriter(b.audioWanted.introPath).append(hasIntro ? introRel : "");
    TextWriter(b.audioWanted.loopPath).append(hasLoop ? loopRel : "");
    b.audioWanted.loop = loop ? 1U : 0U;
    b.audioWanted.stop = 0U;
    storeAtomic(b.audioWanted.seq, b.audioWanted.seq + 1);
    audioActive.store(true);
}

void stopAudio() {
    EmoteBox &b = box();
    audioActive.store(false);
    b.audioWanted.stop = 1U;
    b.audioWanted.loop = 0U;
    b.audioWanted.introPath[0] = '\0';
    b.audioWanted.loopPath[0] = '\0';
    storeAtomic(b.audioWanted.seq, b.audioWanted.seq + 1);
}

void setAudioVolume(float volume) {
    const float clamped = clamp(volume, 0.0F, 2.0F);
    audioGainBits.store(__builtin_bit_cast(uint32_t, clamped));
}

void setAudioPaused(bool paused) {
    audioPaused.store(paused);
}

void replaceStation(uint16_t number) {
    replacedStation.store(number);
}

AudioState audioState() {
    const EmoteBox &b = box();
    if (!audioActive.load()) {
        return AudioState::Stopped;
    }
    if (loadAtomic(b.audioAnswer.seq) != loadAtomic(b.audioWanted.seq)) {
        return AudioState::Playing;
    }
    switch (loadAtomic(b.audioAnswer.state)) {
    case EmoteBox::AudioState::Ended:
        return AudioState::Ended;
    case EmoteBox::AudioState::Failed:
        return AudioState::Failed;
    case EmoteBox::AudioState::Stopped:
        return AudioState::Stopped;
    default:
        return AudioState::Playing;
    }
}

uint32_t audioFramesRead() {
    return loadAtomic(box().audioWanted.read);
}

void setWheelClaim(uint32_t combo, uint32_t hiddenButtons, bool takesRightStick, bool isOpen) {
    padCombo.store(combo);
    padButtons.store(hiddenButtons);
    padStick.store(takesRightStick);
    wheelOpen.store(isOpen);
}

} // namespace emotes

} // namespace ol
