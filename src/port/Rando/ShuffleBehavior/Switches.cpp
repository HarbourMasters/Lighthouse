#include <algorithm>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

#include "functions.h"

extern "C" {
#include "actor.h"
#include "core2/mapspecificflags.h"

extern ActorInfo D_80392DB4;
extern ActorInfo D_80392DD8;
extern ActorInfo D_80392DFC;
extern ActorInfo D_80392E20;
extern ActorInfo D_80392E8C;
extern ActorInfo D_80392ED4;
extern s32 D_80367698;
}

namespace Rando {
constexpr s32 kNoPipe = -1;
constexpr s32 kTimedScene = 0x15;
constexpr s32 kPressedSpot = 0x63;
constexpr s32 kFileProgressFlag = 0x800000;
constexpr s32 kSwitchDown = 2;
constexpr u32 kLairSwitchFlags =
    ACTOR_FLAG_UNKNOWN_3 | ACTOR_FLAG_UNKNOWN_9 | ACTOR_FLAG_UNKNOWN_10 | ACTOR_FLAG_UNKNOWN_15;

struct Pipe {
    ActorInfo* info;
    s32 mapFlag;
};

static const Pipe kPipes[] = {
    { &D_80392DD8, 1 },
    { &D_80392DFC, 2 },
    { &D_80392DB4, 0 },
};

static ActorInfo sAwayPipes[std::size(kPipes)];
static bool sIsPlacing;
static s32 sPressedPipe = kNoPipe;

static int32_t GetPlace(s32 actorId) {
    int32_t place = 0;
    while (place < RANDO_SWITCHES && StaticData::Switches[place].actorId != actorId) {
        place++;
    }
    return place;
}

static s32 GetPipe(s32 actorId) {
    const auto pipe = std::find_if(std::begin(kPipes), std::end(kPipes),
                                   [actorId](const Pipe& p) { return p.info->actorId == actorId; });
    return pipe == std::end(kPipes) ? kNoPipe : (s32)(pipe - std::begin(kPipes));
}

static void UpdateAwayPipe(Actor* actor) {
    if (GetPipe(actor->modelCacheIndex) != sPressedPipe) {
        func_802D4A9C(actor, kFileProgressFlag | StaticData::Switches[GetPlace(actor->modelCacheIndex)].sceneFlag);
    }
}

static void PlaceSwitch(IEvent* event) {
    auto* ev = (OnActorSpawn*)event;
    const int32_t place = GetPlace(ev->actorId);
    if (sIsPlacing || place == RANDO_SWITCHES) {
        return;
    }
    const s32 actorId = StaticData::Switches[SaveData()->switches[place]].actorId;
    const s32 pipe = GetPipe(actorId);
    s32 position[3] = { ev->posX, ev->posY, ev->posZ };
    sIsPlacing = true;
    if (pipe != kNoPipe && gsworld_getMap() != MAP_70_GL_CC_LOBBY) {
        ev->result = actor_new(position, ev->rot, &sAwayPipes[pipe], kLairSwitchFlags);
    } else {
        ev->result = __actor_spawnWithYaw_s32((enum actor_e)actorId, position, ev->rot);
    }
    sIsPlacing = false;
    event->Cancelled = true;
}

static void AddLairSwitches() {
    if (level_get() != LEVEL_6_LAIR) {
        spawnableActorList_add(&D_80392E20, actor_new, kLairSwitchFlags);
        spawnableActorList_add(&D_80392E8C, actor_new, kLairSwitchFlags);
        spawnableActorList_add(&D_80392ED4, actor_new, kLairSwitchFlags);
    }
}

static void ReturnToPlace(s32 sceneFlag) {
    for (int32_t place = 0; place < RANDO_SWITCHES; place++) {
        if (StaticData::Switches[SaveData()->switches[place]].sceneFlag == sceneFlag) {
            D_80367698 = StaticData::Switches[place].exit;
            if (D_80367698 == 0) {
                D_80367698 = kPressedSpot;
                func_8028FCE8();
            }
        }
    }
}

static void PressAwayPipe(Actor* actor) {
    const enum file_progress_e raised = StaticData::Switches[GetPlace(actor->modelCacheIndex)].sceneFlag;
    if (fileProgressFlag_get(raised) || sPressedPipe != kNoPipe || func_802D677C((enum map_e) - 1) != 0) {
        return;
    }
    sPressedPipe = GetPipe(actor->modelCacheIndex);
    func_8030E6D4(SFX_90_SWITCH_PRESS);
    subaddie_set_state_with_direction(actor, kSwitchDown, 0.0f, 1);
    actor_playAnimationOnce(actor);
    func_802D6264(1.0f, MAP_70_GL_CC_LOBBY, 0, kTimedScene, 0, raised);
}

static void RaisePressedPipe() {
    if (sPressedPipe != kNoPipe && gsworld_getMap() == MAP_70_GL_CC_LOBBY) {
        mapSpecificFlags_set(kPipes[sPressedPipe].mapFlag, true);
        sPressedPipe = kNoPipe;
    }
}

static void HideForRace() {
    const actor_e standing = StaticData::Switches[SaveData()->switches[GetPlace(ACTOR_239_FP_WITCH_SWITCH)]].actorId;
    if (gsworld_getMap() != MAP_27_FP_FREEZEEZY_PEAK || standing == ACTOR_239_FP_WITCH_SWITCH) {
        return;
    }
    if (Actor* actor = actorArray_findActorFromActorId(standing)) {
        actor->unk58_0 = !maSlalom_isActive();
        actor->marker->collidable = !maSlalom_isActive();
    }
}

static void RegisterSwitches_Init() {
    const bool hasSwitches = IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_SWITCHES];

    for (size_t pipe = 0; pipe < std::size(kPipes); pipe++) {
        sAwayPipes[pipe] = *kPipes[pipe].info;
        sAwayPipes[pipe].update_func = UpdateAwayPipe;
    }
    sPressedPipe = kNoPipe;

    COND_HOOK(OnActorSpawn, EVENT_PRIORITY_NORMAL, hasSwitches, PlaceSwitch);

    COND_HOOK(OnSpawnableActorsReset, EVENT_PRIORITY_NORMAL, hasSwitches, [](IEvent*) { AddLairSwitches(); });

    COND_HOOK(OnCutsceneWarp, EVENT_PRIORITY_NORMAL, hasSwitches,
              [](IEvent* event) { ReturnToPlace(((OnCutsceneWarp*)event)->progressFlag); });

    COND_VB_SHOULD(VB_PRESS_LAIR_PIPE_SWITCH, EVENT_PRIORITY_NORMAL, hasSwitches, {
        Actor* pressed = marker_getActor(va_arg(args, ActorMarker*));
        if (gsworld_getMap() != MAP_70_GL_CC_LOBBY) {
            PressAwayPipe(pressed);
            *should = false;
        }
    });

    COND_HOOK(OnMapLoaded, EVENT_PRIORITY_NORMAL, hasSwitches, [](IEvent*) { RaisePressedPipe(); });

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, hasSwitches, [](IEvent*) { HideForRace(); });
}

static RegisterShipInitFunc initFunc(RegisterSwitches_Init, { "IS_RANDO" });

} // namespace Rando
