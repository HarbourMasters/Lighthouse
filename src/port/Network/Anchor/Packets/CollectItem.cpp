#include "port/Network/Anchor/Anchor.h"
#include "port/Network/Anchor/Puzzles/Puzzles.h"
#include <nlohmann/json.hpp>
#include <libultraship/libultraship.h>
#include "port/Enhancements/Retention/Retention.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/UI/Notification.h"

#include "functions.h"
#include "port/GameStatus.h"

void Anchor_DespawnCollectedCollectibles() {
    for (s32 id = 1; id < 0x65; id++) {
        if (jiggyscore_isCollected((enum jiggy_e)id)) {
            ActorMarker* m = func_8032B16C((enum jiggy_e)id);
            if (m != nullptr) {
                marker_despawn(m);
            }
        }
    }
    for (s32 id = 1; id < 0x19; id++) { // HONEYCOMB_COUNT
        if (honeycombscore_get((enum honeycomb_e)id)) {
            ActorMarker* m = Anchor_FindHoneycombMarker((enum honeycomb_e)id);
            if (m != nullptr) {
                marker_despawn(m);
            }
        }
    }
    for (s32 id = 1; id < 126; id++) { // MUMBO_TOKEN_COUNT
        if (mumboscore_get((enum mumbotoken_e)id)) {
            ActorMarker* m = Anchor_FindMumboTokenMarker((enum mumbotoken_e)id);
            if (m != nullptr) {
                marker_despawn(m);
            }
        }
    }
}

/**
 * COLLECT_ITEM
 */

void Anchor::SendPacket_CollectItem(u8 kind, s32 id) {
    if (!IsSaveLoaded() || !roomState.syncItemsAndFlags) {
        return;
    }

    nlohmann::json payload;
    payload["type"] = COLLECT_ITEM;
    payload["targetTeamId"] = CVarGetString(CVAR_REMOTE_ANCHOR("TeamId"), "default");
    payload["addToQueue"] = true;
    payload["kind"] = kind;
    payload["id"] = id;
    payload["map"] = (s32)gsworld_getMap();
    if (kind == ANCHOR_COLLECTIBLE_JINJO) {
        payload["jinjos"] = collectedBits(level_get());
    }

    SendJsonToRemote(payload);
}

void Anchor::HandlePacket_CollectItem(nlohmann::json& payload) {
    if (!IsSaveLoaded() || !roomState.syncItemsAndFlags) {
        return;
    }

    u8 kind = payload.at("kind").get<u8>();
    s32 id = payload.at("id").get<s32>();
    s32 map = payload.at("map").get<s32>();
    bool sameMap = (s32)gsworld_getMap() == map;

    // A randomizer file's spot holds any item. The queue marks it and gives that item (SetCheckStatus.cpp).
    if (IS_RANDO) {
        AdoptRemoteCheck(Rando::ItemQueue::GetCheckByCollectible(kind, id), payload.value("clientId", 0u));
    }

    switch (kind) {
        case ANCHOR_COLLECTIBLE_JIGGY:
            if (!jiggyscore_isCollected((enum jiggy_e)id)) {
                jiggyscore_setCollected(id, true);
                func_8034798C(); // recompute the current-level jiggy HUD count
                if ((s32)map_getLevel((enum map_e)map) == (s32)level_get()) {
                    code_73640_printItemCount(ITEM_E_JIGGY);
                } else {
                    code_73640_printItemCount(ITEM_26_JIGGY_TOTAL);
                }
                if (!IS_RANDO && ShouldShowNotifications()) {
                    const char* where = GameStatus_GetLevelName((enum level_e)((id - 1) / 10 + 1));
                    Notification::Emit({
                        .prefix = GetClientName(payload.value("clientId", 0u)),
                        .message = "collected Jiggy #" + std::to_string(((id - 1) % 10) + 1) + " in " + where,
                    });
                }
            }
            // The Save Editor sends from whatever map it's on, so look for the jiggy here regardless.
            if (ActorMarker* m = func_8032B16C((enum jiggy_e)id)) {
                marker_despawn(m);
            }
            if (sameMap) {
                // The walkway and maze switches share one hourglass, so it hides only while it's counting this jiggy.
                if ((id == JIGGY_20_BGS_ELEVATED_WALKWAY || id == JIGGY_25_BGS_MAZE) && ChallengeTimer_IsOurs(id)) {
                    func_802D6924();
                }
                if (id == JIGGY_5D_MMM_NAPPER) {
                    AnchorPuzzles_MarkNapperTeammateCollect();
                }
                if (id == JIGGY_42_GV_WATER_PYRAMID) {
                    AnchorPuzzles_MarkWaterPyramidTeammateCollect();
                }
            }
            break;
        case ANCHOR_COLLECTIBLE_HONEYCOMB:
            if (!honeycombscore_get((enum honeycomb_e)id)) {
                honeycombscore_set((enum honeycomb_e)id, 1);
                item_inc(ITEM_13_EMPTY_HONEYCOMB);
                if (!(item_getCount(ITEM_13_EMPTY_HONEYCOMB) < 6)) {
                    gcpausemenu_80314AC8(0);
                }
            }
            if (sameMap) {
                ActorMarker* m = Anchor_FindHoneycombMarker((enum honeycomb_e)id);
                if (m != nullptr) {
                    marker_despawn(m);
                }
            }
            break;
        case ANCHOR_COLLECTIBLE_MUMBO:
            if (!mumboscore_get((enum mumbotoken_e)id)) {
                mumboscore_set((enum mumbotoken_e)id, true);
            }
            if (sameMap) {
                ActorMarker* m = Anchor_FindMumboTokenMarker((enum mumbotoken_e)id);
                if (m != nullptr) {
                    marker_despawn(m);
                }
            }
            break;
        case ANCHOR_COLLECTIBLE_NOTE:
            NoteRetention_ApplyRemoteCollect(map, id, sameMap ? 1 : 0);
            break;
        case ANCHOR_COLLECTIBLE_JINJO:
            // Simultaneous claims go to the lowest client id.
            JinjoRetention_ApplyRemoteCollect(map, id, sameMap ? 1 : 0, payload.value("jinjos", 0x1F),
                                              ownClientId < payload.value("clientId", 0u) ? 1 : 0);
            break;
        case ANCHOR_COLLECTIBLE_CATERPILLAR:
        case ANCHOR_COLLECTIBLE_ACORN:
        case ANCHOR_COLLECTIBLE_PRESENT_BLUE:
        case ANCHOR_COLLECTIBLE_PRESENT_GREEN:
        case ANCHOR_COLLECTIBLE_PRESENT_RED:
        case ANCHOR_COLLECTIBLE_GOLD:
        case ANCHOR_COLLECTIBLE_ORANGE: {
            enum item_e item;
            switch (kind) {
                case ANCHOR_COLLECTIBLE_CATERPILLAR:
                    item = ITEM_22_CATERPILLAR;
                    break;
                case ANCHOR_COLLECTIBLE_ACORN:
                    item = ITEM_23_ACORNS;
                    break;
                case ANCHOR_COLLECTIBLE_PRESENT_BLUE:
                    item = ITEM_20_BLUE_PRESENT;
                    break;
                case ANCHOR_COLLECTIBLE_PRESENT_GREEN:
                    item = ITEM_1F_GREEN_PRESENT;
                    break;
                case ANCHOR_COLLECTIBLE_PRESENT_RED:
                    item = ITEM_21_RED_PRESENT;
                    break;
                case ANCHOR_COLLECTIBLE_ORANGE:
                    item = ITEM_19_ORANGE;
                    break;
                default:
                    item = ITEM_18_GOLD_BULLIONS;
                    break;
            }
            bool noHud = (kind == ANCHOR_COLLECTIBLE_ORANGE) && !sameMap;
            s32 delta = (id < 0) ? -1 : 1;
            if (noHud) {
                item_adjustByDiffWithoutHud(item, delta);
            } else {
                item_adjustByDiffWithHud(item, delta);
            }
            if (id >= 0) {
                CarrySync_ApplyRemoteCollect(kind, map, id, sameMap ? 1 : 0);
            }
            break;
        }
    }
}
