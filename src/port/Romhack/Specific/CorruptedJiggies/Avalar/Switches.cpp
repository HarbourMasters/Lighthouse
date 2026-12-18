#include <libultraship/bridge.h>
#include <algorithm>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/timedfunc.h"

extern f32 D_8037C5B0[3];
}

namespace {

constexpr s32 kSwitchA = 0x700;
constexpr s32 kSwitchB = 0x701;
constexpr s32 kPlatform = 0x712;
constexpr s32 kOrbSevenFlag = 0xC; // file flag: orb 7 is taken
constexpr f32 kOrbSeven[3] = { -304.0f, 1099.0f, -1880.0f };
constexpr s32 kOrbChallengeSeconds = 28;
constexpr s32 kPlatformsSeconds = 35;

// Level flags
constexpr s32 kPlatformsUp = 5;
constexpr s32 kOrbChallengeTimed = 6;
constexpr s32 kPlatformsTimed = 7;

struct SwitchLocal {
    bool inited;
    bool pressed;
    f32 homeY;
};

SwitchLocal* Switch_Local(Actor* actor) {
    return (SwitchLocal*)&actor->local;
}

void Switch_SetLevelFlag(uintptr_t flag) {
    CorruptedJiggies_SetLevelFlag((s32)flag, true);
}

void Switch_StartTimer(uintptr_t seconds) {
    item_set(ITEM_0_HOURGLASS_TIMER, (s32)seconds * 60);
    item_set(ITEM_6_HOURGLASS, 1);
}

bool Switch_Busted(Actor* self) {
    return CorruptedJiggies_BeakBustLanding() && ml_vec3f_distance(self->position, D_8037C5B0) < 120.0f;
}

void SwitchA_Scene() {
    ncStaticCamera_setToNode(1);
    timedFunc_set_1(1.0f, Switch_SetLevelFlag, kOrbChallengeOn);
    timedFunc_set_0(1.0f, [] { CorruptedJiggies_SpawnAvalarOrb(7, kOrbSeven); });
    timedFunc_set_0(1.0f, [] { coMusicPlayer_playMusic(COMUSIC_2B_DING_B, -1); });
    timed_exitStaticCamera(2.5f);
    timedFunc_set_0(2.5f, [] { CorruptedJiggies_LockPlayer(false); });
    timedFunc_set_1(2.5f, Switch_StartTimer, kOrbChallengeSeconds);
    timedFunc_set_1(2.5f, Switch_SetLevelFlag, kOrbChallengeTimed);
}

void SwitchB_Scene() {
    ncStaticCamera_setToNode(2);
    timedFunc_set_1(0.5f, Switch_SetLevelFlag, kPlatformsUp);
    timed_exitStaticCamera(2.5f);
    timedFunc_set_0(2.5f, [] { CorruptedJiggies_LockPlayer(false); });
    timedFunc_set_1(2.5f, Switch_StartTimer, kPlatformsSeconds);
    timedFunc_set_1(2.5f, Switch_SetLevelFlag, kPlatformsTimed);
}

void Switch_EndChallenge(s32 onFlag, s32 timedFlag) {
    item_set(ITEM_6_HOURGLASS, 0);
    CorruptedJiggies_SetLevelFlag(onFlag, false);
    CorruptedJiggies_SetLevelFlag(timedFlag, false);
}

void Switch_Press(Actor* self, SwitchLocal* local, s32 onFlag, s32 seconds, void (*scene)()) {
    if (!Switch_Busted(self)) {
        return;
    }
    if (CorruptedJiggies_GetLevelFlag(onFlag)) {
        gcsfx_play(SFX_90_SWITCH_PRESS);
        Switch_StartTimer(seconds);
    } else if (!local->pressed) {
        gcsfx_play(SFX_90_SWITCH_PRESS);
        CorruptedJiggies_LockPlayer(true);
        timedFunc_set_0(0.75f, scene);
        local->pressed = true;
    }
}

void SwitchA_Update(Actor* self) {
    auto* local = Switch_Local(self);
    if (!local->inited) {
        local->inited = true;
        CorruptedJiggies_SetSolid(self, true);
        self->alpha_124_19 = 0xFF;
        self->state = CorruptedJiggies_GetFileFlag(kOrbSevenFlag) + 1;
        local->homeY = self->position[1];
    }
    if (self->state == 2) {
        local->pressed = true;
        self->position[1] = CorruptedJiggies_Approach(self->position[1], local->homeY - 20.0f, 0.5f);
        return;
    }
    Switch_Press(self, local, kOrbChallengeOn, kOrbChallengeSeconds, SwitchA_Scene);
    if (CorruptedJiggies_GetLevelFlag(kOrbChallengeTimed) && item_getCount(ITEM_0_HOURGLASS_TIMER) == 0) {
        Switch_EndChallenge(kOrbChallengeOn, kOrbChallengeTimed);
        local->pressed = false;
    }
    if (CorruptedJiggies_GetFileFlag(kOrbSevenFlag)) {
        Switch_EndChallenge(kOrbChallengeOn, kOrbChallengeTimed);
        local->pressed = true;
        self->state = 2;
    }
    const f32 target = local->pressed ? local->homeY - 20.0f : local->homeY;
    self->position[1] = CorruptedJiggies_Approach(self->position[1], target, 0.5f);
}

void SwitchB_Update(Actor* self) {
    auto* local = Switch_Local(self);
    if (!local->inited) {
        local->inited = true;
        CorruptedJiggies_SetSolid(self, true);
        self->alpha_124_19 = 0xFF;
        self->state = 1;
        local->homeY = self->position[1];
    }
    if (self->state == 2) {
        local->pressed = true;
    } else {
        Switch_Press(self, local, kPlatformsUp, kPlatformsSeconds, SwitchB_Scene);
        if (CorruptedJiggies_GetLevelFlag(kPlatformsTimed) && item_getCount(ITEM_0_HOURGLASS_TIMER) == 0) {
            Switch_EndChallenge(kPlatformsUp, kPlatformsTimed);
            local->pressed = false;
        }
    }
    const f32 target = local->pressed ? local->homeY - 30.0f : local->homeY;
    self->position[1] = CorruptedJiggies_Approach(self->position[1], target, 0.5f);
}

void Platform_Update(Actor* self) {
    auto* local = Switch_Local(self);
    if (!local->inited) {
        local->inited = true;
        self->alpha_124_19 = 0;
        CorruptedJiggies_SetSolid(self, false);
        local->homeY = self->position[1];
        self->position[1] = local->homeY - 100.0f;
    }
    if (CorruptedJiggies_GetLevelFlag(kPlatformsUp)) {
        self->alpha_124_19 = std::clamp((s32)self->alpha_124_19 + 10, 0, 0xFF);
        self->position[1] = CorruptedJiggies_Approach(self->position[1], local->homeY, 0.25f);
        CorruptedJiggies_SetSolid(self, true);
    } else {
        self->alpha_124_19 = std::clamp((s32)self->alpha_124_19 - 10, 0, 0xFF);
        self->position[1] = CorruptedJiggies_EaseToward(local->homeY, self->position[1], local->homeY - 100.0f, 0.25f);
        CorruptedJiggies_SetSolid(self, false);
    }
}

} // namespace

void CorruptedJiggies_EnableAvalarSwitches() {
    CorruptedJiggies_AddActor(
        { .actorId = kSwitchA, .model = CorruptedJiggies_Asset(0x1600), .flags = 0x400, .update = SwitchA_Update });
    CorruptedJiggies_AddActor(
        { .actorId = kSwitchB, .model = CorruptedJiggies_Asset(0x1601), .flags = 0x400, .update = SwitchB_Update });
    CorruptedJiggies_AddActor(
        { .actorId = kPlatform, .model = CorruptedJiggies_Asset(0x160A), .flags = 0x400, .update = Platform_Update });
}
