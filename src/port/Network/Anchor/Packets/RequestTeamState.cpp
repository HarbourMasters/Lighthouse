#include "port/Network/Anchor/Anchor.h"
#include <nlohmann/json.hpp>
#include <libultraship/libultraship.h>

/**
 * REQUEST_TEAM_STATE
 *
 * Requests team state from the server, which will pass on the request to any connected teammates, or send the last
 * known state if no teammates are connected.
 *
 * This fires when loading into a file while Anchor is connected, or when Anchor is connected while a file is already
 * loaded
 *
 * Note: This can additionally be fired with a button in the menus to fix any desyncs that may have occurred in the save
 * state
 */

bool Anchor::SendPacket_RequestTeamState(bool force) {
    isNewFileAwaitingTeamState = false;
    // `force` bypasses the IsSaveLoaded check: OnGameStart fires from the file-select state machine
    // while the map is still FILE_SELECT, so the save is loaded but IsSaveLoaded() is still false.
    if ((!force && !IsSaveLoaded()) || !roomState.syncItemsAndFlags) {
        return false;
    }

    nlohmann::json payload;
    payload["type"] = REQUEST_TEAM_STATE;
    payload["targetTeamId"] = CVarGetString(CVAR_REMOTE_ANCHOR("TeamId"), "default");

    SendJsonToRemote(payload);
    return true;
}

void Anchor::HandlePacket_RequestTeamState(nlohmann::json& payload) {
    if (!IsSaveLoaded() || !roomState.syncItemsAndFlags) {
        return;
    }

    SendPacket_UpdateTeamState();
}
