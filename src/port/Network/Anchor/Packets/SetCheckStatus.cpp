#include "port/Network/Anchor/Anchor.h"
#include <nlohmann/json.hpp>
#include <libultraship/libultraship.h>

#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/Rando/ShuffleBehavior/Spots.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/UI/Notification.h"
#include "port/UI/cvar_prefixes.h"

/**
 * SET_CHECK_STATUS
 *
 * Sent when this player collects a randomizer check. A teammate marks it collected, takes its pickup out of the map
 * they're in and gets what it holds, except a trap.
 */

void Anchor::SendPacket_SetCheckStatus(s32 randoCheckId) {
    if (!IsSaveLoaded() || !roomState.syncItemsAndFlags) {
        return;
    }

    nlohmann::json payload;
    payload["type"] = SET_CHECK_STATUS;
    payload["targetTeamId"] = CVarGetString(CVAR_REMOTE_ANCHOR("TeamId"), "default");
    payload["addToQueue"] = true;
    // By name. A check's number can change between builds.
    payload["check"] = Rando::StaticData::Checks[randoCheckId].key;

    SendJsonToRemote(payload);
}

// A jiggy, empty honeycomb or Mumbo token spot also arrives as a COLLECT_ITEM, sent when it's touched. The first of
// the two to arrive says who collected it.
void Anchor::AdoptRemoteCheck(s32 randoCheckId, uint32_t clientId) {
    const RandoCheckId check = (RandoCheckId)randoCheckId;
    if (!IS_RANDO || check <= RC_UNKNOWN || check >= RC_MAX || !Rando::IsPlaced(check)) {
        return;
    }
    const bool wasCollected = Rando::ItemQueue::IsEligible(check);
    ApplyRemote([&] { Rando::ItemQueue::AdoptCheck(check); });
    Rando::RemoveSpot(check);

    if (!wasCollected && Rando::IsShuffled(check) && ShouldShowNotifications() &&
        CVarGetInteger(CVAR_RANDOMIZER_SETTING("RandoNotifications"), 1)) {
        const RandoItemId randoItemId = RANDO_SAVE_CHECKS[check].randoItemId;
        const std::string label = Rando::GetLabelText(check, randoItemId);
        Notification::Emit({
            .prefix = GetClientName(clientId),
            .message = "collected",
            .suffix = label.empty() ? Rando::StaticData::GetNameWithArticle(randoItemId) : label,
        });
    }
}

void Anchor::HandlePacket_SetCheckStatus(nlohmann::json& payload) {
    if (!IsSaveLoaded() || !roomState.syncItemsAndFlags) {
        return;
    }

    AdoptRemoteCheck(Rando::StaticData::GetCheckByKey(payload.at("check").get<std::string>()),
                     payload.value("clientId", 0u));
}
