#include "Anchor.h"
#include "Authority.h"
#include "VileSync.h"
#include "FightSync.h"
#include "Puzzles/Puzzles.h"
#include <libultraship/libultraship.h>
//#include "soh/frame_interpolation.h"
#include "port/Engine.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/UI/Notification.h"
#include <algorithm>
#include <cstring>
#include <unordered_set>
#include <utility>

#include "functions.h"
extern "C" {
#include "variables.h"

void func_80324CD8(f32 time);
void __chScarfSled_setState(Actor* self, s32 next_state);
bool __chSmBottles_isAnySpiralMountainAbilityLearned(void);
bool __chAttackTutorial_areLearnableAbilitiesUnlocked(void);
extern enum honeycomb_e D_8037DDC0; // honeycomb.c: pending uid for the next spawned honeycomb
extern u8 D_8037DDF0;               // mumbo.c: the transformation this skull's Mumbo casts
}

// The honeycomb is out, or spawned and yet to take its uid.
static bool Anchor_HoneycombPresent(enum honeycomb_e id) {
    return Anchor_FindHoneycombMarker(id) != nullptr ||
           (D_8037DDC0 == id && Anchor_FindHoneycombMarker((enum honeycomb_e)0) != nullptr);
}

// True when a remote client owns the Mr. Vile minigame (our local logic must follow).
static bool Anchor_IsVileFollower() {
    return !NetAuthority_IsSelf(NET_ACTIVITY_VILE_MINIGAME);
}

// True when we are the live, connected authority for the Mr. Vile minigame.
static bool Anchor_IsVileAuthority() {
    return NetAuthority_IsClaimed(NET_ACTIVITY_VILE_MINIGAME) && NetAuthority_IsSelf(NET_ACTIVITY_VILE_MINIGAME);
}

// Authority-side per-frame work: stream Mr. Vile's transform and broadcast the periodic
// snapshot while the minigame is claimed.
static void Anchor_UpdateVileSync() {
    if (!Anchor_IsVileAuthority() || gsworld_getMap() != MAP_10_BGS_MR_VILE) {
        return;
    }

    f32 origin[3] = { 0.0f, 0.0f, 0.0f };
    f32 dist;
    Actor* vile = actorArray_findClosestActorFromActorId(origin, ACTOR_13A_MR_VILE, -1, &dist);
    if (vile != nullptr) {
        Anchor::GetInstance()->SendPacket_VileUpdate(vile->position, vile->pitch, vile->yaw, vile->roll,
                                                     VileSync_VileAnimMode(vile));
    }

    static u32 sSnapshotTimer = 0;
    if (++sSnapshotTimer >= 60) {
        sSnapshotTimer = 0;
        Anchor::GetInstance()->SendPacket_VileGameState();
    }
}

static void Anchor_UpdateFightSync() {
    auto* anchor = Anchor::GetInstance();
    if (!Anchor_IsWorldSyncActive() || !anchor->IsSaveLoaded() || gsworld_getMap() != MAP_90_GL_BATTLEMENTS) {
        return;
    }

    f32 pos[3];
    f32 yaw;
    s32 state, phase, mirror, vuln;
    if (!FightSync_GatherUpdate(pos, &yaw, &state, &phase, &mirror, &vuln)) {
        return;
    }

    if (!NetAuthority_IsClaimed(NET_ACTIVITY_FINAL_BOSS)) {
        NetAuthority_Claim(NET_ACTIVITY_FINAL_BOSS);
    }
    if (NetAuthority_IsClaimed(NET_ACTIVITY_FINAL_BOSS) && NetAuthority_IsSelf(NET_ACTIVITY_FINAL_BOSS)) {
        anchor->SendPacket_FightUpdate(pos, yaw, state, phase, mirror, vuln);
    }
}

static bool Anchor_ShouldBroadcastVolatileFlag(s32 index) {
    static const std::unordered_set<s32> syncList = {
        VOLATILE_FLAG_B6_WITCH_SWITCH_PRESSED_MM,  VOLATILE_FLAG_B7_WITCH_SWITCH_PRESSED_MMM,
        VOLATILE_FLAG_B8_WITCH_SWITCH_PRESSED_TTC, VOLATILE_FLAG_B9_WITCH_SWITCH_PRESSED_RBB,
        VOLATILE_FLAG_BA_WITCH_SWITCH_PRESSED_CCW, VOLATILE_FLAG_BB_WITCH_SWITCH_PRESSED_FP,
        VOLATILE_FLAG_BC_WITCH_SWITCH_PRESSED_CC,  VOLATILE_FLAG_BD_WITCH_SWITCH_PRESSED_BGS,
        VOLATILE_FLAG_BE_WITCH_SWITCH_PRESSED_GV,
    };
    return syncList.contains(index);
}

bool Anchor_ScopedFlagExcluded(s32 space, s32 index) {
    static const std::unordered_set<s32> excluded = {
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_5_TTC_UNKNOWN,            // TTC sandcastle drain
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_29_FP_XMAS_TREE_COMPLETE, // FP xmas-tree ice shatter
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_30_RBB_UNKNOWN, // RBB anchor/Snorkel chain cutscene
        // GV water-pyramid rise: reapplied live from JIGGY_42 in water_pyramidrot.c.
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_6_GV_UNKNOWN,
        (ANCHOR_FLAGSPACE_MAP_SPECIFIC << 16) | MM_SPECIFIC_FLAG_2_ORANGE_HAS_BEEN_RETURNED,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_1C_MM_OPEN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_1D_TTC_OPEN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_1E_CC_OPEN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_1F_BGS_OPEN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_20_FP_OPEN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_21_GV_OPEN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_22_MMM_OPEN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_23_RBB_OPEN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_24_CCW_OPEN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_3F_LAIR_GRUNTY_DOOR_OPEN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_33_MMM_UNKNOWN, // MMM Loggo flusher's exit dialog
        // RBB propeller press: the cutscene and engine-room warp play for the presser only; 0x27/0x28 carry the result.
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_3_RBB_UNKNOWN,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | LEVEL_FLAG_4_RBB_UNKNOWN,
        // MMM's flower-pot count (cemetarypot.c); each client counts the team's flowered pots instead.
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | 0x39,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | 0x3A,
        (ANCHOR_FLAGSPACE_LEVEL_SPECIFIC << 16) | 0x3B,
    };
    if (excluded.contains((space << 16) | index)) {
        return true;
    }
    // MM Juju's half-turn flag: animation state, kept local.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_2_MM_MUMBOS_MOUNTAIN &&
        index == MM_SPECIFIC_FLAG_9_JUJU_HAS_HALF_TURNED) {
        return true;
    }
    // Chimpy's walk-off sets these as it plays, and each client plays its own.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_2_MM_MUMBOS_MOUNTAIN &&
        (index == MM_SPECIFIC_FLAG_0_CHIMPY_STUMP_RAISED || index == MM_SPECIFIC_FLAG_3_CHIMPY_HAS_LEFT)) {
        return true;
    }
    // First meeting dialogs.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_2_MM_MUMBOS_MOUNTAIN &&
        (index == MM_SPECIFIC_FLAG_8_HIT_WITH_ORANGE || index == MM_SPECIFIC_FLAG_CONGA_WARNED_BLOCKS)) {
        return true;
    }
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_C_MM_TICKERS_TOWER && index == 0) {
        return true;
    }
    if (space == ANCHOR_FLAGSPACE_LEVEL_SPECIFIC &&
        (s32)map_getLevel(gsworld_getMap()) == (s32)LEVEL_1_MUMBOS_MOUNTAIN &&
        (index == LEVEL_FLAG_B_MM_UNKNOWN || index == LEVEL_FLAG_C_MM_UNKNOWN)) {
        return true;
    }
    // Holds every mutie in its greeting while one player reads it (crab.c); each client sets its own.
    if (space == ANCHOR_FLAGSPACE_LEVEL_SPECIFIC &&
        (s32)map_getLevel(gsworld_getMap()) == (s32)LEVEL_3_CLANKERS_CAVERN &&
        index == LEVEL_FLAG_E_CC_MUTIE_SNIPPETS) {
        return true;
    }
    // BGS timed jiggy switches (walkway 1-5 and 7, maze 8-0xD): the challenge runs for the presser only.
    // The jiggy and its running out sync via JIGGY_SPAWN.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_D_BGS_BUBBLEGLOOP_SWAMP &&
        ((index >= 1 && index <= 5) || (index >= 7 && index <= 0xD))) {
        return true;
    }
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_7_TTC_TREASURE_TROVE_COVE &&
        index <= TTC_SPECIFIC_FLAG_3_BLUBBER_SHOW_JIGGY_SPAWNED_TEXT_FLAG) {
        return true;
    }
    // First meeting dialogs.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_7_TTC_TREASURE_TROVE_COVE &&
        (index == TTC_SPECIFIC_FLAG_5_CLAM_FIRST_MEET_TEXT_SHOWN ||
         index == TTC_SPECIFIC_FLAG_7_NIPPER_FIRST_MEET_TEXT_SHOWN || index == 8 || index == 9 || index == 0xA)) {
        return true;
    }
    // The Black Snippets' announcement and defeat (flags 0/1).
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_A_TTC_SANDCASTLE &&
        (index == 0 || index == 1)) {
        return true;
    }
    // FP xmas tree star minigame (flags 2/3): per-player, kept local; result syncs via ANCHOR_PUZZLE_FP_TREE_ICE.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_27_FP_FREEZEEZY_PEAK &&
        (index == 2 || index == 3)) {
        return true;
    }
    // Rewritten every frame from the local Twinkly box's state (twinklybox.c); the game is claimed via authority.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_27_FP_FREEZEEZY_PEAK &&
        index == FP_SPECIFIC_FLAG_D_UNKNOWN) {
        return true;
    }
    // Jinxy's nostril and door latches pair each client's camera lock with its release (carpet2.c,
    // gvspawnqueue.c). Each client sets them from the synced eggs and flag 0x10.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_12_GV_GOBIS_VALLEY &&
        (index == 2 || index == 0xE || index == 0xF)) {
        return true;
    }
    // The church-door warp latch (cutscene_skip.c), re-armed by each door opening, and the flag the door
    // rewrites every frame from its yaw (mmmspawnqueue.c).
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_1B_MMM_MAD_MONSTER_MANSION &&
        (index == MMM_SPECIFIC_FLAG_2_UNKNOWN || index == MMM_SPECIFIC_FLAG_TUMBLAR_BROKEN)) {
        return true;
    }
    // The shed's Tee-Hee flags go out only from the player running Tumblar's game. A watcher's Tee-Hee sets the wake
    // flag to respawn after a kill (ghost.c), and the runner's would come back the moment they next kill it. The
    // dismiss flag also goes out while nobody holds him, since a run can end with its rider off him.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_24_MMM_TUMBLARS_SHED &&
        ((index == MMM_SPECIFIC_FLAG_3_UNKNOWN &&
          !(NetAuthority_IsClaimed(NET_ACTIVITY_MMM_TUMBLAR) && NetAuthority_IsSelf(NET_ACTIVITY_MMM_TUMBLAR))) ||
         (index == MMM_SPECIFIC_FLAG_4_UNKNOWN && !NetAuthority_IsSelf(NET_ACTIVITY_MMM_TUMBLAR)))) {
        return true;
    }
    // Per-frame scratch for the local player (quiz/game.c, its only writer).
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && index == 0x1F) {
        return true;
    }
    // FP bear cubs' presents-received flags: kept local; ANCHOR_PUZZLE_FP_PRESENTS syncs the result.
    if (space == ANCHOR_FLAGSPACE_LEVEL_SPECIFIC &&
        (s32)map_getLevel(gsworld_getMap()) == (s32)LEVEL_5_FREEZEEZY_PEAK &&
        (index == LEVEL_FLAG_11_FP_UNKNOWN || index == LEVEL_FLAG_12_FP_UNKNOWN || index == LEVEL_FLAG_13_FP_UNKNOWN)) {
        return true;
    }
    // Every copy of Eyrie's flight raises the drop flag from its path (cutsceneadulteyrie.c); a teammate's would drop
    // ours a second time.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_46_CCW_WINTER &&
        index == CCW_WINTER_SPECIFIC_FLAG_6_CUTSCENE_EEYRIE_ADULT) {
        return true;
    }
    // First meeting dialogs.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC &&
        ((gsworld_getMap() == MAP_5B_CCW_SPRING_ZUBBA_HIVE && index == CCW_ZUBBA_SPECIFIC_FLAG_7_SPRING_DIALOG) ||
         (gsworld_getMap() == MAP_5C_CCW_AUTUMN_ZUBBA_HIVE && index == CCW_ZUBBA_SPECIFIC_FLAG_8_AUTUMN_DIALOG))) {
        return true;
    }
    // SM map flags are entirely Bottles-tutorial choreography;
    // syncing any of them runs someone else's state machine.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_1_SM_SPIRAL_MOUNTAIN) {
        return true;
    }
    // Furnace Fun's map flags run each player's board: its fireball count, Grunty's lines and Tooty's walk to the
    // prizes.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_8E_GL_FURNACE_FUN) {
        return true;
    }
    // The flight pad breaks on flag 1 once its hourglass runs out; each copy's timer sets it, and a teammate's would
    // break ours early.
    if (space == ANCHOR_FLAGSPACE_MAP_SPECIFIC && gsworld_getMap() == MAP_6F_GL_FP_LOBBY && index == 1) {
        return true;
    }
    return false;
}

// Every map outside the three water rooms resets water switch 3 (func_802D5260); a teammate's reset would drain
// ours while we stand in one.
static bool Anchor_LairWaterSwitch3Reset() {
    const s32 map = (s32)gsworld_getMap();
    return map != MAP_76_GL_640_NOTE_DOOR && map != MAP_77_GL_RBB_LOBBY && map != MAP_78_GL_RBB_AND_MMM_PUZZLE;
}

// Clears that stay local. The flags' sets still sync.
static bool Anchor_LocalFlagClear(s32 space, s32 index) {
    switch (space) {
        case ANCHOR_FLAGSPACE_FILE_PROGRESS:
            // Each beanstalk and Gobi reset it (beanstalk.c, ccwgobi.c); a teammate's would unwater our flower
            // while the waterer's jiggy is on its way.
            return index == FILEPROG_E5_CCW_FLOWER_AUTUMN ||
                   ((index == FILEPROG_26_WATER_SWITCH_3_PRESSED || index == FILEPROG_27_LAIR_WATER_LEVEL_3) &&
                    Anchor_LairWaterSwitch3Reset());
        case ANCHOR_FLAGSPACE_MAP_SPECIFIC:
            // An idle flibbit clears the call-up as it answers (yellowflibbit.c); a teammate's clear cancels ours.
            if (gsworld_getMap() == MAP_D_BGS_BUBBLEGLOOP_SWAMP &&
                index == BGS_SPECIFIC_FLAG_12_FROG_MINIGAME_BATTLE_ACTIVE) {
                return true;
            }
            // The sun door clears 3 and 4 when its cycle ends (gvspawnqueue.c); a teammate's clear halts our open door.
            if (gsworld_getMap() == MAP_12_GV_GOBIS_VALLEY && (index == 3 || index == 4)) {
                return true;
            }
            // The star hatch and the church door each close on their own timer (gvspawnqueue.c, mmmspawnqueue.c).
            if ((gsworld_getMap() == MAP_12_GV_GOBIS_VALLEY && index == 5) ||
                (gsworld_getMap() == MAP_1B_MMM_MAD_MONSTER_MANSION && index == MMM_SPECIFIC_FLAG_0_UNKNOWN)) {
                return true;
            }
            // The Tee-Hees clear 3 and 4 as they wake and leave (ghost.c); a teammate's clear can land with the set.
            if (gsworld_getMap() == MAP_24_MMM_TUMBLARS_SHED &&
                (index == MMM_SPECIFIC_FLAG_3_UNKNOWN || index == MMM_SPECIFIC_FLAG_4_UNKNOWN)) {
                return true;
            }
            // The flyer clears 5 as it takes off and the adult as it sets up (cutsceneadulteyrie.c, adulteyrie.c); a
            // teammate's clear can land with the set.
            if (gsworld_getMap() == MAP_46_CCW_WINTER && index == CCW_WINTER_SPECIFIC_FLAG_5_EEYRIE_ADULT) {
                return true;
            }
            // Snorkel clears the anchor cue as it leaves (dolphin.c); a teammate's clear warps a lagging presser early.
            return gsworld_getMap() == MAP_31_RBB_RUSTY_BUCKET_BAY && index == RBB_MAIN_SPECIFIC_FLAG_4_ANCHOR_LIFTING;
        case ANCHOR_FLAGSPACE_LEVEL_SPECIFIC:
            // The propeller timer clears these when it stops (propellorctrl.c); a teammate leaving RBB restarts ours.
            return index == LEVEL_FLAG_27_RBB_UNKNOWN || index == LEVEL_FLAG_28_RBB_UNKNOWN ||
                   ((index == LEVEL_FLAG_3C_LAIR_UNKNOWN || index == LEVEL_FLAG_3D_LAIR_UNKNOWN) &&
                    Anchor_LairWaterSwitch3Reset());
        default:
            return false;
    }
}

static bool sAttackTutorialMovesKnown = false;

// Whether the team has answered the SM tutorial offer, or knows a move.
static bool Anchor_SmTutorialAnswered() {
    // By level, not map: a romhack's Spiral Mountain may be a different map id.
    return __chSmBottles_isAnySpiralMountainAbilityLearned() ||
           (PuzzleStep_GetBitsForLevel(LEVEL_B_SPIRAL_MOUNTAIN, ANCHOR_PUZZLE_SM_TUTORIAL) & 1);
}

// Whether the SM tutorial offer is ours to answer; claims it for us when it's free.
static bool Anchor_SmTutorialChoiceOpen() {
    if (!Anchor_IsWorldSyncActive()) {
        return true;
    }
    if (Anchor_SmTutorialAnswered()) {
        return false;
    }
    if (NetAuthority_IsClaimed(NET_ACTIVITY_SM_TUTORIAL) && !NetAuthority_IsSelf(NET_ACTIVITY_SM_TUTORIAL)) {
        return false;
    }
    NetAuthority_Claim(NET_ACTIVITY_SM_TUTORIAL);
    return true;
}

static bool Anchor_ShouldSyncItemCount(s32 item, const RoomState& room) {
    switch (item) {
        // Progress counters, not consumables; the caller already gates on syncItemsAndFlags.
        case ITEM_1C_MUMBO_TOKEN:
        case ITEM_26_JIGGY_TOTAL:
            return true;
        case ITEM_D_EGGS:
        case ITEM_F_RED_FEATHER:
        case ITEM_10_GOLD_FEATHER:
            return room.shareConsumables != 0;
        default:
            return false;
    }
}

static s32 sScarfSledBoardTime = 0;
static bool sScarfSledRidePending = false;
static bool sScarfSledReplay = false;

static bool Anchor_IsTeammateSledRide(Actor* actor) {
    return sScarfSledReplay && actor != nullptr && actor->modelCacheIndex == ACTOR_181_SCARF_SLED;
}

void Anchor::RegisterHooks() {

    // #region Hooks that are required for basic Anchor functionality

    COND_HOOK(OnMapLoaded, EVENT_PRIORITY_HIGH, true, [](IEvent* event) {
        auto ev = reinterpret_cast<OnMapLoaded*>(event);
        // Peers take our map from the server's copy of our state, resent to all on every join or leave.
        if (ev->nextMap != MAP_1E_CS_START_NINTENDO && ev->nextMap != MAP_1F_CS_START_RAREWARE) {
            Anchor::GetInstance()->SendPacket_UpdateClientState();
        }
        Anchor::GetInstance()->ClearDummies();
        Anchor::GetInstance()->PopulateDummies((GameMap)ev->nextMap);
        Authority_OnSelfMapChanged(ev->nextMap);
        s32 prevLevel = Anchor_LevelOfMap((s32)ev->prevMap);
        if (prevLevel == 0 || prevLevel != Anchor_LevelOfMap((s32)ev->nextMap)) {
            Anchor::GetInstance()->SweepUnoccupiedLevelState((GameMap)ev->nextMap);
        }
        Anchor::GetInstance()->SendPacket_MapLoad((GameMap)ev->nextMap, ev->exit);
        // Anchor::GetInstance()->SendPacket_PlayerUpdate(true);

        auto* anchor = Anchor::GetInstance();
        if (Anchor_IsWorldSyncActive() && ev->nextMap != MAP_91_FILE_SELECT &&
            ev->nextMap != MAP_1E_CS_START_NINTENDO && ev->nextMap != MAP_1F_CS_START_RAREWARE) {
            Anchor_DespawnCollectedCollectibles();
            anchor->SendPacket_RequestScopedState((GameMap)ev->nextMap);

            s32 enteredFlag = -1;
            switch (ev->nextMap) {
                case MAP_2_MM_MUMBOS_MOUNTAIN:
                    enteredFlag = FILEPROG_B0_HAS_ENTERED_MM;
                    break;
                case MAP_7_TTC_TREASURE_TROVE_COVE:
                    enteredFlag = FILEPROG_B2_HAS_ENTERED_TTC;
                    break;
                case MAP_B_CC_CLANKERS_CAVERN:
                    enteredFlag = FILEPROG_B8_HAS_ENTERED_CC;
                    break;
                case MAP_D_BGS_BUBBLEGLOOP_SWAMP:
                    enteredFlag = FILEPROG_B1_HAS_ENTERED_BGS;
                    break;
                case MAP_12_GV_GOBIS_VALLEY:
                    enteredFlag = FILEPROG_B3_HAS_ENTERED_GV;
                    break;
                case MAP_1B_MMM_MAD_MONSTER_MANSION:
                    enteredFlag = FILEPROG_B7_HAS_ENTERED_MMM;
                    break;
                case MAP_27_FP_FREEZEEZY_PEAK:
                    enteredFlag = FILEPROG_B6_HAS_ENTERED_FP;
                    break;
                case MAP_31_RBB_RUSTY_BUCKET_BAY:
                    enteredFlag = FILEPROG_B4_HAS_ENTERED_RBB;
                    break;
                case MAP_40_CCW_HUB:
                    enteredFlag = FILEPROG_B5_HAS_ENTERED_CCW;
                    break;
                default:
                    break;
            }
            if (enteredFlag >= 0 && fileProgressFlag_get((enum file_progress_e)enteredFlag)) {
                anchor->SendPacket_SetFlag((u8)ANCHOR_FLAGSPACE_FILE_PROGRESS, (s16)enteredFlag);
            }
        }
    });

    COND_HOOK(OnReset, EVENT_PRIORITY_HIGH, true, [](IEvent* event) {
        Anchor::GetInstance()->SendPacket_MapLoad((GameMap)getDefaultBootMap(), gsworld_getExit());
    });

    COND_HOOK(OnGameStart, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto* anchor = Anchor::GetInstance();
        anchor->isInParadeGame = false;
        anchor->isParadeSaveLoaded = false;
        anchor->hasCheckedRandoCompat = false;
        anchor->reloadMapOnTeamState = false;
        anchor->gameMismatchWithTeam = false;
        anchor->pendingTeamState = nullptr;
        // Packets held for a catch-up this one replaces are older than its state.
        if (!anchor->isHoldingTeamState) {
            anchor->heldIncomingPackets.clear();
        }
        anchor->SendPacket_RequestTeamState(true);
    });

    COND_HOOK(OnNewGame, EVENT_PRIORITY_NORMAL, isConnected,
              [](IEvent* event) { Anchor::GetInstance()->isNewFileAwaitingTeamState = true; });

    // A parade's start, not its flag. A romhack might set the flag elsewhere.
    COND_HOOK(LocalizeParade, EVENT_PRIORITY_NORMAL, true,
              [](IEvent* event) { Anchor::GetInstance()->isInParadeGame = true; });

    COND_HOOK(OnSaveLoad, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        auto* anchor = Anchor::GetInstance();
        anchor->isParadeSaveLoaded = anchor->isInParadeGame;
    });

    COND_HOOK(OnPlayerDraw, EVENT_PRIORITY_HIGH, true, [](IEvent* event) {
        auto drawEv = reinterpret_cast<OnPlayerDraw*>(event);
        Anchor::GetInstance()->DrawDummies(reinterpret_cast<OnPlayerDraw*>(drawEv));
    });

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_HIGH, isConnected, [](IEvent* event) {
        auto* anchor = Anchor::GetInstance();
        anchor->SendPacket_PlayerUpdate();
        BKPlayerColorSet colors;
        PlayerColors_getLocal(&colors);
        if (std::memcmp(&colors, &anchor->sentColors, sizeof(colors)) != 0) {
            anchor->SendPacket_UpdateClientState();
        }
        if (std::exchange(anchor->isParadeSaveLoaded, false)) {
            anchor->isInParadeGame = false;
            std::stable_partition(
                anchor->heldIncomingPackets.begin(), anchor->heldIncomingPackets.end(),
                [](const nlohmann::json& packet) { return packet.value("type", "") != Anchor::REQUEST_TEAM_STATE; });
            anchor->QueueAhead(anchor->heldIncomingPackets);
        }
        anchor->FlushPendingTeamState();
        anchor->ProcessIncomingPacketQueue();
        anchor->RefreshClientActors();
        anchor->UpdateDummies();
        Anchor_UpdateVileSync();
        Anchor_UpdateFightSync();

        if (Anchor_IsWorldSyncActive() && anchor->IsSaveLoaded()) {
            anchor->FlushPendingJiggySpawns();
        }
        // Checked with world sync off too. A randomizer room needs its owner's file and game.
        if (anchor->IsSaveLoaded() && !anchor->hasCheckedRandoCompat) {
            anchor->CheckRandoRoomCompatibility();
            anchor->hasCheckedRandoCompat = true;
        }
    });

    COND_HOOK(OnPlayerTransformChange, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto ev = reinterpret_cast<OnPlayerTransformChange*>(event);
        Anchor::GetInstance()->SendPacket_PlayerTransformChange(ev->tf_id);
    });

    // #region Mr. Vile minigame sync

    // Authority lifecycle: the client whose controller leaves idle claims the minigame;
    // returning to idle (or the player declining) releases it.
    COND_HOOK(OnVileGameStateChange, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        auto ev = reinterpret_cast<OnVileGameStateChange*>(event);
        if (!Anchor_IsWorldSyncActive() || gsworld_getMap() != MAP_10_BGS_MR_VILE) {
            return;
        }
        if (ev->state >= 2) {
            NetAuthority_Claim(NET_ACTIVITY_VILE_MINIGAME);
            // Push round start/end immediately rather than waiting for the periodic snapshot.
            if (Anchor_IsVileAuthority()) {
                Anchor::GetInstance()->SendPacket_VileGameState();
            }
        } else {
            NetAuthority_Release(NET_ACTIVITY_VILE_MINIGAME);
        }
    });

    // Authority broadcasts hole state changes (appear/hide/eaten).
    COND_HOOK(OnVileHoleStateChange, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        auto ev = reinterpret_cast<OnVileHoleStateChange*>(event);
        if (!Anchor_IsVileAuthority()) {
            return;
        }
        if (ev->state != 2 && ev->state != 4 && ev->state != 5) {
            return;
        }
        VileHoleId hole = VileHoles_IdFromPosition(ev->position[0], ev->position[2]);
        if (hole == VILE_HOLE_NONE) {
            return;
        }
        Anchor::GetInstance()->SendPacket_VileHoleState((u8)hole, (u8)ev->state, (u8)ev->pieceType, VILE_EATER_MR_VILE);
    });

    // Our ride ended in a crash, so the sled's claim goes. After a teammate rescued Boggy the crash plays no scene, and
    // the scene is what releases the ride's camera. Always on, since the rescue can land before a disconnect.
    COND_ID_HOOK(OnActorDestroy, ACTOR_181_SCARF_SLED, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        Actor* sled = reinterpret_cast<OnActorDestroy*>(event)->actor;
        if (sled->state != 2) {
            return;
        }
        if (sScarfSledReplay) {
            sScarfSledReplay = false;
            return;
        }
        NetAuthority_Release(NET_ACTIVITY_FP_SCARF_SLED);
        if (Anchor_WasMapFlagSetRemotely(FP_SPECIFIC_FLAG_1_UNKNOWN)) {
            func_80324CD8(0.0f);
            timed_exitStaticCamera(0.0f);
        }
    });
    // One player rides the scarf sled at a time: boarding claims it and waits for every teammate in FP to accept.
    COND_VB_SHOULD(VB_FP_SCARF_SLED_BOARD, EVENT_PRIORITY_NORMAL, isConnected, {
        if (!NetAuthority_IsClaimed(NET_ACTIVITY_FP_SCARF_SLED)) {
            NetAuthority_Claim(NET_ACTIVITY_FP_SCARF_SLED);
        }
        sScarfSledBoardTime = globalTimer_getTime();
        if (!NetAuthority_IsConfirmed(NET_ACTIVITY_FP_SCARF_SLED)) {
            *should = false;
        }
    });
    // Despawns the sled once a teammate's ride has rescued Boggy, starts our copy of a teammate's ride, and releases a
    // claim we stepped away from without boarding. While a teammate holds the sled, it isn't solid or touchable.
    COND_ID_HOOK(OnActorTick, ACTOR_181_SCARF_SLED, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        Actor* sled = reinterpret_cast<OnActorTick*>(event)->actor;
        if (sled->state != 1) {
            return;
        }
        const bool heldByTeammate = !NetAuthority_IsSelf(NET_ACTIVITY_FP_SCARF_SLED);
        sled->marker->collidable = !heldByTeammate;
        sled->marker->propPtr->unk8_3 = !heldByTeammate;
        if (Anchor_WasMapFlagSetRemotely(FP_SPECIFIC_FLAG_1_UNKNOWN)) {
            marker_despawn(sled->marker);
        } else if (sScarfSledRidePending && heldByTeammate) {
            sScarfSledRidePending = false;
            sScarfSledReplay = true;
            __chScarfSled_setState(sled, 2);
        } else if (NetAuthority_IsClaimed(NET_ACTIVITY_FP_SCARF_SLED) &&
                   NetAuthority_IsSelf(NET_ACTIVITY_FP_SCARF_SLED) &&
                   globalTimer_getTime() - sScarfSledBoardTime > 15) { // frames
            NetAuthority_Release(NET_ACTIVITY_FP_SCARF_SLED);
        }
    });
    // Hidden rather than despawned while a teammate holds the sled, so it comes back if they step away without riding.
    COND_ID_HOOK(ShouldActorDraw, ACTOR_181_SCARF_SLED, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto* ev = reinterpret_cast<ShouldActorDraw*>(event);
        if (ev->actor->state != 2 && !NetAuthority_IsSelf(NET_ACTIVITY_FP_SCARF_SLED)) {
            *ev->should = false;
        }
    });
    // A teammate's flag 0xB starts our copy of their ride (OnActorTick above). One already underway when we arrive
    // comes in with scoped state, which fires no event, so it doesn't replay.
    COND_HOOK(OnGameFlagSet, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto ev = reinterpret_cast<OnGameFlagSet*>(event);
        if (Anchor::GetInstance()->isApplyingRemote && ev->flagSpace == ANCHOR_FLAGSPACE_MAP_SPECIFIC &&
            ev->index == FP_SPECIFIC_FLAG_B_UNKNOWN && ev->value && gsworld_getMap() == MAP_27_FP_FREEZEEZY_PEAK) {
            sScarfSledRidePending = true;
        }
    });
    // Always on: a ride that starts while connected plays out if the connection drops.
    COND_VB_SHOULD(VB_PLAY_PUZZLE_CUTSCENE, EVENT_PRIORITY_NORMAL, true, {
        if (Anchor_IsTeammateSledRide(va_arg(args, Actor*))) {
            *should = false;
        }
    });
    COND_VB_SHOULD(VB_PLAY_PUZZLE_JINGLE, EVENT_PRIORITY_NORMAL, true, {
        Actor* actor = va_arg(args, Actor*);
        if (Anchor_IsTeammateSledRide(actor) && !Anchor_InEarshot(actor->position)) {
            *should = false;
        }
    });
    COND_VB_SHOULD(VB_SPLINE_PATH_SFX, EVENT_PRIORITY_NORMAL, true, {
        Actor* actor = va_arg(args, Actor*);
        if (Anchor_IsTeammateSledRide(actor) && !Anchor_InEarshot(actor->position)) {
            *should = false;
        }
    });
    COND_VB_SHOULD(VB_FP_SCARF_SLED_RIDER, EVENT_PRIORITY_NORMAL, true, {
        if (Anchor_IsTeammateSledRide(va_arg(args, Actor*))) {
            *should = false;
        }
    });
    COND_HOOK(OnMapLoad, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        sScarfSledRidePending = false;
        sScarfSledReplay = false;
    });

    // Only one client may run FP's Twinkly minigame at a time: claim it or block if already held.
    COND_VB_SHOULD(VB_FP_TWINKLY_START, EVENT_PRIORITY_NORMAL, isConnected, {
        if (*should) {
            if (NetAuthority_IsClaimed(NET_ACTIVITY_FP_TWINKLY) && !NetAuthority_IsSelf(NET_ACTIVITY_FP_TWINKLY)) {
                *should = false;
            } else {
                NetAuthority_Claim(NET_ACTIVITY_FP_TWINKLY);
            }
        }
    });
    COND_HOOK(OnFpTwinklyMinigameEnd, EVENT_PRIORITY_NORMAL, isConnected,
              [](IEvent* event) { NetAuthority_Release(NET_ACTIVITY_FP_TWINKLY); });

    // Exit the camera manually; 0x30 (MM) and 0x40 (Door of Grunty) schedule their own exit. Always on.
    COND_HOOK(OnCutsceneWarpEnd, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        auto* ev = reinterpret_cast<OnCutsceneWarpEnd*>(event);
        if (ev->returnMap == (s32)gsworld_getMap() && ev->cameraScript != 0x30 && ev->cameraScript != 0x40) {
            ncStaticCamera_exit();
        }
    });

    // Always on: a door that opens while connected plays out if the connection drops.
    COND_VB_SHOULD(VB_DOOR_OPEN_CAMERA, EVENT_PRIORITY_NORMAL, true, {
        s32 doorId = va_arg(args, s32);
        switch (doorId) {
            case GV_DOOR_CAM_SUN:
                *should = !Anchor_WasMapFlagSetRemotely(3);
                break;
            case GV_DOOR_CAM_STAR:
                *should = !Anchor_WasMapFlagSetRemotely(5);
                break;
            case GV_DOOR_CAM_KAZOOIE:
                *should = !Anchor_WasMapFlagSetRemotely(6);
                break;
            case GV_DOOR_CAM_JINXY:
                *should = !(Anchor_WasMapFlagSetRemotely(0) && Anchor_WasMapFlagSetRemotely(1));
                break;
            case MMM_DOOR_CAM_CHURCH:
                *should = !Anchor_WasMapFlagSetRemotely(0); // MMM_SPECIFIC_FLAG_0_UNKNOWN
                break;
            default:
                break;
        }
    });

    // Followers: suppress local random logic; network state drives these instead.
    COND_VB_SHOULD(VB_VILE_YUMBLIE_EMERGE, EVENT_PRIORITY_NORMAL, true, {
        if (Anchor_IsVileFollower()) {
            *should = false;
        }
    });
    COND_VB_SHOULD(VB_VILE_YUMBLIE_HIDE, EVENT_PRIORITY_NORMAL, true, {
        if (Anchor_IsVileFollower()) {
            *should = false;
        }
    });
    COND_VB_SHOULD(VB_VILE_PIECE_ROLL, EVENT_PRIORITY_NORMAL, isConnected, {
        if (VileSync_ForcePieceType(va_arg(args, Actor*))) {
            *should = false;
        }
    });

    // Followers: a local chomp becomes an eat request; the authority validates and the
    // resulting eaten state comes back as a VILE_HOLE_STATE packet.
    COND_ID_HOOK(ShouldActorUpdate, ACTOR_138_VILE_GAME_CTRL, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto* ev = (ShouldActorUpdate*)event;
        if (ev->actor->volatile_initialized && Anchor_IsVileFollower()) {
            const int32_t hole = VileSync_FollowerGameUpdate(ev->actor);
            if (hole != VILE_HOLE_NONE) {
                Anchor::GetInstance()->SendPacket_VileEatRequest((u8)hole);
            }
            *ev->should = false;
        }
    });
    COND_ID_HOOK(ShouldActorUpdate, ACTOR_13A_MR_VILE, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto* ev = (ShouldActorUpdate*)event;
        if (ev->actor->volatile_initialized && Anchor_IsVileFollower()) {
            VileSync_FollowerVileUpdate(ev->actor);
            *ev->should = false;
        }
    });

    // #endregion

    COND_HOOK(OnPlayerAnimReset, EVENT_PRIORITY_HIGH, true,
              [](IEvent* event) { Anchor::GetInstance()->SendPacket_PlayerAnimReset(); });

    COND_HOOK(OnPlayerAnimChange, EVENT_PRIORITY_HIGH, true, [](IEvent* event) {
        OnPlayerAnimChange* ev = reinterpret_cast<OnPlayerAnimChange*>(event);
        Anchor::GetInstance()->SendPacket_PlayerAnimChange(ev->anim_id, ev->duration, ev->control, ev->start_position,
                                                           ev->subrange_end, ev->smooth);
    });

    COND_HOOK(OnPlayerAnimSubRangeChange, EVENT_PRIORITY_HIGH, true, [](IEvent* event) {
        OnPlayerAnimSubRangeChange* ev = reinterpret_cast<OnPlayerAnimSubRangeChange*>(event);
        Anchor::GetInstance()->SendPacket_PlayerSubRangeChange(ev->duration, ev->end_position);
    });

    // actorArray_free tears down actors and markers without firing OnActorDestroy, so the dummies detach here. Always
    // on: dummies outlive a dropped connection until Disable frees them.
    COND_HOOK(OnActorArrayFree, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        for (auto& [clientId, client] : Anchor::GetInstance()->clients) {
            if (client.dummy != nullptr) {
                client.dummy->dummy_detachActor();
            }
        }
    });

    COND_HOOK(OnActorDestroy, EVENT_PRIORITY_HIGH, true, [](IEvent* event) {
        OnActorDestroy* ev = reinterpret_cast<OnActorDestroy*>(event);
        Anchor::GetInstance()->OnActorDestroyed(ev->actor);
    });

    // #region Flag sync

    COND_HOOK(OnGameFlagSet, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto* anchor = Anchor::GetInstance();
        if (!anchor->IsSaveLoaded() || !anchor->roomState.syncItemsAndFlags || anchor->isApplyingRemote) {
            return;
        }
        auto ev = reinterpret_cast<OnGameFlagSet*>(event);
        // The banned codes' strike count is each player's, and a team state keeps ours.
        if (ev->flagSpace == ANCHOR_FLAGSPACE_FILE_PROGRESS && ev->index == FILEPROG_FD_BANNED_CHEATCODES_ENTERED) {
            return;
        }
        // A multi-bit field (a counter) goes as one packet. Sent a bit at a time, a receiver can
        // apply part of it and see a count nobody set: a podium going 4 -> 3 passes 5 and 7.
        if (ev->length > 1 && ev->flagSpace != ANCHOR_FLAGSPACE_MAP_SPECIFIC) {
            const u32 values = (u32)ev->value & ((1u << ev->length) - 1);
            if (ev->flagSpace == ANCHOR_FLAGSPACE_LEVEL_SPECIFIC) {
                if (!Anchor_ScopedFlagExcluded(ev->flagSpace, ev->index)) {
                    anchor->SendPacket_ScopedFlag((u8)ev->flagSpace, (s16)ev->index, values, ev->length);
                }
            } else if (ev->flagSpace != ANCHOR_FLAGSPACE_VOLATILE || Anchor_ShouldBroadcastVolatileFlag(ev->index)) {
                anchor->SendPacket_SetFlag((u8)ev->flagSpace, (s16)ev->index, values, ev->length);
            }
            return;
        }
        for (s32 i = 0; i < ev->length; i++) {
            s32 index = ev->index + i;
            if (ev->flagSpace == ANCHOR_FLAGSPACE_LEVEL_SPECIFIC) {
                const u8 value = levelSpecificFlags_get(index) ? 1 : 0;
                if (Anchor_ScopedFlagExcluded(ev->flagSpace, index) ||
                    (!value && Anchor_LocalFlagClear(ev->flagSpace, index))) {
                    continue;
                }
                anchor->SendPacket_ScopedFlag((u8)ev->flagSpace, (s16)index, value);
                continue;
            }
            if (ev->flagSpace == ANCHOR_FLAGSPACE_MAP_SPECIFIC) {
                const u8 value = mapSpecificFlags_get(index) ? 1 : 0;
                if (Anchor_ScopedFlagExcluded(ev->flagSpace, index) ||
                    (!value && Anchor_LocalFlagClear(ev->flagSpace, index))) {
                    continue;
                }
                anchor->SendPacket_ScopedFlag((u8)ev->flagSpace, (s16)index, value);
                continue;
            }
            s32 bit;
            if (ev->flagSpace == ANCHOR_FLAGSPACE_VOLATILE) {
                if (!Anchor_ShouldBroadcastVolatileFlag(index)) {
                    continue;
                }
                bit = volatileFlag_get((enum volatile_flags_e)index);
            } else {
                // The sandcastle cheats' save-file copies, which saveData_create writes from the volatile flags.
                if (index >= FILEPROG_FF_SANDCASTLE_OPEN_DOOR_TWO && index <= FILEPROG_123_CHEAT_ENTERED) {
                    continue;
                }
                bit = fileProgressFlag_get((enum file_progress_e)index);
            }
            if (bit) {
                anchor->SendPacket_SetFlag((u8)ev->flagSpace, (s16)index);
            } else if (!Anchor_LocalFlagClear(ev->flagSpace, index)) {
                anchor->SendPacket_UnsetFlag((u8)ev->flagSpace, (s16)index);
            }
        }
    });

    // An item the rando queue gives reaches teammates as its check (SET_CHECK_STATUS).
    COND_HOOK(OnItemCountChanged, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto* anchor = Anchor::GetInstance();
        if (!anchor->IsSaveLoaded() || !anchor->roomState.syncItemsAndFlags || anchor->isApplyingRemote ||
            Rando::ItemQueue::IsGiving()) {
            return;
        }
        auto ev = reinterpret_cast<OnItemCountChanged*>(event);
        if (Anchor_ShouldSyncItemCount(ev->item, anchor->roomState)) {
            anchor->SendPacket_SetItemCount((s16)ev->item, ev->diff);
        }
    });

    COND_HOOK(OnAbilityLearned, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto* anchor = Anchor::GetInstance();
        if (!anchor->IsSaveLoaded() || !anchor->roomState.syncItemsAndFlags || anchor->isApplyingRemote ||
            Rando::ItemQueue::IsGiving()) {
            return;
        }
        auto ev = reinterpret_cast<OnAbilityLearned*>(event);
        anchor->SendPacket_SetAbility((s16)ev->move, (u8)ev->value);
    });

    COND_HOOK(OnCollectibleCollected, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto* anchor = Anchor::GetInstance();
        if (!anchor->IsSaveLoaded() || !anchor->roomState.syncItemsAndFlags) {
            return;
        }
        auto ev = reinterpret_cast<OnCollectibleCollected*>(event);
        anchor->SendPacket_CollectItem((u8)ev->kind, (s32)ev->id);
    });

    COND_HOOK(OnRandoCheckCollected, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        Anchor::GetInstance()->SendPacket_SetCheckStatus(reinterpret_cast<OnRandoCheckCollected*>(event)->randoCheckId);
    });

    COND_HOOK(OnRandoGoalReached, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        if (!Rando::ItemQueue::IsGivingQuietly()) {
            Anchor::GetInstance()->SendPacket_GameComplete();
        }
    });

    COND_HOOK(OnGruntyJinjonatorComplete, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        if (!IS_RANDO) {
            Anchor::GetInstance()->SendPacket_GameComplete();
        }
    });

    COND_HOOK(OnJiggySpawned, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto* anchor = Anchor::GetInstance();
        if (!anchor->IsSaveLoaded() || !anchor->roomState.syncItemsAndFlags || anchor->isApplyingRemote) {
            return;
        }
        auto ev = reinterpret_cast<OnJiggySpawned*>(event);
        // Grabba spawns his held jiggy on every load; a record would spawn a loose copy ahead of his.
        if (ev->jiggyId == JIGGY_3E_GV_GRABBA) {
            return;
        }
        anchor->SendPacket_SpawnJiggy((s16)ev->jiggyId, ev->x, ev->y, ev->z);
    });

    COND_HOOK(OnIsJiggyScoreSpawned, EVENT_PRIORITY_LOW, isConnected, [](IEvent* event) {
        auto ev = reinterpret_cast<OnIsJiggyScoreSpawned*>(event);
        if (!Anchor_IsWorldSyncActive() || !Anchor::GetInstance()->IsSaveLoaded()) {
            return;
        }
        if (SpawnJiggy_IsRecorded(ev->jiggyId)) {
            event->Cancelled = true;
            ev->result = 1;
        }
    });

    COND_HOOK(OnHoneycombDropSpawn, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto ev = reinterpret_cast<OnHoneycombDropSpawn*>(event);
        Anchor::GetInstance()->SendPacket_SpawnHoneycomb((s16)ev->honeycombId, ev->bundleId, ev->x, ev->y, ev->z);
    });

    COND_VB_SHOULD(VB_SPAWN_EMPTY_HONEYCOMB, EVENT_PRIORITY_NORMAL, isConnected, {
        if (Anchor_IsWorldSyncActive() && Anchor_HoneycombPresent((enum honeycomb_e)va_arg(args, s32))) {
            *should = false;
        }
    });

    // SM intro Bottles: the tutorial offer is first-answer-wins for the team. An offer a teammate holds stays shut on
    // ours until the claim drops; one the team has answered sets SM_SPECIFIC_FLAG_1_TALKED_TO_BOTTLES on ours.
    COND_VB_SHOULD(VB_SM_TUTORIAL_CHOICE_OPEN, EVENT_PRIORITY_NORMAL, isConnected, {
        Actor* bottles = va_arg(args, Actor*);
        if (*should && bottles->actorTypeSpecificField == CH_SM_MOLE_ID_1_INTRO && !Anchor_SmTutorialChoiceOpen()) {
            if (Anchor_SmTutorialAnswered()) {
                mapSpecificFlags_set(SM_SPECIFIC_FLAG_1_TALKED_TO_BOTTLES, true);
            }
            *should = false;
        }
    });

    // The attack tutorial ends on the moves known when it spawned, or once the SM set completes (a skip, or a
    // teammate's last move), not on each move a teammate learns. Always on: a tutorial that spawned before we connected
    // keeps its latch.
    COND_ID_HOOK(ShouldActorUpdate, ACTOR_167_ATTACK_TUTORIAL, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        if (!((ShouldActorUpdate*)event)->actor->initialized) {
            sAttackTutorialMovesKnown = __chAttackTutorial_areLearnableAbilitiesUnlocked();
        }
    });
    COND_HOOK(OnSmMovesCompleted, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) { sAttackTutorialMovesKnown = true; });
    COND_VB_SHOULD(VB_ATTACK_TUTORIAL_MOVES_KNOWN, EVENT_PRIORITY_NORMAL, isConnected, {
        if (Anchor_IsWorldSyncActive()) {
            *should = sAttackTutorialMovesKnown || (func_802E4A08() && *should);
        }
    });

    // The banned sandcastle codes apply without a strike in a room, so nothing erases the game or stops it saving.
    COND_VB_SHOULD(VB_SANDCASTLE_CODE_BANNED, EVENT_PRIORITY_NORMAL, isConnected, {
        if (Anchor_IsWorldSyncActive()) {
            *should = false;
        }
    });

    // An answer to a choice a teammate owns folds a skip into the tutorial. Recorded team-wide as it lands, so a
    // second pending offer folds before any move is learned.
    COND_HOOK(OnBottlesTutorialAnswer, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        auto* ev = reinterpret_cast<OnBottlesTutorialAnswer*>(event);
        if (*ev->answer == 0 && !Anchor_SmTutorialChoiceOpen()) {
            *ev->answer = 1;
        }
        PuzzleStep_OrBits(ANCHOR_PUZZLE_SM_TUTORIAL, 1);
    });

    // Ability molehills wake up only after the tutorial choice exists: the offer was
    // answered (synced bit) or a move is already known (covers skip-tutorial saves).
    COND_VB_SHOULD(VB_SM_MOLEHILL_ACTIVE, EVENT_PRIORITY_NORMAL, isConnected, {
        const s32 mole = va_arg(args, Actor*)->actorTypeSpecificField;
        if (mole != CH_SM_MOLE_ID_1_INTRO && mole != CH_SM_MOLE_ID_8_BRIDGE && Anchor_IsWorldSyncActive() &&
            !Anchor_SmTutorialAnswered()) {
            *should = false;
        }
    });

    COND_HOOK(OnTimedJiggyExpired, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        if (!Anchor_IsWorldSyncActive()) {
            return;
        }
        auto ev = reinterpret_cast<OnTimedJiggyExpired*>(event);
        SpawnJiggy_Remove(ev->jiggyId);
        Anchor::GetInstance()->SendPacket_JiggyExpired((s16)ev->jiggyId);
    });

    // A teammate's payment that lands after Mumbo has loaded clears his price. A randomizer file doesn't spend tokens.
    COND_ID_HOOK(ShouldActorUpdate, ACTOR_7_MUMBO, EVENT_PRIORITY_NORMAL, isConnected, [](IEvent* event) {
        Actor* mumbo = ((ShouldActorUpdate*)event)->actor;
        if (!IS_RANDO && mumbo->volatile_initialized && mumbo->unk38_31 != 0 && D_8037DDF0 != TRANSFORM_7_WISHWASHY &&
            fileProgressFlag_get(
                (enum file_progress_e)(FILEPROG_90_PAID_TERMITE_COST + D_8037DDF0 - TRANSFORM_2_TERMITE))) {
            mumbo->unk38_31 = 0;
            mumbo->unk38_0 = true;
        }
    });

    COND_HOOK(OnSaveFileSave, EVENT_PRIORITY_NORMAL, isConnected,
              [](IEvent* event) { Anchor::GetInstance()->SendPacket_UpdateTeamState(); });

    Anchor_RegisterHutHooks(isConnected);
    Anchor_RegisterTumblarHooks(isConnected);
    AnchorPuzzles_Register(isConnected);
    Anchor_RegisterFightHooks(isConnected);

    // #endregion
}
