#include <libultraship/bridge.h>
#include <algorithm>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"

extern ActorInfo chMumboSign5;
}

namespace {

constexpr s32 kTowerMap = MAP_93_GL_DINGPOT;

// Each step moves every sign one point back over 4 seconds
// The one leaving the first point fades out and comes around again at the last
constexpr f32 kStairPoints[][3] = {
    { 0.0f, 0.0f, 0.0f },
    { -5185.0f, 6912.0f, -4524.0f },
    { -4609.0f, 6912.0f, -4679.0f },
    { -4014.0f, 6912.0f, -4866.0f },
    { -3400.0f, 6912.0f, -4669.0f },
    { -2917.0f, 6912.0f, -4533.0f },
    { 0.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f },
    { -5185.0f, 6912.0f, -2598.0f },
    { -4609.0f, 6912.0f, -2434.0f },
    { -4014.0f, 6912.0f, -2236.0f },
    { -3400.0f, 6912.0f, -2410.0f },
    { -2917.0f, 6912.0f, -2560.0f },
    { 0.0f, 0.0f, 0.0f },
};
constexpr s32 kStairSlotPoints[] = { 1, 2, 3, 4, 5, 8, 9, 10, 11, 12 };
constexpr s32 kStairSlots = (s32)std::size(kStairSlotPoints);
constexpr s32 kStairSigns = 5;
constexpr f32 kStairStepsPerSecond = 0.25f;
constexpr f32 kStairSpin = 180.0f;

// The placed points, and the ends half a step past them
f32 sStairPoints[std::size(kStairPoints)][3];
CorruptedJiggiesSignRecord sStairSigns[kStairSlots];
f32 sStairStep = 0.0f;
f32 sStairYaw = 0.0f;

void SignEscalators_BuildStairs() {
    std::copy(&kStairPoints[0][0], &kStairPoints[0][0] + 3 * std::size(kStairPoints), &sStairPoints[0][0]);
    const auto extend = [](s32 out, s32 from, s32 away) {
        for (s32 i = 0; i < 3; i++) {
            sStairPoints[out][i] = sStairPoints[from][i] + (sStairPoints[from][i] - sStairPoints[away][i]) * 0.5f;
        }
    };
    extend(0, 1, 2);
    extend(6, 5, 4);
    extend(7, 8, 9);
    extend(13, 12, 11);
}

void SignEscalators_RunStairs() {
    if (getGameMode() != GAME_MODE_3_NORMAL || gsworld_getMap() != kTowerMap) {
        return;
    }
    const f32 dt = time_getDelta();
    sStairStep += dt * kStairStepsPerSecond;
    f32 t;
    if (sStairStep >= 1.0f) {
        sStairStep = 0.0f;
        t = 1.0f;
    } else {
        t = 1.0f - sStairStep;
    }
    for (s32 stair = 0; stair < 2; stair++) {
        const s32 first = stair * 7; // the stair's near end
        CorruptedJiggiesSignRecord* signs = &sStairSigns[stair * kStairSigns];
        for (s32 i = 0; i < kStairSigns - 1; i++) {
            CorruptedJiggies_Lerp(signs[i].position, sStairPoints[first + 1 + i], sStairPoints[first + 2 + i], t);
        }
        CorruptedJiggiesSignRecord& wrap = signs[kStairSigns - 1];
        if (t < 0.5f) {
            CorruptedJiggies_Lerp(wrap.position, sStairPoints[first + 5], sStairPoints[first + 6], t * 2.0f);
            if (wrap.alphaNibble < 0xF) {
                wrap.alphaNibble++;
            }
        } else {
            CorruptedJiggies_Lerp(wrap.position, sStairPoints[first], sStairPoints[first + 1], (t - 0.5f) * 2.0f);
            if (wrap.alphaNibble != 0) {
                wrap.alphaNibble--;
            }
        }
    }
    sStairYaw = mlNormalizeAngle(sStairYaw - dt * kStairSpin);
    for (CorruptedJiggiesSignRecord& record : sStairSigns) {
        if (record.active) {
            record.rotation[1] = sStairYaw;
        }
    }
}

void (*sSignUpdate)(Actor*) = nullptr;

void SignEscalators_StairUpdate(Actor* self) {
    if (sSignUpdate != nullptr) {
        sSignUpdate(self);
    }
    if (gsworld_getMap() != kTowerMap) {
        return;
    }
    auto* local = CorruptedJiggies_Local<CorruptedJiggiesSignLocal>(self);
    if (!local->inited) {
        const s32 slot = CorruptedJiggies_FindSignSlot(self, kStairPoints, kStairSlotPoints, kStairSlots);
        if (slot < 0) {
            return;
        }
        CorruptedJiggies_ClaimSign(self, sStairSigns[slot], slot);
        sStairSigns[slot].alphaNibble = 0xF;
    }
    CorruptedJiggies_CopySign(self, sStairSigns[local->slot]);
}

} // namespace

void CorruptedJiggies_EnableSignEscalators() {
    SignEscalators_BuildStairs();
    // Chains the sign update the conveyor installed
    sSignUpdate = chMumboSign5.update_func;
    chMumboSign5.update_func = SignEscalators_StairUpdate;
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { SignEscalators_RunStairs(); });
}
