#pragma once

#include "ol/ol.hpp"

/* Weapons that fall out of the player's hands, so that the game itself makes something to pick up. */

/* Gives the weapon if the player does not have it, takes it in the hands and drops it. */
void dropWeapon(ol::Weapon weapon, int32_t amount);

void dropWeaponInHands();

extern const ol::Feature dropFeature;

inline constexpr auto dropNeeds = ol::listOf<ol::Inventory::weaponNeeds, menu::natives::pedDropWeapon>;
