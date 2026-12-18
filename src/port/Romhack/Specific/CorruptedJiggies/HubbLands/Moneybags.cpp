#include <libultraship/bridge.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Patches/Patches.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/timedfunc.h"

extern ActorInfo D_8038DD20; // Concert Tooty
extern ActorInfo D_8038DCFC; // the cutscene note bag
extern ActorMarker* baCarry_marker;
extern f32 D_8037C5B0[3];
extern struct8s D_80369960[]; // the score counters; the first is the note counter

s32 func_8029BAF0(void); // the player's movement kind
void player_walkToPosition(f32 position[3], f32 duration, void (*callback)(ActorMarker*), ActorMarker* marker);
void __bscarriedobj_spawnMethod(enum actor_e actor_id);
void chLevelCollectible_update(Actor* self);
void balookat_set_position(f32 position[3]);
void bacarry_set_marker(ActorMarker* marker);
void propModelList_drawSprite(Gfx** gfx, Mtx** mtx, Vtx** vtx, f32 position[3], f32 scale, s32 sprite, Cube* cube,
                              s32 removeRed, s32 removeGreen, s32 removeBlue, s32 mirrored, s32 frame);
}

// Concert Tooty is Moneybags in this hack; he sells the lair's note doors
// The player pays by throwing him a bag of notes, and a paid door opens
namespace {

constexpr s32 kNoteSpriteProp = 0x164;
constexpr s32 kNoDoor = -1;
constexpr s32 kMovingTrot = 8;
constexpr s32 kPaidText = 0xA13;

struct Door {
    s32 map;
    s32 pitchText;
    s32 altText; // for a transformed player, 0 for none
    s32 camera;
    s32 metFlag;
    bool metIsFileFlag; // the hack's file flag, else a progress flag
    f32 talk[3];
    f32 talkRadius;
    f32 walk[3];
    f32 look[3]; // where Moneybags stands
    f32 walkRadius;
    s32 payCamera;
};

constexpr Door kDoors[] = {
    { 0x6F, 0xC12, 0, 8, 0x22, true, { -361, 0, -2410 }, 200, { -226, 10, -2463 }, { -424, 3, -2308 }, 100, 21 },
    { 0x6C, 0xA12, 0, 3, 0x23, true, { 554, 591, 3564 }, 200, { 550, 591, 3558 }, { 325, 595, 3481 }, 100, 6 },
    { 0x6D,
      0xA15,
      0,
      16,
      0x24,
      true,
      { -3575, -227, 2717 },
      200,
      { -3631, -227, 2752 },
      { -3469, -231, 2535 },
      160,
      17 },
    { 0x6A, 0xA17, 0, 4, 0x25, true, { 344, -386, -6036 }, 300, { 425, -392, -6170 }, { 489, -394, -5920 }, 100, 5 },
    { 0x69,
      0xA78,
      0,
      18,
      0x26,
      true,
      { -119, -348, -1924 },
      300,
      { -101, -346, -2124 },
      { -259, -348, -1859 },
      100,
      19 },
    { 0x6B,
      0xA81,
      0,
      3,
      0x2B,
      true,
      { -5273, -1253, -4598 },
      300,
      { -5393, -1252, -4739 },
      { -5179, -1257, -4429 },
      100,
      4 },
    { 0x79, 0xA73, 0xA70, 4, 0x2C, true, { 678, -12, -1946 }, 300, { 856, -9, -1880 }, { 505, -32, -2040 }, 100, 5 },
    { 0x71, 0xA7C, 0, 4, 0x4A, false, { -25, -298, -8320 }, 300, { -31, -296, -8347 }, { 369, -298, -8318 }, 100, 5 },
    { 0x76, 0xE89, 0, 1, 0x4E, false, { 1545, -321, 2077 }, 400, { 1820, -333, 1989 }, { 1597, -322, 2203 }, 100, 2 },
    { 0x6E, 0xADD, 0, 4, 0x4F, false, { 808, -58, 6400 }, 500, { 633, -48, 6328 }, { 956, -57, 6359 }, 100, 5 },
};
constexpr s32 kDoorCount = (s32)std::size(kDoors);

enum Talk {
    kTalkMet = 1,   // first time near: his pitch
    kTalkPitch = 2, // B: his pitch
    kTalkPaid = 3,  // B at a paid door
    kTalkAlt = 4,   // B at a paid door, transformed, where he has a line for that
};

constexpr f32 kMaxCounterSpeed = 15.0f;

struct Sale {
    s32 door = kNoDoor;
    bool active = false; // the counter holds the door's cost aside and the bag uses no carry item
    bool busy = false;   // talking or paying
    bool thrown = false;
    s32 paid = 0;         // notes paid so far this sale
    f32 paidShare = 0.0f; // of the bag
    f32 counter = 0.0f;   // the note counter's value
    f32 counterSpeed = kMaxCounterSpeed;
    f32 throwTarget[3] = {};
};

Sale sSale;
f32 sCounterY = 0.0f;
bool sCounterCovered = false;

constexpr s32 kBagSprites = 10;

struct BagPacing {
    s32 door = kNoDoor;
    f32 flight = 0.0f;   // the last sprite's flight
    f32 interval = 0.2f; // between sprites
};

struct Bag {
    ActorMarker* sprites[kBagSprites] = {};
    bool turn[kBagSprites] = {};
    f32 scale = 1.0f; // at hand-over
    f32 notesPerSprite = 1.0f;
    s32 lastJingle = 0;
    BagPacing pacing;
};

Bag sBag;

struct MoneybagsLocal {
    bool inited;
    s8 door;
};

enum BagState {
    kBagFlying = 1,
    kBagShaking = 2,
    kBagOpening = 3,
    kBagPaying = 4,
    kBagPaid = 5,
    kBagGone = 6,
};

struct BagLocal {
    s32 collectible; // chLevelCollectible_update writes here
    bool inited;
    s32 state;
    f32 notesLeft;
    f32 rest[3]; // where it landed
};

struct SpriteLocal {
    f32 timer;
    f32 riseSpeed; // its starting height until the flight begins
    f32 life;
    s32 notesLeft; // the bag's at launch
    f32 arc;
};

bool Moneybags_Met(const Door& door) {
    return door.metIsFileFlag ? CorruptedJiggies_GetFileFlag(door.metFlag)
                              : fileProgressFlag_get((enum file_progress_e)door.metFlag);
}

void Moneybags_SetMet(const Door& door) {
    if (door.metIsFileFlag) {
        CorruptedJiggies_SetFileFlag(door.metFlag, true);
    } else {
        fileProgressFlag_set((enum file_progress_e)door.metFlag, true);
    }
}

// The notes collected, less those spent on doors, plus what the Avalar chase paid back
s32 Moneybags_NotesLeft() {
    s32 spent = 0;
    for (s32 i = 0; i < kDoorCount; i++) {
        if (sSale.active && i == sSale.door) {
            continue;
        }
        if (fileProgressFlag_get((enum file_progress_e)(FILEPROG_3A_NOTE_DOOR_50_OPEN + i))) {
            spent += NoteDoorNumbers_GetCost(i);
        }
    }
    if (sSale.active) {
        spent += sSale.paid;
    }
    const s32 notes = itemscore_noteScores_getTotal() - std::max(spent, 0) + CorruptedJiggies_GetAvalarRefund();
    return std::max(notes, 0);
}

// ------------------------------------------------------------------ The sale

void Moneybags_Release() {
    func_8028F918(0);
    ncStaticCamera_exit();
    sSale.busy = false;
    sSale.active = false;
}

void Moneybags_WaitDialog() {
    if (gcdialog_hasCurrentTextId()) {
        timedFunc_set_0(0.2f, Moneybags_WaitDialog);
        return;
    }
    Moneybags_Release();
}

void Moneybags_HandBag(uintptr_t scaleBits) {
    __bscarriedobj_spawnMethod((enum actor_e)kNoteBag);
    if (baCarry_marker == NULL) {
        return;
    }
    Actor* bag = marker_getActor(baCarry_marker);
    const u32 bits = (u32)scaleBits;
    std::memcpy(&bag->scale, &bits, sizeof(bits));
    bag->state = 3;
}

void Moneybags_AutoThrow() {
    const s32 state = bs_getState();
    if (baCarry_marker == NULL || (state != BS_3A_CARRY_IDLE && state != BS_3B_CARRY_WALK)) {
        return;
    }
    set_throw_target_position(sSale.throwTarget);
    bs_checkInterrupt(BS_INTR_16_THROW_CARRIED_OBJ);
}

// The bag's scale is a double's upper half taken for a float: about 1.0 at cost 10 and 2.07 at 160
u32 Moneybags_BagScaleBits(s32 cost) {
    const f32 over = (f32)cost - 10.0f;
    const f32 scale = powf(10.0f, (over < 0.0f) ? 0.0f : over / 60.0f) * 0.008f;
    const f64 wide = scale;
    u64 bits;
    std::memcpy(&bits, &wide, sizeof(bits));
    return (u32)(bits >> 32);
}

void Moneybags_Throw() {
    if (gcdialog_hasCurrentTextId()) {
        timedFunc_set_0(0.2f, Moneybags_Throw);
        return;
    }
    CorruptedJiggies_SetMapFlag(kInputLockMapFlag, true);
    timedFunc_set_1(0.35f, Moneybags_HandBag, Moneybags_BagScaleBits(NoteDoorNumbers_GetCost(sSale.door)));
    timedFunc_set_0((func_8029BAF0() == kMovingTrot) ? 0.6f : 1.15f, Moneybags_AutoThrow);
    sSale.thrown = true;
}

// Releases the bag's player lock, and the note door's from its fade, which the hack leaves held
void Moneybags_End() {
    func_8028F918(0);
    func_8028F66C(BS_INTR_35);
    func_8028F918(0);
    CorruptedJiggies_SetMapFlag(kInputLockMapFlag, false);
    ncStaticCamera_exit();
    sSale.busy = false;
    sSale.active = false;
}

void Moneybags_Arrived(ActorMarker* marker) {
    const s32 talk = (s32)(uintptr_t)marker;
    if (talk < kTalkMet || talk > kTalkAlt || sSale.door == kNoDoor) {
        return;
    }
    const Door& door = kDoors[sSale.door];
    f32 look[3] = { door.look[0], door.look[1], door.look[2] };
    CorruptedJiggies_PlayerFace(look);
    bs_setState(func_8029BED4());
    if (talk == kTalkPaid || talk == kTalkAlt) {
        CorruptedJiggies_ShowDialog((talk == kTalkPaid) ? kPaidText : door.altText, 0xD, look);
        Moneybags_WaitDialog();
        return;
    }
    const bool afford = Moneybags_NotesLeft() >= NoteDoorNumbers_GetCost(sSale.door);
    CorruptedJiggies_ShowDialog(door.pitchText, (talk == kTalkMet) ? 0xF : 0xD, look);
    if (!afford) {
        Moneybags_WaitDialog();
        return;
    }
    for (s32 i = 0; i < 3; i++) {
        sSale.throwTarget[i] = door.walk[i] + (door.look[i] - door.walk[i]) * 0.5f;
    }
    Moneybags_Throw();
}

void Moneybags_StartTalk(s32 doorIndex, Talk talk) {
    const Door& door = kDoors[doorIndex];
    sSale.busy = true;
    sSale.door = doorIndex;
    sSale.paid = 0;
    // Pitches hold the counter aside from the start; a paid door just gets a line
    if (talk == kTalkMet || talk == kTalkPitch) {
        ncStaticCamera_setToNode(door.camera);
        sSale.active = true;
    }
    f32 walk[3] = { door.walk[0], door.walk[1], door.walk[2] };
    player_walkToPosition(walk, ml_vec3f_distance(D_8037C5B0, walk) / 175.0f, Moneybags_Arrived,
                          (ActorMarker*)(uintptr_t)talk);
}

void Moneybags_Update(Actor* self) {
    const s32 map = gsworld_getMap();
    if (map == MAP_3C_RBB_KITCHEN) {
        CorruptedJiggies_UpdateAvalarMoneybags(self);
        return;
    }
    auto* local = CorruptedJiggies_Local<MoneybagsLocal>(self);
    if (!local->inited) {
        local->inited = true;
        local->door = kNoDoor;
        for (s32 i = 0; i < kDoorCount; i++) {
            if (kDoors[i].map == map) {
                local->door = (s8)i;
                subaddie_set_state(self, 1);
                actor_loopAnimation(self);
                break;
            }
        }
    }
    CorruptedJiggies_SetSolid(self, true);
    if (local->door == kNoDoor) {
        return;
    }
    const s32 doorIndex = local->door;
    const Door& door = kDoors[doorIndex];
    CorruptedJiggies_FacePlayer(self);
    const f32 distance = ml_vec3f_distance(self->position, D_8037C5B0);
    CorruptedJiggies_EaseNoteCounter(2000.0f < distance,
                                     sSale.active && (sSale.paidShare <= 0.02f || 0.96f <= sSale.paidShare));
    if (distance < 500.0f) {
        code_73640_printItemCount(ITEM_C_NOTE);
    }
    if (!CorruptedJiggies_InPlay() || gcdialog_hasCurrentTextId() || sSale.busy) {
        return;
    }
    const bool paid = fileProgressFlag_get((enum file_progress_e)(FILEPROG_3A_NOTE_DOOR_50_OPEN + doorIndex));
    if (!paid && !Moneybags_Met(door) && CorruptedJiggies_Distance(door.talk, D_8037C5B0) < door.talkRadius) {
        Moneybags_SetMet(door);
        Moneybags_StartTalk(doorIndex, kTalkMet);
        return;
    }
    if (!CorruptedJiggies_PlayerAsks() || !(CorruptedJiggies_Distance(door.walk, D_8037C5B0) < door.walkRadius)) {
        return;
    }
    if (!paid) {
        Moneybags_StartTalk(doorIndex, kTalkPitch);
    } else if (door.altText != 0 && bsStoredState_getTransformation() != TRANSFORM_1_BANJO) {
        Moneybags_StartTalk(doorIndex, kTalkAlt);
    } else {
        Moneybags_StartTalk(doorIndex, kTalkPaid);
    }
}

// ------------------------------------------------------------------- The bag

void Moneybags_Rotate(f32 v[3], f32 degrees) {
    const f32 radians = degrees * 0.017453292519943295f;
    const f32 x = v[0];
    const f32 z = v[2];
    v[0] = x * cosf(radians) + z * sinf(radians);
    v[2] = z * cosf(radians) - x * sinf(radians);
}

void Bag_Fly(Actor* self, BagLocal* local) {
    self->lifetime_value = 0.0f;
    if (CorruptedJiggies_Distance(sSale.throwTarget, self->position) < 40.0f) {
        f32 velocity[3] = { 120.0f, 30.0f, 0.0f };
        f32 offset[3] = { 5.0f, 0.0f, 0.0f };
        for (s32 i = 0; i < 8; i++) {
            const f32 degrees = i * 45.0f;
            Moneybags_Rotate(velocity, degrees);
            Moneybags_Rotate(offset, degrees);
            f32 at[3] = { sSale.throwTarget[0] + offset[0], sSale.throwTarget[1] + offset[1],
                          sSale.throwTarget[2] + offset[2] };
            func_80352CF4(at, velocity, 12.0f, 80.0f);
        }
    }
    if (self->state != 2) {
        return;
    }
    std::memcpy(local->rest, self->position, sizeof(local->rest));
    local->state = kBagShaking;
    func_8028F918(1);
    f32 look[3] = { kDoors[sSale.door].look[0], kDoors[sSale.door].look[1], kDoors[sSale.door].look[2] };
    balookat_set_position(look);
    bs_setState(func_8029BED4());
    self->actor_info->shadow_scale = 0.0f;
}

void Bag_Shake(Actor* self, BagLocal* local, f32 dt) {
    self->lifetime_value += dt;
    const f32 amount = self->lifetime_value * 4.0f;
    sSale.paidShare = 0.0f;
    self->position[0] = amount * randf() - amount * 0.5f + local->rest[0];
    self->position[2] = amount * randf() - amount * 0.5f + local->rest[2];
    if (1.0f < self->lifetime_value) {
        std::memcpy(self->position, local->rest, sizeof(local->rest));
        local->state = kBagOpening;
        self->lifetime_value = 0.0f;
    }
}

void Bag_Open(Actor* self, BagLocal* local) {
    timed_playSfx(0.0f, SFX_103_FLOTSAM_DEATH, 1.0f, 16000);
    for (s32 i = 0; i < kBagSprites; i++) {
        Actor* sprite = spawnQueue_actor_s32(kNoteSprite, i, (uintptr_t)(s32)-6000, i);
        sBag.sprites[i] = NULL;
        if (sprite != NULL && sprite->marker != NULL) {
            CorruptedJiggies_Local<SpriteLocal>(sprite)->timer = 0.0f;
            sprite->alpha_124_19 = 0;
            sprite->state = kSpriteNew;
            sBag.sprites[i] = sprite->marker;
        }
        sBag.turn[i] = false;
    }
    local->state = kBagPaying;
    self->lifetime_value = 0.0f;
}

void Bag_LaunchSprite(Actor* self, BagLocal* local, Actor* sprite, s32 slot, f32 puffHeight) {
    auto* spriteLocal = CorruptedJiggies_Local<SpriteLocal>(sprite);
    spriteLocal->life = 0.0f;
    const f32 step = (f32)(u32)sBag.notesPerSprite;
    if (step <= local->notesLeft) {
        local->notesLeft -= step;
    }
    if (local->notesLeft < step) {
        local->notesLeft = 0.0f;
        spriteLocal->notesLeft = 0;
    } else {
        spriteLocal->notesLeft = (s32)local->notesLeft;
    }
    std::memcpy(sprite->position, self->position, sizeof(sprite->position));
    sprite->position[1] += puffHeight;
    spriteLocal->riseSpeed = sprite->position[1];
    sprite->alpha_124_19 = 0xFF;
    spriteLocal->arc = (randf() * 2.0f - 1.0f) * 0.42f;
    gcsfx_playAtSampleRate(SFX_3E9_UNKNOWN, 2000);
    spriteLocal->timer = 0.0f;
    sBag.turn[slot] = false;
    sBag.turn[(slot + 1) % kBagSprites] = true;
    sprite->state = kSpriteFlying;
}

// Arcs from the bag to Moneybags in 0.7 seconds
void Bag_FlySprite(Actor* self, Actor* sprite, f32 dt) {
    auto* spriteLocal = CorruptedJiggies_Local<SpriteLocal>(sprite);
    const Door& door = kDoors[sSale.door];
    const f32 to[3] = { door.look[0], door.look[1] + 40.0f, door.look[2] };
    const f32 progress = std::min(spriteLocal->timer / 0.7f, 1.0f);
    const f32 y = sprite->position[1];
    sprite->position[0] = self->position[0] + (to[0] - self->position[0]) * progress;
    sprite->position[2] = self->position[2] + (to[2] - self->position[2]) * progress;
    const f32 gravity = spriteLocal->arc - 2.0f;
    if (spriteLocal->timer == 0.0f) {
        spriteLocal->riseSpeed = ((to[1] - spriteLocal->riseSpeed) - gravity * 0.5f * 21.0f * 21.0f) / 21.0f;
    } else {
        spriteLocal->riseSpeed += gravity;
    }
    sprite->position[1] = y + CorruptedJiggies_FrameScale() * spriteLocal->riseSpeed;
    sprite->scale = CorruptedJiggies_ApproachWithin(sprite->scale, 0.25f, 0.4f, 0.001f);
    spriteLocal->timer += dt;
    if (CorruptedJiggies_DistanceXZ(sprite->position, to) < 35.0f) {
        sprite->state = kSpriteArrived;
        spriteLocal->timer = 0.0f;
    }
}

void Bag_SpriteArrived(Actor* sprite, s32 cost) {
    auto* spriteLocal = CorruptedJiggies_Local<SpriteLocal>(sprite);
    sprite->alpha_124_19 = 0;
    const s32 now = globalTimer_getTime();
    if ((u32)(sBag.lastJingle + 2) < (u32)now) {
        CorruptedJiggies_Sparkle(sprite->position, ASSET_713_SPRITE_SPARKLE_YELLOW);
        coMusicPlayer_playMusic(COMUSIC_9_NOTE_COLLECTED, -1);
        CorruptedJiggies_LowerMusic();
        sBag.lastJingle = now;
    }
    sSale.paid = cost - spriteLocal->notesLeft;
    sBag.pacing.flight = spriteLocal->life;
    sprite->state = kSpriteWaiting;
    spriteLocal->timer = 0.0f;
}

void Bag_Pay(Actor* self, BagLocal* local, s32 cost, f32 dt) {
    const f32 puffHeight = self->scale * 90.0f;
    sSale.paidShare = 1.0f - local->notesLeft / (f32)cost;
    if (self->lifetime_value == 0.0f) {
        sBag.notesPerSprite = (sSale.paidShare < 0.48f) ? 1.04f : 1.0f;
    } else {
        sBag.notesPerSprite = std::max(sBag.notesPerSprite + ((sSale.paidShare < 0.48f) ? 0.04f : -0.04f), 1.0f);
    }
    s32 empty = 0;
    for (s32 i = 0; i < kBagSprites; i++) {
        Actor* sprite = (sBag.sprites[i] != NULL) ? marker_getActor(sBag.sprites[i]) : NULL;
        if (sprite == NULL) {
            empty++;
            continue;
        }
        BagPacing& pacing = sBag.pacing;
        if (pacing.door != sSale.door) {
            pacing = { sSale.door, 0.0f, 0.2f };
        } else if (0.0f < pacing.flight) {
            pacing.interval = std::max(pacing.flight * 2.0f / 10.0f, dt);
        }
        auto* spriteLocal = CorruptedJiggies_Local<SpriteLocal>(sprite);
        spriteLocal->life += dt;
        switch (sprite->state) {
            case kSpriteNew:
                sprite->state = kSpriteWaiting;
                sprite->alpha_124_19 = 0;
                spriteLocal->timer = 0.0f;
                break;
            case kSpriteWaiting:
                sprite->scale = 0.0f;
                if (local->notesLeft <= 0.0f) {
                    sprite->state = kSpriteDone;
                } else if ((local->notesLeft == (f32)cost && i == 0) ||
                           (sBag.turn[i] && pacing.interval < spriteLocal->timer)) {
                    Bag_LaunchSprite(self, local, sprite, i, puffHeight);
                } else if (sBag.turn[i]) {
                    spriteLocal->timer += dt;
                }
                break;
            case kSpriteFlying:
                Bag_FlySprite(self, sprite, dt);
                break;
            case kSpriteArrived:
                Bag_SpriteArrived(sprite, cost);
                break;
            case kSpriteDone:
                sprite->alpha_124_19 = 0;
                marker_despawn(sBag.sprites[i]);
                sBag.sprites[i] = NULL;
                break;
            default:
                break;
        }
    }
    if (empty >= kBagSprites) {
        local->state = kBagPaid;
        sSale.paid = cost;
    }

    const f32 share = std::clamp(local->notesLeft / (f32)cost, 0.0f, 1.0f);
    const f32 target = (share * 0.6f + 0.2f) * sBag.scale + 0.15f;
    const bool shrinking = 0.001f < self->scale && self->scale != target;
    f32 scale = 0.0f;
    if (self->alpha_124_19 >= 0x10) {
        scale = (local->notesLeft < 1.0f) ? CorruptedJiggies_ApproachWithin(self->scale, 0.0f, 0.75f, 0.01f)
                                          : CorruptedJiggies_ApproachWithin(self->scale, target, 0.1f, 0.01f);
    }
    self->scale = scale;
    if (globalTimer_getTime() % 5 == 0 && shrinking) {
        f32 at[3] = { self->position[0], self->position[1] + puffHeight, self->position[2] };
        f32 velocity[3] = { 0.0f, 100.0f, 0.0f };
        func_80352CF4(at, velocity, 12.0f, self->scale * 220.0f);
    }
    self->lifetime_value += dt;
}

void Bag_Paid(BagLocal* local) {
    const s32 door = sSale.door;
    timed_setStaticCameraToNode(1.0f, kDoors[door].payCamera);
    timedFunc_set_1(
        1.4f, [](uintptr_t flag) { fileProgressFlag_set((enum file_progress_e)flag, true); },
        FILEPROG_3A_NOTE_DOOR_50_OPEN + door);
    timedFunc_set_0(1.4f, [] { CorruptedJiggies_SetMapFlag(kNoteDoorSaleFlag, true); });
    timedFunc_set_0(3.4f, Moneybags_End);
    local->state = kBagGone;
}

void Bag_Update(Actor* self) {
    auto* local = CorruptedJiggies_Local<BagLocal>(self);
    const s32 cost = std::max(NoteDoorNumbers_GetCost(std::max(sSale.door, 0)), 1);
    if (!local->inited) {
        local->inited = true;
        local->state = kBagFlying;
        local->notesLeft = (f32)cost;
        sBag.scale = self->scale;
        self->actor_info->shadow_scale = 0.3f;
    }
    chLevelCollectible_update(self);
    const f32 dt = time_getDelta();
    switch (local->state) {
        case kBagShaking:
            Bag_Shake(self, local, dt);
            break;
        case kBagOpening:
            Bag_Open(self, local);
            break;
        case kBagPaying:
            Bag_Pay(self, local, cost, dt);
            break;
        case kBagPaid:
            Bag_Paid(local);
            break;
        case kBagGone:
            marker_despawn(self->marker);
            break;
        default:
            Bag_Fly(self, local);
            break;
    }
    if (local->notesLeft == 0.0f) {
        const s32 alpha = (s32)((f32)self->alpha_124_19 - CorruptedJiggies_FrameScale() * 30.0f);
        self->alpha_124_19 = std::clamp(alpha, 0, 0xFF);
    }
}

// -------------------------------------------------------------- Note sprites

void NoteSprite_Update(Actor* self) {
    CorruptedJiggies_SetSolid(self, false);
}

Actor* NoteSprite_Draw(ActorMarker* marker, Gfx** gfx, Mtx** mtx, Vtx** vtx) {
    Actor* self = marker_getActor(marker);
    if (self->alpha_124_19 == 0) {
        return self;
    }
    BKSpriteDisplayData* display = propModelList_getSpriteDisplayList(kNoteSpriteProp);
    if (display == NULL || display->sprite == NULL || display->sprite->frameCnt <= 0) {
        return self;
    }
    const s32 frame = (s32)((u32)globalTimer_getTime() % (u32)display->sprite->frameCnt);
    propModelList_drawSprite(gfx, mtx, NULL, self->position, self->scale, kNoteSpriteProp, NULL, 0, 0, 0, true, frame);
    return self;
}

// -------------------------------------------------------------- Note counter

void Moneybags_Tick() {
    const bool paused = getGameMode() == GAME_MODE_4_PAUSED;
    if (paused || gsworld_getMap() == MAP_70_GL_CC_LOBBY) {
        const f32 notes = (f32)Moneybags_NotesLeft();
        if (notes != sSale.counter) {
            sSale.counter = notes;
            sSale.counterSpeed = kMaxCounterSpeed;
        }
    }
    // The counter drops out of a dialog box's way
    if (paused) {
        sCounterY = -8.0f;
    } else {
        sCounterY = CorruptedJiggies_Approach(sCounterY, sCounterCovered ? 36.0f : -8.0f, 0.5f);
    }
    D_80369960[0].unk3C = sCounterY;
    if (sSale.thrown && baCarry_marker != NULL) {
        bacarry_set_marker(baCarry_marker);
    }
}

// ---------------------------------------------------------------- Note doors

// A door opens from any distance once its open flag is set while a sale is on
// It shows no note count or dialog, and leaves the player held when it's gone
void Moneybags_EnableNoteDoors() {
    REGISTER_VB_SHOULD(VB_NOTEDOOR_CLOSED, EVENT_PRIORITY_HIGH,
                       { *should = player_isAbilityUnlocked(ABILITY_13_1ST_NOTEDOOR); });
    REGISTER_VB_SHOULD(VB_NOTEDOOR_ENOUGH_NOTES, EVENT_PRIORITY_HIGH, {
        Actor* door = va_arg(args, Actor*);
        *should = CorruptedJiggies_GetMapFlag(kNoteDoorSaleFlag) &&
                  fileProgressFlag_get((enum file_progress_e)(door->actorTypeSpecificField + FILEPROG_39_CCW_OPEN));
    });
    REGISTER_VB_SHOULD(VB_NOTEDOOR_IN_RANGE, EVENT_PRIORITY_NORMAL, { *should = true; });
    REGISTER_VB_SHOULD(VB_NOTEDOOR_SHOW_NOTE_COUNT, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_VB_SHOULD(VB_NOTEDOOR_NOT_ENOUGH_NOTES_DIALOG, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_VB_SHOULD(VB_NOTEDOOR_VOLATILE_DESPAWN, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_VB_SHOULD(VB_PLAY_PUZZLE_CUTSCENE, EVENT_PRIORITY_NORMAL, {
        Actor* actor = va_arg(args, Actor*);
        if (actor != NULL && actor->modelCacheIndex == ACTOR_203_NOTE_DOOR) {
            *should = false;
        }
    });
}

} // namespace

// The counter shows the notes left to spend in the lair, Avalar and the boss levels. `far` jumps to them.
void CorruptedJiggies_EaseNoteCounter(bool far, bool accelerate) {
    const f32 target = (f32)Moneybags_NotesLeft();
    if (target == sSale.counter) {
        return;
    }
    if (far) {
        sSale.counter = target;
        sSale.counterSpeed = kMaxCounterSpeed;
        return;
    }
    const f32 slowest = sSale.active ? 2.5f : 2.0f;
    const f32 speed = std::clamp(sSale.counterSpeed + (accelerate ? 0.25f : -0.25f), slowest, kMaxCounterSpeed);
    sSale.counterSpeed = speed;
    const f32 difference = target - sSale.counter;
    f32 next = sSale.counter + speed * difference * time_getDelta();
    if ((difference < 0.0f) ? (next <= target + 0.5f) : (target - 0.5f <= next)) {
        next = target;
    }
    sSale.counter = next;
}

s32 CorruptedJiggies_GetNoteCounter() {
    return (s32)sSale.counter;
}

void CorruptedJiggies_SetNoteCounterCovered(bool covered) {
    sCounterCovered = covered;
}

void CorruptedJiggies_EnableMoneybags() {
    NoteDoorNumbers_EnableComposer();
    Moneybags_EnableNoteDoors();

    static ActorAnimationInfo sMoneybagsAnims[16] = {
        { 0, 0.0f },
        { (u32)CorruptedJiggies_Asset(0x1622), 3.5f },
    };
    for (s32 i = 2; i < (s32)std::size(sMoneybagsAnims); i++) {
        sMoneybagsAnims[i] = { (u32)CorruptedJiggies_Asset(0x1623), 0.5f };
    }
    D_8038DD20.animations = sMoneybagsAnims;
    D_8038DD20.startAnimation = 1;
    D_8038DD20.shadow_scale = 1.0f;
    D_8038DD20.update_func = Moneybags_Update;

    D_8038DCFC.shadow_scale = 1.0f;
    D_8038DCFC.update_func = Bag_Update;

    CorruptedJiggies_AddActor({ .actorId = kNoteSprite,
                                .model = ASSET_0_NONE,
                                .flags = 0,
                                .update = NoteSprite_Update,
                                .draw = NoteSprite_Draw });

    REGISTER_VB_SHOULD(VB_CARRIED_OBJECT_ITEM_DEC, EVENT_PRIORITY_NORMAL, {
        if (sSale.active) {
            *should = false;
        }
    });

    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { Moneybags_Tick(); });
    // The sprites go with the map
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL,
                      [](IEvent*) { std::fill(std::begin(sBag.sprites), std::end(sBag.sprites), nullptr); });
}
