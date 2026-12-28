#pragma once

#include "ol/ol.hpp"

/* How large the game draws its picture before PSSR makes it 4K. Smaller is faster. The game reads this only while it
 * starts, so the loader changes it then (base/loader/src/start.cpp), going by this setting. */
extern int32_t chosenResolution;
extern const ol::Feature resolutionFeature;

inline constexpr const char *resolutionNames[] = {"As the game does", "Faster, 1260p", "Fastest, 1080p", nullptr};

void explainResolution();

/* Writes the size that is in use, such as "2560 x 1440", and whether the chosen one is still to come. */
void writeResolution(ol::TextWriter &out);

/* Of the picture that PSSR gets, or 0 when it is not known. */
int32_t drawnHeight();

inline constexpr auto resolutionNeeds = ol::listOf<menu::addresses::upscaler>;
