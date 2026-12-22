#include <libultraship/bridge.h>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "bk_string.h"
#include "core1/viewport.h"
#include "core2/modelRender.h"
#include "core2/print.h"
#include "rand.h"

extern f32 D_8037C5B0[3];
extern u8 D_8037BFB9; // the player is locked
}

namespace {

constexpr s32 kOrb = 0x710;
constexpr s32 kOrbFlag = 5; // file flags 5-12
constexpr s32 kOrbCount = 8;
constexpr s32 kChallengeOrb = 7;
constexpr f32 kPlacedOrbs[][3] = {
    { 3183, 1226, 3345 },  { -8261, 886, 7777 }, { -2973, 783, -5283 },
    { 10379, 566, -3670 }, { 6682, 241, -6978 }, { 2592, 376, -3834 },
};

enum OrbState {
    kOrbIdle = 0,
    kOrbTaken = 2,
    kOrbGone = 3,
    kOrbHidden = 4,
};

struct OrbLocal {
    bool matched;
    bool placed;
    bool done;
    s8 index;
    f32 homeY;
    f32 bobSpeed;
};

OrbLocal* Orb_Local(Actor* actor) {
    return (OrbLocal*)&actor->local;
}

enum CounterState {
    kCounterHidden = 1,
    kCounterRising = 2,
    kCounterHolding = 3,
    kCounterFalling = 4,
};

struct Counter {
    s32 state = kCounterHidden;
    f32 y = 245.0f;
    f32 iconY = 373.0f;
    f32 hold = 0.0f;
    f32 shown = 0.0f;
    f32 iconYaw = 0.0f;
};

Counter sCounter;

void Orb_Take(Actor* self, OrbLocal* local) {
    sCounter.shown = (f32)CorruptedJiggies_CountAvalarOrbs();
    CorruptedJiggies_SetFileFlag(kOrbFlag + local->index, true);
    sCounter.hold = 4.0f;
    gcsfx_play(SFX_C5_TWINKLY_POP);
    gcsfx_play(SFX_14F_FIREWORK_WHISTLING);
    self->state = kOrbTaken;
}

void Orb_Burst(Actor* self, OrbLocal* local) {
    f32 y = self->position[1];
    for (s32 i = 0; i < 3; i++, y += 60.0f) {
        const f32 at[3] = { self->position[0], y, self->position[2] };
        CorruptedJiggies_SparkleBurst(at, ASSET_719_SPRITE_SPARKLE_GREEN_2);
    }
    for (s32 i = 0; i < 3; i++) {
        const f32 x = self->position[0] + randf() * 100.0f;
        const f32 z = self->position[2] + randf() * 100.0f;
        const f32 at[3] = { x, y - 100.0f, z };
        CorruptedJiggies_SparkleBurst(at, ASSET_713_SPRITE_SPARKLE_YELLOW);
    }
    self->state = kOrbGone;
    self->alpha_124_19 = 0;
    local->done = true;
}

void Orb_Bob(Actor* self, OrbLocal* local, f32 dt) {
    local->bobSpeed -= 33.333332f;
    const bool unplaced =
        self->spawn_position[0] == 0.0f && self->spawn_position[1] == 0.0f && self->spawn_position[2] == 0.0f;
    const f32 base = unplaced ? local->homeY : self->spawn_position[1];
    f32 y = self->position[1];
    if (y < base + 10.0f) {
        local->bobSpeed = 400.0f;
        if (y < base && base <= local->homeY) {
            y = base + 5.0f;
        }
    }
    self->position[1] = y + dt * local->bobSpeed;
    if (ml_vec3f_distance(self->position, D_8037C5B0) < 1000.0f && randf() < 0.43f) {
        static constexpr s32 kColors[] = { ASSET_713_SPRITE_SPARKLE_YELLOW, ASSET_716_SPRITE_SPARKLE_WHITE,
                                           ASSET_719_SPRITE_SPARKLE_GREEN_2 };
        CorruptedJiggies_Sparkle(self->position, kColors[randi2(0, 3)]);
    }
}

void Orb_Update(Actor* self) {
    auto* local = Orb_Local(self);
    if (!local->matched) {
        local->matched = true;
        local->index = 0;
        for (s32 i = 0; i < (s32)std::size(kPlacedOrbs); i++) {
            f32 spot[3] = { kPlacedOrbs[i][0], kPlacedOrbs[i][1], kPlacedOrbs[i][2] };
            if (ml_vec3f_distance(spot, self->position) < 100.0f) {
                local->index = (s8)i;
                break;
            }
        }
    }
    if (!local->placed) {
        local->placed = true;
        if (CorruptedJiggies_GetFileFlag(kOrbFlag + local->index)) {
            marker_despawn(self->marker);
            return;
        }
        CorruptedJiggies_SetSolid(self, false);
        self->state = kOrbIdle;
        local->done = false;
        self->alpha_124_19 = 0xFF;
        local->homeY = self->position[1];
        local->bobSpeed = 400.0f;
    }
    if (local->index == kChallengeOrb) {
        if (!CorruptedJiggies_GetLevelFlag(kOrbChallengeOn)) {
            self->state = kOrbHidden;
        } else if (self->state == kOrbHidden) {
            self->state = kOrbIdle;
        }
    }
    const f32 dt = time_getDelta();
    if (self->state == kOrbTaken) {
        Orb_Burst(self, local);
        return;
    }
    if (self->state == kOrbGone || self->state == kOrbHidden) {
        marker_despawn(self->marker);
    } else {
        self->alpha_124_19 = 0xFF;
        self->scale = 1.0f;
        if (!D_8037BFB9 && ml_vec3f_distance(self->position, D_8037C5B0) < 120.0f) {
            Orb_Take(self, local);
        }
    }
    if (!local->done) {
        Orb_Bob(self, local, dt);
    }
}

void Counter_DrawIcon(Gfx** gfx, Mtx** mtx, f32 iconY) {
    BKModelBin* model = (BKModelBin*)assetcache_get(CorruptedJiggies_Asset(0x1608));
    if (model == NULL) {
        return;
    }
    viewport_backupState();
    f32 camera[3] = { 42.0f, 0.0f, 1000.0f };
    f32 cameraRotation[3] = { 0.0f, 0.0f, 0.0f };
    viewport_setPosition_vec3f(camera);
    viewport_setRotation_vec3f(cameraRotation);
    viewport_update();
    viewport_setRenderViewportAndPerspectiveMatrix(gfx, mtx);
    f32 position[3] = { 0.0f, 0.0f, 0.0f };
    f32 rotation[3] = { 0.0f, sCounter.iconYaw, 0.0f };
    f32 offset[3] = { 0.0f, iconY, 0.0f };
    modelRender_setDepthMode(MODEL_RENDER_DEPTH_NONE);
    modelRender_setAlpha(0xFF);
    modelRender_draw(gfx, mtx, position, rotation, 1.5f, offset, model);
    viewport_restoreState();
    viewport_setRenderViewportAndPerspectiveMatrix(gfx, mtx);
}

void Counter_Draw(Gfx** gfx, Mtx** mtx) {
    if (getGameMode() == GAME_MODE_4_PAUSED) {
        return;
    }
    if (getGameMode() != GAME_MODE_3_NORMAL) {
        sCounter.y = 0.0f;
        sCounter.iconY = 0.0f;
        sCounter.hold = 0.0f;
        sCounter.state = kCounterHidden;
        return;
    }
    const f32 dt = time_getDelta();
    switch (sCounter.state) {
        case kCounterHolding:
            sCounter.hold -= dt;
            if (sCounter.hold <= 0.0f) {
                sCounter.hold = 0.0f;
                sCounter.y = 189.0f;
                sCounter.iconY = 188.0f;
                sCounter.state = kCounterFalling;
            }
            break;
        case kCounterRising:
            if (189.0f < sCounter.y) {
                sCounter.y = CorruptedJiggies_ApproachWithin(sCounter.y, 189.0f, 1.0f, 0.5f);
                sCounter.iconY = CorruptedJiggies_ApproachWithin(sCounter.iconY, 188.0f, 1.0f, 0.5f);
            } else {
                sCounter.y = 190.0f;
                sCounter.iconY = 190.0f;
                sCounter.state = kCounterHolding;
            }
            break;
        case kCounterFalling:
            if (0.0f < sCounter.hold) {
                sCounter.state = kCounterRising;
            } else if (sCounter.y < 245.0f) {
                sCounter.y = CorruptedJiggies_EaseToward(190.0f, sCounter.y, 245.0f, 0.083333336f);
                sCounter.iconY = CorruptedJiggies_EaseToward(190.0f, sCounter.iconY, 373.0f, 0.036666665f);
            } else {
                sCounter.y = 245.0f;
                sCounter.iconY = 373.0f;
                sCounter.state = kCounterHidden;
                return;
            }
            break;
        case kCounterHidden:
            if (!(0.0f < sCounter.hold)) {
                return;
            }
            sCounter.state = kCounterRising;
            break;
        default:
            break;
    }
    const f32 step = dt * 2.0f;
    sCounter.shown =
        CorruptedJiggies_StepTowardWithin(sCounter.shown, (f32)CorruptedJiggies_CountAvalarOrbs(), step, step);
    char text[16] = "";
    bk_strIToA(text, (s32)sCounter.shown);
    sCounter.iconYaw = mlNormalizeAngle(sCounter.iconYaw + 15.0f);
    print_bold_spaced(0xA5, (s32)sCounter.y, (u8*)text);
    Counter_DrawIcon(gfx, mtx, sCounter.iconY + 19.0f);
}

} // namespace

s32 CorruptedJiggies_CountAvalarOrbs() {
    s32 count = 0;
    for (s32 i = 0; i < kOrbCount; i++) {
        count += CorruptedJiggies_GetFileFlag(kOrbFlag + i);
    }
    return count;
}

void CorruptedJiggies_SpawnAvalarOrb(s32 index, const f32 position[3]) {
    Actor* orb = spawnQueue_actor_s32(kOrb, (uintptr_t)(s32)position[0], (uintptr_t)(s32)position[1],
                                      (uintptr_t)(s32)position[2]);
    if (orb != NULL) {
        Orb_Local(orb)->matched = true;
        Orb_Local(orb)->index = (s8)index;
    }
}

void CorruptedJiggies_EnableAvalarOrbs() {
    ActorInfo* orb = CorruptedJiggies_AddActor(
        { .actorId = kOrb, .model = CorruptedJiggies_Asset(0x1608), .flags = 0x400, .update = Orb_Update });
    orb->shadow_scale = 0.45f;

    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnHudDraw*)event;
        Counter_Draw(ev->gfx, ev->mtx);
    });
}
