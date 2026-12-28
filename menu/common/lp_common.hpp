#pragma once

#include "ol/ol.hpp"

/* Small helpers shared by features ported from LeonidaPro. */

inline ol::Vehicle lpCurrentVehicle() {
    return ol::Player::current().vehicle();
}

inline bool lpIsEvery(uint32_t frames) {
    return ol::frameNumber() % frames == 0;
}

inline bool lpIsFree(const ol::Entity &entity) {
    return !entity.isFromMission();
}
