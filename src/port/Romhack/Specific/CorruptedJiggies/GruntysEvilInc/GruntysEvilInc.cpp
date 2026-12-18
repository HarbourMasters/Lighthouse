#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "actor.h"

void func_802DB2AC(Actor* self);
}

namespace {

bool GruntysEvilInc_HoodMeetsTermite(Actor* baddie) {
    return player_getTransformation() == TRANSFORM_2_TERMITE &&
           baddie->actor_info->modelId == ASSET_52C_MODEL_GRUBLIN_HOOD;
}

} // namespace

// Grublin Hoods are Evil Inc. workers in this hack; they ignore Worker Banjo
void CorruptedJiggies_EnableGruntysEvilInc() {
    REGISTER_VB_SHOULD(VB_HUMANOID_BADDIE_NOTICE_PLAYER, EVENT_PRIORITY_NORMAL, {
        Actor* baddie = va_arg(args, Actor*);
        if (GruntysEvilInc_HoodMeetsTermite(baddie) && baddie->lifetime_value > 0.0f) {
            baddie->lifetime_value -= time_getDelta();
            *should = false;
        }
    });

    // Ahead of ActorHooks' laugh
    REGISTER_VB_SHOULD(VB_HUMANOID_BADDIE_ALERT, EVENT_PRIORITY_LOW, {
        if (!*should) {
            return;
        }
        Actor* baddie = va_arg(args, Actor*);
        if (!GruntysEvilInc_HoodMeetsTermite(baddie)) {
            return;
        }
        auto* local = (Humanoid_Baddies_Actor*)&baddie->local;
        *should = false;
        baddie->unk10_12 = 0;
        subaddie_set_state(baddie, 2);
        baddie->yaw_ideal = mlNormalizeAngle(baddie->yaw + randi2(90, 270));
        local->foundPlayerSfx = SFX_11A_MATROSE_GRUBLIN_AYE;
        func_802DB2AC(baddie);
        baddie->lifetime_value = 5.0f;
    });
}
