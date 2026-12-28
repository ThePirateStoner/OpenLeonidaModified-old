#pragma once

#include "ol/ol.hpp"

/* Gold medals at the two shooting ranges. */

namespace ranges {

enum class Level : uint8_t { Beginner, Intermediate, Advanced, Master };

/* A round that the game has a medal for. */
struct Round {
    int32_t course = 0; /* in courseNames */
    Level level = Level::Beginner;
};

inline constexpr int32_t allRounds = 42;
extern const char *const courseNames[];

/* How many of the rounds of a course the player has gold for, or of all of them with -1. -1 when it is not known. */
int32_t goldsOf(int32_t course);
int32_t roundsOf(int32_t course);

/* Tells the game that the player has won gold, just as a round that is played does. The game then counts it and
 * gives what belongs to it. It never takes a better result away, and only writes a time where there is none. */
class Winner {
  public:
    [[nodiscard]] bool isOn() const { return static_cast<bool>(task_); }

    /* At one course, or at all with -1; at most so many. */
    void start(int32_t course, int32_t most);

    /* Shows the gold medals that the player has but the map does not, and gives them the time that they lack. */
    void repair();
    void stop(const char *why);

    static Winner &one() { return winner; }

  private:
    enum class Step : uint8_t { Choose, Finish, Check };

    void begin(int32_t course, int32_t most);
    void step();
    void choose();
    void check();
    [[nodiscard]] bool isNext(const Round &round) const;

    static Winner winner;
    ol::Task task_;
    Step step_ = Step::Choose;
    Round round_;
    int32_t course_ = 0;
    int32_t most_ = 0;
    int32_t won_ = 0;
    int32_t at_ = 0;
    int32_t before_ = 0;
    bool repairs_ = false;
};

inline constexpr auto rangeNeeds = ol::listOf<menu::natives::statGet>;
inline constexpr auto rangeWinNeeds =
    ol::listOf<rangeNeeds, menu::natives::rangeUnlock, menu::natives::rangeBegin, menu::natives::rangeFinish,
               menu::natives::rangeFinishPoints, menu::natives::contentAddFlag, menu::natives::contentHasFlag>;

} // namespace ranges

extern const ol::Page rangesPage;
extern const ol::Feature rangesFeature;
