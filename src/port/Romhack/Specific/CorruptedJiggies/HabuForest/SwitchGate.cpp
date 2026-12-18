#include <libultraship/bridge.h>

#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/timedfunc.h"

extern f32 D_8037C5B0[3];
}

namespace {

constexpr s32 kSwitch = 0x718;
constexpr s32 kGate = 0x719;
constexpr s32 kOpenFlag = 0xD; // file flag

struct SwitchLocal {
    bool inited;
    f32 downY;
};

SwitchLocal* Switch_Local(Actor* actor) {
    return (SwitchLocal*)&actor->local;
}

void Switch_Scene() {
    ncStaticCamera_setToNode(0x10);
    timedFunc_set_0(1.0f, CorruptedJiggies_StartRumble);
    timedFunc_set_0(1.0f, [] { CorruptedJiggies_SetFileFlag(kOpenFlag, true); });
    timedFunc_set_0(2.75f, [] { CorruptedJiggies_StopRumble(true); });
    timed_exitStaticCamera(3.75f);
    timedFunc_set_0(3.75f, [] { CorruptedJiggies_LockPlayer(false); });
}

// State 2 is down: pressed now, or open from before
void Switch_Update(Actor* self) {
    auto* local = Switch_Local(self);
    if (!local->inited) {
        local->inited = true;
        CorruptedJiggies_SetSolid(self, true);
        self->state = CorruptedJiggies_GetFileFlag(kOpenFlag) + 1;
        local->downY = self->position[1] - 20.0f;
    }
    if (self->state == 2) {
        self->position[1] = CorruptedJiggies_Approach(self->position[1], local->downY, 0.5f);
        return;
    }
    if (!CorruptedJiggies_BeakBustLanding() || !(ml_vec3f_distance(self->position, D_8037C5B0) < 120.0f)) {
        return;
    }
    gcsfx_play(SFX_90_SWITCH_PRESS);
    CorruptedJiggies_LockPlayer(true);
    timedFunc_set_0(0.75f, Switch_Scene);
    self->state = 2;
}

// Sinks 500 at 300 a second once the flag is set; already sunk if it was set before
void Gate_Update(Actor* self) {
    auto* local = Switch_Local(self);
    if (!local->inited) {
        local->inited = true;
        CorruptedJiggies_SetSolid(self, true);
        self->state = CorruptedJiggies_GetFileFlag(kOpenFlag) + 1;
        local->downY = self->position[1] - 500.0f;
    }
    if (self->state == 2) {
        self->position[1] = local->downY;
        return;
    }
    if (!CorruptedJiggies_GetFileFlag(kOpenFlag)) {
        return;
    }
    self->position[1] -= time_getDelta() * 300.0f;
    if (self->position[1] < local->downY) {
        self->position[1] = local->downY;
        self->state = 2;
    }
}

} // namespace

void CorruptedJiggies_EnableHabuForestSwitchGate() {
    CorruptedJiggies_AddActor(
        { .actorId = kSwitch, .model = CorruptedJiggies_Asset(0x1610), .flags = 0x400, .update = Switch_Update });
    CorruptedJiggies_AddActor(
        { .actorId = kGate, .model = CorruptedJiggies_Asset(0x1611), .flags = 0x400, .update = Gate_Update });
}
