#include "port/Network/Anchor/Anchor.h"
#include <nlohmann/json.hpp>
#include <libultraship/libultraship.h>

#include "functions.h"

/**
 * SET_ABILITY
 *
 * Realtime sync of a learned move. Not queued.
 */

void Anchor::SendPacket_SetAbility(s16 move, u8 value) {
    if (!IsSaveLoaded() || !roomState.syncItemsAndFlags) {
        return;
    }

    nlohmann::json payload;
    payload["type"] = SET_ABILITY;
    payload["targetTeamId"] = CVarGetString(CVAR_REMOTE_ANCHOR("TeamId"), "default");
    payload["quiet"] = true;
    payload["move"] = move;
    payload["value"] = value;

    SendJsonToRemote(payload);
}

void Anchor::HandlePacket_SetAbility(nlohmann::json& payload) {
    if (!IsSaveLoaded() || !roomState.syncItemsAndFlags) {
        return;
    }

    s16 move = payload.at("move").get<s16>();
    u8 value = payload.at("value").get<u8>();

    ApplyRemote([&] { ability_setLearned((enum ability_e)move, value); });

    // A remote unlock just completed the SM tutorial set while we're standing in Spiral
    // Mountain with a pre-completion world. Apply the completion state live, the state the
    // molehills' setup derives from abilities at map load.
    const enum map_e map = gsworld_getMap();
    if (value && map_getLevel(map) == LEVEL_B_SPIRAL_MOUNTAIN && map != MAP_8C_SM_BANJOS_HOUSE &&
        !mapSpecificFlags_get(SM_SPECIFIC_FLAG_3_ALL_SM_ABILITIES_LEARNED) &&
        chmole_learnedAllSpiralMountainAbilities()) {
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_1_TALKED_TO_BOTTLES, true);
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_3_ALL_SM_ABILITIES_LEARNED, true);
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_2, true);
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_C, true);
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_F, true);
        CALL_EVENT(OnSmMovesCompleted);
    }
}
