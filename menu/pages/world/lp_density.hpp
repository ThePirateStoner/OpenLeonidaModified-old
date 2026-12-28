#pragma once

#include "ol/ol.hpp"

/* LeonidaPro traffic_limits density feature: lowers street traffic and people limits and removes extra street-life
 * vehicles. Coexists with world/density.{hpp,cpp} (only touches memory while below 100%). */
extern int32_t lpTrafficLimitPercent;
extern int32_t lpPeopleLimitPercent;

inline constexpr ol::IntRange lpDensityRange = {.min = 0, .max = 100, .step = 10, .initial = 100};

inline constexpr auto lpTrafficDensityNeeds =
    ol::listOf<menu::natives::trafficDensity, menu::addresses::trafficLimits>;
inline constexpr auto lpPeopleDensityNeeds =
    ol::listOf<menu::natives::peopleDensity, menu::natives::streetPeopleDensity, menu::natives::scenarioDensity,
               menu::addresses::gameLimits>;

extern const ol::Feature lpDensityFeature;
extern const ol::Page lpDensityPage;
