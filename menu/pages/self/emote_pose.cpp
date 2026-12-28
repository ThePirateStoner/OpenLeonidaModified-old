#include "self/emote_pose.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace emotePose {

namespace {

/* --- Freestanding math ----------------------------------------------------------------------- */

constexpr float kPi = 3.14159265358979323846F;
constexpr float kTwoPi = 6.28318530717958647692F;
constexpr float kHalfPi = 1.57079632679489661923F;

inline float mAbs(float x) {
    return __builtin_fabsf(x);
}
inline float mSqrt(float x) {
    return x > 0.0F ? __builtin_sqrtf(x) : 0.0F;
}
inline float mFloor(float x) {
    const int32_t i = static_cast<int32_t>(x);
    return static_cast<float>(static_cast<float>(i) > x ? i - 1 : i);
}
inline float mMin(float a, float b) {
    return a < b ? a : b;
}
inline float mMax(float a, float b) {
    return a > b ? a : b;
}
inline float mClamp(float x, float lo, float hi) {
    return mMin(hi, mMax(lo, x));
}
inline float mMod(float a, float b) {
    if (b <= 0.0F) {
        return 0.0F;
    }
    const float q = mFloor(a / b);
    const float r = a - (q * b);
    return r >= b ? r - b : (r < 0.0F ? r + b : r);
}

inline float mSin(float x) {
    x = mMod(x + kPi, kTwoPi) - kPi;
    if (x > kHalfPi) {
        x = kPi - x;
    } else if (x < -kHalfPi) {
        x = -kPi - x;
    }
    const float x2 = x * x;
    return x * (1.0F + x2 * (-0.16666667F + x2 * (0.008333331F + x2 * (-0.00019840874F + x2 * 2.7525562e-6F))));
}

inline float mCos(float x) {
    return mSin(x + kHalfPi);
}

inline float mAtan(float z) {
    const float az = mAbs(z);
    if (az <= 1.0F) {
        const float z2 = az * az;
        const float r =
            az * (0.9998660F + z2 * (-0.3302995F + z2 * (0.1801410F + z2 * (-0.0851330F + z2 * 0.0208351F))));
        return z < 0.0F ? -r : r;
    }
    const float inv = 1.0F / az;
    const float z2 = inv * inv;
    const float r =
        kHalfPi - inv * (0.9998660F + z2 * (-0.3302995F + z2 * (0.1801410F + z2 * (-0.0851330F + z2 * 0.0208351F))));
    return z < 0.0F ? -r : r;
}

inline float mAtan2(float y, float x) {
    if (x > 0.0F) {
        return mAtan(y / x);
    }
    if (x < 0.0F) {
        return y >= 0.0F ? mAtan(y / x) + kPi : mAtan(y / x) - kPi;
    }
    return y > 0.0F ? kHalfPi : (y < 0.0F ? -kHalfPi : 0.0F);
}

inline float mAcos(float x) {
    x = mClamp(x, -1.0F, 1.0F);
    const float s = mSqrt(mMax(0.0F, 1.0F - x * x));
    return mAtan2(s, x);
}
inline float mTanh(float x) {
    if (x > 4.0F) {
        return 1.0F;
    }
    if (x < -4.0F) {
        return -1.0F;
    }
    const float x2 = x * x;
    return x * (27.0F + x2) / (27.0F + 9.0F * x2);
}

/* --- 3D math --------------------------------------------------------------------------------- */

struct V3 {
    float x, y, z;
};

struct Q {
    float x, y, z, w;
};

inline V3 operator+(V3 a, V3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V3 operator-(V3 a, V3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V3 operator*(V3 a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float vdot(V3 a, V3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V3 vcross(V3 a, V3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float vlen(V3 a) {
    return mSqrt(vdot(a, a));
}
inline V3 vnorm(V3 a) {
    const float l = vlen(a);
    return l > 1e-8F ? a * (1.0F / l) : V3{};
}

inline Q qmul(Q a, Q b) {
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
    };
}
inline Q qconj(Q a) {
    return {-a.x, -a.y, -a.z, a.w};
}
inline Q qnorm(Q a) {
    const float l = mSqrt(a.x * a.x + a.y * a.y + a.z * a.z + a.w * a.w);
    if (!(l > 1e-8F)) {
        return {0.0F, 0.0F, 0.0F, 1.0F};
    }
    const float s = 1.0F / l;
    return {a.x * s, a.y * s, a.z * s, a.w * s};
}
inline float qdot(Q a, Q b) {
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}
inline V3 qrot(Q q, V3 v) {
    const Q r = qmul(qmul(q, {v.x, v.y, v.z, 0.0F}), qconj(q));
    return {r.x, r.y, r.z};
}
inline Q qslerp(Q a, Q b, float t) {
    float d = qdot(a, b);
    if (d < 0.0F) {
        b = {-b.x, -b.y, -b.z, -b.w};
        d = -d;
    }
    if (d > 0.9995F) {
        return qnorm({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t});
    }
    const float th = mAcos(d);
    const float s = mSin(th);
    if (mAbs(s) < 1e-6F) {
        return a;
    }
    const float wa = mSin((1.0F - t) * th) / s;
    const float wb = mSin(t * th) / s;
    return {a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb};
}
inline Q qFromTo(V3 a, V3 b) {
    const float d = vdot(a, b);
    if (d < -0.9999F) {
        V3 axis = vcross(a, {1.0F, 0.0F, 0.0F});
        if (vlen(axis) < 1e-3F) {
            axis = vcross(a, {0.0F, 1.0F, 0.0F});
        }
        axis = vnorm(axis);
        return {axis.x, axis.y, axis.z, 0.0F};
    }
    const V3 c = vcross(a, b);
    return qnorm({c.x, c.y, c.z, 1.0F + d});
}
inline Q qFromColumns(V3 c0, V3 c1, V3 c2) {
    const float m00 = c0.x, m10 = c0.y, m20 = c0.z;
    const float m01 = c1.x, m11 = c1.y, m21 = c1.z;
    const float m02 = c2.x, m12 = c2.y, m22 = c2.z;
    const float tr = m00 + m11 + m22;
    Q q;
    if (tr > 0.0F) {
        const float s = mSqrt(tr + 1.0F) * 2.0F;
        q = {(m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, 0.25F * s};
    } else if (m00 > m11 && m00 > m22) {
        const float s = mSqrt(1.0F + m00 - m11 - m22) * 2.0F;
        q = {0.25F * s, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s};
    } else if (m11 > m22) {
        const float s = mSqrt(1.0F + m11 - m00 - m22) * 2.0F;
        q = {(m01 + m10) / s, 0.25F * s, (m12 + m21) / s, (m02 - m20) / s};
    } else {
        const float s = mSqrt(1.0F + m22 - m00 - m11) * 2.0F;
        q = {(m02 + m20) / s, (m12 + m21) / s, 0.25F * s, (m10 - m01) / s};
    }
    return qnorm(q);
}

inline uint32_t readU32(const uint8_t *p) {
    uint32_t v = 0;
    __builtin_memcpy(&v, p, 4);
    return v;
}
inline float readF32(const uint8_t *p) {
    float v = 0.0F;
    __builtin_memcpy(&v, p, 4);
    return v;
}
inline uint32_t joaatLower(const char *s) {
    uint32_t h = 0;
    for (; *s != '\0'; ++s) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
        h += static_cast<uint8_t>(c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

/* --- .vian clip cache ------------------------------------------------------------------------ */

constexpr uint32_t kAlignChild = 1;
constexpr uint32_t kAlignParent = 2;
constexpr uint32_t kAlignAxis = 3;
constexpr uint32_t kModeMask = 3;
constexpr uint32_t kPelvis = 4;
constexpr uint32_t kClipMetres = 1;

constexpr int32_t kMaxEntries = 72;
constexpr int32_t kMaxClips = 6;
constexpr int32_t kMaxClipFloats = 310000; /* ~1.24 MB per clip (6foot7foot.vian is ~275k floats) */
constexpr int32_t kMaxSkelBones = 1024;
constexpr int32_t kMaxWriteBones = 160;
constexpr int32_t kMaxOffsetBones = 4;
constexpr int32_t kMaxArmHelpers = 64;
constexpr int32_t kMaxArmChain = 12;
constexpr uint32_t kRecordStride = 10; /* PS5 01.003.002 crFrameData record stride */
constexpr float kBlendOutSeconds = 0.30F;
constexpr float kHelperFadeInSeconds = 0.40F;
constexpr float kHelperMaxDeg = 75.0F;
constexpr float kHelperMaxM = 0.080F;

struct ClipEntry {
    uint32_t tag;
    uint32_t altTag;
    int32_t parentEntry;
    int32_t childEntry;
    uint32_t flags;
    V3 dir;
    V3 palm;
};

struct DecodedClip {
    bool valid;
    char name[64];
    uint32_t version;
    float fps;
    uint32_t frames;
    bool loop;
    uint32_t loopStart;
    uint32_t flags;
    uint32_t entryCount;
    uint32_t stride;
    float loopBlend;
    Q body;
    ClipEntry entries[kMaxEntries];
    V3 loopStartOff;
    Q loopStartQ[kMaxEntries];
    float data[kMaxClipFloats];
};

DecodedClip gClips[kMaxClips];
int32_t gNextClipSlot;

/* --- PS5 crSkeleton helpers (zero game calls!) ----------------------------------------------- */

bool isReadablePtr(uintptr_t addr, size_t size = 8) {
    return addr >= 0x100000ULL && memory::isReadable(addr, size);
}

int32_t parentOfBone(uintptr_t state, int32_t bone) {
    if (bone < 0) {
        return -1;
    }
    const uint32_t baseCount = *reinterpret_cast<const uint32_t *>(state + 0x1d0);
    const uintptr_t arrayPtr = bone < static_cast<int32_t>(baseCount)
                                   ? (*reinterpret_cast<const uintptr_t *>(state + 0x18) + 0x40)
                                   : (state + 0x198);
    if (!isReadablePtr(arrayPtr, 8)) {
        return -1;
    }
    const uintptr_t shorts = *reinterpret_cast<const uintptr_t *>(arrayPtr);
    if (!isReadablePtr(shorts, 2)) {
        return -1;
    }
    const int32_t rel = bone < static_cast<int32_t>(baseCount) ? bone : bone - static_cast<int32_t>(baseCount);
    if (rel < 0 || rel >= kMaxSkelBones) {
        return -1;
    }
    return *reinterpret_cast<const int16_t *>(shorts + static_cast<uintptr_t>(rel) * 2U);
}

bool readSkeletonBone(uintptr_t state, uint32_t groups, int32_t bone, Q &rot, V3 &pos, uint32_t &tag) {
    int32_t base = 0;
    for (uint32_t gi = 0; gi < groups; ++gi) {
        const uintptr_t grp = *reinterpret_cast<const uintptr_t *>(state + 0x18 + gi * 8U);
        if (!isReadablePtr(grp, 0x70)) {
            return false;
        }
        const int32_t cnt = *reinterpret_cast<const uint16_t *>(grp + 0x6c);
        if (bone < base + cnt) {
            const uintptr_t def = *reinterpret_cast<const uintptr_t *>(grp + 0x28);
            const uintptr_t rec = def + static_cast<uintptr_t>(bone - base) * 0x50U;
            if (!isReadablePtr(rec, 0x30)) {
                return false;
            }
            const auto *f = reinterpret_cast<const float *>(rec);
            rot = qnorm({f[0], f[1], f[2], f[3]});
            pos = {f[4], f[5], f[6]};
            tag = *reinterpret_cast<const uint32_t *>(rec + 0x1c);
            return true;
        }
        base += cnt;
    }
    return false;
}

/* --- Per-ped active slot & retarget cache ---------------------------------------------------- */

struct SlotState {
    volatile uint32_t lock;
    volatile uint8_t active;
    volatile uint8_t prepState; /* 0 = pending, 1 = ready, 2 = failed */
    volatile uint8_t fixedFacing;
    uint8_t padding;
    int32_t clipSlot;
    uintptr_t ped;
    volatile uintptr_t state;
    uint32_t grp0Count;
    uint32_t totalBones;
    double tStart;
    double tStop;
    float blendIn;

    /* Retargeted data built once on the first pose pass for this character's skeleton. */
    int32_t entryBone[kMaxEntries];
    Q target[kMaxEntries];
    Q axisFix[kMaxEntries];
    uint8_t fingerMode[kMaxEntries];
    Q basis;
    float scale;
    int32_t writeCount;
    int16_t writeBones[kMaxWriteBones];
    int16_t writeParentPos[kMaxWriteBones]; /* index inside writeBones[], or -1 */
    uint8_t writeParentIsRoot[kMaxWriteBones];
    int16_t writeEntry[kMaxWriteBones];
    Q writeBindRot[kMaxWriteBones];
    Q writeParentWorld[kMaxWriteBones]; /* world bind rotation of bone's parent when parent is not in writeBones */
    int32_t offsetCount;
    int16_t offsetBones[kMaxOffsetBones];
    V3 offsetBase[kMaxOffsetBones];
    Q offsetParentWorld[kMaxOffsetBones];

    /* Arm hinge & clavicle clamp indices inside writeBones[] (or -1). */
    int16_t armClavWi[2];
    int16_t armUpperWi[2];
    int16_t armForeWi[2];
    int16_t armHandWi[2];
    float armRestTwist[2];
    uint8_t armHingeOk[2];

    /* 2-bone Foot IK & grounding reference (thigh/calf/foot/toe write indices + bind offsets). */
    int16_t legWi[2][4];
    int16_t pelvisWi;
    V3 legLocalPos[2][4]; /* offset from parent bone in parent local space */
    V3 pelvisLocalPos;
    float refAnkleZ;
    float refToeZ;
    uint8_t footIkOk;
    uint8_t hasToes;

    /* 3D Hand Contact IK chain (root-descendant -> hand) & live target in ped model space. */
    int16_t armChainCount[2];
    int16_t armChainWi[2][kMaxArmChain];
    V3 armChainBindPos[2][kMaxArmChain];
    uint8_t armIkOk[2];
    V3 lastHandModelPos[2];
    uint8_t hasHandModelPos[2];
    volatile uint8_t handIkEnabled[2];
    float handIkTarget[2][3];
    float handIkWeight[2];

    /* Unwritten shoulder/arm helper bones (grp[0] subtrees under clavicles/arms/hands) guarded toward bind. */
    int32_t helperCount;
    int16_t helperBones[kMaxArmHelpers];
    Q helperBindRot[kMaxArmHelpers];
    V3 helperBindPos[kMaxArmHelpers];
    double helperLiveStart;

    /* One-shot cloth solver reset (solver+0x207 bit 0x10) triggered once after blend-in. */
    uint8_t clothResetState; /* 0 = pending, 1 = armed, 2 = done */
    uintptr_t clothResetSolver;

    /* Per-frame dedup across pose_job / fast_pose_job / cloth_job / expr_job, verified by marker channel so a
     * frame wiped back to idle by crmtMotionTree::Evaluate is always re-posed before cloth_job reads it. */
    uintptr_t lastFrame;
    double lastTime;
    int32_t lastMarkerIdx;
    uint32_t lastMarkerBits[4];
};

SlotState gSlots[maxSlots];
volatile uint32_t gDebugHits;
volatile uint32_t gDebugPrepFail;
volatile uint32_t gPaused;
volatile uint32_t gUseElbowHinge;     /* default 0 (VI-Emotes v2.0.1) */
volatile uint32_t gUseClavicleClamp;  /* default 0 (VI-Emotes v2.0.1) */
volatile uint32_t gHelperResetMode = 1; /* 0 = live, 1 = guard (default), 2 = bind */
volatile uint32_t gUseFootIk = 1;     /* default 1 (VI-Emotes v2.0.1) */
double gClockSeconds;
uint64_t gLastClockUs;
char gDebugNote[64];

/* Scratch space protected by slot.lock inside the hook (small, stack-safe!). */
struct HookScratch {
    Q samples[kMaxEntries];
    Q world[kMaxWriteBones];
    int16_t parent[kMaxSkelBones];
    Q bindRot[kMaxSkelBones];
    V3 bindPos[kMaxSkelBones];
    Q worldRot[kMaxSkelBones];
    V3 worldPos[kMaxSkelBones];
    uint32_t tag[kMaxSkelBones];
    uint8_t inWrite[kMaxSkelBones];
    int16_t boneToEntry[kMaxSkelBones];
    int16_t boneToWrite[kMaxSkelBones];
};

HookScratch gPrepScratch;
volatile uint32_t gPrepLock;

void acquireSpin(volatile uint32_t *lock) {
    while (__atomic_exchange_n(lock, 1U, __ATOMIC_ACQUIRE) != 0U) {
        __asm__ volatile("pause");
    }
}

void releaseSpin(volatile uint32_t *lock) {
    __atomic_store_n(lock, 0U, __ATOMIC_RELEASE);
}

void setNote(const char *msg) {
    TextWriter(gDebugNote).append(msg);
}

/* --- Clip sampling --------------------------------------------------------------------------- */

void sampleClip(const DecodedClip &clip, float t, V3 &off, Q *outQ) {
    const uint32_t ne = clip.entryCount;
    const uint32_t str = clip.stride;
    float fpos = mMax(0.0F, t * clip.fps);
    const float n = static_cast<float>(clip.frames);
    const float ls = static_cast<float>(clip.loopStart);
    if (clip.loop && fpos >= n) {
        fpos = ls + mMod(fpos - ls, n - ls);
    } else if (!clip.loop && fpos > n - 1.0F) {
        fpos = n - 1.0F;
    }
    uint32_t f0 = static_cast<uint32_t>(fpos);
    if (f0 >= clip.frames) {
        f0 = clip.frames - 1;
    }
    const float a = fpos - mFloor(fpos);
    const uint32_t f1 = f0 + 1 < clip.frames ? f0 + 1 : (clip.loop ? clip.loopStart : f0);
    const float *p0 = &clip.data[f0 * str];
    const float *p1 = &clip.data[f1 * str];
    off = {
        p0[0] + (p1[0] - p0[0]) * a,
        p0[1] + (p1[1] - p0[1]) * a,
        p0[2] + (p1[2] - p0[2]) * a,
    };
    for (uint32_t i = 0; i < ne; ++i) {
        const float *q0 = p0 + 3 + i * 4U;
        const float *q1 = p1 + 3 + i * 4U;
        outQ[i] = qslerp(qnorm({q0[0], q0[1], q0[2], q0[3]}), qnorm({q1[0], q1[1], q1[2], q1[3]}), a);
    }
    if (clip.loop && clip.loopBlend > 0.0F && fpos >= n - clip.loopBlend) {
        const float u = mClamp((fpos - (n - clip.loopBlend)) / clip.loopBlend, 0.0F, 1.0F);
        const float w = u * u * (3.0F - 2.0F * u);
        off = off + (clip.loopStartOff - off) * w;
        for (uint32_t i = 0; i < ne; ++i) {
            outQ[i] = qslerp(outQ[i], clip.loopStartQ[i], w);
        }
    }
}

/* --- Prepare retarget tables on the first pose pass ------------------------------------------ */

int32_t findBoneByTag(const uint32_t *tags, int32_t n, uint32_t t) {
    if (t == 0) {
        return -1;
    }
    for (int32_t b = 0; b < n; ++b) {
        if (tags[b] == t) {
            return b;
        }
    }
    return -1;
}

bool isAncestor(const int16_t *parent, int32_t anc, int32_t bone) {
    for (int32_t x = parent[bone]; x >= 0; x = parent[x]) {
        if (x == anc) {
            return true;
        }
    }
    return false;
}

bool prepareSlot(SlotState &sl, const DecodedClip &clip, uintptr_t state) {
    if (!isReadablePtr(state, 0x1e0)) {
        return false;
    }
    const uint32_t groups = *reinterpret_cast<const uint32_t *>(state + 0x14);
    const uint32_t grp0 = *reinterpret_cast<const uint32_t *>(state + 0x1d0);
    const uint32_t total = *reinterpret_cast<const uint32_t *>(state + 0x1d4);
    if (groups == 0 || groups > 64 || total < 16 || total > 4096U) {
        setNote("bad skeleton counts");
        return false;
    }
    /* Cap to master group 0 (all SKEL_* bones live in grp[0]) to stay fast and immune to dynamic prop swaps. */
    const int32_t n = static_cast<int32_t>(grp0 > 0 && grp0 <= total ? grp0 : total);
    if (n <= 0 || n > kMaxSkelBones) {
        setNote("bad grp0 count");
        return false;
    }

    acquireSpin(&gPrepLock);
    HookScratch &sc = gPrepScratch;

    for (int32_t b = 0; b < n; ++b) {
        sc.parent[b] = static_cast<int16_t>(parentOfBone(state, b));
        if (!readSkeletonBone(state, groups, b, sc.bindRot[b], sc.bindPos[b], sc.tag[b])) {
            releaseSpin(&gPrepLock);
            setNote("skeleton bone unreadable");
            return false;
        }
        sc.boneToEntry[b] = -1;
        sc.inWrite[b] = 0;
        sc.boneToWrite[b] = -1;
        const int32_t p = sc.parent[b];
        if (p >= b) {
            releaseSpin(&gPrepLock);
            setNote("non-topological bone order");
            return false;
        }
        if (p < 0) {
            /* Live GTA VI keeps SKEL_ROOT near identity {0,0,0,1} rather than crSkeletonData's 180-deg Z bind
             * {0,0,1,0}. Building worldRot/basis from the 180-deg bind flipped Pelvis/Spine_Root 145-180 deg in
             * local space and twisted torso/jacket skinning backwards inside cloth/expressions. */
            sc.worldRot[b] = {0.0F, 0.0F, 0.0F, 1.0F};
            sc.worldPos[b] = sc.bindPos[b];
        } else {
            sc.worldRot[b] = qnorm(qmul(sc.worldRot[p], sc.bindRot[b]));
            sc.worldPos[b] = sc.worldPos[p] + qrot(sc.worldRot[p], sc.bindPos[b]);
        }
    }

    const uint32_t ne = clip.entryCount;
    int32_t mapped = 0;
    int32_t pelvis = -1;
    int32_t flagged[16];
    int32_t flaggedCount = 0;
    for (uint32_t e = 0; e < ne; ++e) {
        int32_t b = findBoneByTag(sc.tag, n, clip.entries[e].tag);
        if (b < 0 && clip.entries[e].altTag != 0) {
            b = findBoneByTag(sc.tag, n, clip.entries[e].altTag);
        }
        sl.entryBone[e] = b;
        if (b >= 0 && sc.boneToEntry[b] < 0) {
            sc.boneToEntry[b] = static_cast<int16_t>(e);
            ++mapped;
            if ((clip.entries[e].flags & kPelvis) != 0) {
                if (pelvis < 0) {
                    pelvis = b;
                }
                if (flaggedCount < 16) {
                    flagged[flaggedCount++] = b;
                }
            }
        }
    }
    if (pelvis < 0 || mapped < 8) {
        releaseSpin(&gPrepLock);
        setNote("too few bones mapped");
        return false;
    }

    sl.offsetCount = 0;
    for (int32_t i = 0; i < flaggedCount && sl.offsetCount < kMaxOffsetBones; ++i) {
        bool under = false;
        for (int32_t j = 0; j < flaggedCount; ++j) {
            if (i != j && isAncestor(sc.parent, flagged[j], flagged[i])) {
                under = true;
                break;
            }
        }
        if (!under) {
            const int32_t pb = sc.parent[flagged[i]];
            sl.offsetBones[sl.offsetCount] = static_cast<int16_t>(flagged[i]);
            sl.offsetBase[sl.offsetCount] = sc.bindPos[flagged[i]];
            sl.offsetParentWorld[sl.offsetCount] = pb >= 0 ? sc.worldRot[pb] : Q{0.0F, 0.0F, 0.0F, 1.0F};
            ++sl.offsetCount;
        }
    }

    const auto boneOf = [&](const char *name) -> int32_t {
        const uint32_t t = joaatLower(name);
        for (uint32_t e = 0; e < ne; ++e) {
            if (clip.entries[e].tag == t) {
                return sl.entryBone[e];
            }
        }
        return findBoneByTag(sc.tag, n, t);
    };

    const int32_t head = boneOf("SKEL_Head");
    const int32_t la = boneOf("SKEL_L_UpperArm");
    const int32_t ra = boneOf("SKEL_R_UpperArm");
    const int32_t lt = boneOf("SKEL_L_Thigh");
    const int32_t lc = boneOf("SKEL_L_Calf");
    const int32_t lf = boneOf("SKEL_L_Foot");
    const int32_t rt = boneOf("SKEL_R_Thigh");
    const int32_t rc = boneOf("SKEL_R_Calf");
    const int32_t rf = boneOf("SKEL_R_Foot");

    sl.basis = {0.0F, 0.0F, 0.0F, 1.0F};
    if (head >= 0 && la >= 0 && ra >= 0) {
        const V3 up = vnorm(sc.worldPos[head] - sc.worldPos[pelvis]);
        V3 right = sc.worldPos[ra] - sc.worldPos[la];
        right = vnorm(right - up * vdot(right, up));
        const V3 fwd = vcross(up, right);
        if (vlen(up) > 0.5F && vlen(right) > 0.5F) {
            sl.basis = qnorm(qmul(qFromColumns(right, fwd, up), qconj(clip.body)));
        }
    }

    float legLen = 0.0F;
    int32_t legCnt = 0;
    if (lt >= 0 && lc >= 0 && lf >= 0) {
        legLen += vlen(sc.worldPos[lt] - sc.worldPos[lc]) + vlen(sc.worldPos[lc] - sc.worldPos[lf]);
        ++legCnt;
    }
    if (rt >= 0 && rc >= 0 && rf >= 0) {
        legLen += vlen(sc.worldPos[rt] - sc.worldPos[rc]) + vlen(sc.worldPos[rc] - sc.worldPos[rf]);
        ++legCnt;
    }
    sl.scale = 1.0F;
    if ((clip.flags & kClipMetres) == 0 && lf >= 0) {
        const float h = vlen(sc.worldPos[pelvis] - sc.worldPos[lf]);
        if (h > 0.3F && h < 3.0F) {
            sl.scale = h * 1.08F;
        }
    } else if (clip.version >= 3 && legCnt > 0) {
        const float avg = legLen / static_cast<float>(legCnt);
        if (avg > 0.35F && avg < 1.5F) {
            sl.scale = mClamp(avg / 0.86F, 0.70F, 1.30F);
        }
    }

    V3 gamePalmN[2] = {};
    int32_t gameHand[2] = {-1, -1};
    if (clip.version >= 4) {
        const char *const names[2][4] = {
            {"SKEL_L_Finger11", "SKEL_L_Finger41", "SKEL_L_Finger21", "SKEL_L_Hand"},
            {"SKEL_R_Finger11", "SKEL_R_Finger41", "SKEL_R_Finger21", "SKEL_R_Hand"},
        };
        for (int32_t side = 0; side < 2; ++side) {
            const int32_t i1 = boneOf(names[side][0]);
            const int32_t p1 = boneOf(names[side][1]);
            const int32_t m1 = boneOf(names[side][2]);
            const int32_t h = boneOf(names[side][3]);
            gameHand[side] = h;
            if (i1 >= 0 && p1 >= 0 && m1 >= 0 && h >= 0) {
                const V3 pn = vcross(sc.worldPos[i1] - sc.worldPos[p1], sc.worldPos[m1] - sc.worldPos[h]);
                if (vlen(pn) > 1e-6F) {
                    gamePalmN[side] = vnorm(pn);
                }
            }
        }
    }

    Q restTurn[kMaxEntries];
    for (uint32_t e = 0; e < ne; ++e) {
        sl.axisFix[e] = {0.0F, 0.0F, 0.0F, 1.0F};
        sl.fingerMode[e] = 0;
        restTurn[e] = {0.0F, 0.0F, 0.0F, 1.0F};
        const ClipEntry &en = clip.entries[e];
        const int32_t b = sl.entryBone[e];
        if (b < 0) {
            sl.target[e] = {0.0F, 0.0F, 0.0F, 1.0F};
            continue;
        }
        const uint32_t mode = en.flags & kModeMask;
        if (clip.version >= 4) {
            Q al = {0.0F, 0.0F, 0.0F, 1.0F};
            if (mode == kAlignAxis && en.childEntry >= 0 && en.childEntry < static_cast<int32_t>(ne)) {
                const int32_t c = sl.entryBone[en.childEntry];
                const V3 t = qrot(sl.basis, en.dir);
                if (c >= 0 && vlen(t) > 0.5F) {
                    const V3 a = sc.worldPos[c] - sc.worldPos[b];
                    if (vlen(a) > 1e-4F) {
                        const V3 an = vnorm(a);
                        const V3 tn = vnorm(t);
                        al = qFromTo(an, tn);
                        int32_t side = -1;
                        for (int32_t sd = 0; sd < 2; ++sd) {
                            if (gameHand[sd] >= 0 && (b == gameHand[sd] || isAncestor(sc.parent, gameHand[sd], b))) {
                                side = sd;
                            }
                        }
                        if (side >= 0 && vlen(en.palm) > 0.5F && vlen(gamePalmN[side]) > 0.5F) {
                            const V3 np = qrot(al, gamePalmN[side]);
                            const V3 bn = vnorm(qrot(sl.basis, en.palm));
                            const V3 p = np - tn * vdot(np, tn);
                            const V3 r = bn - tn * vdot(bn, tn);
                            if (vlen(p) > 1e-4F && vlen(r) > 1e-4F) {
                                const V3 pu = vnorm(p);
                                const V3 ru = vnorm(r);
                                const float tw = mAtan2(vdot(vcross(pu, ru), tn), vdot(pu, ru));
                                const float sh = mSin(0.5F * tw);
                                al = qnorm(qmul({tn.x * sh, tn.y * sh, tn.z * sh, mCos(0.5F * tw)}, al));
                            }
                        }
                    }
                }
            } else if (mode == kAlignParent && en.parentEntry >= 0 && en.parentEntry < static_cast<int32_t>(ne)) {
                al = restTurn[en.parentEntry];
            }
            restTurn[e] = al;
            sl.target[e] = qnorm(qmul(al, sc.worldRot[b]));
            continue;
        }
        /* v3 RAGE bone-axis retarget */
        Q g = {0.0F, 0.0F, 0.0F, 1.0F};
        if (mode == kAlignAxis) {
            int32_t c = -1;
            int32_t ce = en.childEntry;
            for (int32_t guard = 0; ce >= 0 && ce < static_cast<int32_t>(ne) && guard < 32; ++guard) {
                const int32_t cb = sl.entryBone[ce];
                if (cb >= 0 && isAncestor(sc.parent, b, cb)) {
                    c = cb;
                    break;
                }
                ce = clip.entries[ce].childEntry;
            }
            bool have = false;
            if (c >= 0) {
                const V3 dw = sc.worldPos[c] - sc.worldPos[b];
                /* Skip tiny offset stubs such as SKEL_Spine_Root -> SKEL_Spine0 (1.2 cm), where the bone's
                 * short offset vector points sideways (+76.6 deg) and would twist the waist/jacket backwards. */
                if (vlen(dw) > 0.03F) {
                    const V3 l = vnorm(qrot(qconj(sc.worldRot[b]), dw));
                    const V3 d = vnorm(en.dir);
                    const float deg = mAcos(vdot(l, d)) * 57.29578F;
                    if (deg < 45.0F) {
                        g = {0.0F, 0.0F, 0.0F, 1.0F};
                    } else if (deg > 135.0F) {
                        g = {0.0F, 0.0F, 1.0F, 0.0F};
                    } else {
                        g = qFromTo(l, d);
                    }
                    have = true;
                }
            }
            if (!have && en.parentEntry >= 0 && en.parentEntry < static_cast<int32_t>(ne)) {
                g = sl.axisFix[en.parentEntry];
            }
            sl.axisFix[e] = g;
            sl.target[e] = qnorm(qmul(sl.basis, g));
        } else if (mode == kAlignChild && en.childEntry >= 0 && en.childEntry < static_cast<int32_t>(ne)) {
            const int32_t c = sl.entryBone[en.childEntry];
            if (c >= 0) {
                const V3 dg = vnorm(sc.worldPos[c] - sc.worldPos[b]);
                const V3 du = vnorm(qrot(sl.basis, en.dir));
                if (vlen(dg) > 0.5F && vlen(du) > 0.5F) {
                    g = qFromTo(dg, du);
                }
            }
            sl.axisFix[e] = g;
            sl.target[e] = qnorm(qmul(g, sc.worldRot[b]));
        } else if (mode == kAlignParent && en.parentEntry >= 0 && en.parentEntry < static_cast<int32_t>(ne)) {
            g = sl.axisFix[en.parentEntry];
            sl.axisFix[e] = g;
            sl.target[e] = qnorm(qmul(g, sc.worldRot[b]));
        } else {
            sl.target[e] = sc.worldRot[b];
        }
    }

    if (clip.version == 3) {
        const char *const sides[2] = {"L", "R"};
        for (int32_t si = 0; si < 2; ++si) {
            for (int32_t f = 0; f < 5; ++f) {
                for (int32_t k = 0; k < 4; ++k) {
                    char nm[32];
                    TextWriter(nm).append("SKEL_", sides[si], "_Finger", f, k);
                    const uint32_t tag = joaatLower(nm);
                    for (uint32_t e = 0; e < ne; ++e) {
                        const ClipEntry &en = clip.entries[e];
                        if (en.tag != tag || (en.flags & kModeMask) != kAlignAxis) {
                            continue;
                        }
                        const int32_t b = sl.entryBone[e];
                        const int32_t pe = en.parentEntry;
                        if (b < 0 || pe < 0 || pe >= static_cast<int32_t>(ne) || sl.entryBone[pe] != sc.parent[b]) {
                            break;
                        }
                        sl.fingerMode[e] = (k == 0 && f >= 1) ? 1 : (k >= 1 ? 2 : 0);
                        break;
                    }
                }
            }
        }
    }

    for (int32_t b = 0; b < n; ++b) {
        if (sc.boneToEntry[b] < 0) {
            continue;
        }
        for (int32_t x = b; x >= 0 && sc.parent[x] >= 0 && !sc.inWrite[x]; x = sc.parent[x]) {
            sc.inWrite[x] = 1;
        }
    }

    sl.writeCount = 0;
    for (int32_t b = 0; b < n && sl.writeCount < kMaxWriteBones; ++b) {
        if (!sc.inWrite[b]) {
            continue;
        }
        const int32_t wi = sl.writeCount++;
        sc.boneToWrite[b] = static_cast<int16_t>(wi);
        sl.writeBones[wi] = static_cast<int16_t>(b);
        sl.writeEntry[wi] = sc.boneToEntry[b];
        sl.writeBindRot[wi] = sc.bindRot[b];
        const int32_t p = sc.parent[b];
        sl.writeParentPos[wi] = p >= 0 ? sc.boneToWrite[p] : -1;
        sl.writeParentIsRoot[wi] = (p == 0) ? 1U : 0U;
        sl.writeParentWorld[wi] = p >= 0 ? sc.worldRot[p] : Q{0.0F, 0.0F, 0.0F, 1.0F};
    }

    /* Cache arm bone write indices & native forearm rest twist for v3 clavicle clamp / 1-DOF elbow hinge. */
    const char *const armSide[2] = {"L", "R"};
    int32_t armAnchors[2][4];
    for (int32_t s = 0; s < 2; ++s) {
        char nClav[24], nUp[24], nFa[24], nHd[24];
        TextWriter(nClav).append("SKEL_", armSide[s], "_Clavicle");
        TextWriter(nUp).append("SKEL_", armSide[s], "_UpperArm");
        TextWriter(nFa).append("SKEL_", armSide[s], "_Forearm");
        TextWriter(nHd).append("SKEL_", armSide[s], "_Hand");
        const int32_t bc = boneOf(nClav);
        const int32_t bu = boneOf(nUp);
        const int32_t bf = boneOf(nFa);
        const int32_t bh = boneOf(nHd);
        armAnchors[s][0] = bc;
        armAnchors[s][1] = bu;
        armAnchors[s][2] = bf;
        armAnchors[s][3] = bh;
        sl.armClavWi[s] = bc >= 0 ? sc.boneToWrite[bc] : -1;
        sl.armUpperWi[s] = bu >= 0 ? sc.boneToWrite[bu] : -1;
        sl.armForeWi[s] = bf >= 0 ? sc.boneToWrite[bf] : -1;
        sl.armHandWi[s] = bh >= 0 ? sc.boneToWrite[bh] : -1;
        sl.armRestTwist[s] = 0.0F;
        sl.armHingeOk[s] = 0U;
        if (bu >= 0 && bf >= 0 && sl.armUpperWi[s] >= 0 && sl.armForeWi[s] >= 0 && sc.parent[bf] == bu) {
            const Q bq = qnorm(sc.bindRot[bf]);
            const V3 fx = qrot(bq, {1.0F, 0.0F, 0.0F});
            const float rb = mAtan2(fx.y, fx.x);
            const Q rzInv = {0.0F, 0.0F, mSin(-0.5F * rb), mCos(-0.5F * rb)};
            Q rem = qnorm(qmul(rzInv, bq));
            if (rem.w < 0.0F) {
                rem = {-rem.x, -rem.y, -rem.z, -rem.w};
            }
            sl.armRestTwist[s] = 2.0F * mAtan2(rem.x, rem.w);
            sl.armHingeOk[s] = 1U;
        }
    }

    /* Collect unwritten grp[0] helper bones under clavicles/upperarms/forearms/hands (skip PH_ and IK_ attachments). */
    const uint32_t exclTags[4] = {
        joaatLower("PH_L_Hand"),
        joaatLower("PH_R_Hand"),
        joaatLower("IK_L_Hand"),
        joaatLower("IK_R_Hand"),
    };
    uint8_t exclSub[kMaxSkelBones];
    uint8_t inArmHlp[kMaxSkelBones];
    for (int32_t b = 0; b < n; ++b) {
        bool isExcl = false;
        for (int32_t k = 0; k < 4; ++k) {
            if (sc.tag[b] == exclTags[k]) {
                isExcl = true;
                break;
            }
        }
        exclSub[b] = isExcl ? 1U : 0U;
        inArmHlp[b] = 0U;
    }
    sl.helperCount = 0;
    sl.helperLiveStart = -1.0;
    for (int32_t b = 0; b < n; ++b) {
        const int32_t p = sc.parent[b];
        if (p >= 0 && p < n && exclSub[p] != 0U) {
            exclSub[b] = 1U;
        }
        if (exclSub[b] != 0U || sc.inWrite[b] != 0U) {
            continue;
        }
        bool underAnchor = p >= 0 && inArmHlp[p] != 0U;
        if (!underAnchor && p >= 0) {
            for (int32_t s = 0; s < 2 && !underAnchor; ++s) {
                for (int32_t k = 0; k < 4; ++k) {
                    if (p == armAnchors[s][k]) {
                        underAnchor = true;
                        break;
                    }
                }
            }
        }
        if (underAnchor) {
            inArmHlp[b] = 1U;
            if (sl.helperCount < kMaxArmHelpers) {
                const int32_t hi = sl.helperCount++;
                sl.helperBones[hi] = static_cast<int16_t>(b);
                sl.helperBindRot[hi] = sc.bindRot[b];
                sl.helperBindPos[hi] = sc.bindPos[b];
            }
        }
    }

    /* Cache 2-bone Foot IK indices & resting ground heights (matches VI-Emotes v2.0.1 pose_core.hpp). */
    const int32_t lto = boneOf("SKEL_L_Toe0");
    const int32_t rto = boneOf("SKEL_R_Toe0");
    const int32_t legB[2][4] = {{lt, lc, lf, lto}, {rt, rc, rf, rto}};
    sl.pelvisWi = pelvis >= 0 ? sc.boneToWrite[pelvis] : -1;
    sl.pelvisLocalPos = pelvis >= 0 ? sc.bindPos[pelvis] : V3{0.0F, 0.0F, 0.0F};
    sl.refAnkleZ = 0.0F;
    sl.refToeZ = 0.0F;
    sl.footIkOk = 0U;
    sl.hasToes = (lto >= 0 && rto >= 0) ? 1U : 0U;
    for (int32_t s = 0; s < 2; ++s) {
        for (int32_t k = 0; k < 4; ++k) {
            const int32_t b = legB[s][k];
            sl.legWi[s][k] = b >= 0 ? sc.boneToWrite[b] : -1;
            sl.legLocalPos[s][k] = b >= 0 ? sc.bindPos[b] : V3{0.0F, 0.0F, 0.0F};
        }
    }
    if (sl.pelvisWi >= 0 && lt >= 0 && lc >= 0 && lf >= 0 && rt >= 0 && rc >= 0 && rf >= 0 &&
        sc.parent[lc] == lt && sc.parent[lf] == lc && sc.parent[rc] == rt && sc.parent[rf] == rc &&
        sl.legWi[0][0] >= 0 && sl.legWi[0][1] >= 0 && sl.legWi[0][2] >= 0 &&
        sl.legWi[1][0] >= 0 && sl.legWi[1][1] >= 0 && sl.legWi[1][2] >= 0) {
        sl.refAnkleZ = mMin(sc.worldPos[lf].z, sc.worldPos[rf].z);
        sl.refToeZ = sl.hasToes != 0U ? mMin(sc.worldPos[lto].z, sc.worldPos[rto].z) : sl.refAnkleZ;
        sl.footIkOk = 1U;
    }

    /* Build root-to-hand FK chains for exact 3D Hand Contact IK in ped model space. */
    for (int32_t s = 0; s < 2; ++s) {
        sl.armChainCount[s] = 0;
        sl.armIkOk[s] = 0U;
        sl.hasHandModelPos[s] = 0U;
        const int32_t bu = armAnchors[s][1];
        const int32_t bf = armAnchors[s][2];
        const int32_t bh = armAnchors[s][3];
        if (bu < 0 || bf < 0 || bh < 0 || sc.parent[bf] != bu || sc.parent[bh] != bf ||
            sl.armUpperWi[s] < 0 || sl.armForeWi[s] < 0 || sl.armHandWi[s] < 0) {
            continue;
        }
        int32_t rev[kMaxArmChain];
        int32_t cnt = 0;
        bool ok = true;
        for (int32_t x = bh; x >= 0 && sc.parent[x] >= 0; x = sc.parent[x]) {
            if (cnt >= kMaxArmChain || sc.boneToWrite[x] < 0) {
                ok = false;
                break;
            }
            rev[cnt++] = x;
        }
        if (ok && cnt >= 3) {
            sl.armChainCount[s] = static_cast<int16_t>(cnt);
            for (int32_t k = 0; k < cnt; ++k) {
                const int32_t b = rev[cnt - 1 - k];
                sl.armChainWi[s][k] = sc.boneToWrite[b];
                sl.armChainBindPos[s][k] = sc.bindPos[b];
            }
            sl.armIkOk[s] = 1U;
        }
    }

    sl.grp0Count = grp0;
    sl.totalBones = total;
    releaseSpin(&gPrepLock);
    return sl.writeCount >= 8;
}

/* --- Frame read/write (PS5 stride-10 record format!) ----------------------------------------- */

bool readChannelIndex(const uint8_t *records, uint32_t maxBones, int32_t bone, uint32_t fieldOffset, uint32_t &outIdx) {
    if (bone < 0 || static_cast<uint32_t>(bone) >= maxBones) {
        return false;
    }
    uint16_t raw = 0;
    __builtin_memcpy(&raw, records + static_cast<uintptr_t>(bone) * kRecordStride + fieldOffset, 2);
    if ((raw & 0x8000U) != 0U) {
        return false;
    }
    const uint32_t idx = raw & 0x7fffU;
    if (idx == 0x7fffU || idx >= 0x7ff0U) {
        return false;
    }
    outIdx = idx;
    return true;
}

bool isSharedChannel(const uint8_t *records, uint32_t maxBones, uint32_t fieldOffset, uint32_t idx) {
    uint32_t readers = 0;
    for (uint32_t b = 0; b < maxBones; ++b) {
        uint16_t raw = 0;
        __builtin_memcpy(&raw, records + static_cast<uintptr_t>(b) * kRecordStride + fieldOffset, 2);
        if ((raw & 0x8000U) == 0U && (raw & 0x7fffU) == idx) {
            if (++readers > 1U) {
                return true;
            }
        }
    }
    return false;
}

bool isValidFloat4(const float *p) {
    /* Game writes 0xFFFFFFFF (NaN) for untouched channels. */
    uint32_t w = 0;
    __builtin_memcpy(&w, p, 4);
    return w != 0xffffffffU;
}

void applyPose(SlotState &sl, uintptr_t state, float *frame, const uint8_t *records, bool isPosePass) {
    const int32_t clipIdx = sl.clipSlot;
    if (clipIdx < 0 || clipIdx >= kMaxClips || !gClips[clipIdx].valid) {
        return;
    }
    const DecodedClip &clip = gClips[clipIdx];

    if (sl.prepState == 0) {
        if (prepareSlot(sl, clip, state)) {
            sl.prepState = 1;
        } else {
            sl.prepState = 2;
            __atomic_add_fetch(&gDebugPrepFail, 1U, __ATOMIC_RELAXED);
            return;
        }
    }
    if (sl.prepState != 1) {
        return;
    }
    /* Guard against dynamic skeleton swap. */
    const uint32_t curGrp0 = *reinterpret_cast<const uint32_t *>(state + 0x1d0);
    if (curGrp0 != sl.grp0Count) {
        sl.prepState = 0;
        return;
    }

    const double tNow = gClockSeconds;
    float w = 1.0F;
    if (sl.blendIn > 0.001F) {
        w = mClamp(static_cast<float>((tNow - sl.tStart) / sl.blendIn), 0.0F, 1.0F);
    }
    if (sl.tStop > 0.0) {
        const float out = 1.0F - mClamp(static_cast<float>((tNow - sl.tStop) / kBlendOutSeconds), 0.0F, 1.0F);
        w = mMin(w, out);
        if (out <= 0.001F) {
            sl.active = 0;
            return;
        }
    }
    if (w <= 0.001F) {
        return;
    }

    /* Only skip repeated cloth_job passes when `frame` STILL holds our exact marker pose; never skip
     * crmtMotionTree::Evaluate post-call or eval_pose at full weight, so cloth never simulates an idle frame. */
    const bool allowDedup = !isPosePass || w < 0.999F;
    if (allowDedup && sl.lastFrame == reinterpret_cast<uintptr_t>(frame) && (tNow - sl.lastTime) < 0.008 &&
        sl.lastMarkerIdx >= 0) {
        uint32_t curBits[4] = {};
        __builtin_memcpy(curBits, frame + sl.lastMarkerIdx, 16);
        if (curBits[0] == sl.lastMarkerBits[0] && curBits[1] == sl.lastMarkerBits[1] &&
            curBits[2] == sl.lastMarkerBits[2] && curBits[3] == sl.lastMarkerBits[3]) {
            return;
        }
    }

    const uint32_t maxBones = *reinterpret_cast<const uint32_t *>(state + 0x1d4);

    /* Read live SKEL_ROOT rotation from frame when present so turning/spinning never tilts the emote body. */
    Q liveRootRot = {0.0F, 0.0F, 0.0F, 1.0F};
    bool haveLiveRoot = false;
    uint32_t rootRotIdx = 0;
    if (readChannelIndex(records, maxBones, 0, 2, rootRotIdx)) {
        const float *const rf = frame + rootRotIdx;
        if (isValidFloat4(rf)) {
            liveRootRot = qnorm({rf[0], rf[1], rf[2], rf[3]});
            haveLiveRoot = true;
        }
    }

    V3 off = {};
    Q samples[kMaxEntries];
    sampleClip(clip, static_cast<float>(mMax(0.0, tNow - sl.tStart)), off, samples);

    Q world[kMaxWriteBones];
    Q outRot[kMaxWriteBones];
    uint32_t rotChannels[kMaxWriteBones];
    uint8_t writable[kMaxWriteBones];
    const Q bc = qconj(sl.basis);

    auto parentWorldOf = [&](int32_t pwi, int32_t wi) -> Q {
        return pwi >= 0 ? world[pwi] : ((haveLiveRoot && sl.writeParentIsRoot[wi] != 0U) ? liveRootRot : sl.writeParentWorld[wi]);
    };

    for (int32_t wi = 0; wi < sl.writeCount; ++wi) {
        const int32_t b = sl.writeBones[wi];
        const Q pw = parentWorldOf(sl.writeParentPos[wi], wi);
        uint32_t rotIdx = 0;
        const bool hasTrack = readChannelIndex(records, maxBones, b, 2, rotIdx) && isValidFloat4(frame + rotIdx);
        const bool canWrite = hasTrack && !isSharedChannel(records, maxBones, 2, rotIdx);
        rotChannels[wi] = rotIdx;
        writable[wi] = canWrite ? 1U : 0U;
        if (!canWrite) {
            Q actual = sl.writeBindRot[wi];
            if (hasTrack) {
                const float *const rf = frame + rotIdx;
                actual = qnorm({rf[0], rf[1], rf[2], rf[3]});
            }
            world[wi] = qnorm(qmul(pw, actual));
            outRot[wi] = actual;
            continue;
        }
        const int32_t e = sl.writeEntry[wi];
        Q bw;
        if (e >= 0) {
            const uint8_t fm = sl.fingerMode[e];
            if (fm == 1) {
                bw = qnorm(qmul(pw, sl.writeBindRot[wi]));
            } else if (fm == 2) {
                const int32_t pe = clip.entries[e].parentEntry;
                if (pe >= 0 && pe < static_cast<int32_t>(clip.entryCount)) {
                    const Q lc =
                        qmul(qmul(qconj(sl.axisFix[pe]), qmul(qconj(samples[pe]), samples[e])), sl.axisFix[e]);
                    bw = qnorm(qmul(pw, lc));
                } else {
                    const Q d = qmul(qmul(sl.basis, samples[e]), bc);
                    bw = qnorm(qmul(d, sl.target[e]));
                }
            } else {
                const Q d = qmul(qmul(sl.basis, samples[e]), bc);
                bw = qnorm(qmul(d, sl.target[e]));
            }
        } else {
            bw = qnorm(qmul(pw, sl.writeBindRot[wi]));
        }
        world[wi] = bw;
        Q lq = qnorm(qmul(qconj(pw), bw));
        if (qdot(lq, sl.writeBindRot[wi]) < 0.0F) {
            lq = {-lq.x, -lq.y, -lq.z, -lq.w};
        }
        outRot[wi] = lq;
    }

    /* Optional v3 clavicle shrug soft-clamp & 1-DOF +Z elbow hinge (off by default, matching VI-Emotes v2.0.1). */
    const bool useHinge = __atomic_load_n(&gUseElbowHinge, __ATOMIC_RELAXED) != 0U;
    const bool useClav = __atomic_load_n(&gUseClavicleClamp, __ATOMIC_RELAXED) != 0U;
    if (clip.version >= 3 && (useHinge || useClav)) {
        auto axisAngle = [](V3 ax, float rad) -> Q {
            const float h = 0.5F * rad;
            const float sh = mSin(h);
            return qnorm({ax.x * sh, ax.y * sh, ax.z * sh, mCos(h)});
        };
        for (int32_t s = 0; s < 2; ++s) {
            if (sl.armHingeOk[s] == 0U) {
                continue;
            }
            const int32_t wiU = sl.armUpperWi[s];
            const int32_t wiF = sl.armForeWi[s];
            const int32_t wiH = sl.armHandWi[s];
            if (wiU < 0 || wiF < 0 || writable[wiU] == 0U || writable[wiF] == 0U) {
                continue;
            }
            const Q wUa = world[wiU];
            const Q wFa = world[wiF];
            const bool hasRealFa = mAbs(sl.armRestTwist[s]) > 0.01F;
            const float restTw = hasRealFa ? sl.armRestTwist[s] : (s == 0 ? 0.1361357F : -0.1361357F);
            float fixW = 1.0F;
            if (!hasRealFa) {
                const Q rawLq = qnorm(qmul(qconj(wUa), wFa));
                const V3 rawFx = qrot(rawLq, {1.0F, 0.0F, 0.0F});
                const float rawBend = mAtan2(rawFx.y, rawFx.x);
                const float rawOffZ = mAbs(mAtan2(rawFx.z, mSqrt(mMax(0.0F, 1.0F - rawFx.z * rawFx.z))));
                const Q rawRzInv = {0.0F, 0.0F, mSin(-0.5F * rawBend), mCos(-0.5F * rawBend)};
                Q rawRem = qnorm(qmul(rawRzInv, rawLq));
                if (rawRem.w < 0.0F) {
                    rawRem = {-rawRem.x, -rawRem.y, -rawRem.z, -rawRem.w};
                }
                const float rawTw = 2.0F * mAtan2(rawRem.x, rawRem.w);
                const float twErr = mAbs(rawTw - restTw);
                const float wOff = mClamp((rawOffZ - 0.14F) / 0.14F, 0.0F, 1.0F);
                const float wTw = mClamp((twErr - 0.21F) / 0.18F, 0.0F, 1.0F);
                const float wHyp = mClamp((-rawBend - 0.07F) / 0.10F, 0.0F, 1.0F);
                fixW = mMax(wOff, mMax(wTw, wHyp));
            }
            const int32_t wiC = sl.armClavWi[s];
            if (useClav && wiC >= 0 && writable[wiC] != 0U && hasRealFa) {
                const Q bqC = qnorm(sl.writeBindRot[wiC]);
                Q dq = qnorm(qmul(qconj(bqC), outRot[wiC]));
                if (dq.w < 0.0F) {
                    dq = {-dq.x, -dq.y, -dq.z, -dq.w};
                }
                const float th = 2.0F * mAcos(mClamp(dq.w, 0.0F, 1.0F));
                constexpr float kKnee = 0.2618F; /* 15 deg */
                if (th > kKnee) {
                    const float thOut = kKnee + 0.30F * mTanh((th - kKnee) / 0.42F); /* smooth cap ~32 deg */
                    const float slen = mSqrt(mMax(0.0F, 1.0F - dq.w * dq.w));
                    if (slen > 1e-5F) {
                        const float sh = mSin(0.5F * thOut) / slen;
                        const Q dqC = {dq.x * sh, dq.y * sh, dq.z * sh, mCos(0.5F * thOut)};
                        Q lqC = qnorm(qmul(bqC, dqC));
                        if (qdot(lqC, sl.writeBindRot[wiC]) < 0.0F) {
                            lqC = {-lqC.x, -lqC.y, -lqC.z, -lqC.w};
                        }
                        outRot[wiC] = lqC;
                        world[wiC] = qnorm(qmul(parentWorldOf(sl.writeParentPos[wiC], wiC), lqC));
                        Q lqU = qnorm(qmul(qconj(parentWorldOf(sl.writeParentPos[wiU], wiU)), world[wiU]));
                        if (qdot(lqU, sl.writeBindRot[wiU]) < 0.0F) {
                            lqU = {-lqU.x, -lqU.y, -lqU.z, -lqU.w};
                        }
                        outRot[wiU] = lqU;
                    }
                }
            }
            if (!useHinge || fixW <= 1e-4F) {
                continue;
            }
            const V3 u = vnorm(qrot(wUa, {1.0F, 0.0F, 0.0F}));
            const V3 f = vnorm(qrot(wFa, {1.0F, 0.0F, 0.0F}));
            if (vlen(u) < 0.5F || vlen(f) < 0.5F) {
                continue;
            }
            const float bDeg = mAcos(mClamp(vdot(u, f), -1.0F, 1.0F)) * 57.29578F;
            V3 zOrig = qrot(wUa, {0.0F, 0.0F, 1.0F});
            zOrig = vnorm(zOrig - u * vdot(zOrig, u));
            if (vlen(zOrig) < 0.5F) {
                zOrig = vnorm(vcross(u, {0.0F, 1.0F, 0.0F}));
            }
            V3 zHinge = zOrig;
            float bend = 0.0F;
            const V3 c = vcross(u, f);
            const float cl = vlen(c);
            if (cl > 1e-4F) {
                const V3 zPlane = c * (1.0F / cl);
                const float dp = vdot(zOrig, zPlane);
                if (bDeg >= 15.0F || dp >= 0.0F) {
                    const float tB = dp >= 0.0F ? mClamp((bDeg - 3.0F) / 12.0F, 0.0F, 1.0F)
                                                : mClamp((bDeg - 12.0F) / 20.0F, 0.0F, 1.0F);
                    const float alpha = tB * tB * (3.0F - 2.0F * tB);
                    const float ang = mAtan2(vdot(vcross(zOrig, zPlane), u), mClamp(dp, -1.0F, 1.0F));
                    zHinge = vnorm(qrot(axisAngle(u, ang * alpha), zOrig));
                    const V3 yH = vnorm(vcross(zHinge, u));
                    bend = mClamp(mAtan2(vdot(f, yH), vdot(f, u)), 0.0F, 2.70526F);
                }
            }
            const V3 yHinge = vnorm(vcross(zHinge, u));
            if (vlen(yHinge) < 0.5F) {
                continue;
            }
            Q wUaClean = qFromColumns(u, yHinge, zHinge);
            if (qdot(wUaClean, wUa) < 0.0F) {
                wUaClean = {-wUaClean.x, -wUaClean.y, -wUaClean.z, -wUaClean.w};
            }
            Q wFaClean = qnorm(qmul(wUaClean, qmul(axisAngle({0.0F, 0.0F, 1.0F}, bend), axisAngle({1.0F, 0.0F, 0.0F}, restTw))));
            if (qdot(wFaClean, wFa) < 0.0F) {
                wFaClean = {-wFaClean.x, -wFaClean.y, -wFaClean.z, -wFaClean.w};
            }
            world[wiU] = fixW >= 0.999F ? wUaClean : qslerp(wUa, wUaClean, fixW);
            world[wiF] = fixW >= 0.999F ? wFaClean : qslerp(wFa, wFaClean, fixW);
            auto writeLocal = [&](int32_t wi) {
                const Q pw = parentWorldOf(sl.writeParentPos[wi], wi);
                Q lq = qnorm(qmul(qconj(pw), world[wi]));
                if (qdot(lq, sl.writeBindRot[wi]) < 0.0F) {
                    lq = {-lq.x, -lq.y, -lq.z, -lq.w};
                }
                outRot[wi] = lq;
            };
            writeLocal(wiU);
            writeLocal(wiF);
            if (wiH >= 0 && writable[wiH] != 0U && sl.writeParentPos[wiH] == wiF) {
                writeLocal(wiH);
            }
        }
    }

    /* 2-bone Foot IK (VI-Emotes v2.0.1): pins planted/sinking feet onto the floor plane by bending the knee
     * smoothly while keeping the foot's world orientation intact. */
    const V3 scaledOff = qrot(sl.basis, off * sl.scale);
    if (__atomic_load_n(&gUseFootIk, __ATOMIC_RELAXED) != 0U && sl.footIkOk != 0U && (clip.flags & kClipMetres) != 0U) {
        const Q pRoot = haveLiveRoot && sl.writeParentIsRoot[sl.pelvisWi] != 0U ? liveRootRot : sl.writeParentWorld[sl.pelvisWi];
        const V3 pelPos = qrot(pRoot, sl.pelvisLocalPos) + scaledOff;
        const V3 upAxis = {0.0F, 0.0F, 1.0F};
        constexpr float kPin = 0.03F;
        constexpr float kFree = 0.07F;
        constexpr float kMaxLift = 0.10F;
        constexpr float kMaxDrop = 0.06F;
        for (int32_t s = 0; s < 2; ++s) {
            const int32_t wt = sl.legWi[s][0];
            const int32_t wc = sl.legWi[s][1];
            const int32_t wf = sl.legWi[s][2];
            const int32_t wto = sl.legWi[s][3];
            if (wt < 0 || wc < 0 || wf < 0 || writable[wt] == 0U || writable[wc] == 0U) {
                continue;
            }
            const V3 pHip = pelPos + qrot(world[sl.pelvisWi], sl.legLocalPos[s][0]);
            const V3 pKnee = pHip + qrot(world[wt], sl.legLocalPos[s][1]);
            const V3 pFoot = pKnee + qrot(world[wc], sl.legLocalPos[s][2]);
            float c = pFoot.z - sl.refAnkleZ;
            if (sl.hasToes != 0U && wto >= 0) {
                const V3 pToe = pFoot + qrot(world[wf], sl.legLocalPos[s][3]);
                c = mMin(c, pToe.z - sl.refToeZ);
            }
            float lift = 0.0F;
            if (c <= kPin) {
                lift = -c;
            } else if (c < kFree) {
                const float u = (c - kPin) / (kFree - kPin);
                lift = -c * (1.0F - u * u * (3.0F - 2.0F * u));
            }
            lift = mClamp(lift, -kMaxDrop, kMaxLift);
            if (mAbs(lift) < 1e-4F) {
                continue;
            }
            const V3 pE = pKnee - pHip;
            const V3 pW = pFoot - pHip;
            const float l1 = vlen(pE);
            const float l2 = vlen(pW - pE);
            const float wLen = vlen(pW);
            if (l1 < 0.05F || l2 < 0.05F || wLen < 1e-3F) {
                continue;
            }
            V3 ikT = pW + upAxis * lift;
            float dT = vlen(ikT);
            const float dMin = mAbs(l1 - l2) + 0.03F;
            const float dMax = (l1 + l2) * 0.995F;
            if (dT > dMax) {
                ikT = ikT * (dMax / dT);
                dT = dMax;
            } else if (dT < dMin) {
                ikT = ikT * (dMin / dT);
                dT = dMin;
            }
            const V3 tDir = ikT * (1.0F / dT);
            const Q qAim = qFromTo(pW * (1.0F / wLen), tDir);
            const V3 eHint = qrot(qAim, pE);
            const V3 pVec = eHint - tDir * vdot(eHint, tDir);
            if (vlen(pVec) < 1e-3F) {
                continue;
            }
            const V3 pDir = vnorm(pVec);
            const float cosA = mClamp((l1 * l1 + dT * dT - l2 * l2) / (2.0F * l1 * dT), -1.0F, 1.0F);
            const float sinA = mSqrt(mMax(0.0F, 1.0F - cosA * cosA));
            const V3 uOld = pE * (1.0F / l1);
            const V3 fOld = (pW - pE) * (1.0F / l2);
            const V3 uNew = vnorm(tDir * cosA + pDir * sinA);
            const V3 fNew = vnorm(ikT - uNew * l1);
            if (vlen(uNew) < 0.5F || vlen(fNew) < 0.5F) {
                continue;
            }
            const Q du = qFromTo(uOld, uNew);
            const Q df = qFromTo(vnorm(qrot(du, fOld)), fNew);
            const Q wFoot = world[wf];
            world[wt] = qnorm(qmul(du, world[wt]));
            world[wc] = qnorm(qmul(df, qmul(du, world[wc])));
            world[wf] = wFoot;
            auto setLegLocal = [&](int32_t wi) {
                const Q pw = parentWorldOf(sl.writeParentPos[wi], wi);
                Q lq = qnorm(qmul(qconj(pw), world[wi]));
                if (qdot(lq, sl.writeBindRot[wi]) < 0.0F) {
                    lq = {-lq.x, -lq.y, -lq.z, -lq.w};
                }
                outRot[wi] = lq;
            };
            setLegLocal(wt);
            setLegLocal(wc);
            if (writable[wf] != 0U) {
                setLegLocal(wf);
            }
        }
    }

    /* 3D Hand Contact IK (2-bone law-of-cosines arm IK for group touch windows: bearhug, highfive, fistbump, etc.). */
    for (int32_t s = 0; s < 2; ++s) {
        if (sl.armIkOk[s] == 0U) {
            continue;
        }
        const int32_t cnt = sl.armChainCount[s];
        const int32_t wu = sl.armUpperWi[s];
        const int32_t wf = sl.armForeWi[s];
        const int32_t wh = sl.armHandWi[s];
        /* Compute model-space shoulder, elbow, and hand positions from the live animated chain. */
        const Q rootQ = haveLiveRoot && sl.writeParentIsRoot[sl.armChainWi[s][0]] != 0U
                            ? liveRootRot
                            : sl.writeParentWorld[sl.armChainWi[s][0]];
        V3 pos = qrot(rootQ, sl.armChainBindPos[s][0]);
        if (sl.armChainWi[s][0] == sl.pelvisWi) {
            pos = pos + scaledOff;
        }
        V3 pSh = {};
        V3 pEl = {};
        V3 pHa = {};
        for (int32_t k = 1; k < cnt; ++k) {
            const int32_t prevWi = sl.armChainWi[s][k - 1];
            const int32_t curWi = sl.armChainWi[s][k];
            pos = pos + qrot(world[prevWi], sl.armChainBindPos[s][k]);
            if (curWi == wu) {
                pSh = pos;
            } else if (curWi == wf) {
                pEl = pos;
            } else if (curWi == wh) {
                pHa = pos;
            }
        }
        sl.lastHandModelPos[s] = pHa;
        sl.hasHandModelPos[s] = 1U;

        if (__atomic_load_n(&sl.handIkEnabled[s], __ATOMIC_RELAXED) == 0U || writable[wu] == 0U || writable[wf] == 0U) {
            continue;
        }
        const float iw = mClamp(sl.handIkWeight[s], 0.0F, 1.0F);
        if (iw <= 0.01F) {
            continue;
        }
        const V3 wantHand = {sl.handIkTarget[s][0], sl.handIkTarget[s][1], sl.handIkTarget[s][2]};
        const V3 pE = pEl - pSh;
        const V3 pW = pHa - pSh;
        const float l1 = vlen(pE);
        const float l2 = vlen(pW - pE);
        const float wLen = vlen(pW);
        if (l1 < 0.05F || l2 < 0.05F || wLen < 1e-3F) {
            continue;
        }
        V3 ikT = pW + (wantHand - pHa) * iw;
        float dT = vlen(ikT);
        const float dMin = mAbs(l1 - l2) + 0.04F;
        const float dMax = (l1 + l2) * 0.992F;
        if (dT > dMax) {
            ikT = ikT * (dMax / dT);
            dT = dMax;
        } else if (dT < dMin) {
            ikT = ikT * (dMin / dT);
            dT = dMin;
        }
        const V3 tDir = ikT * (1.0F / dT);
        const Q qAim = qFromTo(pW * (1.0F / wLen), tDir);
        const V3 eHint = qrot(qAim, pE);
        const V3 pVec = eHint - tDir * vdot(eHint, tDir);
        if (vlen(pVec) < 1e-3F) {
            continue;
        }
        const V3 pDir = vnorm(pVec);
        const float cosA = mClamp((l1 * l1 + dT * dT - l2 * l2) / (2.0F * l1 * dT), -1.0F, 1.0F);
        const float sinA = mSqrt(mMax(0.0F, 1.0F - cosA * cosA));
        const V3 uOld = pE * (1.0F / l1);
        const V3 fOld = (pW - pE) * (1.0F / l2);
        const V3 uNew = vnorm(tDir * cosA + pDir * sinA);
        const V3 fNew = vnorm(ikT - uNew * l1);
        if (vlen(uNew) < 0.5F || vlen(fNew) < 0.5F) {
            continue;
        }
        const Q du = qFromTo(uOld, uNew);
        const Q df = qFromTo(vnorm(qrot(du, fOld)), fNew);
        const Q wHand = world[wh];
        world[wu] = qnorm(qmul(du, world[wu]));
        world[wf] = qnorm(qmul(df, qmul(du, world[wf])));
        world[wh] = wHand;
        auto setArmLocal = [&](int32_t wi) {
            const Q pw = parentWorldOf(sl.writeParentPos[wi], wi);
            Q lq = qnorm(qmul(qconj(pw), world[wi]));
            if (qdot(lq, sl.writeBindRot[wi]) < 0.0F) {
                lq = {-lq.x, -lq.y, -lq.z, -lq.w};
            }
            outRot[wi] = lq;
        };
        setArmLocal(wu);
        setArmLocal(wf);
        if (writable[wh] != 0U) {
            setArmLocal(wh);
        }
    }

    bool wroteMarker = false;
    for (int32_t wi = 0; wi < sl.writeCount; ++wi) {
        if (writable[wi] == 0U) {
            continue;
        }
        float *const dst = frame + rotChannels[wi];
        Q lq = outRot[wi];
        if (w < 0.999F) {
            const Q cur = qnorm({dst[0], dst[1], dst[2], dst[3]});
            lq = qslerp(cur, lq, w);
        }
        dst[0] = lq.x;
        dst[1] = lq.y;
        dst[2] = lq.z;
        dst[3] = lq.w;
        if (!wroteMarker) {
            sl.lastMarkerIdx = static_cast<int32_t>(rotChannels[wi]);
            __builtin_memcpy(sl.lastMarkerBits, dst, 16);
            wroteMarker = true;
        }
    }

    /* Guard unwritten arm/shoulder helper bones (0 = live, 1 = guard [default], 2 = pin to bind) on both
     * eval_pose and cloth_job so sleeves collide against the exact same arm geometry that eval_pose skins. */
    const uint32_t hlpMode = __atomic_load_n(&gHelperResetMode, __ATOMIC_RELAXED);
    if (hlpMode != 0U && sl.helperCount > 0) {
        const bool guard = hlpMode == 1U;
        float fw = 1.0F;
        if (guard) {
            if (sl.tStop == 0.0 && w < 0.999F) {
                sl.helperLiveStart = -1.0;
                fw = 1.0F;
            } else if (sl.helperLiveStart < 0.0) {
                if (sl.tStop == 0.0) {
                    sl.helperLiveStart = tNow;
                }
                fw = 1.0F;
            } else {
                const float u = mClamp(static_cast<float>((tNow - sl.helperLiveStart) / kHelperFadeInSeconds), 0.0F, 1.0F);
                fw = 1.0F - u * u * (3.0F - 2.0F * u);
            }
        }
        for (int32_t hi = 0; hi < sl.helperCount; ++hi) {
            const int32_t hb = sl.helperBones[hi];
            uint32_t rch = 0;
            if (readChannelIndex(records, maxBones, hb, 2, rch) && !isSharedChannel(records, maxBones, 2, rch)) {
                float *const dst = frame + rch;
                if (isValidFloat4(dst)) {
                    const Q bq = qnorm(sl.helperBindRot[hi]);
                    const Q lq = qnorm({dst[0], dst[1], dst[2], dst[3]});
                    const float deg = 2.0F * mAcos(mClamp(mAbs(qdot(lq, bq)), 0.0F, 1.0F)) * 57.29578F;
                    if (deg > kHelperMaxDeg || fw > 1e-4F) {
                        Q lim = (deg > kHelperMaxDeg && deg > 1e-3F) ? qslerp(bq, lq, kHelperMaxDeg / deg) : lq;
                        if (fw > 1e-4F) {
                            lim = qslerp(lim, bq, fw);
                        }
                        if (w < 0.999F) {
                            lim = qslerp(lq, lim, w);
                        }
                        dst[0] = lim.x;
                        dst[1] = lim.y;
                        dst[2] = lim.z;
                        dst[3] = lim.w;
                    }
                }
            }
            uint32_t pch = 0;
            if (readChannelIndex(records, maxBones, hb, 0, pch) && !isSharedChannel(records, maxBones, 0, pch)) {
                float *const dst = frame + pch;
                if (isValidFloat4(dst)) {
                    const V3 bp = sl.helperBindPos[hi];
                    const V3 d = {dst[0] - bp.x, dst[1] - bp.y, dst[2] - bp.z};
                    const float dm = vlen(d);
                    if (dm > kHelperMaxM || fw > 1e-4F) {
                        const float keep = ((dm > kHelperMaxM && dm > 1e-6F) ? (kHelperMaxM / dm) : 1.0F) * (1.0F - fw);
                        const V3 lim = bp + d * keep;
                        if (w < 0.999F) {
                            dst[0] += (lim.x - dst[0]) * w;
                            dst[1] += (lim.y - dst[1]) * w;
                            dst[2] += (lim.z - dst[2]) * w;
                        } else {
                            dst[0] = lim.x;
                            dst[1] = lim.y;
                            dst[2] = lim.z;
                        }
                    }
                }
            }
        }
    }

    /* Root/pelvis vertical & sway translation offset (converted into the parent bone's local space). */
    for (int32_t oi = 0; oi < sl.offsetCount; ++oi) {
        const int32_t b = sl.offsetBones[oi];
        uint32_t posIdx = 0;
        if (!readChannelIndex(records, maxBones, b, 0, posIdx) || isSharedChannel(records, maxBones, 0, posIdx)) {
            continue;
        }
        float *const dst = frame + posIdx;
        if (!isValidFloat4(dst)) {
            continue;
        }
        const V3 localOff = qrot(qconj(sl.offsetParentWorld[oi]), scaledOff);
        const V3 want = sl.offsetBase[oi] + localOff;
        if (w < 0.999F) {
            dst[0] += (want.x - dst[0]) * w;
            dst[1] += (want.y - dst[1]) * w;
            dst[2] += (want.z - dst[2]) * w;
        } else {
            dst[0] = want.x;
            dst[1] = want.y;
            dst[2] = want.z;
        }
    }

    sl.lastFrame = reinterpret_cast<uintptr_t>(frame);
    sl.lastTime = tNow;
    __atomic_add_fetch(&gDebugHits, 1U, __ATOMIC_RELAXED);
}

/* --- CodeHook routine (shared by pose_job & fast_pose_job!) ---------------------------------- */

CodeHook::Next onPoseJob(Registers &regs) {
    const uintptr_t job = static_cast<uintptr_t>(regs.rdi);
    if (!isReadablePtr(job, 0x40)) {
        return CodeHook::Next::GoOn;
    }
    const uintptr_t framePtr = *reinterpret_cast<const uintptr_t *>(job + 0x28);
    const uintptr_t state = *reinterpret_cast<const uintptr_t *>(job + 0x30);
    const uintptr_t recordsPtr = *reinterpret_cast<const uintptr_t *>(job + 0x38);
    if (state < 0x100000ULL || framePtr < 0x100000ULL || recordsPtr < 0x100000ULL) {
        return CodeHook::Next::GoOn;
    }
    for (int32_t i = 0; i < maxSlots; ++i) {
        SlotState &sl = gSlots[i];
        if (!sl.active || sl.state != state) {
            continue;
        }
        acquireSpin(&sl.lock);
        if (sl.active && sl.state == state) {
            applyPose(sl, state, reinterpret_cast<float *>(framePtr), reinterpret_cast<const uint8_t *>(recordsPtr), true);
        }
        releaseSpin(&sl.lock);
        break;
    }
    return CodeHook::Next::GoOn;
}

uint64_t recHolderSig(uint64_t fSig, uint64_t sSig) {
    /* Exact hash verified in PS5 cloth_job rec_holder helper (0x2315c260). */
    constexpr uint64_t kSeed = 0x651e95c4d06fbfb1ULL;
    constexpr uint64_t kMul = 0x9ddfea08eb382d69ULL;
    uint64_t d = (kSeed + fSig) ^ sSig;
    d *= kMul;
    d = sSig ^ d ^ (d >> 47);
    d *= kMul;
    d ^= (d >> 47);
    d *= kMul;
    return d;
}

CodeHook::Next onClothJob(Registers &regs) {
    if (!areKnown(needs<menu::addresses::skelCompIdx>)) {
        return CodeHook::Next::GoOn;
    }
    const uintptr_t job = static_cast<uintptr_t>(regs.rdi);
    if (!isReadablePtr(job, 0x48)) {
        return CodeHook::Next::GoOn;
    }
    const uintptr_t framePtr = *reinterpret_cast<const uintptr_t *>(job + 0x28);
    const uintptr_t frameDesc = *reinterpret_cast<const uintptr_t *>(job + 0x30);
    const uintptr_t owner = *reinterpret_cast<const uintptr_t *>(job + 0x38);
    if (framePtr < 0x100000ULL || !isReadablePtr(frameDesc, 0x38) || !isReadablePtr(owner, 0xa0)) {
        return CodeHook::Next::GoOn;
    }
    const uintptr_t compContainer = *reinterpret_cast<const uintptr_t *>(owner + 0x98);
    if (!isReadablePtr(compContainer, 0x100)) {
        return CodeHook::Next::GoOn;
    }
    const uint8_t skelCompId = *reinterpret_cast<const uint8_t *>(menu::addresses::skelCompIdx.get());
    const uint8_t slotIdx = *reinterpret_cast<const uint8_t *>(compContainer + 0xc0 + skelCompId);
    if (slotIdx == 0xffU) {
        return CodeHook::Next::GoOn;
    }
    const uintptr_t skelComp = *reinterpret_cast<const uintptr_t *>(compContainer + 0x10 + static_cast<uintptr_t>(slotIdx) * 8U);
    if (!isReadablePtr(skelComp, 0x68)) {
        return CodeHook::Next::GoOn;
    }
    const uintptr_t state = *reinterpret_cast<const uintptr_t *>(skelComp + 0x60);
    if (!isReadablePtr(state, 0x1d8)) {
        return CodeHook::Next::GoOn;
    }
    const uintptr_t recHolder = *reinterpret_cast<const uintptr_t *>(owner + 0x88);
    if (!isReadablePtr(recHolder, 0x20 + kRecordStride * 16U)) {
        return CodeHook::Next::GoOn;
    }
    const uint64_t fSig = *reinterpret_cast<const uint64_t *>(frameDesc + 0x28);
    const uint64_t sSig = *reinterpret_cast<const uint64_t *>(state + 0x1b8);
    if (*reinterpret_cast<const uint64_t *>(recHolder) != recHolderSig(fSig, sSig)) {
        return CodeHook::Next::GoOn;
    }
    const uintptr_t solverPtr = *reinterpret_cast<const uintptr_t *>(job + 0x40);
    const uintptr_t recordsPtr = recHolder + 0x20;
    for (int32_t i = 0; i < maxSlots; ++i) {
        SlotState &sl = gSlots[i];
        if (!sl.active || sl.state != state) {
            continue;
        }
        acquireSpin(&sl.lock);
        if (sl.active && sl.state == state) {
            if (sl.clothResetState == 1U) {
                if (isReadablePtr(sl.clothResetSolver, 0x208)) {
                    auto *const sBytes = reinterpret_cast<uint8_t *>(sl.clothResetSolver);
                    sBytes[0x207] = static_cast<uint8_t>(sBytes[0x207] & ~0x10U);
                }
                sl.clothResetSolver = 0;
                sl.clothResetState = 2U;
            }
            applyPose(sl, state, reinterpret_cast<float *>(framePtr), reinterpret_cast<const uint8_t *>(recordsPtr), false);
            if (sl.clothResetState == 0U && sl.prepState == 1 && sl.tStop == 0.0 &&
                (gClockSeconds - sl.tStart) >= static_cast<double>(sl.blendIn)) {
                const int32_t ci = sl.clipSlot;
                const bool shortLoop = ci >= 0 && ci < kMaxClips && gClips[ci].valid && gClips[ci].loop &&
                                       gClips[ci].fps > 0.0F && gClips[ci].frames > gClips[ci].loopStart &&
                                       static_cast<float>(gClips[ci].frames - gClips[ci].loopStart) < gClips[ci].fps * 0.7F;
                if (shortLoop) {
                    sl.clothResetState = 2U;
                } else if (isReadablePtr(solverPtr, 0x208)) {
                    const uintptr_t streamPtr = *reinterpret_cast<const uintptr_t *>(solverPtr + 0x60);
                    if (isReadablePtr(streamPtr, 8)) {
                        auto *const sBytes = reinterpret_cast<uint8_t *>(solverPtr);
                        if ((sBytes[0x207] & 0x10U) == 0U) {
                            sBytes[0x207] = static_cast<uint8_t>(sBytes[0x207] | 0x10U);
                            sl.clothResetSolver = solverPtr;
                            sl.clothResetState = 1U;
                        } else {
                            sl.clothResetState = 2U;
                        }
                    }
                }
            }
        }
        releaseSpin(&sl.lock);
        break;
    }
    return CodeHook::Next::GoOn;
}

CodeHook::Next onEvalPose(Registers &regs) {
    /* Core crSkeleton eval_pose(rdi=state, rsi=frame, rdx=records stride 10) catches every caller path. */
    const uintptr_t state = static_cast<uintptr_t>(regs.rdi);
    const uintptr_t framePtr = static_cast<uintptr_t>(regs.rsi);
    const uintptr_t recordsPtr = static_cast<uintptr_t>(regs.rdx);
    if (state < 0x100000ULL || framePtr < 0x100000ULL || recordsPtr < 0x100000ULL) {
        return CodeHook::Next::GoOn;
    }
    for (int32_t i = 0; i < maxSlots; ++i) {
        SlotState &sl = gSlots[i];
        if (!sl.active || sl.state != state) {
            continue;
        }
        acquireSpin(&sl.lock);
        if (sl.active && sl.state == state) {
            applyPose(sl, state, reinterpret_cast<float *>(framePtr), reinterpret_cast<const uint8_t *>(recordsPtr), true);
        }
        releaseSpin(&sl.lock);
        break;
    }
    return CodeHook::Next::GoOn;
}

void onExprJobPost(uintptr_t job) {
    /* crmtMotionTree::Evaluate (0x8c0cf50) post-call hook: frame was just built from scratch, so apply the
     * emote pose immediately before expressions, cloth_job, and eval_pose read it (eliminates idle bleed). */
    if (!areKnown(needs<menu::addresses::skelCompIdx>) || !isReadablePtr(job, 0x38)) {
        return;
    }
    const uintptr_t framePtr = *reinterpret_cast<const uintptr_t *>(job + 0x28);
    const uintptr_t owner = *reinterpret_cast<const uintptr_t *>(job + 0x30);
    if (framePtr < 0x100000ULL || !isReadablePtr(owner, 0xa0)) {
        return;
    }
    const uintptr_t frameDesc = owner + 0x08;
    const uintptr_t compContainer = *reinterpret_cast<const uintptr_t *>(owner + 0x98);
    if (!isReadablePtr(compContainer, 0x100)) {
        return;
    }
    const uint8_t skelCompId = *reinterpret_cast<const uint8_t *>(menu::addresses::skelCompIdx.get());
    const uint8_t slotIdx = *reinterpret_cast<const uint8_t *>(compContainer + 0xc0 + skelCompId);
    if (slotIdx == 0xffU) {
        return;
    }
    const uintptr_t skelComp = *reinterpret_cast<const uintptr_t *>(compContainer + 0x10 + static_cast<uintptr_t>(slotIdx) * 8U);
    if (!isReadablePtr(skelComp, 0x68)) {
        return;
    }
    const uintptr_t state = *reinterpret_cast<const uintptr_t *>(skelComp + 0x60);
    if (!isReadablePtr(state, 0x1d8)) {
        return;
    }
    const uintptr_t recHolder = *reinterpret_cast<const uintptr_t *>(owner + 0x88);
    if (!isReadablePtr(recHolder, 0x20 + kRecordStride * 16U)) {
        return;
    }
    const uint64_t fSig = *reinterpret_cast<const uint64_t *>(frameDesc + 0x28);
    const uint64_t sSig = *reinterpret_cast<const uint64_t *>(state + 0x1b8);
    if (*reinterpret_cast<const uint64_t *>(recHolder) != recHolderSig(fSig, sSig)) {
        return;
    }
    const uintptr_t recordsPtr = recHolder + 0x20;
    for (int32_t i = 0; i < maxSlots; ++i) {
        SlotState &sl = gSlots[i];
        if (!sl.active || sl.state != state) {
            continue;
        }
        acquireSpin(&sl.lock);
        if (sl.active && sl.state == state) {
            applyPose(sl, state, reinterpret_cast<float *>(framePtr), reinterpret_cast<const uint8_t *>(recordsPtr), false);
        }
        releaseSpin(&sl.lock);
        break;
    }
}

constexpr uint8_t kEvalPoseCode[] = {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x8b, 0x47, 0x14};
constexpr uint8_t kPoseJobCode[] = {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53};
constexpr CodeHook kEvalPoseHook(menu::addresses::evalPose, kEvalPoseCode, onEvalPose);
constexpr CodeHook kEvalPoseJobHook(menu::addresses::evalPoseJob, kPoseJobCode, onPoseJob);
constexpr CodeHook kPoseJobHook(menu::addresses::poseJob, kPoseJobCode, onPoseJob);
constexpr CodeHook kFastPoseJobHook(menu::addresses::fastPoseJob, kPoseJobCode, onPoseJob);
constexpr CodeHook kClothJobHook(menu::addresses::clothJob, kPoseJobCode, onClothJob);
constexpr CodeHook kExprJobHook(menu::addresses::exprJob, kPoseJobCode, onExprJobPost);

} // namespace

/* --- Public API ------------------------------------------------------------------------------ */

bool isSupported() {
    return areKnown(needs<menu::addresses::evalPoseJob, menu::addresses::poseJob, menu::addresses::fastPoseJob>);
}

void installHooks() {
    if (!isSupported()) {
        return;
    }
    if (areKnown(needs<menu::addresses::evalPose>)) {
        kEvalPoseHook.install();
    }
    kEvalPoseJobHook.install();
    kPoseJobHook.install();
    kFastPoseJobHook.install();
    if (areKnown(needs<menu::addresses::clothJob, menu::addresses::skelCompIdx>)) {
        kClothJobHook.install();
    }
    if (areKnown(needs<menu::addresses::exprJob, menu::addresses::skelCompIdx>)) {
        kExprJobHook.install();
    }
}

bool hooksReady() {
    return isSupported() && kEvalPoseJobHook.isInstalled() && kPoseJobHook.isInstalled() &&
           kFastPoseJobHook.isInstalled();
}

uintptr_t skeletonOf(uintptr_t pedObject) {
    if (!isReadablePtr(pedObject, 0x20)) {
        return 0;
    }
    const uintptr_t vt = *reinterpret_cast<const uintptr_t *>(pedObject);
    if (!isReadablePtr(vt, 0xb8)) {
        return 0;
    }
    /* Vtable entries point into executable code (.text), which memory::readPointer() intentionally rejects. */
    const uintptr_t fn = *reinterpret_cast<const uintptr_t *>(vt + 0xb0);
    if (fn < 0x100000ULL) {
        return 0;
    }
    using GetSkel = uintptr_t (*)(uintptr_t ped);
    return reinterpret_cast<GetSkel>(fn)(pedObject);
}

int32_t findClip(const char *name) {
    if (!name || name[0] == '\0') {
        return -1;
    }
    for (int32_t i = 0; i < kMaxClips; ++i) {
        if (gClips[i].valid && sameText(gClips[i].name, name)) {
            return i;
        }
    }
    return -1;
}

bool hasClip(const char *name) {
    return findClip(name) >= 0;
}

int32_t loadClip(const char *name, const uint8_t *bytes, uint32_t size) {
    if (!name || !bytes || size < 60) {
        return -1;
    }
    const int32_t existing = findClip(name);
    if (existing >= 0) {
        return existing;
    }
    if (bytes[0] != 'V' || bytes[1] != 'I' || bytes[2] != 'A' || bytes[3] != 'N') {
        setNote("bad VIAN magic");
        return -1;
    }
    const uint32_t version = readU32(bytes + 4);
    const float fps = readF32(bytes + 8);
    const uint32_t frames = readU32(bytes + 12);
    const uint32_t nb = readU32(bytes + 16);
    const uint32_t loopv = readU32(bytes + 20);
    if (version < 3 || version > 4 || nb == 0 || nb > static_cast<uint32_t>(kMaxEntries) || frames == 0 ||
        frames > 100000 || fps <= 1.0F || fps >= 240.0F) {
        setNote("unsupported VIAN header");
        return -1;
    }
    size_t off = 24;
    const uint32_t loopStart = readU32(bytes + off);
    const uint32_t flags = readU32(bytes + off + 4);
    off += 8;
    if (loopStart >= frames) {
        setNote("bad loop_start");
        return -1;
    }
    const uint32_t stride = 3U + 4U * nb;
    const uint64_t totalFloats = static_cast<uint64_t>(stride) * frames;
    if (totalFloats > static_cast<uint64_t>(kMaxClipFloats)) {
        setNote("VIAN clip too large");
        return -1;
    }
    const uint32_t entryBytes = version >= 4 ? 44U : 32U;
    const uint64_t needed = off + 36ULL + static_cast<uint64_t>(nb) * entryBytes + totalFloats * 4ULL;
    if (needed > size) {
        setNote("truncated VIAN file");
        return -1;
    }

    /* Pick an unused clip slot first; otherwise avoid evicting any clip referenced by an active slot. */
    auto isClipInUse = [](int32_t s) -> bool {
        for (int32_t i = 0; i < maxSlots; ++i) {
            if (gSlots[i].active && gSlots[i].clipSlot == s) {
                return true;
            }
        }
        return false;
    };
    int32_t slot = -1;
    for (int32_t k = 0; k < kMaxClips; ++k) {
        const int32_t cand = (gNextClipSlot + k) % kMaxClips;
        if (!gClips[cand].valid || !isClipInUse(cand)) {
            slot = cand;
            break;
        }
    }
    if (slot < 0) {
        slot = gNextClipSlot % kMaxClips;
        if (gSlots[0].active && gSlots[0].clipSlot == slot) {
            slot = (slot + 1) % kMaxClips;
        }
    }
    gNextClipSlot = (slot + 1) % kMaxClips;

    /* Safely detach any NPC slots referencing the evicted clip slot. */
    for (int32_t i = 0; i < maxSlots; ++i) {
        if (gSlots[i].active && gSlots[i].clipSlot == slot) {
            acquireSpin(&gSlots[i].lock);
            gSlots[i].active = 0;
            releaseSpin(&gSlots[i].lock);
        }
    }

    DecodedClip &c = gClips[slot];
    c.valid = false;
    TextWriter(c.name).append(name);
    c.version = version;
    c.fps = fps;
    c.frames = frames;
    c.loop = loopv != 0;
    c.loopStart = loopStart;
    c.flags = flags;
    c.entryCount = nb;
    c.stride = stride;

    float fr[9];
    for (int32_t i = 0; i < 9; ++i) {
        fr[i] = readF32(bytes + off);
        off += 4;
    }
    c.body = qFromColumns({fr[0], fr[1], fr[2]}, {fr[3], fr[4], fr[5]}, {fr[6], fr[7], fr[8]});

    for (uint32_t i = 0; i < nb; ++i) {
        ClipEntry &e = c.entries[i];
        e.tag = readU32(bytes + off);
        e.altTag = readU32(bytes + off + 4);
        e.parentEntry = static_cast<int32_t>(readU32(bytes + off + 8));
        e.childEntry = static_cast<int32_t>(readU32(bytes + off + 12));
        e.flags = readU32(bytes + off + 16);
        e.dir = {readF32(bytes + off + 20), readF32(bytes + off + 24), readF32(bytes + off + 28)};
        off += 32;
        if (version >= 4) {
            e.palm = {readF32(bytes + off), readF32(bytes + off + 4), readF32(bytes + off + 8)};
            off += 12;
        } else {
            e.palm = {};
        }
    }
    __builtin_memcpy(c.data, bytes + off, static_cast<size_t>(totalFloats * 4ULL));

    /* Precompute simple loop-seam closure toward loopStart. */
    c.loopBlend = 0.0F;
    if (c.loop && c.frames > c.loopStart + 8U) {
        const float *pLs = &c.data[c.loopStart * stride];
        c.loopStartOff = {pLs[0], pLs[1], pLs[2]};
        for (uint32_t i = 0; i < nb; ++i) {
            const float *lq = pLs + 3 + i * 4U;
            c.loopStartQ[i] = qnorm({lq[0], lq[1], lq[2], lq[3]});
        }
        const float loopLen = static_cast<float>(c.frames - c.loopStart);
        c.loopBlend = mMin(4.0F, loopLen * 0.12F);
    }
    c.valid = true;
    return slot;
}

bool startSlot(int32_t slot, uintptr_t pedObject, uintptr_t state, int32_t clipSlot, double nowSeconds,
               double tStartSeconds, float blendIn, bool fixedFacing) {
    if (slot < 0 || slot >= maxSlots || state < 0x100000ULL || clipSlot < 0 || clipSlot >= kMaxClips ||
        !gClips[clipSlot].valid) {
        return false;
    }
    SlotState &sl = gSlots[slot];
    acquireSpin(&sl.lock);
    if (sl.clothResetState == 1U && isReadablePtr(sl.clothResetSolver, 0x208)) {
        auto *const sBytes = reinterpret_cast<uint8_t *>(sl.clothResetSolver);
        sBytes[0x207] = static_cast<uint8_t>(sBytes[0x207] & ~0x10U);
    }
    sl.active = 0;
    sl.clipSlot = clipSlot;
    sl.ped = pedObject;
    sl.state = state;
    sl.tStart = tStartSeconds;
    sl.tStop = 0.0;
    sl.blendIn = blendIn;
    sl.fixedFacing = fixedFacing ? 1U : 0U;
    sl.prepState = 0;
    sl.clothResetState = 0U;
    sl.clothResetSolver = 0;
    sl.lastFrame = 0;
    sl.lastMarkerIdx = -1;
    sl.lastTime = nowSeconds - 1.0;
    sl.handIkEnabled[0] = 0U;
    sl.handIkEnabled[1] = 0U;
    sl.handIkWeight[0] = 0.0F;
    sl.handIkWeight[1] = 0.0F;
    sl.hasHandModelPos[0] = 0U;
    sl.hasHandModelPos[1] = 0U;
    sl.active = 1;
    releaseSpin(&sl.lock);
    return true;
}

void stopSlot(int32_t slot, double nowSeconds) {
    if (slot < 0 || slot >= maxSlots) {
        return;
    }
    SlotState &sl = gSlots[slot];
    acquireSpin(&sl.lock);
    if (sl.active && sl.tStop == 0.0) {
        sl.tStop = nowSeconds;
    }
    releaseSpin(&sl.lock);
}

void clearAll() {
    for (int32_t i = 0; i < maxSlots; ++i) {
        SlotState &sl = gSlots[i];
        acquireSpin(&sl.lock);
        if (sl.clothResetState == 1U && isReadablePtr(sl.clothResetSolver, 0x208)) {
            auto *const sBytes = reinterpret_cast<uint8_t *>(sl.clothResetSolver);
            sBytes[0x207] = static_cast<uint8_t>(sBytes[0x207] & ~0x10U);
        }
        sl.clothResetState = 0U;
        sl.clothResetSolver = 0;
        sl.active = 0;
        sl.state = 0;
        sl.ped = 0;
        releaseSpin(&sl.lock);
    }
}

void setPaused(bool paused, double /*nowSeconds*/) {
    __atomic_store_n(&gPaused, paused ? 1U : 0U, __ATOMIC_RELEASE);
}

void setTuning(bool elbowHinge, bool clavicleClamp, int32_t helperResetMode, bool footIk) {
    __atomic_store_n(&gUseElbowHinge, elbowHinge ? 1U : 0U, __ATOMIC_RELAXED);
    __atomic_store_n(&gUseClavicleClamp, clavicleClamp ? 1U : 0U, __ATOMIC_RELAXED);
    const uint32_t mode = helperResetMode <= 0 ? 0U : (helperResetMode >= 2 ? 2U : 1U);
    __atomic_store_n(&gHelperResetMode, mode, __ATOMIC_RELAXED);
    __atomic_store_n(&gUseFootIk, footIk ? 1U : 0U, __ATOMIC_RELAXED);
}

void setHandIk(int32_t slot, int32_t side, bool enabled, float x, float y, float z, float weight) {
    if (slot < 0 || slot >= maxSlots || side < 0 || side > 1) {
        return;
    }
    SlotState &sl = gSlots[slot];
    sl.handIkTarget[side][0] = x;
    sl.handIkTarget[side][1] = y;
    sl.handIkTarget[side][2] = z;
    sl.handIkWeight[side] = weight;
    __atomic_store_n(&sl.handIkEnabled[side], enabled ? 1U : 0U, __ATOMIC_RELEASE);
}

void clearHandIk(int32_t slot) {
    if (slot < 0 || slot >= maxSlots) {
        return;
    }
    SlotState &sl = gSlots[slot];
    __atomic_store_n(&sl.handIkEnabled[0], 0U, __ATOMIC_RELEASE);
    __atomic_store_n(&sl.handIkEnabled[1], 0U, __ATOMIC_RELEASE);
    sl.handIkWeight[0] = 0.0F;
    sl.handIkWeight[1] = 0.0F;
}

bool getSlotHandModelPos(int32_t slot, int32_t side, float &x, float &y, float &z) {
    if (slot < 0 || slot >= maxSlots || side < 0 || side > 1) {
        return false;
    }
    const SlotState &sl = gSlots[slot];
    if (!sl.active || sl.hasHandModelPos[side] == 0U) {
        return false;
    }
    x = sl.lastHandModelPos[side].x;
    y = sl.lastHandModelPos[side].y;
    z = sl.lastHandModelPos[side].z;
    return true;
}

bool switchSlotClip(int32_t slot, int32_t clipSlot, float blendIn) {
    if (slot < 0 || slot >= maxSlots || clipSlot < 0 || clipSlot >= kMaxClips || !gClips[clipSlot].valid) {
        return false;
    }
    SlotState &sl = gSlots[slot];
    acquireSpin(&sl.lock);
    if (!sl.active) {
        releaseSpin(&sl.lock);
        return false;
    }
    if (sl.clipSlot != clipSlot) {
        sl.clipSlot = clipSlot;
        sl.prepState = 0;
        sl.blendIn = blendIn;
        sl.lastFrame = 0;
        sl.lastMarkerIdx = -1;
        sl.helperLiveStart = -1.0;
    }
    releaseSpin(&sl.lock);
    return true;
}

void refreshSlotState(int32_t slot, uintptr_t pedObject, uintptr_t state) {
    if (slot < 0 || slot >= maxSlots) {
        return;
    }
    SlotState &sl = gSlots[slot];
    if (!sl.active) {
        return;
    }
    if (sl.state != state || sl.ped != pedObject) {
        acquireSpin(&sl.lock);
        sl.ped = pedObject;
        sl.state = state;
        sl.prepState = 0;
        sl.lastFrame = 0;
        releaseSpin(&sl.lock);
    }
}

bool isSlotActive(int32_t slot) {
    return slot >= 0 && slot < maxSlots && gSlots[slot].active != 0;
}

uintptr_t slotPed(int32_t slot) {
    return slot >= 0 && slot < maxSlots ? gSlots[slot].ped : 0;
}

int32_t activeNpcCount() {
    int32_t count = 0;
    for (int32_t i = 1; i < maxSlots; ++i) {
        if (gSlots[i].active && gSlots[i].tStop == 0.0) {
            ++count;
        }
    }
    return count;
}

uint32_t debugHits() {
    return __atomic_load_n(&gDebugHits, __ATOMIC_RELAXED);
}

uint32_t debugPrepFail() {
    return __atomic_load_n(&gDebugPrepFail, __ATOMIC_RELAXED);
}

const char *debugNote() {
    return gDebugNote;
}

double now() {
    return gClockSeconds;
}

void tick() {
    const uint64_t us = clockMicroseconds();
    if (gLastClockUs == 0) {
        gLastClockUs = us;
    }
    const double rawNow = static_cast<double>(us - gLastClockUs) * 1e-6;
    if (__atomic_load_n(&gPaused, __ATOMIC_ACQUIRE) == 0U) {
        gClockSeconds += rawNow;
    }
    gLastClockUs = us;

    /* Cleanly retire slots whose fade-out finished. */
    for (int32_t i = 0; i < maxSlots; ++i) {
        SlotState &sl = gSlots[i];
        if (sl.active && sl.tStop > 0.0 && gClockSeconds - sl.tStop > kBlendOutSeconds + 0.05) {
            acquireSpin(&sl.lock);
            if (sl.tStop > 0.0 && gClockSeconds - sl.tStop > kBlendOutSeconds + 0.05) {
                sl.active = 0;
                sl.state = 0;
                sl.ped = 0;
            }
            releaseSpin(&sl.lock);
        }
    }
}

} // namespace emotePose
