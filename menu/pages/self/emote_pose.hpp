#pragma once

#include "ol/types.hpp"

/*
 * Freestanding PS5 port of the VI-Emotes `.vian` (v3 & v4) skeletal pose engine.
 * Hooks `pose_job` (0x8ca8da0) and `fast_pose_job` (0x8cb13b0) on 01.003.001 / 01.003.002 to write
 * retargeted bone rotations and hip offset directly into the animation frame before FK runs.
 * Zero game function calls run inside the hooks.
 */

namespace emotePose {

inline constexpr int32_t maxSlots = 64; /* slot 0 = player, 1..63 = Party Mode NPCs */

/* Installs the pose_job and fast_pose_job code hooks when supported on this game version. */
void installHooks();
[[nodiscard]] bool hooksReady();
[[nodiscard]] bool isSupported();

/* Looks up the game's crSkeleton* pointer for a live CPed* object (call on script thread only). */
uintptr_t skeletonOf(uintptr_t pedObject);

/* True when the given clip name is already decoded in the in-memory clip cache. */
[[nodiscard]] bool hasClip(const char *name);

/* Parses a raw `.vian` file (v3 or v4) into the clip cache and returns its slot index, or -1 on error. */
int32_t loadClip(const char *name, const uint8_t *bytes, uint32_t size);

/* Starts or switches a slot (0 = player, 1..63 = NPC). `clipSlot` comes from loadClip() / findClip(). */
int32_t findClip(const char *name);
bool startSlot(int32_t slot, uintptr_t pedObject, uintptr_t state, int32_t clipSlot, double nowSeconds,
               double tStartSeconds, float blendIn, bool fixedFacing);
void stopSlot(int32_t slot, double nowSeconds);
void clearAll();
void setPaused(bool paused, double nowSeconds);

/* Runtime arm/helper/IK tuning (matches VI-Emotes v2.0.1 vi-emotes-pose.ini defaults). */
void setTuning(bool elbowHinge, bool clavicleClamp, int32_t helperResetMode, bool footIk);

/* 3D Hand Contact IK (side: 0 = left, 1 = right; coordinates in ped model space relative to SKEL_ROOT). */
void setHandIk(int32_t slot, int32_t side, bool enabled, float x, float y, float z, float weight);
void clearHandIk(int32_t slot);
bool getSlotHandModelPos(int32_t slot, int32_t side, float &x, float &y, float &z);

/* Seamlessly switches an active slot's clip (e.g. stand <-> _move) while keeping its beat phase. */
bool switchSlotClip(int32_t slot, int32_t clipSlot, float blendIn);

/* Updates a slot's live skeleton pointer if the game rebuilt it (e.g. outfit change). */
void refreshSlotState(int32_t slot, uintptr_t pedObject, uintptr_t state);
[[nodiscard]] bool isSlotActive(int32_t slot);
[[nodiscard]] uintptr_t slotPed(int32_t slot);
[[nodiscard]] int32_t activeNpcCount();
[[nodiscard]] uint32_t debugHits();
[[nodiscard]] uint32_t debugPrepFail();
[[nodiscard]] const char *debugNote();

/* Seconds on the pose engine's monotonic clock (pauses cleanly when the game is paused). */
double now();
/* Must be called once per frame on the script thread. */
void tick();

} // namespace emotePose
