#pragma once

#include "libultraship/libultra/types.h"
#include "enums.h"

#ifdef __cplusplus
#include <string>
extern "C" {
#endif

// [port] Level name from the pause menu totals table (romhack-patchable), supplemented
// for the level_e values that table doesn't list. Upper case, as the game stores it.
const char* GameStatus_GetLevelName(enum level_e level);

// [port] As above, for the level containing map_id; falls back to a debug map name.
const char* GameStatus_GetMapLevelName(int map_id);

// [port] The romhack's name for the level, or NULL.
const char* GameStatus_GetRomhackLevelName(enum level_e level);

// [port] Per-level game stats (romhack-aware max values).
void GameStatus_GetLevelStats(int map_id, s32* noteVal, s32* noteMax, s32* jiggyVal, s32* jiggyMax, s32* hcVal,
                              s32* hcMax);

// [port] A level's note, jiggy and honeycomb maximums (romhack-aware).
void GameStatus_GetLevelMaxima(enum level_e level, s32* noteMax, s32* jiggyMax, s32* hcMax);

void GameStatus_GetLevelTokens(enum level_e level, s32* tokenVal, s32* tokenMax);

// [port] Whether the pause totals screen shows a row for the level: 0 notes, 1 jiggies, 2 honeycombs, 3 time.
bool GameStatus_IsPauseTotalsRowVisible(enum level_e level, s32 row);

// [port] The level on a pause totals page, 1 to 11.
enum level_e GameStatus_GetPauseTotalsPageLevel(s32 page);

// [port] Per-level play time in seconds.
u16 GameStatus_GetLevelTime(int map_id);

// [port] Update the window title with current world stats.
void GameStatus_SetWindowTitle(int map_id);

#ifdef __cplusplus
}

// [port] Build the same title text used by the game window.
std::string GameStatus_GetWindowTitle(int map_id);

struct GameStatusTitleData {
    std::string levelName;
    std::string notes;
    std::string jiggies;
    std::string honeycombs;
    std::string tokens;
    bool showStats;
    bool showTime;

    bool operator==(const GameStatusTitleData&) const = default;
};

GameStatusTitleData GameStatus_GetTitleData(int map_id);
#endif
