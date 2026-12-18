#include <libultraship/bridge.h>
#include <cmath>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/spawnqueue.h"
}

// Actor 0x716 rocks and bobs above the file select and map 0x3F
namespace {

constexpr s32 kBobbingActor = 0x716;
constexpr s32 kPopUpActor = 0x720;
constexpr s32 kBobbingLimit = 3;       // per map
constexpr f32 kPhaseWrap = 31.415926f; // 10 pi

struct DecorLocal {
    u8 pad0[6];
    u8 slot;
};

// The first one ever sets the bob that every one after it follows
// Its phases step per update, not per second
struct Bob {
    bool started;
    f32 baseYaw;
    f32 baseY;
    f32 rockPhase;
    f32 bobPhase;
};

Bob sBob;
s32 sBobbingCount = 0;

f32 DecorActors_StepPhase(f32 phase, f32 step) {
    phase += step;
    return (phase > kPhaseWrap) ? phase - kPhaseWrap : phase;
}

void DecorActors_Update(Actor* self) {
    auto* local = (DecorLocal*)&self->local;
    if (!self->initialized) {
        self->initialized = true;
        local->slot = (u8)sBobbingCount++;
    }
    if (local->slot >= kBobbingLimit) {
        return;
    }
    if (!sBob.started) {
        sBob.started = true;
        self->position[1] -= 20.0f;
        sBob.baseYaw = self->yaw;
        sBob.baseY = self->position[1] + 16.0f;
    }
    sBob.rockPhase = DecorActors_StepPhase(sBob.rockPhase, 0.05f);
    sBob.bobPhase = DecorActors_StepPhase(sBob.bobPhase, 0.07f);
    self->yaw = sBob.baseYaw + sinf(sBob.rockPhase) * 5.0f;
    self->position[1] = sBob.baseY + sinf(sBob.bobPhase) * 12.0f;
}

} // namespace

void CorruptedJiggies_SpawnPopUp(const f32 position[3]) {
    spawnQueue_actor_s32(kPopUpActor, (s32)position[0], (s32)position[1], (s32)position[2]);
}

void CorruptedJiggies_EnableDecorActors() {
    CorruptedJiggies_AddActor({ .actorId = kBobbingActor,
                                .model = CorruptedJiggies_Asset(0x160E),
                                .flags = 0,
                                .update = DecorActors_Update });
    // Counted afresh as the player spawns on each map
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) { sBobbingCount = 0; });
}
