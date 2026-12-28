#include "Traps.h"

#include <algorithm>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Rando.h"
#include "port/ShipInit.hpp"

#include "functions.h"

extern "C" {
#include "bk_time.h"
#include "core2/ba/anim.h"
#include "core2/ba/physics.h"
#include "core2/particle.h"
#include "core2/playerposition.h"
#include "core2/statetimer.h"

extern struct {
    s32 damage;
    s32 state;
} D_8037C1C0;
extern f32 D_8037D528;
extern s32 D_80383314;
}

namespace Rando {
namespace Traps {
constexpr f32 kBlastDistance = 60.0f;
constexpr f32 kSlideSeconds = 3.0f;
constexpr f32 kSlowSeconds = 10.0f;
constexpr f32 kSlowSpeed = 0.3f;
constexpr f32 kTickingSeconds = 5.0f; // basfx_updateClockSfxSource
constexpr s32 kTrainersTempo = 315648;
constexpr s32 kSlowTempo = 600000;
constexpr s32 kNoPlayerMusic = 1; // D_80383310
constexpr s32 kWadingBootsMusic = 2;
constexpr s32 kTrainersMusic = 4;

static f32 sSlideLeft;
static f32 sSlowLeft;
static bool sIsStepSlowed;
static bool sIsStunned;
static bool sIsKnocking;

static bool IsHeldByGame() {
    const enum bs_e state = (enum bs_e)bs_getState();
    const enum bsgroup_e group = player_movementGroup();
    const bool isDrone = (state >= BS_92_ANT_DRONE && state <= BS_9D_BEE_DRONE) || state == BS_A4_WONDERWING_DRONE;
    const bool isOnSled = state == BS_7C_SLED || group == BSGROUP_C_WALRUS_SLED;
    return (isDrone && group != BSGROUP_4_LOOK) || isOnSled || state == BS_42_DINGPOT || state == BS_5B_CARRY_THROW ||
           balookat_getState() != 0 || bsjig_inJiggyJig(state) || group == BSGROUP_D_TRANSFORMING;
}

static bool IsBanjoOnFoot() {
    const enum bsgroup_e group = player_movementGroup();
    const bool isOnFoot = group == BSGROUP_0_NONE || group == BSGROUP_B_ATTACKING || group == BSGROUP_8_TROT ||
                          group == BSGROUP_6_TURBO_TALON_TRAINERS;
    return isOnFoot && !bscarry_inSet((enum bs_e)bs_getState()) && player_getTransformation() == TRANSFORM_1_BANJO &&
           player_getWaterState() == BSWATERGROUP_0_NONE;
}

static bool CanBeHit() {
    return baiFrame_getState() != 3 && baMarker_isCollidable();
}

static bool Knock() {
    sIsKnocking = true;
    const bool isKnocked = CanBeHit() && player_checkHazardInterrupt(0xD);
    sIsKnocking = false;
    return isKnocked;
}

static bool IsRacingBoggy() {
    return comusic_isTrackQueued(COMUSIC_3A_FP_BOGGY_RACE);
}

static void UpdateSlide() {
    if (sSlideLeft <= 0.0f || getGameMode() != GAME_MODE_3_NORMAL) {
        return;
    }
    sSlideLeft = std::max(sSlideLeft - time_getDelta(), 0.0f);
    if (bs_getState() == BS_32_SLIDE) {
        stateTimer_set(STATE_TIMER_5_UNKNOWN, std::max(stateTimer_get(STATE_TIMER_5_UNKNOWN), sSlideLeft));
        D_8037D528 = std::max(D_8037D528, sSlideLeft);
    }
}

static void SetTrainersTempo(s32 tempo) {
    func_8025AEA0(COMUSIC_57_TURBO_TRAINERS, tempo);
    func_8025AEA0(COMUSIC_8A_GETTING_TURBO_TRAINERS, tempo);
}

static void EndSlow() {
    if (sSlowLeft > 0.0f) {
        sSlowLeft = 0.0f;
        SetTrainersTempo(kTrainersTempo);
    }
}

static void SlowMove(f32 next[3]) {
    const BaPhysicsType physics = baphysics_get_type();
    if (IsHeldByGame() || physics == BA_PHYSICS_GOTO || physics == BA_PHYSICS_TRANSFORM) {
        return;
    }
    f32 position[3];
    playerPosition_get(position);
    if (physics == BA_PHYSICS_CLIMB) {
        next[1] = position[1] + (next[1] - position[1]) * kSlowSpeed;
    } else {
        next[0] = position[0] + (next[0] - position[0]) * kSlowSpeed;
        next[2] = position[2] + (next[2] - position[2]) * kSlowSpeed;
    }
    const AnimUpdateType animation = baanim_getUpdateType();
    sIsStepSlowed = animation == BAANIM_UPDATE_2_SCALE_HORZ || animation == BAANIM_UPDATE_3_SCALE_VERT;
}

static void SlowAnimation(const AnimCtrl* ctrl, f32* duration) {
    if (sIsStepSlowed && ctrl == baanim_getAnimCtrlPtr()) {
        sIsStepSlowed = false;
        *duration /= kSlowSpeed;
    }
}

static void UpdateSlow() {
    if (sSlowLeft <= 0.0f || getGameMode() != GAME_MODE_3_NORMAL) {
        return;
    }
    const f32 previous = sSlowLeft;
    sSlowLeft = std::max(sSlowLeft - time_getDelta(), 0.0f);
    basfx_updateClockSfxSource(previous, sSlowLeft);
    const s32 music = func_80321960();
    const bool isJingle = D_80383314 == COMUSIC_8A_GETTING_TURBO_TRAINERS;
    if (sSlowLeft == 0.0f) {
        SetTrainersTempo(kTrainersTempo);
        if (player_movementGroup() == BSGROUP_9_LONG_LEG) {
            func_803219F4(kWadingBootsMusic);
        } else if (gsworld_getMap() == MAP_27_FP_FREEZEEZY_PEAK && !isJingle &&
                   stateTimer_isActive(STATE_TIMER_3_TURBO_TALON)) {
            func_803219F4(kTrainersMusic);
        }
        return;
    }
    if (music == kNoPlayerMusic || music == kWadingBootsMusic ||
        (music == kTrainersMusic && isJingle != IsRacingBoggy())) {
        func_803219F4(kTrainersMusic);
    }
    SetTrainersTempo(kSlowTempo);
}

static void UpdateStun() {
    const enum bs_e state = (enum bs_e)bs_getState();
    if (state != BS_72_SPLAT && state != BS_20_LANDING) {
        sIsStunned = false;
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

bool IsBlocked() {
    return player_movementGroup() == BSGROUP_3_WONDERWING;
}

bool Spring(RandoItemId randoItemId) {
    if (IsHeldByGame() || sIsStunned) {
        return false;
    }
    if (IsBlocked()) {
        return true;
    }
    switch (randoItemId) {
        case RI_TRAP_DAMAGE:
            if (!CanBeHit() || !player_checkHazardInterrupt(0xD)) {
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
            if (!CanBeHit() || !func_8028F5F8(blast)) {
                return false;
            }
            EmitBlast(blast);
            if (item_empty(ITEM_14_HEALTH)) {
                bs_checkInterrupt(BS_INTR_13_FF_DEATH_SQUARE);
            }
            return true;
        }
        case RI_TRAP_SLIDE:
            if (!IsBanjoOnFoot()) {
                return Knock();
            }
            stateTimer_set(STATE_TIMER_5_UNKNOWN, kSlideSeconds);
            bs_setState(BS_32_SLIDE);
            sSlideLeft = kSlideSeconds;
            return true;
        case RI_TRAP_SLOW:
            sSlowLeft = kSlowSeconds;
            return true;
        case RI_TRAP_STUN:
            if (bs_getState() == BS_72_SPLAT) {
                return false;
            }
            if (!IsBanjoOnFoot() || !player_isStable()) {
                return Knock();
            }
            D_8037C1C0.damage = 0;
            bs_setState(BS_72_SPLAT);
            sIsStunned = true;
            return true;
        default:
            return true;
    }
}

static void RegisterTraps_Init() {
    if (!IS_RANDO) {
        EndSlow();
    }

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        UpdateSlide();
        UpdateSlow();
        UpdateStun();
    });

    COND_VB_SHOULD(VB_ITEM_ADJUST_BY_DIFF, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const s32 item = va_arg(args, s32);
        if (sIsKnocking && item == ITEM_14_HEALTH) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_MOVE_PLAYER, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (sSlowLeft > 0.0f) {
            SlowMove(va_arg(args, f32*));
        }
    });

    COND_HOOK(OnAnimCtrlSetDuration, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        const auto* ev = reinterpret_cast<OnAnimCtrlSetDuration*>(event);
        SlowAnimation(ev->ctrl, ev->duration);
    });

    COND_VB_SHOULD(VB_STOP_CLOCK_SFX, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (sSlowLeft > 0.0f && sSlowLeft < kTickingSeconds) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_PLAY_SHORT_TURBO_TRAINERS_MUSIC, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (sSlowLeft > 0.0f && !IsRacingBoggy()) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_STOP_TURBO_TRAINERS_MUSIC, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (sSlowLeft > 0.0f) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_INTERRUPT_LANDING, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (sIsStunned) {
            *should = false;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterTraps_Init, { "IS_RANDO" });

} // namespace Traps
} // namespace Rando
