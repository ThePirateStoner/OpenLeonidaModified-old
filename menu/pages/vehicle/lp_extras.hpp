#pragma once

#include "ol/ol.hpp"

/* LeonidaPro vehicle extras not present in OL's existing vehicle pages. */

extern bool alwaysRemoveTrackers;
extern bool removeLastSpawned;
extern bool lpShowSpeed;
extern int32_t lpSpeedUnit;
inline constexpr const char *lpSpeedUnitNames[] = {"km/h", "mph", nullptr};

void ownLastVehicle();
void removeTrackerFromLast();
void removeLastVehicle();

/* Optional hook for vehicle/spawn.cpp when removeLastSpawned is enabled (trailers only replace the last trailer;
 * other vehicles are removed 4.5 s after the new one arrives). */
void onLpVehicleSpawned(const ol::Vehicle &vehicle);

inline constexpr ol::Item makeItMineItem =
    ol::Action("Make it mine", ownLastVehicle)
        .icon(ol::icons::lock)
        .about("Removes the tracker and the alarm, and makes it your own vehicle")
        .needs(ol::needs<menu::natives::vehicleTracker, menu::natives::vehicleSetAlarm, menu::natives::vehicleLock,
                         menu::natives::vehicleOwner, menu::natives::playerAddVehicle>);

inline constexpr ol::Item removeTrackerItem =
    ol::Action("Remove the tracker", removeTrackerFromLast)
        .needs(ol::needs<menu::natives::vehicleTracker, menu::natives::vehicleSetAlarm>);

inline constexpr ol::Item alwaysRemoveTrackersItem =
    ol::Toggle("Always remove trackers", alwaysRemoveTrackers)
        .about("From each vehicle that you get into")
        .needs(ol::needs<menu::natives::vehicleTracker, menu::natives::vehicleSetAlarm>);

inline constexpr ol::Item removeLastVehicleItem =
    ol::Action("Remove my last vehicle", removeLastVehicle).needs(ol::needs<ol::Entity::removeNeeds>);

inline constexpr ol::Item removeLastSpawnedItem =
    ol::Toggle("Remove the last one I got", removeLastSpawned).about("A trailer only replaces the last trailer");

inline constexpr ol::Item lpShowSpeedItem =
    ol::Toggle("Show the speed", lpShowSpeed).needs(ol::needs<ol::Entity::velocityNeeds>);

inline constexpr ol::Item lpSpeedUnitItem = ol::Choice("Speed in", lpSpeedUnit, lpSpeedUnitNames);

extern const ol::Feature vehicleLpFeature;
extern const ol::Page vehicleLpPage;
