/*
 *  Jiggies, empty honeycombs and Mumbo tokens in rando. The game's collected
 *  flag marks the check and ItemQueue.cpp gives what the file placed there.
 *  The pickup's count, jig, fanfare and text are held back here.
 *
 *  The game adds a collected jiggy to the count of the level the player is in.
 *  Here the count and the tenth jiggy's fanfare follow the jiggies owned for
 *  that level. With jiggies shuffled the counter on screen shows every jiggy
 *  owned.
 */

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

#include "functions.h"

namespace Rando {
static int32_t sRaisedLevel;

static void RegisterCollectible_Init() {
    sRaisedLevel = 0;

    COND_VB_SHOULD(VB_COUNT_COLLECTED_JIGGY, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (IsPlaced(StaticData::GetCheckByFlag(RCTYPE_JIGGY, va_arg(args, s32)))) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_QUEUE_JIGGY_JIG, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (IsPlaced(StaticData::GetCheckByFlag(RCTYPE_JIGGY, va_arg(args, s32)))) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_COUNT_LEVEL_JIGGY, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const s32 diff = jiggyscore_leveltotal(level_get()) - item_getCount(ITEM_E_JIGGY);
        if (diff != 0) {
            item_adjustByDiffWithHud(ITEM_E_JIGGY, diff);
            if (bs_getState() != BS_44_JIG_JIGGY) {
                sRaisedLevel = level_get();
            }
        } else {
            code_73640_printItemCount(ITEM_E_JIGGY);
        }
        *should = false;
    });

    COND_HOOK(OnItemPrintValue, EVENT_PRIORITY_NORMAL, IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_JIGGIES],
              [](IEvent* event) {
                  auto* ev = (OnItemPrintValue*)event;
                  if (ev->item == ITEM_E_JIGGY) {
                      *ev->value += item_getCount(ITEM_26_JIGGY_TOTAL) - item_getCount(ITEM_E_JIGGY);
                  }
              });

    COND_VB_SHOULD(VB_LAST_JIGGY_FANFARE, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const bool raises = va_arg(args, ActorMarker*) != nullptr
                                ? jiggyscore_leveltotal(level_get()) > item_getCount(ITEM_E_JIGGY)
                                : sRaisedLevel == level_get();
        sRaisedLevel = 0;
        if (!raises) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_JIGGY_COLLECT_TUTORIAL, EVENT_PRIORITY_NORMAL, IS_RANDO, { *should = false; });

    COND_VB_SHOULD(VB_REFUSE_DIALOG, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (va_arg(args, s32) == ASSET_B51_DIALOG_BOTTLES_HOW_TO_EXIT_LEVEL) {
            *should = true;
        }
    });

    COND_VB_SHOULD(VB_GIVE_EMPTY_HONEYCOMB, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (IsPlaced(StaticData::GetCheckByFlag(RCTYPE_EMPTY_HONEYCOMB, va_arg(args, s32)))) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_GIVE_MUMBO_TOKEN, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (IsPlaced(StaticData::GetCheckByFlag(RCTYPE_MUMBO_TOKEN, va_arg(args, s32)))) {
            *should = false;
        }
    });

    COND_HOOK(OnJiggyScoreLevelTotal, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnJiggyScoreLevelTotal*)event;
        ev->result = ItemQueue::GetReceivedCount(RITYPE_JIGGY, ev->level);
        event->Cancelled = true;
    });

    COND_HOOK(OnHoneycombScoreLevelTotal, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnHoneycombScoreLevelTotal*)event;
        ev->result = ItemQueue::GetReceivedCount(RITYPE_EMPTY_HONEYCOMB, ev->level);
        event->Cancelled = true;
    });
}

static RegisterShipInitFunc initFunc(RegisterCollectible_Init, { "IS_RANDO" });

} // namespace Rando
