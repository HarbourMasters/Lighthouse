#include "port/Network/Anchor/Anchor.h"
#include <nlohmann/json.hpp>
#include <libultraship/libultraship.h>

#include "port/Rando/Rando.h"
#include "port/Rando/Spoiler/Spoiler.h"
#include "port/UI/Notification.h"

/**
 * REQUEST_RANDO_GAME / RANDO_GAME
 *
 * A player who joins a randomizer room asks its owner for the seed, the options and what every check holds.
 * The owner answers from the file they have loaded. A new file the player then starts with Enable Rando on is
 * that game, so nobody has to pass a seed or a spoiler log around.
 */

void Anchor::SendPacket_RequestRandoGame() {
    nlohmann::json payload;
    payload["type"] = REQUEST_RANDO_GAME;
    payload["targetClientId"] = roomState.ownerClientId;
    payload["quiet"] = true;

    SendJsonToRemote(payload);
}

// targetClientId 0 sends to the whole room.
void Anchor::SendPacket_RandoGame(uint32_t targetClientId) {
    // IS_RANDO is also true at the file select, for the file under the cursor.
    if (!IsSaveLoaded() || !IS_RANDO || ownClientId != roomState.ownerClientId ||
        (int32_t)RANDO_SEED != roomState.seed) {
        return;
    }

    nlohmann::json payload;
    payload["type"] = RANDO_GAME;
    if (targetClientId != 0) {
        payload["targetClientId"] = targetClientId;
    }
    payload["quiet"] = true;
    payload["game"] = Rando::Spoiler::ToJSON(*Rando::SaveData(), false);

    SendJsonToRemote(payload);
}

void Anchor::HandlePacket_RequestRandoGame(nlohmann::json& payload) {
    SendPacket_RandoGame(payload.value("clientId", 0u));
}

void Anchor::HandlePacket_RandoGame(nlohmann::json& payload) {
    RandoSaveData game;
    Rando::Spoiler::FromJSON(payload.at("game"), &game);
    // Only the game the room is set to, and once.
    const uint32_t hash = Rando::GetPlacementHash(game);
    if (ownClientId == roomState.ownerClientId || (int32_t)hash != roomState.seed || hash == Rando::GetRoomGameHash()) {
        return;
    }
    Rando::SetRoomGame(&game);
    // A player in a file is told when they start a new one.
    if (!IsSaveLoaded()) {
        Notification::Emit({
            .message = "A new randomizer file will use this room's seed",
        });
    }
}
