/*
 *  In rando, a collected check doesn't give its vanilla item. It goes in this
 *  queue, which gives what the file placed there once the game would let the
 *  player pause, and marks the check received.
 *
 *  A jiggy's, an empty honeycomb's or a Mumbo token's check is collected by
 *  the game's flag for it. Leaving the file empties the queue.
 *
 *  Each give repeats what the game's pickup does (ba/marker.c, ch/mumbotoken.c,
 *  ch/collectible.c).
 */

#include "ItemQueue.h"

#include <algorithm>
#include <cstring>
#include <deque>

#include <libultraship/bridge/consolevariablebridge.h>
#include <spdlog/fmt/fmt.h>
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/DrawItem/DrawItem.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/Rando/Traps/Traps.h"
#include "port/ShipInit.hpp"
#include "port/UI/Notification.h"
#include "port/UI/cvar_prefixes.h"

#include "functions.h"

extern "C" {
#include "core2/gc/transition.h"

void __baMarker_8028B848(void);
void __baMarker_8028B904(s32 x, s32 y, s32 z, s32 jiggyId);
extern u8 sItemscoreNoteScores[0xE];

void gcparade_beginFinalParade(void);
void progressDialog_showDialogMaskFour(s32 progressFlag);
enum asset_e __chJinjo_getMeetDialogId(enum marker_e marker_id);
}

namespace Rando {
namespace ItemQueue {
constexpr int32_t kStopNSwopItems = 7;
constexpr int32_t kJinjosALevel = 5;
constexpr int32_t kNotesALevel = 100;
constexpr int32_t kQuietFrames = 2;
constexpr f32 kPadNearby = 1200.0f;
static std::deque<RandoCheckId> sQueue;
static std::deque<s32> sPendingJigs;
static std::deque<RandoItemId> sSpawnedTraps;
static int32_t sQuietFrames;
static int32_t sReceivedCounts[RI_MAX];

int32_t GetReceivedCount(RandoItemType randoItemType, int32_t levelId) {
    int32_t count = 0;
    for (int32_t id = RI_UNKNOWN + 1; id < RI_MAX; id++) {
        if (StaticData::Items[id].randoItemType == randoItemType && StaticData::Items[id].levelId == levelId) {
            count += sReceivedCounts[id];
        }
    }
    return count;
}

int32_t GetReceivedCount(RandoItemId randoItemId) {
    return sReceivedCounts[randoItemId];
}

bool IsEligible(const RandoSaveData& rando, RandoCheckId randoCheckId) {
    const StaticData::RandoStaticCheck& check = StaticData::Checks[randoCheckId];
    switch (check.randoCheckType) {
        case RCTYPE_JIGGY:
            return jiggyscore_isCollected((enum jiggy_e)check.flag);
        case RCTYPE_EMPTY_HONEYCOMB:
            return honeycombscore_get((enum honeycomb_e)check.flag);
        case RCTYPE_MUMBO_TOKEN:
            return mumboscore_get((enum mumbotoken_e)check.flag);
        default:
            return rando.randoSaveChecks[randoCheckId].eligible;
    }
}

bool IsEligible(RandoCheckId randoCheckId) {
    return IsEligible(*SaveData(), randoCheckId);
}

void AddCheck(RandoCheckId randoCheckId) {
    const RandoSaveCheck& check = RANDO_SAVE_CHECKS[randoCheckId];
    if (check.randoItemId == RI_UNKNOWN || check.received ||
        std::find(sQueue.begin(), sQueue.end(), randoCheckId) != sQueue.end()) {
        return;
    }
    sQueue.push_back(randoCheckId);
}

void AddTrap(RandoItemId randoItemId) {
    sSpawnedTraps.push_back(randoItemId);
}

void RequeueMissedItems() {
    sQueue.clear();
    sPendingJigs.clear();
    sSpawnedTraps.clear();
    std::fill(std::begin(sReceivedCounts), std::end(sReceivedCounts), 0);
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const RandoSaveCheck& check = RANDO_SAVE_CHECKS[id];
        if (check.randoItemId == RI_UNKNOWN) {
            continue;
        }
        if (check.received) {
            sReceivedCounts[check.randoItemId]++;
        } else if (IsEligible((RandoCheckId)id)) {
            sQueue.push_back((RandoCheckId)id);
        }
    }
}

static void SetSpotCollected(RandoCheckId randoCheckId, bool collected) {
    const StaticData::RandoStaticCheck& check = StaticData::Checks[randoCheckId];
    switch (check.randoCheckType) {
        case RCTYPE_JIGGY:
            jiggyscore_setCollected(check.flag, collected);
            break;
        case RCTYPE_EMPTY_HONEYCOMB:
            honeycombscore_set((enum honeycomb_e)check.flag, collected);
            break;
        case RCTYPE_MUMBO_TOKEN:
            mumboscore_set((enum mumbotoken_e)check.flag, collected);
            break;
        default:
            RANDO_SAVE_CHECKS[randoCheckId].eligible = collected;
            break;
    }
}

void SetCollected(RandoCheckId randoCheckId, bool collected) {
    if (!IsPlaced(randoCheckId)) {
        return;
    }
    SetSpotCollected(randoCheckId, collected);
    if (collected) {
        AddCheck(randoCheckId);
    }
}

static uintptr_t PackCoordinate(f32 value) {
    const s16 coordinate = (s16)value;
    u32 packed = 0;
    std::memcpy(&packed, &coordinate, sizeof(coordinate));
    return packed;
}

static void PlayPadAppears(enum actor_e pad) {
    f32 position[3];
    f32 distance;
    player_getPosition(position);
    if (actorArray_findClosestActorFromActorId(position, pad, -1, &distance) != nullptr && distance < kPadNearby) {
        gcsfx_playWithPitch(SFX_113_PAD_APPEARS, 0.9f, 32000);
    }
}

static void GiveAbility(enum ability_e ability) {
    player_unlockAbility(ability);
    for (const auto& [lesson, other] : Logic::kTaughtWith) {
        if (lesson == ability) {
            player_unlockAbility(other);
        }
    }
    switch (ability) {
        case ABILITY_6_EGGS:
            item_adjustByDiffWithHud(ITEM_D_EGGS, 50);
            break;
        case ABILITY_9_FLIGHT:
            item_adjustByDiffWithHud(ITEM_F_RED_FEATHER, 25);
            PlayPadAppears(ACTOR_E4_FLIGHT_PAD);
            break;
        case ABILITY_D_SHOCK_JUMP:
            PlayPadAppears(ACTOR_B_SHOCKSPRING_PAD);
            break;
        case ABILITY_12_WONDERWING:
            item_adjustByDiffWithHud(ITEM_10_GOLD_FEATHER, 5);
            break;
        default:
            break;
    }
}

static void GiveNote(const StaticData::RandoStaticItem& item) {
    if (item.levelId == level_get()) {
        item_inc(ITEM_C_NOTE);
    } else {
        code_73640_printItemCount(ITEM_C_NOTE);
        if (++sItemscoreNoteScores[item.levelId] == kNotesALevel) {
            coMusicPlayer_playMusic(COMUSIC_36_100TH_NOTE_COLLECTED, 20000);
            item_inc(ITEM_16_LIFE);
            return;
        }
    }
    if (sItemscoreNoteScores[item.levelId] < kNotesALevel) {
        coMusicPlayer_playMusic(COMUSIC_9_NOTE_COLLECTED, 16000);
    }
}

static void GiveJinjo(const StaticData::RandoStaticItem& item) {
    const bool isFifth = GetReceivedCount(RITYPE_JINJO, item.levelId) == kJinjosALevel;
    if (!fileProgressFlag_get(FILEPROG_E_JINJO_TEXT)) {
        gcdialog_showDialog(__chJinjo_getMeetDialogId((enum marker_e)(MARKER_5A_JINJO_BLUE + item.param)), 4, nullptr,
                            nullptr, nullptr, nullptr);
        fileProgressFlag_set(FILEPROG_E_JINJO_TEXT, 1);
    }
    coMusicPlayer_playMusic(isFifth ? COMUSIC_30_5TH_JINJO_COLLECTED : COMUSIC_A_JINJO_COLLECTED, 28000);
    if (item.levelId == level_get()) {
        item_adjustByDiffWithHud(ITEM_12_JINJOS, 1 << item.param);
    }
    if (isFifth) {
        jiggyscore_setCollected(10 * item.levelId - 9, true);
    }
}

static void GiveStopNSwopItem(RandoItemType randoItemType) {
    const int32_t eggs = GetReceivedCount(RITYPE_SNS_EGG, 0);
    comusic_playTrack(COMUSIC_88_BIG_SNS_FANFARE);
    if (randoItemType == RITYPE_ICE_KEY) {
        func_80324DBC(2.5f, ASSET_DB5_DIALOG_ICE_KEY_TEXT, 0x20, 0, 0, 0, 0);
    } else if (eggs < 3) {
        func_80324DBC(2.5f, (enum asset_e)(ASSET_DB3_DIALOG_SNS_EGG_1_TEXT + eggs - 1), 0x20, 0, 0, 0, 0);
    }
    if (RANDO_SAVE_OPTIONS[RO_GAME_MODE] == RO_GAME_MODE_STOP_N_SWOP_HUNT &&
        eggs + GetReceivedCount(RITYPE_ICE_KEY, 0) == kStopNSwopItems) {
        gcparade_beginFinalParade();
    }
}

static void GiveItem(RandoCheckId randoCheckId) {
    const StaticData::RandoStaticCheck& check = StaticData::Checks[randoCheckId];
    const StaticData::RandoStaticItem& item = StaticData::Items[RANDO_SAVE_CHECKS[randoCheckId].randoItemId];
    sReceivedCounts[item.randoItemId]++;
    switch (item.randoItemType) {
        case RITYPE_JIGGY:
            item_adjustByDiffWithoutHud(ITEM_26_JIGGY_TOTAL, 1);
            sPendingJigs.push_back(check.randoCheckType == RCTYPE_JIGGY ? check.flag : 0);
            break;
        case RITYPE_EMPTY_HONEYCOMB:
            coMusicPlayer_playMusic(COMUSIC_17_EMPTY_HONEYCOMB_COLLECTED, 28000);
            timedFunc_set_1(2.0f, (GenFunction_1)progressDialog_showDialogMaskZero, FILEPROG_B_EMPTY_HONEYCOMB_TEXT);
            item_inc(ITEM_13_EMPTY_HONEYCOMB);
            if (item_getCount(ITEM_13_EMPTY_HONEYCOMB) >= 6) {
                gcpausemenu_80314AC8(0);
            }
            break;
        case RITYPE_MUMBO_TOKEN:
            func_8030E760((enum sfx_e)0x401, 1.0f, 0x7fff);
            timedFunc_set_1(0.75f, (GenFunction_1)progressDialog_showDialogMaskZero, FILEPROG_4_MUMBO_TOKEN_TEXT);
            item_inc(ITEM_1C_MUMBO_TOKEN);
            break;
        case RITYPE_ABILITY:
            GiveAbility((enum ability_e)item.param);
            break;
        case RITYPE_JINJO:
            GiveJinjo(item);
            break;
        case RITYPE_MUSIC_NOTE:
            GiveNote(item);
            break;
        case RITYPE_BLUE_EGG:
            coMusicPlayer_playMusic(COMUSIC_C_EGG_COLLECTED, 32000);
            timedFunc_set_1(0.75f, (GenFunction_1)progressDialog_showDialogMaskZero, FILEPROG_5_BLUE_EGG_TEXT);
            item_inc(ITEM_D_EGGS);
            break;
        case RITYPE_HONEYCOMB:
            coMusicPlayer_playMusic(COMUSIC_16_HONEYCOMB_COLLECTED, 28000);
            timedFunc_set_1(0.75f, (GenFunction_1)progressDialog_showDialogMaskZero, FILEPROG_A_HONEYCOMB_TEXT);
            item_inc(ITEM_14_HEALTH);
            break;
        case RITYPE_EXTRA_LIFE:
            coMusicPlayer_playMusic(COMUSIC_15_EXTRA_LIFE_COLLECTED, 0x7FFF);
            timedFunc_set_1(1.5f, (GenFunction_1)progressDialog_showDialogMaskFour, FILEPROG_C_EXTRA_LIFE_TEXT);
            item_inc(ITEM_16_LIFE);
            break;
        case RITYPE_SNS_EGG:
        case RITYPE_ICE_KEY:
            GiveStopNSwopItem(item.randoItemType);
            break;
        default:
            break;
    }
    PlayItemVoice(item.randoItemId);
    if (IsShuffled(randoCheckId) && CVarGetInteger(CVAR_RANDOMIZER_SETTING("RandoNotifications"), 1)) {
        Notification::Emit({ .message = "You collected",
                             .suffix = fmt::format("{}{}{}", item.article, *item.article ? " " : "", item.name) });
    }
}

static bool CanGive() {
    return getGameMode() == GAME_MODE_3_NORMAL && func_8028F070() && !gctransition_8030BDC0() && level_get() != 0 &&
           gcpausemenu_80314B00() && !player_isDead() && !volatileFlag_get(VOLATILE_FLAG_1F_IN_CHARACTER_PARADE);
}

static bool CanJig() {
    return sQuietFrames == kQuietFrames && bs_getState() != BS_44_JIG_JIGGY && bs_getState() != BS_34_JIG_NOTEDOOR &&
           !baflag_isTrue(BA_FLAG_7_TOUCHING_JIGGY);
}

static void StartJig(s32 jiggyId) {
    f32 position[3];
    player_getPosition(position);
    if (jiggyscore_total() < 3) {
        __baMarker_8028B848();
    }
    SPAWNQUEUE_ADD_4(__baMarker_8028B904, PackCoordinate(position[0]), PackCoordinate(position[1]),
                     PackCoordinate(position[2]), jiggyId);
}

static void GiveNext() {
    const RandoCheckId randoCheckId = sQueue.front();
    const RandoItemId randoItemId = RANDO_SAVE_CHECKS[randoCheckId].randoItemId;
    const RandoItemType randoItemType = StaticData::Items[randoItemId].randoItemType;
    const RandoCheckType randoCheckType = StaticData::Checks[randoCheckId].randoCheckType;
    const bool waitsForTalk = randoItemType == RITYPE_TRAP || randoItemType == RITYPE_SNS_EGG ||
                              randoItemType == RITYPE_ICE_KEY || randoCheckType == RCTYPE_MOLEHILL;
    if ((waitsForTalk && sQuietFrames < kQuietFrames) ||
        (randoItemType == RITYPE_TRAP && !Traps::Spring(randoItemId))) {
        std::rotate(sQueue.begin(), sQueue.begin() + 1, sQueue.end());
        return;
    }
    sQueue.pop_front();
    RANDO_SAVE_CHECKS[randoCheckId].received = true;
    GiveItem(randoCheckId);
}

static void Process() {
    if (!CanGive()) {
        sQuietFrames = 0;
        return;
    }
    sQuietFrames = gcdialog_hasCurrentTextId() ? 0 : std::min(sQuietFrames + 1, kQuietFrames);
    if (!sSpawnedTraps.empty() && sQuietFrames == kQuietFrames && Traps::Spring(sSpawnedTraps.front())) {
        sSpawnedTraps.pop_front();
    }
    if (!sQueue.empty()) {
        GiveNext();
    }
    if (!sPendingJigs.empty() && CanJig()) {
        StartJig(sPendingJigs.front());
        sPendingJigs.pop_front();
    }
}

static RandoCheckType GetCheckType(int32_t kind) {
    switch (kind) {
        case ANCHOR_COLLECTIBLE_JIGGY:
            return RCTYPE_JIGGY;
        case ANCHOR_COLLECTIBLE_HONEYCOMB:
            return RCTYPE_EMPTY_HONEYCOMB;
        case ANCHOR_COLLECTIBLE_MUMBO:
            return RCTYPE_MUMBO_TOKEN;
        default:
            return RCTYPE_UNKNOWN;
    }
}

static void RegisterItemQueue_Init() {
    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) { Process(); });

    COND_HOOK(OnCollectibleScoreSet, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnCollectibleScoreSet*)event;
        if (ev->value) {
            AddCheck(StaticData::GetCheckByFlag(GetCheckType(ev->kind), ev->id));
        }
    });

    COND_HOOK(OnSaveLoad, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) { RequeueMissedItems(); });
}

static RegisterShipInitFunc initFunc(RegisterItemQueue_Init, { "IS_RANDO" });

} // namespace ItemQueue

} // namespace Rando
