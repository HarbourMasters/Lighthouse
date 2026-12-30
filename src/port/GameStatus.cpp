#include "GameStatus.h"
#include "ShipUtils.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <spdlog/spdlog.h>
#include <SDL2/SDL.h>
#ifdef _WIN32
#include <windows.h>
#include <SDL2/SDL_syswm.h>
#endif

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Network/Anchor/Anchor.h"
#include "port/Patches/Patches.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Save/Types.h"
#include "port/ShipInit.hpp"
#include "port/UI/DeveloperTools/MapNames.h"

#ifdef _WIN32
namespace {
HWND ResolveGameWindow() {
    static HWND sCached = nullptr;
    if (sCached != nullptr && IsWindow(sCached)) {
        return sCached;
    }
    for (Uint32 id = 1; id <= 16 && sCached == nullptr; id++) {
        SDL_Window* window = SDL_GetWindowFromID(id);
        if (window == nullptr) {
            continue;
        }
        SDL_SysWMinfo info;
        SDL_VERSION(&info.version);
        if (SDL_GetWindowWMInfo(window, &info) == SDL_TRUE && info.subsystem == SDL_SYSWM_WINDOWS) {
            sCached = info.info.win.window;
        }
    }
    if (sCached == nullptr) {
        struct Search {
            DWORD pid;
            HWND gameWindow;
            HWND fallback;
        };
        Search search{ GetCurrentProcessId(), nullptr, nullptr };
        EnumWindows(
            [](HWND hwnd, LPARAM param) -> BOOL {
                Search* s = reinterpret_cast<Search*>(param);
                DWORD pid = 0;
                GetWindowThreadProcessId(hwnd, &pid);
                if (pid != s->pid || GetWindow(hwnd, GW_OWNER) != nullptr || !IsWindowVisible(hwnd)) {
                    return TRUE;
                }
                char cls[64] = { 0 };
                GetClassNameA(hwnd, cls, (int)sizeof(cls));
                if (strcmp(cls, "N64GAME") == 0) {
                    s->gameWindow = hwnd;
                    return FALSE;
                }
                if (s->fallback == nullptr && strcmp(cls, "ConsoleWindowClass") != 0) {
                    s->fallback = hwnd;
                }
                return TRUE;
            },
            reinterpret_cast<LPARAM>(&search));
        sCached = (search.gameWindow != nullptr) ? search.gameWindow : search.fallback;
    }
    return sCached;
}
} // namespace
#endif

#include "functions.h"
extern "C" {
#include "enums.h"

// Pause menu level name table (supports romhack string patches via Torch config)
typedef struct {
    s16 level_id;
    s16 x;
    u8* string;
} PauseLevelEntry;
extern PauseLevelEntry D_8036C58C[0xD];
}

extern "C" const char* GameStatus_GetLevelName(enum level_e level) {
    for (int i = 0; i < 0xD; i++) {
        if (D_8036C58C[i].level_id == level) {
            // A romhack's own name for the level wins over the vanilla string.
            const char* rhName = RomhackConfig_GetLevelName(i);
            return rhName ? rhName : (const char*)D_8036C58C[i].string;
        }
    }
    // The pause totals table only lists the levels the player can score in, so the
    // remaining level_e values are supplemented here.
    switch (level) {
        case LEVEL_C_BOSS:
            return "BOSS ARENA";
        case LEVEL_D_CUTSCENE:
            return "CUTSCENE";
        default:
            return "UNKNOWN LEVEL";
    }
}

extern "C" enum level_e GameStatus_GetDisplayLevel(int map_id) {
    const enum level_e level = map_getLevel((enum map_e)map_id);
    if (level == LEVEL_C_BOSS && !RomhackConfig_IsActive()) {
        return LEVEL_6_LAIR;
    }
    return level;
}

extern "C" const char* GameStatus_GetMapLevelName(int map_id) {
    enum level_e level = GameStatus_GetDisplayLevel(map_id);
    for (int i = 0; i < 0xD; i++) {
        if (D_8036C58C[i].level_id == level) {
            return GameStatus_GetLevelName(level);
        }
    }
    return Ship_GetMapName(map_id);
}

extern "C" const char* GameStatus_GetRomhackLevelName(enum level_e level) {
    for (int i = 0; i < 0xD; i++) {
        if (D_8036C58C[i].level_id == level) {
            return RomhackConfig_GetLevelName(i);
        }
    }
    return nullptr;
}

extern "C" void GameStatus_GetLevelStats(int map_id, s32* noteVal, s32* noteMax, s32* jiggyVal, s32* jiggyMax,
                                         s32* hcVal, s32* hcMax) {
    enum level_e level = GameStatus_GetDisplayLevel(map_id);

    *noteVal = itemscore_noteScores_get(level);
    *jiggyVal = jiggyscore_leveltotal(level);
    *hcVal = honeycombscore_get_level_total(level);
    GameStatus_GetLevelMaxima(level, noteMax, jiggyMax, hcMax);
}

extern "C" void GameStatus_GetLevelMaxima(enum level_e level, s32* noteMax, s32* jiggyMax, s32* hcMax) {
    *noteMax = 100;
    *jiggyMax = 10;
    *hcMax = (level == LEVEL_B_SPIRAL_MOUNTAIN) ? 6 : 2;
    const std::pair<s32, s32*> maxima[] = { { ITEM_C_NOTE, noteMax },
                                            { ITEM_E_JIGGY, jiggyMax },
                                            { ITEM_13_EMPTY_HONEYCOMB, hcMax } };
    // A loop, since CALL_EVENT declares a local named after the event
    for (const auto& [item, max] : maxima) {
        CALL_EVENT(OnLevelItemMax, item, level, max);
    }
}

extern "C" void GameStatus_GetLevelTokens(enum level_e level, s32* tokenVal, s32* tokenMax) {
    *tokenVal = 0;
    *tokenMax = 0;
    // Romhacks reuse token ids as flags, so the per-world token counts don't apply to them
    if (RomhackConfig_IsActive()) {
        CALL_EVENT(OnMumboTokenLevelTotal, level, tokenVal, tokenMax);
    } else if (level >= 1 && level <= kWorldCount) {
        const WorldDef& world = kWorlds[level - 1];
        *tokenMax = world.mumboCount;
        for (int id = world.mumboStart; id < world.mumboStart + world.mumboCount; id++) {
            *tokenVal += mumboscore_get((enum mumbotoken_e)id);
        }
    }
}

extern "C" bool GameStatus_IsPauseTotalsRowVisible(enum level_e level, s32 row) {
    int hideCollLvl = RomhackConfig_GetHideCollectiblesLevel();
    int hideJigLvl = RomhackConfig_GetHideJiggiesLevel();
    if (hideCollLvl < 0)
        hideCollLvl = LEVEL_6_LAIR;
    if (hideJigLvl < 0)
        hideJigLvl = LEVEL_B_SPIRAL_MOUNTAIN;

    bool visible = true;
    if ((int)level == hideCollLvl) {
        visible = row != 0 && row != 2;
    } else if ((int)level == hideJigLvl) {
        visible = row != 0 && row != 1;
    }
    return EventSystem_Should(VB_PAUSEMENU_ROW_VISIBLE, visible, level, row);
}

extern "C" enum level_e GameStatus_GetPauseTotalsPageLevel(s32 page) {
    return (enum level_e)D_8036C58C[page].level_id;
}

extern "C" u16 GameStatus_GetLevelTime(int map_id) {
    return itemscore_timeScores_get(GameStatus_GetDisplayLevel(map_id));
}

// Trim leading/trailing whitespace from a string.
static std::string trimName(const char* name) {
    while (*name == ' ')
        name++;
    int len = (int)strlen(name);
    while (len > 0 && name[len - 1] == ' ')
        len--;
    if (len >= 128)
        len = 127;
    return std::string(name, len);
}

static std::string ToProperCase(std::string name) {
    if (std::any_of(name.begin(), name.end(), [](char c) { return c >= 'a' && c <= 'z'; })) {
        return name;
    }
    bool inWord = false;
    for (char& c : name) {
        const bool isLetter = c >= 'A' && c <= 'Z';
        if (isLetter && inWord) {
            c += 'a' - 'A';
        }
        inWord = isLetter || static_cast<unsigned char>(c) >= 0x80 || (c == '\'' && inWord);
    }
    return name;
}

const char* GameStatus_GetAreaName(int map_id) {
    if (map_id <= 0 || map_id >= MAP_NUM_MAPS) {
        return "";
    }
    const MapNameEntry& entry = mapNames[map_id];
    if (std::strncmp(entry.displayName, "CS ", 3) == 0 || std::strcmp(entry.shortName, "Unused") == 0) {
        return "";
    }
    return entry.shortName;
}

GameStatusLocation GameStatus_GetLocation(int map_id) {
    GameStatusLocation location{ .level = ToProperCase(trimName(GameStatus_GetMapLevelName(map_id))) };
    if (RomhackConfig_IsActive()) {
        return location;
    }
    std::string area = GameStatus_GetAreaName(map_id);
    if (area.empty() || area == location.level) {
        return location;
    }
    if (area.starts_with(location.level + ": ")) {
        area.erase(0, location.level.size() + 2);
    }
    if (const size_t season = area.find(" ("); season != std::string::npos) {
        area.erase(season);
    }
    location.area = area;
    return location;
}

GameStatusTitleData GameStatus_GetTitleData(int map_id) {
    enum level_e level = GameStatus_GetDisplayLevel(map_id);
    // Override the level name for file select
    const std::string levelName =
        map_id == MAP_91_FILE_SELECT ? "FILE SELECT" : trimName(GameStatus_GetMapLevelName(map_id));

    // Determine which stats to hide (mirrors pause menu totals screen logic)
    int hideCollLvl = RomhackConfig_GetHideCollectiblesLevel();
    int hideJigLvl = RomhackConfig_GetHideJiggiesLevel();
    if (hideCollLvl < 0)
        hideCollLvl = 0x6; // LEVEL_6_LAIR
    if (hideJigLvl < 0)
        hideJigLvl = 0xB; // LEVEL_B_SPIRAL_MOUNTAIN

    // File select and cutscenes have no meaningful stats
    bool isNonGameplay = (map_id == MAP_91_FILE_SELECT || (int)level == LEVEL_D_CUTSCENE);

    // hideCollLvl hides notes + honeycombs, hideJigLvl hides notes + jiggies
    bool showNotes = !isNonGameplay && ((int)level != hideCollLvl && (int)level != hideJigLvl);
    bool showJiggies = !isNonGameplay && ((int)level != hideJigLvl);
    bool showHoneycombs = !isNonGameplay && ((int)level != hideCollLvl);

    s32 noteVal, noteMax, jiggyVal, jiggyMax, hcVal, hcMax;
    GameStatus_GetLevelStats(map_id, &noteVal, &noteMax, &jiggyVal, &jiggyMax, &hcVal, &hcMax);

    char noteStr[16], jiggyStr[16], hcStr[16];
    if (showNotes)
        snprintf(noteStr, sizeof(noteStr), "%d/%d", noteVal, noteMax);
    else
        snprintf(noteStr, sizeof(noteStr), "--");
    if (showJiggies)
        snprintf(jiggyStr, sizeof(jiggyStr), "%d/%d", jiggyVal, jiggyMax);
    else
        snprintf(jiggyStr, sizeof(jiggyStr), "--");
    if (showHoneycombs)
        snprintf(hcStr, sizeof(hcStr), "%d/%d", hcVal, hcMax);
    else
        snprintf(hcStr, sizeof(hcStr), "--");

    s32 tokenVal, tokenMax;
    GameStatus_GetLevelTokens(level, &tokenVal, &tokenMax);
    char tokenStr[16];
    if (!isNonGameplay && tokenMax > 0)
        snprintf(tokenStr, sizeof(tokenStr), "%d/%d", tokenVal, tokenMax);
    else
        snprintf(tokenStr, sizeof(tokenStr), "--");

    return { .levelName = levelName,
             .notes = noteStr,
             .jiggies = jiggyStr,
             .honeycombs = hcStr,
             .tokens = tokenStr,
             .showStats = !isNonGameplay,
             .showTime = !isNonGameplay && showNotes };
}

extern "C" int GameStatus_GetAnchorPlayers(void) {
    const Anchor* anchor = Anchor::GetInstance();
    if (anchor == nullptr || !anchor->isConnected) {
        return 0;
    }
    return static_cast<int>(std::count_if(anchor->clients.begin(), anchor->clients.end(),
                                          [](const auto& client) { return client.second.online; }));
}

static std::string GetWindowTitle(int map_id, int anchorPlayers) {
    const GameStatusTitleData data = GameStatus_GetTitleData(map_id);
    char timeStr[16];
    if (data.showTime) {
        u16 timeSec = GameStatus_GetLevelTime(map_id);
        int hours = timeSec / 3600;
        int minutes = (timeSec / 60) % 60;
        int seconds = timeSec % 60;
        snprintf(timeStr, sizeof(timeStr), "%02d:%02d:%02d", hours, minutes, seconds);
    } else {
        snprintf(timeStr, sizeof(timeStr), "--");
    }

    char playerStr[24] = "";
    if (anchorPlayers > 0) {
        // Two people emoji
        snprintf(playerStr, sizeof(playerStr), " [\xF0\x9F\x91\xA5%d]", anchorPlayers);
    }

    char title[256];
    // Note, puzzle piece, honey pot, skull and stopwatch emoji, escaped since MSVC reads source as ANSI
    snprintf(title, sizeof(title),
             "Lighthouse - %s [\xF0\x9F\x8E\xB5%s] [\xF0\x9F\xA7\xA9%s] [\xF0\x9F\x8D\xAF%s] [\xF0\x9F\x92\x80%s] "
             "[\xE2\x8F\xB1\xEF\xB8\x8F%s]%s",
             data.levelName.c_str(), data.notes.c_str(), data.jiggies.c_str(), data.honeycombs.c_str(),
             data.tokens.c_str(), timeStr, playerStr);

    return title;
}

extern "C" void GameStatus_SetWindowTitle(int map_id, int anchorPlayers) {
    const std::string title = GetWindowTitle(map_id, anchorPlayers);

#ifdef _WIN32
    HWND hwnd = ResolveGameWindow();
    if (hwnd) {
        // SetWindowTextW passes through libultraship's ANSI gfx_sdl_wnd_proc, which turns emoji into question marks.
        wchar_t wideTitle[256];
        MultiByteToWideChar(CP_UTF8, 0, title.c_str(), -1, wideTitle, ARRAYSIZE(wideTitle));
        DefWindowProcW(hwnd, WM_SETTEXT, 0, (LPARAM)wideTitle);
    }
#else
    for (Uint32 id = 1; id <= 16; id++) {
        if (SDL_Window* window = SDL_GetWindowFromID(id)) {
            SDL_SetWindowTitle(window, title.c_str());
            break;
        }
    }
#endif
}

static int sPendingTitleMap = 0;
static int sPendingTitlePlayers = 0;

void RegisterGameStatus_Init() {
    // Always on: the window title names the current map.
    COND_HOOK(OnMapLoad, EVENT_PRIORITY_LOW, true, [](IEvent* event) {
        OnMapLoad* ev = (OnMapLoad*)event;
        sPendingTitleMap = ev->nextMap;
        sPendingTitlePlayers = GameStatus_GetAnchorPlayers();
        Graphics_RunOnRenderThread([](void*) { GameStatus_SetWindowTitle(sPendingTitleMap, sPendingTitlePlayers); },
                                   nullptr);
    });
}

static RegisterShipInitFunc initFunc(RegisterGameStatus_Init);
