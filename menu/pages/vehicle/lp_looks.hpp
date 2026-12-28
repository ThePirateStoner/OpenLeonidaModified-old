#pragma once

#include "ol/ol.hpp"

/* LeonidaPro vehicle looks and named versions (separate from vehicle/looks.{hpp,cpp} to avoid link collisions). */

struct LpVehicleLook {
    const char *name = "";
    ol::VehicleVariant variant;
};

/* All versions of one model from LeonidaPro's table. */
ol::List<const LpVehicleLook> lpLooksOf(uint64_t model);

enum class LpVersionGroup : uint8_t { Special, Police, Military };

/* A version that is listed by its own name. */
struct LpNamedVersion {
    const char *name = "";
    uint64_t model = 0;
    ol::VehicleVariant variant;
    LpVersionGroup group = LpVersionGroup::Special;
};

ol::List<const LpNamedVersion> lpNamedVersions();

/* Every ready-made version of each vehicle (kinds -> vehicles -> versions). */
extern const ol::Page versionsPage;
