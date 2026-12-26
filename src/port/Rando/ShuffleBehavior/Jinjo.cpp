#include "Spots.h"

#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Enhancements/Retention/Retention.h"
#include "port/Rando/DrawItem/DrawItem.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

namespace Rando {
static const enum actor_e kJinjoActors[] = {
    ACTOR_60_JINJO_BLUE, ACTOR_62_JINJO_GREEN, ACTOR_5F_JINJO_ORANGE, ACTOR_61_JINJO_PINK, ACTOR_5E_JINJO_YELLOW,
};
constexpr s32 kJinjoCollectedState = 6;

struct PendingFlight {
    RandoItemId jinjo;
    f32 position[3];
};

static std::vector<PendingFlight> sPendingFlights;
static std::vector<ActorMarker*> sFlights;
static bool sIsSpawningFlight;

void FlyJinjoOff(RandoItemId jinjo, const f32 position[3]) {
    sPendingFlights.push_back({ jinjo, { position[0], position[1], position[2] } });
}

bool IsFlyingOff(Actor* actor) {
    return std::find(sFlights.begin(), sFlights.end(), actor->marker) != sFlights.end();
}

static void SpawnFlight(PendingFlight& pending) {
    f32 player[3];
    f32 yaw;
    player_getPosition(player);
    func_80257F18(pending.position, player, &yaw);
    sIsSpawningFlight = true;
    Actor* jinjo =
        actor_spawnWithYaw_f32(kJinjoActors[StaticData::Items[pending.jinjo].param], pending.position, (s32)yaw);
    sIsSpawningFlight = false;
    if (jinjo == nullptr) {
        return;
    }
    sFlights.push_back(jinjo->marker);
    subaddie_set_state_with_direction(jinjo, kJinjoCollectedState, 0.0f, -1);
    actor_loopAnimation(jinjo);
    jinjo->marker->collidable = false;
}

static RandoCheckId GetCheckOfActorId(int32_t actorId) {
    const auto jinjo = std::find(std::begin(kJinjoActors), std::end(kJinjoActors), actorId);
    return jinjo == std::end(kJinjoActors) ? RC_UNKNOWN
                                           : GetJinjoCheck(level_get(), (int32_t)(jinjo - std::begin(kJinjoActors)));
}

static bool IsCollected(RandoCheckId randoCheckId) {
    return IsPlaced(randoCheckId) && RANDO_SAVE_CHECKS[randoCheckId].eligible;
}

s32 GetOwnedJinjos(int32_t levelId) {
    s32 owned = 0;
    for (int32_t id = RI_UNKNOWN + 1; id < RI_MAX; id++) {
        const StaticData::RandoStaticItem& item = StaticData::Items[id];
        if (item.randoItemType == RITYPE_JINJO && item.levelId == levelId &&
            ItemQueue::GetReceivedCount(item.randoItemId) > 0) {
            owned |= 1 << item.param;
        }
    }
    return owned;
}

static void RegisterJinjo_Init() {
    sPendingFlights.clear();
    sFlights.clear();

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        for (PendingFlight& pending : std::exchange(sPendingFlights, {})) {
            SpawnFlight(pending);
        }
    });

    COND_HOOK(OnPlayerDraw, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnPlayerDraw*)event;
        for (const PendingFlight& pending : sPendingFlights) {
            DrawItem(pending.jinjo, pending.position, ev->gfx, ev->mtx);
        }
    });

    COND_HOOK(OnActorDestroy, EVENT_PRIORITY_NORMAL, IS_RANDO,
              [](IEvent* event) { std::erase(sFlights, ((OnActorDestroy*)event)->actor->marker); });

    COND_HOOK(OnActorArrayFree, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        sPendingFlights.clear();
        sFlights.clear();
    });

    COND_VB_SHOULD(VB_COUNT_JINJO, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        Actor* jinjo = va_arg(args, Actor*);
        const RandoCheckId check = GetCheckOf(jinjo);
        if (!IsPlaced(check)) {
            return;
        }
        RANDO_SAVE_CHECKS[check].eligible = true;
        ItemQueue::AddCheck(check);
        if (PlayShownItemCollected(check, jinjo->position)) {
            marker_despawn(jinjo->marker);
        }
        *should = false;
    });

    COND_VB_SHOULD(VB_JINJO_MEET_DIALOG, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (IsPlaced(GetCheckOf(va_arg(args, Actor*)))) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_PLAY_JINJO_ANIMATION_SOUNDS, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const RandoCheckId check = GetCheckOf(va_arg(args, Actor*));
        if (IsPlaced(check) && !RANDO_SAVE_CHECKS[check].eligible && ShowsAnotherItem(check)) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_PLAY_JINJO_JINGLE, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        Actor* jinjo = va_arg(args, Actor*);
        if (IsFlyingOff(jinjo) || IsPlaced(GetCheckOf(jinjo))) {
            *should = false;
        }
    });

    COND_HOOK(OnActorSpawn, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnActorSpawn*)event;
        if (!sIsSpawningFlight && IsCollected(GetCheckOfActorId(ev->actorId))) {
            ev->result = nullptr;
            event->Cancelled = true;
        }
    });

    COND_VB_SHOULD(VB_SPAWN_BUNDLE_ACTOR, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        (void)va_arg(args, s32);
        BundleInfo* bundle = va_arg(args, BundleInfo*);
        if (bundle != nullptr && IsCollected(GetCheckOfActorId(bundle->actor_id))) {
            *should = false;
        }
    });

    COND_HOOK(OnLevelReset, EVENT_PRIORITY_NORMAL, IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_JINJOS],
              [](IEvent* event) {
                  item_adjustByDiffWithoutHud(ITEM_12_JINJOS, GetOwnedJinjos(((OnLevelReset*)event)->levelId));
              });
}

static RegisterShipInitFunc initFunc(RegisterJinjo_Init, { "IS_RANDO" });

} // namespace Rando
