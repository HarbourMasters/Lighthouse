#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"

extern ActorInfo chCarriedAcorn;
extern ActorInfo chAutumnOutdoorNabnut;
extern ActorInfo D_8038E374; // Ugly Tooty
extern struct3s* D_80381034; // the rain
}
// CCW's acorns are spirits in this hack; they spin around
namespace {

void (*sAcornUpdate)(Actor*) = nullptr;

void Acorn_Update(Actor* self) {
    if (sAcornUpdate != nullptr) {
        sAcornUpdate(self);
    }
    self->yaw = mlNormalizeAngle(self->yaw + time_getDelta() * -120.0f);
}

// Ugly Tooty is Gregg the Reaper in this hack
// He turns to face the player and can be walked through
void UglyTooty_Update(Actor* self) {
    CorruptedJiggies_SetSolid(self, false);
    CorruptedJiggies_FacePlayer(self);
}

void (*sNabnutUpdate)(Actor*) = nullptr;

// Nabnut is a demon in this hack
// He can be walked through
void Nabnut_Update(Actor* self) {
    if (sNabnutUpdate != nullptr) {
        sNabnutUpdate(self);
    }
    CorruptedJiggies_SetSolid(self, false);
}

} // namespace

void CorruptedJiggies_EnableDampesGraveyard() {
    sAcornUpdate = chCarriedAcorn.update_func;
    chCarriedAcorn.update_func = Acorn_Update;
    D_8038E374.update_func = UglyTooty_Update;

    sNabnutUpdate = chAutumnOutdoorNabnut.update_func;
    chAutumnOutdoorNabnut.update_func = Nabnut_Update;
    chAutumnOutdoorNabnut.update2_func = Nabnut_Update;

    // The summer and spring doors rise to set heights
    REGISTER_VB_SHOULD(VB_CCW_SEASON_DOOR_RAISE_HEIGHT, EVENT_PRIORITY_NORMAL, {
        Actor* door = va_arg(args, Actor*);
        if (door->modelCacheIndex == ACTOR_16D_CCW_SUMMER_SEASON_DOOR) {
            door->unk1C[1] = 1788.0f;
            *should = false;
        } else if (door->modelCacheIndex == ACTOR_1E3_CCW_SPRING_SEASON_DOOR) {
            door->unk1C[1] = -211.0f;
            *should = false;
        }
    });

    // The rain's cycle stays at its start while its sound holds the first sound slot
    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        const s32 map = gsworld_getMap();
        if ((map == MAP_44_CCW_SUMMER || map == MAP_64_CCW_WINTER_NABNUTS_WATER_SUPPLY) && D_80381034 != NULL &&
            D_80381034->unk0 == 1) {
            D_80381034->unk38 = 0.0f;
        }
    });
}
