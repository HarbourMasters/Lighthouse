#include <libultraship/bridge.h>
#include <algorithm>
#include <deque>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Shared/HackShared.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "actor.h"

extern ActorInfo chMumboSign25;
extern ActorInfo chTermite;
extern ActorInfo chGrublinHood;
extern ActorInfo chBottlesBonusCursor;
extern ActorInfo gameSelect_banjoSleeping;
extern ActorInfo D_803913B4; // GV cactus
extern ActorInfo D_8038DC90; // concert Banjo
extern ActorInfo D_8038DE64; // concert Bull
extern ActorInfo D_8038DE88; // concert Frog
extern ActorInfo D_8038E1A0; // cutscene Tooty
extern ActorInfo D_8038E374; // Ugly Tooty
extern s16* D_803654B8[];    // static camera scripts
extern s32 gameNumber;

void func_802DB2AC(Actor* self);
void gameSelect_initAndUpdate(Actor* self);
}

namespace {

// ------------------------------------------------------------- Custom actors

struct CustomActorEntry {
    ActorInfo info;
    u32 flags;
};

std::deque<CustomActorEntry> sCustomActors; // a deque keeps each ActorInfo's address

void ActorHooks_StillUpdate(Actor*) {
}

Actor* ActorHooks_SpawnActor(s32 position[3], s32 yaw, ActorInfo* info, u32 flags) {
    Actor* actor = actor_new(position, yaw, info, flags);
    CorruptedJiggies_SetSolid(actor, true);
    return actor;
}

void ActorHooks_ClearSolid(Actor* self) {
    CorruptedJiggies_SetSolid(self, false);
}

constexpr ActorAnimationInfo kNoAnim = { 0, 0.0f };

constexpr ActorAnimationInfo ActorHooks_Anim(s32 hackAnim, f32 duration) {
    return { (u32)CorruptedJiggies_Asset(hackAnim), duration };
}

constexpr ActorAnimationInfo kDecor726Idle = ActorHooks_Anim(0x161F, 2.6666667f);
ActorAnimationInfo sDecor726Anims[] = {
    kNoAnim, kDecor726Idle, kDecor726Idle, kDecor726Idle, kDecor726Idle, kDecor726Idle,
};

void ActorHooks_AddDecor() {
    struct Decor {
        s16 actorId;
        s32 hackModel;
        u32 flags;
    };
    static constexpr Decor kDecor[] = {
        { 0x708, 0x1606, 0x400 }, { 0x709, 0x1607, 0x400 }, { 0x711, 0x1609, 0 },
        { 0x715, 0x160D, 0x400 }, { 0x717, 0x160F, 0x400 }, { 0x720, 0x1612, 0x400 },
        { 0x721, 0x1613, 0x400 }, { 0x723, 0x1615, 0x400 }, { 0x725, 0x1617, 0x400 },
    };
    for (const Decor& decor : kDecor) {
        CorruptedJiggies_AddActor(
            { .actorId = decor.actorId, .model = CorruptedJiggies_Asset(decor.hackModel), .flags = decor.flags });
    }
    // Drawn over 0x721 at the same spots
    CorruptedJiggies_AddActor(
        { .actorId = 0x722, .model = CorruptedJiggies_Asset(0x1614), .flags = 0x400, .update = ActorHooks_ClearSolid });
    CorruptedJiggies_AddActor({ .actorId = 0x753, .model = ASSET_3DC_MODEL_MAGIC_CARPET, .flags = 0x4000 });
    CorruptedJiggies_AddActor(
        { .actorId = 0x726, .model = CorruptedJiggies_Asset(0x162A), .flags = 0x400, .animations = sDecor726Anims });
}

// ---------------------------------------------------------------- Actor core

constexpr SpawnRewrite kSpawnRewrites[] = {
    { ACTOR_8E_CONCERT_BANJO, 0, 0x400, 0x8000 },
    { ACTOR_92_CONCERT_TOOTY, 0, 0x400, 0x8000 },
    { ACTOR_A8_BBQ_GRILL_AND_FISH, 0, 0x400, 0x8000 },
    { ACTOR_C5_CHIMPY_STUMP, 0, 0x400, 0x8000 },
    { ACTOR_F1_LEAF_BOAT, 0, 0x400, 0x8000 },
    { 0x229, 0, 0x400, 0x8000 }, // a FP house
    { ACTOR_2A9_ACORN, 0, 0x400, 0x8000 },
    { ACTOR_368_5_MUMBO_TOKEN_SIGN, 0, 0x400, 0x8000 },
    { ACTOR_36A_15_MUMBO_TOKEN_SIGN, 0, 0x400, 0x8000 },
    { ACTOR_36B_10_MUMBO_TOKEN_SIGN, 0, 0x400, 0x8000 },
    { ACTOR_36C_25_MUMBO_TOKEN_SIGN, 0, 0x400, 0x8000 },
    { 0x3E8, 0, 0, 0x8000 },
    { ACTOR_131_GOBI_2, ACTOR_FLAG_UNKNOWN_1, ACTOR_FLAG_UNKNOWN_6, 0 },
};

void ActorHooks_EnableActorCore() {
    HackShared_EnableSpawnRewrites(kSpawnRewrites);

    // Music notes take the same flag, on the CC lobby only
    REGISTER_LISTENER(OnActorNew, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnActorNew*)event;
        if (ev->info->actorId == ACTOR_51_MUSIC_NOTE && gsworld_getMap() == MAP_70_GL_CC_LOBBY) {
            *ev->flags |= 0x400;
        }
    });

    REGISTER_LISTENER(OnCubePropsRead, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        Cube* cube = ((OnCubePropsRead*)event)->cube;
        for (Prop* prop = cube->prop2Ptr; prop < cube->prop2Ptr + cube->prop2Cnt; prop++) {
            if (prop->isActorProp || prop->isModelProp) {
                continue;
            }
            if (prop->spriteProp.spriteId == 0x15) {
                prop->spriteProp.scale = 75;
            } else if (prop->spriteProp.scale == 0) {
                prop->spriteProp.scale = 50;
            }
        }
    });

    REGISTER_LISTENER(OnSpawnableActorsReset, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        for (CustomActorEntry& entry : sCustomActors) {
            spawnableActorList_add(&entry.info, ActorHooks_SpawnActor, entry.flags);
        }
    });

    ActorHooks_AddDecor();
}

// ------------------------------------------------------------ Vanilla actors

// Humanoid baddies laugh on spotting Banjo
void ActorHooks_EnableHumanoidBaddies() {
    REGISTER_VB_SHOULD(VB_HUMANOID_BADDIE_ALERT, EVENT_PRIORITY_NORMAL, {
        if (!*should) {
            return;
        }
        Actor* baddie = va_arg(args, Actor*);
        auto* local = (Humanoid_Baddies_Actor*)&baddie->local;
        const bool hood = baddie->actor_info->modelId == ASSET_52C_MODEL_GRUBLIN_HOOD;
        *should = false;
        // The byte vanilla packs unk10_12 into, read one bit low: twice the yaw count, plus unk10_8
        baddie->unk10_12 = ((local->yaw << 1) | baddie->yawFromWaypoint) & 0xF;
        if (hood) {
            subaddie_set_state_with_direction(baddie, 4, 2.8f, 1);
        } else {
            subaddie_set_state(baddie, 4);
        }
        local->foundPlayerSfx = SFX_29_GRUBLIN_NYAHAHA;
        func_802DB2AC(baddie);
    });

    static ActorAnimationInfo sHoodAnims[] = {
        kNoAnim,
        ActorHooks_Anim(0x163A, 3.2f),
        ActorHooks_Anim(0x163A, 0.7f),
        ActorHooks_Anim(0x163B, 0.7f),
        ActorHooks_Anim(0x163C, 0.9f),
        ActorHooks_Anim(0x163E, 1.6f),
        ActorHooks_Anim(0x163A, 1.5f),
        ActorHooks_Anim(0x163B, 0.5f),
        ActorHooks_Anim(0x163A, 1.5f),
        ActorHooks_Anim(0x1640, 1e6f),
        ActorHooks_Anim(0x1640, 1e6f),
    };
    chGrublinHood.animations = sHoodAnims;

    // The Grublin Hood's model has no hat to lose
    REGISTER_VB_SHOULD(VB_GRUBLIN_HOOD_EMIT_HAT, EVENT_PRIORITY_NORMAL, { *should = false; });
}

// Static cameras 0x33 and 0x34 hold their last node with a step, then exit
s16 sStaticCamera33[] = { 0, -1, 0, 2, 13, 3, 32, 0xB, 54, -4, -1, 0x39 };
s16 sStaticCamera34[] = { 0, -1, 0, 0, 13, 1, 32, 0xC, 54, -4, -1, 0x39 };

// Maps whose cutscene puppets keep the appendages their models have
constexpr s32 kPuppetMaps[] = { 0x27, 0x2A, 0x3C, 0x44, 0x45, 0x64, 0x69, 0x6A,
                                0x6B, 0x6C, 0x6D, 0x6E, 0x6F, 0x71, 0x76, 0x79 };

void ActorHooks_EnableVanillaActors() {
    ActorHooks_EnableHumanoidBaddies();

    // A switch's reveal skips its static camera while a scene has the player away (session flag 4)
    REGISTER_VB_SHOULD(VB_SWITCH_CUTSCENE_STATIC_CAMERA, EVENT_PRIORITY_NORMAL,
                       { *should = !CorruptedJiggies_GetSessionFlag(kAwayFlag); });

    // Mumbo's hut is quiet, his skull allows his random events, and he gets more spells wrong
    REGISTER_VB_SHOULD(VB_MUMBO_HUT_SFX, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_VB_SHOULD(VB_MUMBO_RANDOM_EVENT_MAP, EVENT_PRIORITY_NORMAL, { *should = true; });
    REGISTER_VB_SHOULD(VB_MUMBO_RANDOM_EVENT, EVENT_PRIORITY_NORMAL, {
        if (va_arg(args, int) == FILEPROG_BB_MUMBO_MISTAKE_INDEX) {
            *should = randf() < 0.2;
        }
    });

    // A paid token sign stays
    REGISTER_VB_SHOULD(VB_MUMBO_SIGN_PAID, EVENT_PRIORITY_NORMAL, { *should = false; });

    // Sir Slush type enemies are armed whether drawn or not, and throw without a taunt
    REGISTER_VB_SHOULD(VB_SNOWMAN_ARM, EVENT_PRIORITY_NORMAL, { *should = true; });
    REGISTER_VB_SHOULD(VB_SNOWMAN_ATTACK_SFX, EVENT_PRIORITY_NORMAL, { *should = false; });

    // Rubee, Trunker and Gnawty ignore their jiggies, whose ids the hack uses elsewhere
    REGISTER_VB_SHOULD(VB_ACTOR_JIGGY_CHECK, EVENT_PRIORITY_NORMAL, { *should = false; });

    D_803654B8[0x33] = sStaticCamera33;
    D_803654B8[0x34] = sStaticCamera34;

    REGISTER_VB_SHOULD(VB_CUTSCENE_ACTOR_APPENDAGES, EVENT_PRIORITY_NORMAL, {
        *should = std::find(std::begin(kPuppetMaps), std::end(kPuppetMaps), gsworld_getMap()) == std::end(kPuppetMaps);
    });
}

// ------------------------------------------------------------------- Rebinds

// Puppets that idle on the hack's anims
constexpr ActorAnimationInfo kSign25Idle = ActorHooks_Anim(0x161C, 2.6666667f);
constexpr ActorAnimationInfo kUglyTootyIdle = ActorHooks_Anim(0x1620, 2.1666667f);
constexpr ActorAnimationInfo kBanjoIdle = ActorHooks_Anim(0x161D, 4.6666665f);
constexpr ActorAnimationInfo kBullIdle = ActorHooks_Anim(0x1625, 1.3333334f);
constexpr ActorAnimationInfo kCactusIdle = ActorHooks_Anim(0x1624, 1.6666666f);
constexpr ActorAnimationInfo kTootyIdle = ActorHooks_Anim(0x1621, 1.6666666f);
constexpr ActorAnimationInfo kFrogIdle = ActorHooks_Anim(0x161E, 0.6666667f);

ActorAnimationInfo sSign25Anims[] = { kNoAnim, kSign25Idle };
ActorAnimationInfo sUglyTootyAnims[] = {
    kUglyTootyIdle, kUglyTootyIdle, kUglyTootyIdle, kUglyTootyIdle, kUglyTootyIdle,
    kUglyTootyIdle, kUglyTootyIdle, kUglyTootyIdle, kUglyTootyIdle, kUglyTootyIdle,
};
ActorAnimationInfo sBanjoAnims[] = { kNoAnim, kBanjoIdle, kBanjoIdle, kBanjoIdle, kBanjoIdle, kBanjoIdle };
ActorAnimationInfo sBullAnims[] = { kNoAnim, kBullIdle, kBullIdle, kBullIdle, kBullIdle, kBullIdle };
ActorAnimationInfo sCactusAnims[] = { kNoAnim, kCactusIdle, kCactusIdle, kCactusIdle, kCactusIdle, kCactusIdle };
ActorAnimationInfo sTootyAnims[] = { kNoAnim, kTootyIdle, kTootyIdle, kTootyIdle, kTootyIdle, kTootyIdle };
ActorAnimationInfo sFrogAnims[] = { kNoAnim, kFrogIdle, kFrogIdle, kFrogIdle, kFrogIdle, kFrogIdle };
ActorAnimationInfo sTermiteAnims[] = {
    kNoAnim,
    ActorHooks_Anim(0x1628, 1.2f),
    ActorHooks_Anim(0x1629, 0.7f),
    ActorHooks_Anim(0x1628, 1.2f),
    ActorHooks_Anim(0x1629, 0.7f),
    kNoAnim,
    ActorHooks_Anim(0x1627, 0.7f),
};

void ActorHooks_SetIdleAnims(ActorInfo& info, ActorAnimationInfo* anims) {
    info.animations = anims;
    info.startAnimation = 1;
}

void ActorHooks_ConcertBullUpdate(Actor* self) {
    if (!self->initialized) {
        self->initialized = true;
        subaddie_set_state(self, 1);
        actor_loopAnimation(self);
    }
}

// A file switch restarts the sleeping Banjo's state, which refreshes the file's info
void ActorHooks_SleepingBanjoUpdate(Actor* self) {
    const s32 previous = gameNumber;
    gameSelect_initAndUpdate(self);
    if (gameNumber != previous) {
        subaddie_set_state(self, 1);
    }
}

void ActorHooks_EnableRebinds() {
    ActorHooks_SetIdleAnims(chMumboSign25, sSign25Anims);
    ActorHooks_SetIdleAnims(D_8038E374, sUglyTootyAnims);
    ActorHooks_SetIdleAnims(D_8038DC90, sBanjoAnims);
    ActorHooks_SetIdleAnims(D_8038DE64, sBullAnims);
    ActorHooks_SetIdleAnims(D_803913B4, sCactusAnims);
    ActorHooks_SetIdleAnims(D_8038E1A0, sTootyAnims);
    ActorHooks_SetIdleAnims(D_8038DE88, sFrogAnims);
    chTermite.animations = sTermiteAnims;

    D_8038DE64.update_func = ActorHooks_ConcertBullUpdate;
    D_8038DE64.update2_func = ActorHooks_ConcertBullUpdate;

    // The Bottles bonus's hand goes on its first frame
    chBottlesBonusCursor.update_func = [](Actor* self) { marker_despawn(self->marker); };
    gameSelect_banjoSleeping.update_func = ActorHooks_SleepingBanjoUpdate;
}

} // namespace

ActorInfo* CorruptedJiggies_AddActor(const CorruptedJiggiesActor& actor) {
    ActorInfo info = {};
    info.markerId = MARKER_200_TWINKLY_BLUE;
    info.actorId = actor.actorId;
    info.modelId = (s16)actor.model;
    info.startAnimation = 1;
    info.animations = actor.animations;
    info.update_func = (actor.update != nullptr) ? actor.update : ActorHooks_StillUpdate;
    info.update2_func = actor_update_func_80326224;
    info.draw_func = (actor.draw != nullptr) ? actor.draw : actor_drawFullDepth;
    info.unk18 = 0x8000;
    sCustomActors.push_back({ info, actor.flags });
    return &sCustomActors.back().info;
}

ActorInfo* CorruptedJiggies_GetActor(s32 actorId) {
    for (CustomActorEntry& entry : sCustomActors) {
        if (entry.info.actorId == actorId) {
            return &entry.info;
        }
    }
    return nullptr;
}

void CorruptedJiggies_EnableActorHooks() {
    ActorHooks_EnableActorCore();
    ActorHooks_EnableVanillaActors();
    ActorHooks_EnableRebinds();
}
