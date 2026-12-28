#include "self/lp_extras.hpp"

#include "common/lp_common.hpp"
#include "self/self.hpp"

using namespace ol;

bool alwaysFullArmour;
bool noFallDamage;

namespace {

bool isLanding;
bool wasLanding;
uint32_t inTheAir;

void protectLanding() {
    isLanding = true;
    inTheAir = frameNumber();
}

void watchFall(const Player &player, bool isOnFoot) {
    constexpr float fastFall = -5.0F;
    constexpr float standing = 1.4F;
    constexpr uint32_t framesAfter = 30; /* the damage comes after touching the ground */
    const bool isInTheAir = isOnFoot && player.height() > standing;
    if (isInTheAir && (isLanding || (noFallDamage && player.velocity().z < fastFall))) {
        protectLanding();
    } else if (isLanding && frameNumber() - inTheAir > framesAfter) {
        isLanding = false;
    }
}

void frame() {
    constexpr uint32_t keepUpFrames = 10;
    const Player player = Player::current();
    const bool isOnFoot = !player.vehicle();
    if (!player) {
        isLanding = false;
        wasLanding = false;
        return;
    }
    watchFall(player, isOnFoot);
    if (isLanding) {
        player.setInvincible(true);
    } else if (wasLanding && !isPlayerProtected()) {
        player.setInvincible(false);
    }
    wasLanding = isLanding;
    if (alwaysFullArmour && lpIsEvery(keepUpFrames) && player.isAlive()) {
        player.refillArmour();
    }
}

constexpr Setting settings[] = {
    {"lp_always_full_armour", alwaysFullArmour, false},
    {"lp_no_fall_damage", noFallDamage, false},
};

constexpr Item items[] = {
    alwaysFullArmourItem,
    noFallDamageItem,
};

} // namespace

bool isLandingProtected() {
    return isLanding;
}

const Feature selfLpExtrasFeature = {
    .settings = settings,
    .init =
        [] {
            isLanding = false;
            wasLanding = false;
        },
    .frame = frame,
};

const Page selfLpExtrasPage = {.title = "More health", .items = items};
