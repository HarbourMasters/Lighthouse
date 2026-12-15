#include <libultraship/bridge.h>
#include <algorithm>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Interpolation/FrameInterpolation.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/modelRender.h"
#include "core2/spawnqueue.h"

extern ActorArray* suBaddieActorArray;
}

// Magic carpets are moving platforms in this hack: a conveyor up a slope on map 0x1D and three lanes on map 0x1B
// The carpet actors are invisible solid riders, and the carpets seen are drawn over them
namespace {

constexpr s32 kCarpetActor = 0x753;
constexpr s32 kConveyorMap = MAP_1D_MMM_CELLAR;
constexpr s32 kLanesMap = MAP_1B_MMM_MAD_MONSTER_MANSION;
constexpr u8 kOpaque = 0xFF;

struct CarpetLocal {
    u8 pad0[6];
    u8 slot;
    u8 pad7[0x29];
    bool spawned;
};

CarpetLocal* Carpets_Local(Actor* actor) {
    return (CarpetLocal*)&actor->local;
}

// Bit n set for each spawned carpet in slot n + 1
u32 Carpets_SpawnedSlots() {
    if (suBaddieActorArray == NULL) {
        return 0;
    }
    u32 slots = 0;
    for (s32 i = 0; i < suBaddieActorArray->cnt; i++) {
        Actor* actor = &suBaddieActorArray->data[i];
        CarpetLocal* local = Carpets_Local(actor);
        if (actor->actor_info != NULL && actor->actor_info->actorId == kCarpetActor && local->spawned &&
            local->slot != 0) {
            slots |= 1u << (local->slot - 1);
        }
    }
    return slots;
}

void Carpets_Spawn(const f32 position[3], u8 slot) {
    Actor* carpet = spawnQueue_actor_s32(kCarpetActor, (s32)position[0], (s32)position[1], (s32)position[2]);
    if (carpet != NULL) {
        Carpets_Local(carpet)->spawned = true;
        Carpets_Local(carpet)->slot = slot;
    }
}

u8 Carpets_Ramp(f32 t) {
    return (u8)(s32)(t * 255.0f);
}

// ----------------------------------------------------------- Conveyor (0x1D)

// Each carpet moves one segment per step, fading in on the first and out on the last
constexpr f32 kConveyorPoints[][3] = {
    { 10071.0f, 2400.0f, -1747.0f }, { 7776.0f, 2400.0f, -1747.0f },  { 7776.0f, 3594.0f, -3707.0f },
    { 7776.0f, 4789.0f, -5667.0f },  { 10071.0f, 4789.0f, -5667.0f },
};
constexpr s32 kConveyorCarpets = 4;
constexpr f32 kConveyorStep = 7.5f;

f32 sConveyorTimer = 0.0f;
s32 sConveyorShift = 0;
f32 sConveyorPositions[kConveyorCarpets][3];
u8 sConveyorSegments[kConveyorCarpets];
u8 sConveyorAlpha[kConveyorCarpets] = { kOpaque, kOpaque, kOpaque, kOpaque };

void Carpets_RunConveyor() {
    sConveyorTimer += time_getDelta();
    if (sConveyorTimer > kConveyorStep) {
        sConveyorTimer -= kConveyorStep;
        sConveyorShift = (sConveyorShift + 1 < kConveyorCarpets) ? sConveyorShift + 1 : 0;
    }
    const u32 spawned = Carpets_SpawnedSlots();
    for (s32 i = 0; i < kConveyorCarpets; i++) {
        if (!(spawned & (1u << i))) {
            Carpets_Spawn(kConveyorPoints[i], (u8)(i + 1));
        }
    }
    for (s32 i = 0; i < kConveyorCarpets; i++) {
        const s32 segment = (i + sConveyorShift) & 3;
        CorruptedJiggies_Lerp(sConveyorPositions[i], kConveyorPoints[segment], kConveyorPoints[segment + 1],
                              sConveyorTimer / kConveyorStep);
        sConveyorSegments[i] = (u8)segment;
    }
    const f32 t = sConveyorTimer;
    sConveyorAlpha[0] = (t < 5.25f) ? 0 : (t < 6.375f) ? Carpets_Ramp((t - 5.25f) / 1.125f) : kOpaque;
    sConveyorAlpha[3] = (t < 1.125f) ? kOpaque : (t < 2.25f) ? Carpets_Ramp(1.0f - (t - 1.125f) / 1.125f) : 0;
}

// -------------------------------------------------------------- Lanes (0x1B)

// Lanes A and B each carry three carpets a third of the way per step
// The last carpet crosses lane C, dipping on the way
constexpr f32 kLaneEnds[][2][3] = {
    { { -1700.0f, 2590.0f, 2020.0f }, { -1700.0f, 2590.0f, -4520.0f } },
    { { -3000.0f, 2580.0f, 2020.0f }, { -3000.0f, 2580.0f, -4520.0f } },
    { { -6295.0f, 2584.0f, -852.0f }, { -6295.0f, 2584.0f, -4484.0f } },
};
constexpr s32 kLaneCarpets = 7;
constexpr s32 kCarpetLanes[kLaneCarpets] = { 0, 0, 0, 1, 1, 1, 2 };
constexpr s32 kLaneC = 2;
constexpr s32 kLaneCAlpha = 6;
constexpr f32 kLaneStep = 9.0f;
constexpr f32 kLaneCCrossing = 10.0f;
constexpr f32 kLaneCDip = 60.0f;

// Lanes A and B in thirds (4 points each), then lane C's ends
f32 sLanePoints[10][3];
f32 sLaneTimer = 0.0f;
f32 sLaneCTimer = 0.0f;
s32 sLaneShift = 0;
f32 sLanePositions[kLaneCarpets][3];
u8 sLaneAlphaIndex[kLaneCarpets];
// By segment of lanes A and B, then lane C's
u8 sLaneAlpha[kLaneCAlpha + 1] = { kOpaque, kOpaque, kOpaque };

void Carpets_BuildLanes() {
    for (s32 lane = 0; lane < 2; lane++) {
        const f32(&ends)[2][3] = kLaneEnds[lane];
        for (s32 i = 0; i < 4; i++) {
            CorruptedJiggies_Lerp(sLanePoints[lane * 4 + i], ends[0], ends[1], i / 3.0f);
        }
    }
    std::copy(std::begin(kLaneEnds[kLaneC][0]), std::end(kLaneEnds[kLaneC][0]), sLanePoints[8]);
    std::copy(std::begin(kLaneEnds[kLaneC][1]), std::end(kLaneEnds[kLaneC][1]), sLanePoints[9]);
    sLanePoints[5][1] -= 60.0f;
    sLanePoints[6][1] -= 30.0f;
    sLanePoints[8][1] -= 35.0f;
    sLanePoints[9][1] -= 35.0f;
}

// A carpet's spawn: its lane's first three points, or lane C's start
const f32* Carpets_LaneSpawn(s32 carpet) {
    if (carpet == kLaneCarpets - 1) {
        return sLanePoints[8];
    }
    return sLanePoints[(carpet < 3) ? carpet : carpet + 1];
}

void Carpets_RunLanes() {
    sLaneTimer += time_getDelta();
    sLaneCTimer += time_getDelta();
    if (sLaneTimer > kLaneStep) {
        sLaneTimer -= kLaneStep;
        sLaneShift = (sLaneShift + 1 < 3) ? sLaneShift + 1 : 0;
    }
    if (sLaneCTimer > kLaneCCrossing) {
        sLaneCTimer -= kLaneCCrossing;
    }
    const u32 spawned = Carpets_SpawnedSlots();
    for (s32 i = 0; i < kLaneCarpets; i++) {
        if (!(spawned & (1u << i))) {
            Carpets_Spawn(Carpets_LaneSpawn(i), (u8)(i + 1));
        }
    }
    for (s32 i = 0; i < kLaneCarpets; i++) {
        const s32 lane = kCarpetLanes[i];
        if (lane == kLaneC) {
            const f32 t = sLaneCTimer / kLaneCCrossing;
            CorruptedJiggies_Lerp(sLanePositions[i], sLanePoints[8], sLanePoints[9], t);
            sLanePositions[i][1] -= (t < 0.5f) ? t * kLaneCDip * 2.0f : (1.0f - (t - 0.5f) * 2.0f) * kLaneCDip;
            sLaneAlphaIndex[i] = kLaneCAlpha;
            continue;
        }
        const s32 segment = (i + sLaneShift - lane * 3) % 3;
        const s32 point = lane * 4 + segment;
        CorruptedJiggies_Lerp(sLanePositions[i], sLanePoints[point], sLanePoints[point + 1], sLaneTimer / kLaneStep);
        sLaneAlphaIndex[i] = (u8)segment;
    }
    const f32 t = sLaneTimer;
    sLaneAlpha[0] = (t < 0.45f) ? 0 : (t < 1.35f) ? Carpets_Ramp((t - 0.45f) / 0.9f) : kOpaque;
    sLaneAlpha[2] = (t > 8.55f) ? 0 : (t > 7.65f) ? Carpets_Ramp(1.0f - (t - 7.65f) / 0.9f) : kOpaque;
    const f32 c = sLaneCTimer;
    sLaneAlpha[kLaneCAlpha] = (c < 1.0f) ? Carpets_Ramp(c) : (c > 9.0f) ? Carpets_Ramp(1.0f - (c - 9.0f)) : kOpaque;
}

// -------------------------------------------------------- Actors and drawing

void Carpets_Place(Actor* actor, const f32 position[3], u8 alpha) {
    actor->alpha_124_19 = alpha;
    std::copy(position, position + 3, actor->position);
}

void Carpets_Update(Actor* self) {
    CorruptedJiggies_SetSolid(self, true);
    CarpetLocal* local = Carpets_Local(self);
    if (!local->spawned) {
        return;
    }
    const s32 carpet = local->slot - 1;
    const s32 map = gsworld_getMap();
    if (map == kConveyorMap && carpet >= 0 && carpet < kConveyorCarpets) {
        Carpets_Place(self, sConveyorPositions[carpet], sConveyorAlpha[sConveyorSegments[carpet]]);
    } else if (map == kLanesMap && carpet >= 0 && carpet < kLaneCarpets) {
        Carpets_Place(self, sLanePositions[carpet], sLaneAlpha[sLaneAlphaIndex[carpet]]);
    }
}

Actor* Carpets_HiddenDraw(ActorMarker*, Gfx**, Mtx**, Vtx**) {
    return NULL;
}

void Carpets_Draw(Gfx** gfx, Mtx** mtx, const f32 (*positions)[3], const u8* alphaIndex, const u8* alpha, s32 count) {
    BKModelBin* carpet = (BKModelBin*)assetcache_get(ASSET_3DC_MODEL_MAGIC_CARPET);
    if (carpet == NULL) {
        return;
    }
    for (s32 i = 0; i < count; i++) {
        FrameInterpolation_RecordOpenChild("tcj_carpet", (uintptr_t)i);
        f32 position[3] = { positions[i][0], positions[i][1], positions[i][2] };
        f32 rotation[3] = { 0.0f, 0.0f, 0.0f };
        f32 offset[3] = { 0.0f, 0.0f, 0.0f };
        modelRender_setDepthMode(MODEL_RENDER_DEPTH_FULL);
        modelRender_setAlpha(alpha[alphaIndex[i]]);
        modelRender_draw(gfx, mtx, position, rotation, 1.0f, offset, carpet);
        FrameInterpolation_RecordCloseChild();
    }
    assetcache_release(carpet);
}

} // namespace

void CorruptedJiggies_EnableMagicCarpets() {
    Carpets_BuildLanes();
    if (ActorInfo* carpet = CorruptedJiggies_GetActor(kCarpetActor)) {
        carpet->update_func = Carpets_Update;
        carpet->draw_func = Carpets_HiddenDraw;
    }
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        const s32 map = gsworld_getMap();
        if (map == kConveyorMap) {
            Carpets_RunConveyor();
        } else if (map == kLanesMap) {
            Carpets_RunLanes();
        }
    });
    REGISTER_LISTENER(OnWorldDraw, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnWorldDraw*)event;
        const s32 map = gsworld_getMap();
        if (map == kConveyorMap) {
            Carpets_Draw(ev->gfx, ev->mtx, sConveyorPositions, sConveyorSegments, sConveyorAlpha, kConveyorCarpets);
        } else if (map == kLanesMap) {
            Carpets_Draw(ev->gfx, ev->mtx, sLanePositions, sLaneAlphaIndex, sLaneAlpha, kLaneCarpets);
        }
    });
}
