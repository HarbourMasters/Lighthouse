#include "Spots.h"

#include <algorithm>
#include <iterator>
#include <string>

#include "DialogText.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/Rando/RandoDialogs.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

namespace Rando {
constexpr s32 kFirstTalkTexts = 0xFA5;
constexpr s32 kReminderTexts = 0xF83;

struct Cheato {
    enum map_e mapId;
    RandoCheckId randoCheckId;
    RandoItemId code;
};

static const Cheato kCheatos[] = {
    { MAP_72_GL_BGS_LOBBY, RC_GL_CHEATO_NEAR_BGS_ENTRANCE, RI_CHEAT_BLUE_EGGS },
    { MAP_74_GL_GV_PUZZLE, RC_GL_CHEATO_NEAR_GOBIS_VALLEY_PUZZLE, RI_CHEAT_RED_FEATHERS },
    { MAP_77_GL_RBB_LOBBY, RC_GL_CHEATO_NEAR_RBB_ENTRANCE, RI_CHEAT_GOLD_FEATHERS },
};

static RandoCheckId sAsked;

static bool IsCheat(RandoItemId randoItemId) {
    return StaticData::Items[randoItemId].randoItemType == RITYPE_CHEAT;
}

static std::string GetReplacedDialog(s32 textId, const char* dialog) {
    if (textId >= kFirstTalkTexts && textId < kFirstTalkTexts + (s32)std::size(kCheatos)) {
        const auto cheato = std::find_if(std::begin(kCheatos), std::end(kCheatos),
                                         [](const Cheato& c) { return c.mapId == gsworld_getMap(); });
        if (cheato == std::end(kCheatos) || !IsPlaced(cheato->randoCheckId) ||
            IsCheat(GetHeldItem(cheato->randoCheckId))) {
            return "";
        }
        return Dialogs::ReplaceLines(dialog, textId, GetShownItem(cheato->randoCheckId));
    }
    if (textId >= kReminderTexts && textId < kReminderTexts + (s32)std::size(kCheatos)) {
        if (sAsked == RC_UNKNOWN || IsCheat(GetHeldItem(sAsked))) {
            return "";
        }
        const std::string line = Dialogs::GetSharedLine("cheato_refresher", GetShownItem(sAsked));
        return line.empty() ? "" : Dialogs::MakeSpokenDialog(kCheatoSpeaks, line);
    }
    return "";
}

void ShowCheatReminder(RandoItemId cheat) {
    sAsked = RC_UNKNOWN;
    gcdialog_showDialog(kReminderTexts + StaticData::Items[cheat].param, 4, nullptr, nullptr, nullptr, nullptr);
}

static void RegisterCheato_Init() {
    sAsked = RC_UNKNOWN;

    COND_HOOK(OnGameFlagSet, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnGameFlagSet*)event;
        if (ev->flagSpace == ANCHOR_FLAGSPACE_FILE_PROGRESS && ev->length == 1 && ev->value) {
            ItemQueue::AddCheck(StaticData::GetCheckByFlag(RCTYPE_CHEATO_REWARD, ev->index));
        }
    });

    COND_VB_SHOULD(VB_CHEATO_CODE_UNLOCKED, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const Cheato& cheato = kCheatos[va_arg(args, s32)];
        if (IsPlaced(cheato.randoCheckId)) {
            *should = ItemQueue::GetReceivedCount(cheato.code) > 0;
        }
    });

    COND_HOOK(OnCheatoCode, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnCheatoCode*)event;
        const RandoCheckId check = kCheatos[ev->cheato].randoCheckId;
        if (!IsPlaced(check)) {
            return;
        }
        if (ItemQueue::IsEligible(check)) {
            sAsked = check;
        }
        if (IsCheat(GetHeldItem(check))) {
            ev->result = StaticData::Items[GetHeldItem(check)].param;
            event->Cancelled = true;
        }
    });

    COND_HOOK(OnActorArrayFree, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) { sAsked = RC_UNKNOWN; });

    COND_HOOK(OnDialogLoaded, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnDialogLoaded*)event;
        UseDialog(ev, GetReplacedDialog(ev->textId, ev->text));
    });
}

static RegisterShipInitFunc initFunc(RegisterCheato_Init, { "IS_RANDO" });

} // namespace Rando
