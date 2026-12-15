#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"

extern f32 D_8037C5B0[3]; // the player's position
}

namespace {

// Map 0x27 shows no underwater tint while the player is between these heights
constexpr f32 kDryBandBottom = -6668.0f;
constexpr f32 kDryBandTop = -4275.0f;

} // namespace

void CorruptedJiggies_EnableGoldmineCanyon() {
    REGISTER_VB_SHOULD(VB_UNDERWATER_TINT_DRAW, EVENT_PRIORITY_NORMAL, {
        const f32 y = D_8037C5B0[1];
        if (gsworld_getMap() == MAP_27_FP_FREEZEEZY_PEAK && kDryBandBottom <= y && y <= kDryBandTop) {
            *should = false;
        }
    });
}
