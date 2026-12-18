#include <libultraship/bridge.h>
#include <algorithm>
#include <cmath>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core1/core1.h"
#include "core2/timedfunc.h"

extern ActorInfo D_80392B20; // FP house
extern ActorInfo D_80392970; // FP frozen Mumbo hut
extern ActorInfo D_80394C70; // lair FF prize
extern ActorInfo chSnowman;
}

// Map 0x2E has three beak-bust switches in this hack
// Their scenes blow up the houses and the statue and slide stone blocks aside
namespace {

constexpr s32 kPuzzleMap = MAP_2E_MMM_HONEYCOMB_ROOM;
constexpr s32 kSolvedFlag = 0x1D; // file flag

// Map flags
constexpr s32 kFlagScene = 2;
constexpr s32 kFlagStatueFalls = 3;
constexpr s32 kFlagOuterBlocksSlide = 4;
constexpr s32 kFlagOuterBlocksDone = 5;
constexpr s32 kFlagSideBlocksSlide = 7;
constexpr s32 kFlagIntroSeen = 0xD;
constexpr s32 kFlagFirstBlockSlides = 0xF;

constexpr s32 kSceneDialogFlags = 0xB;
constexpr f32 kPollSeconds = 0.25f;

struct Switch {
    CorruptedJiggiesPlate plate;
    s32 pressedFlag; // map flag
};

constexpr Switch kSwitches[] = {
    { { { -11078.0f, 66.0f, -1507.0f }, 67, 17 }, 0xA },
    { { { 11494.0f, 66.0f, -3696.0f }, 67, 17 }, 0xB },
    { { { -1.0f, 65.0f, 5175.0f }, 67, 17 }, 0xC },
};
constexpr f32 kSwitchRadius = 120.0f;

// The first two switches' scenes differ only in their cameras, dialog and flags
struct SwitchScene {
    s32 firstCamera;
    s32 dialog;
    s32 blowUpFlag;
    s32 secondCamera;
    s32 slideFlag;
    s32 doneFlag;
};

constexpr SwitchScene kSwitchScenes[] = {
    { 2, 0xB9E, 0xE, 3, kFlagFirstBlockSlides, 0x10 },
    { 4, 0xC13, 6, 5, kFlagSideBlocksSlide, 8 },
};

constexpr f32 kIntroPoint[3] = { 8.0f, 530.0f, -730.0f };
constexpr f32 kIntroRadius = 200.0f;
constexpr s32 kIntroDialog = 0xB9B;
constexpr s32 kIntroTurnLine = 5; // the intro's line that moves the camera on
constexpr s32 kSolvedDialog = 0xC15;

// The open dialog's text id and its first zoombox's line
s32 sDialogText = -1;
s32 sDialogLine = 0;

bool Puzzle_Solved() {
    return CorruptedJiggies_GetFileFlag(kSolvedFlag);
}

void Puzzle_SetMapFlag(uintptr_t flag) {
    CorruptedJiggies_SetMapFlag((s32)flag, true);
}

void Puzzle_ShowSceneDialog(uintptr_t textId) {
    CorruptedJiggies_ShowDialog((s32)textId, kSceneDialogFlags);
}

void Puzzle_DipMusic() {
    func_8025A55C(0, 4000, 0xC);
}

void Puzzle_EndScene() {
    ncStaticCamera_exit();
    CorruptedJiggies_LockPlayer(false);
    CorruptedJiggies_SetMapFlag(kFlagScene, false);
}

void Puzzle_WaitDialogEnd() {
    if (gcdialog_hasCurrentTextId()) {
        timedFunc_set_0(kPollSeconds, Puzzle_WaitDialogEnd);
        return;
    }
    Puzzle_EndScene();
}

void Puzzle_WaitIntroTurn() {
    if (gcdialog_hasCurrentTextId() && !(sDialogText == gcdialog_getCurrentTextId() && sDialogLine == kIntroTurnLine)) {
        timedFunc_set_0(0.1f, Puzzle_WaitIntroTurn);
        return;
    }
    ncStaticCamera_setToNode(1);
    Puzzle_WaitDialogEnd();
}

// Once the dialog is gone and the scene's last block is in place
void Puzzle_WaitSceneDone(uintptr_t doneFlag) {
    if (gcdialog_hasCurrentTextId() || !CorruptedJiggies_GetMapFlag((s32)doneFlag)) {
        timedFunc_set_1(kPollSeconds, Puzzle_WaitSceneDone, doneFlag);
        return;
    }
    Puzzle_EndScene();
}

void Puzzle_WaitUnlock() {
    if (gcdialog_hasCurrentTextId()) {
        timedFunc_set_0(kPollSeconds, Puzzle_WaitUnlock);
        return;
    }
    CorruptedJiggies_LockPlayer(false);
}

void Puzzle_WaitSolved() {
    if (!CorruptedJiggies_GetMapFlag(kFlagOuterBlocksDone)) {
        timedFunc_set_0(kPollSeconds, Puzzle_WaitSolved);
        return;
    }
    CorruptedJiggies_SetFileFlag(kSolvedFlag, true);
    ncStaticCamera_exit();
    CorruptedJiggies_SetMapFlag(kFlagScene, false);
    CorruptedJiggies_ShowDialog(kSolvedDialog, 0xA);
    Puzzle_WaitUnlock();
}

void Puzzle_StartIntro() {
    CorruptedJiggies_SetMapFlag(kFlagIntroSeen, true);
    CorruptedJiggies_SetMapFlag(kFlagScene, true);
    CorruptedJiggies_SetSessionFlag(kInputLockSessionFlag, false);
    CorruptedJiggies_LockPlayer(true);
    timed_setStaticCameraToNode(0.5f, 0);
    timedFunc_set_1(0.8f, Puzzle_ShowSceneDialog, kIntroDialog);
    timedFunc_set_0(0.8f, Puzzle_WaitIntroTurn);
}

void Puzzle_PlaySwitchScene(s32 index) {
    if (index < (s32)std::size(kSwitchScenes)) {
        const SwitchScene& scene = kSwitchScenes[index];
        timed_setStaticCameraToNode(0.4f, scene.firstCamera);
        timedFunc_set_1(0.9f, Puzzle_ShowSceneDialog, scene.dialog);
        timedFunc_set_1(1.9f, Puzzle_SetMapFlag, scene.blowUpFlag);
        timed_setStaticCameraToNode(3.9f, scene.secondCamera);
        timedFunc_set_1(4.4f, Puzzle_SetMapFlag, scene.slideFlag);
        timedFunc_set_1(4.4f, Puzzle_WaitSceneDone, scene.doneFlag);
        return;
    }
    // The last switch drops the statue and clears the outer blocks
    timedFunc_set_0(0.4f, Puzzle_DipMusic);
    timed_setStaticCameraToNode(0.4f, 6);
    timedFunc_set_1(1.4f, Puzzle_SetMapFlag, kFlagStatueFalls);
    timed_setStaticCameraToNode(7.4f, 7);
    timedFunc_set_1(7.9f, Puzzle_SetMapFlag, kFlagOuterBlocksSlide);
    timedFunc_set_0(7.9f, Puzzle_WaitSolved);
}

void Puzzle_Tick() {
    if (getGameMode() != GAME_MODE_3_NORMAL || gsworld_getMap() != kPuzzleMap) {
        return;
    }
    const bool solved = Puzzle_Solved();
    for (const Switch& entry : kSwitches) {
        if (solved) {
            CorruptedJiggies_SetMapFlag(entry.pressedFlag, true);
            CorruptedJiggies_PressPlate(entry.plate, true);
        } else if (CorruptedJiggies_GetMapFlag(entry.pressedFlag)) {
            CorruptedJiggies_PressPlate(entry.plate, false);
        }
    }
    if (solved) {
        CorruptedJiggies_SetMapFlag(kFlagIntroSeen, true);
    }

    f32 player[3];
    player_getPosition(player);
    if (!CorruptedJiggies_GetMapFlag(kFlagIntroSeen)) {
        f32 point[3] = { kIntroPoint[0], kIntroPoint[1], kIntroPoint[2] };
        if (ml_vec3f_distance(point, player) < kIntroRadius) {
            Puzzle_StartIntro();
        }
    }
    for (s32 i = 0; i < (s32)std::size(kSwitches); i++) {
        const Switch& entry = kSwitches[i];
        f32 center[3] = { entry.plate.center[0], entry.plate.center[1], entry.plate.center[2] };
        if (CorruptedJiggies_GetMapFlag(entry.pressedFlag) || !CorruptedJiggies_BeakBustLanding() ||
            !(ml_vec3f_distance(center, player) < kSwitchRadius)) {
            continue;
        }
        gcsfx_play(SFX_90_SWITCH_PRESS);
        CorruptedJiggies_SetMapFlag(entry.pressedFlag, true);
        CorruptedJiggies_SetMapFlag(kFlagScene, true);
        CorruptedJiggies_LockPlayer(true);
        Puzzle_PlaySwitchScene(i);
    }
}

// ------------------------------------------------------------------- Scenery

struct PuzzleLocal {
    u8 pad0[6];
    u8 slot;
    u8 pad7[0x29];
    bool inited;
    f32 timer; // until the next state
};

PuzzleLocal* Puzzle_Local(Actor* actor) {
    return (PuzzleLocal*)&actor->local;
}

bool Puzzle_Near(Actor* actor, const f32 point[3]) {
    return CorruptedJiggies_Distance(actor->position, point) < 100.0f;
}

void Puzzle_FadeOut(Actor* actor, s32 step) {
    actor->alpha_124_19 = std::clamp((s32)actor->alpha_124_19 - step, 0, 0xFF);
    if (actor->alpha_124_19 == 0) {
        actor->state = 4;
    }
}

void Puzzle_Vanish(Actor* actor) {
    CorruptedJiggies_SetSolid(actor, false);
    actor->alpha_124_19 = 0;
}

bool Puzzle_TimerDone(PuzzleLocal* local) {
    local->timer -= time_getDelta();
    return local->timer <= 0.0f;
}

struct Burst {
    f32 delay;
    bool sfx;
    s32 variant;
};

template <size_t N> void Puzzle_Explode(Actor* actor, const Burst (&bursts)[N]) {
    const f32 position[3] = { (f32)(s32)actor->position[0], (f32)(s32)actor->position[1],
                              (f32)(s32)(actor->position[2] + 300.0f) };
    for (const Burst& burst : bursts) {
        CorruptedJiggies_QueueExplosion(burst.delay, position, burst.sfx, burst.variant);
    }
}

// The two houses on the ledge blow up and fade with the first two switches
constexpr f32 kHousePoints[][3] = { { -2209.0f, 1407.0f, -7676.0f }, { 2169.0f, 1408.0f, -7682.0f } };
constexpr enum comusic_e kHouseMusic[] = { COMUSIC_9D_JINJONATOR_HITS_GRUNTY_D, COMUSIC_9F_JINJONATOR_HITS_GRUNTY_F };
constexpr Burst kHouseBursts[] = { { 0.0f, true, 1 }, { 0.2f, false, 0 }, { 0.5f, true, 2 } };

void (*sHouseUpdate)(Actor*) = nullptr;

void Puzzle_HouseUpdate(Actor* self) {
    if (sHouseUpdate != nullptr) {
        sHouseUpdate(self);
    }
    CorruptedJiggies_SetSolid(self, true);
    if (gsworld_getMap() != kPuzzleMap) {
        return;
    }
    PuzzleLocal* local = Puzzle_Local(self);
    if (!local->inited) {
        local->inited = true;
        self->state = Puzzle_Solved() ? 4 : 0;
        local->slot = 0;
        for (size_t i = 0; i < std::size(kHousePoints); i++) {
            if (Puzzle_Near(self, kHousePoints[i])) {
                local->slot = (u8)(i + 1);
            }
        }
    }
    if (local->slot == 0) {
        return;
    }
    const s32 house = local->slot - 1;
    switch (self->state) {
        case 0:
            if (CorruptedJiggies_GetMapFlag(kSwitchScenes[house].blowUpFlag)) {
                coMusicPlayer_playMusic(kHouseMusic[house], -1);
                self->state = 1;
            }
            break;
        case 1:
            timedFunc_set_1(0.2f, CorruptedJiggies_PlaySfx, SFX_163_GRUNTY_WILD_SCREAM);
            Puzzle_Explode(self, kHouseBursts);
            self->state = 2;
            local->timer = 0.9f;
            break;
        case 2:
            if (Puzzle_TimerDone(local)) {
                self->state = 3;
            }
            break;
        case 3:
            Puzzle_FadeOut(self, 10);
            break;
        case 4:
            Puzzle_Vanish(self);
            break;
        default:
            break;
    }
}

// FP's frozen Mumbo huts are stone blocks in this hack; five slide aside
struct Block {
    f32 spawn[3];
    s32 slideFlag; // map flag
    bool rumbles;
    f32 target[3];
    s32 doneFlag; // map flag
};

constexpr Block kBlocks[] = {
    { { 4575.0f, -341.0f, 610.0f }, kFlagFirstBlockSlides, true, { 4575.0f, -341.0f, -1551.0f }, 0x10 },
    { { 2428.0f, -350.0f, 252.0f }, kFlagSideBlocksSlide, true, { 2428.0f, -350.0f, 2268.0f }, 8 },
    { { -2385.0f, -350.0f, 252.0f }, kFlagSideBlocksSlide, false, { -2385.0f, -350.0f, 2268.0f }, 8 },
    { { -4.0f, -350.0f, -1834.0f }, kFlagOuterBlocksSlide, true, { -4.0f, -350.0f, -3413.0f }, kFlagOuterBlocksDone },
    { { -4.0f, -350.0f, -6585.0f }, kFlagOuterBlocksSlide, false, { -4.0f, -350.0f, -4981.0f }, kFlagOuterBlocksDone },
};
constexpr f32 kBlockSpeed = 450.0f;

void Puzzle_BlockUpdate(Actor* self) {
    PuzzleLocal* local = Puzzle_Local(self);
    if (!local->inited) {
        local->inited = true;
        self->state = Puzzle_Solved() ? 2 : 0;
        local->slot = 0;
        for (size_t i = 0; i < std::size(kBlocks); i++) {
            if (Puzzle_Near(self, kBlocks[i].spawn)) {
                local->slot = (u8)(i + 1);
            }
        }
    }
    if (local->slot == 0) {
        return;
    }
    const Block& block = kBlocks[local->slot - 1];
    switch (self->state) {
        case 0:
            if (CorruptedJiggies_GetMapFlag(block.slideFlag)) {
                if (block.rumbles) {
                    CorruptedJiggies_StartRumble();
                }
                self->state = 1;
            }
            break;
        case 1: {
            const f32 step = time_getDelta() * kBlockSpeed;
            for (s32 i = 0; i < 3; i++) {
                self->position[i] = CorruptedJiggies_StepToward(self->position[i], block.target[i], step);
            }
            if (fabsf(self->position[2] - block.target[2]) < 5.0f) {
                timedFunc_set_1(0.3f, Puzzle_SetMapFlag, block.doneFlag);
                if (block.rumbles) {
                    CorruptedJiggies_StopRumble(true);
                }
                self->state = 2;
            }
            break;
        }
        case 2:
            CorruptedJiggies_SetSolid(self, true);
            std::copy(std::begin(block.target), std::end(block.target), self->position);
            break;
        default:
            break;
    }
}

// The lair's FF prize is the statue at the far end in this hack
// It shakes, sinks and fades with the last switch
constexpr Burst kStatueBursts[] = {
    { 0.0f, true, 1 },  { 0.4f, false, 0 }, { 0.8f, true, 2 },  { 1.2f, false, 3 }, { 1.6f, true, 1 },
    { 2.0f, false, 4 }, { 2.4f, true, 0 },  { 2.8f, false, 2 }, { 3.2f, true, 3 },  { 3.6f, false, 0 },
};

struct StatueLocal {
    PuzzleLocal puzzle;
    f32 home[3];
};

void Puzzle_StatueUpdate(Actor* self) {
    auto* local = (StatueLocal*)&self->local;
    if (!local->puzzle.inited) {
        local->puzzle.inited = true;
        self->state = Puzzle_Solved() ? 4 : 0;
        std::copy(std::begin(self->position), std::end(self->position), local->home);
    }
    switch (self->state) {
        case 0:
            if (CorruptedJiggies_GetMapFlag(kFlagStatueFalls)) {
                coMusicPlayer_playMusic(COMUSIC_A0_JINJONATOR_HITS_GRUNTY_G, -1);
                self->state = 1;
            }
            break;
        case 1:
            timedFunc_set_1(0.0f, CorruptedJiggies_PlaySfx, SFX_GRUNTY_FINAL_SCREAM_1);
            Puzzle_Explode(self, kStatueBursts);
            self->state = 2;
            local->puzzle.timer = 2.2f;
            break;
        case 2:
            if (Puzzle_TimerDone(&local->puzzle)) {
                self->state = 3;
            }
            break;
        case 3:
            Puzzle_FadeOut(self, 3);
            break;
        case 4:
            Puzzle_Vanish(self);
            break;
        default:
            break;
    }
    if (self->state == 2) {
        self->position[0] = local->home[0] + randf() * 50.0f - 25.0f;
        self->position[2] = local->home[2] + randf() * 50.0f - 25.0f;
        self->position[1] -= 3.0f;
    }
}

// Sir Slush keeps working on the map, unseen
void (*sSnowmanUpdate)(Actor*) = nullptr;

void Puzzle_SnowmanUpdate(Actor* self) {
    if (gsworld_getMap() == kPuzzleMap) {
        self->alpha_124_19 = 0;
    }
    sSnowmanUpdate(self);
}

} // namespace

void CorruptedJiggies_EnableSwitchPuzzle() {
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { Puzzle_Tick(); });
    REGISTER_LISTENER(OnDialogUpdate, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnDialogUpdate*)event;
        sDialogText = ev->textId;
        sDialogLine = ev->stringIndices[0];
    });

    // Chains the house update the factory switch installed
    sHouseUpdate = D_80392B20.update_func;
    D_80392B20.update_func = Puzzle_HouseUpdate;
    D_80392970.update_func = Puzzle_BlockUpdate;
    D_80394C70.update_func = Puzzle_StatueUpdate;
    sSnowmanUpdate = chSnowman.update_func;
    chSnowman.update_func = Puzzle_SnowmanUpdate;
}
