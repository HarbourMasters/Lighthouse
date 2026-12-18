#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/commonParticle.h"

extern s32 D_803726F0[2]; // the sparkle sprite's offset from ASSET_710
extern u8 D_8036366C[];   // the Stop 'N' Swop egg bursts' colors, six RGB rows

void func_80352DE4(void); // the dust puff's init
void func_80352F58(void); // its update
s32 func_80352D9C(void);  // a gray from 245 to 255
void jiggyShine_free(void);
}

namespace {

bool sNextPuffIsShine = false;

// Common particle 8: a dust puff in olive
void RenderFx_OliveSmokeInit() {
    func_80352DE4();
    const u8 projectile = commonParticle_getCurrentProjectileIndex();
    projectile_setColor(projectile, (s32)(func_80352D9C() * 0.75), (s32)(func_80352D9C() * 0.8),
                        (s32)(func_80352D9C() * 0.25));
}

// The shine a jiggy would attach is olive smoke thrown off it
void RenderFx_JiggySmoke(Actor* jiggy) {
    const f32 dx = (randf() * 2.0f - 1.0f) * 15.0f;
    const f32 dy = (randf() * 2.0f - 1.0f) * 5.0f;
    const f32 dz = (randf() * 2.0f - 1.0f) * 15.0f;
    const f32 lift = randf() * 60.0f;
    f32 position[3] = { jiggy->position[0] + dx, jiggy->position[1] + dy + 40.0f, jiggy->position[2] + dz };
    f32 velocity[3] = { dx * 3.0f, dy * 3.0f + 70.0f + lift, dz * 3.0f };
    CorruptedJiggies_NextPuffIsShine();
    func_80352CF4(position, velocity, 120.0f, 4.0f);
}

void RenderFx_EnableParticles() {
    // Every map's particle types reset as it loads
    REGISTER_LISTENER(OnSpawnableActorsReset, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        commonParticleType_set(COMMON_PARTICLE_8_JIGGY_SHINE, RenderFx_OliveSmokeInit, func_80352F58, jiggyShine_free,
                               0, 8);
    });

    REGISTER_VB_SHOULD(VB_JIGGY_SHINE, EVENT_PRIORITY_NORMAL, {
        if (randf() < 0.04) {
            RenderFx_JiggySmoke(va_arg(args, Actor*));
        }
        *should = false;
    });

    REGISTER_LISTENER(OnDustPuffParticle, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        if (sNextPuffIsShine) {
            sNextPuffIsShine = false;
            *((OnDustPuffParticle*)event)->particle = COMMON_PARTICLE_8_JIGGY_SHINE;
        }
    });

    D_803726F0[0] = -1; // sprite 0x70F

    // Gruntycoins burst green
    for (s32 i = 0; i < 6; i++) {
        D_8036366C[3 * i + 0] = 0x63;
        D_8036366C[3 * i + 1] = 0xBA;
        D_8036366C[3 * i + 2] = 0x6E;
    }
}

} // namespace

// The next dust puff (func_80352CF4) comes out in the hack's olive smoke, common particle 8
void CorruptedJiggies_NextPuffIsShine() {
    sNextPuffIsShine = true;
}

void CorruptedJiggies_EnableRenderFx() {
    RenderFx_EnableParticles();
}
