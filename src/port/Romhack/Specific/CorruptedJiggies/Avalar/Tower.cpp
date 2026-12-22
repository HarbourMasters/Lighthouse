#include <libultraship/bridge.h>
#include <algorithm>
#include <cstring>

#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/timedfunc.h"
}

namespace {

constexpr s32 kFirstFloor = 0x702;
constexpr s32 kFloors = 4;
constexpr s32 kReward = 0x25D;
constexpr s32 kRewardAt[3] = { 3243, 5312, -5026 };
constexpr s32 kSettleFrames = 30; // after a map load, risen floors are just there

struct FloorLocal {
    bool inited;
    s8 floor; // 0 at the bottom, -1 for none
    f32 home[3];
    f32 homeYaw;
};

bool sRevealing = false; // a floor's scene is playing
bool sRising = false;

void Tower_EndScene() {
    sRevealing = false;
    CorruptedJiggies_LockPlayer(false);
    ncStaticCamera_exit();
}

void Tower_Reveal(s32 orbs) {
    sRevealing = true;
    CorruptedJiggies_LockPlayer(true);
    sRising = false;
    timed_setStaticCameraToNode(1.0f, 3);
    timedFunc_set_0(2.0f, [] { sRising = true; });
    if (orbs < 8) {
        timedFunc_set_0(6.0f, Tower_EndScene);
        return;
    }
    timedFunc_set_0(6.0f, [] { spawnQueue_actor_s32(kReward, kRewardAt[0], kRewardAt[1], (uintptr_t)kRewardAt[2]); });
    timedFunc_set_0(6.0f, [] { coMusicPlayer_playMusic(COMUSIC_2D_PUZZLE_SOLVED_FANFARE, 32000); });
    timedFunc_set_0(8.5f, Tower_EndScene);
}

void Floor_Update(Actor* self) {
    auto* local = (FloorLocal*)&self->local;
    if (!local->inited) {
        local->inited = true;
        const s32 floor = self->actor_info->modelId - CorruptedJiggies_Asset(0x1602);
        local->floor = (floor >= 0 && floor < kFloors) ? (s8)floor : -1;
        std::memcpy(local->home, self->position, sizeof(local->home));
        local->homeYaw = self->yaw;
    }
    if (local->floor < 0) {
        return;
    }
    const f32 dt = time_getDelta();
    const s32 orbs = CorruptedJiggies_CountAvalarOrbs();
    const s32 floor = local->floor;
    if (orbs < 2 * (floor + 1)) {
        self->position[0] = local->home[0];
        self->position[1] = local->home[1] - 250.0f;
        self->position[2] = local->home[2];
        self->yaw = CorruptedJiggies_WrapAngle(local->homeYaw - 70.0f);
        self->alpha_124_19 = 0;
        CorruptedJiggies_SetSolid(self, false);
        return;
    }
    if (CorruptedJiggies_UpdatesSinceMapLoad() < kSettleFrames) {
        self->alpha_124_19 = 0xFF;
        std::memcpy(self->position, local->home, sizeof(local->home));
        self->yaw = local->homeYaw;
        CorruptedJiggies_SetSolid(self, true);
        CorruptedJiggies_SetLevelFlag(floor, true);
        return;
    }
    if (!CorruptedJiggies_GetLevelFlag(floor)) {
        CorruptedJiggies_SetLevelFlag(floor, true);
        if (!sRevealing) {
            Tower_Reveal(orbs);
        }
    }
    if (!sRising) {
        return;
    }
    self->position[1] = CorruptedJiggies_Approach(self->position[1], local->home[1], dt * 2.0f);
    self->yaw = CorruptedJiggies_ApproachAngle(self->yaw, local->homeYaw, dt * 2.0f, 0);
    self->alpha_124_19 = std::clamp((s32)((f32)self->alpha_124_19 + dt * 128.0f), 0, 0xFF);
    CorruptedJiggies_SetSolid(self, true);
}

} // namespace

void CorruptedJiggies_EnableAvalarTower() {
    for (s32 i = 0; i < kFloors; i++) {
        CorruptedJiggies_AddActor({ .actorId = (s16)(kFirstFloor + i),
                                    .model = CorruptedJiggies_Asset(0x1602 + i),
                                    .flags = 0x400,
                                    .update = Floor_Update });
    }
}
