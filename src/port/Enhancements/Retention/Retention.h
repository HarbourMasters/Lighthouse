#ifndef PORT_RETENTION_H
#define PORT_RETENTION_H

// Shared header for the vanilla collectible-retention systems (notes, jinjos and consumables).

#include <stdint.h>

#include "port/UI/cvar_prefixes.h"
#include "save.h"

#define CVAR_NOTE_RETENTION CVAR_ENHANCEMENT("Gameplay.NoteRetention")
#define CVAR_CONSUMABLE_RETENTION CVAR_ENHANCEMENT("Gameplay.ConsumableRetention")

#ifdef __cplusplus
extern "C" {
#endif

// --- Note retention ---

// Live slot's note-retention bytes for Anchor team-state sync (size 0 / null if no slot).
void NoteRetention_GetSizeAndPtr(int32_t* size, uint8_t** addr);

// Recompute the live note counter from the bitfield, deferred to normal play. Call after anything
// overwrites the bitfield wholesale (team-state sync).
void NoteRetention_RequestReseed(void);

void NoteRetention_ApplyRemoteCollect(int32_t mapId, int32_t noteIndex, int32_t sameMap);

// Force retention on/off regardless of the user CVar (Anchor uses this while connected).
void NoteRetention_SetForced(int32_t forced);

// --- Jinjo retention ---

// Live slot's jinjo-retention bytes for Anchor team-state sync (size 0 / null if no slot).
void JinjoRetention_GetSizeAndPtr(int32_t* size, uint8_t** addr);

// Same as the note variant, for ITEM_12_JINJOS.
void JinjoRetention_RequestReseed(void);

// senderBits: the sender's bits after its collect. spawnsOnRace: we spawn the jiggy if that collect raced ours.
void JinjoRetention_ApplyRemoteCollect(int32_t map, int32_t bit, int32_t sameMap, int32_t senderBits,
                                       int32_t spawnsOnRace);

// Force retention on/off regardless of the user CVar (Anchor uses this while connected).
void JinjoRetention_SetForced(int32_t forced);

// --- Carried-collectible live-despawn sync (caterpillars, acorns, gold, presents and the orange) ---
//
// Object identity is a hash of its fixed spawn position.

// Apply a teammate's pickup (id = spawn-position hash): marks it collected.
void CarrySync_ApplyRemoteCollect(int32_t kind, int32_t mapId, int32_t id, int32_t sameMap);

int32_t CarrySync_GetCollectedCount(int32_t kind);

void setCollectedBits(int32_t level, u8 bits);
uint8_t jinjoBitFromActor(int32_t actorId);
uint8_t collectedBits(int32_t level);

#ifdef __cplusplus
}

#include <vector>
#include "prop.h"

typedef struct {
    s16 flags;
    // u8 pad2[0x2];
    s32 actor_id;
    s32 count;
    s16 sfx_id;
    s16 sfx_volume;
    s16 sfx_sampleRate;
    // u8 pad12[0x2];
    f32 velocity_x;
    f32 randomVelocity_x;
    f32 velocity_y;
    f32 randomVelocity_y;
    f32 velocity_z;
    f32 randomVelocity_z;
    f32 bounce_factor;
    f32 yaw;
} BundleInfo;

void ApplyBundleActorPhysics(Actor* actor, int32_t bundle_id, BundleInfo* bundle_info, f32 bundleYaw);

// Spawns a consumable's bundle drop in place of the game's, unless it's kept collected. False for any other bundle.
bool ConsumableRetention_SpawnDrop(int32_t bundle_id, BundleInfo* bundle_info, int32_t index, f32* position,
                                   Actor** actorOut);

std::vector<int32_t> CarrySync_SnapshotCollected();
void CarrySync_RestoreCollected(const std::vector<int32_t>& flat);
void CarrySync_ClearForLevel(int32_t levelId);

namespace retention {
// False during demos, Bottles bonus games, and rando files, unless sharedInRando.
bool systemActive(bool sharedInRando = false);
void setLevelNotesCollected(int32_t level, bool collected);
} // namespace retention
#endif

#endif
