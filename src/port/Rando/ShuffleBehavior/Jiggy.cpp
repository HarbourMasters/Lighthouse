#include "ObjectBehavior.h"
#include "port/ShipInit.hpp"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/CustomObject/CustomObject.h"
#include "port/Rando/CustomCollectible/CustomCollectible.h"

extern "C" {
void func_80332BB0(void);
}

#define OPTION_ENABLED RANDO_SAVE_OPTIONS[RO_SHUFFLE_JIGGIES].optionValue

void PlaySpawnSound(RandoCheckId randoCheckId) {
    if (Rando::Logic::IsCheckObtained(randoCheckId)) {
        return;
    }
    if (Rando::StaticData::Items[RANDO_SAVE_CHECKS[randoCheckId].randoItemId].randoItemType != RITYPE_JIGGY) {
        coMusicPlayer_playMusic(COMUSIC_2B_DING_B, 28000);
        return;
    }
    midichannel_incOrDecCounter(false);
    func_8025A55C(0, 4000, 5);
    coMusicPlayer_playMusic(COMUSIC_3D_JIGGY_SPAWN, 0x7FFF);
    timedFunc_set_0(3.5f, func_80332BB0);
}

bool OverrideJiggySpawn(f32 position[3], jiggy_e jiggyId) {
    RandoCheckId randoCheckId = Rando::StaticData::GetCheckByJiggyId(jiggyId);

    if (randoCheckId == RC_UNKNOWN || !Rando::Logic::IsCheckShuffled(randoCheckId)) {
        return false;
    }

    int32_t spawnPosition[3] = { (int32_t)position[0], (int32_t)position[1], (int32_t)position[2] };

    if (jiggyId == JIGGY_26_BGS_TANKTUP) {
        spawnPosition[0] -= 300;
        spawnPosition[1] += 100;
        spawnPosition[2] -= 300;
    }

    Actor* actor = CustomCollectible::Spawn(spawnPosition, randoCheckId);
    if (actor != NULL && jiggyId != JIGGY_3E_GV_GRABBA && jiggyId != JIGGY_0B_TTC_JINJO) {
        PlaySpawnSound(randoCheckId);
    }
    if (actor != NULL && jiggyId != JIGGY_17_CC_CLANKER_RAISED && jiggyId != JIGGY_1B_CC_TOOTH) {
        CustomCollectible::ApplyCustomPhysics(randoCheckId, actor, false);
    }

    return true;
}

bool OverrideJiggyActorSpawn(OnActorSpawn* ev) {
    if (ev->actorId != ACTOR_46_JIGGY) {
        return false;
    }

    int32_t spawnPosition[3] = { ev->posX, ev->posY, ev->posZ };
    RandoCheckId randoCheckId = Rando::StaticData::GetCheckByPosition(ev->posX, ev->posY, ev->posZ);

    if (randoCheckId == RC_UNKNOWN || !Rando::Logic::IsCheckShuffled(randoCheckId)) {
        return false;
    }

    if (Rando::Logic::IsCheckObtained(randoCheckId)) {
        return true;
    }

    CustomCollectible::Spawn(spawnPosition, randoCheckId);
    return true;
}

void RegisterRandoJiggies() {
    COND_VB_SHOULD(VB_NAPPER_SET_JIGGY_POSITION, EVENT_PRIORITY_NORMAL, IS_RANDO && OPTION_ENABLED, {
        if (RANDO_SAVE_CHECKS[RC_MMM_JIGGY_MANSION_TABLE].eligible) {
            *should = false;
        }
    });

    // Jiggies can be spawned through 2 separate code paths, that's why there's 2 hooks with slight
    // variations on how it identifies the jiggy.
    COND_VB_SHOULD(VB_SPAWN_JIGGY, EVENT_PRIORITY_NORMAL, IS_RANDO && OPTION_ENABLED, {
        jiggy_e jiggyId = (jiggy_e)va_arg(args, int);
        f32* position = va_arg(args, f32*);

        bool replaceJiggy = OverrideJiggySpawn(position, jiggyId);
        if (replaceJiggy) {
            *should = false;
        }
    });

    COND_HOOK(OnActorSpawn, EVENT_PRIORITY_NORMAL, IS_RANDO && OPTION_ENABLED, [](IEvent* event) {
        OnActorSpawn* ev = (OnActorSpawn*)event;

        bool replaceJiggy = OverrideJiggyActorSpawn(ev);
        if (replaceJiggy) {
            event->Cancelled = true;
        }
    });

    // If Banjo isn't near the jiggy when it's first rewarded, the tooth asks for it every frame.
    // In vanilla, the jiggy would spawn on the first frame and that would be that. If this isn't
    // checked by rando, then it becomes an infinite loop that exhausts the spawn queue.
    COND_VB_SHOULD(VB_CC_TOOTH_PLACE_JIGGY, EVENT_PRIORITY_NORMAL, IS_RANDO && OPTION_ENABLED, {
        jiggy_e jiggyId = (jiggy_e)va_arg(args, int);
        f32* position = va_arg(args, f32*);

        RandoCheckId randoCheckId = Rando::StaticData::GetCheckByJiggyId(jiggyId);

        if (randoCheckId == RC_UNKNOWN || !Rando::Logic::IsCheckShuffled(randoCheckId)) {
            return;
        }

        int32_t spawnPosition[3];
        spawnPosition[0] = (int32_t)position[0];
        spawnPosition[1] = (int32_t)position[1];
        spawnPosition[2] = (int32_t)position[2];

        CustomCollectible::Spawn(spawnPosition, randoCheckId);
        *should = false;
    });

    // The witch switches' lair cutscenes play their own jingle
    COND_VB_SHOULD(VB_JIGGY_SPAWN_JINGLE, EVENT_PRIORITY_NORMAL, IS_RANDO && OPTION_ENABLED, {
        jiggy_e jiggyId = (jiggy_e)va_arg(args, int);
        s32* track = va_arg(args, s32*);

        RandoCheckId randoCheckId = Rando::StaticData::GetCheckByJiggyId(jiggyId);

        if (randoCheckId == RC_UNKNOWN || !Rando::Logic::IsCheckShuffled(randoCheckId)) {
            return;
        }

        if (Rando::StaticData::Items[RANDO_SAVE_CHECKS[randoCheckId].randoItemId].randoItemType != RITYPE_JIGGY) {
            *track = COMUSIC_2B_DING_B;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterRandoJiggies, { "IS_RANDO" });
