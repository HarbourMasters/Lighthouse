#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <libultraship/bridge.h>
#include "port/UI/cvar_prefixes.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/ShipInit.hpp"
#include "port/Enhancements/Retention/Retention.h"
#include "HackShared.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "actor.h"
#include "core1/midichannel.h"
#include "core2/abilityprogress.h"
#include "core2/code_C31A0.h"
#include "lair/jigsawpicture.h"

extern ActorArray* suBaddieActorArray;

typedef struct {
    u8 uid;
    u8 state;
    u8 next_state;
    f32 duration;
    s32 model_index;
    s32 anim_index;
    f32 scale;
} TransitionInfoEntry;
extern TransitionInfoEntry D_8036C150[0x16];

extern s32 print_sCurrentFont;
extern s32 print_sMonospacedModeEnabled;
extern char print_sPreviousBoldLetter;
f32 print_calculateLetterXPos(u8 letter, f32* xPtr, f32* yPtr, f32 arg3);

extern struct {
    s16 track;
    s16 secondaryTrack;
    s16 flags;
} sCore2_9B650CurrentMusic;
extern f32 D_8037C5B0[3];      // the player's position
extern Vec3fArray* D_80363780; // the player model's reference points
}

namespace {

constexpr u8 kPauseMenu2Page = 2; // PAUSE_MENU_2_PAGE

void ApplyNoteSignHooks();
f32 MeasureBoldNameWidth(const char* s);
void ApplyPauseLevelNames();
void ApplyPauseRowVisibility();
void ApplyDialogSuppression();
void ApplyForceAbilitiesUsed();

int sNoteSignActorId = -1;
bool sSuppressBottlesExplainer = false;
const int* sSuppressedDialogs = nullptr;
int sSuppressedDialogCount = 0;
s32 sForcedUsedAbilities = 0;

// Romhacks that have note signs and Bottles explainers don't need them when
// note saving is turned on. Suppress them.
void ApplyNoteSignHooks() {
    const bool noteRetention = CVarGetInteger(CVAR_NOTE_RETENTION, 0);
    const bool active = sNoteSignActorId >= 0 && noteRetention;
    const bool suppressBottles = sSuppressBottlesExplainer && noteRetention;

    COND_HOOK(OnActorSpawn, EVENT_PRIORITY_NORMAL, active, [](IEvent* event) {
        auto* ev = reinterpret_cast<OnActorSpawn*>(event);
        if (ev->actorId == sNoteSignActorId) {
            ev->result = nullptr;
            event->Cancelled = true;
        }
    });

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, suppressBottles, [](IEvent*) {
        if (suBaddieActorArray == nullptr) {
            return;
        }
        Actor* start = suBaddieActorArray->data;
        Actor* end = start + suBaddieActorArray->cnt;
        for (Actor* actor = start; actor < end; actor++) {
            if (actor->marker == nullptr || actor->marker->id != MARKER_B7_TUTORIAL_BOTTLES ||
                actor->actorTypeSpecificField != 8) {
                continue;
            }
            if (actor->partnerActor != nullptr) {
                marker_despawn(actor->partnerActor);
            }
            marker_despawn(actor->marker);
        }
    });
}

// Center bold font in pause menu
f32 MeasureBoldNameWidth(const char* s) {
    const s32 savedSlot = print_sCurrentFont;
    const s32 savedMono = print_sMonospacedModeEnabled;
    const char savedPrev = print_sPreviousBoldLetter;
    print_sCurrentFont = 1;
    print_sMonospacedModeEnabled = 0;
    print_sPreviousBoldLetter = 0;
    f32 x = 0.0f;
    f32 y = 0.0f;
    for (const char* p = s; *p != '\0'; ++p) {
        print_calculateLetterXPos((u8)(unsigned char)*p, &x, &y, 1.05f);
    }
    print_sCurrentFont = savedSlot;
    print_sMonospacedModeEnabled = savedMono;
    print_sPreviousBoldLetter = savedPrev;
    return x;
}

// A ported hack's level names are recentered on the vanilla names' hand-tuned x.
void ApplyPauseLevelNames() {
    COND_HOOK(OnPauseLevelName, EVENT_PRIORITY_NORMAL, RomhackConfig_IsActive(), [](IEvent* event) {
        auto* ev = (OnPauseLevelName*)event;
        const char* romhackName = RomhackConfig_GetLevelName(ev->page);
        if (romhackName == nullptr) {
            return;
        }
        if (RomhackConfig_GetIdentifier() != nullptr) {
            const f32 shift = (MeasureBoldNameWidth((const char*)*ev->name) - MeasureBoldNameWidth(romhackName)) * 0.5f;
            *ev->x += (s32)(shift >= 0.0f ? shift + 0.5f : shift - 0.5f);
        }
        *ev->name = (u8*)romhackName;
    });
}

std::unordered_map<s32, s32> sPauseRowMasks; // by level

// One listener decides every totals row. A mask from HackShared_SetPauseRowsVisible beats the config's hidden rows.
// The hidden jiggy level only applies as the totals open, and the hidden collectible level as a page turns.
void ApplyPauseRowVisibility() {
    COND_VB_SHOULD(VB_PAUSEMENU_ROW_VISIBLE, EVENT_PRIORITY_NORMAL, RomhackConfig_IsActive(), {
        const s32 level = va_arg(args, s32);
        const s32 row = va_arg(args, s32);
        if (const auto mask = sPauseRowMasks.find(level); mask != sPauseRowMasks.end()) {
            *should = (mask->second >> row) & 1;
            return;
        }
        s32 hideCollectibles = RomhackConfig_GetHideCollectiblesLevel();
        s32 hideJiggies = RomhackConfig_GetHideJiggiesLevel();
        if (hideCollectibles < 0 && hideJiggies < 0) {
            return;
        }
        if (hideCollectibles < 0) {
            hideCollectibles = LEVEL_6_LAIR;
        }
        if (hideJiggies < 0) {
            hideJiggies = LEVEL_B_SPIRAL_MOUNTAIN;
        }
        const bool turned = getGameMode() == GAME_MODE_4_PAUSED && D_80383010.menu == kPauseMenu2Page;
        if (level == (turned ? hideCollectibles : LEVEL_6_LAIR)) {
            *should = row != 0 && row != 2;
        } else if (level == (turned ? LEVEL_B_SPIRAL_MOUNTAIN : hideJiggies)) {
            *should = row != 0 && row != 1;
        } else {
            *should = true;
        }
    });
}

// Suppress a caller-supplied set of dialogs
void ApplyDialogSuppression() {
    COND_VB_SHOULD(VB_REFUSE_DIALOG, EVENT_PRIORITY_NORMAL, sSuppressedDialogCount > 0, {
        const s32 textId = va_arg(args, s32);
        for (int i = 0; i < sSuppressedDialogCount; i++) {
            if (sSuppressedDialogs[i] == textId) {
                *should = true;
                break;
            }
        }
    });
}

// Music keeps playing across warps whose endpoints share a group
const WarpMusicGroup* sWarpMusicGroups = nullptr;
int sWarpMusicGroupCount = 0;

bool WarpInMusicGroup(const WarpMusicGroup& group, s32 a, s32 b) {
    bool hasA = false, hasB = false;
    for (int i = 0; i < group.count; i++) {
        hasA = hasA || group.maps[i] == a;
        hasB = hasB || group.maps[i] == b;
    }
    return hasA && hasB;
}

void ApplyWarpMusicGroups() {
    COND_HOOK(OnWarpMusic, EVENT_PRIORITY_NORMAL, sWarpMusicGroupCount > 0, [](IEvent* event) {
        const s32 dest = ((OnWarpMusic*)event)->dest;
        const s32 cur = gsworld_getMap();
        for (int i = 0; i < sWarpMusicGroupCount; i++) {
            if (WarpInMusicGroup(sWarpMusicGroups[i], cur, dest)) {
                musicKeepsPlaying();
                break;
            }
        }
    });
}

const int* sAmbienceSkipMaps = nullptr;
int sAmbienceSkipMapCount = 0;

// midichannel_func_8024AF48 up to its per-map switch
void ApplyAmbienceSkip() {
    COND_VB_SHOULD(VB_AMBIENCE_MAP_UPDATE, EVENT_PRIORITY_NORMAL, sAmbienceSkipMapCount > 0, {
        const s32 map = gsworld_getMap();
        for (int i = 0; i < sAmbienceSkipMapCount; i++) {
            if (sAmbienceSkipMaps[i] == map) {
                player_getPosition_s32(va_arg(args, s32*));
                midichannel_func_8024AAB0();
                *should = false;
                break;
            }
        }
    });
}

const int* sFullChanMaskMaps = nullptr;
int sFullChanMaskMapCount = 0;

bool OnFullChanMaskMap() {
    const s32 map = gsworld_getMap();
    for (int i = 0; i < sFullChanMaskMapCount; i++) {
        if (sFullChanMaskMaps[i] == map) {
            return true;
        }
    }
    return false;
}

void ApplyFullChanMask() {
    COND_HOOK(OnMidiChanMask, EVENT_PRIORITY_NORMAL, sFullChanMaskMapCount > 0, [](IEvent* event) {
        if (OnFullChanMaskMap()) {
            *((OnMidiChanMask*)event)->chanMask = 0xFFFF;
        }
    });

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, sFullChanMaskMapCount > 0, [](IEvent*) {
        if (OnFullChanMaskMap()) {
            musicSlot_stepToChannelMask(0, 0xFFFF, 3.0f);
        }
    });
}

const AmbienceMasks* sAmbienceMasks = nullptr;
int sAmbienceMaskCount = 0;
AmbienceExtra sAmbienceExtra = nullptr;
bool sAmbienceEveryFrame = false;

void SetAmbienceMask() {
    const s32 map = gsworld_getMap();
    for (int i = 0; i < sAmbienceMaskCount; i++) {
        const AmbienceMasks& group = sAmbienceMasks[i];
        for (int j = 0; j < group.count; j++) {
            if (group.maps[j] == map) {
                midichannel_setChanMaskFromWaterState(group.underwater, group.surface);
                return;
            }
        }
    }
}

void ApplyAmbienceTable() {
    COND_VB_SHOULD(VB_AMBIENCE_MAP_UPDATE, EVENT_PRIORITY_NORMAL, sAmbienceMaskCount > 0, {
        if (gsworld_getMap() == MAP_91_FILE_SELECT) {
            return;
        }
        s32* playerPos = va_arg(args, s32*);
        s32* trackId = va_arg(args, s32*); // [main track, second track, main vol, second vol]
        *should = false;
        SetAmbienceMask();
        if (sAmbienceExtra != nullptr) {
            sAmbienceExtra(playerPos, trackId);
        }
    });
    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, sAmbienceEveryFrame, [](IEvent*) { SetAmbienceMask(); });
}

const int* sPickupPointModels = nullptr;
int sPickupPointModelCount = 0;

constexpr f32 kPickupHeight[2] = { 75.0f, 33.0f }; // baModel_80292284's, for a player model it can't see

void ApplyPickupPoints() {
    COND_HOOK(OnModelDraw, EVENT_PRIORITY_NORMAL, sPickupPointModelCount > 0, [](IEvent* event) {
        const int* end = sPickupPointModels + sPickupPointModelCount;
        if (std::find(sPickupPointModels, end, ((OnModelDraw*)event)->modelId) == end || D_80363780 == nullptr) {
            return;
        }
        for (s32 i = 0; i < 2; i++) {
            f32 point[3] = { D_8037C5B0[0], D_8037C5B0[1] + kPickupHeight[i], D_8037C5B0[2] };
            vec3fArray_set_vec3f(D_80363780, i + 1, point);
        }
    });
}

bool sFileSelectGameOver = false;

void ApplyFileSelectGameOver() {
    COND_HOOK(OnGameOverReturnMap, EVENT_PRIORITY_NORMAL, sFileSelectGameOver,
              [](IEvent* event) { *((OnGameOverReturnMap*)event)->map = MAP_91_FILE_SELECT; });
    COND_VB_SHOULD(VB_INTRO_CUTSCENE_SKIPPABLE, EVENT_PRIORITY_NORMAL, sFileSelectGameOver, { *should = true; });
    COND_VB_SHOULD(VB_LAIR_CUTSCENE_SKIPPABLE, EVENT_PRIORITY_NORMAL, sFileSelectGameOver, { *should = true; });
    COND_VB_SHOULD(VB_GAME_OVER_CUTSCENE_SKIPPABLE, EVENT_PRIORITY_NORMAL, sFileSelectGameOver, { *should = true; });
    COND_VB_SHOULD(VB_GAME_OVER_SKIP_BEGIN, EVENT_PRIORITY_NORMAL, sFileSelectGameOver, { *should = true; });
    COND_VB_SHOULD(VB_GAME_OVER_MACHINE_ROOM, EVENT_PRIORITY_NORMAL, sFileSelectGameOver, { *should = false; });
}

bool sVoidOutKeepsLevel = false;

void ApplyVoidOutKeepsLevel() {
    COND_VB_SHOULD(VB_VOID_OUT_RESPAWN_TRANSITION, EVENT_PRIORITY_NORMAL, sVoidOutKeepsLevel, {
        s32 map = va_arg(args, s32);
        s32 exit = va_arg(args, s32);
        transitionToMap((enum map_e)map, exit, 1);
        *should = false;
    });
}

// Mark moves as already used
void ApplyForceAbilitiesUsed() {
    COND_HOOK(OnSaveLoad, EVENT_PRIORITY_NORMAL, sForcedUsedAbilities != 0, [](IEvent*) {
        for (int move = 0; move < 32; move++) {
            if (sForcedUsedAbilities & (1 << move)) {
                ability_setUsed(static_cast<ability_used_e>(move));
            }
        }
    });
}

// Relocated jiggies: vanilla ids retallied under the level that now hosts them
const JiggyRelocation* sJiggyRelocations = nullptr;
int sJiggyRelocationCount = 0;
const int* sJiggyExcluded = nullptr;
int sJiggyExcludedCount = 0;
int sJiggyLevelCap = 0;

bool JiggyRelocated(s32 id) {
    for (int g = 0; g < sJiggyRelocationCount; g++) {
        for (int i = 0; i < sJiggyRelocations[g].count; i++) {
            if (sJiggyRelocations[g].ids[i] == id) {
                return true;
            }
        }
    }
    for (int i = 0; i < sJiggyExcludedCount; i++) {
        if (sJiggyExcluded[i] == id) {
            return true;
        }
    }
    return false;
}

void ApplyJiggyRelocation() {
    COND_HOOK(OnJiggyScoreLevelTotal, EVENT_PRIORITY_NORMAL, sJiggyRelocationCount > 0, [](IEvent* event) {
        auto* ev = (OnJiggyScoreLevelTotal*)event;
        const s32 level = ev->level;
        s32 total = 0;

        // Vanilla groups jiggies into ten-id blocks, one block per level.
        if ((u32)(level - 1) < 0xA) {
            for (s32 id = (level - 1) * 10 + 1; id <= level * 10; id++) {
                if (!JiggyRelocated(id) && jiggyscore_isCollected((enum jiggy_e)id)) {
                    total++;
                }
            }
            for (int g = 0; g < sJiggyRelocationCount; g++) {
                if (sJiggyRelocations[g].toLevel != level) {
                    continue;
                }
                for (int i = 0; i < sJiggyRelocations[g].count; i++) {
                    total += jiggyscore_isCollected((enum jiggy_e)sJiggyRelocations[g].ids[i]) != 0;
                }
            }
        }

        if (sJiggyLevelCap > 0 && total > sJiggyLevelCap) {
            total = sJiggyLevelCap;
        }
        ev->result = total;
        event->Cancelled = true;
    });
}

const PodiumFloor* sPodiumFloors = nullptr;
int sPodiumFloorCount = 0;
bool sPodiumCheckEnabled = false;

bool PlayerOnPodium(Actor* podium) {
    f32 pos[3];
    player_getPosition(pos);
    const f32 dx = pos[0] - podium->position[0];
    const f32 dz = pos[2] - podium->position[2];
    if (sqrtf(dx * dx + dz * dz) > 140.0f) {
        return false;
    }
    for (int i = 0; i < sPodiumFloorCount; i++) {
        if (sPodiumFloors[i].map == gsworld_getMap()) {
            return pos[1] >= sPodiumFloors[i].minY;
        }
    }
    return pos[1] - podium->position[1] >= 38.0f;
}

void ApplyPodiumCheck() {
    COND_VB_SHOULD(VB_JIGSAW_PODIUM_COLLIDE, EVENT_PRIORITY_NORMAL, sPodiumCheckEnabled, {
        ActorMarker* marker = va_arg(args, ActorMarker*);
        *should = PlayerOnPodium(marker_getActor(marker));
    });
}

bool sPuzzleDepositClamp = false;

void ApplyPuzzleDepositClamp() {
    COND_HOOK(OnMapLoadStub, EVENT_PRIORITY_NORMAL, sPuzzleDepositClamp, [](IEvent*) {
        for (s32 i = 0; i < 11; i++) {
            const enum file_progress_e flag = (enum file_progress_e)PICTURE_INFO[i].progress_flag;
            const s32 bits = PICTURE_INFO[i].size_bits;
            const s32 cost = PICTURE_INFO[i].cost;
            if ((u32)cost < fileProgressFlag_getN(flag, bits)) {
                fileProgressFlag_setN(flag, cost, bits);
            }
        }
    });
}

// Map transitions
const TransitionPair* sTransitionPairs = nullptr;
int sTransitionPairCount = 0;
s32 sTransitionFromMap = 0;

const TransitionPair* FindTransitionPair(s32 from, s32 to) {
    for (int i = 0; i < sTransitionPairCount; i++) {
        const TransitionPair& pair = sTransitionPairs[i];
        if ((pair.from == 0 || pair.from == from) && (pair.to == 0 || pair.to == to)) {
            return &pair;
        }
    }
    return nullptr;
}

void ApplyTransitionPairs() {
    D_8036C150[3].state = 7; // TRANSITION_STATE_7_WHITE_IN
    D_8036C150[3].next_state = 0;
    D_8036C150[3].duration = 0.7f;
    D_8036C150[3].model_index = 0;
    D_8036C150[3].scale = 0.0f;
    D_8036C150[12].duration = 0.4f;
    D_8036C150[13].state = 3;      // TRANSITION_STATE_3_BLACK_OUT
    D_8036C150[13].next_state = 1; // TRANSITION_STATE_1_LOADING
    D_8036C150[13].duration = 0.4f;
    D_8036C150[13].model_index = 0;
    D_8036C150[13].scale = 0.0f;

    COND_HOOK(OnMapTransitionOut, EVENT_PRIORITY_NORMAL, sTransitionPairCount > 0, [](IEvent* event) {
        auto* ev = (OnMapTransitionOut*)event;
        sTransitionFromMap = ev->from;
        if (const TransitionPair* pair = FindTransitionPair(ev->from, ev->to)) {
            *ev->index = pair->out;
        }
    });

    // With no out-transition yet (at boot), only rows from any map match
    COND_HOOK(OnMapTransitionIn, EVENT_PRIORITY_NORMAL, sTransitionPairCount > 0, [](IEvent* event) {
        auto* ev = (OnMapTransitionIn*)event;
        if (const TransitionPair* pair = FindTransitionPair(sTransitionFromMap, ev->map)) {
            *ev->index = pair->in;
        }
    });
}

const SpawnRewrite* sSpawnRewrites = nullptr;
int sSpawnRewriteCount = 0;

void ApplySpawnRewrites() {
    COND_HOOK(OnActorNew, EVENT_PRIORITY_NORMAL, sSpawnRewriteCount > 0, [](IEvent* event) {
        auto* ev = (OnActorNew*)event;
        for (int i = 0; i < sSpawnRewriteCount; i++) {
            const SpawnRewrite& rewrite = sSpawnRewrites[i];
            if (rewrite.actorId != ev->info->actorId) {
                continue;
            }
            *ev->flags = (*ev->flags & ~rewrite.clearFlags) | rewrite.setFlags;
            if (rewrite.drawDistance != 0) {
                ev->info->draw_distance = rewrite.drawDistance;
            }
            break;
        }
    });
}

static void ApplyNewGameHooks() {
    COND_VB_SHOULD(VB_GAMESELECT_NEW_GAME_INTRO, EVENT_PRIORITY_NORMAL, RomhackConfig_GetNewGameMap() >= 0, {
        timedFunc_set_3(0.0f, (GenFunction_3)transitionToMap, RomhackConfig_GetNewGameMap(), 0, 1);
        *should = false;
    });
    // ability_hasLearned's load of learnedAbilities is repointed at a word that stays 0xFFFFFFFF
    COND_VB_SHOULD(VB_ABILITY_HAS_LEARNED, EVENT_PRIORITY_NORMAL, RomhackConfig_GetKnowAllMoves() >= 0,
                   { *should = true; });
}

RegisterShipInitFunc noteSignInitFunc(ApplyNoteSignHooks, { CVAR_NOTE_RETENTION });
RegisterShipInitFunc pauseLevelNameInit(ApplyPauseLevelNames, { "BOOT" });
RegisterShipInitFunc pauseRowVisibilityInit(ApplyPauseRowVisibility, { "BOOT" });
RegisterShipInitFunc newGameInit(ApplyNewGameHooks, { "BOOT" });

} // namespace

void HackShared_SetPauseRowsVisible(int level, int rowMask) {
    sPauseRowMasks[level] = rowMask;
}

void HackShared_EnableNoteSignSuppression(int signActorId) {
    sNoteSignActorId = signActorId;
    ApplyNoteSignHooks();
}

void HackShared_EnableBottlesExplainerSuppression() {
    sSuppressBottlesExplainer = true;
    ApplyNoteSignHooks();
}

void HackShared_EnableDialogSuppression(const int* dialogIds, int count) {
    sSuppressedDialogs = dialogIds;
    sSuppressedDialogCount = count;
    ApplyDialogSuppression();
}

void HackShared_EnableFileSelectGameOver() {
    sFileSelectGameOver = true;
    ApplyFileSelectGameOver();
}

void HackShared_EnableVoidOutKeepsLevel() {
    sVoidOutKeepsLevel = true;
    ApplyVoidOutKeepsLevel();
}

void HackShared_EnableForceAbilitiesUsed(const ability_used_e* moves, int count) {
    for (int i = 0; i < count; i++) {
        sForcedUsedAbilities |= (1 << moves[i]);
    }
    ApplyForceAbilitiesUsed();
}

void HackShared_EnableJiggyRelocation(const JiggyRelocation* groups, int groupCount, const int* alsoExcluded,
                                      int excludedCount) {
    sJiggyRelocations = groups;
    sJiggyRelocationCount = groupCount;
    sJiggyExcluded = alsoExcluded;
    sJiggyExcludedCount = excludedCount;
    ApplyJiggyRelocation();
}

void HackShared_SetJiggyLevelCap(int cap) {
    sJiggyLevelCap = cap;
}

void HackShared_EnablePodiumCheck(const PodiumFloor* floors, int count) {
    sPodiumFloors = floors;
    sPodiumFloorCount = count;
    sPodiumCheckEnabled = true;
    ApplyPodiumCheck();
}

void HackShared_EnablePuzzleDepositClamp() {
    sPuzzleDepositClamp = true;
    ApplyPuzzleDepositClamp();
}

void HackShared_EnableWarpMusicGroups(const WarpMusicGroup* groups, int groupCount) {
    sWarpMusicGroups = groups;
    sWarpMusicGroupCount = groupCount;
    ApplyWarpMusicGroups();
}

void HackShared_EnableAmbienceSkip(const int* maps, int count) {
    sAmbienceSkipMaps = maps;
    sAmbienceSkipMapCount = count;
    ApplyAmbienceSkip();
}

void HackShared_EnableFullChanMask(const int* maps, int count) {
    sFullChanMaskMaps = maps;
    sFullChanMaskMapCount = count;
    ApplyFullChanMask();
}

void HackShared_EnableAmbienceTable(const AmbienceMasks* groups, int count, AmbienceExtra extra, bool everyFrame) {
    sAmbienceMasks = groups;
    sAmbienceMaskCount = count;
    sAmbienceExtra = extra;
    sAmbienceEveryFrame = everyFrame;
    ApplyAmbienceTable();
}

void HackShared_UpdateMusicZones(const MusicZone* zones, int count, s32* playerPos, s32* trackId) {
    const s32 map = gsworld_getMap();
    bool onZoneMap = false;
    for (int i = 0; i < count; i++) {
        const MusicZone& zone = zones[i];
        if (zone.map != map) {
            continue;
        }
        onZoneMap = true;
        f32 anchor[3] = { zone.anchor[0], zone.anchor[1], zone.anchor[2] };
        const f32 distance = ml_vec3f_distance(anchor, D_8037C5B0);
        if (distance >= zone.outer) {
            continue;
        }
        if (sCore2_9B650CurrentMusic.secondaryTrack != zone.track) {
            musicTrack_release((enum comusic_e)sCore2_9B650CurrentMusic.secondaryTrack);
            musicTrack_load((enum comusic_e)zone.track);
        }
        sCore2_9B650CurrentMusic.secondaryTrack = (s16)zone.track;
        if (distance < zone.inner) {
            trackId[2] = 0;
            trackId[3] = gcMusic_getDefaultVolumeForTrack((enum comusic_e)zone.track);
            midichannel_func_8024A9EC(0);
        }
        trackId[0] = sCore2_9B650CurrentMusic.track;
        trackId[1] = zone.track;
        return;
    }
    if (onZoneMap) {
        trackId[2] = gcMusic_getDefaultVolumeForTrack((enum comusic_e)sCore2_9B650CurrentMusic.track);
        trackId[3] = 0;
        midichannel_func_8024A9EC(0);
        player_getPosition_s32(playerPos);
    }
}

void HackShared_EnablePickupPoints(const int* models, int count) {
    sPickupPointModels = models;
    sPickupPointModelCount = count;
    ApplyPickupPoints();
}

void HackShared_EnableTransitionPairs(const TransitionPair* pairs, int count) {
    sTransitionPairs = pairs;
    sTransitionPairCount = count;
    ApplyTransitionPairs();
}

void HackShared_EnableSpawnRewrites(const SpawnRewrite* rewrites, int count) {
    sSpawnRewrites = rewrites;
    sSpawnRewriteCount = count;
    ApplySpawnRewrites();
}
