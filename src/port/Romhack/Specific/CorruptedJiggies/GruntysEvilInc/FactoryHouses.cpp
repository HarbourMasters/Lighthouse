#include <libultraship/bridge.h>
#include <algorithm>
#include <cmath>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core1/core1.h"
#include "core2/timedfunc.h"

extern ActorInfo D_80392B20; // FP house
extern ActorInfo D_80392B44; // FP house chimney

void func_80353064(f32 position[3], f32 scale);
}

// FP's houses and chimneys stand on maps 0x1B and 0x1D in this hack
// A beak-bust switch blows one house up, and the chimneys swing open for a transformed Banjo
namespace {

// -------------------------------------------------------------- Switch house

constexpr s32 kSwitchMap = MAP_1B_MMM_MAD_MONSTER_MANSION;
constexpr f32 kSwitchHouse[3] = { 4016.0f, -1.0f, -3852.0f };
constexpr CorruptedJiggiesPlate kHousePlate = { { 379.0f, 2837.0f, -3689.0f }, 2838, 2789 };
constexpr f32 kHousePlateRadius = 120.0f;
constexpr s32 kHouseGoneFlag = 2;      // file flag
constexpr s32 kHouseSwitchFlag = 0x18; // map flag
constexpr s32 kHouseCamera = 0x10;
constexpr s32 kHouseDialog = 0xB44;

struct HouseLocal {
    u8 pad0[6];
    u8 slot; // 1 for the switch's house
    u8 pad7;
    bool inited;
};

// The plate keeps sinking once pressed, on any visit until the house is gone
bool sHousePressed = false;

void Factory_HouseGone() {
    CorruptedJiggies_ShowDialog(kHouseDialog, 0xE);
    timed_exitStaticCamera(1.0f);
    timedFunc_set_0(1.0f, [] { CorruptedJiggies_LockPlayer(false); });
}

void Factory_BlowUpHouse(uintptr_t x, uintptr_t y, uintptr_t z) {
    const f32 position[3] = { (f32)(s32)x, (f32)(s32)y, (f32)(s32)z };
    CorruptedJiggies_ExplosionSfx();
    CorruptedJiggies_Explosion(position, 0);
    CorruptedJiggies_Explosion(position, 1);
    CorruptedJiggies_Explosion(position, 2);
    CorruptedJiggies_QueueExplosion(0.2f, position, false, 1);
    CorruptedJiggies_QueueExplosion(0.4f, position, false, 0);
    CorruptedJiggies_QueueExplosion(0.7f, position, false, 2);
    CorruptedJiggies_QueueExplosion(1.2f, position, false, 1);
    CorruptedJiggies_SetFileFlag(kHouseGoneFlag, true);
    timedFunc_set_0(2.0f, Factory_HouseGone);
}

// Vanilla's update doesn't run
void Factory_HouseUpdate(Actor* self) {
    CorruptedJiggies_SetSolid(self, true);
    if (gsworld_getMap() != kSwitchMap) {
        return;
    }
    self->alpha_124_19 = 0xFF;
    auto* local = (HouseLocal*)&self->local;
    if (!local->inited) {
        local->inited = true;
        f32 house[3] = { kSwitchHouse[0], kSwitchHouse[1], kSwitchHouse[2] };
        local->slot = ml_vec3f_distance(self->position, house) < 50.0f;
    }
    if (local->slot != 1) {
        return;
    }
    if (CorruptedJiggies_GetFileFlag(kHouseGoneFlag)) {
        marker_despawn(self->marker);
        CorruptedJiggies_PressPlate(kHousePlate, true);
        return;
    }
    if (sHousePressed) {
        CorruptedJiggies_PressPlate(kHousePlate, false);
    }
    if (!CorruptedJiggies_BeakBustLanding()) {
        return;
    }
    f32 player[3];
    f32 plate[3] = { kHousePlate.center[0], kHousePlate.center[1], kHousePlate.center[2] };
    player_getPosition(player);
    if (!(ml_vec3f_distance(plate, player) < kHousePlateRadius) || CorruptedJiggies_GetMapFlag(kHouseSwitchFlag)) {
        return;
    }
    CorruptedJiggies_SetMapFlag(kHouseSwitchFlag, true);
    gcsfx_play(SFX_90_SWITCH_PRESS);
    sHousePressed = true;
    timedFunc_set_0(0.0f, [] { CorruptedJiggies_LockPlayer(true); });
    timed_setStaticCameraToNode(0.75f, kHouseCamera);
    timedFunc_set_3(2.0f, Factory_BlowUpHouse, (uintptr_t)(s32)self->position[0], (uintptr_t)(s32)self->position[1],
                    (uintptr_t)(s32)self->position[2]);
}

// ------------------------------------------------------------- Chimney doors

constexpr s32 kChimneyMap = MAP_1D_MMM_CELLAR;
constexpr f32 kChimneyOpenYaw = -90.0f;
constexpr f32 kChimneyReachY = 800.0f;
constexpr u32 kChimneyCreak = 0x599B5825; // packed sfx 0x25 at 0.7 volume

// Where each door watches for the player, from its spawn
struct ChimneyTrigger {
    f32 offsetX;
    f32 offsetZ;
    f32 radius;
};

constexpr ChimneyTrigger kChimneyTriggers[] = {
    { 0.0f, -200.0f, 500.0f },    // map 0x1B, east
    { -181.0f, 26.0f, 700.0f },   // map 0x1B, west
    { -183.0f, -173.0f, 600.0f }, // map 0x1D
};

// Kept for the whole session
struct ChimneyDoor {
    bool saved;
    f32 home[3];
    f32 rotation[3]; // pitch, yaw, roll
    bool inRange;
    bool open;
    f32 swing; // 0 shut to 1 open
};

ChimneyDoor sDoors[std::size(kChimneyTriggers)];
bool sDoorsRumbling = false;
void (*sChimneyUpdate)(Actor*) = nullptr;

s32 Factory_ChimneySlot(Actor* actor) {
    if (gsworld_getMap() == kChimneyMap) {
        return 2;
    }
    return (actor->position[0] > 6000.0f) ? 0 : 1;
}

void Factory_StartDoorRumble() {
    if (!sDoorsRumbling) {
        sDoorsRumbling = true;
        core1_7090_initSfxSource(0, SFX_6A_FLAGPOLE_WOBBLE, 0x7FF8, 0.2f);
        func_8030E624(kChimneyCreak);
    }
}

void Factory_ShakeDoor(Actor* actor, const ChimneyDoor& door) {
    actor->position[0] = door.home[0] + randf() * 5.0f - 2.5f;
    actor->position[2] = door.home[2] + randf() * 5.0f - 2.5f;
}

// A door that swung shut puffs at its foot
void Factory_DoorShut(s32 slot, const ChimneyDoor& door) {
    if (!sDoorsRumbling) {
        return;
    }
    sDoorsRumbling = false;
    core1_7090_freeSfxSource(0);
    f32 puff[3] = { door.home[0], door.home[1], door.home[2] };
    puff[(slot == 0) ? 2 : 0] -= 199.0f;
    func_80353064(puff, 20.0f);
    gcsfx_play(SFX_82_METAL_BREAK);
}

void Factory_DoorOpened() {
    if (sDoorsRumbling) {
        sDoorsRumbling = false;
        core1_7090_freeSfxSource(0);
        gcsfx_play(SFX_20_METAL_CLANK_1);
    }
}

void Factory_SwingDoor(Actor* self, s32 slot, ChimneyDoor& door) {
    if (!door.open) {
        if (!(door.swing > 0.0f)) {
            return;
        }
        door.swing -= time_getDelta();
        if (door.swing <= 0.0f) {
            CorruptedJiggies_SetSolid(self, true);
            door.swing = 0.0f;
            Factory_DoorShut(slot, door);
        } else {
            CorruptedJiggies_SetSolid(self, false);
            Factory_StartDoorRumble();
            Factory_ShakeDoor(self, door);
        }
    } else {
        if (!(door.swing < 1.0f)) {
            return;
        }
        door.swing += time_getDelta();
        if (door.swing >= 1.0f) {
            CorruptedJiggies_SetSolid(self, true);
            door.swing = 1.0f;
            Factory_DoorOpened();
        } else {
            CorruptedJiggies_SetSolid(self, false);
            Factory_StartDoorRumble();
            Factory_ShakeDoor(self, door);
        }
    }
    self->yaw = CorruptedJiggies_WrapAngle(door.rotation[1] + door.swing * kChimneyOpenYaw);
}

// A transformed player stepping up opens the door until they leave
void Factory_WatchDoor(Actor* self, s32 slot, ChimneyDoor& door) {
    const ChimneyTrigger& trigger = kChimneyTriggers[slot];
    f32 point[3] = { self->position[0] + trigger.offsetX, self->position[1], self->position[2] + trigger.offsetZ };
    f32 player[3];
    player_getPosition(player);
    if (ml_vec3f_horizontal_distance_zero_likely(point, player) > trigger.radius ||
        fabsf(player[1] - point[1]) > kChimneyReachY) {
        door.inRange = false;
        door.open = false;
    } else if (!door.inRange) {
        door.open = player_getTransformation() >= TRANSFORM_2_TERMITE;
        door.inRange = true;
    }
}

void Factory_ChimneyUpdate(Actor* self) {
    const s32 slot = Factory_ChimneySlot(self);
    ChimneyDoor& door = sDoors[slot];
    if (!door.saved) {
        door.saved = true;
        std::copy(std::begin(self->position), std::end(self->position), door.home);
        door.rotation[0] = self->pitch;
        door.rotation[1] = self->yaw;
        door.rotation[2] = self->roll;
    }
    if (sChimneyUpdate != nullptr) {
        sChimneyUpdate(self);
    }
    CorruptedJiggies_SetSolid(self, true);
    Factory_SwingDoor(self, slot, door);
    Factory_WatchDoor(self, slot, door);
}

} // namespace

void CorruptedJiggies_EnableFactoryHouses() {
    D_80392B20.update_func = Factory_HouseUpdate;
    sChimneyUpdate = D_80392B44.update_func;
    D_80392B44.update_func = Factory_ChimneyUpdate;
}
