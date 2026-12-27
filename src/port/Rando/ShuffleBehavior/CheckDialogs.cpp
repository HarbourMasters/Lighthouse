#include "Spots.h"

#include "DialogText.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Rando.h"
#include "port/Rando/RandoDialogs.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

namespace Rando {
struct CheckDialog {
    s32 textId;
    RandoCheckId randoCheckId;
};

static const CheckDialog kCheckDialogs[] = {
    { ASSET_B3B_DIALOG_CONGA_ORANGE_PAD_JIGGY, RC_MM_JIGGY_ORANGE_PADS },
    { ASSET_A18_DIALOG_TREASUREHUNT_FOLLOW_CLUES, RC_TTC_JIGGY_RED_X },
    { ASSET_C81_DIALOG_YELLOW_FLIBBITS_MEET, RC_BGS_JIGGY_FLIBBITS },
    { ASSET_C84_DIALOG_YELLOW_FLIBBITS_MEET_AS_CROCODILE, RC_BGS_JIGGY_FLIBBITS },
    { ASSET_C82_DIALOG_YELLOW_FLIBBITS_COMPLETE, RC_BGS_JIGGY_FLIBBITS },
    { ASSET_C8B_DIALOG_GRUNTY_LONG_SWITCH_MISS, RC_BGS_JIGGY_ELEVATED_WALKWAY },
    { ASSET_BFF_DIALOG_BOGGY_MEET, RC_FP_JIGGY_SLED_TO_BOGGY },
    { ASSET_C07_DIALOG_BOGGY_SLED_WALRUS_COMPLETE, RC_FP_JIGGY_BOGGY_RACE_1 },
    { ASSET_C0D_DIALOG_BOGGY_SLED_BEAR_COMPLETE, RC_FP_JIGGY_BOGGY_RACE_2 },
    { ASSET_A78_DIALOG_GRABBA_MEET, RC_GV_JIGGY_GRABBA },
    { ASSET_AD5_DIALOG_MOTZAND_COMPLETE, RC_MMM_JIGGY_MOTZAND },
    { ASSET_AD8_DIALOG_NAPPER_HIT, RC_MMM_JIGGY_MANSION_TABLE },
    { ASSET_AD9_DIALOG_NAPPER_COMPLETE, RC_MMM_JIGGY_MANSION_TABLE },
    { ASSET_B9E_DIALOG_BOSS_BOOM_BOX_MEET, RC_RBB_JIGGY_BOSS_BOOM_BOX },
    { ASSET_CE1_DIALOG_ZUBBA_MEET_SPRING, RC_CCW_JIGGY_ZUBBAS },
    { ASSET_CE2_DIALOG_ZUBBA_MEET_SUMMER, RC_CCW_JIGGY_ZUBBAS },
};

static bool HoldsOtherKind(RandoCheckId randoCheckId) {
    const RandoItemId held = GetHeldItem(randoCheckId);
    const RandoItemId own = StaticData::Checks[randoCheckId].randoItemId;
    return held != RI_UNKNOWN && StaticData::Items[held].randoItemType != StaticData::Items[own].randoItemType;
}

static void RegisterCheckDialogs_Init() {
    COND_HOOK(OnDialogLoaded, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnDialogLoaded*)event;
        for (const CheckDialog& dialog : kCheckDialogs) {
            if (dialog.textId != ev->textId || !HoldsOtherKind(dialog.randoCheckId)) {
                continue;
            }
            UseDialog(ev, Dialogs::ReplaceLines(ev->text, ev->textId, GetShownItem(dialog.randoCheckId)));
            return;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterCheckDialogs_Init, { "IS_RANDO" });

} // namespace Rando
