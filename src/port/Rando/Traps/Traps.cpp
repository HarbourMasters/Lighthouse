#include "Traps.h"

#include <algorithm>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Rando.h"
#include "port/ShipInit.hpp"

#include "functions.h"

extern "C" {
#include "bk_time.h"
#include "core2/abilityprogress.h"
#include "core2/particle.h"
#include "core2/statetimer.h"

extern struct {
    s32 damage;
    s32 state;
} D_8037C1C0;
extern f32 D_80364A98;
extern f32 D_80364A9C;
extern f32 D_80364AA0;
extern f32 D_80364AAC;
extern f32 D_80364AB0;
extern f32 D_80364ABC;

void set_turbo_duration(f32 duration);
}

namespace Rando {
namespace Traps {
constexpr f32 kSlideSeconds = 3.0f;
constexpr f32 kSlowSeconds = 10.0f;
constexpr f32 kSlowSpeed = 0.15f;
constexpr f32 kSlowJump = 0.75f;
constexpr s32 kTrainersTempo = 315648;
constexpr s32 kSlowTempo = 600000;
constexpr s32 kPutOnFrames = 10;
constexpr f32 kBlastDistance = 60.0f;

struct TrotSpeeds {
    f32 min;
    f32 max;
    f32 steep;
    f32 slowestStep;
    f32 fastestStep;
    f32 jump;
};

static bool sSlowed;
static f32 sSlowLeft;
static TrotSpeeds sTrainers;
static s32 sPutOnFrames;
static f32 sPutOnSeconds;
static bool sTakeOff;

static bool IsBanjoOnGround() {
    const enum bs_e state = (enum bs_e)bs_getState();
    const bool isBusy = (state >= BS_92_ANT_DRONE && state <= BS_9D_BEE_DRONE) || state == BS_A4_WONDERWING_DRONE ||
                        bscarry_inSet(state);
    return !isBusy && player_getTransformation() == TRANSFORM_1_BANJO &&
           player_getWaterState() == BSWATERGROUP_0_NONE && player_movementGroup() == BSGROUP_0_NONE &&
           player_isStable();
}

static void SetTrainerSpeeds(const TrotSpeeds& speeds) {
    D_80364A98 = speeds.min;
    D_80364A9C = speeds.max;
    D_80364AA0 = speeds.steep;
    D_80364AAC = speeds.slowestStep;
    D_80364AB0 = speeds.fastestStep;
    D_80364ABC = speeds.jump;
}

static void SetTrainersTempo(s32 tempo) {
    func_8025AEA0(COMUSIC_57_TURBO_TRAINERS, tempo);
    func_8025AEA0(COMUSIC_8A_GETTING_TURBO_TRAINERS, tempo);
}

static void StartSlowSneakers() {
    sTrainers = { D_80364A98, D_80364A9C, D_80364AA0, D_80364AAC, D_80364AB0, D_80364ABC };
    SetTrainerSpeeds({ sTrainers.min * kSlowSpeed, sTrainers.max * kSlowSpeed, sTrainers.max * kSlowSpeed,
                       sTrainers.slowestStep / kSlowSpeed, sTrainers.fastestStep / kSlowSpeed,
                       sTrainers.jump * kSlowJump });
    sSlowed = true;
    sSlowLeft = kSlowSeconds;
    sPutOnFrames = 0;
    sPutOnSeconds = 0.0f;
}

static void EndSlowSneakers() {
    if (sSlowed) {
        sSlowed = false;
        SetTrainerSpeeds(sTrainers);
        SetTrainersTempo(kTrainersTempo);
    }
}

static void UpdateSlowSneakers() {
    if (getGameMode() != GAME_MODE_3_NORMAL) {
        return;
    }
    const enum bs_e state = (enum bs_e)bs_getState();
    if (sTakeOff) {
        if (!bsbtrot_inSet(state) || state == BS_17_BTROT_EXIT || stateTimer_isActive(STATE_TIMER_3_TURBO_TALON)) {
            sTakeOff = false;
        } else if (player_isStable()) {
            bs_setState(BS_17_BTROT_EXIT);
            sTakeOff = false;
        }
    }
    if (!sSlowed) {
        return;
    }
    const f32 worn = stateTimer_get(STATE_TIMER_3_TURBO_TALON);
    if (worn > std::max(sSlowLeft, sPutOnSeconds) + 0.5f) {
        EndSlowSneakers();
    } else if (worn > 0.0f) {
        sSlowLeft = worn;
        sPutOnSeconds = 0.0f;
        SetTrainersTempo(kSlowTempo);
        if (bsbtrot_inSet(state) && player_isSliding()) {
            bs_setState(BS_32_SLIDE);
        }
    } else if ((sSlowLeft -= time_getDelta()) <= 0.0f) {
        baflag_clear(BA_FLAG_10_TOUCHING_TURBO_TRAINERS);
        EndSlowSneakers();
        sTakeOff = !ability_hasLearned(ABILITY_10_TALON_TROT);
    } else if (sPutOnFrames > 0) {
        sPutOnFrames--;
    } else if (IsBanjoOnGround() && !player_isSliding()) {
        baflag_set(BA_FLAG_10_TOUCHING_TURBO_TRAINERS);
        set_turbo_duration(sSlowLeft);
        bs_checkInterrupt(BS_INTR_1A);
        sPutOnFrames = kPutOnFrames;
        sPutOnSeconds = sSlowLeft;
    }
}

static void EmitBlast(f32 position[3]) {
    func_802BB3DC(0, 60.0f, 0.9f);
    ParticleEmitter* emitter = partEmitMgr_newEmitter(1);
    particleEmitter_setSprite(emitter, ASSET_4A0_SPRITE_EXPLOSION);
    particleEmitter_setFade(emitter, 0.1f, 0.2f);
    particleEmitter_setDrawMode(emitter, PART_EMIT_NO_LOOP);
    particleEmitter_setStartingFrameRange(emitter, 0, 0);
    particleEmitter_setParticleFramerateRange(emitter, 4.0f, 4.0f);
    particleEmitter_setSpawnPositionRange(emitter, 0.0f, 60.0f, 0.0f, 0.0f, 60.0f, 0.0f);
    particleEmitter_setPosition(emitter, position);
    particleEmitter_setStartingScaleRange(emitter, 1.0f, 1.0f);
    particleEmitter_setFinalScaleRange(emitter, 2.7f, 2.7f);
    particleEmitter_setParticleLifeTimeRange(emitter, 0.5f, 0.5f);
    particleEmitter_setParticleVelocityRange(emitter, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    particleEmitter_emitN(emitter, 1);
    func_8030E760(SFX_1B_EXPLOSION_1, 1.0f, 0x7d00);
}

bool Spring(RandoItemId randoItemId) {
    const enum bs_e state = (enum bs_e)bs_getState();
    if (bsjig_inJiggyJig(state) || baflag_isTrue(BA_FLAG_1B_TRANSFORMING) ||
        player_movementGroup() == BSGROUP_D_TRANSFORMING) {
        return false;
    }
    const bool isBanjoOnGround = IsBanjoOnGround();
    const bool canBeHit =
        player_movementGroup() != BSGROUP_3_WONDERWING && baiFrame_getState() != 3 && baMarker_isCollidable();
    switch (randoItemId) {
        case RI_TRAP_DAMAGE:
            if (!canBeHit || !player_checkHazardInterrupt(0xD)) {
                return false;
            }
            if (item_empty(ITEM_14_HEALTH)) {
                bs_checkInterrupt(BS_INTR_13_FF_DEATH_SQUARE);
            }
            return true;
        case RI_TRAP_EXPLOSION: {
            f32 blast[3];
            f32 ahead[3];
            player_getPosition(blast);
            func_802589E4(ahead, player_getYaw(), kBlastDistance);
            blast[0] += ahead[0];
            blast[2] += ahead[2];
            if (!canBeHit || !func_8028F5F8(blast)) {
                return false;
            }
            EmitBlast(blast);
            if (item_empty(ITEM_14_HEALTH)) {
                bs_checkInterrupt(BS_INTR_13_FF_DEATH_SQUARE);
            }
            return true;
        }
        case RI_TRAP_SLIDE:
            if (!isBanjoOnGround || stateTimer_isActive(STATE_TIMER_5_UNKNOWN)) {
                return false;
            }
            stateTimer_set(STATE_TIMER_5_UNKNOWN, kSlideSeconds);
            return true;
        case RI_TRAP_SLOW:
            if (!isBanjoOnGround || sSlowed || stateTimer_isActive(STATE_TIMER_3_TURBO_TALON)) {
                return false;
            }
            StartSlowSneakers();
            return true;
        case RI_TRAP_STUN:
            if (!isBanjoOnGround || state == BS_72_SPLAT) {
                return false;
            }
            D_8037C1C0.damage = 0;
            bs_setState(BS_72_SPLAT);
            return true;
        default:
            return true;
    }
}

static void RegisterTraps_Init() {
    if (!IS_RANDO) {
        EndSlowSneakers();
    }

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) { UpdateSlowSneakers(); });

    COND_VB_SHOULD(VB_TAKE_OFF_TURBO_TRAINERS, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (sSlowed) {
            *should = false;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterTraps_Init, { "IS_RANDO" });

} // namespace Traps
} // namespace Rando
