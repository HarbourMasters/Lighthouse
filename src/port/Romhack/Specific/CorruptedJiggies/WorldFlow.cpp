#include <libultraship/bridge.h>
#include <cstring>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Shared/HackShared.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "macros.h"
#include "core1/joy.h"

extern OSContPad sInputs[MAXCONTROLLERS];
extern s32 sHeldFrames[MAXCONTROLLERS][JOY_BUTTON_COUNT];
extern struct CachedInputs sCachedInputs[MAXCONTROLLERS];
}

namespace {

struct LevelEntrance {
    s16 level;
    s16 map;
    s16 exit;
};

} // namespace

extern "C" LevelEntrance sGcSectionLevelEntrances[];

namespace {

constexpr s32 kAvalarExit = 1;

// A level change from these maps keeps every map's saved state
constexpr s32 kSavestateKeepingMaps[] = { MAP_1_SM_SPIRAL_MOUNTAIN, MAP_6F_GL_FP_LOBBY, MAP_70_GL_CC_LOBBY };

constexpr TransitionPair kTitleTransitions[] = {
    { 0, MAP_3D_RBB_NAVIGATION_ROOM, 3, 0xC },
    { 0, kTitleRoom, 3, 0xC },
    { 0, MAP_3F_RBB_CAPTAINS_CABIN, 3, 0xC },
};

s32 sFramesSinceMapLoad = 0;

bool WorldFlow_KeepsSavestates(s32 map) {
    for (const s32 keeping : kSavestateKeepingMaps) {
        if (keeping == map) {
            return true;
        }
    }
    return false;
}

// Level 0xE's main map, which a void-out there returns to, in the table's spare row
void WorldFlow_AddAvalarEntrance() {
    LevelEntrance* row = sGcSectionLevelEntrances;
    while (row->level != 0 && row->level != kAvalarLevel) {
        row++;
    }
    *row = { kAvalarLevel, kAvalarMap, kAvalarExit };
}

void WorldFlow_EnableLevels() {
    // The cutscene level, which holds Avalar and the title rooms, reports as level 0xE
    REGISTER_LISTENER(OnGetLevel, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnGetLevel*)event;
        if (ev->level == LEVEL_D_CUTSCENE) {
            ev->result = kAvalarLevel;
            event->Cancelled = true;
        }
    });
    WorldFlow_AddAvalarEntrance();
    REGISTER_VB_SHOULD(VB_LEVEL_LOAD_NOTES_TEXT, EVENT_PRIORITY_NORMAL, { *should = true; });

    // The title rooms never count as entered from the lair; the map is the one being loaded
    REGISTER_VB_SHOULD(VB_LEVEL_ENTERED_FROM_LAIR, EVENT_PRIORITY_NORMAL, {
        if (CorruptedJiggies_InTitleRooms(GetCurrentMap())) {
            *should = false;
        }
    });

    // The map is still the one being left
    REGISTER_VB_SHOULD(VB_LEVEL_LOAD_SAVESTATE_INIT, EVENT_PRIORITY_NORMAL, {
        if (WorldFlow_KeepsSavestates(gsworld_getMap())) {
            *should = false;
        }
    });
    REGISTER_VB_SHOULD(VB_MAP_SAVESTATE_CLEAR_ALL, EVENT_PRIORITY_NORMAL, {
        if (WorldFlow_KeepsSavestates(gsworld_getMap())) {
            *should = false;
        }
    });
    REGISTER_VB_SHOULD(VB_MAP_SAVESTATE_USE, EVENT_PRIORITY_NORMAL, {
        if (gsworld_getMap() == MAP_2E_MMM_HONEYCOMB_ROOM) {
            *should = false;
        }
    });

    REGISTER_LISTENER(OnMapLoadStub, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        sFramesSinceMapLoad = 0;
        // Vanilla clears these only with their overlays loaded
        GV_func_80387118();
        BGS_func_803885DC();
    });
    HackShared_EnablePuzzleDepositClamp();
}

void WorldFlow_EnableEndings() {
    REGISTER_LISTENER(OnGameOverReturnMap, EVENT_PRIORITY_NORMAL,
                      [](IEvent* event) { *((OnGameOverReturnMap*)event)->map = kTitleRoom; });
    REGISTER_VB_SHOULD(VB_SAVE_AND_QUIT_MACHINE_ROOM, EVENT_PRIORITY_NORMAL, {
        transitionToMap((enum map_e)kTitleRoom, 0, 1);
        *should = false;
    });
    REGISTER_VB_SHOULD(VB_GAME_OVER_MACHINE_ROOM, EVENT_PRIORITY_NORMAL, { *should = false; });

    REGISTER_VB_SHOULD(VB_INTRO_CUTSCENE_SKIPPABLE, EVENT_PRIORITY_NORMAL, { *should = true; });
    REGISTER_VB_SHOULD(VB_LAIR_CUTSCENE_SKIPPABLE, EVENT_PRIORITY_NORMAL, { *should = true; });
    REGISTER_VB_SHOULD(VB_GAME_OVER_CUTSCENE_SKIPPABLE, EVENT_PRIORITY_NORMAL, { *should = true; });
    REGISTER_VB_SHOULD(VB_GAME_OVER_SKIP_BEGIN, EVENT_PRIORITY_NORMAL, { *should = true; });

    // A death keeps the level's state; Click Clock Wood respawns in summer
    REGISTER_VB_SHOULD(VB_VOID_OUT_RESPAWN_TRANSITION, EVENT_PRIORITY_NORMAL, {
        const s32 map = va_arg(args, s32);
        const s32 exit = va_arg(args, s32);
        if (level_get() == LEVEL_8_CLICK_CLOCK_WOOD) {
            transitionToMap(MAP_44_CCW_SUMMER, 1, 1);
        } else {
            transitionToMap((enum map_e)map, exit, 1);
        }
        *should = false;
    });

    // These maps take a void-out back to their exit 1
    REGISTER_VB_SHOULD(VB_VOID_OUT_KEEP_LEVEL_TRANSITION, EVENT_PRIORITY_NORMAL, {
        const s32 map = gsworld_getMap();
        if (map == MAP_35_RBB_WAREHOUSE || map == MAP_43_CCW_SPRING || map == MAP_45_CCW_AUTUMN) {
            transitionToMap((enum map_e)map, 1, 1);
            *should = false;
        }
    });
}

void WorldFlow_EnableMaps() {
    HackShared_EnableTransitionPairs(kTitleTransitions);

    REGISTER_VB_SHOULD(VB_HEALTH_HUD_SHOW, EVENT_PRIORITY_NORMAL, {
        const s32 map = va_arg(args, s32);
        if (map == MAP_91_FILE_SELECT || CorruptedJiggies_InTitleRooms(map)) {
            *should = false;
        }
    });

    REGISTER_VB_SHOULD(VB_DISABLE_SNACKER, EVENT_PRIORITY_NORMAL, { *should = false; });

    REGISTER_LISTENER(OnControllerUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        if (!CorruptedJiggies_GetSessionFlag(kInputLockSessionFlag) &&
            !CorruptedJiggies_GetMapFlag(kInputLockMapFlag)) {
            return;
        }
        std::memset(&sHeldFrames[0], 0, sizeof(sHeldFrames[0]));
        std::memset(&sCachedInputs[0], 0, sizeof(sCachedInputs[0]));
        sInputs[0].button = 0;
        sInputs[0].stick_x = 0;
        sInputs[0].stick_y = 0;
    });
}

// Runs while paused too
void WorldFlow_Tick() {
    switch (gsworld_getMap()) {
        case MAP_70_GL_CC_LOBBY:
            fileProgressFlag_set(FILEPROG_BD_ENTER_LAIR_CUTSCENE, true);
            break;
        case MAP_2A_MMM_FEATHER_ROOM:
            CorruptedJiggies_SetFileFlag(kEggRoomFlag, true);
            break;
        case kAvalarMap:
            CorruptedJiggies_SetFileFlag(kAvalarFlag, true);
            break;
        default:
            break;
    }
}

} // namespace

s32 CorruptedJiggies_FramesSinceMapLoad() {
    return sFramesSinceMapLoad;
}

void CorruptedJiggies_EnableWorldFlow() {
    WorldFlow_EnableLevels();
    WorldFlow_EnableEndings();
    WorldFlow_EnableMaps();

    // Ahead of the other ticks
    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_LOW, [](IEvent*) { sFramesSinceMapLoad++; });
    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_NORMAL, [](IEvent*) { WorldFlow_Tick(); });
}
