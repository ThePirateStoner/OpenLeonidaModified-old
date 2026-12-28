#include "self/fun_menu.hpp"

#include "misc/radio.hpp"
#include "ol/angle.hpp"
#include "ol/gfx.hpp"
#include "self/emote_pose.hpp"
#include "self/vi_emotes_catalog.hpp"
#include "self/vi_emotes_group_data.hpp"

using namespace ol;

namespace {

/* --- Constants & settings -------------------------------------------------------------------- */

constexpr int32_t kSlicesPerPage = 8;
constexpr int32_t kTotalPages = (viEmoteCount + kSlicesPerPage - 1) / kSlicesPerPage;
constexpr int32_t kNone = -1;
constexpr int32_t kMaxGroupPartners = 50;
constexpr int32_t kTrailCap = 512;
constexpr float kTrailStep = 0.08F;   /* metres between trail samples (VI-Emotes TRAIL_STEP) */
constexpr float kQueueSpacing = 1.07F; /* 1.1 * 0.97 metres per follower (VI-Emotes QUEUE_K) */

/* Scaleform embedded font numbers matching base/core/src/html.cpp. */
constexpr int32_t kFontNums[] = {30, 12, 13, 15, 14, 21, 22, 19, 26};

constexpr IntRange kVolumeRange = {.min = 25, .max = 200, .step = 5};
constexpr IntRange kRadiusRange = {.min = 10, .max = 150, .step = 5};
constexpr IntRange kMaxNpcRange = {.min = 1, .max = 63, .step = 2, .initial = 48};

bool partyMode;
bool congaMode;
bool hideWeapon = true;
bool musicOn = true;
int32_t musicVolume = 100;
bool lockRotation = true;
bool cancelOnMove = true;
bool wheelInVehicles;
bool quickTapEmote;
bool keepNpcsDancing = true;
int32_t syncRadius = 40;
int32_t syncMax = 48;

/* --- Runtime state --------------------------------------------------------------------------- */

bool wheelOpen;
int32_t wheelPage;
int32_t wheelSlice = kNone;
int32_t stickGraceFrames;
uint32_t withheldButtons;
uint32_t wheelOpenedFrame;
bool wheelAimed;

int32_t activeEmote = kNone; /* index in viEmotes[] */
int32_t lastEmote = kNone;
bool isWalkClipActive;
double emoteStartTime;
float lockedHeading;
bool hasLockedHeading;
uint32_t lastPartyScanFrame;
int32_t lastPartyClipSlot = kNone;
double lastPartyStartTime = -1.0;
uint32_t musicStartFrame;
bool showedCarAudioTip;
bool musicTipPending;
bool weaponHiddenApplied;

char activeClipName[64];
char walkClipName[64];
int32_t activeClipSlot = kNone;

/* Pending loader request (single in-flight clip mailbox). */
enum class PendingKind : uint8_t { None, PlayerMain, PlayerWalk, PlayerSolo, GroupRole };
PendingKind pendingKind = PendingKind::None;
int32_t pendingEmote = kNone;
int32_t pendingRoleIdx = kNone;
char loadingClipName[64];

/* --- Group / Squad & Conga Line state -------------------------------------------------------- */

struct GroupPartner {
    Entity entity;
    uintptr_t obj = 0;
    int32_t slot = kNone;      /* emotePose slot (1..63), or -1 */
    int32_t roleIdx = kNone;   /* index in activeGroup->roles or conga rank */
    int32_t clipSlot = kNone;  /* clip slot loaded for this role, or -1 */
    double startTime = -1.0;
    bool frozen = false;
    bool eventsBlocked = false;
    bool hasPlaced = false;
    float lastX = 0.0F;
    float lastY = 0.0F;
    float lastZ = 0.0F;
    float lastYaw = 0.0F;
};

struct TrailPoint {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    float fx = 0.0F;
    float fy = 1.0F;
};

const ViGroupEmote *activeGroup;
bool groupWaiting; /* true while playing soloClip waiting for first partner */
bool congaActive;
GroupPartner gPartners[kMaxGroupPartners] = {};
int32_t gPartnerCount;
uint32_t lastGroupScanFrame;
int32_t gRoleClipSlots[kMaxGroupPartners] = {}; /* cached per-role clipSlot for current activeGroup */

TrailPoint gTrail[kTrailCap] = {};
int32_t gTrailHead;  /* newest entry index */
int32_t gTrailCount;

/* --- Math & input helpers -------------------------------------------------------------------- */

float mSqrtF(float x) {
    return x > 0.0F ? __builtin_sqrtf(x) : 0.0F;
}

float mAbsF(float x) {
    return __builtin_fabsf(x);
}

constexpr uint32_t triggerCombo() {
    return buttons::r3 | buttons::padDown;
}

constexpr uint32_t triggerReleaseBtn() {
    return buttons::padDown;
}

bool isComboCompleted(const Input &in, uint32_t combo) {
    return combo != 0 && (in.held & combo) == combo && in.isPressed(combo);
}

bool isStickTilted(const Stick &s, int32_t minDist) {
    return (s.x * s.x) + (s.y * s.y) >= minDist * minDist;
}

int32_t sliceCountOnPage(int32_t page) {
    const int32_t start = page * kSlicesPerPage;
    if (start >= viEmoteCount) {
        return 0;
    }
    return clamp(viEmoteCount - start, 0, kSlicesPerPage);
}

int32_t emoteIndexAt(int32_t page, int32_t slice) {
    const int32_t idx = (page * kSlicesPerPage) + slice;
    return idx >= 0 && idx < viEmoteCount ? idx : kNone;
}

int32_t aimSlice(const Stick &s, int32_t size) {
    if (size <= 0) {
        return kNone;
    }
    const float share = fullTurn / static_cast<float>(size);
    const float clockwise = -headingOf(static_cast<float>(s.x), -static_cast<float>(s.y));
    return static_cast<int32_t>(withinTurn(clockwise + (share * 0.5F)) / share) % size;
}

int32_t fontNum(int32_t idx) {
    return kFontNums[clamp(idx, 0, static_cast<int32_t>(count(kFontNums)) - 1)];
}

void writeEscapedHtml(TextWriter &out, const char *text) {
    for (; text && *text != '\0'; ++text) {
        switch (*text) {
        case '&':
            out.append("&amp;");
            break;
        case '<':
            out.append("&lt;");
            break;
        case '>':
            out.append("&gt;");
            break;
        default:
            out.append(*text);
            break;
        }
    }
}

void normHoriz(float &fx, float &fy) {
    const float l = mSqrtF(fx * fx + fy * fy);
    if (l > 1e-4F) {
        fx /= l;
        fy /= l;
    } else {
        fx = 0.0F;
        fy = 1.0F;
    }
}

void placeEntityAt(const Entity &ent, const Vec3 &pos, float headingRad) {
    if (areKnown(needs<natives::entitySetPosition>)) {
        natives::entitySetPosition.call(ent, pos, headingRad, 0, 0, 0, 0);
    }
}

void freezeEntity(const Entity &ent, bool on) {
    if (areKnown(needs<natives::entityFreeze>)) {
        natives::entityFreeze.call(ent, on);
    }
}

void stopNpcTasks(const Entity &ent) {
    if (areKnown(needs<natives::pedStopTasks>)) {
        natives::pedStopTasks.call(ent, 0, 0, 1, 1, 0);
    }
}

void setNpcIgnoreEvents(const Entity &ent, bool on) {
    if (areKnown(needs<menu::natives::pedIgnoreEvents>)) {
        menu::natives::pedIgnoreEvents.call(ent, on);
    }
}

void lockGroupNpc(GroupPartner &p, bool freezeNow) {
    if (!p.entity) {
        return;
    }
    if (!p.eventsBlocked) {
        setNpcIgnoreEvents(p.entity, true);
        p.eventsBlocked = true;
    }
    stopNpcTasks(p.entity);
    if (freezeNow && !p.frozen) {
        freezeEntity(p.entity, true);
        p.frozen = true;
    }
}

void unlockGroupNpc(GroupPartner &p) {
    if (!p.entity) {
        p.frozen = false;
        p.eventsBlocked = false;
        return;
    }
    if (p.frozen) {
        freezeEntity(p.entity, false);
        p.frozen = false;
    }
    if (p.eventsBlocked) {
        setNpcIgnoreEvents(p.entity, false);
        p.eventsBlocked = false;
    }
    stopNpcTasks(p.entity);
}

void repositionGroupNpc(GroupPartner &p, const Vec3 &pos, float headingRad) {
    if (!p.entity) {
        return;
    }
    if (p.frozen) {
        freezeEntity(p.entity, false);
    }
    placeEntityAt(p.entity, pos, headingRad);
    freezeEntity(p.entity, true);
    p.frozen = true;
    p.lastX = pos.x;
    p.lastY = pos.y;
    p.lastZ = pos.z;
    p.lastYaw = headingRad;
    p.hasPlaced = true;
}

void applyWeaponVisibility(bool hide) {
    if (!areKnown(needs<menu::natives::pedWeaponVisible>)) {
        return;
    }
    const Player player = Player::current();
    if (!player) {
        return;
    }
    if (hide != weaponHiddenApplied) {
        menu::natives::pedWeaponVisible.call(player, !hide, 0, 0, 0);
        weaponHiddenApplied = hide;
    }
}

/* --- Audio ----------------------------------------------------------------------------------- */

void writeEmoteAudioPaths(const ViEmoteInfo &e, char (&introOut)[80], char (&loopOut)[80]) {
    introOut[0] = '\0';
    loopOut[0] = '\0';
    if ((e.flags & viEmoteFlag::introWav) != 0) {
        TextWriter(introOut).append("rdr/", e.id, "/intro.wav");
    }
    if ((e.flags & viEmoteFlag::loopWav) != 0) {
        TextWriter(loopOut).append("rdr/", e.id, "/loop.wav");
    }
}

constexpr StationId kEmoteStation = 0x3844b720; /* hidden radio/headphones station, same as My Music */
bool emoteStationActive;
StationId previousStation;
Entity lastWokenCar = {};
int32_t radioWakeAttempts;
uint32_t lastRadioWakeFrame;

void wakeNearbyCarRadio(const Player & /*player*/) {
    setOnTheWheel(kEmoteStation, true);
    if (areKnown(needs<menu::natives::headphonesRequest>)) {
        using Power = RadioRequest::Power;
        askHeadphones({.station = kEmoteStation, .power = Power::On, .sound = Power::On});
    }
}

void stopEmoteMusic() {
    emotes::stopAudio();
    emotes::replaceStation(0);
    if (lastWokenCar && areKnown(needs<menu::natives::radioRequestFor>)) {
        const Player player = Player::current();
        if (!player.vehicle() || player.vehicle() != lastWokenCar) {
            using Power = RadioRequest::Power;
            RadioRequest off = {.power = Power::Off, .sound = Power::Off};
            menu::natives::radioRequestFor.call(lastWokenCar, &off);
        }
        lastWokenCar = {};
    }
    if (emoteStationActive) {
        emoteStationActive = false;
        if (stationNow() == kEmoteStation) {
            using Power = RadioRequest::Power;
            askRadio(previousStation != 0 ? RadioRequest{.station = previousStation}
                                          : RadioRequest{.power = Power::Off, .sound = Power::Off});
        }
    }
}

/* --- One-shot car-hop radio init state ------------------------------------------------------ */

enum class CarHopPhase : uint8_t { Idle, Spawning, Seating, Restoring };
CarHopPhase carHopPhase = CarHopPhase::Idle;
uint32_t carHopStartFrame;
uint32_t carHopLastReqFrame;
float carHopX;
float carHopY;
float carHopZ;
float carHopYaw;
bool carHopTuned;
bool radioInitialized;
Entity carHopVeh = {};

void startCarHopInit();

void startEmoteMusic(const ViEmoteInfo &e) {
    if (!musicOn) {
        stopEmoteMusic();
        return;
    }
    char introPath[80];
    char loopPath[80];
    writeEmoteAudioPaths(e, introPath, loopPath);
    if (introPath[0] == '\0' && loopPath[0] == '\0') {
        stopEmoteMusic();
        return;
    }
    const Player player = Player::current();
    if (player.vehicle() || emotes::audioFramesRead() > 0) {
        radioInitialized = true;
    }
    if (!radioInitialized && !player.vehicle()) {
        if (carHopPhase == CarHopPhase::Idle) {
            startCarHopInit();
        }
        return; /* wait silently for the temporary spawned car to wake the radio */
    }
    const uint16_t number = soundNumberOf(kEmoteStation);
    if (number == 0 || !setOnTheWheel(kEmoteStation, true)) {
        return;
    }
    if (!emoteStationActive) {
        const StationId cur = stationNow();
        previousStation = cur != kEmoteStation ? cur : 0;
    }
    radioWakeAttempts = 0;
    lastRadioWakeFrame = frameNumber();
    if (!player.vehicle()) {
        wakeNearbyCarRadio(player);
    }
    if (tuneRadio(kEmoteStation)) {
        emoteStationActive = true;
        emotes::replaceStation(number);
        emotes::setAudioVolume(static_cast<float>(musicVolume) * 0.01F);
        emotes::playAudio(introPath, loopPath, (e.flags & viEmoteFlag::loops) != 0);
        musicStartFrame = frameNumber();
        musicTipPending = !showedCarAudioTip && !player.vehicle();
    }
}

/* --- One-shot car-hop radio init (spawns a temporary invisible car, wakes radio, despawns) --- */

void onCarHopVehicleReady(const Vehicle &veh, VehicleResult result) {
    const Player player = Player::current();
    if (result != VehicleResult::Made || !veh || !player || !player.isAlive() || carHopPhase != CarHopPhase::Spawning) {
        if (veh) {
            veh.remove();
        }
        carHopVeh = {};
        carHopPhase = CarHopPhase::Idle;
        return;
    }
    carHopVeh = veh;
    if (areKnown(needs<natives::entityVisible>)) {
        veh.setVisible(false);
    }
    if (areKnown(needs<menu::natives::vehicleLock>)) {
        menu::natives::vehicleLock.call(veh, 1);
    }
    if (areKnown(needs<Vehicle::engineNeeds>)) {
        veh.startEngine();
    }
    setOnTheWheel(kEmoteStation, true);
    player.enter(veh, seats::driver);
    carHopTuned = false;
    carHopStartFrame = frameNumber();
    carHopLastReqFrame = 0;
    carHopPhase = CarHopPhase::Seating;
}

void startCarHopInit() {
    const Player player = Player::current();
    if (!player || !isInPlay()) {
        return;
    }
    if (player.vehicle()) {
        radioInitialized = true;
        return;
    }
    if (!areKnown(needs<vehicleNeeds, Person::enterNeeds, Entity::removeNeeds, natives::entitySetPosition>)) {
        return;
    }
    const Vec3 pp = player.position();
    carHopX = pp.x;
    carHopY = pp.y;
    carHopZ = pp.z;
    carHopYaw = headingOf(player.forward().x, player.forward().y);
    carHopTuned = false;
    carHopStartFrame = frameNumber();
    carHopLastReqFrame = 0;
    carHopVeh = {};
    const VehicleRequest req = {
        .model = VehicleModel::Primo,
        .position = {.x = pp.x, .y = pp.y, .z = pp.z},
        .forward = player.forward().horizontal(),
    };
    if (requestVehicle(req, onCarHopVehicleReady)) {
        carHopPhase = CarHopPhase::Spawning;
    }
}

void updateCarHop() {
    if (carHopPhase == CarHopPhase::Idle) {
        return;
    }
    const Player player = Player::current();
    if (!player || !player.isAlive()) {
        if (carHopVeh) {
            carHopVeh.remove();
            carHopVeh = {};
        }
        carHopPhase = CarHopPhase::Idle;
        return;
    }
    const uint32_t elapsed = frameNumber() - carHopStartFrame;
    if (carHopPhase == CarHopPhase::Spawning) {
        if (elapsed >= 120) {
            carHopPhase = CarHopPhase::Idle;
        }
        return;
    }
    if (carHopPhase == CarHopPhase::Seating) {
        if (player.vehicle()) {
            if (!carHopTuned || frameNumber() - carHopLastReqFrame >= 6) {
                carHopTuned = true;
                carHopLastReqFrame = frameNumber();
                if (areKnown(needs<Vehicle::engineNeeds>)) {
                    player.vehicle().startEngine();
                }
                using Power = RadioRequest::Power;
                askRadio({.station = kEmoteStation, .power = Power::On, .sound = Power::On});
            }
            if (stationNow() == kEmoteStation || elapsed >= 60) {
                carHopPhase = CarHopPhase::Restoring;
            }
        } else if (elapsed >= 60) {
            carHopPhase = CarHopPhase::Restoring;
        }
    }
    if (carHopPhase == CarHopPhase::Restoring) {
        if (areKnown(needs<natives::pedStopTasks>)) {
            natives::pedStopTasks.call(player, 0, 0, 1, 1, 0);
        }
        placeEntityAt(player, {.x = carHopX, .y = carHopY, .z = carHopZ}, carHopYaw);
        if (carHopVeh) {
            carHopVeh.remove();
            carHopVeh = {};
        }
        carHopPhase = CarHopPhase::Idle;
        if (carHopTuned) {
            radioInitialized = true;
            if (activeEmote >= 0 && activeEmote < viEmoteCount) {
                startEmoteMusic(viEmotes[activeEmote]);
            }
        }
    }
}

/* --- Cleanup helpers ------------------------------------------------------------------------- */

void releaseGroupPartners() {
    const double t = emotePose::now();
    emotePose::clearHandIk(0);
    for (int32_t i = 0; i < gPartnerCount; ++i) {
        GroupPartner &p = gPartners[i];
        if (p.slot >= 1) {
            emotePose::clearHandIk(p.slot);
            emotePose::stopSlot(p.slot, t);
            p.slot = kNone;
        }
        unlockGroupNpc(p);
    }
    gPartnerCount = 0;
    gTrailCount = 0;
    gTrailHead = 0;
    activeGroup = nullptr;
    groupWaiting = false;
    congaActive = false;
    for (int32_t i = 0; i < kMaxGroupPartners; ++i) {
        gRoleClipSlots[i] = kNone;
    }
}

void releasePartySlot(int32_t slot, double nowTime);

void releaseAllNpcs() {
    releaseGroupPartners();
    lastPartyClipSlot = kNone;
    lastPartyStartTime = -1.0;
    const double t = emotePose::now();
    for (int32_t i = 1; i < emotePose::maxSlots; ++i) {
        releasePartySlot(i, t);
    }
}

void stopAll(bool clearParty) {
    const double t = emotePose::now();
    emotePose::clearHandIk(0);
    emotePose::stopSlot(0, t);
    applyWeaponVisibility(false);
    if (clearParty) {
        releaseAllNpcs();
    } else {
        releaseGroupPartners();
    }
    stopEmoteMusic();
    musicTipPending = false;
    activeEmote = kNone;
    pendingKind = PendingKind::None;
    pendingEmote = kNone;
    pendingRoleIdx = kNone;
    isWalkClipActive = false;
    loadingClipName[0] = '\0';
    activeClipName[0] = '\0';
    walkClipName[0] = '\0';
    activeClipSlot = kNone;
    hasLockedHeading = false;
    if (clearParty) {
        showHelp("Emote stopped.");
    }
}

/* --- Clip activation & request queue --------------------------------------------------------- */

void queueClipRequest(PendingKind kind, int32_t emoteIdx, int32_t roleIdx, const char *name) {
    if (pendingKind != PendingKind::None || !name || name[0] == '\0') {
        return;
    }
    if (emotes::requestClip(name)) {
        TextWriter(loadingClipName).append(name);
        pendingKind = kind;
        pendingEmote = emoteIdx;
        pendingRoleIdx = roleIdx;
    }
}

void seedTrailBehindPlayer(const Player &player) {
    const Vec3 pPos = player.position();
    float fx = player.forward().x;
    float fy = player.forward().y;
    normHoriz(fx, fy);
    gTrailCount = 0;
    gTrailHead = 0;
    /* Seed 100 samples backwards (8 m) so initial followers fan cleanly behind immediately. */
    for (int32_t i = 0; i < 100; ++i) {
        const float d = static_cast<float>(i) * kTrailStep;
        gTrail[i] = {
            .x = pPos.x - fx * d,
            .y = pPos.y - fy * d,
            .z = pPos.z,
            .fx = fx,
            .fy = fy,
        };
    }
    gTrailHead = 0;
    gTrailCount = 100;
}

void activateClipForPlayer(int32_t emoteIdx, int32_t clipSlot, const char *clipName, bool keepPhase, bool isSoloWait) {
    const Player player = Player::current();
    const uintptr_t pedObj = player.object();
    const uintptr_t skel = emotePose::skeletonOf(pedObj);
    if (!pedObj || !skel) {
        showHelp("Could not read player skeleton.");
        return;
    }
    const double t = emotePose::now();
    if (!keepPhase) {
        emoteStartTime = t;
        emotePose::startSlot(0, pedObj, skel, clipSlot, t, emoteStartTime, 0.25F, false);
    } else if (!emotePose::switchSlotClip(0, clipSlot, 0.18F)) {
        emotePose::startSlot(0, pedObj, skel, clipSlot, t, emoteStartTime, 0.18F, false);
    }
    activeEmote = emoteIdx;
    lastEmote = emoteIdx;
    activeClipSlot = clipSlot;
    isWalkClipActive = !isSoloWait && sameText(clipName, walkClipName) && walkClipName[0] != '\0';
    TextWriter(activeClipName).append(clipName);
    if (hideWeapon) {
        applyWeaponVisibility(true);
    }
    if (!keepPhase) {
        if (!isSoloWait) {
            startEmoteMusic(viEmotes[emoteIdx]);
        }
        lockedHeading = headingOf(player.forward().x, player.forward().y);
        hasLockedHeading = true;
        lastPartyScanFrame = 0;
        lastGroupScanFrame = 0;
    }
    if (congaActive && !keepPhase && gTrailCount == 0) {
        seedTrailBehindPlayer(player);
    }
}

void requestPlayEmote(int32_t emoteIdx, bool walkVariant) {
    if (emoteIdx < 0 || emoteIdx >= viEmoteCount) {
        return;
    }
    if (!emotePose::isSupported()) {
        showHelp("VI-Emotes pose hooks are not mapped for this game version.");
        return;
    }
    if (emotes::assetsState() != emotes::AssetsState::Ready) {
        showHelp(emotes::assetsState() == emotes::AssetsState::Missing
                     ? "VI-Emotes not set up. Copy assets to /data/openleonida/vi_emotes/ first."
                     : "Checking /data/openleonida/vi_emotes/... try again in a moment.");
        return;
    }
    emotePose::installHooks();
    if (!emotePose::hooksReady()) {
        showHelp("Installing pose hooks... try again in a moment.");
        return;
    }
    const ViEmoteInfo &e = viEmotes[emoteIdx];
    const bool freshStart = !walkVariant && activeEmote != emoteIdx;
    const ViGroupEmote *grp = findViGroupEmote(e.id);
    if (freshStart) {
        if (congaMode) {
            /* Keep the existing Conga Line standing right where it is when switching emotes! */
            if (!congaActive || activeGroup != nullptr) {
                releaseGroupPartners();
                activeGroup = nullptr;
                groupWaiting = false;
                congaActive = true;
            }
        } else {
            releaseGroupPartners();
            if (grp != nullptr) {
                activeGroup = grp;
                const bool isTrailGroup = grp->roleCount > 0 && grp->roles[0].trail != 0U;
                if (isTrailGroup) {
                    congaActive = true;
                    groupWaiting = false;
                } else {
                    groupWaiting = grp->soloClip != nullptr;
                    congaActive = false;
                }
                for (int32_t i = 0; i < kMaxGroupPartners; ++i) {
                    gRoleClipSlots[i] = kNone;
                }
                if (groupWaiting && grp->soloClip != nullptr) {
                    walkClipName[0] = '\0';
                    const int32_t cachedSolo = emotePose::findClip(grp->soloClip);
                    if (cachedSolo >= 0) {
                        activateClipForPlayer(emoteIdx, cachedSolo, grp->soloClip, false, true);
                    } else {
                        queueClipRequest(PendingKind::PlayerSolo, emoteIdx, kNone, grp->soloClip);
                    }
                    showHelp("Waiting for a nearby NPC to join...");
                    return;
                }
            } else {
                congaActive = false;
            }
        }
    }

    char name[64];
    TextWriter w(name);
    w.append(e.id);
    if (walkVariant) {
        w.append("_move");
        TextWriter(walkClipName).append(name);
    } else if ((e.flags & viEmoteFlag::walk) != 0) {
        TextWriter(walkClipName).append(e.id, "_move");
    } else {
        walkClipName[0] = '\0';
    }

    const int32_t cached = emotePose::findClip(name);
    if (cached >= 0) {
        activateClipForPlayer(emoteIdx, cached, name, !freshStart && activeEmote == emoteIdx, false);
        return;
    }
    queueClipRequest(walkVariant ? PendingKind::PlayerWalk : PendingKind::PlayerMain, emoteIdx, kNone, name);
}

void playEmote(int32_t emoteIdx) {
    requestPlayEmote(emoteIdx, false);
}

/* --- Group / Squad recruitment, placement & 3D Hand Contact IK ------------------------------- */

struct GroupScanCtx {
    float px;
    float py;
    float pz;
    uintptr_t objs[kMaxGroupPartners];
    float distSq[kMaxGroupPartners];
    int32_t count;
    int32_t cap;
};

GroupScanCtx gGroupScan = {};

bool isAlreadyPartner(uintptr_t obj) {
    for (int32_t i = 0; i < gPartnerCount; ++i) {
        if (gPartners[i].obj == obj) {
            return true;
        }
    }
    return false;
}

void visitGroupCandidate(uintptr_t npcObj) {
    if (!npcObj || isAlreadyPartner(npcObj) || gGroupScan.cap <= 0) {
        return;
    }
    const Vec3 pos = objectPosition(npcObj);
    const float dx = pos.x - gGroupScan.px;
    const float dy = pos.y - gGroupScan.py;
    const float dz = pos.z - gGroupScan.pz;
    const float d2 = dx * dx + dy * dy + dz * dz;
    if (gGroupScan.count < gGroupScan.cap) {
        int32_t ins = gGroupScan.count++;
        while (ins > 0 && d2 < gGroupScan.distSq[ins - 1]) {
            gGroupScan.objs[ins] = gGroupScan.objs[ins - 1];
            gGroupScan.distSq[ins] = gGroupScan.distSq[ins - 1];
            --ins;
        }
        gGroupScan.objs[ins] = npcObj;
        gGroupScan.distSq[ins] = d2;
    } else if (d2 < gGroupScan.distSq[gGroupScan.count - 1]) {
        int32_t ins = gGroupScan.count - 1;
        while (ins > 0 && d2 < gGroupScan.distSq[ins - 1]) {
            gGroupScan.objs[ins] = gGroupScan.objs[ins - 1];
            gGroupScan.distSq[ins] = gGroupScan.distSq[ins - 1];
            --ins;
        }
        gGroupScan.objs[ins] = npcObj;
        gGroupScan.distSq[ins] = d2;
    }
}

int32_t findFreeNpcSlot() {
    for (int32_t i = 1; i < emotePose::maxSlots; ++i) {
        if (!emotePose::isSlotActive(i)) {
            return i;
        }
    }
    return kNone;
}

void placeGroupRole(const Player &player, GroupPartner &p, const ViGroupRole &role, bool force) {
    if (!p.entity) {
        return;
    }
    const Vec3 pPos = player.position();
    float fx = player.forward().x;
    float fy = player.forward().y;
    normHoriz(fx, fy);
    const float rx = fy;
    const float ry = -fx;
    const Vec3 wantPos = {
        .x = pPos.x + rx * role.x + fx * role.y,
        .y = pPos.y + ry * role.x + fy * role.y,
        .z = pPos.z,
    };
    const float ryaw = role.yaw * degree;
    const float pFx = fx * cos(ryaw) - fy * sin(ryaw);
    const float pFy = fx * sin(ryaw) + fy * cos(ryaw);
    const float wantHeading = headingOf(pFx, pFy);

    if (!force && p.hasPlaced) {
        const float dx = wantPos.x - p.lastX;
        const float dy = wantPos.y - p.lastY;
        const float dz = wantPos.z - p.lastZ;
        if ((dx * dx + dy * dy + dz * dz) < 0.0025F && mAbsF(wantHeading - p.lastYaw) < 0.03F) {
            return;
        }
    }
    lockGroupNpc(p, false);
    repositionGroupNpc(p, wantPos, wantHeading);
}

void beginGroupPerformance(const Player &player) {
    if (!activeGroup || activeEmote < 0) {
        return;
    }
    const double t = emotePose::now();
    const ViEmoteInfo &e = viEmotes[activeEmote];
    if (groupWaiting) {
        /* Switch player from soloClip to the real synchronized group clip & restart music! */
        const int32_t mainSlot = emotePose::findClip(e.id);
        if (mainSlot < 0) {
            if (pendingKind == PendingKind::None) {
                queueClipRequest(PendingKind::PlayerMain, activeEmote, kNone, e.id);
            }
            return;
        }
        groupWaiting = false;
        emoteStartTime = t;
        const uintptr_t pedObj = player.object();
        const uintptr_t skel = emotePose::skeletonOf(pedObj);
        if (pedObj && skel) {
            emotePose::startSlot(0, pedObj, skel, mainSlot, t, emoteStartTime, 0.20F, false);
        }
        activeClipSlot = mainSlot;
        TextWriter(activeClipName).append(e.id);
        startEmoteMusic(e);
        lockedHeading = headingOf(player.forward().x, player.forward().y);
        hasLockedHeading = true;
    }
    for (int32_t i = 0; i < gPartnerCount; ++i) {
        GroupPartner &p = gPartners[i];
        if (p.roleIdx < 0 || p.roleIdx >= activeGroup->roleCount) {
            continue;
        }
        const ViGroupRole &role = activeGroup->roles[p.roleIdx];
        const int32_t clipSlot = gRoleClipSlots[p.roleIdx];
        if (clipSlot < 0) {
            continue;
        }
        const uintptr_t skel = emotePose::skeletonOf(p.obj);
        if (!skel) {
            continue;
        }
        if (p.slot < 0) {
            p.slot = findFreeNpcSlot();
        }
        if (p.slot >= 1 && p.clipSlot != clipSlot) {
            lockGroupNpc(p, false);
            placeGroupRole(player, p, role, true);
            emotePose::startSlot(p.slot, p.obj, skel, clipSlot, t, emoteStartTime, 0.22F, true);
            p.clipSlot = clipSlot;
        }
    }
}

void updateTouchIk(const Player &player) {
    if (!activeGroup || groupWaiting) {
        emotePose::clearHandIk(0);
        return;
    }
    const double elapsed = emotePose::now() - emoteStartTime;
    const Vec3 aPos = player.position();
    float aFx = player.forward().x;
    float aFy = player.forward().y;
    normHoriz(aFx, aFy);
    const float aRx = aFy;
    const float aRy = -aFx;

    bool playerIkSet = false;
    for (int32_t i = 0; i < gPartnerCount; ++i) {
        GroupPartner &p = gPartners[i];
        if (p.slot < 1 || p.roleIdx < 0 || p.roleIdx >= activeGroup->roleCount || !p.entity) {
            continue;
        }
        const ViGroupRole &role = activeGroup->roles[p.roleIdx];
        if (role.touchSideA < 0 || role.t1 <= role.t0) {
            emotePose::clearHandIk(p.slot);
            continue;
        }
        const float startW = role.t0 - role.lead;
        const float endW = role.t1 + role.tail;
        const float t = static_cast<float>(elapsed);
        if (t < startW || t > endW) {
            emotePose::clearHandIk(p.slot);
            continue;
        }
        float w = 1.0F;
        if (t < role.t0 && role.lead > 0.001F) {
            const float u = clamp((t - startW) / role.lead, 0.0F, 1.0F);
            w = u * u * (3.0F - 2.0F * u);
        } else if (t > role.t1 && role.tail > 0.001F) {
            const float u = clamp((endW - t) / role.tail, 0.0F, 1.0F);
            w = u * u * (3.0F - 2.0F * u);
        }
        float ax = 0.0F, ay = 0.0F, az = 0.0F;
        if (!emotePose::getSlotHandModelPos(0, role.touchSideA, ax, ay, az)) {
            continue;
        }
        const Vec3 aHandW = {
            .x = aPos.x + aRx * ax + aFx * ay,
            .y = aPos.y + aRy * ax + aFy * ay,
            .z = aPos.z + az,
        };
        const Vec3 bPos = p.entity.position();
        float bFx = p.entity.forward().x;
        float bFy = p.entity.forward().y;
        normHoriz(bFx, bFy);
        const float bRx = bFy;
        const float bRy = -bFx;

        Vec3 targetW = {};
        if (role.touchSideB >= 0) {
            float bx = 0.0F, by = 0.0F, bz = 0.0F;
            if (!emotePose::getSlotHandModelPos(p.slot, role.touchSideB, bx, by, bz)) {
                continue;
            }
            const Vec3 bHandW = {
                .x = bPos.x + bRx * bx + bFx * by,
                .y = bPos.y + bRy * bx + bFy * by,
                .z = bPos.z + bz,
            };
            targetW = (aHandW + bHandW) * 0.5F;
            const Vec3 db = targetW - bPos;
            const float bLx = db.x * bRx + db.y * bRy;
            const float bLy = db.x * bFx + db.y * bFy;
            emotePose::setHandIk(p.slot, role.touchSideB, true, bLx, bLy, db.z, w);
        } else {
            /* Hand-to-body contact (bearhug / boop): target partner upper torso / head height. */
            targetW = {.x = bPos.x, .y = bPos.y, .z = aHandW.z};
            targetW = (aHandW * 0.25F) + (targetW * 0.75F);
        }
        const Vec3 da = targetW - aPos;
        const float aLx = da.x * aRx + da.y * aRy;
        const float aLy = da.x * aFx + da.y * aFy;
        emotePose::setHandIk(0, role.touchSideA, true, aLx, aLy, da.z, w);
        playerIkSet = true;
    }
    if (!playerIkSet) {
        emotePose::clearHandIk(0);
    }
}

void updateGroupMode(const Player &player) {
    if (!activeGroup || congaActive || !areKnown(needs<nearbyNeeds>)) {
        return;
    }
    /* Ensure role clips are loaded one by one into the 6-slot pose cache. */
    const int32_t maxRoles = clamp(activeGroup->roleCount, 0, kMaxGroupPartners);
    if (pendingKind == PendingKind::None) {
        for (int32_t r = 0; r < maxRoles; ++r) {
            if (gRoleClipSlots[r] >= 0) {
                continue;
            }
            const ViGroupRole &role = activeGroup->roles[r];
            const int32_t cached = emotePose::findClip(role.clip);
            if (cached >= 0) {
                gRoleClipSlots[r] = cached;
            } else {
                queueClipRequest(PendingKind::GroupRole, activeEmote, r, role.clip);
                break;
            }
        }
    }

    /* Recruit missing partners near the player. */
    constexpr uint32_t kScanInterval = 18;
    if (gPartnerCount < maxRoles && frameNumber() - lastGroupScanFrame >= kScanInterval) {
        lastGroupScanFrame = frameNumber();
        const Vec3 pp = player.position();
        gGroupScan = {
            .px = pp.x,
            .py = pp.y,
            .pz = pp.z,
            .count = 0,
            .cap = maxRoles - gPartnerCount,
        };
        const float radius = groupWaiting ? 6.0F : static_cast<float>(syncRadius);
        eachObjectNear(EntityKind::Person, radius, visitGroupCandidate);
        for (int32_t i = 0; i < gGroupScan.count && gPartnerCount < maxRoles; ++i) {
            const uintptr_t obj = gGroupScan.objs[i];
            const Entity ent = Entity::of(obj);
            const Person person = ent.asPerson();
            if (!person || !person.isAlive() || person.isAnimal() || person.vehicle()) {
                continue;
            }
            GroupPartner &p = gPartners[gPartnerCount++];
            p = {
                .entity = ent,
                .obj = obj,
                .slot = kNone,
                .roleIdx = gPartnerCount - 1,
                .clipSlot = kNone,
                .frozen = false,
                .eventsBlocked = false,
                .hasPlaced = false,
            };
            lockGroupNpc(p, true);
        }
    }

    /* Start performance once partner(s) and their clips are ready. */
    if (gPartnerCount > 0 && gRoleClipSlots[0] >= 0) {
        beginGroupPerformance(player);
    }

    /* Keep partners anchored in formation, task-locked, and refresh skeletons. */
    const bool reLockTick = (frameNumber() % 15U) == 0U;
    for (int32_t i = 0; i < gPartnerCount; ++i) {
        GroupPartner &p = gPartners[i];
        if (!p.entity || p.roleIdx < 0 || p.roleIdx >= maxRoles) {
            continue;
        }
        if (reLockTick) {
            setNpcIgnoreEvents(p.entity, true);
            freezeEntity(p.entity, true);
            p.eventsBlocked = true;
            p.frozen = true;
        }
        if (p.slot >= 1) {
            const uintptr_t skel = emotePose::skeletonOf(p.obj);
            if (skel) {
                emotePose::refreshSlotState(p.slot, p.obj, skel);
            }
            if (!groupWaiting) {
                bool drifted = false;
                if (p.hasPlaced) {
                    const Vec3 curPos = p.entity.position();
                    const float dx = curPos.x - p.lastX;
                    const float dy = curPos.y - p.lastY;
                    drifted = (dx * dx + dy * dy) > 0.0025F; /* > 5 cm */
                }
                if (drifted) {
                    lockGroupNpc(p, false);
                }
                placeGroupRole(player, p, activeGroup->roles[p.roleIdx], drifted);
            }
        }
    }
    updateTouchIk(player);
}

/* --- Conga Line path-following (up to 50 NPCs!) ---------------------------------------------- */

void updateTrail(const Player &player) {
    const Vec3 pPos = player.position();
    float fx = player.forward().x;
    float fy = player.forward().y;
    normHoriz(fx, fy);
    if (gTrailCount == 0) {
        seedTrailBehindPlayer(player);
        return;
    }
    const TrailPoint &head = gTrail[gTrailHead];
    const float dx = pPos.x - head.x;
    const float dy = pPos.y - head.y;
    const float d2 = dx * dx + dy * dy;
    if (d2 >= kTrailStep * kTrailStep) {
        gTrailHead = (gTrailHead + 1) % kTrailCap;
        gTrail[gTrailHead] = {.x = pPos.x, .y = pPos.y, .z = pPos.z, .fx = fx, .fy = fy};
        if (gTrailCount < kTrailCap) {
            ++gTrailCount;
        }
    }
}

void sampleTrailAt(float distBack, Vec3 &outPos, float &outFx, float &outFy) {
    if (gTrailCount <= 0) {
        outPos = {};
        outFx = 0.0F;
        outFy = 1.0F;
        return;
    }
    float acc = 0.0F;
    int32_t idx = gTrailHead;
    for (int32_t step = 0; step < gTrailCount - 1; ++step) {
        const int32_t prevIdx = (idx + kTrailCap - 1) % kTrailCap;
        const TrailPoint &a = gTrail[idx];
        const TrailPoint &b = gTrail[prevIdx];
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float seg = mSqrtF(dx * dx + dy * dy);
        if (acc + seg >= distBack && seg > 1e-4F) {
            const float u = (distBack - acc) / seg;
            outPos = {
                .x = a.x + dx * u,
                .y = a.y + dy * u,
                .z = a.z + (b.z - a.z) * u,
            };
            outFx = a.fx + (b.fx - a.fx) * u;
            outFy = a.fy + (b.fy - a.fy) * u;
            normHoriz(outFx, outFy);
            return;
        }
        acc += seg;
        idx = prevIdx;
    }
    const TrailPoint &tail = gTrail[idx];
    const float rem = distBack - acc;
    outPos = {.x = tail.x - tail.fx * rem, .y = tail.y - tail.fy * rem, .z = tail.z};
    outFx = tail.fx;
    outFy = tail.fy;
}

void updateCongaLine(const Player &player, bool playerMoving) {
    if (!congaActive || activeEmote < 0 || activeClipSlot < 0 || !areKnown(needs<nearbyNeeds>)) {
        return;
    }
    static bool wasMovingInConga;
    if (playerMoving) {
        updateTrail(player);
    } else if (wasMovingInConga) {
        /* Just stopped moving: clear walk tasks once and pin every follower tightly. */
        for (int32_t i = 0; i < gPartnerCount; ++i) {
            if (gPartners[i].entity) {
                setNpcIgnoreEvents(gPartners[i].entity, true);
                stopNpcTasks(gPartners[i].entity);
                freezeEntity(gPartners[i].entity, true);
                gPartners[i].eventsBlocked = true;
                gPartners[i].frozen = true;
            }
        }
    } else if ((frameNumber() % 15U) == 0U) {
        /* While stopped, keep event-block + freeze on without resetting tasks into wander AI. */
        for (int32_t i = 0; i < gPartnerCount; ++i) {
            if (gPartners[i].entity) {
                setNpcIgnoreEvents(gPartners[i].entity, true);
                freezeEntity(gPartners[i].entity, true);
                gPartners[i].eventsBlocked = true;
                gPartners[i].frozen = true;
            }
        }
    }
    wasMovingInConga = playerMoving;

    constexpr uint32_t kScanInterval = 22;
    if (gPartnerCount < kMaxGroupPartners && frameNumber() - lastGroupScanFrame >= kScanInterval) {
        lastGroupScanFrame = frameNumber();
        const Vec3 pp = player.position();
        gGroupScan = {
            .px = pp.x,
            .py = pp.y,
            .pz = pp.z,
            .count = 0,
            .cap = kMaxGroupPartners - gPartnerCount,
        };
        eachObjectNear(EntityKind::Person, static_cast<float>(syncRadius), visitGroupCandidate);
        const double t = emotePose::now();
        for (int32_t i = 0; i < gGroupScan.count && gPartnerCount < kMaxGroupPartners; ++i) {
            const uintptr_t obj = gGroupScan.objs[i];
            const Entity ent = Entity::of(obj);
            const Person person = ent.asPerson();
            if (!person || !person.isAlive() || person.isAnimal() || person.vehicle()) {
                continue;
            }
            const int32_t slot = findFreeNpcSlot();
            const uintptr_t skel = emotePose::skeletonOf(obj);
            if (slot < 1 || !skel) {
                continue;
            }
            emotePose::startSlot(slot, obj, skel, activeClipSlot, t, emoteStartTime, 0.25F, true);
            GroupPartner &p = gPartners[gPartnerCount++];
            p = {
                .entity = ent,
                .obj = obj,
                .slot = slot,
                .roleIdx = gPartnerCount - 1,
                .clipSlot = activeClipSlot,
                .startTime = emoteStartTime,
                .frozen = false,
                .eventsBlocked = false,
                .hasPlaced = false,
            };
            lockGroupNpc(p, true);
        }
    }

    const double tNow = emotePose::now();
    for (int32_t i = 0; i < gPartnerCount; ++i) {
        GroupPartner &p = gPartners[i];
        if (!p.entity || p.slot < 1) {
            continue;
        }
        const uintptr_t skel = emotePose::skeletonOf(p.obj);
        if (skel && p.startTime != emoteStartTime) {
            /* New emote: switch in place without moving or resetting the line. */
            emotePose::startSlot(p.slot, p.obj, skel, activeClipSlot, tNow, emoteStartTime, 0.18F, true);
            p.clipSlot = activeClipSlot;
            p.startTime = emoteStartTime;
        } else if (skel && p.clipSlot != activeClipSlot) {
            /* Same emote stand <-> _move switch: keep beat phase and blend cleanly. */
            emotePose::switchSlotClip(p.slot, activeClipSlot, 0.16F);
            p.clipSlot = activeClipSlot;
            if (!playerMoving) {
                stopNpcTasks(p.entity);
            }
        } else if (skel) {
            emotePose::refreshSlotState(p.slot, p.obj, skel);
        }
        if (!p.hasPlaced || playerMoving) {
            Vec3 wantPos = {};
            float fx = 0.0F, fy = 1.0F;
            sampleTrailAt(static_cast<float>(i + 1) * kQueueSpacing, wantPos, fx, fy);
            const float wantHeading = headingOf(fx, fy);
            if (!p.hasPlaced || (wantPos.x - p.lastX) * (wantPos.x - p.lastX) +
                                        (wantPos.y - p.lastY) * (wantPos.y - p.lastY) >
                                    0.0025F) {
                repositionGroupNpc(p, wantPos, wantHeading);
            }
        } else {
            /* Stopped: snap back immediately if physics or AI nudged this follower > 5 cm. */
            const Vec3 curPos = p.entity.position();
            const float dx = curPos.x - p.lastX;
            const float dy = curPos.y - p.lastY;
            if ((dx * dx + dy * dy) > 0.0025F) {
                lockGroupNpc(p, false);
                repositionGroupNpc(p, {.x = p.lastX, .y = p.lastY, .z = p.lastZ}, p.lastYaw);
            }
        }
    }
}

/* --- Party Mode NPC sync --------------------------------------------------------------------- */

struct PartyScanCtx {
    float px;
    float py;
    float pz;
    int32_t maxCount;
    int32_t count;
    uintptr_t objs[emotePose::maxSlots - 1];
    float distSq[emotePose::maxSlots - 1];
};

PartyScanCtx gPartyScan = {};
Entity gPartyEnts[emotePose::maxSlots] = {};
bool gPartyEventsBlocked[emotePose::maxSlots] = {};

void releasePartySlot(int32_t slot, double nowTime) {
    if (slot < 1 || slot >= emotePose::maxSlots) {
        return;
    }
    if (emotePose::isSlotActive(slot)) {
        emotePose::clearHandIk(slot);
        emotePose::stopSlot(slot, nowTime);
    }
    if (gPartyEventsBlocked[slot] && gPartyEnts[slot]) {
        setNpcIgnoreEvents(gPartyEnts[slot], false);
        stopNpcTasks(gPartyEnts[slot]);
    }
    gPartyEventsBlocked[slot] = false;
    gPartyEnts[slot] = {};
}

void visitPartyNpc(uintptr_t npcObj) {
    if (!npcObj || gPartyScan.maxCount <= 0) {
        return;
    }
    const Vec3 pos = objectPosition(npcObj);
    const float dx = pos.x - gPartyScan.px;
    const float dy = pos.y - gPartyScan.py;
    const float dz = pos.z - gPartyScan.pz;
    const float d2 = dx * dx + dy * dy + dz * dz;
    if (gPartyScan.count < gPartyScan.maxCount) {
        int32_t ins = gPartyScan.count++;
        while (ins > 0 && d2 < gPartyScan.distSq[ins - 1]) {
            gPartyScan.objs[ins] = gPartyScan.objs[ins - 1];
            gPartyScan.distSq[ins] = gPartyScan.distSq[ins - 1];
            --ins;
        }
        gPartyScan.objs[ins] = npcObj;
        gPartyScan.distSq[ins] = d2;
    } else if (d2 < gPartyScan.distSq[gPartyScan.count - 1]) {
        int32_t ins = gPartyScan.count - 1;
        while (ins > 0 && d2 < gPartyScan.distSq[ins - 1]) {
            gPartyScan.objs[ins] = gPartyScan.objs[ins - 1];
            gPartyScan.distSq[ins] = gPartyScan.distSq[ins - 1];
            --ins;
        }
        gPartyScan.objs[ins] = npcObj;
        gPartyScan.distSq[ins] = d2;
    }
}

void updatePartyMode() {
    if (!partyMode || activeGroup != nullptr || congaActive || activeEmote < 0 || activeClipSlot < 0) {
        return;
    }
    constexpr uint32_t kScanIntervalFrames = 12;
    if (frameNumber() - lastPartyScanFrame < kScanIntervalFrames) {
        return;
    }
    lastPartyScanFrame = frameNumber();
    if (!areKnown(needs<nearbyNeeds>)) {
        return;
    }
    const Player player = Player::current();
    if (!player) {
        return;
    }
    const Vec3 pp = player.position();
    const double tNow = emotePose::now();
    const float evictR = static_cast<float>(syncRadius) * 1.15F;
    const float evictR2 = evictR * evictR;

    /* First evict dead, gone, in-vehicle, or out-of-range NPCs so nearby groups always get free slots. */
    for (int32_t i = 1; i < emotePose::maxSlots; ++i) {
        if (!emotePose::isSlotActive(i)) {
            if (gPartyEventsBlocked[i]) {
                releasePartySlot(i, tNow);
            }
            continue;
        }
        const Entity &ent = gPartyEnts[i];
        const Person person = ent.asPerson();
        bool drop = !person || !person.isAlive() || person.isAnimal() || static_cast<bool>(person.vehicle());
        if (!drop) {
            const Vec3 pos = person.position();
            const float dx = pos.x - pp.x;
            const float dy = pos.y - pp.y;
            const float dz = pos.z - pp.z;
            drop = (dx * dx + dy * dy + dz * dz) > evictR2;
        }
        if (drop) {
            releasePartySlot(i, tNow);
        }
    }

    const int32_t maxWant = clamp(syncMax, 1, emotePose::maxSlots - 1);
    gPartyScan = {
        .px = pp.x,
        .py = pp.y,
        .pz = pp.z,
        .maxCount = maxWant,
        .count = 0,
    };
    eachObjectNear(EntityKind::Person, static_cast<float>(syncRadius), visitPartyNpc);

    const bool newEmote = activeClipSlot != lastPartyClipSlot || emoteStartTime != lastPartyStartTime;
    for (int32_t k = 0; k < gPartyScan.count; ++k) {
        const uintptr_t npcObj = gPartyScan.objs[k];
        if (!npcObj) {
            continue;
        }
        int32_t existing = kNone;
        for (int32_t i = 1; i < emotePose::maxSlots; ++i) {
            if (emotePose::isSlotActive(i) && emotePose::slotPed(i) == npcObj) {
                existing = i;
                break;
            }
        }
        if (existing >= 1) {
            const uintptr_t skel = emotePose::skeletonOf(npcObj);
            if (skel) {
                if (newEmote) {
                    emotePose::startSlot(existing, npcObj, skel, activeClipSlot, tNow, emoteStartTime, 0.22F, false);
                } else {
                    emotePose::refreshSlotState(existing, npcObj, skel);
                }
            }
            continue;
        }
        const Entity ent = Entity::of(npcObj);
        const Person person = ent.asPerson();
        if (!person || !person.isAlive() || person.isAnimal() || person.vehicle()) {
            continue;
        }
        int32_t freeSlot = kNone;
        for (int32_t i = 1; i < emotePose::maxSlots; ++i) {
            if (!emotePose::isSlotActive(i)) {
                freeSlot = i;
                break;
            }
        }
        if (freeSlot < 1) {
            break;
        }
        const uintptr_t skel = emotePose::skeletonOf(npcObj);
        if (skel && emotePose::startSlot(freeSlot, npcObj, skel, activeClipSlot, tNow, emoteStartTime, 0.25F, false)) {
            gPartyEnts[freeSlot] = ent;
            /* Break sitting/talking/group scenarios once on join so they stand up and dance cleanly. */
            setNpcIgnoreEvents(ent, true);
            stopNpcTasks(ent);
            gPartyEventsBlocked[freeSlot] = true;
        }
    }
    lastPartyClipSlot = activeClipSlot;
    lastPartyStartTime = emoteStartTime;
}

/* --- Frame & input update -------------------------------------------------------------------- */

void updatePendingClip() {
    if (pendingKind == PendingKind::None || emotes::isClipPending()) {
        return;
    }
    uint32_t size = 0;
    const uint8_t *bytes = emotes::clipBytes(size);
    const int32_t slot = bytes ? emotePose::loadClip(loadingClipName, bytes, size) : -1;
    const PendingKind kind = pendingKind;
    const int32_t emoteIdx = pendingEmote;
    const int32_t roleIdx = pendingRoleIdx;
    pendingKind = PendingKind::None;
    pendingEmote = kNone;
    pendingRoleIdx = kNone;

    if (slot >= 0) {
        if (kind == PendingKind::PlayerMain) {
            activateClipForPlayer(emoteIdx, slot, loadingClipName, activeEmote == emoteIdx, false);
        } else if (kind == PendingKind::PlayerWalk) {
            activateClipForPlayer(emoteIdx, slot, loadingClipName, activeEmote == emoteIdx, false);
        } else if (kind == PendingKind::PlayerSolo) {
            activateClipForPlayer(emoteIdx, slot, loadingClipName, false, true);
        } else if (kind == PendingKind::GroupRole && roleIdx >= 0 && roleIdx < kMaxGroupPartners) {
            gRoleClipSlots[roleIdx] = slot;
        }
    } else if (kind == PendingKind::PlayerMain || kind == PendingKind::PlayerSolo) {
        showHelp("Could not load emote clip from /data/openleonida/vi_emotes/poses/.");
    }
    loadingClipName[0] = '\0';
}

void updateMovement() {
    if (activeEmote < 0) {
        applyWeaponVisibility(false);
        return;
    }
    if (carHopPhase != CarHopPhase::Idle) {
        return;
    }
    const Player player = Player::current();
    if (!isInPlay() || !player || !player.isAlive() || (!wheelInVehicles && player.vehicle())) {
        stopAll(!keepNpcsDancing);
        return;
    }
    applyWeaponVisibility(hideWeapon);

    const uintptr_t skel = emotePose::skeletonOf(player.object());
    if (skel) {
        emotePose::refreshSlotState(0, player.object(), skel);
    }
    const ViEmoteInfo &e = viEmotes[activeEmote];
    const Input &in = padInput();
    const bool moving = isStickTilted(in.leftStick, 64);

    /* Keep Conga Line synced live with the Fun Menu toggle (works for any picked emote). */
    if (congaMode && !congaActive) {
        activeGroup = nullptr;
        groupWaiting = false;
        congaActive = true;
        lastGroupScanFrame = 0;
        seedTrailBehindPlayer(player);
    } else if (!congaMode && congaActive && activeGroup == nullptr) {
        releaseGroupPartners();
    }

    if ((e.flags & viEmoteFlag::walk) != 0) {
        if (moving && !isWalkClipActive && pendingKind == PendingKind::None) {
            requestPlayEmote(activeEmote, true);
        } else if (!moving && isWalkClipActive && pendingKind == PendingKind::None) {
            requestPlayEmote(activeEmote, false);
        }
    } else if (moving && cancelOnMove && !wheelOpen) {
        stopAll(!keepNpcsDancing);
        return;
    }
    if (lockRotation && (e.flags & viEmoteFlag::walk) == 0 && hasLockedHeading &&
        areKnown(needs<menu::natives::entitySetHeading>)) {
        menu::natives::entitySetHeading.call(player, withinTurn(lockedHeading) / degree);
    }

    /* Check one-shot completion (skip while waiting for a group partner). */
    if (!groupWaiting && (e.flags & viEmoteFlag::loops) == 0) {
        const double total = static_cast<double>(e.introSeconds > 0.0F ? e.introSeconds : e.loopSeconds);
        if (total > 0.2 && emotePose::now() - emoteStartTime > total) {
            emotePose::clearHandIk(0);
            emotePose::stopSlot(0, emotePose::now());
            applyWeaponVisibility(false);
            releaseGroupPartners();
            if (!keepNpcsDancing) {
                releaseAllNpcs();
            }
            activeEmote = kNone;
            activeClipSlot = kNone;
            isWalkClipActive = false;
            hasLockedHeading = false;
        }
    }

    /* Automatically wake carried headphones on foot if game-radio PCM hasn't started yet. */
    if (emoteStationActive && !player.vehicle()) {
        if (emotes::audioFramesRead() > 0) {
            radioInitialized = true;
            musicTipPending = false;
        } else if (radioWakeAttempts < 3 && frameNumber() - lastRadioWakeFrame >= 35) {
            ++radioWakeAttempts;
            lastRadioWakeFrame = frameNumber();
            wakeNearbyCarRadio(player);
        } else if (musicTipPending && radioWakeAttempts >= 3 && frameNumber() - musicStartFrame > 160) {
            musicTipPending = false;
            showedCarAudioTip = true;
            showHelp("Enter a car once to enable emote music on foot.");
        }
    }

    if (congaActive) {
        updateCongaLine(player, moving);
    } else if (activeGroup != nullptr) {
        updateGroupMode(player);
    }
}

void updateEmoteWheel() {
    const Input &in = padInput();
    const uint32_t combo = triggerCombo();
    const uint32_t releaseBtn = triggerReleaseBtn();
    const bool inVehicle = static_cast<bool>(Player::current().vehicle());
    const bool canShow = isInPlay() && !isGamePaused() && emotePose::isSupported() && (wheelInVehicles || !inVehicle);

    if (stickGraceFrames > 0) {
        stickGraceFrames = isStickTilted(in.rightStick, 40) ? stickGraceFrames - 1 : 0;
    }

    uint32_t hidden = 0;
    if (wheelOpen) {
        const bool cancelled = !canShow || in.isPressed(buttons::circle | buttons::options);
        if (in.isPressed(buttons::l1)) {
            wheelPage = (wheelPage + kTotalPages - 1) % kTotalPages;
            wheelSlice = kNone;
        }
        if (in.isPressed(buttons::r1)) {
            wheelPage = (wheelPage + 1) % kTotalPages;
            wheelSlice = kNone;
        }
        if (in.isPressed(buttons::triangle)) {
            partyMode = !partyMode;
            if (!partyMode) {
                releaseAllNpcs();
            }
            showHelp(partyMode ? "Party Mode: ON" : "Party Mode: OFF");
        }
        if (in.isPressed(buttons::square)) {
            stopAll(true);
            wheelOpen = false;
            withheldButtons = buttons::square | combo;
        } else {
            const int32_t size = sliceCountOnPage(wheelPage);
            if (isStickTilted(in.rightStick, 56)) {
                wheelSlice = aimSlice(in.rightStick, size);
                wheelAimed = true;
            }
            const bool released = !in.isHeld(releaseBtn);
            if (cancelled || released) {
                if (released && !cancelled) {
                    if (wheelSlice >= 0) {
                        const int32_t idx = emoteIndexAt(wheelPage, wheelSlice);
                        if (idx >= 0) {
                            playEmote(idx);
                        }
                    } else if (quickTapEmote && !wheelAimed && frameNumber() - wheelOpenedFrame <= 14) {
                        if (activeEmote >= 0) {
                            stopAll(!keepNpcsDancing);
                        } else if (lastEmote >= 0) {
                            playEmote(lastEmote);
                        }
                    }
                }
                wheelOpen = false;
                stickGraceFrames = 10;
                withheldButtons = combo | buttons::circle;
            }
        }
        hidden = combo | buttons::l1 | buttons::r1 | buttons::triangle | buttons::square | buttons::circle;
    } else {
        if ((in.held & withheldButtons) == 0) {
            withheldButtons = 0;
        }
        if (canShow && isComboCompleted(in, combo)) {
            if (emotes::assetsState() != emotes::AssetsState::Ready) {
                showHelp(emotes::assetsState() == emotes::AssetsState::Missing
                             ? "VI-Emotes not set up. Copy assets to /data/openleonida/vi_emotes/ first."
                             : "Checking /data/openleonida/vi_emotes/... try again in a moment.");
                withheldButtons = combo;
                hidden = combo;
            } else {
                wheelOpen = true;
                wheelSlice = kNone;
                wheelAimed = false;
                wheelOpenedFrame = frameNumber();
                hidden = combo;
            }
        }
    }

    const bool takesStick = wheelOpen || stickGraceFrames > 0;
    emotes::setWheelClaim(canShow ? combo : 0, hidden | withheldButtons, takesStick, wheelOpen);
}

void frame() {
    emotePose::tick();
    emotePose::setPaused(isGamePaused(), emotePose::now());
    emotePose::setTuning(true, true, 0, true); /* elbowHinge=ON, clavicleClamp=ON, helpers=Live, footIk=ON */
    emotes::setAudioPaused(isGamePaused());
    emotes::setAudioVolume(static_cast<float>(musicVolume) * 0.01F);

    if (emotePose::isSupported() && !emotePose::hooksReady() && emotes::assetsState() == emotes::AssetsState::Ready) {
        emotePose::installHooks();
    }

    updateCarHop();
    updatePendingClip();
    updateEmoteWheel();
    updateMovement();
    updatePartyMode();
}

/* --- Radial wheel renderer (render thread, GFx vector API + real PNG icons + embedded fonts) - */

struct WheelRenderer {
    static constexpr float kStageW = 3840.0F;
    static constexpr float kStageH = 2160.0F;
    static constexpr float kMidX = kStageW * 0.5F;
    static constexpr float kMidY = 1040.0F;
    static constexpr float kOuterR = 680.0F;
    static constexpr float kInnerR = 300.0F;
    static constexpr float kDiscR = 278.0F;
    static constexpr float kTextR = (kOuterR + kInnerR) * 0.5F;

    gfx::Object root;
    gfx::Object layer;
    gfx::Shape sheet;
    gfx::Gradient grad;
    gfx::TextShadow shadow;
    gfx::Image sliceIcon[kSlicesPerPage];
    gfx::Text sliceText[kSlicesPerPage];
    gfx::Text centerTitle;
    gfx::Text centerSub;
    gfx::Text hint;
    bool ready = false;
    int32_t tries = 0;
    int32_t iconPage = kNone;
    uint32_t iconReqId = 0;
    uint32_t iconGen = 0;

    bool prepare() {
        if (ready) {
            return true;
        }
        if (++tries > 60) {
            return false;
        }
        if (!root.openRoot() || !layer.create("flash.display.Sprite") || !root.addChild(layer) || !sheet.create(layer) ||
            !grad.create() || !shadow.create()) {
            log("[vi] emote wheel gfx failed");
            forget();
            return false;
        }
        for (int32_t i = 0; i < kSlicesPerPage; ++i) {
            if (!sliceIcon[i].create(layer) || !sliceText[i].create(layer, shadow)) {
                log("[vi] emote wheel slice creation failed");
                forget();
                return false;
            }
        }
        if (!centerTitle.create(layer, shadow) || !centerSub.create(layer, shadow) || !hint.create(layer, shadow)) {
            log("[vi] emote wheel center text failed");
            forget();
            return false;
        }
        layer.setVisible(false);
        ready = true;
        return true;
    }

    void forget() {
        const int32_t prevTries = tries;
        __builtin_memset(static_cast<void *>(this), 0, sizeof *this);
        tries = prevTries;
        iconPage = kNone;
    }

    void writeHexColor(TextWriter &out, uint32_t c) {
        constexpr char hex[] = "0123456789ABCDEF";
        char s[8] = {'#', hex[(c >> 20) & 0xf], hex[(c >> 16) & 0xf], hex[(c >> 12) & 0xf], hex[(c >> 8) & 0xf],
                     hex[(c >> 4) & 0xf], hex[c & 0xf], '\0'};
        out.append(s);
    }

    void writeCenteredHtml(char (&buf)[420], int32_t faceNum, const char *line1, const char *line2, int32_t sizePx,
                           uint32_t color, const char *badge = nullptr) {
        TextWriter out(buf);
        out.append("<p align=\"center\"><font face=\"$font", faceNum, "\" size=\"", sizePx, "\" color=\"");
        writeHexColor(out, color);
        out.append("\"><b>");
        writeEscapedHtml(out, line1);
        out.append("</b>");
        if (line2 && line2[0] != '\0') {
            out.append("<br/>");
            writeEscapedHtml(out, line2);
        }
        if (badge && badge[0] != '\0') {
            out.append("<br/><font face=\"$font", faceNum, "\" size=\"", sizePx - 8, "\" color=\"#6ED0FF\">");
            writeEscapedHtml(out, badge);
            out.append("</font>");
        }
        out.append("</font></p>");
    }

    void splitLabel(const char *src, char (&line1)[64], char (&line2)[64]) {
        TextWriter(line1).append(src);
        line2[0] = '\0';
        const int32_t len = static_cast<int32_t>(textLength(line1));
        if (len <= 12) {
            return;
        }
        int32_t best = -1;
        int32_t mid = len / 2;
        for (int32_t i = 1; i < len; ++i) {
            if (line1[i] == ' ') {
                const int32_t d = i > mid ? i - mid : mid - i;
                const int32_t bd = best > mid ? best - mid : mid - best;
                if (best < 0 || d < bd) {
                    best = i;
                }
            }
        }
        if (best > 0) {
            line1[best] = '\0';
            TextWriter(line2).append(line1 + best + 1);
        }
    }

    void placeCentered(gfx::Text &t, const char *html, float cx, float cy, float roomW, float boxH) {
        t.place(html, {.x = cx - roomW * 0.5F, .y = cy - boxH * 0.5F, .width = roomW, .height = boxH}, true);
        const float th = t.textHeight();
        if (th > 1.0F) {
            t.set("y", cy - th * 0.5F);
        }
    }

    void requestIconsForPage(int32_t page, int32_t size) {
        if (page == iconPage) {
            return;
        }
        const char *ids[kSlicesPerPage] = {};
        for (int32_t i = 0; i < size; ++i) {
            const int32_t idx = emoteIndexAt(page, i);
            ids[i] = idx >= 0 ? viEmotes[idx].id : "";
        }
        emotes::requestPageIcons(ids, size);
        iconPage = page;
        iconReqId = emotes::iconRequestId();
        ++iconGen;
        for (int32_t i = 0; i < kSlicesPerPage; ++i) {
            sliceIcon[i].hide();
        }
    }

    void render() {
        if (isGamePaused() || !wheelOpen) {
            if (ready) {
                layer.setVisible(false);
            }
            return;
        }
        if (!prepare()) {
            return;
        }
        const Theme &theme = config.theme;
        const int32_t titleFace = fontNum(theme.titleFont);
        const int32_t rowFace = fontNum(theme.rowFont);
        const uint32_t bg = colorOf(theme, ColoredPart::Background);
        const uint32_t selL = colorOf(theme, ColoredPart::SelectionLeft);
        const uint32_t selR = colorOf(theme, ColoredPart::SelectionRight);
        const uint32_t txtColor = colorOf(theme, ColoredPart::RowText);
        const uint32_t titleColor = colorOf(theme, ColoredPart::TitleText);
        const uint32_t valColor = colorOf(theme, ColoredPart::ValueText);

        const int32_t size = sliceCountOnPage(wheelPage);
        requestIconsForPage(wheelPage, size);
        const bool iconsReady = emotes::iconsReady() && emotes::iconAnswerId() == iconReqId;

        sheet.clear();
        sheet.drawRound({.x = 0.0F, .y = 0.0F, .width = kStageW, .height = kStageH}, 0.0F, 0x000000, 0.34);

        const float half = pi / static_cast<float>(size > 0 ? size : 1);
        for (int32_t i = 0; i < kSlicesPerPage; ++i) {
            if (i >= size) {
                sliceText[i].setVisible(false);
                sliceIcon[i].hide();
                continue;
            }
            const float angle = static_cast<float>(i * 2) * half;
            const gfx::RingPart part = {
                .x = kMidX,
                .y = kMidY,
                .inner = kInnerR,
                .outer = kOuterR,
                .from = angle - half,
                .to = angle + half,
                .gap = size == 1 ? 0.0F : 10.0F,
            };
            const bool chosen = i == wheelSlice;
            sheet.drawRingPart(part, bg, 0.84);
            const float mx = kMidX + (sin(angle) * kTextR);
            const float my = kMidY - (cos(angle) * kTextR);
            if (chosen) {
                grad.setColors({.left = selL, .right = selR}, 0.92);
                grad.place(Box{.x = mx, .y = my}.grown((kOuterR - kInnerR) * 0.5F));
                sheet.drawRingPart(part, grad);
            }
            const int32_t idx = emoteIndexAt(wheelPage, i);
            const ViEmoteInfo &e = viEmotes[idx];
            const bool isWalk = (e.flags & viEmoteFlag::walk) != 0;
            const bool isGrp = (e.flags & viEmoteFlag::isGroup) != 0;
            const bool isPlaying = idx == activeEmote;
            if (isPlaying) {
                const gfx::RingPart rim = {
                    .x = kMidX,
                    .y = kMidY,
                    .inner = kOuterR - 14.0F,
                    .outer = kOuterR,
                    .from = angle - half,
                    .to = angle + half,
                    .gap = size == 1 ? 0.0F : 10.0F,
                };
                sheet.drawRingPart(rim, 0x4DFF9A, 1.0);
            }

            bool hasIcon = false;
            if (iconsReady) {
                uint32_t dim = 0;
                if (emotes::iconRgba(i, dim) != nullptr) {
                    char url[32];
                    TextWriter(url).append("img://ol_vi_icon/", i);
                    sliceIcon[i].show(url, (iconGen * 16U) + static_cast<uint32_t>(i) + 1U);
                    sliceIcon[i].poll();
                    if (sliceIcon[i].isLoaded()) {
                        const float iconDim = chosen ? 128.0F : 112.0F;
                        sliceIcon[i].place({.x = mx - iconDim * 0.5F,
                                            .y = my - iconDim * 0.72F,
                                            .width = iconDim,
                                            .height = iconDim});
                        hasIcon = true;
                    }
                } else {
                    sliceIcon[i].hide();
                }
            }

            char l1[64];
            char l2[64];
            splitLabel(e.label, l1, l2);
            const char *badge = isGrp ? "GROUP" : (isWalk ? "WALK" : nullptr);
            char html[420];
            if (hasIcon) {
                const int32_t baseSize = (textLength(l1) > 15 || textLength(l2) > 15) ? 22 : 26;
                writeCenteredHtml(html, rowFace, l1, l2, baseSize, chosen ? 0xFFFFFF : txtColor, nullptr);
                placeCentered(sliceText[i], html, mx, my + 62.0F, 280.0F, 92.0F);
            } else {
                const int32_t baseSize = (textLength(l1) > 15 || textLength(l2) > 15) ? 28 : 34;
                writeCenteredHtml(html, rowFace, l1, l2, baseSize, chosen ? 0xFFFFFF : txtColor, badge);
                placeCentered(sliceText[i], html, mx, my, 290.0F, 180.0F);
            }
        }

        const Box center = {.x = kMidX, .y = kMidY};
        sheet.drawEllipse(center.grown(kDiscR), bg, 0.92);

        const int32_t selIdx = wheelSlice >= 0 ? emoteIndexAt(wheelPage, wheelSlice) : kNone;
        char t1[64];
        char t2[64];
        splitLabel(selIdx >= 0 ? viEmotes[selIdx].label : "VI Emotes", t1, t2);
        char tHtml[420];
        writeCenteredHtml(tHtml, titleFace, t1, t2, 42, titleColor);
        placeCentered(centerTitle, tHtml, kMidX, kMidY - 38.0F, 480.0F, 140.0F);

        char sub[96];
        TextWriter sw(sub);
        sw.append("Page ", wheelPage + 1, " / ", kTotalPages, "   |   Party: ", partyMode ? "ON" : "OFF");
        if (congaActive) {
            sw.append("   |   Conga: ", gPartnerCount);
        } else if (partyMode) {
            sw.append(" (", emotePose::activeNpcCount(), ")");
        }
        char sHtml[420];
        writeCenteredHtml(sHtml, rowFace, sub, nullptr, 28, valColor);
        placeCentered(centerSub, sHtml, kMidX, kMidY + 62.0F, 500.0F, 70.0F);

        const Box pill = {.x = kMidX - 610.0F, .y = kMidY + kOuterR + 36.0F, .width = 1220.0F, .height = 68.0F};
        sheet.drawRound(pill, 34.0F, bg, 0.88);
        char hHtml[420];
        writeCenteredHtml(hHtml, rowFace, "L1 / R1 Page   |   Triangle Party   |   Square Stop   |   Circle Cancel",
                          nullptr, 28, txtColor);
        placeCentered(hint, hHtml, kMidX, pill.y + pill.height * 0.5F, 1180.0F, 64.0F);
        layer.setVisible(true);
    }
};

WheelRenderer gWheelRenderer;

void renderWheelOverlay() {
    gWheelRenderer.render();
}

void forgetWheelOverlay() {
    gWheelRenderer.forget();
}

/* --- Browse catalog (all 157 emotes) --------------------------------------------------------- */

Catalog gEmoteCatalog;
CatalogEntry gCatalogEntries[viEmoteCount];
CatalogGroup gCatalogGroup;

void chooseFromCatalog(const CatalogEntry &entry) {
    playEmote(static_cast<int32_t>(entry.id));
}

bool isEmotePlaying(const CatalogEntry &entry) {
    return activeEmote == static_cast<int32_t>(entry.id);
}

void openBrowse(const Page & /*page*/);
Page browsePage = {.title = "All VI Emotes (157)", .opened = openBrowse, .keepsRows = true};

void openBrowse(const Page & /*page*/) {
    if (emotes::assetsState() == emotes::AssetsState::Missing) {
        showHelp("VI-Emotes not set up. Copy assets to /data/openleonida/vi_emotes/ first.");
    }
    for (int32_t i = 0; i < viEmoteCount; ++i) {
        gCatalogEntries[i] = {
            .name = viEmotes[i].label,
            .id = static_cast<uint64_t>(i),
        };
    }
    gCatalogGroup = {.name = "Emotes", .entries = {gCatalogEntries, viEmoteCount}};
    gEmoteCatalog = {
        .groups = {&gCatalogGroup, 1},
        .choose = chooseFromCatalog,
        .isMarked = isEmotePlaying,
    };
    gEmoteCatalog.openGroup(browsePage, 0);
}

/* --- Settings & menu items ------------------------------------------------------------------- */

constexpr Setting settings[] = {
    {"emote_party_mode", partyMode, false},
    {"emote_conga_mode", congaMode, false},
    {"emote_hide_weapon", hideWeapon, true},
    {"emote_music", musicOn, true},
    {"emote_music_volume", musicVolume, kVolumeRange},
    {"emote_lock_rotation", lockRotation, true},
    {"emote_cancel_move", cancelOnMove, true},
    {"emote_wheel_vehicles", wheelInVehicles, false},
    {"emote_quick_tap", quickTapEmote, false},
    {"emote_keep_npcs", keepNpcsDancing, true},
    {"emote_sync_radius", syncRadius, kRadiusRange},
    {"emote_sync_max", syncMax, kMaxNpcRange},
};

void writeAssetsInfo(TextWriter &out) {
    switch (emotes::assetsState()) {
    case emotes::AssetsState::Ready:
        out.append("Ready (", viEmoteCount, " emotes)");
        break;
    case emotes::AssetsState::Missing:
        out.append("Missing /data/openleonida/vi_emotes/");
        break;
    default:
        out.append("Checking...");
        break;
    }
}

void writeAudioInfo(TextWriter &out) {
    out.append("Game radio (frames ", emotes::audioFramesRead(), ")");
}

void writeHookInfo(TextWriter &out) {
    if (!emotePose::isSupported()) {
        out.append("Unsupported version");
        return;
    }
    if (!emotePose::hooksReady()) {
        out.append("Installing...");
        return;
    }
    const char *note = emotePose::debugNote();
    out.append("Ready (hits ", emotePose::debugHits(), ", fail ", emotePose::debugPrepFail());
    if (note && note[0] != '\0') {
        out.append(", ", note);
    }
    out.append(")");
}

void writeWheelHint(TextWriter &out) {
    out.append("R3 + D-pad Down");
}

void writeNowPlaying(TextWriter &out) {
    if (activeEmote < 0) {
        out.append("None");
        return;
    }
    out.append(viEmotes[activeEmote].label);
    if (groupWaiting) {
        out.append(" (waiting...)");
    } else if (congaActive) {
        out.append(" (conga ", gPartnerCount, ")");
    } else if (activeGroup != nullptr) {
        out.append(" (group ", gPartnerCount, "/", activeGroup->roleCount, ")");
    } else if (partyMode) {
        out.append(" (", emotePose::activeNpcCount(), " NPCs)");
    }
}

constexpr Item items[] = {
    Info("Emote wheel", writeWheelHint)
        .about("Hold R3 + D-pad Down to open (L1/R1 page, Triangle Party, Square stop)"),
    Info("Now playing", writeNowPlaying),
    Action("Stop emote & release NPCs", [] { stopAll(true); }),
    Submenu("Browse all emotes (157)", browsePage).about("Pick any emote directly from the list"),
    Section("Emote Wheel"),
    Toggle("Lock rotation", lockRotation).about("Keep facing forward while turning the camera"),
    Toggle("Stop on move", cancelOnMove).about("Cancel stationary emotes when you push the left stick"),
    Toggle("Hide weapon", hideWeapon)
        .needs(needs<menu::natives::pedWeaponVisible>)
        .about("Hides your held weapon while an emote is playing"),
    Toggle("Wheel in vehicles", wheelInVehicles).about("Allow opening the emote wheel while inside a vehicle"),
    Toggle("Quick-tap emote", quickTapEmote).about("Tap the trigger to stop or replay the last emote"),
    Section("Party, Group & Conga"),
    Toggle("Party Mode", partyMode)
        .needs(needs<nearbyNeeds>)
        .about("Nearby NPCs dance your emote in sync with you"),
    Toggle("Conga Line", congaMode)
        .needs(needs<nearbyNeeds, natives::entitySetPosition, natives::entityFreeze, natives::pedStopTasks,
                     menu::natives::pedIgnoreEvents>)
        .about("When ON, up to 50 NPCs line up behind you doing whatever emote you pick"),
    Toggle("Keep NPCs dancing", keepNpcsDancing).about("NPCs keep dancing when you walk away or stop"),
    Number("Sync radius (m)", syncRadius, kRadiusRange),
    Number("Max dancing NPCs", syncMax, kMaxNpcRange),
    Section("Music"),
    Toggle("Emote music", musicOn).needs(needs<emoteAudioNeeds>).about("Plays intro + loop WAV music on foot"),
    Number("Music volume (%)", musicVolume, kVolumeRange),
    Section("Status"),
    Info("Assets", writeAssetsInfo),
    Info("Audio status", writeAudioInfo),
    Info("Pose engine", writeHookInfo),
};

} // namespace

bool isEmoteWheelOpen() {
    return wheelOpen;
}

const Feature funMenuFeature = {
    .settings = settings,
    .init =
        [] {
            wheelOpen = false;
            wheelPage = 0;
            wheelSlice = kNone;
            activeEmote = kNone;
            pendingKind = PendingKind::None;
            pendingEmote = kNone;
            pendingRoleIdx = kNone;
            activeClipSlot = kNone;
            weaponHiddenApplied = false;
            lastWokenCar = {};
            radioWakeAttempts = 0;
            carHopPhase = CarHopPhase::Idle;
            radioInitialized = false;
            if (carHopVeh) {
                carHopVeh.remove();
                carHopVeh = {};
            }
            activeGroup = nullptr;
            groupWaiting = false;
            congaActive = false;
            gPartnerCount = 0;
            gTrailCount = 0;
            gTrailHead = 0;
            for (int32_t i = 0; i < kMaxGroupPartners; ++i) {
                gRoleClipSlots[i] = kNone;
            }
            for (int32_t i = 0; i < emotePose::maxSlots; ++i) {
                gPartyEnts[i] = {};
                gPartyEventsBlocked[i] = false;
            }
            lastPartyClipSlot = kNone;
            lastPartyStartTime = -1.0;
            emotePose::clearAll();
            emotes::stopAudio();
            emotes::setWheelClaim(0, 0, false, false);
        },
    .frame = frame,
    .render = renderWheelOverlay,
    .hudGone = forgetWheelOverlay,
};

const Page funMenuPage = {.title = "VI Emotes", .items = items};
