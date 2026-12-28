#include "misc/resolution.hpp"

using namespace ol;

int32_t chosenResolution;

namespace {

constexpr int32_t pssr = 5;

struct Size {
    int32_t width;
    int32_t height;
};

/* What PSSR gets. Nothing while the game uses something else. */
Size drawnSize() {
    const uintptr_t kind = memory::follow(menu::addresses::upscaler.get(), 0x8);
    const uintptr_t size = memory::follow(menu::addresses::upscaler.get(), 0x160);
    if (kind == 0 || memory::read<int32_t>(kind) != pssr) {
        return {};
    }
    const Size drawn = {.width = static_cast<int32_t>(memory::read<float>(size)),
                        .height = static_cast<int32_t>(memory::read<float>(size + 4))};
    const bool isSize = drawn.width > 0 && drawn.width <= 3840 && drawn.height > 0 && drawn.height <= 2160;
    return isSize ? drawn : Size{};
}

/* Of the picture that goes with a choice. */
constexpr int32_t heights[] = {1440, 1260, 1080};
static_assert(count(resolutionNames) == count(heights) + 1, "one height for each name");

/* Whether the game draws in another size than the chosen one. Without a choice, only when it is one of ours. */
bool isOther(int32_t height) {
    constexpr int32_t tolerance = 4;
    const auto is = [&](int32_t wanted) { return height >= wanted - tolerance && height <= wanted + tolerance; };
    return chosenResolution == 0 ? is(heights[1]) || is(heights[2]) : !is(heights[chosenResolution]);
}

/* Once, for the log. */
void report() {
    static bool isDone;
    if (isDone || !areKnown(needs<resolutionNeeds>)) {
        return;
    }
    isDone = true;
    char text[96];
    TextWriter out(text);
    out.append("resolution: choice ", chosenResolution, ", drawn at ");
    writeResolution(out);
    log(text);
}

constexpr Setting settings[] = {{"picture_resolution", chosenResolution, resolutionNames, 0}};

} // namespace

void writeResolution(TextWriter &out) {
    const Size size = drawnSize();
    if (size.width == 0) {
        out.append("not known");
        return;
    }
    out.append(size.width, " x ", size.height);
    if (isOther(size.height)) {
        out.append(", ", heights[chosenResolution], "p not on yet");
    }
}

int32_t drawnHeight() {
    return areKnown(needs<resolutionNeeds>) ? drawnSize().height : 0;
}

void explainResolution() {
    showHelp("From the next start: close the game, send the menu, then start the game.");
}

const Feature resolutionFeature = {.settings = settings, .frame = report};
