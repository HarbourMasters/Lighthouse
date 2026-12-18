#include <libultraship/bridge.h>
#include <cstring>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "rand.h"
#include "core2/spawnqueue.h"
#include "core2/timedfunc.h"

extern s32 gameNumber;
extern s32 previousGameNumber;
extern f32 gameSelectCameraDelta;
extern f32 INITIAL_CAMERA_POSITIONS[3][3];
extern f32 INITIAL_CAMERA_TARGETS[3][3];
extern u8 D_8037BFB8; // the player is drawn and ticks
extern u8 D_8037BFB9; // the player is locked
void* calculateGameSelectCameraPosition(f32 from[3], f32 to[3], f32 deltaTime);
}

// Map 0x3F is the file select in this hack, with one actor and camera for every file
// Map 0x68 is its title room
namespace {

constexpr s32 kIntroRoom = MAP_3D_RBB_NAVIGATION_ROOM;
constexpr s32 kFileSelectActor = 0x195; // gameSelect_banjoSleeping
constexpr s32 kBootExit = 1;
constexpr s32 kStartExit = 1;

// --------------------------------------------------------------- Title rooms

bool sInTitleRoom = false; // the player has been in a title room since the last map load
s32 sTickMap = 0;

void FileSelect_HideFirstFrames() {
    if (getGameMode() != GAME_MODE_3_NORMAL) {
        osViBlack(0);
        return;
    }
    const s32 frames = CorruptedJiggies_FramesSinceMapLoad();
    if (frames < 5) {
        s_current_transition.timer = 0.0f;
        osViBlack(1);
    } else if (frames < 10) {
        osViBlack(0);
    }
}

// The title rooms count as a character parade, so leaving one saves none of its map's state
// In the file select the player is hidden and still
void FileSelect_TitleRoomTick() {
    const s32 map = gsworld_getMap();
    if (CorruptedJiggies_InTitleRooms(map)) {
        if (map == kFileSelectRoom) {
            D_8037BFB9 = true;
            D_8037BFB8 = false;
        }
        volatileFlag_set(VOLATILE_FLAG_1F_IN_CHARACTER_PARADE, true);
        sInTitleRoom = true;
        if (map == kIntroRoom) {
            ncStaticCamera_setToNode(0);
        }
    }
    if (map != sTickMap) {
        sTickMap = map;
        if (map == kIntroRoom) {
            CorruptedJiggies_LockPlayer(true);
        } else if (map == kFileSelectRoom) {
            spawnQueue_actor_s32(kFileSelectActor, 0, 0, 0);
        }
    }
    if (map == kFileSelectRoom) {
        FileSelect_HideFirstFrames();
    }
}

// -------------------------------------------------------------------- Camera

struct CameraNode {
    f32 weight;
    f32 position[3];
    f32 target[3];
};

// The camera on each file, by the order of the files on screen: files 1 and 2 swap
constexpr CameraNode kFileCameras[] = {
    { 0.0f, { -1588.0f, 571.0f, 703.0f }, { -1220.0f, 94.0f, -609.0f } },
    { 0.0f, { -220.0f, 357.0f, 471.0f }, { 114.0f, -10.0f, -486.0f } },
    { 0.0f, { 1358.0f, 773.0f, 251.0f }, { 2201.0f, 133.0f, -1072.0f } },
};
constexpr s32 kFileScreenOrder[] = { 0, 2, 1 };

// Where the camera swoops as each file starts: an empty file's first shot, a saved file's picked by weight
constexpr CameraNode kStartShots0[] = {
    { 0.5f, { -1240.0f, 215.0f, 100.0f }, { -1150.0f, 145.0f, -200.0f } },
    { 0.3f, { -1680.0f, 160.0f, -320.0f }, { -1470.0f, 100.0f, -590.0f } },
    { 0.1f, { -1650.0f, 100.0f, -400.0f }, { -1675.0f, 75.0f, -630.0f } },
    { 0.1f, { -800.0f, 125.0f, 100.0f }, { -1030.0f, -60.0f, -60.0f } },
};
constexpr CameraNode kStartShots1[] = {
    { 0.35f, { 1520.0f, 200.0f, -650.0f }, { 1830.0f, 135.0f, -760.0f } },
    { 0.1f, { 2520.0f, 660.0f, -460.0f }, { 2300.0f, 485.0f, -600.0f } },
    { 0.35f, { 2150.0f, 385.0f, -750.0f }, { 2275.0f, 425.0f, -735.0f } },
    { 0.07f, { 1510.0f, 225.0f, -340.0f }, { 1610.0f, -30.0f, -90.0f } },
    { 0.07f, { 2065.0f, 145.0f, -275.0f }, { 2275.0f, 110.0f, -225.0f } },
    { 0.06f, { 1350.0f, 80.0f, -230.0f }, { 1275.0f, 90.0f, -410.0f } },
};
constexpr CameraNode kStartShots2[] = {
    { 0.8f, { -85.0f, 150.0f, -40.0f }, { -15.0f, 100.0f, -165.0f } },
    { 0.1f, { 265.0f, 75.0f, 215.0f }, { 420.0f, -30.0f, 115.0f } },
    { 0.1f, { -50.0f, 140.0f, -300.0f }, { -135.0f, 100.0f, -525.0f } },
};

struct StartShots {
    const CameraNode* nodes;
    s32 count;
};
constexpr StartShots kStartShots[] = {
    { kStartShots0, (s32)std::size(kStartShots0) },
    { kStartShots1, (s32)std::size(kStartShots1) },
    { kStartShots2, (s32)std::size(kStartShots2) },
};
constexpr f32 kWeightEpsilon = 0.01f;

f32 sCameraPosition[3];
f32 sCameraTarget[3];
const CameraNode* sStartShot = nullptr;

const CameraNode& FileSelect_PickStartShot(s32 game) {
    const StartShots& shots = kStartShots[game];
    if (!gameFile_isNotEmpty(game)) {
        return shots.nodes[0];
    }
    f32 pick = randf();
    for (s32 i = 0; i < shots.count - 1; i++) {
        pick -= shots.nodes[i].weight;
        if (pick < kWeightEpsilon) {
            return shots.nodes[i];
        }
    }
    return shots.nodes[shots.count - 1];
}

// Eases between files; once a file starts, eases from there to the start shot
void FileSelect_Camera(Actor* self) {
    const s32 game = (gameNumber >= 0 && gameNumber < 3) ? gameNumber : 0;
    const s32 previous = (previousGameNumber >= 0 && previousGameNumber < 3) ? previousGameNumber : 0;
    // The hack's camera draws 4 to 11 random numbers every frame
    for (s32 churn = randi2(4, 12); churn > 0; churn--) {
        randf();
    }
    f32 from[3];
    f32 to[3];
    if (self->state != 3 && self->state != 4 && self->state != 6) {
        sStartShot = nullptr;
        const CameraNode& last = kFileCameras[kFileScreenOrder[previous]];
        const CameraNode& next = kFileCameras[kFileScreenOrder[game]];
        std::memcpy(from, last.position, sizeof(from));
        std::memcpy(to, next.position, sizeof(to));
        std::memcpy(sCameraPosition, calculateGameSelectCameraPosition(from, to, gameSelectCameraDelta),
                    sizeof(sCameraPosition));
        std::memcpy(from, last.target, sizeof(from));
        std::memcpy(to, next.target, sizeof(to));
        std::memcpy(sCameraTarget, calculateGameSelectCameraPosition(from, to, gameSelectCameraDelta),
                    sizeof(sCameraTarget));
        ncStaticCamera_setPositionAndTarget(sCameraPosition, sCameraTarget);
        return;
    }
    if (sStartShot == nullptr) {
        sStartShot = &FileSelect_PickStartShot(game);
    }
    std::memcpy(to, sStartShot->position, sizeof(to));
    f32* position = (f32*)calculateGameSelectCameraPosition(sCameraPosition, to, gameSelectCameraDelta);
    std::memcpy(to, sStartShot->target, sizeof(to));
    f32* target = (f32*)calculateGameSelectCameraPosition(sCameraTarget, to, gameSelectCameraDelta);
    ncStaticCamera_setPositionAndTarget(position, target);
}

// ----------------------------------------------------------- Starting a file

// A file starts in Spiral Mountain, or by the lobby once the lair's entry has been seen
s32 FileSelect_StartMap() {
    return fileProgressFlag_get(FILEPROG_BD_ENTER_LAIR_CUTSCENE) ? MAP_70_GL_CC_LOBBY : MAP_1_SM_SPIRAL_MOUNTAIN;
}

void FileSelect_NewGameWarp() {
    volatileFlag_set(VOLATILE_FLAG_1F_IN_CHARACTER_PARADE, false);
    transitionToMap((enum map_e)FileSelect_StartMap(), kStartExit, 1);
}

void FileSelect_ResumeWarp() {
    volatileFlag_set(VOLATILE_FLAG_1F_IN_CHARACTER_PARADE, false);
    func_8031CC8C(NULL, (FileSelect_StartMap() << 8) | kStartExit);
}

} // namespace

void CorruptedJiggies_EnableFileSelect() {
    // After the romhack boot to file select
    REGISTER_LISTENER(OnDefaultBootMap, EVENT_PRIORITY_HIGH,
                      [](IEvent* event) { *((OnDefaultBootMap*)event)->map = kTitleRoom; });
    REGISTER_LISTENER(OnBootExit, EVENT_PRIORITY_NORMAL,
                      [](IEvent* event) { *((OnBootExit*)event)->exit = kBootExit; });

    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_NORMAL, [](IEvent*) { FileSelect_TitleRoomTick(); });
    REGISTER_LISTENER(OnMapLoadStub, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        if (gameNumber == -1 || sInTitleRoom) {
            volatileFlag_set(VOLATILE_FLAG_1F_IN_CHARACTER_PARADE, false);
            sInTitleRoom = false;
        }
    });

    for (s32 i = 0; i < 3; i++) {
        std::memcpy(INITIAL_CAMERA_POSITIONS[i], kFileCameras[i].position, sizeof(INITIAL_CAMERA_POSITIONS[i]));
        std::memcpy(INITIAL_CAMERA_TARGETS[i], kFileCameras[i].target, sizeof(INITIAL_CAMERA_TARGETS[i]));
    }

    REGISTER_LISTENER(OnGameSelectActorFile, EVENT_PRIORITY_NORMAL,
                      [](IEvent* event) { *((OnGameSelectActorFile*)event)->gamenum = gameSelect_getGameNumber(); });
    REGISTER_VB_SHOULD(VB_GAMESELECT_FILE_EXTRAS, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_VB_SHOULD(VB_GAMESELECT_DRAW_BANJO, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_VB_SHOULD(VB_GAMESELECT_START_VOICE, EVENT_PRIORITY_NORMAL, {
        coMusicPlayer_playMusic(COMUSIC_7C_STEP_ON_GRUNTY_TILE, -1);
        *should = false;
    });
    REGISTER_VB_SHOULD(VB_GAMESELECT_CAMERA, EVENT_PRIORITY_NORMAL, {
        FileSelect_Camera(va_arg(args, Actor*));
        *should = false;
    });

    // After HackShared's warp to the new-game map, which this one overrides
    REGISTER_VB_SHOULD(VB_GAMESELECT_NEW_GAME_INTRO, EVENT_PRIORITY_HIGH, {
        timedFunc_set_0(0.0f, FileSelect_NewGameWarp);
        *should = false;
    });
    REGISTER_VB_SHOULD(VB_GAMESELECT_RESUME_WARP, EVENT_PRIORITY_NORMAL, {
        timedFunc_set_0((f32)va_arg(args, double), FileSelect_ResumeWarp);
        *should = false;
    });
}
