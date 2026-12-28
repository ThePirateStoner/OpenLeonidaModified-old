#pragma once

#include "ol/ol.hpp"

/* LeonidaPro self extras not present in self/body.cpp: Always full armour and No fall damage. */

extern bool alwaysFullArmour;
extern bool noFallDamage;

/* True while No fall damage is keeping the player invincible for a fall or landing. */
bool isLandingProtected();

inline constexpr ol::Item alwaysFullArmourItem =
    ol::Toggle("Always full armour", alwaysFullArmour)
        .about("Works while you wear armour")
        .needs(ol::needs<ol::Person::armourNeeds>);

inline constexpr ol::Item noFallDamageItem =
    ol::Toggle("No fall damage", noFallDamage)
        .needs(ol::needs<ol::Entity::invincibleNeeds, ol::natives::entityHeight>);

extern const ol::Feature selfLpExtrasFeature;
extern const ol::Page selfLpExtrasPage;
