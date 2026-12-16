#pragma once

extern "C" {
#include "core2/abilityprogress.h"
#include "prop.h"
}

// ------------------------------------------------------------------ Small gates

constexpr ability_used_e kAllUsedAbilities[] = {
    ABILITY_USED_0_JUMP,       ABILITY_USED_1_FLAP,  ABILITY_USED_2_FLIP,  ABILITY_USED_3_SWIM, ABILITY_USED_4_CLIMB,
    ABILITY_USED_5_BEAK_BARGE, ABILITY_USED_6_SLIDE, ABILITY_USED_7_EGG,   ABILITY_USED_8_FLY,  ABILITY_USED_9_SHOCK,
    ABILITY_USED_A_PECK,       ABILITY_USED_B_CLAW,  ABILITY_USED_C_TWIRL,
};

void HackShared_EnableNoteSignSuppression(int signActorId);
void HackShared_EnableBottlesExplainerSuppression();
void HackShared_EnableDialogSuppression(const int* dialogIds, int count);
void HackShared_EnableForceAbilitiesUsed(const ability_used_e* moves, int count);
// Game over returns to file select without the machine-room cutscene; cutscene skips ignore story progress
void HackShared_EnableFileSelectGameOver();
// A void-out respawn keeps the level's state instead of resetting it
void HackShared_EnableVoidOutKeepsLevel();

template <int N> inline void HackShared_EnableDialogSuppression(const int (&dialogIds)[N]) {
    HackShared_EnableDialogSuppression(dialogIds, N);
}

template <int N> inline void HackShared_EnableForceAbilitiesUsed(const ability_used_e (&moves)[N]) {
    HackShared_EnableForceAbilitiesUsed(moves, N);
}

// ------------------------------------------------------- Relocated jiggies

// Hacks that move jiggies between worlds keep vanilla's ids but retally them: each
// relocated id is dropped from the level whose id-range it falls in, and counted
// under the level that now hosts it.
struct JiggyRelocation {
    int toLevel;
    const int* ids;
    int count;
};

// `alsoExcluded` drops ids from every level's tally without re-adding them anywhere
// (for jiggies a hack force-collects, which would otherwise inflate a total).
void HackShared_EnableJiggyRelocation(const JiggyRelocation* groups, int groupCount, const int* alsoExcluded = nullptr,
                                      int excludedCount = 0);

template <int N> inline void HackShared_EnableJiggyRelocation(const JiggyRelocation (&groups)[N]) {
    HackShared_EnableJiggyRelocation(groups, N);
}

template <int N, int M>
inline void HackShared_EnableJiggyRelocation(const JiggyRelocation (&groups)[N], const int (&alsoExcluded)[M]) {
    HackShared_EnableJiggyRelocation(groups, N, alsoExcluded, M);
}

// Caps every level's retallied total
void HackShared_SetJiggyLevelCap(int cap);

// ------------------------------------------------------------------ Pause menu

// Only the rows in rowMask (bit 0 = row 0) show on this level's totals page
void HackShared_SetPauseRowsVisible(int level, int rowMask);

// pauseMenu.c's D_80383010, through its count of closing rows
struct PauseMenuHead {
    u8 state;
    u8 menu;
    u8 selection;
    u8 flags;
    s8 openingCount;
    s8 closingCount;
};
extern "C" PauseMenuHead D_80383010;

// ------------------------------------------------------------------ Lair puzzles

// The player counts as on a podium within 140 units of its center and at least 38
// above it; a listed map checks a fixed height instead
// Without this, some podiums walk the player back on from the ground beside them
struct PodiumFloor {
    int map;
    float minY;
};

// No default arguments, since a call with a table would take them over the template and lose its count
void HackShared_EnablePodiumCheck(const PodiumFloor* floors, int count);

inline void HackShared_EnablePodiumCheck() {
    HackShared_EnablePodiumCheck(nullptr, 0);
}

template <int N> inline void HackShared_EnablePodiumCheck(const PodiumFloor (&floors)[N]) {
    HackShared_EnablePodiumCheck(floors, N);
}

// Pieces placed past a puzzle's cost are taken back on every map load
void HackShared_EnablePuzzleDepositClamp();

// ------------------------------------------------------------------ Warp music

// Music keeps playing across a warp when the current and destination maps are
// in the same group.
struct WarpMusicGroup {
    const int* maps;
    int count;
};

void HackShared_EnableWarpMusicGroups(const WarpMusicGroup* groups, int groupCount);

template <int N> inline void HackShared_EnableWarpMusicGroups(const WarpMusicGroup (&groups)[N]) {
    HackShared_EnableWarpMusicGroups(groups, N);
}

// ------------------------------------------------------------------ Ambience

// These maps skip vanilla's per-map ambience
void HackShared_EnableAmbienceSkip(const int* maps, int count);

template <int N> inline void HackShared_EnableAmbienceSkip(const int (&maps)[N]) {
    HackShared_EnableAmbienceSkip(maps, N);
}

// Music plays with every channel on these maps, over vanilla's masks
void HackShared_EnableFullChanMask(const int* maps, int count);

template <int N> inline void HackShared_EnableFullChanMask(const int (&maps)[N]) {
    HackShared_EnableFullChanMask(maps, N);
}

// Channel masks above and below water for a group of maps
struct AmbienceMasks {
    const int* maps;
    int count;
    int surface;
    int underwater;
};

using AmbienceExtra = void (*)(s32* playerPos, s32* trackId);

// Replaces vanilla's ambience on every map but file select. Listed maps get their masks, then `extra` runs.
// `everyFrame` also covers the frames vanilla skips.
void HackShared_EnableAmbienceTable(const AmbienceMasks* groups, int count, AmbienceExtra extra, bool everyFrame);

template <int N>
inline void HackShared_EnableAmbienceTable(const AmbienceMasks (&groups)[N], AmbienceExtra extra = nullptr,
                                           bool everyFrame = false) {
    HackShared_EnableAmbienceTable(groups, N, extra, everyFrame);
}

// Within outer of the anchor the second track loads, and within inner it takes over
struct MusicZone {
    int map;
    float anchor[3];
    float outer;
    float inner;
    int track;
};

// playerPos and trackId are VB_AMBIENCE_MAP_UPDATE's
void HackShared_UpdateMusicZones(const MusicZone* zones, int count, s32* playerPos, s32* trackId);

template <int N> inline void HackShared_UpdateMusicZones(const MusicZone (&zones)[N], s32* playerPos, s32* trackId) {
    HackShared_UpdateMusicZones(zones, N, playerPos, trackId);
}

// ------------------------------------------------------------------ Player models

// These player models have no reference points 1 and 2, so pickups would test at the player's feet
void HackShared_EnablePickupPoints(const int* models, int count);

template <int N> inline void HackShared_EnablePickupPoints(const int (&models)[N]) {
    HackShared_EnablePickupPoints(models, N);
}

// ------------------------------------------------------------------ Map transitions

struct TransitionPair {
    int from;
    int to;
    int in;
    int out;
};

void HackShared_EnableTransitionPairs(const TransitionPair* pairs, int count);

template <int N> inline void HackShared_EnableTransitionPairs(const TransitionPair (&pairs)[N]) {
    HackShared_EnableTransitionPairs(pairs, N);
}

// ------------------------------------------------------------------ Spawn rewrites

// Spawn flags and draw distance a hack changes as an actor is created
struct SpawnRewrite {
    int actorId;
    unsigned clearFlags;
    unsigned setFlags;
    int drawDistance;
};

void HackShared_EnableSpawnRewrites(const SpawnRewrite* rewrites, int count);

template <int N> inline void HackShared_EnableSpawnRewrites(const SpawnRewrite (&rewrites)[N]) {
    HackShared_EnableSpawnRewrites(rewrites, N);
}

// ------------------------------------------------------------------ Mumbo reward

// Instead of transformations, Mumbo rewards a jiggy
void HackShared_EnableMumboReward();

// ------------------------------------------------------------------ Proximity dialogs

struct ProximityDialogPage {
    float anchor[3];
    float radius;
    int textId;
    int dialogFlags;
    unsigned char word;     // which sDialogShown word tracks this page
    unsigned short doneBit; // bit within that word; 0 means "guarded by token instead"
    int token;              // mumbotoken to guard on / bank (-1 = none)
    const float* dialogPos;
    int skipIfJiggy;   // skip if this jiggy is collected (>0)
    int needFlag;      // skip unless this FILEPROG flag is set (>0)
    int needFlagClear; // skip if this FILEPROG flag is set (>0)
};

struct ProximityDialogMap {
    int map;
    const ProximityDialogPage* pages;
    int pageCount;
    // Optional per-map hook run before the page loop. Return false to skip this
    // map's pages this frame; may also perform side effects. nullptr = always run.
    bool (*gate)();
};

// Run one frame of checks against a caller-owned table (used by the storybook).
void ProximityDialogs_Run(const ProximityDialogMap* maps, int count);

// Register a GameFrameUpdate that runs the given world table every frame.
void ProximityDialogs_Enable(const ProximityDialogMap* maps, int count);

// Deduce the count from a fixed table so callers pass just the table.
template <int N> inline void ProximityDialogs_Enable(const ProximityDialogMap (&maps)[N]) {
    ProximityDialogs_Enable(maps, N);
}

// Shown-bit access for gate() callbacks that re-arm a page.
bool ProximityDialogs_IsShown(int word, unsigned bits);
void ProximityDialogs_ClearShown(int word, unsigned bits);

// ------------------------------------------------------------------ Storybook

struct StorybookConfig {
    const ProximityDialogMap* pages; // book pages, one entry per book map
    int pageCount;                   // number of book maps
    int resumeDest;                  // MAP<<8 | ENTRY warp used when resuming a save
    int newGameSeenToken;            // mumbotoken the first book banks (-1 = none)
};

void Storybook_Enable(const StorybookConfig& cfg);

// ------------------------------------------------------------------ Stealth noise

struct StealthNoiseConfig {
    int map;
    float zoneMin;
    float zoneMax;
    float innerMin;
    float innerMax;
    int caughtTextId;
    int escapeWarpIndex;
    void (*escapeWarpFallback)(NodeProp*, ActorMarker*);
    int firstCatchToken;
};

void StealthNoise_Enable(const StealthNoiseConfig& cfg);
void StealthNoise_AddBurst(float amount, float seconds);
bool StealthNoise_CaughtThisMap();
