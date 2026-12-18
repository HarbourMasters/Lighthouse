#include <libultraship/bridge.h>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <unordered_map>
#include <vector>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Interpolation/FrameInterpolation.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "functions.h"
#include "core1/core1.h"
#include "core2/fileprogress.h"
#include "core2/model.h"
#include "core2/timedfunc.h"
#include "core2/commonParticle.h"
#include "core2/particle.h"
#include "rand.h"

extern u8 D_8037D2BA; // the beak buster's phase
extern f32 D_8037C5B0[3];
extern u8 D_8037BF60; // the player is on the ground
extern f32 s_player_velocity[3];
extern OSContPad sInputs[MAXCONTROLLERS];
extern f32 yaw_deg;
extern f32 yawIdeal_deg;
void func_80324BA0(s32 arg0);
s32 func_8029BAF0(void); // the player's movement kind
ParticleEmitter* __fxSparkle_create(s16 position[3], f32 height, enum asset_e sprite_id);
}

namespace {

constexpr s32 kBeakBusterLanded = 3;
constexpr s32 kRumbleSource = 0;
constexpr s32 kPlateVertexLimit = 100;
constexpr f32 kPlateRadius = 200.0f;
constexpr f32 kFaceNear = 50.0f;
constexpr f32 kStillSpeed = 250.0f; // he can ask only while slower
constexpr s32 kMovingFly = 7;
constexpr s32 kMovingTrot = 8;
constexpr f32 kRadToDeg = 57.29577951308232f;
constexpr f32 kDegToRad = 0.017453292519943295f;

struct ExplosionBox {
    f32 halfWidth;
    f32 zFrom;
    f32 zTo;
    f32 yFrom;
    f32 yTo;
};

constexpr ExplosionBox kFlatExplosion = { 250.0f, 400.0f, 0.0f, 0.0f, 0.0f };
constexpr ExplosionBox kExplosionBands[] = {
    { 250.0f, 400.0f, 0.0f, 50.0f, 500.0f },    { 250.0f, 400.0f, 0.0f, 500.0f, 1000.0f },
    { 250.0f, 400.0f, 0.0f, 1000.0f, 1500.0f }, { 450.0f, 200.0f, 200.0f, 1500.0f, 2000.0f },
    { 650.0f, 0.0f, 400.0f, 2000.0f, 2500.0f }, { 850.0f, -200.0f, 600.0f, 1000.0f, 2500.0f },
};

void Scripts_ExplodeAt(uintptr_t x, uintptr_t y, uintptr_t z, uintptr_t sfx, uintptr_t variant) {
    if (sfx) {
        CorruptedJiggies_ExplosionSfx();
    }
    const f32 position[3] = { (f32)(s32)x, (f32)(s32)y, (f32)(s32)z };
    CorruptedJiggies_Explosion(position, (s32)variant);
}

std::unordered_map<const CorruptedJiggiesPlate*, std::vector<Vtx*>> sPlateVertices;

std::vector<Vtx*>& Scripts_PlateVertices(const CorruptedJiggiesPlate& plate, BKModelBin* bin) {
    std::vector<Vtx*>& vertices = sPlateVertices[&plate];
    if (!vertices.empty() || bin->vtx_list_offset == 0) {
        return vertices;
    }
    BKVertexList* list = modelbin_getVtxList(bin);
    const s32 count = (u16)list->count;
    for (s32 i = 0; i < count && (s32)vertices.size() < kPlateVertexLimit; i++) {
        Vtx& vertex = list->vertices[i];
        if ((s16)vertex.v.ob[1] != plate.y) {
            continue;
        }
        const f32 dx = plate.center[0] - vertex.v.ob[0];
        const f32 dy = plate.center[1] - plate.y;
        const f32 dz = plate.center[2] - vertex.v.ob[2];
        if (sqrtf(dx * dx + dy * dy + dz * dz) < kPlateRadius) {
            vertices.push_back(&vertex);
        }
    }
    return vertices;
}

s32 sUpdatesSinceMapLoad = 0;

constexpr f32 kSignSlotRadius = 50.0f;
constexpr f32 kSignJumpDistance = 200.0f; // more than a sign moves in a frame, less than a segment

} // namespace

// The hack's dialog flags: 1 shows it at position, 2 and 8 add vanilla flags 0x80 and 2, and 4 holds volatile flag
// 0x1E around it
// False if the dialog didn't show
bool CorruptedJiggies_ShowDialog(s32 textId, s32 hackFlags, f32* position) {
    s32 flags = 0;
    if (hackFlags & 1) {
        flags |= 8;
    } else {
        position = nullptr;
    }
    if (hackFlags & 2) {
        flags |= 0x80;
    }
    if (hackFlags & 8) {
        flags |= 2;
    }
    if (!(hackFlags & 4)) {
        return gcdialog_showDialog(textId, flags, position, NULL, NULL, NULL);
    }
    const bool held = volatileFlag_getAndSet(VOLATILE_FLAG_1E, true);
    const bool shown = gcdialog_showDialog(textId, flags, position, NULL, NULL, NULL);
    volatileFlag_set(VOLATILE_FLAG_1E, held);
    return shown;
}

void CorruptedJiggies_LockPlayer(bool lock) {
    func_80324BA0(lock ? 3 : 0);
}

bool CorruptedJiggies_BeakBustLanding() {
    return bs_getState() == BS_F_BBUSTER && D_8037D2BA == kBeakBusterLanded;
}

void CorruptedJiggies_SetSolid(Actor* actor, bool solid) {
    if (actor->marker->propPtr != NULL) {
        actor->marker->propPtr->unk8_3 = solid;
    }
}

bool CorruptedJiggies_InPlay() {
    return getGameMode() == GAME_MODE_3_NORMAL && !CorruptedJiggies_InTitleRooms(gsworld_getMap());
}

bool CorruptedJiggies_InTitleRooms(s32 map) {
    return map == kTitleRoom || (map & ~2) == MAP_3D_RBB_NAVIGATION_ROOM;
}

s32 CorruptedJiggies_UpdatesSinceMapLoad() {
    return sUpdatesSinceMapLoad;
}

// Still on the ground and holding B
bool CorruptedJiggies_PlayerAsks() {
    const f32* v = s_player_velocity;
    return D_8037BF60 && (sInputs[0].button & B_BUTTON) && sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) < kStillSpeed;
}

void CorruptedJiggies_PlaySfx(uintptr_t sfx) {
    gcsfx_play((enum sfx_e)sfx);
}

// This tick's 30 Hz frames, at least 1
f32 CorruptedJiggies_FrameScale() {
    return std::max(time_getDelta() * 30.0f, 1.0f);
}

// Snaps within 1
f32 CorruptedJiggies_Approach(f32 current, f32 target, f32 rate) {
    return CorruptedJiggies_ApproachWithin(current, target, rate, 1.0f);
}

f32 CorruptedJiggies_ApproachWithin(f32 current, f32 target, f32 rate, f32 within) {
    f32 difference = target - current;
    if (fabsf(difference) < within) {
        return target;
    }
    difference *= CorruptedJiggies_FrameScale();
    return current + rate * difference * 0.5f;
}

// Snaps within step + 1
f32 CorruptedJiggies_StepToward(f32 current, f32 target, f32 step) {
    return CorruptedJiggies_StepTowardWithin(current, target, step, step + 1.0f);
}

f32 CorruptedJiggies_StepTowardWithin(f32 current, f32 target, f32 step, f32 within) {
    if (fabsf(target - current) < within) {
        return target;
    }
    return (current < target) ? current + step : current - step;
}

// Speeds up as it nears end and never overshoots
f32 CorruptedJiggies_EaseToward(f32 start, f32 current, f32 end, f32 duration) {
    const f32 span = end - start;
    if ((span > 0.0f) ? (end < current) : (current < end)) {
        return end;
    }
    const f32 step = span / (2.0f * duration * fabsf(end - current)) * CorruptedJiggies_FrameScale();
    const f32 next = current + step;
    return ((span > 0.0f) ? (end < next) : (next < end)) ? end : next;
}

// Degrees into [-180, 180)
f32 CorruptedJiggies_WrapAngle(f32 angle) {
    while (180.0f <= angle) {
        angle -= 360.0f;
    }
    while (angle < -180.0f) {
        angle += 360.0f;
    }
    return angle;
}

// Returns [0, 360) and turns the long way past 180 apart
// Direction 1 always turns up, 2 always down, 0 keeps the computed way
f32 CorruptedJiggies_ApproachAngle(f32 current, f32 target, f32 rate, s32 direction) {
    const f32 from = CorruptedJiggies_WrapAngle(current);
    const f32 to = CorruptedJiggies_WrapAngle(target);
    f32 turn;
    if (to < from) {
        const f32 apart = from - to;
        turn = (apart <= 180.0f) ? -apart : apart - 360.0f;
    } else {
        const f32 apart = to - from;
        turn = (apart <= 180.0f) ? apart : 360.0f - apart;
    }
    turn = mlNormalizeAngle(turn);
    if (180.0f <= turn) {
        turn -= 360.0f;
    }
    if (fabsf(turn) < 1.0f) {
        return mlNormalizeAngle(current);
    }
    f32 sign = 1.0f;
    if ((direction == 1 && turn < 0.0f) || (direction == 2 && turn > 0.0f)) {
        sign = -1.0f;
    }
    const f32 step = turn * rate * CorruptedJiggies_FrameScale();
    return mlNormalizeAngle(current + step * 0.5f * sign);
}

void CorruptedJiggies_Lerp(f32 out[3], const f32 from[3], const f32 to[3], f32 t) {
    for (s32 i = 0; i < 3; i++) {
        out[i] = from[i] + (to[i] - from[i]) * t;
    }
}

f32 CorruptedJiggies_Distance(const f32 a[3], const f32 b[3]) {
    f32 from[3] = { a[0], a[1], a[2] };
    f32 to[3] = { b[0], b[1], b[2] };
    return ml_vec3f_distance(from, to);
}

f32 CorruptedJiggies_DistanceXZ(const f32 a[3], const f32 b[3]) {
    const f32 dx = b[0] - a[0];
    const f32 dz = b[2] - a[2];
    return sqrtf(dx * dx + dz * dz);
}

// The signed angle, in degrees, from facing `yaw` to the direction (dx, dz)
f32 CorruptedJiggies_AngleTo(f32 yaw, f32 dx, f32 dz) {
    const f32 forwardX = sinf(yaw * kDegToRad);
    const f32 forwardZ = cosf(yaw * kDegToRad);
    return atan2f(forwardZ * dx - forwardX * dz, forwardX * dx + forwardZ * dz) * kRadToDeg;
}

// Neither turns within 50
void CorruptedJiggies_FacePlayer(Actor* actor) {
    if (ml_vec3f_distance(actor->position, D_8037C5B0) < kFaceNear) {
        return;
    }
    const f32 turn =
        CorruptedJiggies_AngleTo(actor->yaw, D_8037C5B0[0] - actor->position[0], D_8037C5B0[2] - actor->position[2]);
    actor->yaw = mlNormalizeAngle(CorruptedJiggies_Approach(actor->yaw, actor->yaw + turn, 0.25f));
}

void CorruptedJiggies_PlayerFace(const f32 position[3]) {
    if (CorruptedJiggies_Distance(position, D_8037C5B0) < kFaceNear) {
        return;
    }
    f32 yaw =
        yawIdeal_deg + CorruptedJiggies_AngleTo(yawIdeal_deg, position[0] - D_8037C5B0[0], position[2] - D_8037C5B0[2]);
    // Flying, trotting or in state 0x74, he turns his back to it
    const s32 moving = func_8029BAF0();
    if (moving == kMovingFly || moving == kMovingTrot || bs_getState() == BS_74_UNKNOWN) {
        yaw += 180.0f;
    }
    pitch_setIdeal(0.0f);
    roll_setIdeal(0.0f);
    yawIdeal_deg = mlNormalizeAngle(yaw);
}

// `within` is in degrees
bool CorruptedJiggies_PlayerFacing(const f32 position[3], f32 within) {
    return fabsf(CorruptedJiggies_AngleTo(yaw_deg, position[0] - D_8037C5B0[0], position[2] - D_8037C5B0[2])) < within;
}

// sprite: ASSET_710 to ASSET_719
void CorruptedJiggies_Sparkle(const f32 position[3], s32 sprite) {
    if (commonParticle_new(COMMON_PARTICLE_10, 1) < 0) {
        return;
    }
    const u8 projectile = commonParticle_getCurrentProjectileIndex();
    projectile_setSprite(projectile, (enum asset_e)sprite);
    const u8 index = func_8033E93C();
    ParticleStruct0s* particle = commonParticle_getCurrentParticle();
    f32 at[3] = { position[0] + randf2(-30.0f, 30.0f), position[1] + randf2(0.0f, 30.0f) + 25.0f,
                  position[2] + randf2(-30.0f, 30.0f) };
    projectile_setPosition(projectile, at);
    func_80344D94(index, at);
    particle->unk4 = 1.0f;
    particle->unk0 = 0.0f;
}

void CorruptedJiggies_SparkleBurst(const f32 position[3], s32 sprite) {
    s16 at[3] = { (s16)(s32)position[0], (s16)(s32)position[1], (s16)(s32)position[2] };
    ParticleEmitter* emitter = __fxSparkle_create(at, 7.0f, (enum asset_e)sprite);
    particleEmitter_setParticleVelocityRange(emitter, -70.0f, 100.0f, -70.0f, 70.0f, 250.0f, 70.0f);
    particleEmitter_setStartingScaleRange(emitter, 0.3f, 0.4f);
    particleEmitter_setFinalScaleRange(emitter, 0.05f, 0.05f);
    particleEmitter_setParticleLifeTimeRange(emitter, 0.8f, 1.3f);
    particleEmitter_emitN(emitter, 5);
}

void CorruptedJiggies_StartRumble() {
    func_802BB3DC(1, 3.0f, 1.0f);
    core1_7090_initSfxSource(kRumbleSource, SFX_6A_FLAGPOLE_WOBBLE, 0x7FF8, 0.2f);
}

void CorruptedJiggies_StopRumble(bool slam) {
    func_802BB41C(1);
    core1_7090_freeSfxSource(kRumbleSource);
    if (slam) {
        gcsfx_play(SFX_7F_HEAVYDOOR_SLAM);
    }
}

// Variants 0-5 raise the smoke in bands, and any other keeps it at position's height
void CorruptedJiggies_Explosion(const f32 position[3], s32 variant) {
    const bool banded = variant >= 0 && variant < (s32)std::size(kExplosionBands);
    const ExplosionBox& box = banded ? kExplosionBands[variant] : kFlatExplosion;
    f32 from[3] = { position[0] - box.halfWidth, position[1] + box.yFrom, position[2] + box.zFrom };
    f32 to[3] = { position[0] + box.halfWidth, position[1] + box.yTo, position[2] + box.zTo };

    func_802BB3DC(0, 60.0f, 0.9f);
    ParticleEmitter* smoke = partEmitMgr_newEmitter(1);
    particleEmitter_setSprite(smoke, ASSET_4A0_SPRITE_EXPLOSION);
    particleEmitter_setFade(smoke, 0.1f, 0.2f);
    particleEmitter_setDrawMode(smoke, 8);
    particleEmitter_setStartingFrameRange(smoke, 0, 0);
    particleEmitter_setParticleFramerateRange(smoke, 4.0f, 4.0f);
    particleEmitter_setStartingScaleRange(smoke, 7.0f, 7.0f);
    particleEmitter_setFinalScaleRange(smoke, 11.0f, 13.0f);
    particleEmitter_setParticleLifeTimeRange(smoke, 1.0f, 2.0f);
    particleEmitter_setParticleVelocityRange(smoke, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    particleEmitter_emitInVolume(smoke, from, to, 1);
}

// The sound plays twice, 0.3 seconds apart
void CorruptedJiggies_ExplosionSfx() {
    gcsfx_play(SFX_1B_EXPLOSION_1);
    timedFunc_set_1(0.3f, CorruptedJiggies_PlaySfx, SFX_1B_EXPLOSION_1);
}

// Truncates position to whole units
void CorruptedJiggies_QueueExplosion(f32 delay, const f32 position[3], bool sfx, s32 variant) {
    timedFunc_set_5(delay, Scripts_ExplodeAt, (uintptr_t)(s32)position[0], (uintptr_t)(s32)position[1],
                    (uintptr_t)(s32)position[2], sfx, (uintptr_t)variant);
}

// Collision follows the vertices
void CorruptedJiggies_PressPlate(const CorruptedJiggiesPlate& plate, bool instant) {
    BKModelBin* bin = mapModel_getModelBin(0);
    if (bin == nullptr) {
        return;
    }
    std::vector<Vtx*>& vertices = Scripts_PlateVertices(plate, bin);
    if (vertices.empty() || vertices[0]->v.ob[1] <= plate.pressedY) {
        return;
    }
    const s16 y = instant ? plate.pressedY : (s16)CorruptedJiggies_Approach(vertices[0]->v.ob[1], plate.pressedY, 0.5f);
    for (Vtx* vertex : vertices) {
        vertex->v.ob[1] = y;
    }
}

// The slot whose point the sign spawned at, or -1
s32 CorruptedJiggies_FindSignSlot(Actor* self, const f32 (*points)[3], const s32* slotPoints, s32 slots) {
    for (s32 slot = 0; slot < slots; slot++) {
        f32 point[3] = { points[slotPoints[slot]][0], points[slotPoints[slot]][1], points[slotPoints[slot]][2] };
        if (ml_vec3f_distance(point, self->position) < kSignSlotRadius) {
            return slot;
        }
    }
    return -1;
}

// The record keeps the rotation the sign spawned with, but for the scripts' yaw
void CorruptedJiggies_ClaimSign(Actor* self, CorruptedJiggiesSignRecord& record, s32 slot) {
    record.active = true;
    record.rotation[0] = self->pitch;
    record.rotation[1] = self->yaw;
    record.rotation[2] = self->roll;
    CorruptedJiggies_Local<CorruptedJiggiesSignLocal>(self)->inited = true;
    CorruptedJiggies_Local<CorruptedJiggiesSignLocal>(self)->slot = (u8)slot;
}

void CorruptedJiggies_CopySign(Actor* self, const CorruptedJiggiesSignRecord& record) {
    f32 before[3];
    std::copy_n(self->position, 3, before);
    std::copy(std::begin(record.position), std::end(record.position), self->position);
    CorruptedJiggies_Local<CorruptedJiggiesSignLocal>(self)->jumped =
        ml_vec3f_distance(before, self->position) > kSignJumpDistance;
    self->pitch = record.rotation[0];
    self->yaw = record.rotation[1];
    self->roll = record.rotation[2];
    self->alpha_124_19 = (self->alpha_124_19 & 0xF) | ((record.alphaNibble & 0xF) << 4);
}

// A sign that jumped back a segment skips frame interpolation
Actor* CorruptedJiggies_DrawSign(ActorMarker* marker, Gfx** gfx, Mtx** mtx, Vtx** vtx) {
    const bool jumped = CorruptedJiggies_Local<CorruptedJiggiesSignLocal>(marker_getActor(marker))->jumped;
    if (jumped) {
        FrameInterpolation_CameraRelativePush();
    }
    Actor* actor = actor_draw(marker, gfx, mtx, vtx);
    if (jumped) {
        FrameInterpolation_CameraRelativePop();
    }
    return actor;
}

void CorruptedJiggies_EnableScripts() {
    // Map models are rebuilt on every load
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) { sPlateVertices.clear(); });
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) { sUpdatesSinceMapLoad = 0; });
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { sUpdatesSinceMapLoad++; });
}
