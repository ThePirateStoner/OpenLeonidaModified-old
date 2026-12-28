#pragma once

#include "ol/ol.hpp"
#include "weapon/drop.hpp"

/* LeonidaPro weapon extras: giving all guns/tools and dropping weapons on the ground. */

void giveAllGunsOnly();
void giveAllWeaponsAndTools();

extern ol::Page dropWeaponPage;
extern const ol::Page weaponLpPage;

inline constexpr ol::Item giveAllGunsItem =
    ol::Action("Give all guns", giveAllGunsOnly).needs(ol::needs<ol::Inventory::weaponNeeds>);

inline constexpr ol::Item giveAllGunsAndToolsItem =
    ol::Action("Give all guns and tools", giveAllWeaponsAndTools).needs(ol::needs<ol::Inventory::weaponNeeds>);

inline constexpr ol::Item dropWeaponPageItem =
    ol::Submenu("Put a weapon on the ground", dropWeaponPage)
        .about("You get it, take it in your hands and drop it. One that you carry already is dropped too");

inline constexpr ol::Item dropWeaponInHandsItem =
    ol::Action("Drop the weapon in my hands", dropWeaponInHands).needs(ol::needs<dropNeeds>);
