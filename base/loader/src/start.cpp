#include "ol_loader/start.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace ol::loader {

namespace {

/* By the game's modes. Consoles with PSSR use the second one: 1440 lines for a 4K picture. */
constexpr std::array<float, 4> usualScales = {0.76923F, 2.0F / 3.0F, 0.58824F, 0.5F};
constexpr size_t usedMode = 1;

/* A bit more than the exact part, so that the size is never rounded down to an odd number. */
constexpr float scaleFor(int32_t width) {
    return (static_cast<float>(width) + 0.125F) / 3840.0F;
}

constexpr std::array<float, 3> choices = {usualScales[usedMode], scaleFor(2240), scaleFor(1920)};

bool isNear(float a, float b) {
    return std::fabs(a - b) < 0.0005F;
}

} // namespace

float wantedScale(std::string_view settings) {
    constexpr std::string_view key = "picture_resolution=";
    for (size_t start = 0; start < settings.size();) {
        const size_t end = std::min(settings.find('\n', start), settings.size());
        const std::string_view line = settings.substr(start, end - start);
        if (line.starts_with(key) && line.size() > key.size()) {
            const auto choice = static_cast<size_t>(line[key.size()] - '0');
            return choice < choices.size() ? choices[choice] : choices[0];
        }
        start = end + 1;
    }
    return choices[0];
}

StartState setScale(const Process &process, uint64_t table, float scale,
                    bool (*write)(const Process &process, uint64_t address, Bytes bytes)) {
    const auto found = process.read<std::array<float, usualScales.size()>>(table);
    if (!found || std::ranges::all_of(*found, [](float value) { return value == 0.0F; })) {
        return StartState::NotYet;
    }
    for (size_t i = 0; i < found->size(); i++) {
        const bool isOurs =
            i == usedMode && std::ranges::any_of(choices, [&](float choice) { return isNear((*found)[i], choice); });
        if (!isNear((*found)[i], usualScales[i]) && !isOurs) {
            return StartState::Refused;
        }
    }
    if (isNear((*found)[usedMode], scale)) {
        return StartState::Done;
    }
    return write(process, table + (usedMode * sizeof(float)), bytesOf(scale)) ? StartState::Done : StartState::Refused;
}

bool isScaleSet(const Process &process, uint64_t table, float scale) {
    const auto found = process.read<std::array<float, usualScales.size()>>(table);
    return !found || isNear((*found)[usedMode], scale);
}

} // namespace ol::loader
