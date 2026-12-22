#include <libultraship/bridge.h>
#include <algorithm>
#include <cstring>
#include <vector>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Shared/HackShared.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "actor.h"
#include "core1/midichannel.h"

extern ActorInfo chCellarHatch;
extern AnimSpriteStep D_803726A0[]; // the blue egg's sprite steps
extern ParticleStruct0s D_80384490[PARTICLE_LIMIT];
extern s32 D_80385F30[0x2C];
extern f32 D_8037C2D8[3]; // last stable position
extern f32 D_8037C2E4;    // slope slip meter
extern f32 D_8037C5B0[3];
extern f32 sPlayerPosition[3];
extern u8 D_8037BF60; // on the ground
extern u8 D_8037D4C2; // spring-pad jump
void func_8029B62C(void);
void projectile_getPosition(u8, f32[3]);
}

namespace {

constexpr ability_used_e kUsedAbilities[] = {
    ABILITY_USED_0_JUMP,  ABILITY_USED_1_FLAP,       ABILITY_USED_2_FLIP,  ABILITY_USED_3_SWIM,
    ABILITY_USED_4_CLIMB, ABILITY_USED_5_BEAK_BARGE, ABILITY_USED_6_SLIDE, ABILITY_USED_7_EGG,
};

// Idling near map 0x02's start clears all of these
constexpr u8 kFlagTermiteFollows = 0x01;
constexpr u8 kFlagMumboAngry = 0x02;
constexpr u8 kFlagSinkSound = 0x10;
constexpr u8 kFlagShwoop = 0x20;
constexpr u8 kFlagInputLock = 0x40;
constexpr u8 kFlagFlightMusic = 0x80;

u8 sFlags = 0;
u8 sDeaths = 0;
s32 sSpeedDeathTimer = 0;
s32 sNetTimer = 0;
s32 sTrapTimer = 0;
s32 sWallTimer = 0;
u16 sPadButtons = 0; // before FortFun_EditInput's edits

constexpr s32 kSfxVolume = 0x37FF;

bool FortFun_InPlay() {
    return getGameMode() == GAME_MODE_3_NORMAL && baMarker_get() != NULL;
}

void FortFun_PlaySfx(enum sfx_e sfx) {
    func_8030E760(sfx, 1.0f, kSfxVolume);
}

struct TriggerBox {
    f32 min[3];
    f32 max[3];
};

bool FortFun_InsideBox(const f32* position, const TriggerBox& box) {
    for (s32 i = 0; i < 3; i++) {
        if (position[i] <= box.min[i] || position[i] >= box.max[i]) {
            return false;
        }
    }
    return true;
}

// --------------------------------------------------------- Health and deaths

constexpr s32 kLives = 9;
constexpr s32 kHealthTotal = 3;

void FortFun_EnableHealthRules() {
    REGISTER_LISTENER(OnMapLoaded, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        D_80385F30[ITEM_15_HEALTH_TOTAL] = kHealthTotal;
        D_80385F30[ITEM_14_HEALTH] = std::min(D_80385F30[ITEM_14_HEALTH], kHealthTotal);
        D_80385F30[ITEM_16_LIFE] = kLives;
    });

    // Any fall-damage landing takes all health
    REGISTER_VB_SHOULD(VB_ITEM_ADJUST_BY_DIFF, EVENT_PRIORITY_NORMAL, {
        const s32 item = va_arg(args, s32);
        s32* diff = va_arg(args, s32*);
        if (item == ITEM_16_LIFE) {
            *should = false;
        } else if (item == ITEM_14_HEALTH && *diff < 0 && bs_getState() == BS_72_SPLAT) {
            *diff = -item_getCount(ITEM_14_HEALTH);
        }
    });
}

void FortFun_EnableDeathCount() {
    REGISTER_LISTENER(OnPlayerDeath, EVENT_PRIORITY_NORMAL, [](IEvent*) { sDeaths++; });

    // Void-outs respawn without reaching OnPlayerDeath
    REGISTER_VB_SHOULD(VB_VOID_OUT_GAME_OVER, EVENT_PRIORITY_NORMAL, {
        if (!*should) {
            sDeaths++;
        }
    });

    // The ending reads "...AND YOU ONLY DIED 000 TIMES!"
    REGISTER_LISTENER(OnDialogLoaded, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnDialogLoaded*)event;
        if (ev->textId != ASSET_B4B_DIALOG_EGGS_REFRESHER || ev->text == nullptr) {
            return;
        }
        for (s32 i = 0; i < 120; i++) {
            if (std::memcmp(ev->text + i, "DIED ", 5) == 0) {
                char* digits = ev->text + i + 5;
                digits[0] = (char)('0' + sDeaths / 100);
                digits[1] = (char)('0' + sDeaths / 10 % 10);
                digits[2] = (char)('0' + sDeaths % 10);
                break;
            }
        }
    });
}

// --------------------------------------------------------------- Story beats

void FortFun_EnableCongaJiggy() {
    REGISTER_LISTENER(OnCollectibleCollected, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnCollectibleCollected*)event;
        if (ev->kind == ANCHOR_COLLECTIBLE_JIGGY && ev->id == JIGGY_25_BGS_MAZE) {
            jiggyscore_setSpawned(JIGGY_A_MM_CONGA, 1);
            jiggyscore_setCollected(JIGGY_A_MM_CONGA, 1);
        }
    });
}

// The intro's only line opening with 'Y' is "YOU TRICK MUMBO...", and the 'N' after it is "NOOOO...!"
void FortFun_EnableMumboCue() {
    REGISTER_LISTENER(OnDialogUpdate, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnDialogUpdate*)event;
        const char* line = ev->strings[0];
        if (ev->textId != ASSET_B4C_DIALOG_BEAKBUSTER_REFRESHER || line == nullptr) {
            return;
        }
        if (!(sFlags & kFlagMumboAngry)) {
            if (line[0] == 'Y') {
                sFlags |= kFlagMumboAngry;
                coMusicPlayer_playMusic(COMUSIC_1D_MUMBO_TRANSFORMATION, 0x7FFF);
            }
        } else if (!(sFlags & kFlagTermiteFollows) && line[0] == 'N') {
            sFlags |= kFlagTermiteFollows;
            FortFun_PlaySfx(SFX_1_MUMBO_UMENAKA);
        }
    });
}

// -------------------------------------------------------------------- Actors

constexpr u8 kGruntlingCounter = 99;
constexpr f32 kDoorOpenY = 2992.0f;
constexpr f32 kBottlesY = 102.0f;
constexpr f32 kStairsY = 650.0f;
constexpr f32 kVoidOutY = -8000.0f;
constexpr f32 kBumperSpeed = 1800.0f;

constexpr s32 kActorFpDoor = 0x229;
constexpr s32 kActorGvCactus = 0x1F9;
constexpr s32 kActorFpProp = 0x22C;

struct Runaway {
    f32 radius;
    bool horizontal;
    s32 axis;
    f32 step;
    u8 soundFlag;
    enum sfx_e sfx;
};

constexpr Runaway kJiggyRunaway = { 181.0f, true, 1, 80.0f, kFlagShwoop, SFX_C7_SHWOOP };
constexpr Runaway kFpDoorRunaway = { 250.0f, true, 2, 80.0f, kFlagShwoop, SFX_C7_SHWOOP };
constexpr Runaway kCactusRunaway = { 350.0f, false, 1, 80.0f, kFlagShwoop, SFX_C7_SHWOOP };
constexpr Runaway kFpPropRunaway = { 250.0f, true, 1, -40.0f, kFlagSinkSound, SFX_61_CARTOONY_FALL };

void FortFun_RunAway(Actor* actor, const Runaway& runaway) {
    f32 player[3];
    player_getPosition(player);
    const f32 distance = runaway.horizontal ? ml_vec3f_horizontal_distance_zero_likely(actor->position, player)
                                            : ml_vec3f_distance(actor->position, player);
    if (distance > runaway.radius) {
        return;
    }
    actor->position[runaway.axis] += runaway.step;
    if (!(sFlags & runaway.soundFlag)) {
        sFlags |= runaway.soundFlag;
        FortFun_PlaySfx(runaway.sfx);
    }
}

void FortFun_RunAwayTick(IEvent* event) {
    Actor* actor = ((OnActorTick*)event)->actor;
    switch (actor->modelCacheIndex) {
        case kActorFpDoor:
            FortFun_RunAway(actor, kFpDoorRunaway);
            break;
        case kActorGvCactus:
            FortFun_RunAway(actor, kCactusRunaway);
            break;
        case kActorFpProp:
            FortFun_RunAway(actor, kFpPropRunaway);
            break;
        default:
            break;
    }
}

void FortFun_EnableActorTweaks() {
    // Hits land on Banjo, and the Gruntling's counter refills
    COND_ID_HOOK(OnActorTick, ACTOR_3C0_GRUNTLING_BLACK, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        Actor* actor = ((OnActorTick*)event)->actor;
        if (actor->unk166 == kGruntlingCounter) {
            return;
        }
        const s32 health = item_adjustByDiffWithHud(ITEM_14_HEALTH, ((s32)actor->unk166 - kGruntlingCounter) / 25);
        actor->unk166 = kGruntlingCounter;
        if (health == 0) {
            bs_setState(BS_41_DIE);
        }
    });

    // B+L+R held during the intro talk drops the boom box on Banjo
    COND_ID_HOOK(OnActorTick, ACTOR_2A4_BOOM_BOX_SLOW, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        constexpr u16 kSkipCombo = B_BUTTON | L_TRIG | R_TRIG;
        Actor* actor = ((OnActorTick*)event)->actor;
        f32 player[3];
        player_getPosition(player);
        if (bs_getState() != BS_73_UNKNOWN || (sPadButtons & kSkipCombo) != kSkipCombo ||
            ml_vec3f_horizontal_distance_zero_likely(actor->position, player) > 300.0f) {
            return;
        }
        D_80385F30[ITEM_14_HEALTH] = 0;
        actor->position[0] = player[0];
        actor->position[1] = player[1];
        actor->position[2] = player[2] + 40.0f;
    });

    COND_ID_HOOK(OnActorTick, ACTOR_2E0_TTC_STAIRS_1, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        f32 player[3];
        player_getPosition(player);
        if (player[1] <= kVoidOutY && actorArray_findActorFromActorId(ACTOR_225_RAREWARE_BOX) == NULL) {
            ((OnActorTick*)event)->actor->position[1] = kStairsY;
        }
    });

    COND_ID_HOOK(OnActorTick, ACTOR_20F_RBB_ENTRANCE_DOOR, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        if (item_getCount(ITEM_26_JIGGY_TOTAL) >= 10) {
            ((OnActorTick*)event)->actor->position[1] = kDoorOpenY;
        }
    });

    // Only map 0x02's jiggy at x 4710 qualifies, and it stops once above 1600
    COND_ID_HOOK(OnActorTick, ACTOR_46_JIGGY, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        Actor* actor = ((OnActorTick*)event)->actor;
        f32 player[3];
        player_getPosition(player);
        if (player[0] >= 4500.0f && actor->position[1] <= 1600.0f) {
            FortFun_RunAway(actor, kJiggyRunaway);
        }
    });
    COND_ID_HOOK(OnActorTick, kActorFpDoor, EVENT_PRIORITY_NORMAL, true, FortFun_RunAwayTick);
    COND_ID_HOOK(OnActorTick, kActorGvCactus, EVENT_PRIORITY_NORMAL, true, FortFun_RunAwayTick);
    COND_ID_HOOK(OnActorTick, kActorFpProp, EVENT_PRIORITY_NORMAL, true, FortFun_RunAwayTick);

    COND_ID_HOOK(OnActorTick, ACTOR_37A_BOTTLES, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        if (gsworld_getMap() != MAP_C_MM_TICKERS_TOWER && sDeaths > 0) {
            ((OnActorTick*)event)->actor->position[1] = kBottlesY;
        }
    });

    COND_ID_HOOK(OnActorTick, ACTOR_5_TERMITE, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        if (!(sFlags & kFlagTermiteFollows)) {
            return;
        }
        Actor* actor = ((OnActorTick*)event)->actor;
        player_getPosition(actor->position);
        actor->position[0] += 200.0f;
        actor->scale = 0.5f;
    });

    COND_ID_HOOK(OnActorTick, ACTOR_3C7_FF_PRIZE_GRUNTY_DOLL, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        Actor* actor = ((OnActorTick*)event)->actor;
        f32 player[3];
        player_getPosition(player);
        if (ml_vec3f_distance(player, actor->position) > 200.0f) {
            return;
        }
        f32 velocity[3];
        ml_vec3f_diff_copy(velocity, player, actor->position);
        ml_vec3f_normalize(velocity);
        ml_vec3f_scale(velocity, kBumperSpeed);
        baflag_clear(BA_FLAG_5_HAS_PECKED);
        baflag_clear(BA_FLAG_12_HAS_FLAPPED);
        bs_setState(BS_5_JUMP);
        baphysics_set_velocity(velocity);
        FortFun_PlaySfx(SFX_2D_KABOING);
    });
}

// ----------------------------------------------------------- Map model edits

// 0x00030000 carries the water-surface bits the player's floor queries skip
constexpr s32 kNetFlagsOff = 0x00030000;
constexpr u32 kNetFlagsOn = 0x88000001;
constexpr u8 kNetTag = 0xFA;  // XLU green
constexpr u8 kWallTag = 0xFD; // OPA blue

std::vector<Vtx*> sNetVertices;
std::vector<BKCollisionTriangle*> sNetTris;
std::vector<Vtx*> sWallVertices;

void FortFun_CacheTagged(BKModelBin* bin, s32 channel, u8 tag, std::vector<Vtx*>& out) {
    out.clear();
    if (bin == nullptr || bin->vtx_list_offset == 0) {
        return;
    }
    BKVertexList* list = modelbin_getVtxList(bin);
    for (s32 i = 0; i < list->count; i++) {
        if (list->vertices[i].v.cn[channel] == tag) {
            out.push_back(&list->vertices[i]);
        }
    }
}

void FortFun_SetNet(bool on) {
    for (Vtx* vertex : sNetVertices) {
        vertex->v.cn[0] = on ? 0xFF : 0x9B;
        vertex->v.cn[3] = on ? 0xFF : 0xCD;
    }
    for (BKCollisionTriangle* tri : sNetTris) {
        tri->flags = on ? (s32)kNetFlagsOn : kNetFlagsOff;
    }
}

// The trap floor drops out of the opaque model's collision, every cell's copy
void FortFun_RemoveTriangle(const BKCollisionTriangle& floor) {
    const BKCollisionTriangle removed = floor; // floor is the player's cached copy of it
    BKCollisionTriangle* tri;
    BKCollisionTriangle* end;
    for (collisionList_getTris(modelbin_getCollisionList(mapModel_getModelBin(0)), &tri, &end); tri < end; tri++) {
        if (std::memcmp(tri, &removed, sizeof(removed)) == 0) {
            std::memset(tri, 0, sizeof(*tri));
        }
    }
}

// Map model bins reload on every map load
void FortFun_EnableMapEdits() {
    REGISTER_LISTENER(OnMapLoaded, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        BKModelBin* xlu = mapModel_getModelBin(1);
        FortFun_CacheTagged(mapModel_getModelBin(0), 2, kWallTag, sWallVertices);
        FortFun_CacheTagged(xlu, 1, kNetTag, sNetVertices);
        sNetTris.clear();
        if (BKCollisionList* collision = modelbin_getCollisionList(xlu)) {
            BKCollisionTriangle* tri;
            BKCollisionTriangle* end;
            for (collisionList_getTris(collision, &tri, &end); tri < end; tri++) {
                if (tri->flags == kNetFlagsOff) {
                    sNetTris.push_back(tri);
                }
            }
        }
        if (sNetTimer > 0) {
            FortFun_SetNet(true);
        }
    });
}

// ------------------------------------------------------------ Per-tick rules

constexpr f32 kStartAnchor[3] = { -1061.0f, 101.0f, 0.0f };
constexpr TriggerBox kWindBox = { { -760.0f, 90.0f, 1288.0f }, { 0.0f, 310.0f, 1560.0f } };
constexpr TriggerBox kTrotBanBox = { { -2700.0f, 400.0f, -3200.0f }, { -900.0f, 1500.0f, -1700.0f } };
constexpr f32 kWindForce = 5376.0f;

constexpr s32 kSpeedDeathTicks = 120;
constexpr f32 kSpeedDeathSpeed = 2000.0f;
constexpr s32 kNetTicks = 88;
constexpr u32 kTrapFlags = 0x88000800;
constexpr s32 kTrapTicks = 112;
constexpr s32 kTrapRespawnTick = 27;
constexpr f32 kTrapRise = 1.75f;

constexpr f32 kEggTarget[3] = { 527.0f, 384.0f, 4246.0f };
constexpr s32 kWallTicks = 60;
constexpr s32 kWallSlideTicks = 30;
constexpr f32 kWallOpenX = 670.0f;
constexpr f32 kWallTravel = 144.0f;

void FortFun_UpdateIdleMusic(f32* position) {
    const s32 state = bs_getState();
    if (state == BS_1_IDLE && sFlags != 0) {
        f32 anchor[3] = { kStartAnchor[0], kStartAnchor[1], kStartAnchor[2] };
        if (ml_vec3f_horizontal_distance_zero_likely(anchor, position) <= 1000.0f) {
            sFlags = 0;
            coMusicPlayer_playMusic(COMUSIC_55_BGS_MR_VILE, 0);
        }
    }
    if (state == BS_1_IDLE || state == BS_73_UNKNOWN) {
        coMusicPlayer_playMusic(COMUSIC_55_BGS_MR_VILE, 0);
    }
}

// modelAppendages_hideTurboTrainers() is true while Turbo Talon is on
f32 FortFun_TurboTrotMultiplier() {
    if (!modelAppendages_hideTurboTrainers()) {
        return 0.0f;
    }
    switch (bs_getState()) {
        case BS_8_BTROT_JUMP:
        case BS_71_BTROT_FALL:
            return 1.1875f;
        case BS_16_BTROT_WALK:
            return 1.375f;
        default:
            return 0.0f;
    }
}

void FortFun_UpdateTurboTrot() {
    if (sSpeedDeathTimer > 0) {
        sSpeedDeathTimer--;
    }
    const f32 multiplier = FortFun_TurboTrotMultiplier();
    if (multiplier == 0.0f) {
        return;
    }
    if (sSpeedDeathTimer == 0 && baphysics_get_horizontal_velocity() >= kSpeedDeathSpeed) {
        sSpeedDeathTimer = kSpeedDeathTicks;
        sDeaths++;
    }
    f32 velocity[3];
    baphysics_get_velocity(velocity);
    velocity[0] *= multiplier;
    velocity[2] *= multiplier;
    baphysics_set_velocity(velocity);
}

void FortFun_UpdateSlope() {
    if (D_8037BF60 && D_8037C2E4 > 0.0f && D_8037C2E4 <= 0.9f) {
        D_8037C2E4 = 1.0f;
        FortFun_PlaySfx(SFX_C7_SHWOOP);
    }
}

// Holding vy at 200 keeps bsbfly_enter_update from ever starting the flight
void FortFun_UpdateFlightPad() {
    if (bs_getState() != BS_23_FLY_ENTER || D_8037BF60) {
        return;
    }
    baphysics_set_vertical_velocity(200.0f);
    yaw_set(yaw_get() + 10.0f);
    yaw_setIdeal(yaw_get());
    if (!(sFlags & kFlagFlightMusic)) {
        sFlags |= kFlagFlightMusic;
        func_8025A388(0, 1250);
        func_8025AB00();
        midichannel_incOrDecCounter(false);
        coMusicPlayer_playMusic(COMUSIC_55_BGS_MR_VILE, 0x7FFF);
    }
}

void FortFun_UpdateNet() {
    if (sNetTimer == 0 && D_8037C2D8[1] >= 2000.0f && baphysics_get_vertical_velocity() <= -2500.0f) {
        sNetTimer = kNetTicks;
        FortFun_PlaySfx(SFX_112_TINKER_ATTENTION);
        FortFun_SetNet(true);
    }
    if (sNetTimer > 0 && --sNetTimer == 0) {
        FortFun_SetNet(false);
    }
}

void FortFun_UpdateWind(const f32* position) {
    if (!FortFun_InsideBox(position, kWindBox)) {
        return;
    }
    f32 velocity[3];
    baphysics_get_velocity(velocity);
    velocity[0] += kWindForce * time_getDelta();
    baphysics_set_velocity(velocity);
}

// The respawn counts the death through OnPlayerDeath
void FortFun_UpdateTrap() {
    BKCollisionTriangle* floor = func_8029463C();
    if (sTrapTimer == 0 && (u32)floor->flags == kTrapFlags && player_isStable()) {
        FortFun_PlaySfx(SFX_EA_GRUNTY_LAUGH_1);
        sFlags |= kFlagInputLock;
        sTrapTimer = kTrapTicks;
        FortFun_RemoveTriangle(*floor);
    }
    if (sTrapTimer == 0) {
        return;
    }
    if (--sTrapTimer == kTrapRespawnTick) {
        FortFun_PlaySfx(SFX_85_ROUGH_COUGH);
        func_8029B62C();
    }
    f32 still[3] = {};
    bs_setState(BS_7_CROUCH);
    sPlayerPosition[1] = D_8037C5B0[1] = D_8037C5B0[1] + kTrapRise;
    baphysics_set_velocity(still);
}

void FortFun_UpdateTrotBan(const f32* position) {
    if (!FortFun_InsideBox(position, kTrotBanBox) || func_802946A8() == NULL) {
        return;
    }
    switch (bs_getState()) {
        case BS_8_BTROT_JUMP:
        case BS_15_BTROT_IDLE:
        case BS_16_BTROT_WALK:
        case BS_45_BTROT_SLIDE:
            bs_setState(BS_17_BTROT_EXIT);
            break;
        default:
            break;
    }
}

void FortFun_CheckEggTarget() {
    if (sWallTimer != 0 || gsworld_getMap() != MAP_2_MM_MUMBOS_MOUNTAIN) {
        return;
    }
    f32 target[3] = { kEggTarget[0], kEggTarget[1], kEggTarget[2] };
    for (ParticleStruct0s& particle : D_80384490) {
        if (!particle.isInUse || particle.unk34 == nullptr || particle.unk34->steps != D_803726A0) {
            continue;
        }
        f32 egg[3];
        projectile_getPosition(particle.projectileIndex, egg);
        if (ml_vec3f_distance(egg, target) > 100.0f) {
            continue;
        }
        // Past 2.0 the egg frees itself without shattering
        particle.unk4 = 8.0f;
        sWallTimer = kWallTicks;
        bs_setState(BS_73_UNKNOWN);
        coMusicPlayer_playMusic(COMUSIC_42_NOTEDOOR_OPENING_FANFARE, 0x5FFF);
        return;
    }
}

// The cliff face at x 525 slides to 670 over the last 30 ticks
void FortFun_UpdateWall() {
    if (sWallTimer == 0) {
        return;
    }
    if (--sWallTimer == kWallSlideTicks) {
        bs_setState(BS_73_UNKNOWN);
    }
    if (sWallTimer > kWallSlideTicks) {
        return;
    }
    const f32 x = kWallOpenX - (f32)(s32)(kWallTravel * sWallTimer / kWallSlideTicks);
    for (Vtx* vertex : sWallVertices) {
        vertex->v.ob[0] = x;
    }
}

void FortFun_Tick() {
    if (!FortFun_InPlay()) {
        return;
    }
    f32 position[3];
    player_getPosition(position);
    FortFun_UpdateIdleMusic(position);
    FortFun_UpdateTurboTrot();
    FortFun_UpdateSlope();
    FortFun_UpdateFlightPad();
    FortFun_UpdateNet();
    FortFun_UpdateWind(position);
    FortFun_UpdateTrap();
    FortFun_UpdateTrotBan(position);
    FortFun_CheckEggTarget();
    FortFun_UpdateWall();
}

void FortFun_EditInput(IEvent* event) {
    auto* pad = static_cast<OSContPad*>(((OnControllerRead*)event)->pad);
    sPadButtons = pad->button;
    if (!FortFun_InPlay()) {
        return;
    }
    if (sFlags & kFlagInputLock) {
        pad->button = 0;
    }
    if (FortFun_TurboTrotMultiplier() != 0.0f) {
        pad->button &= ~B_BUTTON;
    }
    if (sTrapTimer > 0) {
        pad->stick_x = pad->stick_y = 0;
    }
    // Releasing A cuts these jumps short
    if (bs_getState() == BS_21_BSHOCK_CHARGE || D_8037D4C2) {
        pad->button |= A_BUTTON;
    }
}

void FortFun_ResetState(IEvent*) {
    sFlags = 0;
    sDeaths = 0;
    sSpeedDeathTimer = 0;
    sNetTimer = 0;
    sTrapTimer = 0;
    sWallTimer = 0;
}

} // namespace

u8 FortFun_GetDeaths() {
    return sDeaths;
}

// -------------------------------------------------------- Patch registration

// The hidden hatches stay inert
extern "C" void FortFun_HatchUpdate(Actor*) {
}

void RegisterFortFunPatches() {
    chCellarHatch.update_func = FortFun_HatchUpdate;
    HackShared_EnableForceAbilitiesUsed(kUsedAbilities);
    FortFun_EnableHealthRules();
    FortFun_EnableDeathCount();
    FortFun_EnableCongaJiggy();
    FortFun_EnableMumboCue();
    FortFun_EnableActorTweaks();
    FortFun_EnableMapEdits();
    REGISTER_LISTENER(OnControllerRead, EVENT_PRIORITY_NORMAL, FortFun_EditInput);
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { FortFun_Tick(); });
    REGISTER_LISTENER(OnReset, EVENT_PRIORITY_NORMAL, FortFun_ResetState);
}
