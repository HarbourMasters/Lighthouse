#include "port/Network/Anchor/Anchor.h"
#include <nlohmann/json.hpp>
#include <libultraship/libultraship.h>
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/UI/Notification.h"

/**
 * GAME_COMPLETE
 */

bool Anchor::IsGoalReached() {
    return IS_RANDO ? Rando::ItemQueue::IsGoalReached() : fileProgressFlag_get(FILEPROG_FC_DEFEAT_GRUNTY) != 0;
}

void Anchor::SendPacket_GameComplete() {
    if (!IsSaveLoaded()) {
        return;
    }

    nlohmann::json payload;
    payload["type"] = GAME_COMPLETE;
    payload["hunt"] = IS_RANDO && RANDO_SAVE_OPTIONS[RO_GAME_MODE] == RO_GAME_MODE_STOP_N_SWOP_HUNT;

    SendJsonToRemote(payload);
}

void Anchor::HandlePacket_GameComplete(nlohmann::json& payload) {
    uint32_t clientId = payload.at("clientId").get<uint32_t>();
    if (!clients.contains(clientId)) {
        return;
    }

    AnchorClient& anchorClient = clients[clientId];
    anchorClient.isGameComplete = true;

    const bool isHunt = payload.value("hunt", false);
    if (ShouldShowNotifications() && (isHunt || !(IsSaveLoaded() && IsGoalReached()))) {
        Notification::Emit({
            .prefix = GetClientName(clientId),
            .message = isHunt ? "found all seven Stop 'N' Swop items" : "beat Gruntilda",
        });
    }
}
