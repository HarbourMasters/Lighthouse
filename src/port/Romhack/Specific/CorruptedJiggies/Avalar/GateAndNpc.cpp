#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "lair/jigsawpicture.h"

void activateDoubleHealth(void);
}

namespace {

constexpr s32 kGate = 0x713;
constexpr s32 kNpc = 0x714;

struct GateLocal {
    bool inited;
    f32 homeY;
};

void Gate_Update(Actor* self) {
    auto* local = (GateLocal*)&self->local;
    if (!local->inited) {
        if (CorruptedJiggies_GetFileFlag(kPictureElevenFlag)) {
            marker_despawn(self->marker);
            return;
        }
        local->inited = true;
        local->homeY = self->position[1];
    }
    if (!CorruptedJiggies_GetFileFlag(kPictureElevenFlag)) {
        return;
    }
    switch (self->state) {
        case 2:
            self->position[1] -= time_getDelta() * 300.0f;
            if (self->position[1] < local->homeY - 500.0f) {
                self->state = 3;
            }
            break;
        case 3:
            CorruptedJiggies_StopRumble(true);
            marker_despawn(self->marker);
            break;
        default:
            CorruptedJiggies_StartRumble();
            self->state = 2;
            break;
    }
}

void Npc_Update(Actor* self) {
    CorruptedJiggies_SetSolid(self, false);
    CorruptedJiggies_FacePlayer(self);
}

} // namespace

void CorruptedJiggies_EnableAvalarGateAndNpc() {
    CorruptedJiggies_AddActor(
        { .actorId = kGate, .model = CorruptedJiggies_Asset(0x160B), .flags = 0x400, .update = Gate_Update });
    CorruptedJiggies_AddActor(
        { .actorId = kNpc, .model = CorruptedJiggies_Asset(0x160C), .flags = 0, .update = Npc_Update });

    // The hack's boot code rewrites picture 11, after the ROM data Torch exports
    PICTURE_INFO[10] = { 4, 3, 0x50 };

    // Finishing picture 11 holds the player on a camera, and sets file flag 4 before health doubles
    REGISTER_VB_SHOULD(VB_DOUBLE_HEALTH_PICTURE_COMPLETE, EVENT_PRIORITY_NORMAL, {
        if (!*should) {
            return;
        }
        timedFunc_set_0(0.0f, [] { CorruptedJiggies_LockPlayer(true); });
        bs_setState(BS_73_UNKNOWN);
        timedFunc_set_0(1.0f, [] { ncStaticCamera_setToNode(6); });
        timedFunc_set_0(2.0f, [] { CorruptedJiggies_SetFileFlag(kPictureElevenFlag, true); });
        timedFunc_set_0(5.5f, [] {
            CorruptedJiggies_LockPlayer(false);
            ncStaticCamera_exit();
            timedFunc_set_0(1.5f, activateDoubleHealth);
            gcpausemenu_80314AC8(0);
        });
        *should = false;
    });
}
