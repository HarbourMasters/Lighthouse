#pragma once

#include "libultraship/libultra/types.h"
#include "enums.h"

#ifdef __cplusplus
#include <string>
extern "C" {
#endif

const char* GameStatus_GetLevelName(enum level_e level);
enum level_e GameStatus_GetDisplayLevel(int map_id);
const char* GameStatus_GetMapLevelName(int map_id);
const char* GameStatus_GetRomhackLevelName(enum level_e level);
void GameStatus_GetLevelStats(int map_id, s32* noteVal, s32* noteMax, s32* jiggyVal, s32* jiggyMax, s32* hcVal,
                              s32* hcMax);
void GameStatus_GetLevelMaxima(enum level_e level, s32* noteMax, s32* jiggyMax, s32* hcMax);
void GameStatus_GetLevelTokens(enum level_e level, s32* tokenVal, s32* tokenMax);
bool GameStatus_IsPauseTotalsRowVisible(enum level_e level, s32 row);
enum level_e GameStatus_GetPauseTotalsPageLevel(s32 page);
u16 GameStatus_GetLevelTime(int map_id);
int GameStatus_GetAnchorPlayers(void);
void GameStatus_SetWindowTitle(int map_id, int anchorPlayers);

#ifdef __cplusplus
}

const char* GameStatus_GetAreaName(int map_id);

struct GameStatusLocation {
    std::string level;
    std::string area;
};

GameStatusLocation GameStatus_GetLocation(int map_id);

struct GameStatusTitleData {
    std::string levelName;
    std::string notes;
    std::string jiggies;
    std::string honeycombs;
    std::string tokens;
    bool showStats;
    bool showTime;
};

GameStatusTitleData GameStatus_GetTitleData(int map_id);
#endif
