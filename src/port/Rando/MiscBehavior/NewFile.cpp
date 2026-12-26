#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Rando.h"
#include "port/ShipInit.hpp"

#include "functions.h"

namespace Rando {
static void RegisterNewFile_Init() {
    COND_HOOK(OnNewGame, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        player_unlockAbility(ABILITY_A_HOLD_A_JUMP_HIGHER);
        player_unlockAbility(ABILITY_13_1ST_NOTEDOOR);
    });
}

static RegisterShipInitFunc initFunc(RegisterNewFile_Init, { "IS_RANDO" });

} // namespace Rando
