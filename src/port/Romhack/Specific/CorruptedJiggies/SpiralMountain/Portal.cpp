#include <libultraship/bridge.h>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/model.h"
#include "core2/timedfunc.h"

extern f32 D_8037C5B0[3];
extern f32 sPlayerPosition[3];
extern u8 D_8037BF60; // the player is on the ground
extern u8 bafalldamage_state;
extern f32 s_gravity;
extern f32 baModelScale;
extern s32 D_80367684; // the map a switch's reveal shows

void func_8031CB50(enum map_e map, s32 exit, s32 transition);
void func_802D6264(f32 delay, enum map_e map, s32 camera, s32 kind, s32 returnExit, enum file_progress_e flag);
void func_802D6344(void);
}

// Spiral Mountain has a portal to Avalar (map 0x3C) in this hack
// A player who drops into its open hole tumbles, shrinks and is pulled into Avalar
namespace {

constexpr s32 kOpenFlag = 0x1C; // file flag
constexpr f32 kHole[3] = { 3080.0f, 470.0f, 1380.0f };
constexpr f32 kBlast[3] = { 3050.0f, 300.0f, 1400.0f };

// Vertices of Spiral Mountain's opaque model
constexpr s32 kHoleFirst = 13725; // the hole's rim, recolored
constexpr s32 kHoleCount = 24;
constexpr s32 kLidFirst = 13707; // the lid, collapsed once it's open
constexpr s32 kLidCount = 18;
constexpr u8 kClosedColor[4] = { 0x50, 0x50, 0x50, 0xFF };
constexpr u8 kOpenColor[4] = { 0xB8, 0x01, 0xC1, 0xFF };
constexpr u8 kHalfwayColor[4] = { 0x84, 0x28, 0x88, 0xFF };

// The scene that opens the portal, and the trip back to where the player was
struct Reveal {
    s32 map;
    s32 exit;
    bool done;
    bool started;
    bool explain;
};

Reveal sReveal = {};
f32 sSceneTimer = 0.0f;
bool sShadowFading = false;
u8 sShadowAlpha = 0xFF;

// gameloop.c's sGameState, through its pending map
struct GameStateHead {
    s32 unk0;
    s32 gameMode;
    f32 unk8;
    s32 unkC;
    f32 unk10;
    u8 transition;
    u8 map;
};

} // namespace

extern "C" GameStateHead sGameState;

namespace {

Vtx* Portal_Vertices() {
    BKModelBin* bin = mapModel_getModelBin(0);
    if (bin == NULL || bin->vtx_list_offset == 0) {
        return nullptr;
    }
    BKVertexList* list = modelbin_getVtxList(bin);
    if ((u16)list->count < kHoleFirst + kHoleCount) {
        return nullptr;
    }
    return list->vertices;
}

void Portal_Paint(const u8 color[4]) {
    Vtx* vertices = Portal_Vertices();
    if (vertices == nullptr) {
        return;
    }
    for (s32 i = kHoleFirst; i < kHoleFirst + kHoleCount; i++) {
        std::memcpy(vertices[i].v.cn, color, 4);
    }
}

void Portal_RemoveLid() {
    Vtx* vertices = Portal_Vertices();
    if (vertices != nullptr) {
        std::memset(&vertices[kLidFirst], 0, sizeof(Vtx) * kLidCount);
    }
}

void Portal_Blend(f32 t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const u8* from = (t < 0.5f) ? kClosedColor : kHalfwayColor;
    const u8* to = (t < 0.5f) ? kHalfwayColor : kOpenColor;
    const f32 share = (t < 0.5f) ? t * 2.0f : (t - 0.5f) * 2.0f;
    u8 color[4];
    for (s32 i = 0; i < 4; i++) {
        color[i] = (u8)(s32)(from[i] + (to[i] - from[i]) * share);
    }
    Portal_Paint(color);
}

void Portal_Pull() {
    f32* player = D_8037C5B0;
    const f32 dx = kHole[0] - player[0];
    const f32 dz = kHole[2] - player[2];
    const f32 distance = sqrtf(dx * dx + dz * dz);
    if (distance < 130.0f && 325.0f <= player[1] && player[1] < 500.0f) {
        // Asked for once: this runs after the frame's draw, where the fade-out ends, and asking again there would
        // start the fade over before the map could change
        if (sGameState.transition != 1 || sGameState.map != kAvalarMap) {
            func_8031CB50((enum map_e)kAvalarMap, 1, 1);
        }
        if (bs_getState() != BS_3D_FALL_TUMBLING) {
            bafalldamage_state = 2;
            bs_setState(BS_3D_FALL_TUMBLING);
        }
    }
    if (bs_getState() != BS_3D_FALL_TUMBLING || sGameState.transition != 1 || sGameState.map != kAvalarMap) {
        return;
    }
    const f32 rate = (50.0f < distance) ? 0.6f : 2.0f;
    player[0] = CorruptedJiggies_Approach(player[0], kHole[0], rate);
    player[1] = CorruptedJiggies_Approach(player[1], kHole[1], 0.6f);
    player[2] = CorruptedJiggies_Approach(player[2], kHole[2], rate);
    std::memcpy(sPlayerPosition, player, sizeof(sPlayerPosition));
    if (player_isStable()) {
        D_8037BF60 = 0;
        player[1] += 25.0f;
    }
    s_gravity = -100.0f;
    if (400.0f < player[1]) {
        player[1] -= 5.0f;
    } else if (player[1] < 410.0f) {
        player[1] += 5.0f;
    }
    baModelScale = std::clamp(baModelScale - time_getDelta() * 1.5f, 0.0f, 1.0f);
    sShadowAlpha = (u8)std::clamp((s32)sShadowAlpha - 30, 0, 0xFF);
    sShadowFading = true;
}

void Portal_PlayScene() {
    if (sSceneTimer == 0.0f) {
        CorruptedJiggies_QueueExplosion(1.5f, kBlast, true, 0);
        CorruptedJiggies_QueueExplosion(1.6f, kBlast, false, 0);
        CorruptedJiggies_QueueExplosion(1.7f, kBlast, false, 0);
        timedFunc_set_0(1.9f, Portal_RemoveLid);
        timedFunc_set_0(3.4f, [] { coMusicPlayer_playMusic(COMUSIC_2D_PUZZLE_SOLVED_FANFARE, -1); });
    }
    if (2.5f < sSceneTimer) {
        Portal_Blend((sSceneTimer - 2.5f) * 0.5f);
    }
    sSceneTimer += time_getDelta();
}

// ------------------------------------------------- The trip to watch it open

void Reveal_Start(f32 delay) {
    if (!CorruptedJiggies_InPlay()) {
        return;
    }
    sReveal.started = true;
    CorruptedJiggies_SetSessionFlag(kAwayFlag, true);
    sReveal.map = gsworld_getMap();
    sReveal.exit = kReturnExit;
    sReveal.done = false;
    CorruptedJiggies_LockPlayer(true);
    func_802D6264(delay, MAP_1_SM_SPIRAL_MOUNTAIN, 1, -1, kReturnExit, (enum file_progress_e)0);
    CorruptedJiggies_SaveReturnPoint(delay);
}

void Reveal_Clear() {
    func_802D6344();
    const bool done = sReveal.done;
    sReveal = {};
    sReveal.done = done;
}

void Reveal_GoBack(uintptr_t map, uintptr_t exit) {
    transitionToMap((enum map_e)map, (s32)exit, 0);
}

// Back where the player was, a line about the gate
void Reveal_Explain() {
    if (!gcdialog_hasCurrentTextId() && (sReveal.map == gsworld_getMap() || sReveal.map == 0)) {
        CorruptedJiggies_ShowDialog(0xADB, 0xA);
        return;
    }
    timedFunc_set_0(0.5f, Reveal_Explain);
}

void Reveal_Finish() {
    if (sReveal.done) {
        ncStaticCamera_setToNode(5);
        return;
    }
    timedFunc_set_0(1.0f, [] { CorruptedJiggies_SetFileFlag(kOpenFlag, true); });
    if (D_80367684 != sReveal.map) {
        timedFunc_set_2(7.5f, Reveal_GoBack, sReveal.map, sReveal.exit);
        sReveal.explain = true;
    } else {
        timedFunc_set_0(7.5f, [] { CorruptedJiggies_SetSessionFlag(kAwayFlag, false); });
        timed_exitStaticCamera(7.5f);
        timedFunc_set_0(7.5f, [] { CorruptedJiggies_LockPlayer(false); });
        timedFunc_set_0(7.5f, Reveal_Clear);
    }
    ncStaticCamera_setToNode(5);
}

void Reveal_Tick() {
    if (!CorruptedJiggies_InPlay() || !CorruptedJiggies_GetSessionFlag(kAwayFlag) || !sReveal.started ||
        D_80367684 != gsworld_getMap()) {
        return;
    }
    Reveal_Finish();
    sReveal.done = true;
}

void Portal_Tick() {
    if (!CorruptedJiggies_InPlay() || gsworld_getMap() != MAP_1_SM_SPIRAL_MOUNTAIN) {
        sSceneTimer = 0.0f;
    } else if (!CorruptedJiggies_GetFileFlag(kOpenFlag)) {
        Portal_Paint(kClosedColor);
    } else {
        const bool revealing = CorruptedJiggies_GetSessionFlag(kAwayFlag);
        if (!revealing) {
            Portal_Pull();
        }
        if (revealing && sReveal.started) {
            Portal_PlayScene();
        } else {
            Portal_Paint(kOpenColor);
            Portal_RemoveLid();
        }
    }
    // Asked for elsewhere, the opening scene plays once per game
    if (CorruptedJiggies_GetPlayFlag(kRevealWanted) && !CorruptedJiggies_GetPlayFlag(kRevealPlayed) &&
        !CorruptedJiggies_GetFileFlag(kOpenFlag)) {
        CorruptedJiggies_SetPlayFlag(kRevealPlayed, true);
        CorruptedJiggies_SetPlayFlag(kRevealWanted, false);
        Reveal_Start(1.0f);
    }
    Reveal_Tick();
    // Queued on arrival, since a map change empties the queue
    if (sReveal.explain && CorruptedJiggies_InPlay() && gsworld_getMap() == sReveal.map) {
        sReveal.explain = false;
        timedFunc_set_0(3.0f, Reveal_Explain);
    }
}

} // namespace

void CorruptedJiggies_EnableSpiralPortal() {
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { Portal_Tick(); });

    // Once the pull has begun, the player's shadow stays faded until the next map loads
    REGISTER_VB_SHOULD(VB_PLAYER_SHADOW_OPAQUE, EVENT_PRIORITY_NORMAL, {
        if (!sShadowFading) {
            sShadowAlpha = 0xFF;
            return;
        }
        modelRender_setAlpha(sShadowAlpha);
        *should = false;
    });
    // The hack leaves it faded for the session
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) { sShadowFading = false; });
}
