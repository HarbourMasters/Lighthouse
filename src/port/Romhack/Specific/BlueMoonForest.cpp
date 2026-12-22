/*
 * Blue Moon Forest
 *
 * A 16MB US 1.0 edited in place instead of extended. Its core2 edits are the same tables a BB hack changes, so the
 * BKCF carries them: music, level names, scenes, skies, the new-game map, every move learned and the lair warp. Its
 * core1 edits have no BKCF schema:
 *
 *   midichannel_func_8024AF48            Spiral Mountain and Mumbo's Mountain skip the per-map ambience
 *   controller_clampAndNormaliseJoyAxis  skips the anti-tamper stick halving, which Lighthouse already drops
 */

#include "port/Romhack/Shared/HackShared.h"

extern "C" {
#include "enums.h"
}

constexpr int kAmbienceSkipMaps[] = { MAP_1_SM_SPIRAL_MOUNTAIN, MAP_2_MM_MUMBOS_MOUNTAIN };

void RegisterBlueMoonForestPatches() {
    HackShared_EnableAmbienceSkip(kAmbienceSkipMaps);
}
