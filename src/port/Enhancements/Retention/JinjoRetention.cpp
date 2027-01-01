// Jinjo Collection Retention
//
// Vanilla resets ITEM_12_JINJOS (per-level jinjo count) every level entry; this persists
// per-level collected colors across visits.
//
#include <libultraship/bridge.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "port/ShipInit.hpp"
#include "port/Enhancements/Events/PortEnhancements.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Enhancements/Retention/Retention.h"
#include "port/Rando/Rando.h"
#include "port/Save/SaveManager.h"

#include "enums.h"
#include "actor.h"
#include "prop.h"
#include "functions.h"

static bool sForcedByAnchor = false;
#define CVAR_JINJO_RETENTION CVAR_ENHANCEMENT("Gameplay.JinjoRetention")
#define CVAR_VALUE (CVarGetInteger(CVAR_JINJO_RETENTION, 0) || sForcedByAnchor)

constexpr u8 kAllJinjos = 0x1F; // all five color bits collected

// An Anchor room shares the Jinjos a rando file doesn't shuffle.
static bool systemActive() {
    return retention::systemActive(sForcedByAnchor && IS_RANDO && !RANDO_SAVE_OPTIONS[RO_SHUFFLE_JINJOS]);
}

static bool applyEnabled() {
    return CVAR_VALUE;
}

extern "C" void JinjoRetention_SetForced(int32_t forced) {
    if (sForcedByAnchor == (forced != 0)) {
        return;
    }
    sForcedByAnchor = forced != 0;
    ShipInit::Init(CVAR_JINJO_RETENTION);
}

static JinjoRetentionSaveData* store() {
    ShipSaveData* data = SaveManager_GetActiveShipData();
    return data != nullptr ? &data->jinjoRetention : nullptr;
}

extern "C" void JinjoRetention_GetSizeAndPtr(int32_t* size, uint8_t** addr) {
    JinjoRetentionSaveData* s = store();
    if (s == nullptr) {
        *size = 0;
        *addr = nullptr;
        return;
    }
    *size = (int32_t)sizeof(JinjoRetentionSaveData);
    *addr = (uint8_t*)s;
}

static bool levelInRange(int32_t level) {
    return level > 0 && level < JINJO_RETENTION_LEVEL_SLOTS;
}

uint8_t collectedBits(int32_t level) {
    JinjoRetentionSaveData* s = store();
    return (s != nullptr && levelInRange(level)) ? s->collected[level] : 0;
}

void setCollectedBits(int32_t level, u8 bits) {
    JinjoRetentionSaveData* s = store();
    if (s != nullptr && levelInRange(level)) {
        s->collected[level] = bits;
    }
}

static enum jiggy_e jinjoJiggy(int32_t level) {
    return (enum jiggy_e)(10 * level - 9);
}

static u8 jinjoBitFromMarker(int32_t markerId) {
    switch (markerId) {
        case MARKER_5A_JINJO_BLUE:
        case MARKER_5B_JINJO_GREEN:
        case MARKER_5C_JINJO_ORANGE:
        case MARKER_5D_JINJO_PINK:
        case MARKER_5E_JINJO_YELLOW:
            return (u8)(1 << ((markerId + 6) & 0x1F));
        default:
            return 0;
    }
}

uint8_t jinjoBitFromActor(int32_t actorId) {
    switch (actorId) {
        case ACTOR_60_JINJO_BLUE:
            return 1 << 0;
        case ACTOR_62_JINJO_GREEN:
            return 1 << 1;
        case ACTOR_5F_JINJO_ORANGE:
            return 1 << 2;
        case ACTOR_61_JINJO_PINK:
            return 1 << 3;
        case ACTOR_5E_JINJO_YELLOW:
            return 1 << 4;
        default:
            return 0;
    }
}

static int32_t jinjoActorFromBit(u8 bit) {
    switch (bit) {
        case 1 << 0:
            return ACTOR_60_JINJO_BLUE;
        case 1 << 1:
            return ACTOR_62_JINJO_GREEN;
        case 1 << 2:
            return ACTOR_5F_JINJO_ORANGE;
        case 1 << 3:
            return ACTOR_61_JINJO_PINK;
        case 1 << 4:
            return ACTOR_5E_JINJO_YELLOW;
        default:
            return 0;
    }
}

// Our last collect that left the level short of five, and where its jiggy would appear.
static u8 sShortBit = 0;
static int32_t sShortMap = 0;
static f32 sShortJiggyPos[3];

extern "C" void JinjoRetention_ApplyRemoteCollect(int32_t map, int32_t bit, int32_t sameMap, int32_t senderBits,
                                                  int32_t spawnsOnRace) {
    int32_t level = map_getLevel((enum map_e)map);
    u8 before = collectedBits(level);
    JinjoRetentionSaveData* s = store();
    if (s != nullptr && levelInRange(level)) {
        s->collected[level] |= (u8)bit;
    }
    // The sender collected the fifth without our collect's bit, so neither collect latched the jiggy. Of the two of
    // us, the one with the lower client id spawns it above their Jinjo.
    if (spawnsOnRace && before != kAllJinjos && collectedBits(level) == kAllJinjos && (sShortBit & ~senderBits) &&
        (int32_t)gsworld_getMap() == sShortMap) {
        sShortBit = 0;
        jiggy_spawn(jinjoJiggy(level), sShortJiggyPos);
    }
    // ITEM_12_JINJOS is per-level, not per-map; sub-areas are separate maps but share the count.
    if (level == (int32_t)level_get()) {
        item_set(ITEM_12_JINJOS, collectedBits(level));
    }
    if (sameMap) {
        int32_t actorId = jinjoActorFromBit((u8)bit);
        if (actorId != 0) {
            Actor* a = actorArray_findActorFromActorId((enum actor_e)actorId);
            if (a != nullptr && a->marker != nullptr) {
                marker_despawn(a->marker);
            }
        }
    }
}

// OnJinjoCollected fires from the actual pickup (__chJinjo_collected), not broad-phase collision.
static void recordLocalJinjo(int32_t markerId) {
    if (!systemActive()) {
        return;
    }
    u8 bit = jinjoBitFromMarker(markerId);
    if (bit == 0) {
        return;
    }
    int32_t level = level_get();
    JinjoRetentionSaveData* s = store();
    bool wasSet = (s != nullptr) && levelInRange(level) && ((s->collected[level] & bit) != 0);
    if (s != nullptr && levelInRange(level)) {
        s->collected[level] |= bit;
    }
    sShortBit = 0;
    Actor* a = actorArray_findActorFromActorId((enum actor_e)jinjoActorFromBit(bit));
    if (collectedBits(level) != kAllJinjos && a != nullptr) {
        sShortBit = bit;
        sShortMap = (int32_t)gsworld_getMap();
        sShortJiggyPos[0] = a->position_x;
        sShortJiggyPos[1] = a->position_y + 50.0f;
        sShortJiggyPos[2] = a->position_z;
    }
    if (!wasSet) {
        CALL_EVENT(OnCollectibleCollected, ANCHOR_COLLECTIBLE_JINJO, bit);
    }
}

// False when retention is off, or when the jiggy is stranded (all 5 recorded but not
// collected/spawned).
static bool retentionActiveForLevel(int32_t level) {
    if (!applyEnabled() || !levelInRange(level)) {
        return false;
    }
    if (collectedBits(level) == kAllJinjos && !jiggyscore_isCollected(jinjoJiggy(level)) &&
        !jiggyscore_isSpawned(jinjoJiggy(level))) {
        return false;
    }
    return true;
}

// Unlike the entry seed this also corrects downward: after a sync the bitfield is the team's truth.
extern "C" void JinjoRetention_RequestReseed(void) {
    if (!systemActive() || !applyEnabled()) {
        return;
    }
    const int32_t level = (int32_t)level_get();
    if (!retentionActiveForLevel(level)) {
        return;
    }
    item_adjustByDiffWithoutHud(ITEM_12_JINJOS, collectedBits(level) - item_getCount(ITEM_12_JINJOS));
}

void RegisterJinjoRetention_Init() {
    // Recorded whatever the setting; only applying the record follows it.
    COND_HOOK(OnJinjoCollected, EVENT_PRIORITY_NORMAL, true,
              [](IEvent* event) { recordLocalJinjo(((OnJinjoCollected*)event)->markerId); });
    // Seed ITEM_12_JINJOS from saved bits on entry.
    COND_HOOK(OnSetJiggyList, EVENT_PRIORITY_NORMAL, CVAR_VALUE, [](IEvent* event) {
        OnSetJiggyList* ev = (OnSetJiggyList*)event;
        if (!systemActive() || !applyEnabled() || !levelInRange(ev->levelId)) {
            return;
        }
        int32_t level = ev->levelId;
        if (jiggyscore_isCollected(jinjoJiggy(level))) {
            // Jiggy earned but record out of sync — force all five.
            if (collectedBits(level) != kAllJinjos) {
                setCollectedBits(level, kAllJinjos);
            }
        } else if (collectedBits(level) == kAllJinjos && !jiggyscore_isSpawned(jinjoJiggy(level))) {
            // Orphaned: all recorded but jiggy neither collected nor spawned.
            setCollectedBits(level, 0);
        }
        if (!retentionActiveForLevel(level)) {
            return;
        }
        u8 bits = collectedBits(ev->levelId);
        if (bits != 0) {
            item_adjustByDiffWithoutHud(ITEM_12_JINJOS, bits - item_getCount(ITEM_12_JINJOS));
        }
    });

    // Suppress respawn of already-collected jinjos; null result + Cancelled = no spawn.
    COND_HOOK(OnActorSpawn, EVENT_PRIORITY_NORMAL, CVAR_VALUE, [](IEvent* event) {
        OnActorSpawn* ev = (OnActorSpawn*)event;
        if (!systemActive()) {
            return;
        }
        u8 bit = jinjoBitFromActor(ev->actorId);
        if (bit == 0) {
            return;
        }
        int32_t level = level_get();
        if (!retentionActiveForLevel(level) || !(collectedBits(level) & bit)) {
            return;
        }
        ev->result = nullptr;
        event->Cancelled = true;
    });

    COND_VB_SHOULD(VB_SPAWN_BUNDLE_ACTOR, EVENT_PRIORITY_NORMAL, CVAR_VALUE, {
        (void)va_arg(args, int);
        BundleInfo* bundleInfo = va_arg(args, BundleInfo*);
        (void)va_arg(args, s32);
        (void)va_arg(args, f32*);
        (void)va_arg(args, Actor**);

        if (!systemActive() || bundleInfo == nullptr) {
            return;
        }
        u8 bit = jinjoBitFromActor(bundleInfo->actor_id);
        if (bit == 0) {
            return;
        }
        int32_t level = level_get();
        if (!retentionActiveForLevel(level) || !(collectedBits(level) & bit)) {
            return;
        }
        *should = false;
    });
}

static RegisterShipInitFunc initJinjoRetention(RegisterJinjoRetention_Init, { CVAR_JINJO_RETENTION });
