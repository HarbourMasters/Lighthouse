#include "port/Network/Anchor/Anchor.h"
#include "port/Network/Anchor/Authority.h"
#include "port/Network/Anchor/JsonConversions.hpp"
#include <nlohmann/json.hpp>
#include <libultraship/libultraship.h>

#include "port/Rando/Rando.h"

#include "variables.h"

/**
 * UPDATE_CLIENT_STATE
 *
 * Contains a small subset of data that is cached on the server and important for the client to know for various reasons
 *
 * Sent on various events, such as changing scenes, soft resetting, finishing the game, opening file select, etc.
 *
 * Note: This packet should be cross version compatible, so if you add anything here don't assume all clients will be
 * providing it, consider doing a `contains` check before accessing any version specific data
 */

nlohmann::json Anchor::PrepClientState() {
    nlohmann::json payload;
    payload["name"] = CVarGetString(CVAR_REMOTE_ANCHOR("Name"), "");
    payload["clientVersion"] = clientVersion;
    payload["teamId"] = CVarGetString(CVAR_REMOTE_ANCHOR("TeamId"), "default");
    payload["online"] = true;

    PlayerColors_getLocal(&sentColors);
    to_json(payload["colors"], sentColors);

    if (IsSaveLoaded()) {
        payload["seed"] = (uint32_t)(IS_RANDO ? RANDO_SEED : 0);
        payload["isSaveLoaded"] = true;
        payload["isGameComplete"] = IsGoalReached();
        payload["map"] = gsworld_getMap();
        payload["exit"] = gsworld_getExit();
    } else {
        payload["seed"] = 0;
        payload["isSaveLoaded"] = false;
        payload["isGameComplete"] = false;
        payload["map"] = -1;
        payload["exit"] = 0x00;
    }

    return payload;
}

void Anchor::SendPacket_UpdateClientState() {
    nlohmann::json payload;
    payload["type"] = UPDATE_CLIENT_STATE;
    payload["state"] = PrepClientState();

    SendJsonToRemote(payload);
}

void Anchor::HandlePacket_UpdateClientState(nlohmann::json& payload) {
    uint32_t clientId = payload.at("clientId").get<uint32_t>();

    if (clients.contains(clientId)) {
        AnchorClient client = payload["state"].get<AnchorClient>();
        const bool wasOnline = clients[clientId].online;
        const int32_t prevMap = clients[clientId].map;
        clients[clientId].clientId = clientId;
        clients[clientId].name = client.name;
        clients[clientId].clientVersion = client.clientVersion;
        clients[clientId].teamId = client.teamId;
        clients[clientId].online = client.online;
        clients[clientId].seed = client.seed;
        clients[clientId].isSaveLoaded = client.isSaveLoaded;
        clients[clientId].isGameComplete = client.isGameComplete;
        clients[clientId].map = client.map;
        clients[clientId].exit = client.exit;
        clients[clientId].colors = client.colors;
        ApplyClientCosmetics(clientId);
        EvaluateDummyForClient(clientId);
        Authority_OnClientStateChanged(clientId, client.online, client.map);
        SweepUnoccupiedLevelState((GameMap)gsworld_getMap());
        // Only on coming online or changing map: any other update would drop the peer's podium claims.
        if (client.online && (!wasOnline || prevMap != client.map)) {
            // Covers clients (re)connecting while already in an activity's map: rebroadcast
            // any claim of ours so they don't briefly act as their own authority.
            Authority_OnPeerMapLoad(clientId, client.map);
        }
    }
}
