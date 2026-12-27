#include <string>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Rando.h"
#include "port/ShipInit.hpp"

#include "functions.h"

namespace Rando {
static void RegisterFurnaceFun_Init() {
    COND_VB_SHOULD(VB_FF_PATTERN_ROLL, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        fileProgressFlag_setN(FILEPROG_D3_FF_PATTERN, Hash(std::string(SaveData()->seed) + " furnace fun") & 0xFF, 8);
        *should = false;
    });
}

static RegisterShipInitFunc initFunc(RegisterFurnaceFun_Init, { "IS_RANDO" });

} // namespace Rando
