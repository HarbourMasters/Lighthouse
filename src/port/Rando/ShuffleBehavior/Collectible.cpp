/*
 *  Jiggies, empty honeycombs and Mumbo tokens in rando. The game's collected
 *  flag marks the check and ItemQueue.cpp gives what the file placed there.
 *  The pickup's count, jig, fanfare and text are held back here.
 *
 *  The game adds a collected jiggy to the count of the level the player is in.
 *  Here the count and the tenth jiggy's fanfare follow the jiggies owned for
 *  that level, and a jiggy for another level shows the total.
 */

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/DrawItem/DrawItem.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

#include "functions.h"

extern "C" {
enum honeycomb_e func_802CA1C4(Actor* self);
}

namespace Rando {
static RandoCheckId GetCheckOf(Actor* actor) {
    switch (actor->marker->id) {
        case MARKER_52_JIGGY:
            return StaticData::GetCheckByFlag(RCTYPE_JIGGY, chjiggy_getJiggyId(actor));
        case MARKER_53_EMPTY_HONEYCOMB:
            return StaticData::GetCheckByFlag(RCTYPE_EMPTY_HONEYCOMB, func_802CA1C4(actor));
        case MARKER_39_MUMBO_TOKEN:
            return StaticData::GetCheckByFlag(RCTYPE_MUMBO_TOKEN, func_802E0CB0(actor));
        default:
            return RC_UNKNOWN;
    }
}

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
            code_73640_printItemCount(ITEM_26_JIGGY_TOTAL);
        }
        *should = false;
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

    COND_VB_SHOULD(VB_DRAW_ACTOR_MODEL, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        Actor* actor = marker_getActor(va_arg(args, ActorMarker*));
        Gfx** gfx = va_arg(args, Gfx**);
        Mtx** mtx = va_arg(args, Mtx**);
        const RandoCheckId check = GetCheckOf(actor);
        if (IsPlaced(check)) {
            const RandoItemId item = RANDO_SAVE_CHECKS[check].randoItemId;
            const RandoItemId own = StaticData::Checks[check].randoItemId;
            if (StaticData::Items[item].randoItemType != StaticData::Items[own].randoItemType && CanDrawItem(item)) {
                DrawItem(item, actor, gfx, mtx);
                *should = false;
            }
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
