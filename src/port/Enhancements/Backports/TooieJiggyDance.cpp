// Banjo-Tooie jiggy collect animation
// Created by wedarobi for Banjo Recomp
// Ported to Lighthouse

#include <algorithm>
#include <cmath>

#include <libultraship/bridge.h>
#include "port/UI/cvar_prefixes.h"
#include "port/Enhancements/Backports/TooieJiggyDance.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/ShipInit.hpp"
#include "port/Rando/Rando.h"

#include "functions.h"
extern "C" {
#include "enums.h"
#include "core2/particle.h"

ParticleEmitter* __fxSparkle_create(s16 position[3], f32 height, enum asset_e sprite_id);
void func_80355C60(f32 position[3], f32 scale);
void func_8029CBC4(void);

extern s32 D_803726F0[2]; // the sparkle sprite's offset from ASSET_710
}

#define CVAR_TOOIE_JIGGY_DANCE CVAR_ENHANCEMENT("Backports.JiggyAnimation")
#define CVAR_SKIP_JIGGY_DANCE CVAR_ENHANCEMENT("Cutscenes.SkipJiggyDance")

namespace {

constexpr f32 kDegToRad = (f32)M_PI / 180.0f;
constexpr f32 kLifetimeSec = 6.0f;
constexpr s32 kChimeFrames = 12;
constexpr f32 kChimeStep = 0.08f;
constexpr f32 kChimeVolume = 5000.0f;

// Per-frame radius decay
f32 decayForBucket(int s2) {
    if (s2 < 2)
        return 0.992414f; // 0x7c
    if (s2 == 2)
        return 0.984886f; // 0x8c
    if (s2 < 5)
        return 0.97f; // 0x90
    if (s2 < 7)
        return 0.955339f; // 0x14
    if (s2 < 9)
        return 0.9409f; // 0x44
    if (s2 < 11)
        return 0.926679f; // 0x18
    if (s2 < 13)
        return 0.912673f; // 0xbc
    return 0.9f;          // 0xb8
}

// Rotate helper
void rotateVec(const f32 in[3], f32 aXDeg, f32 aYDeg, f32 out[3]) {
    f32 s1 = std::sin(aXDeg * kDegToRad), c1 = std::cos(aXDeg * kDegToRad);
    f32 s2 = std::sin(aYDeg * kDegToRad), c2 = std::cos(aYDeg * kDegToRad);
    f32 ix = in[0], iy = in[1], iz = in[2];
    f32 w = iz * c1 + iy * s1;
    out[1] = iy * c1 - iz * s1;
    out[0] = ix * c2 + w * s2;
    out[2] = w * c2 - ix * s2;
}

f32 vecLength(const f32 v[3]) {
    return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

void vecScale(f32 v[3], f32 s) {
    v[0] *= s;
    v[1] *= s;
    v[2] *= s;
}

void vecSetLength(f32 v[3], f32 len) {
    f32 cur = vecLength(v);
    if (cur > 0.0001f) {
        vecScale(v, len / cur);
    }
}

int clamp255(int cur, int delta) {
    int sum = cur + delta;
    if (sum < 1) {
        return 0;
    }
    return sum < 255 ? sum : 255;
}

// Orbit state
void* sMarker = nullptr;
int sPhase;
f32 sOffset[3]; // orbit offset from Banjo (rotated each frame)
f32 sAngle;     // self-rotation accumulator
f32 sV94;       // phase-specific accumulator
f32 sV98;       // vertical climb
f32 sV9c;       // spin/wobble accumulator
int sAlpha;     // 0..255
int sFrame;     // frame counter (chime cadence)
f32 sChime;     // chime volume, 0..1
f32 sElapsed;   // safety lifetime timer

s32 sTrailSprite = kJiggyDanceSparkle;
s32 sBurstSprite = kJiggyDanceSparkle;

void clearOrbit() {
    if (sMarker != nullptr) {
        marker_despawn((ActorMarker*)sMarker);
        sMarker = nullptr;
    }
}

void forgetOrbit() {
    sMarker = nullptr;
}

void emitTrail(f32 position[3]) {
    const s32 sprite = D_803726F0[0];
    D_803726F0[0] = sTrailSprite - ASSET_710_SPRITE_SPARKLE_PURPLE;
    func_80355C60(position, 1.0f);
    D_803726F0[0] = sprite;
}

void emitBurst(const f32 position[3]) {
    s16 sp[3] = { (s16)position[0], (s16)(position[1] - 10.0f), (s16)position[2] };
    for (int i = 0; i < 3; i++) {
        ParticleEmitter* e = __fxSparkle_create(sp, 7.0f, (enum asset_e)sBurstSprite);
        if (e == nullptr) {
            return;
        }
        particleEmitter_setParticleVelocityRange(e, -70.0f, 100.0f, -70.0f, 70.0f, 250.0f, 70.0f);
        particleEmitter_setStartingScaleRange(e, 0.3f, 0.4f);
        particleEmitter_setFinalScaleRange(e, 0.05f, 0.05f);
        particleEmitter_setParticleLifeTimeRange(e, 0.8f, 1.3f);
        particleEmitter_emitN(e, 5);
    }
}

extern "C" void spawnOrbit() {
    clearOrbit();

    f32 banjo[3];
    player_getPosition(banjo);

    sPhase = 0;
    sAngle = player_getYaw(); // 0x50 = raw yaw
    sV94 = sV98 = sV9c = 0.0f;
    sAlpha = 0;
    sFrame = 0;
    sChime = 0.0f;
    sElapsed = 0.0f;
    const f32 unit[3] = { 0.0f, 0.0f, 1.0f };
    rotateVec(unit, 0.0f, sAngle + 180.0f, sOffset); // length 1

    f32 start[3] = { banjo[0] + sOffset[0], banjo[1] + sOffset[1], banjo[2] + sOffset[2] };
    s16 startS16[3] = { (s16)start[0], (s16)start[1], (s16)start[2] };
    Actor* actor = actor_spawnWithYaw_s16(ACTOR_46_JIGGY, &startS16, 0);
    if (actor == nullptr) {
        return;
    }
    actor->state = 0;
    actor_collisionOff(actor);
    actor->unk44_2 = 1; // Keep this jiggy out of jiggylist_map_actors
    actor->unk10_1 = 0; // Keep this jiggy out of map savestate
    sMarker = (void*)actor->marker;
}

void updateOrbit() {
    if (sMarker == nullptr) {
        return;
    }
    f32 dt = time_getDelta();
    sElapsed += dt;
    sFrame++;
    if (sElapsed >= kLifetimeSec || sPhase >= 5) {
        clearOrbit();
        return;
    }
    Actor* actor = marker_getActor((ActorMarker*)sMarker);
    if (actor == nullptr) {
        sMarker = nullptr;
        return;
    }

    const f32 f26 = dt * 30.0f;
    const f32 f20 = f26 * 18.2f;
    bool spawnTrail = true;
    bool burst = false;

    switch (sPhase) {
        case 0: {
            f32 f24 = f26 * 15.0f;
            f32 len = vecLength(sOffset);
            int s2 = (int)(f26 * 4.0f);
            f32 decay = decayForBucket(s2);
            vecSetLength(sOffset, f24 + len);
            vecScale(sOffset, decay);
            sAlpha = clamp255(sAlpha, (int)(f26 * 16.0f));
            rotateVec(sOffset, 0.0f, f20, sOffset);
            spawnTrail = (sAlpha >= 0x50);
            sV98 = f26 * 0.3f;
            if (len >= 90.0f) {
                sPhase = 1;
            }
            break;
        }
        case 1: {
            rotateVec(sOffset, 0.0f, f20, sOffset);
            sAlpha = 0xff;
            sV98 += f26 * 3.5f;
            if (sV98 > 200.0f) {
                sPhase = 2;
                sV94 = 3.5f;
            }
            break;
        }
        case 2: {
            f32 len = vecLength(sOffset);
            f32 newLen = len + f26 * -3.0f;
            if (newLen > 0.0f) {
                vecSetLength(sOffset, newLen);
            }
            rotateVec(sOffset, 0.0f, f20, sOffset);
            sV9c += f26 * 0.03f;
            sV94 += f26 * -0.105f;
            if (len < f26 * 6.0f) {
                sPhase = 3;
                sV94 = 0.0f;
            } else if (sV94 > 0.0f) {
                sV98 += sV94;
            }
            break;
        }
        case 3: {
            sV94 += dt;
            sV9c += 2.0f * sV94 * f26;
            if (sV94 >= 1.05f) {
                burst = true;
                sPhase = 4;
                sV94 = 0.0f;
            }
            break;
        }
        case 4:
        default:
            clearOrbit();
            return;
    }

    if (sPhase >= 2 && sFrame % kChimeFrames == 0) {
        sChime = std::min(sChime + kChimeStep, 1.0f);
        gcsfx_playAtSampleRate(SFX_3E9_UNKNOWN, (s32)(sChime * kChimeVolume));
    }

    sAngle += f20 + sV9c;
    sAngle = std::fmod(sAngle, 360.0f);
    if (sAngle < 0.0f) {
        sAngle += 360.0f;
    }

    f32 banjo[3];
    player_getPosition(banjo);
    actor->position[0] = banjo[0] + sOffset[0];
    actor->position[1] = banjo[1] + sV98 + sOffset[1];
    actor->position[2] = banjo[2] + sOffset[2];
    actor->yaw = sAngle;
    actor->yaw_ideal = sAngle;

    if (burst) {
        sfxsource_playHighPriority(SFX_3E9_UNKNOWN);
        sfxsource_playHighPriority((enum sfx_e)0x108);
        sfxsource_playHighPriority((enum sfx_e)0x30);
        emitBurst(actor->position);
    }
    if (spawnTrail) {
        emitTrail(actor->position);
    }
}

} // namespace

static bool sPlayOrbit = false;

// Romhacks that bundle wedarobi's jiggy dance should have it on by default.
// The hack may depend on the retained player motion that the animation provides.
static bool sJiggyDanceForced = false;

// Opt-in per-map suppression.
static const s32* sSuppressedMaps = nullptr;
static s32 sSuppressedMapCount = 0;

static bool JiggyDanceSuppressedOnThisMap() {
    if (sSuppressedMaps == nullptr) {
        return false;
    }
    const s32 map = gsworld_getMap();
    for (s32 i = 0; i < sSuppressedMapCount; i++) {
        if (sSuppressedMaps[i] == map) {
            return true;
        }
    }
    return false;
}

void TooieJiggyDance_SetMapSuppression(const s32* maps, s32 count) {
    sSuppressedMaps = maps;
    sSuppressedMapCount = count;
}

void RegisterJiggyCollect_Init() {
    clearOrbit();
    const bool skip = CVarGetInteger(CVAR_SKIP_JIGGY_DANCE, 0);
    const bool tooie = CVarGetInteger(CVAR_TOOIE_JIGGY_DANCE, 0) || sJiggyDanceForced;
    sPlayOrbit = (tooie && !skip) || IS_RANDO;
    // Hacks that bundle the dance still lower the music for the jingle
    const bool duckMusic = sJiggyDanceForced && !skip;

    COND_VB_SHOULD(VB_PLAY_JIGGY_DANCE, EVENT_PRIORITY_NORMAL, skip || tooie, {
        if (*should && !JiggyDanceSuppressedOnThisMap()) {
            *should = false;
            if (sPlayOrbit) {
                spawnOrbit();
            }
        }
    });
    // The first jiggies' tutorial dialog, without stopping Banjo for it.
    COND_VB_SHOULD(VB_JIGGY_TUTORIAL_DIALOG, EVENT_PRIORITY_NORMAL, skip || tooie, {
        if (*should && !JiggyDanceSuppressedOnThisMap()) {
            *should = false;
            gcdialog_showDialog(va_arg(args, s32), 0x22, NULL, NULL, NULL, 0);
        }
    });
    COND_VB_SHOULD(VB_JINJO_JINGLE_LOOK_AT, EVENT_PRIORITY_NORMAL, skip || tooie, {
        if (!JiggyDanceSuppressedOnThisMap()) {
            *should = false;
        }
    });
    // Leaves the music up and returns the camera to normal play.
    COND_VB_SHOULD(VB_JIGGY_JINGLE_DUCK_MUSIC, EVENT_PRIORITY_NORMAL, skip || tooie, {
        if (!JiggyDanceSuppressedOnThisMap()) {
            *should = sJiggyDanceForced && sPlayOrbit;
            func_80291548();
        }
    });
    // Restores the music now rather than after the fanfare.
    COND_VB_SHOULD(VB_JIGGY_FANFARE_MUSIC_DELAY, EVENT_PRIORITY_NORMAL, (skip || tooie) && !duckMusic, {
        if (!JiggyDanceSuppressedOnThisMap()) {
            *should = false;
            func_8029CBC4();
        }
    });

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, sPlayOrbit, [](IEvent*) { updateOrbit(); });
    COND_HOOK(OnMapLoad, EVENT_PRIORITY_NORMAL, sPlayOrbit, [](IEvent*) { forgetOrbit(); });
}

void TooieJiggyDance_ForceEnable(s32 trailSprite, s32 burstSprite) {
    sJiggyDanceForced = true;
    sTrailSprite = trailSprite;
    sBurstSprite = burstSprite;
    RegisterJiggyCollect_Init();
}

static RegisterShipInitFunc initJiggyCollect(RegisterJiggyCollect_Init,
                                             { CVAR_TOOIE_JIGGY_DANCE, CVAR_SKIP_JIGGY_DANCE, "IS_RANDO" });
