#include <libultraship/bridge.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/anctrl.h"
#include "core2/timedfunc.h"
#include "core2/gc/zoombox.h"

extern f32 D_8037C5B0[3];

void player_walkToPosition(f32 position[3], f32 duration, void (*callback)(ActorMarker*), ActorMarker* marker);
void balookat_set_position(f32 position[3]);
void func_80352FFC(f32 position[3], f32 yaw, f32 speed, f32 spread);
}

namespace {

constexpr s32 kMoneybags = ACTOR_92_CONCERT_TOOTY;
constexpr s32 kCollider = 0x724;
constexpr s32 kStageFlag = 0x1F; // file flags 0x1F-0x21 hold the stage
constexpr s32 kNoPostText = 0xFFFF;
constexpr s32 kLastStage = 5;
constexpr s32 kMoneybagsPortrait = 0x5B;
constexpr f32 kOrbSix[3] = { 3662.0f, 1628.0f, -4898.0f };

struct Stage {
    f32 spawn[3];
    f32 flee[3];
    f32 walk[3];
    f32 talkRadius;
    s32 camera;
    s32 notes; // paid back here
};

constexpr Stage kStages[] = {
    { { -7938, 234, 5042 }, { -7530, 234, 4210 }, { -7985, 234, 4797 }, 500, 21, 200 },
    { { -9632, 545, -968 }, { -9248, 550, 119 }, { -9518, 545, -638 }, 450, 22, 150 },
    { { 2761, 1214, 4095 }, { 2183, 1214, 3473 }, { 2448, 1214, 4088 }, 0, 23, 175 },
    { { 10744, 1872, -3430 }, { 10058, 1872, -4083 }, { 10477, 1872, -3449 }, 0, 24, 165 },
    { { 3492, 1624, -4744 }, { 3379, 1626, -5047 }, { 3662, 1628, -4898 }, 400, 25, 200 },
};

// His lines before and after the hit; stages 2 and 3 have none and chase from the start
struct StageText {
    s32 before;
    s32 after;
};

constexpr StageText kStageTexts[] = {
    { 0xDA4, 0xDA7 }, { 0xDA8, 0xDA9 }, { 0, kNoPostText }, { 0, kNoPostText }, { 0xE39, 0xFA7 }, { 0xE3B, 0 },
};

const Stage& Avalar_Stage(s32 stage) {
    return kStages[std::min(stage, (s32)std::size(kStages) - 1)];
}

enum Talk {
    kTalkWaiting = 0,
    kTalkChasing = 1,
    kTalkHit = 2,
    kTalkDone = 3,
};

enum Phase {
    kPhaseWaiting = 0,
    kPhaseHit = 1,
    kPhaseHop = 2,
    kPhasePay = 3,
    kPhaseWobble = 4,
    kPhaseFlee = 5,
};

struct Line {
    s32 text;
    const f32* position;
    void (*then)();
};

struct Chase {
    s32 stage = 0;
    s32 talk = kTalkWaiting;
    s32 phase = kPhaseWaiting;
    s32 paidBack = 0;
    bool paying = false;
    bool locked = false;
    bool settled = false;
    bool fled = false;
    bool lineShown = false;
    f32 talkTimer = 0.0f;
    f32 paidShare = 0.0f;
    u8 savedPlayback = 0;

    f32 homeY = 0.0f;
    f32 tipSpeed = 0.0f;
    f32 riseSpeed = 0.0f;
    f32 peakTime = 0.0f;
    bool quaking = false;
    bool burst = false;
    bool cameraHeld = false;
    bool sounded = false;
    bool landed = false;

    f32 swing = 0.0f;
    f32 swingPull = 0.0f;
    s32 swingFrames = 0;
    bool swingUp = true;
    bool damping = false;
    bool level = false;
    bool down = false;
    f32 levelAt = 0.0f;

    bool waiting = false;
    bool dialogSeen = false;
    bool spoke = false;
    bool spokeAndPassed = false;
    bool turned = false;
    bool orbSpawned = false;
    f32 fleeAt = 0.0f;
    f32 fleeFrom[3] = {};
    f32 fledDistance = 0.0f;
    f32 fleeSpeed = 0.0f;
    f32 fade = 1.0f;

    f32 spriteStart[3] = {};
    f32 notesPerSprite = 1.0f;
    s32 lastJingle = 0;
};

Chase sChase;
s32 sMapLoads = 0;
s32 sSeenLoads = -1;
GcZoombox** sZoomboxes = nullptr;

constexpr s32 kChaseSprites = 7;
ActorMarker* sSprites[kChaseSprites] = {};
bool sSpriteTurn[kChaseSprites] = {};

Line sBeforeLine;
Line sAfterLine;

struct ChaseLocal {
    f32 timer;
    f32 notesLeft;
};

struct SpriteLocal {
    f32 timer;
    f32 riseSpeed;
    s32 notesLeft;
    f32 arc;
};

// balookat.c's BaLookAt
struct PlayerLookAt {
    u8 state;
    u8 lookat;
    f32 position[3];
};

} // namespace

extern "C" {
extern PlayerLookAt s_lookat_stack[8];
extern u8 s_length;
}

namespace {

s32 Avalar_StageBit(s32 bit) {
    return CorruptedJiggies_GetFileFlag(kStageFlag + bit) ? 1 : 0;
}

// --------------------------------------------------------------------- Lines

void Avalar_AfterLine(uintptr_t then) {
    if (gcdialog_hasCurrentTextId()) {
        timedFunc_set_1(0.5f, Avalar_AfterLine, then);
        return;
    }
    ((void (*)())then)();
}

void Avalar_SayLine(uintptr_t address) {
    const Line* line = (const Line*)address;
    bs_setState(BS_73_UNKNOWN);
    f32 position[3] = { line->position[0], line->position[1], line->position[2] };
    CorruptedJiggies_ShowDialog(line->text, 0xF, position);
    Avalar_AfterLine((uintptr_t)line->then);
}

void Avalar_WalkedUp(ActorMarker* line) {
    Avalar_SayLine((uintptr_t)line);
}

void Avalar_BeforeLineDone() {
    ncStaticCamera_exit();
    sChase.locked = false;
    if (sChase.stage < kLastStage) {
        sChase.talk = kTalkChasing;
    }
}

void Avalar_AfterLineDone() {
    if (!sChase.fled) {
        timedFunc_set_0(0.5f, Avalar_AfterLineDone);
        return;
    }
    ncStaticCamera_exit();
    sChase.locked = false;
    if (sChase.stage < kLastStage) {
        sChase.talk = kTalkDone;
    }
}

// ------------------------------------------------------------------ The talk

void Avalar_Respawn(s32 actorId, const f32 position[3]) {
    if (actorArray_findActorFromActorId((enum actor_e)actorId) == NULL) {
        spawnQueue_actor_s32(actorId, (uintptr_t)(s32)position[0], (uintptr_t)(s32)position[1],
                             (uintptr_t)(s32)position[2]);
    }
}

void Avalar_Arrive() {
    sChase.locked = false;
    sChase.stage = (Avalar_StageBit(2) << 2) | (Avalar_StageBit(1) << 1) | Avalar_StageBit(0);
    sChase.talk = kTalkWaiting;
    sChase.phase = kPhaseWaiting;
    const Stage& stage = Avalar_Stage(sChase.stage);
    Avalar_Respawn(kMoneybags, stage.spawn);
    Avalar_Respawn(kCollider, stage.spawn);
}

void Avalar_StartWalk(const Stage& stage, s32 text) {
    sBeforeLine = { text, stage.spawn, Avalar_BeforeLineDone };
    sChase.locked = true;
    timed_setStaticCameraToNode(0.5f, stage.camera);
    f32 walk[3] = { stage.walk[0], stage.walk[1], stage.walk[2] };
    player_walkToPosition(walk, 1.0f, Avalar_WalkedUp, (ActorMarker*)&sBeforeLine);
}

void Avalar_SaveStage(s32 stage) {
    for (s32 bit = 0; bit < 3; bit++) {
        CorruptedJiggies_SetFileFlag(kStageFlag + bit, (stage >> bit) & 1);
    }
}

void Avalar_Drive() {
    const s32 map = gsworld_getMap();
    if (map == kAvalarMap && sMapLoads != sSeenLoads) {
        Avalar_Arrive();
    }
    sSeenLoads = sMapLoads;
    if (getGameMode() != GAME_MODE_3_NORMAL || map != kAvalarMap || gcdialog_hasCurrentTextId() || sChase.locked) {
        return;
    }
    const s32 stageIndex = sChase.stage;
    const Stage& stage = Avalar_Stage(stageIndex);
    StageText text = (stageIndex < (s32)std::size(kStageTexts)) ? kStageTexts[stageIndex] : StageText{ 0, 0 };
    if (text.after == kNoPostText && sChase.talk == kTalkWaiting) {
        sChase.talk = kTalkChasing;
    }
    const f32 dt = time_getDelta();
    switch (sChase.talk) {
        case kTalkWaiting: {
            sChase.talkTimer = 0.0f;
            const f32 distance = CorruptedJiggies_Distance(stage.spawn, D_8037C5B0);
            if (!(distance < stage.talkRadius)) {
                return;
            }
            // The last stage talks only when faced and asked with B
            if (stageIndex == kLastStage && (!CorruptedJiggies_PlayerAsks() || !(distance < 300.0f) ||
                                             !CorruptedJiggies_PlayerFacing(stage.spawn, 35.0f))) {
                return;
            }
            Avalar_StartWalk(stage, text.before);
            break;
        }
        case kTalkChasing:
            sChase.talkTimer = 0.0f;
            break;
        case kTalkHit:
            if (stageIndex < kLastStage) {
                Avalar_SaveStage(stageIndex + 1);
            }
            if (sChase.talkTimer == 0.0f) {
                sChase.lineShown = false;
            }
            if (!sChase.settled) {
                return;
            }
            if (!sChase.lineShown) {
                sChase.lineShown = true;
                if (text.after != kNoPostText) {
                    sAfterLine = { text.after, stage.spawn, Avalar_AfterLineDone };
                    sChase.locked = true;
                    timedFunc_set_1(0.0f, Avalar_SayLine, (uintptr_t)&sAfterLine);
                } else {
                    Avalar_AfterLineDone();
                }
            }
            sChase.talkTimer += dt;
            break;
        case kTalkDone:
            if (sChase.stage < kLastStage) {
                sChase.stage++;
            }
            sChase.talk = kTalkWaiting;
            sChase.paidBack = 0;
            sChase.paying = false;
            ncDynamicCamera_setUpdateEnabled(true);
            CorruptedJiggies_LockPlayer(false);
            CorruptedJiggies_SetMapFlag(kInputLockMapFlag, false);
            break;
        default:
            break;
    }
}

// ------------------------------------------------------------------- The hit

bool Avalar_Hit(Actor* self) {
    if (!(CorruptedJiggies_DistanceXZ(self->position, D_8037C5B0) < 130.0f) ||
        !(fabsf(D_8037C5B0[1] - self->position[1]) < 200.0f)) {
        return false;
    }
    const s32 state = bs_getState();
    if (state == BS_11_BPECK || state == BS_13_BBARGE || state == BS_31_ROLL || state == BS_6_CLAW) {
        return CorruptedJiggies_PlayerFacing(self->position, 35.0f);
    }
    return CorruptedJiggies_BeakBustLanding() && self->position[1] + 150.0f < D_8037C5B0[1];
}

void Avalar_StartHop(Actor* self, ChaseLocal* local) {
    sChase.savedPlayback = (u8)anctrl_getPlaybackType(self->anctrl);
    anctrl_setPlaybackType(self->anctrl, (enum anctrl_playback_e)0);
    sChase.paidShare = 0.0f;
    func_8028F428(0xA, self->marker);
    const f32 between[3] = { (self->position[0] - D_8037C5B0[0]) * 0.5f + D_8037C5B0[0], D_8037C5B0[1],
                             (self->position[2] - D_8037C5B0[2]) * 0.5f + D_8037C5B0[2] };
    CorruptedJiggies_SparkleBurst(between, ASSET_715_SPRITE_SPARKLE_RED);
    sChase.phase = kPhaseHop;
    local->timer = 0.0f;
}

// Three bursts behind him, where the note sprites start
void Avalar_HopBurst(Actor* self) {
    const f32 yaw = self->yaw * 0.017453292519943295f;
    f32 at[3] = { self->position[0] - 100.0f * sinf(yaw), self->position[1] - 30.0f,
                  self->position[2] - 100.0f * cosf(yaw) };
    std::memcpy(sChase.spriteStart, at, sizeof(at));
    const f32 back = self->yaw + 180.0f;
    for (const f32 angle : { back, back + 45.0f, back - 45.0f }) {
        func_80352FFC(at, mlNormalizeAngle(angle), 300.0f, 30.0f);
    }
    sChase.burst = true;
}

void Avalar_Hop(Actor* self, ChaseLocal* local, f32 dt) {
    if (local->timer == 0.0f) {
        sChase.homeY = self->position[1];
        sChase.tipSpeed = 0.0f;
        sChase.riseSpeed = 0.0f;
        sChase.peakTime = 0.0f;
        sChase.quaking = false;
        sChase.burst = false;
        sChase.cameraHeld = false;
        sChase.sounded = false;
        sChase.landed = false;
        func_8028F918(1);
        balookat_set_position(self->position);
    }
    local->timer += dt;
    if (!sChase.cameraHeld && player_isStable()) {
        sChase.cameraHeld = true;
        ncDynamicCamera_setUpdateEnabled(false);
    }
    CorruptedJiggies_PlayerFace(self->position);
    const f32 peak = sChase.homeY + 30.0f;
    if (local->timer < 0.15f) {
        self->scale += 0.025f;
    } else {
        self->scale = (1.0f < self->scale) ? self->scale - 0.025f : 1.0f;
    }
    if (local->timer < 0.3f) {
        sChase.tipSpeed += 0.2f;
        sChase.riseSpeed += 0.1f;
    } else if (self->position[1] < peak) {
        sChase.tipSpeed += 1.0f;
        sChase.riseSpeed += 0.5f;
    }
    self->pitch = mlNormalizeAngle(self->pitch - sChase.tipSpeed);
    if (self->pitch < 270.0f && 40.0f <= self->pitch) {
        self->pitch = 270.0f;
    }
    self->position[1] = std::min(self->position[1] + sChase.riseSpeed, peak);
    const bool atPeak = self->position[1] == peak;
    if (atPeak) {
        sChase.peakTime += dt;
        if (!sChase.burst && 0.1f < sChase.peakTime) {
            Avalar_HopBurst(self);
        }
        if (0.0f < sChase.peakTime) {
            if (sChase.quaking) {
                if (0.2f < sChase.peakTime) {
                    func_802BB41C(1);
                    sChase.quaking = false;
                }
            } else if (sChase.peakTime < 0.15f) {
                func_802BB3DC(1, 3.0f, 1.0f);
                sChase.quaking = true;
            }
        }
    }
    if (!sChase.sounded) {
        sChase.sounded = true;
        timedFunc_set_1(0.0f, CorruptedJiggies_PlaySfx, SFX_1F_HITTING_AN_ENEMY_3);
        timedFunc_set_1(0.1f, CorruptedJiggies_PlaySfx, SFX_6E_VILE_EGH);
    }
    if (atPeak && !sChase.landed) {
        gcsfx_play(SFX_2F_ORANGE_SPLAT);
        sChase.landed = true;
    }
    if (1.0f < sChase.peakTime) {
        sChase.phase = kPhasePay;
        local->timer = 0.0f;
    }
}

// --------------------------------------------------------------- The payback

void Avalar_LaunchSprite(ChaseLocal* local, Actor* sprite, s32 slot) {
    auto* spriteLocal = CorruptedJiggies_Local<SpriteLocal>(sprite);
    const f32 step = std::max((f32)(u32)sChase.notesPerSprite, 1.0f);
    if (step <= local->notesLeft) {
        local->notesLeft -= step;
    }
    if (local->notesLeft < step) {
        local->notesLeft = 0.0f;
        spriteLocal->notesLeft = 0;
    } else {
        spriteLocal->notesLeft = (s32)local->notesLeft;
    }
    std::memcpy(sprite->position, sChase.spriteStart, sizeof(sprite->position));
    spriteLocal->arc = randf() * 2.0f - 1.0f;
    sprite->alpha_124_19 = 0xFF;
    spriteLocal->timer = 0.0f;
    sSpriteTurn[slot] = false;
    sSpriteTurn[(slot + 1) % kChaseSprites] = true;
    sprite->state = kSpriteFlying;
}

// Arcs from behind Moneybags to the player in 0.7 seconds
void Avalar_FlySprite(Actor* sprite, f32 dt) {
    auto* spriteLocal = CorruptedJiggies_Local<SpriteLocal>(sprite);
    const f32* to = D_8037C5B0;
    const f32* from = sChase.spriteStart;
    const f32 distance = CorruptedJiggies_DistanceXZ(from, to);
    const f32 gravity = spriteLocal->arc - 2.0f;
    if (spriteLocal->timer == 0.0f) {
        spriteLocal->riseSpeed = ((to[1] - from[1]) - gravity * 0.5f * 21.0f * 21.0f) / 21.0f;
    } else {
        spriteLocal->riseSpeed += gravity;
    }
    const f32 progress = std::min(spriteLocal->timer * 30.0f / 21.0f, 1.0f);
    const f32 y = sprite->position[1];
    f32 path[3] = { to[0] - from[0], to[1] - from[1], to[2] - from[2] };
    const f32 length = sqrtf(path[0] * path[0] + path[1] * path[1] + path[2] * path[2]);
    const f32 along = (length > 0.0f) ? distance * progress / length : 0.0f;
    sprite->position[0] = from[0] + path[0] * along;
    sprite->position[2] = from[2] + path[2] * along;
    sprite->position[1] = y + spriteLocal->riseSpeed * CorruptedJiggies_FrameScale();
    sprite->scale = 0.25f;
    spriteLocal->timer += dt;
    if (CorruptedJiggies_DistanceXZ(sprite->position, to) < 35.0f) {
        sprite->state = kSpriteArrived;
        spriteLocal->timer = 0.0f;
    }
}

void Avalar_SpriteArrived(Actor* sprite, s32 notes) {
    auto* spriteLocal = CorruptedJiggies_Local<SpriteLocal>(sprite);
    sprite->alpha_124_19 = 0;
    const s32 now = globalTimer_getTime();
    if ((u32)(sChase.lastJingle + 2) < (u32)now) {
        CorruptedJiggies_Sparkle(sprite->position, ASSET_713_SPRITE_SPARKLE_YELLOW);
        coMusicPlayer_playMusic(COMUSIC_9_NOTE_COLLECTED, -1);
        CorruptedJiggies_LowerMusic();
        sChase.lastJingle = now;
    }
    code_73640_printItemCount(ITEM_C_NOTE);
    sChase.paidBack = notes - spriteLocal->notesLeft;
    sprite->state = kSpriteWaiting;
    spriteLocal->timer = 0.0f;
}

void Avalar_Pay(ChaseLocal* local, f32 dt) {
    const s32 notes = Avalar_Stage(sChase.stage).notes;
    if (local->timer == 0.0f) {
        for (s32 i = 0; i < kChaseSprites; i++) {
            sSprites[i] = NULL;
            sSpriteTurn[i] = false;
            Actor* sprite = spawnQueue_actor_s32(kNoteSprite, i, (uintptr_t)(s32)-6000, i);
            if (sprite != NULL && sprite->marker != NULL) {
                CorruptedJiggies_Local<SpriteLocal>(sprite)->timer = 0.0f;
                sprite->alpha_124_19 = 0;
                sprite->state = kSpriteNew;
                sSprites[i] = sprite->marker;
            }
        }
        local->notesLeft = (f32)notes;
        sChase.paying = true;
        sChase.paidShare = 0.0f;
        sChase.notesPerSprite = 1.08f;
    } else {
        sChase.paidShare = ((f32)notes - local->notesLeft) / (f32)notes;
        sChase.notesPerSprite = std::max(sChase.notesPerSprite + ((sChase.paidShare < 0.48f) ? 0.08f : -0.08f), 1.0f);
    }
    local->timer += dt;

    s32 empty = 0;
    for (s32 i = 0; i < kChaseSprites; i++) {
        Actor* sprite = (sSprites[i] != NULL) ? marker_getActor(sSprites[i]) : NULL;
        if (sprite == NULL) {
            empty++;
            continue;
        }
        auto* spriteLocal = CorruptedJiggies_Local<SpriteLocal>(sprite);
        switch (sprite->state) {
            case kSpriteNew:
                sprite->state = kSpriteWaiting;
                sprite->alpha_124_19 = 0;
                spriteLocal->timer = 0.0f;
                break;
            case kSpriteWaiting: {
                sprite->scale = 0.0f;
                if (local->notesLeft <= 0.0f) {
                    sprite->state = kSpriteDone;
                    break;
                }
                const bool first = local->notesLeft == (f32)notes && i == 0;
                if (!first && !sSpriteTurn[i]) {
                    break;
                }
                f32 interval = 1.0f / (sChase.notesPerSprite * 7.0f);
                if (local->notesLeft < 7.0f) {
                    interval /= 3.0f;
                }
                if (interval < spriteLocal->timer || first) {
                    Avalar_LaunchSprite(local, sprite, i);
                } else {
                    spriteLocal->timer += dt;
                }
                break;
            }
            case kSpriteFlying:
                Avalar_FlySprite(sprite, dt);
                break;
            case kSpriteArrived:
                Avalar_SpriteArrived(sprite, notes);
                break;
            case kSpriteDone:
                sprite->alpha_124_19 = 0;
                marker_despawn(sSprites[i]);
                sSprites[i] = NULL;
                break;
            default:
                break;
        }
    }
    if (empty >= kChaseSprites) {
        sChase.phase = kPhaseWobble;
        sChase.paidBack = notes;
        local->timer = 0.0f;
    }
}

// ---------------------------------------------------------- Back on his feet

void Avalar_Wobble(Actor* self, ChaseLocal* local, f32 dt) {
    if (local->timer == 0.0f) {
        sChase.level = false;
        sChase.swing = 0.0f;
        sChase.swingPull = 2.0f;
        sChase.swingUp = true;
        sChase.down = false;
        sChase.damping = false;
        sChase.swingFrames = 0;
        sChase.levelAt = 0.0f;
    }
    local->timer += dt;
    f32 pitch = self->pitch;
    if (180.0f < pitch) {
        pitch -= 360.0f;
    }
    if (sChase.level) {
        self->pitch = (pitch < 0.0f) ? pitch + 360.0f : pitch;
    } else {
        if (!sChase.down && -70.0f < pitch) {
            self->position[1] = CorruptedJiggies_Approach(self->position[1], sChase.homeY, 1.0f);
            sChase.down = self->position[1] == sChase.homeY;
        }
        if (sChase.damping) {
            pitch = CorruptedJiggies_Approach(pitch, 0.0f, 2.0f);
            if (pitch == 0.0f) {
                sChase.level = true;
                sChase.levelAt = local->timer;
            }
            self->pitch = (pitch < 0.0f) ? pitch + 360.0f : pitch;
            if (!sChase.level) {
                return;
            }
        } else {
            sChase.swing += (pitch < 0.0f) ? sChase.swingPull : -sChase.swingPull;
            if (sChase.swingUp ? (0.0f < pitch) : (pitch < 0.0f)) {
                // Crossing level again within three frames, it settles
                if (sChase.swingFrames < 3) {
                    sChase.damping = true;
                }
                sChase.swingPull *= 1.25f;
                sChase.swing *= 0.5f;
                sChase.swingUp = !sChase.swingUp;
                sChase.swingFrames = 0;
            } else {
                sChase.swingFrames++;
            }
            pitch += sChase.swing;
            self->pitch = (pitch < 0.0f) ? pitch + 360.0f : pitch;
            return;
        }
    }
    if (0.1f < local->timer - sChase.levelAt) {
        sChase.settled = true;
        sChase.fled = false;
        sChase.phase = kPhaseFlee;
        local->timer = 0.0f;
    }
}

// ------------------------------------------------------ Off to the next spot

bool Avalar_LineOver() {
    const bool open = gcdialog_hasCurrentTextId();
    GcZoombox* first = (sZoomboxes != nullptr) ? sZoomboxes[0] : nullptr;
    GcZoombox* second = (sZoomboxes != nullptr) ? sZoomboxes[1] : nullptr;
    if (!sChase.dialogSeen) {
        if (!open || (first == nullptr && second == nullptr)) {
            return false;
        }
        sChase.dialogSeen = true;
    }
    if (first != nullptr && first->portrait_id == kMoneybagsPortrait && first->str_cnt != 0) {
        sChase.spoke = true;
        return !open || sChase.spokeAndPassed;
    }
    if (!sChase.spoke) {
        return !open;
    }
    sChase.spokeAndPassed = true;
    return true;
}

void Avalar_DropLookAt() {
    if (s_length < 2) {
        return;
    }
    s_lookat_stack[s_length - 2] = s_lookat_stack[s_length - 1];
    std::memset(&s_lookat_stack[s_length - 1], 0, sizeof(PlayerLookAt));
    s_length--;
}

void Avalar_Fly(Actor* self) {
    const f32* to = Avalar_Stage(sChase.stage).flee;
    f32 turn = self->yaw;
    if (!(CorruptedJiggies_Distance(to, self->position) < 50.0f)) {
        turn = CorruptedJiggies_AngleTo(self->yaw, self->position[0] - to[0], self->position[2] - to[2]) - 180.0f;
        if (turn < -180.0f) {
            turn += 360.0f;
        }
    }
    self->yaw =
        CorruptedJiggies_ApproachAngle(self->yaw, mlNormalizeAngle(turn + self->yaw), 0.25f, (0.0f < turn) ? 1 : 2);
    if (fabsf(turn) < 25.0f) {
        sChase.turned = true;
    } else if (!sChase.turned) {
        return;
    }
    f32 pitch = self->pitch;
    if (180.0f <= pitch) {
        pitch -= 360.0f;
    }
    self->pitch = mlNormalizeAngle(CorruptedJiggies_ApproachAngle(pitch, -30.0f, 0.1f, 2));
    sChase.fleeSpeed += 1.0f;
    sChase.fledDistance += sChase.fleeSpeed;
    f32 path[3] = { to[0] - sChase.fleeFrom[0], to[1] - sChase.fleeFrom[1], to[2] - sChase.fleeFrom[2] };
    const f32 length = sqrtf(path[0] * path[0] + path[1] * path[1] + path[2] * path[2]);
    sChase.fledDistance = std::min(sChase.fledDistance, length);
    const f32 progress = (length > 0.0f) ? sChase.fledDistance / length : 1.0f;
    for (s32 i = 0; i < 3; i++) {
        self->position[i] = sChase.fleeFrom[i] + path[i] * progress;
    }
    if (0.7f < progress) {
        sChase.fade -= 0.12f;
        s32 shade = 0;
        if (sChase.fade < 0.0f) {
            sChase.fade = 0.0f;
        } else {
            shade = (s32)(sChase.fade * 15.0f) & 0xF;
        }
        self->alpha_124_19 = (self->alpha_124_19 & 0x0F) | (shade << 4);
    }
    if (CorruptedJiggies_Distance(self->position, to) < 30.0f && sChase.fade == 0.0f) {
        sChase.phase = kPhaseWaiting;
        sChase.fled = true;
        subaddie_set_state(self, 1);
        actor_loopAnimation(self);
    }
}

void Avalar_Flee(Actor* self, ChaseLocal* local, f32 dt) {
    if (local->timer == 0.0f) {
        sChase.waiting = true;
        std::memcpy(sChase.fleeFrom, self->position, sizeof(sChase.fleeFrom));
        sChase.fledDistance = 0.0f;
        sChase.fleeSpeed = 0.0f;
        sChase.fade = 1.0f;
        sChase.fleeAt = 0.0f;
        sChase.dialogSeen = false;
        sChase.turned = false;
        sChase.spoke = false;
        sChase.spokeAndPassed = false;
        sChase.orbSpawned = false;
        CorruptedJiggies_FacePlayer(self);
        anctrl_setPlaybackType(self->anctrl, (enum anctrl_playback_e)sChase.savedPlayback);
    }
    local->timer += dt;
    const s32 stage = sChase.stage;
    if (sChase.waiting) {
        const bool silent = stage == 2 || stage == 3;
        if (!silent && !Avalar_LineOver()) {
            return;
        }
        sChase.fleeAt = local->timer;
        sChase.waiting = false;
        if (stage < 4) {
            subaddie_set_state_with_direction(self, 2, 0.0001f, 1);
            actor_loopAnimation(self);
        }
        Avalar_DropLookAt();
        CorruptedJiggies_SetMapFlag(kInputLockMapFlag, true);
        func_8028F918(0);
    }
    if (stage < 4) {
        Avalar_Fly(self);
        return;
    }
    // From stage 4 he stays put and leaves orb 6 behind
    if (!sChase.orbSpawned) {
        CorruptedJiggies_SpawnAvalarOrb(6, kOrbSix);
        sChase.orbSpawned = true;
        return;
    }
    if (0.7f < local->timer - sChase.fleeAt) {
        sChase.fled = true;
        sChase.phase = kPhaseWaiting;
    }
}

// -------------------------------------------------------------- The collider

void Collider_Update(Actor* self) {
    CorruptedJiggies_SetSolid(self, true);
    Actor* moneybags = actorArray_findActorFromActorId((enum actor_e)kMoneybags);
    if (moneybags == NULL) {
        return;
    }
    std::memcpy(self->position, moneybags->position, sizeof(self->position));
    self->pitch = moneybags->pitch;
    self->pitch_ideal = moneybags->pitch_ideal;
    self->yaw = moneybags->yaw;
    self->yaw_ideal = moneybags->yaw_ideal;
    self->roll = moneybags->roll;
}

Actor* Collider_Draw(ActorMarker* marker, Gfx**, Mtx**, Vtx**) {
    return marker_getActor(marker);
}

} // namespace

void CorruptedJiggies_UpdateAvalarMoneybags(Actor* self) {
    auto* local = CorruptedJiggies_Local<ChaseLocal>(self);
    CorruptedJiggies_EaseNoteCounter(false, sChase.paying && (sChase.paidShare <= 0.02f || 0.96f <= sChase.paidShare));
    const f32 dt = time_getDelta();
    if (sChase.phase == kPhaseWaiting) {
        CorruptedJiggies_FacePlayer(self);
        if (!sChase.paying) {
            const Stage& stage = Avalar_Stage(sChase.stage);
            self->alpha_124_19 |= 0xF0;
            sChase.settled = false;
            self->pitch = 0.0f;
            std::memcpy(self->position, stage.spawn, sizeof(self->position));
        }
    }
    if (sChase.talk == kTalkChasing && Avalar_Hit(self)) {
        sChase.talk = kTalkHit;
        sChase.phase = kPhaseHit;
    }
    switch (sChase.phase) {
        case kPhaseHit:
            Avalar_StartHop(self, local);
            break;
        case kPhaseHop:
            Avalar_Hop(self, local, dt);
            break;
        case kPhasePay:
            Avalar_Pay(local, dt);
            break;
        case kPhaseWobble:
            Avalar_Wobble(self, local, dt);
            break;
        case kPhaseFlee:
            Avalar_Flee(self, local, dt);
            break;
        default:
            break;
    }
}

s32 CorruptedJiggies_GetAvalarRefund() {
    s32 refund = 0;
    for (s32 i = 0; i < std::min(sChase.stage, (s32)std::size(kStages)); i++) {
        refund += kStages[i].notes;
    }
    if (sChase.paying && sChase.stage < kLastStage) {
        refund += sChase.paidBack;
    }
    return refund;
}

void CorruptedJiggies_EnableAvalarMoneybags() {
    CorruptedJiggies_AddActor({ .actorId = kCollider,
                                .model = CorruptedJiggies_Asset(0x1616),
                                .flags = 0,
                                .update = Collider_Update,
                                .draw = Collider_Draw });

    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        sMapLoads++;
        std::fill(std::begin(sSprites), std::end(sSprites), nullptr);
    });
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { Avalar_Drive(); });
    REGISTER_LISTENER(OnDialogUpdate, EVENT_PRIORITY_NORMAL,
                      [](IEvent* event) { sZoomboxes = (GcZoombox**)((OnDialogUpdate*)event)->zoomboxes; });
}
