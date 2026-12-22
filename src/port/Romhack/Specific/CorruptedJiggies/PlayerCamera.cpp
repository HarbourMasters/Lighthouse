#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Shared/HackShared.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/timedfunc.h"

extern f32 D_8037C5B0[3]; // the player's position
extern f32 yawIdeal_deg;
}

namespace {

// ---------------------------------------------------------- The return point

struct ReturnPoint {
    s32 position[3];
    s32 yaw;
    s32 map;
};

ReturnPoint sReturn = {};

bool PlayerCamera_Returning(s32 exit) {
    return exit == kReturnExit && CorruptedJiggies_GetSessionFlag(kAwayFlag) && sReturn.map == gsworld_getMap();
}

void PlayerCamera_SnapshotReturn() {
    for (s32 i = 0; i < 3; i++) {
        sReturn.position[i] = (s32)D_8037C5B0[i];
    }
    sReturn.yaw = (s32)yawIdeal_deg;
}

void PlayerCamera_EnableReturn() {
    REGISTER_VB_SHOULD(VB_PLAYER_EXIT_POSITION, EVENT_PRIORITY_NORMAL, {
        const s32 exit = va_arg(args, s32);
        s32* position = va_arg(args, s32*);
        if (PlayerCamera_Returning(exit)) {
            position[0] = sReturn.position[0];
            position[1] = sReturn.position[1];
            position[2] = sReturn.position[2];
            *should = true;
        }
    });

    // Arriving there ends the trip; any other exit forgets the point
    REGISTER_VB_SHOULD(VB_PLAYER_EXIT_YAW, EVENT_PRIORITY_NORMAL, {
        const s32 exit = va_arg(args, s32);
        s32* yaw = va_arg(args, s32*);
        if (!PlayerCamera_Returning(exit)) {
            sReturn = {};
            return;
        }
        CorruptedJiggies_SetSessionFlag(kAwayFlag, false);
        *yaw = sReturn.yaw;
        *should = false;
    });
}

// ------------------------------------------------------------------ The rest

constexpr int kNoPickupPointModels[] = { ASSET_34F_MODEL_BANJO_TERMITE, ASSET_359_MODEL_BANJO_WALRUS,
                                         ASSET_36F_MODEL_BANJO_PUMPKIN, ASSET_374_MODEL_BANJO_CROC };

} // namespace

// Exit 0x1E of the current map puts the player back where he stands `delay` seconds from now, facing the same way,
// while session flag 4 is set
void CorruptedJiggies_SaveReturnPoint(f32 delay) {
    sReturn.map = gsworld_getMap();
    timedFunc_set_0(delay, PlayerCamera_SnapshotReturn);
}

void CorruptedJiggies_EnablePlayerCamera() {
    PlayerCamera_EnableReturn();

    REGISTER_VB_SHOULD(VB_TERMITE_FOOTSTEP_SFX, EVENT_PRIORITY_NORMAL, { *should = false; });

    HackShared_EnablePickupPoints(kNoPickupPointModels);
}
