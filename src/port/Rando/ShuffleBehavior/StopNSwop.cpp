/*
 *  With the shuffle on, SNS spots are open and are checks. A
 *  Stop 'N' Swop Hunt opens them whether or not they're shuffled.
 *
 *  The global save isn't written.
 */

#include "Spots.h"

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

extern "C" {
#include "core1/sns.h"
}

namespace Rando {
static RandoItemId GetItem(int32_t snsItem) {
    for (int32_t id = RI_UNKNOWN + 1; id < RI_MAX; id++) {
        const StaticData::RandoStaticItem& item = StaticData::Items[id];
        if ((item.randoItemType == RITYPE_SNS_EGG || item.randoItemType == RITYPE_ICE_KEY) && item.param == snsItem) {
            return item.randoItemId;
        }
    }
    return RI_UNKNOWN;
}

static void Collect(RandoCheckId randoCheckId) {
    RANDO_SAVE_CHECKS[randoCheckId].eligible = true;
    ItemQueue::AddCheck(randoCheckId);
}

static bool sShowedAnotherItem;

static void RegisterStopNSwop_Init() {
    const bool isPlaced = IS_RANDO && (RANDO_SAVE_OPTIONS[RO_SHUFFLE_STOP_N_SWOP] ||
                                       RANDO_SAVE_OPTIONS[RO_GAME_MODE] == RO_GAME_MODE_STOP_N_SWOP_HUNT);

    COND_HOOK(OnSnSItemState, EVENT_PRIORITY_NORMAL, isPlaced, [](IEvent* event) {
        auto* ev = (OnSnSItemState*)event;
        ev->result = ev->set == SNS_UNLOCKED || ItemQueue::GetReceivedCount(GetItem(ev->snsItem)) > 0;
        event->Cancelled = true;
    });

    COND_VB_SHOULD(VB_SNS_SET_ITEM_STATE, EVENT_PRIORITY_NORMAL, isPlaced, { *should = false; });

    COND_VB_SHOULD(VB_RUN_SNS_MAP_CHECK, EVENT_PRIORITY_NORMAL, isPlaced, {
        const s32 mapCheck = va_arg(args, s32);
        Actor* egg = va_arg(args, Actor*);
        const RandoCheckId check = GetCheckOf(egg);
        if (!IsPlaced(check)) {
            return;
        }
        if (mapCheck == SNS_MAP_CHECK_PICKUP) {
            Collect(check);
            sShowedAnotherItem = PlayShownItemCollected(check, egg->position);
        } else if (RANDO_SAVE_CHECKS[check].eligible) {
            marker_despawn(egg->marker);
        }
        *should = false;
    });

    COND_VB_SHOULD(VB_PLAY_SNS_EGG_BREAK, EVENT_PRIORITY_NORMAL, isPlaced, {
        if (sShowedAnotherItem) {
            *should = false;
        }
    });

    COND_HOOK(OnSnsEggBurst, EVENT_PRIORITY_NORMAL, isPlaced, [](IEvent* event) {
        if (sShowedAnotherItem) {
            *((OnSnsEggBurst*)event)->passes = 0;
        }
    });

    COND_VB_SHOULD(VB_SNS_EGG_PICKUP_DIALOG, EVENT_PRIORITY_NORMAL, isPlaced, { *should = false; });

    COND_VB_SHOULD(VB_PLAY_SNS_FANFARE, EVENT_PRIORITY_NORMAL, isPlaced, { *should = false; });

    COND_VB_SHOULD(VB_ICE_KEY_COLLECTED, EVENT_PRIORITY_NORMAL, isPlaced,
                   { *should = RANDO_SAVE_CHECKS[RC_FP_SNS_ICE_KEY].eligible; });

    COND_VB_SHOULD(VB_ICE_KEY_PICKUP_COLLECT, EVENT_PRIORITY_NORMAL, isPlaced, {
        Collect(RC_FP_SNS_ICE_KEY);
        PlayShownItemCollected(RC_FP_SNS_ICE_KEY, va_arg(args, Actor*)->position);
        *should = false;
    });

    COND_VB_SHOULD(VB_ICE_KEY_PICKUP_DIALOG, EVENT_PRIORITY_NORMAL, isPlaced, { *should = false; });
}

static RegisterShipInitFunc initFunc(RegisterStopNSwop_Init, { "IS_RANDO" });

} // namespace Rando
