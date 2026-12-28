#pragma once

#include "ol/ol.hpp"

/* LeonidaPro collectibles, tours, auto-collect, WAiNK phone scans, check marks, and teleport extras. */

extern const ol::Feature collectFeature;
extern ol::Page collectPlacesPage;
extern const ol::Page tourPage;
extern const ol::Page collectByItselfPage;
extern const ol::Page scanPage;
extern const ol::Page marksPage;
extern const ol::Page collectPage;

extern int32_t collectArrival;
extern const char *const collectArrivalNames[];

void collectGoAhead();
void collectGoUp();
void collectGoToLastVehicle();

extern const ol::Item collectArrivalItem;
extern const ol::Item collectAheadItem;
extern const ol::Item collectUpItem;
extern const ol::Item collectLastVehicleItem;
