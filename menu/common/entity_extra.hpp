#pragma once

#include "ol/angle.hpp"
#include "ol/entity.hpp"
#include "ol/memory.hpp"
#include "ol/native.hpp"
#include "ol/offsets.hpp"

/* Small helpers that LeonidaPro put in base/, kept in menu/common/ so base/ stays clean. */

namespace ol {

inline void turnEntityTo(const Entity &entity, const Vec3 &way) {
    if (areKnown(needs<menu::natives::entitySetHeading>)) {
        menu::natives::entitySetHeading.call(entity, withinTurn(headingOf(way.x, way.y)) / degree);
    }
}

inline uint32_t entityOriginOf(uintptr_t object) {
    return object ? (memory::read<uint32_t>(object + values::entityOrigin.get()) >> 18U) & 0xfU : 0;
}

inline uint32_t entityNumberOf(uintptr_t object) {
    return object ? memory::read<uint32_t>(object + values::entityId.get()) : 0;
}

} // namespace ol
