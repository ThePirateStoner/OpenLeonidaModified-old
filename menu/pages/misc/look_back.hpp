#pragma once

#include "misc/misc.hpp"
#include "ol/ol.hpp"

/* LeonidaPro "Look at yourself (right stick)" camera toggle, adapted to OL's ScriptCamera natives (independent of
 * misc/camera.cpp's wardrobeCam). */

extern bool lookAtSelfCam;

void stopLookAtSelf();

inline constexpr ol::Item lookAtSelfCamItem =
    ol::Toggle("Look at yourself (right stick)", lookAtSelfCam)
        .needs(ol::needs<cameraNeeds, menu::natives::cameraLookAt, ol::rayNeeds>)
        .about("Shows you from the front. The stick turns the camera and zooms in.");

extern const ol::Feature lookBackFeature;
