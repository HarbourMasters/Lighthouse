#include "Spots.h"

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Enhancements/Retention/Retention.h"
#include "port/Rando/DrawItem/DrawItem.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

namespace Rando {
static RandoCheckId GetCheckOfActorId(int32_t actorId) {
    switch (actorId) {
        case ACTOR_60_JINJO_BLUE:
            return GetJinjoCheck(level_get(), 0);
        case ACTOR_62_JINJO_GREEN:
            return GetJinjoCheck(level_get(), 1);
        case ACTOR_5F_JINJO_ORANGE:
            return GetJinjoCheck(level_get(), 2);
        case ACTOR_61_JINJO_PINK:
            return GetJinjoCheck(level_get(), 3);
        case ACTOR_5E_JINJO_YELLOW:
            return GetJinjoCheck(level_get(), 4);
        default:
            return RC_UNKNOWN;
    }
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
    COND_VB_SHOULD(VB_COUNT_JINJO, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        Actor* jinjo = va_arg(args, Actor*);
        const RandoCheckId check = GetCheckOf(jinjo);
        if (!IsPlaced(check)) {
            return;
        }
        RANDO_SAVE_CHECKS[check].eligible = true;
        ItemQueue::AddCheck(check);
        if (!LooksTheSame(RANDO_SAVE_CHECKS[check].randoItemId, StaticData::Checks[check].randoItemId)) {
            s16 position[3] = { (s16)jinjo->position[0], (s16)jinjo->position[1], (s16)jinjo->position[2] };
            fxSparkle_extraLife(position);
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
        if (IsPlaced(check) && !RANDO_SAVE_CHECKS[check].eligible &&
            !LooksTheSame(RANDO_SAVE_CHECKS[check].randoItemId, StaticData::Checks[check].randoItemId)) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_PLAY_JINJO_JINGLE, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (IsPlaced(GetCheckOf(va_arg(args, Actor*)))) {
            *should = false;
        }
    });

    COND_HOOK(OnActorSpawn, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnActorSpawn*)event;
        if (IsCollected(GetCheckOfActorId(ev->actorId))) {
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

    COND_HOOK(OnSetJiggyList, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        const s32 owned = GetOwnedJinjos(((OnSetJiggyList*)event)->levelId);
        item_adjustByDiffWithoutHud(ITEM_12_JINJOS, owned - item_getCount(ITEM_12_JINJOS));
    });
}

static RegisterShipInitFunc initFunc(RegisterJinjo_Init, { "IS_RANDO" });

} // namespace Rando
