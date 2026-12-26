#include "Spots.h"

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/DrawItem/DrawItem.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

namespace Rando {
static RandoCheckId GetEggCheck() {
    switch (gsworld_getMap()) {
        case MAP_1D_MMM_CELLAR:
            return RC_MMM_SNS_CYAN_EGG;
        case MAP_61_CCW_WINTER_NABNUTS_HOUSE:
            return RC_CCW_SNS_YELLOW_EGG;
        case MAP_2C_MMM_BATHROOM:
            return RC_MMM_SNS_GREEN_EGG;
        case MAP_3F_RBB_CAPTAINS_CABIN:
            return RC_RBB_SNS_RED_EGG;
        case MAP_92_GV_SNS_CHAMBER:
            return RC_GV_SNS_BLUE_EGG;
        case MAP_8F_TTC_SHARKFOOD_ISLAND:
            return RC_TTC_SNS_PINK_EGG;
        default:
            return RC_UNKNOWN;
    }
}

RandoCheckId GetJinjoCheck(int32_t levelId, int32_t color) {
    return StaticData::GetCheckByFlag(RCTYPE_JINJO, levelId << 4 | (color + 1));
}

RandoCheckId GetCheckOf(Actor* actor) {
    switch (actor->marker->id) {
        case MARKER_52_JIGGY:
            return StaticData::GetCheckByFlag(RCTYPE_JIGGY, chjiggy_getJiggyId(actor));
        case MARKER_53_EMPTY_HONEYCOMB:
            return StaticData::GetCheckByFlag(RCTYPE_EMPTY_HONEYCOMB, func_802CA1C4(actor));
        case MARKER_39_MUMBO_TOKEN:
            return StaticData::GetCheckByFlag(RCTYPE_MUMBO_TOKEN, func_802E0CB0(actor));
        case MARKER_169_SNS_EGG:
            return GetEggCheck();
        case MARKER_168_ICE_KEY:
            return RC_FP_SNS_ICE_KEY;
        case MARKER_5A_JINJO_BLUE:
        case MARKER_5B_JINJO_GREEN:
        case MARKER_5C_JINJO_ORANGE:
        case MARKER_5D_JINJO_PINK:
        case MARKER_5E_JINJO_YELLOW:
            return GetJinjoCheck(level_get(), actor->marker->id - MARKER_5A_JINJO_BLUE);
        default:
            return RC_UNKNOWN;
    }
}

static void RegisterSpots_Init() {
    COND_VB_SHOULD(VB_DRAW_ACTOR_MODEL, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        Actor* actor = marker_getActor(va_arg(args, ActorMarker*));
        Gfx** gfx = va_arg(args, Gfx**);
        Mtx** mtx = va_arg(args, Mtx**);
        const RandoCheckId check = GetCheckOf(actor);
        if (IsPlaced(check)) {
            const RandoItemId item = RANDO_SAVE_CHECKS[check].randoItemId;
            if (!LooksTheSame(item, StaticData::Checks[check].randoItemId) && CanDrawItem(item)) {
                DrawItem(item, actor, gfx, mtx);
                *should = false;
            }
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterSpots_Init, { "IS_RANDO" });

} // namespace Rando
