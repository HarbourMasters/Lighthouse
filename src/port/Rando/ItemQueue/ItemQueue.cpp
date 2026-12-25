/*
 *  In rando, a collected check doesn't give its vanilla item. It goes in this
 *  queue, which gives what the file placed there once the game would let the
 *  player pause, and marks the check received.
 *
 *  A jiggy's, an empty honeycomb's or a Mumbo token's check is collected by
 *  the game's flag for it. Leaving the file empties the queue.
 *
 *  Each give repeats what the game's pickup does (ba/marker.c, ch/mumbotoken.c).
 */

#include "ItemQueue.h"

#include <algorithm>
#include <cstring>
#include <deque>

#include <libultraship/bridge/consolevariablebridge.h>
#include <spdlog/fmt/fmt.h>
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"
#include "port/UI/Notification.h"
#include "port/UI/cvar_prefixes.h"

#include "functions.h"

extern "C" {
#include "core2/gc/transition.h"

void __baMarker_8028B848(void);
void __baMarker_8028B904(s32 x, s32 y, s32 z, s32 jiggyId);
}

namespace Rando {
namespace ItemQueue {
static std::deque<RandoCheckId> sQueue;
static int32_t sReceivedCounts[RI_MAX];

int32_t GetReceivedCount(RandoItemType randoItemType, int32_t levelId) {
    int32_t count = 0;
    for (int32_t id = RI_UNKNOWN + 1; id < RI_MAX; id++) {
        if (StaticData::Items[id].randoItemType == randoItemType && StaticData::Items[id].levelId == levelId) {
            count += sReceivedCounts[id];
        }
    }
    return count;
}

bool IsEligible(RandoCheckId randoCheckId) {
    const StaticData::RandoStaticCheck& check = StaticData::Checks[randoCheckId];
    switch (check.randoCheckType) {
        case RCTYPE_JIGGY:
            return jiggyscore_isCollected((enum jiggy_e)check.flag);
        case RCTYPE_EMPTY_HONEYCOMB:
            return honeycombscore_get((enum honeycomb_e)check.flag);
        case RCTYPE_MUMBO_TOKEN:
            return mumboscore_get((enum mumbotoken_e)check.flag);
        default:
            return false;
    }
}

static void AddCheck(RandoCheckId randoCheckId) {
    const RandoSaveCheck& check = RANDO_SAVE_CHECKS[randoCheckId];
    if (check.randoItemId == RI_UNKNOWN || check.received ||
        std::find(sQueue.begin(), sQueue.end(), randoCheckId) != sQueue.end()) {
        return;
    }
    sQueue.push_back(randoCheckId);
}

void RequeueMissedItems() {
    sQueue.clear();
    std::fill(std::begin(sReceivedCounts), std::end(sReceivedCounts), 0);
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const RandoSaveCheck& check = RANDO_SAVE_CHECKS[id];
        if (check.randoItemId == RI_UNKNOWN) {
            continue;
        }
        if (check.received) {
            sReceivedCounts[check.randoItemId]++;
        } else if (IsEligible((RandoCheckId)id)) {
            sQueue.push_back((RandoCheckId)id);
        }
    }
}

static uintptr_t PackCoordinate(f32 value) {
    const s16 coordinate = (s16)value;
    u32 packed = 0;
    std::memcpy(&packed, &coordinate, sizeof(coordinate));
    return packed;
}

static void GiveItem(RandoCheckId randoCheckId) {
    const StaticData::RandoStaticCheck& check = StaticData::Checks[randoCheckId];
    const StaticData::RandoStaticItem& item = StaticData::Items[RANDO_SAVE_CHECKS[randoCheckId].randoItemId];
    sReceivedCounts[item.randoItemId]++;
    switch (item.randoItemType) {
        case RITYPE_JIGGY: {
            f32 position[3];
            player_getPosition(position);
            item_adjustByDiffWithoutHud(ITEM_26_JIGGY_TOTAL, 1);
            if (jiggyscore_total() < 3) {
                __baMarker_8028B848();
            }
            SPAWNQUEUE_ADD_4(__baMarker_8028B904, PackCoordinate(position[0]), PackCoordinate(position[1]),
                             PackCoordinate(position[2]), check.randoCheckType == RCTYPE_JIGGY ? check.flag : 0);
            break;
        }
        case RITYPE_EMPTY_HONEYCOMB:
            coMusicPlayer_playMusic(COMUSIC_17_EMPTY_HONEYCOMB_COLLECTED, 28000);
            timedFunc_set_1(2.0f, (GenFunction_1)progressDialog_showDialogMaskZero, FILEPROG_B_EMPTY_HONEYCOMB_TEXT);
            item_inc(ITEM_13_EMPTY_HONEYCOMB);
            if (item_getCount(ITEM_13_EMPTY_HONEYCOMB) >= 6) {
                gcpausemenu_80314AC8(0);
            }
            break;
        case RITYPE_MUMBO_TOKEN:
            func_8030E760((enum sfx_e)0x401, 1.0f, 0x7fff);
            timedFunc_set_1(0.75f, (GenFunction_1)progressDialog_showDialogMaskZero, FILEPROG_4_MUMBO_TOKEN_TEXT);
            item_inc(ITEM_1C_MUMBO_TOKEN);
            break;
        default:
            break;
    }
    if (IsShuffled(randoCheckId) && CVarGetInteger(CVAR_RANDOMIZER_SETTING("RandoNotifications"), 1)) {
        Notification::Emit({ .message = "You collected",
                             .suffix = fmt::format("{}{}{}", item.article, *item.article ? " " : "", item.name) });
    }
}

static bool CanGive() {
    return getGameMode() == GAME_MODE_3_NORMAL && func_8028F070() && !gctransition_8030BDC0() && gctransition_done() &&
           level_get() != 0 && gcpausemenu_80314B00() && !player_isDead();
}

static bool CanJig() {
    return bs_getState() != BS_44_JIG_JIGGY && bs_getState() != BS_34_JIG_NOTEDOOR &&
           !baflag_isTrue(BA_FLAG_7_TOUCHING_JIGGY);
}

static void Process() {
    if (sQueue.empty() || !CanGive()) {
        return;
    }
    const RandoCheckId randoCheckId = sQueue.front();
    const RandoItemId randoItemId = RANDO_SAVE_CHECKS[randoCheckId].randoItemId;
    if (StaticData::Items[randoItemId].randoItemType == RITYPE_JIGGY && !CanJig()) {
        return;
    }
    sQueue.pop_front();
    RANDO_SAVE_CHECKS[randoCheckId].received = true;
    GiveItem(randoCheckId);
}

static RandoCheckType GetCheckType(int32_t kind) {
    switch (kind) {
        case ANCHOR_COLLECTIBLE_JIGGY:
            return RCTYPE_JIGGY;
        case ANCHOR_COLLECTIBLE_HONEYCOMB:
            return RCTYPE_EMPTY_HONEYCOMB;
        case ANCHOR_COLLECTIBLE_MUMBO:
            return RCTYPE_MUMBO_TOKEN;
        default:
            return RCTYPE_UNKNOWN;
    }
}

static void RegisterItemQueue_Init() {
    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) { Process(); });

    COND_HOOK(OnCollectibleScoreSet, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnCollectibleScoreSet*)event;
        if (ev->value) {
            AddCheck(StaticData::GetCheckByFlag(GetCheckType(ev->kind), ev->id));
        }
    });

    COND_HOOK(OnSaveLoad, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) { RequeueMissedItems(); });
}

static RegisterShipInitFunc initFunc(RegisterItemQueue_Init, { "IS_RANDO" });

} // namespace ItemQueue

} // namespace Rando
