#include "ol_loader/wait.hpp"

#include <chrono>
#include <thread>

#include "ol_loader/files.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/physical.hpp"
#include "ol_loader/start.hpp"
#include "ol_loader/story.hpp"
#include "ol_version.hpp"

namespace ol::loader {

namespace {

using namespace std::chrono_literals;
using std::chrono::milliseconds;

void logSupported() {
    for (const Build &build : builds) {
        for (const char *const *id = build.titleIds; *id; id++) {
            log("probe: supported: ", *id, " ", build.version);
        }
    }
}

/* Follows the game's frames, which stop while it loads. */
class FrameWatch {
  public:
    explicit FrameWatch(const Game &game) : game_(game), last_(read()) {}

    /* Whether there was a new frame within the last two seconds. */
    bool isRunning(milliseconds passed) {
        const std::optional<uint32_t> frame = read();
        if (frame && frame != last_) {
            last_ = frame;
            still_ = 0ms;
        } else {
            still_ += passed;
        }
        return still_ < stall;
    }

  private:
    static constexpr milliseconds stall = 2s;

    [[nodiscard]] std::optional<uint32_t> read() const {
        return game_.process.read<uint32_t>(game_.address(addresses::frameIndex));
    }

    const Game &game_;
    std::optional<uint32_t> last_;
    milliseconds still_ = stall;
};

/* What story mode is still waiting for, or nullptr. */
const char *findMissing(const Game &game, bool isRunning) {
    if (game.process.readPointer(game.address(addresses::playerPed)) == 0) {
        return "the player";
    }
    if (!isStoryHudLoaded(game)) {
        return "the HUD";
    }
    return isRunning ? nullptr : "frames to advance";
}

bool writeScale(const Process &process, uint64_t address, Bytes bytes) {
    return process.hidesCode() ? writePhysical(process, address, bytes) : process.write(address, bytes);
}

/* Changes what the game only reads while it starts, as soon as its data is there. */
class StartChanges {
  public:
    /* Only when the game was seen to start: later it has used the old numbers already. */
    void gameIsMissing() { isWaiting_ = true; }

    [[nodiscard]] bool isWaiting() const { return isWaiting_; }

    /* Says so when another resolution is chosen than the game started with. It is too late to change that now. */
    void gameIsReady(const Game &game) const {
        if (tries_ > 0 || game.build->value[menu::addresses::renderScales.index] == unknownOffset) {
            return;
        }
        const float scale = wantedScale(readFile(files::settings).value_or(""));
        if (!isScaleSet(game.process, game.address(menu::addresses::renderScales), scale)) {
            log("start: the game was running already, so the chosen resolution is not on");
            notify("Your resolution is not on. Close the game, send the menu, then start the game.");
        }
    }

    void poll(const Game &game) {
        constexpr int32_t mostTries = 600;
        if (!isWaiting_ || !game.build || game.base == 0) {
            return;
        }
        if (game.build->value[menu::addresses::renderScales.index] == unknownOffset) {
            isWaiting_ = false;
            return;
        }
        const float scale = wantedScale(readFile(files::settings).value_or(""));
        const StartState state = setScale(game.process, game.address(menu::addresses::renderScales), scale, writeScale);
        tries_++;
        if (state == StartState::NotYet && tries_ < mostTries) {
            return;
        }
        isWaiting_ = false;
        const auto thousandths = static_cast<int32_t>((scale * 1000.0F) + 0.5F);
        const auto frame = game.process.read<uint32_t>(game.address(addresses::frameIndex)).value_or(0);
        log("start: drawing at ", thousandths, " of 1000 of the picture: ",
            state == StartState::Done ? "set" : state == StartState::NotYet ? "never found" : "REFUSED", " after ",
            tries_, " tries, frame ", frame);
        if (state != StartState::Done && scale != wantedScale("")) {
            notify("The resolution could not be set. The game starts as usual.");
        }
    }

  private:
    bool isWaiting_ = false;
    int32_t tries_ = 0;
};

} // namespace

std::optional<Game> waitForGame() {
    StartChanges changes;
    milliseconds poll = 500ms;
    constexpr std::chrono::minutes startLimit = 2min;
    constexpr milliseconds loadLimit = 1min;
    milliseconds missing = 0ms;
    milliseconds loading = 0ms;
    for (;; std::this_thread::sleep_for(poll)) {
        const GameCheck check = checkGame();
        changes.poll(check.game);
        poll = check.state == GameState::Missing || changes.isWaiting() ? 50ms : 500ms;
        switch (check.state) {
        case GameState::Ready:
            log("probe: ", check.detail);
            changes.gameIsReady(check.game);
            notify("Game found. The menu loads in story mode.\nDetected game version ", check.game.build->version);
            return check.game;

        case GameState::Unsupported:
            log("probe: ", check.detail, "; nothing was written");
            logSupported();
            notify("Game version ", check.version, " is not supported.");
            return std::nullopt;

        case GameState::Missing:
            if (loading > 0ms) {
                log("probe: the game closed while starting; nothing was written");
                notify("The game closed. Send the menu again.");
                return std::nullopt;
            }
            if (missing == 0ms) {
                log("wait: ", check.detail, "; waiting up to ", startLimit.count(), " minutes for it to start");
                notify("Waiting ", startLimit.count(), " minutes for the game to start.");
            }
            if (missing >= startLimit) {
                log("wait: the game did not start; exiting");
                notify("The game did not start. Send the menu again.");
                return std::nullopt;
            }
            changes.gameIsMissing();
            missing += poll;
            break;

        case GameState::NotReady:
            if (loading >= loadLimit) {
                log("probe: ", check.detail);
                logMismatches(check.game);
                log("probe: not ready; nothing was written");
                notify("The menu does not fit this game. See loader.log.");
                return std::nullopt;
            }
            if (loading == 0ms) {
                log("wait: ", check.detail, "; giving it time to load");
            }
            loading += poll;
            break;
        }
    }
}

bool waitForStoryMode(const Game &game) {
    constexpr milliseconds poll = 100ms;
    constexpr milliseconds settle = 1s; /* how long everything must be there */
    constexpr milliseconds limit = 15min;
    FrameWatch frames(game);
    milliseconds ready = 0ms;
    const char *lastMissing = nullptr;
    for (milliseconds elapsed = 0ms; elapsed < limit; elapsed += poll) {
        std::this_thread::sleep_for(poll);
        if (game.process.isGone()) {
            return false;
        }
        const char *missing = findMissing(game, frames.isRunning(poll));
        if (missing && missing != lastMissing) {
            log("wait: not in story mode yet, waiting for ", missing);
        }
        lastMissing = missing;
        ready = missing ? 0ms : ready + poll;
        if (ready >= settle) {
            log("wait: in story mode after ", elapsed.count(), " ms");
            return true;
        }
    }
    log("wait: timed out waiting for story mode");
    return false;
}

} // namespace ol::loader
