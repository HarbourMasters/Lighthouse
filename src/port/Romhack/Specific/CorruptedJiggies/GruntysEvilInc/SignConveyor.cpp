#include <libultraship/bridge.h>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <iterator>
#include <string>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/ResourceHelpers.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/model.h"
#include "core2/spawnqueue.h"

extern ActorInfo chMumboSign5;
extern ActorInfo chMumboSign10;
extern ActorArray* suBaddieActorArray;
}

namespace {

constexpr s32 kBeltMap = MAP_28_MMM_EGG_ROOM;

// The first slot of each three rolls on late, the middle one rides the whole move and the last rolls off early, all at
// the middle one's speed
constexpr f32 kBeltPoints[][3] = {
    { -2413.0f, 146.0f, 5115.0f },  { -2413.0f, 146.0f, 3412.0f },  { -2413.0f, 146.0f, 1529.0f },
    { -2413.0f, 146.0f, 382.0f },   { -2413.0f, 146.0f, -216.0f },  { -2413.0f, 146.0f, -1378.0f },
    { -2413.0f, 146.0f, -3250.0f }, { -2413.0f, 146.0f, -4953.0f },
};
constexpr s32 kBeltSlotPoints[] = { 0, 1, 2, 4, 5, 6 };
constexpr s32 kBeltSlots = (s32)std::size(kBeltSlotPoints);

constexpr f32 kBeltMoveSeconds = 7.75f;
constexpr f32 kBeltPauseSeconds = 2.0f;
constexpr f32 kBeltSettleSeconds = 0.05f;
constexpr f32 kBeltOvershoot = -0.05f;
constexpr f32 kBeltScrollSpeed = 18.064516f;
constexpr f32 kBeltRestYaw = 90.0f;
constexpr f32 kBeltMaxSpin = 180.0f;
constexpr f32 kNewFiveSignScale = 2.26f;

CorruptedJiggiesSignRecord sBeltSigns[kBeltSlots];
f32 sBeltLengths[kBeltSlots];
f32 sBeltMove = kBeltMoveSeconds; // counts down through a move
f32 sBeltSettle = 0.0f;           // a short step back after the move
f32 sBeltPause = 0.0f;
f32 sBeltSpin = 0.0f; // degrees per second
f32 sBeltYaw = kBeltRestYaw;
bool sBeltScrolling = false;
f32 sBeltScroll = 0.0f;

void SignConveyor_MeasureBelt() {
    for (s32 slot = 0; slot < kBeltSlots; slot++) {
        const f32* from = kBeltPoints[kBeltSlotPoints[slot]];
        const f32* to = kBeltPoints[kBeltSlotPoints[slot] + 1];
        const f32 d[3] = { to[0] - from[0], to[1] - from[1], to[2] - from[2] };
        sBeltLengths[slot] = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    }
}

f32 SignConveyor_TurnDown(f32 yaw, f32 target, f32 rate) {
    f32 gap = fmodf(fabsf(target - yaw), 360.0f);
    gap = std::min(gap, 360.0f - gap);
    if (gap < 1.0f) {
        return mlNormalizeAngle(yaw);
    }
    const f32 step = gap * rate * CorruptedJiggies_FrameScale();
    return mlNormalizeAngle(yaw - step * 0.5f);
}

// Three 10-token signs and four 5-token ones stay on the belt
void SignConveyor_RefillBelt() {
    s32 tens = 0;
    s32 fives = 0;
    for (s32 i = 0; suBaddieActorArray != NULL && i < suBaddieActorArray->cnt; i++) {
        ActorInfo* info = suBaddieActorArray->data[i].actor_info;
        if (info == NULL) {
            continue;
        }
        tens += info->actorId == ACTOR_36B_10_MUMBO_TOKEN_SIGN;
        fives += info->actorId == ACTOR_368_5_MUMBO_TOKEN_SIGN;
    }
    if (tens == 2) {
        spawnQueue_actor_s32(ACTOR_36B_10_MUMBO_TOKEN_SIGN, -2413, 146, 5115);
    }
    if (fives == 3) {
        if (Actor* sign = spawnQueue_actor_s32(ACTOR_368_5_MUMBO_TOKEN_SIGN, -2413, 146, -216)) {
            sign->scale = kNewFiveSignScale;
        }
    }
}

// Returns the belt texture's scroll speed
f32 SignConveyor_StepBeltTimers(f32 dt) {
    const f32 moveBefore = sBeltMove;
    if (sBeltSettle > 0.0f) {
        sBeltSettle -= dt;
        sBeltMove += dt;
        if (sBeltSettle <= 0.0f) {
            sBeltMove = 0.0f;
            sBeltPause = kBeltPauseSeconds;
            sBeltSettle = 0.0f;
        }
        return (moveBefore == 0.0f) ? 0.0f : -kBeltScrollSpeed;
    }
    if (sBeltPause == 0.0f) {
        sBeltMove = moveBefore - dt;
        if (sBeltMove <= kBeltOvershoot) {
            sBeltMove = kBeltOvershoot;
            sBeltSettle = kBeltSettleSeconds;
        }
        return (moveBefore == 0.0f) ? 0.0f : kBeltScrollSpeed;
    }
    if (moveBefore != 0.0f) {
        return kBeltScrollSpeed;
    }
    sBeltPause -= dt;
    if (sBeltPause <= 0.0f) {
        sBeltPause = 0.0f;
        sBeltMove = kBeltMoveSeconds;
    }
    return 0.0f;
}

// A slot whose segment is shorter than the middle one's covers it in the move's last share, or its first
void SignConveyor_PlaceBeltSign(s32 slot, f32 progress, bool entering) {
    const f32* from = kBeltPoints[kBeltSlotPoints[slot]];
    const f32* to = kBeltPoints[kBeltSlotPoints[slot] + 1];
    const f32 share = sBeltLengths[slot] / sBeltLengths[1]; // the hack scales both groups by slot 1
    f32 t;
    if (entering) {
        t = (progress < 1.0f - share) ? 0.0f : (progress - (1.0f - share)) / share;
        sBeltSigns[slot].alphaNibble = (t == 0.0f) ? 0 : 0xF;
    } else {
        t = (share < progress) ? 1.0f : progress / share;
        sBeltSigns[slot].alphaNibble = (t == 1.0f) ? 0 : 0xF;
    }
    CorruptedJiggies_Lerp(sBeltSigns[slot].position, from, to, t);
}

void SignConveyor_RunBelt() {
    if (getGameMode() != GAME_MODE_3_NORMAL || gsworld_getMap() != kBeltMap) {
        return;
    }
    SignConveyor_RefillBelt();
    const f32 dt = time_getDelta();
    sBeltScroll = SignConveyor_StepBeltTimers(dt);
    sBeltScrolling = true;

    const f32 progress = 1.0f - sBeltMove / kBeltMoveSeconds;
    for (s32 slot = 0; slot < kBeltSlots; slot++) {
        if (slot % 3 == 1) {
            CorruptedJiggies_Lerp(sBeltSigns[slot].position, kBeltPoints[kBeltSlotPoints[slot]],
                                  kBeltPoints[kBeltSlotPoints[slot] + 1], progress);
            sBeltSigns[slot].alphaNibble = 0xF;
        } else {
            SignConveyor_PlaceBeltSign(slot, progress, slot % 3 == 0);
        }
    }

    // The signs spin up while the belt runs, and ease back to facing along it in the pause
    if (sBeltPause > 0.0f) {
        sBeltYaw = SignConveyor_TurnDown(sBeltYaw, kBeltRestYaw, 0.3f);
        sBeltSpin = 0.0f;
    } else {
        sBeltSpin = std::min(sBeltSpin + 2.0f, kBeltMaxSpin);
        sBeltYaw -= dt * sBeltSpin;
    }
    sBeltYaw = mlNormalizeAngle(sBeltYaw);
    for (CorruptedJiggiesSignRecord& record : sBeltSigns) {
        if (record.active) {
            record.rotation[1] = sBeltYaw;
        }
    }
}

void SignConveyor_BeltUpdate(Actor* self) {
    if (gsworld_getMap() != kBeltMap) {
        return;
    }
    auto* local = CorruptedJiggies_Local<CorruptedJiggiesSignLocal>(self);
    if (!local->inited) {
        const s32 slot = CorruptedJiggies_FindSignSlot(self, kBeltPoints, kBeltSlotPoints, kBeltSlots);
        if (slot < 0) {
            return;
        }
        CorruptedJiggies_ClaimSign(self, sBeltSigns[slot], slot);
    }
    CorruptedJiggies_CopySign(self, sBeltSigns[local->slot]);
}

// The belt's xlu model is one mesh: its first six vertices become mesh 0x79, which the belt texture's scroll moves
constexpr s16 kBeltMesh = 0x78;
constexpr s16 kScrollMesh = 0x79;
constexpr s16 kScrollMeshVertices = 6;

void SignConveyor_SplitBeltMesh(BKModelBin* bin) {
    if (bin->mesh_list_offset == 0) {
        return;
    }
    BKMeshList* list = modelbin_getMeshList(bin);
    BKMesh* mesh = (BKMesh*)list->data;
    if (list->count != 1 || mesh->uid != kBeltMesh || mesh->vtx_count <= kScrollMeshVertices) {
        return;
    }
    // The second mesh's header takes four bytes past the list, out of the padding before the next section
    const s32 end = bin->mesh_list_offset + (s32)sizeof(s16) * (3 + mesh->vtx_count);
    s32 next = INT_MAX;
    for (s32 offset : { bin->anim_vertices_list_offset, bin->animated_texture_list_offset, bin->vtx_list_offset,
                        bin->gfx_list_offset }) {
        if (offset > bin->mesh_list_offset) {
            next = std::min(next, offset);
        }
    }
    if (end + (s32)(2 * sizeof(s16)) > next) {
        return;
    }
    const s16 restCount = mesh->vtx_count - kScrollMeshVertices;
    s16* rest = &mesh->vertices[kScrollMeshVertices];
    std::memmove(rest + 2, rest, restCount * sizeof(s16));
    list->count = 2;
    mesh->vtx_count = kScrollMeshVertices;
    rest[0] = kBeltMesh;
    rest[1] = restCount;
}

} // namespace

void CorruptedJiggies_EnableSignConveyor() {
    SignConveyor_MeasureBelt();
    chMumboSign5.update_func = SignConveyor_BeltUpdate;
    chMumboSign10.update_func = SignConveyor_BeltUpdate;
    chMumboSign5.draw_func = CorruptedJiggies_DrawSign;
    chMumboSign10.draw_func = CorruptedJiggies_DrawSign;
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { SignConveyor_RunBelt(); });

    REGISTER_LISTENER(OnMeshScroll, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnMeshScroll*)event;
        if (!sBeltScrolling) {
            return;
        }
        const bool opaque = ev->model == mapModel_getModel(0);
        const bool beltMesh =
            gsworld_getMap() == kBeltMap && ev->model == mapModel_getModel(1) && ev->meshId == kScrollMesh;
        if (opaque || beltMesh) {
            *ev->speed = sBeltScroll;
        }
    });
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) { sBeltScrolling = false; });

    REGISTER_LISTENER(OnModelBinBuilt, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnModelBinBuilt*)event;
        std::string path = ResourceHelpers_GetActiveAssetPath(ASSET_148A_MODEL_MMM_EGG_ROOM_XLU);
        std::replace(path.begin(), path.end(), '\\', '/');
        if (path == ev->path) {
            SignConveyor_SplitBeltMesh((BKModelBin*)ev->bin);
        }
    });
}
