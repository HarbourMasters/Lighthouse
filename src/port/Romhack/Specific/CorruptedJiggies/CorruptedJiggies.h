#pragma once

extern "C" {
#include "enums.h"
#include "prop.h"
}

#include "save.h"

// The hack's assets start at id 0x1600, and Torch emits them from ROMHACK_ASSETS_BEGIN
constexpr enum asset_e CorruptedJiggies_Asset(s32 hackId) {
    return (enum asset_e)(ROMHACK_ASSETS_BEGIN + hackId - 0x1600);
}

constexpr s32 kAvalarLevel = 0xE;
constexpr s32 kAvalarMap = MAP_3C_RBB_KITCHEN;
constexpr s32 kFileSelectRoom = MAP_3F_RBB_CAPTAINS_CABIN;
constexpr s32 kTitleRoom = 0x68;

// transition.c's state
struct CorruptedJiggiesTransition {
    s32 unk0;
    void* info;
    u8 state;
    void* model;
    f32 rotation;
    f32 timer;
    AnimCtrl* anctrl;
    s32 substate;
};
extern "C" CorruptedJiggiesTransition s_current_transition;

// ------------------------------------------------------------- Custom actors

// The hack's actors, ids from 0x700
struct CorruptedJiggiesActor {
    s16 actorId;
    enum asset_e model; // ASSET_0_NONE for none
    u32 flags;          // spawnableActorList_add's flags
    void (*update)(Actor*);
    Actor* (*draw)(ActorMarker*, Gfx**, Mtx**, Vtx**);
    ActorAnimationInfo* animations;
};

ActorInfo* CorruptedJiggies_AddActor(const CorruptedJiggiesActor& actor);
ActorInfo* CorruptedJiggies_GetActor(s32 actorId);

template <typename T> T* CorruptedJiggies_Local(Actor* actor) {
    return (T*)&actor->local;
}

// --------------------------------------------------------------------- Flags

// File flags save with the file, 74 each. gameNumber -1 uses file 0's
// Map flags clear on a map change, level flags on a level load and play flags on leaving map 0x3F
// Session flags last until the game closes
bool CorruptedJiggies_GetFileFlag(s32 flag);
void CorruptedJiggies_SetFileFlag(s32 flag, bool set);
bool CorruptedJiggies_GetMapFlag(s32 flag);
void CorruptedJiggies_SetMapFlag(s32 flag, bool set);
bool CorruptedJiggies_GetLevelFlag(s32 flag);
void CorruptedJiggies_SetLevelFlag(s32 flag, bool set);
bool CorruptedJiggies_GetPlayFlag(s32 flag);
void CorruptedJiggies_SetPlayFlag(s32 flag, bool set);
bool CorruptedJiggies_GetSessionFlag(s32 flag);
void CorruptedJiggies_SetSessionFlag(s32 flag, bool set);

// File flags: the player has been to these maps
constexpr s32 kEggRoomFlag = 0x19;
constexpr s32 kAvalarFlag = 0x1B;

// The pad reads nothing while either is set
constexpr s32 kInputLockSessionFlag = 7;
constexpr s32 kInputLockMapFlag = 0x16;

constexpr s32 kPictureElevenFlag = 4;   // file flag
constexpr s32 kKeyFlag = 0x18;          // file flag
constexpr s32 kNoteDoorSaleFlag = 0x15; // map flag: paid doors open
constexpr s32 kOrbChallengeOn = 4;      // level flag
constexpr s32 kAwayFlag = 4;            // session flag: a scene has taken the player away
constexpr s32 kRevealWanted = 0xA;      // play flag
constexpr s32 kRevealPlayed = 0xB;      // play flag

constexpr s32 kReturnExit = 0x1E;
constexpr s32 kSlotCount = 4;
constexpr s32 kFileFlagCount = 0x4A;
constexpr s32 kGlobalFlagsSize = 0x1C; // three games' file flags

// A save file's data, in its save slot's romhack block
struct CorruptedJiggiesFileData {
    u8 flags[10]; // the file flags, low bit first
    u16 time;     // level 0xE's time score
};

CorruptedJiggiesFileData& CorruptedJiggies_FileData(s32 slot);
void CorruptedJiggies_LoadFileFlags(const CorruptedJiggiesFileData& data);
void CorruptedJiggies_SaveFileFlags(CorruptedJiggiesFileData& data);
void CorruptedJiggies_GetGlobalFlags(u8* globalBlock);
void CorruptedJiggies_ImportSave(SaveData& save, const u8* slot, const u8* globalBlock, s32 game);
void CorruptedJiggies_PackFileFlags(const u8* flags, s32 game, u8* globalBlock);
void CorruptedJiggies_ExportSave(const SaveData& save, u8* slot, u8* globalBlock, s32 game);

// ------------------------------------------------------------------- Scripts

bool CorruptedJiggies_ShowDialog(s32 textId, s32 hackFlags, f32* position = nullptr);

void CorruptedJiggies_LockPlayer(bool lock);
bool CorruptedJiggies_BeakBustLanding();
void CorruptedJiggies_SetSolid(Actor* actor, bool solid);

bool CorruptedJiggies_InPlay();
bool CorruptedJiggies_InTitleRooms(s32 map);

s32 CorruptedJiggies_FramesSinceMapLoad();
s32 CorruptedJiggies_UpdatesSinceMapLoad();
bool CorruptedJiggies_PlayerAsks();
void CorruptedJiggies_PlaySfx(uintptr_t sfx);

f32 CorruptedJiggies_FrameScale();
f32 CorruptedJiggies_Approach(f32 current, f32 target, f32 rate);
f32 CorruptedJiggies_ApproachWithin(f32 current, f32 target, f32 rate, f32 within);
f32 CorruptedJiggies_StepToward(f32 current, f32 target, f32 step);
f32 CorruptedJiggies_StepTowardWithin(f32 current, f32 target, f32 step, f32 within);
f32 CorruptedJiggies_EaseToward(f32 start, f32 current, f32 end, f32 duration);
f32 CorruptedJiggies_WrapAngle(f32 angle);
f32 CorruptedJiggies_ApproachAngle(f32 current, f32 target, f32 rate, s32 direction);
void CorruptedJiggies_Lerp(f32 out[3], const f32 from[3], const f32 to[3], f32 t);
f32 CorruptedJiggies_Distance(const f32 a[3], const f32 b[3]);
f32 CorruptedJiggies_DistanceXZ(const f32 a[3], const f32 b[3]);
f32 CorruptedJiggies_AngleTo(f32 yaw, f32 dx, f32 dz);

void CorruptedJiggies_FacePlayer(Actor* actor);
void CorruptedJiggies_PlayerFace(const f32 position[3]);
bool CorruptedJiggies_PlayerFacing(const f32 position[3], f32 within);

void CorruptedJiggies_Sparkle(const f32 position[3], s32 sprite);
void CorruptedJiggies_SparkleBurst(const f32 position[3], s32 sprite);

void CorruptedJiggies_StartRumble();
void CorruptedJiggies_StopRumble(bool slam);

void CorruptedJiggies_Explosion(const f32 position[3], s32 variant);
void CorruptedJiggies_ExplosionSfx();
void CorruptedJiggies_QueueExplosion(f32 delay, const f32 position[3], bool sfx, s32 variant);

// A plate in the opaque map model: the vertices at height y within 200 of center
struct CorruptedJiggiesPlate {
    f32 center[3];
    s16 y;
    s16 pressedY;
};

void CorruptedJiggies_PressPlate(const CorruptedJiggiesPlate& plate, bool instant);

void CorruptedJiggies_SpawnPopUp(const f32 position[3]);

void CorruptedJiggies_NextPuffIsShine();

void CorruptedJiggies_SaveReturnPoint(f32 delay);

// Mumbo token signs are moving platforms in this hack: a conveyor on map 0x28 and two escalators on 0x93
// Each sign copies its slot's record every frame
struct CorruptedJiggiesSignRecord {
    bool active;
    f32 position[3];
    f32 rotation[3]; // pitch, yaw, roll
    u8 alphaNibble;  // the alpha's high four bits
};

struct CorruptedJiggiesSignLocal {
    u8 pad0[6];
    u8 slot;
    bool jumped; // went back a segment this frame
    bool inited;
};

s32 CorruptedJiggies_FindSignSlot(Actor* self, const f32 (*points)[3], const s32* slotPoints, s32 slots);
void CorruptedJiggies_ClaimSign(Actor* self, CorruptedJiggiesSignRecord& record, s32 slot);
void CorruptedJiggies_CopySign(Actor* self, const CorruptedJiggiesSignRecord& record);
Actor* CorruptedJiggies_DrawSign(ActorMarker* marker, Gfx** gfx, Mtx** mtx, Vtx** vtx);

// ----------------------------------------------------------------- Moneybags

void CorruptedJiggies_UpdateAvalarMoneybags(Actor* moneybags);
s32 CorruptedJiggies_GetAvalarRefund();
void CorruptedJiggies_EaseNoteCounter(bool far, bool accelerate);
s32 CorruptedJiggies_GetNoteCounter();
void CorruptedJiggies_SetNoteCounterCovered(bool covered);
void CorruptedJiggies_LowerMusic();

constexpr s32 kNoteBag = 0x8F; // actor
constexpr s32 kNoteSprite = 0x751;

enum SpriteState {
    kSpriteNew = 0,
    kSpriteFlying = 1,
    kSpriteArrived = 2,
    kSpriteWaiting = 3,
    kSpriteDone = 4,
};

s32 CorruptedJiggies_CountAvalarOrbs();
void CorruptedJiggies_SpawnAvalarOrb(s32 index, const f32 position[3]);

s32 CorruptedJiggies_CountGruntycoins();

// --------------------------------------------------------------------- Areas

void CorruptedJiggies_EnableGreycliffBay();
void CorruptedJiggies_EnableHubbLands();
void CorruptedJiggies_EnableFlags();
void CorruptedJiggies_EnableActorHooks();
void CorruptedJiggies_EnableGruntysEvilInc();
void CorruptedJiggies_EnableScripts();
void CorruptedJiggies_EnableFactoryHouses();
void CorruptedJiggies_EnableSwitchPuzzle();
void CorruptedJiggies_EnableMagicCarpets();
void CorruptedJiggies_EnableMustyRatSwamp();
void CorruptedJiggies_EnableSignConveyor();
void CorruptedJiggies_EnableSignEscalators();
void CorruptedJiggies_EnableExitPadConveyor();
void CorruptedJiggies_EnableDecorActors();
void CorruptedJiggies_EnableJigsawPictures();
void CorruptedJiggies_EnableMapBanner();
void CorruptedJiggies_EnableMoneybags();
void CorruptedJiggies_EnableAvalarMoneybags();
void CorruptedJiggies_EnableAvalarOrbs();
void CorruptedJiggies_EnableAvalarSwitches();
void CorruptedJiggies_EnableAvalarTower();
void CorruptedJiggies_EnableAvalarGateAndNpc();
void CorruptedJiggies_EnableSpiralPortal();
void CorruptedJiggies_EnableBottles();
void CorruptedJiggies_EnableHabuForestSwitchGate();
void CorruptedJiggies_EnableHabuForest();
void CorruptedJiggies_EnableDampesGraveyard();
void CorruptedJiggies_EnableSaveData();
void CorruptedJiggies_EnableStopNSwop();
void CorruptedJiggies_EnableFileSelect();
void CorruptedJiggies_EnableWorldFlow();
void CorruptedJiggies_EnableMusic();
void CorruptedJiggies_EnableCollectibles();
void CorruptedJiggies_EnablePauseTotals();
void CorruptedJiggies_EnableDialogs();
void CorruptedJiggies_EnablePlayerCamera();
void CorruptedJiggies_EnableStinger();
void CorruptedJiggies_EnableGoldmineCanyon();
void CorruptedJiggies_EnableRenderFx();
void CorruptedJiggies_EnableNpcTalk();
