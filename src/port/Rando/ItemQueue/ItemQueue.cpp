/*
 *  In rando, a collected check doesn't give its vanilla item. It goes in this
 *  queue, which gives what the file placed there once the game would let the
 *  player pause, and marks the check received.
 *
 *  A jiggy's, an empty honeycomb's, a Mumbo token's or a payment to Mumbo's
 *  check is collected by the game's flag for it. Leaving the file empties the
 *  queue.
 *
 *  A teammate's check (Anchor) is given quietly: no jig, texts or fanfare. A
 *  trap stays with whoever took it. A check this player collects is sent to
 *  teammates even when its item was already received. The Save Editor can
 *  un-collect a check and leave its item.
 *
 *  Taking the team's save makes the file's checks the team's. A check the team
 *  doesn't have is un-collected, and what it gave is taken back, except eggs,
 *  feathers, health and lives. The game recounts empty honeycombs from the
 *  level totals (Collectible.cpp). A level's Jinjo jiggy has no spot, and
 *  stays collected while the file has the level's five Jinjos.
 *
 *  A trap is announced as it's collected, even if it has to wait to spring
 *  (Traps/Traps.cpp). One from outside waits in the save.
 *
 *  AddItem gives an item from outside the file's checks. Each has an index,
 *  and only the next one is taken, so nothing is given twice. The save keeps
 *  the next index.
 *
 *  Each give repeats what the game's pickup does (ba/marker.c, ch/mumbotoken.c,
 *  ch/collectible.c). A rando file starts past the pickups' first-time texts
 *  (MiscBehavior/NewFile.cpp).
 *
 *  A cheat code found away from Cheato shows his reminder of the code
 *  (ShuffleBehavior/Cheato.cpp). At a Cheato, he has just said it.
 */

#include "ItemQueue.h"

#include <algorithm>
#include <cstring>
#include <deque>
#include <utility>

#include <libultraship/bridge/consolevariablebridge.h>
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/DrawItem/DrawItem.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Rando.h"
#include "port/Rando/ShuffleBehavior/Spots.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/Rando/Traps/Traps.h"
#include "port/ShipInit.hpp"
#include "port/UI/Notification.h"
#include "port/UI/cvar_prefixes.h"

#include "functions.h"

extern "C" {
#include "core2/gc/transition.h"

void __baMarker_8028B904(s32 x, s32 y, s32 z, s32 jiggyId);
extern u8 sItemscoreNoteScores[0xE];

void gcparade_beginFinalParade(void);
}

namespace Rando {
namespace ItemQueue {
constexpr int32_t kStopNSwopItems = 7;
constexpr int32_t kJinjosALevel = 5;
constexpr int32_t kQuietFrames = 2;
constexpr f32 kPadNearby = 1200.0f;

struct Entry {
    RandoCheckId randoCheckId;
    bool isQuiet;
    RandoItemId outsideItem = RI_UNKNOWN;
    int32_t index = 0;
    bool isAnnounced = false;
    bool isFromStart = false;
};

static std::deque<Entry> sQueue;
static std::deque<s32> sPendingJigs;
static int32_t sQuietFrames;
static int32_t sReceivedCounts[RI_MAX];
static int32_t sNextItemIndex;
static const RandoSaveData* sOwner;
static bool sIsAdopting;
static bool sIsGiving;
static bool sIsQuiet;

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
        case RCTYPE_MUMBO_PAYMENT:
        case RCTYPE_CHEATO_REWARD:
            return fileProgressFlag_get((enum file_progress_e)check.flag);
        default:
            return rando.randoSaveChecks[randoCheckId].eligible;
    }
}

bool IsEligible(RandoCheckId randoCheckId) {
    return IsEligible(*SaveData(), randoCheckId);
}

static bool IsQueued(RandoCheckId randoCheckId) {
    return std::any_of(sQueue.begin(), sQueue.end(),
                       [randoCheckId](const Entry& entry) { return entry.randoCheckId == randoCheckId; });
}

void AddCheck(RandoCheckId randoCheckId) {
    const RandoSaveCheck& check = RANDO_SAVE_CHECKS[randoCheckId];
    if (check.randoItemId == RI_UNKNOWN || IsQueued(randoCheckId)) {
        return;
    }
    if (!check.received) {
        sQueue.push_back({ randoCheckId, false });
    }
    if (!sIsAdopting) {
        CALL_EVENT(OnRandoCheckCollected, randoCheckId);
    }
}

bool AddItem(RandoItemId randoItemId, int32_t index) {
    if (!IS_RANDO || index != sNextItemIndex) {
        return false;
    }
    sQueue.push_back({ RC_UNKNOWN, false, randoItemId, index });
    sNextItemIndex++;
    return true;
}

int32_t GetNextItemIndex() {
    return sNextItemIndex;
}

void AddTrap(RandoItemId randoItemId) {
    SaveData()->pendingTraps[randoItemId]++;
}

void RequeueMissedItems() {
    const std::deque<Entry> waiting = std::exchange(sQueue, {});
    sPendingJigs.clear();
    std::fill(std::begin(sReceivedCounts), std::end(sReceivedCounts), 0);
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const RandoSaveCheck& check = RANDO_SAVE_CHECKS[id];
        if (check.randoItemId == RI_UNKNOWN) {
            continue;
        }
        if (check.received) {
            sReceivedCounts[check.randoItemId]++;
        } else if (IsEligible((RandoCheckId)id)) {
            const auto queued = std::find_if(waiting.begin(), waiting.end(),
                                             [id](const Entry& entry) { return entry.randoCheckId == id; });
            sQueue.push_back(queued != waiting.end() ? *queued : Entry{ (RandoCheckId)id, false });
        }
    }
    sNextItemIndex = SaveData()->nextOutsideIndex;
    for (int32_t id = RI_UNKNOWN + 1; id < RI_MAX; id++) {
        sReceivedCounts[id] += SaveData()->outsideItems[id];
    }
    for (const Entry& entry : waiting) {
        if (entry.randoCheckId == RC_UNKNOWN && entry.index == sNextItemIndex) {
            sQueue.push_back(entry);
            sNextItemIndex++;
        }
    }
}

static bool IsTrap(RandoCheckId randoCheckId) {
    return StaticData::Items[RANDO_SAVE_CHECKS[randoCheckId].randoItemId].randoItemType == RITYPE_TRAP;
}

static void SkipTrap(RandoCheckId randoCheckId) {
    RandoSaveCheck& saved = RANDO_SAVE_CHECKS[randoCheckId];
    saved.received = true;
    sReceivedCounts[saved.randoItemId]++;
}

static bool HasGameFlag(RandoCheckType randoCheckType) {
    return randoCheckType == RCTYPE_JIGGY || randoCheckType == RCTYPE_EMPTY_HONEYCOMB ||
           randoCheckType == RCTYPE_MUMBO_TOKEN || randoCheckType == RCTYPE_MUMBO_PAYMENT ||
           randoCheckType == RCTYPE_CHEATO_REWARD;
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
        case RCTYPE_MUMBO_PAYMENT:
        case RCTYPE_CHEATO_REWARD:
            fileProgressFlag_set((enum file_progress_e)check.flag, collected);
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

static void AdoptItem(RandoCheckId randoCheckId, bool isFromStart) {
    if (RANDO_SAVE_CHECKS[randoCheckId].received || IsQueued(randoCheckId)) {
        return;
    }
    if (IsTrap(randoCheckId)) {
        SkipTrap(randoCheckId);
    } else {
        sQueue.push_back({ .randoCheckId = randoCheckId, .isQuiet = true, .isFromStart = isFromStart });
    }
}

void AdoptCheck(RandoCheckId randoCheckId, bool isFromStart) {
    if (!IsPlaced(randoCheckId)) {
        return;
    }
    AdoptItem(randoCheckId, isFromStart);
    sIsAdopting = true;
    SetSpotCollected(randoCheckId, true);
    sIsAdopting = false;
}

bool IsGiving() {
    return sIsGiving;
}

bool IsGivingQuietly() {
    return sIsGiving && sIsQuiet;
}

std::vector<uint8_t> GetTeamChecks() {
    std::vector<uint8_t> collected((RC_MAX + 7) / 8, 0);
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        if (IsPlaced((RandoCheckId)id)) {
            collected[id / 8] |= (uint8_t)(IsEligible((RandoCheckId)id) << (id % 8));
        }
    }
    return collected;
}

static void TakeItems(const Logic::State& taken) {
    const enum level_e level = level_get();
    const uint32_t kept = (uint32_t)Logic::GetReceivedState(*SaveData()).abilities.to_ulong();
    item_adjustByDiffWithoutHud(ITEM_26_JIGGY_TOTAL, -taken.jiggies);
    item_adjustByDiffWithoutHud(ITEM_1C_MUMBO_TOKEN, -taken.tokens);
    ability_setAllLearned(ability_getAllLearned() & ~((uint32_t)taken.abilities.to_ulong() & ~kept));
    if (taken.jiggies != 0) {
        sPendingJigs.clear();
    }
    if (taken.jinjos[level] != 0) {
        item_adjustByDiffWithoutHud(ITEM_12_JINJOS, GetOwnedJinjos(level) - item_getCount(ITEM_12_JINJOS));
    }
    if (taken.notes != 0) {
        for (size_t id = 0; id < std::size(sItemscoreNoteScores); id++) {
            const int32_t notes =
                GetReceivedCount(RITYPE_MUSIC_NOTE, (int32_t)id) * Logic::GetNotesPerItem(RANDO_SAVE_OPTIONS);
            sItemscoreNoteScores[id] = (u8)std::min(notes, Logic::kNotesALevel);
        }
        item_adjustByDiffWithoutHud(ITEM_C_NOTE, sItemscoreNoteScores[level] - item_getCount(ITEM_C_NOTE));
    }
}

static RandoCheckId GetJinjoReward(int32_t levelId) {
    return levelId != LEVEL_6_LAIR ? StaticData::GetCheckByFlag(RCTYPE_JIGGY, 10 * levelId - 9) : RC_UNKNOWN;
}

void SetTeamChecks(const std::vector<uint8_t>& collected) {
    Logic::State taken;
    bool hasTaken = false;
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const RandoCheckId randoCheckId = (RandoCheckId)id;
        if (!IsPlaced(randoCheckId) || (size_t)id / 8 >= collected.size()) {
            continue;
        }
        RandoSaveCheck& saved = RANDO_SAVE_CHECKS[id];
        if (!HasGameFlag(StaticData::Checks[id].randoCheckType)) {
            saved.eligible = collected[id / 8] >> (id % 8) & 1;
        }
        if (IsEligible(randoCheckId)) {
            AdoptItem(randoCheckId, false);
            continue;
        }
        std::erase_if(sQueue, [randoCheckId](const Entry& entry) { return entry.randoCheckId == randoCheckId; });
        if (saved.received) {
            saved.received = false;
            sReceivedCounts[saved.randoItemId]--;
            Logic::Collect(taken, saved.randoItemId);
            hasTaken = true;
        }
    }
    if (hasTaken) {
        TakeItems(taken);
    }
    for (int32_t levelId = LEVEL_1_MUMBOS_MOUNTAIN; levelId <= LEVEL_A_MAD_MONSTER_MANSION; levelId++) {
        const RandoCheckId jiggy = GetJinjoReward(levelId);
        if (GetReceivedCount(RITYPE_JINJO, levelId) == kJinjosALevel && !IsEligible(jiggy)) {
            AdoptCheck(jiggy);
        }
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
    // A save holds 7 bits of notes per level, so a bundle past 100 would wrap on reload.
    const int32_t held = item.levelId == level_get() ? item_getCount(ITEM_C_NOTE) : sItemscoreNoteScores[item.levelId];
    const int32_t count = std::min(Logic::GetNotesPerItem(RANDO_SAVE_OPTIONS), Logic::kNotesALevel - held);
    if (count <= 0) {
        return;
    }
    if (item.levelId == level_get()) {
        item_adjustByDiffWithHud(ITEM_C_NOTE, count);
    } else {
        code_73640_printItemCount(ITEM_C_NOTE);
        sItemscoreNoteScores[item.levelId] += count;
        if (sItemscoreNoteScores[item.levelId] == Logic::kNotesALevel) {
            coMusicPlayer_playMusic(COMUSIC_36_100TH_NOTE_COLLECTED, 20000);
            item_inc(ITEM_16_LIFE);
            return;
        }
    }
    if (sItemscoreNoteScores[item.levelId] < Logic::kNotesALevel) {
        coMusicPlayer_playMusic(COMUSIC_9_NOTE_COLLECTED, 16000);
    }
}

static void GiveJinjo(const StaticData::RandoStaticItem& item) {
    const bool isFifth = GetReceivedCount(RITYPE_JINJO, item.levelId) == kJinjosALevel;
    coMusicPlayer_playMusic(isFifth ? COMUSIC_30_5TH_JINJO_COLLECTED : COMUSIC_A_JINJO_COLLECTED, 28000);
    if (item.levelId == level_get()) {
        item_adjustByDiffWithHud(ITEM_12_JINJOS, 1 << item.param);
    }
    if (isFifth) {
        const RandoCheckId jiggy = GetJinjoReward(item.levelId);
        if (sIsQuiet) {
            AdoptCheck(jiggy);
        } else {
            SetCollected(jiggy, true);
        }
    }
}

bool IsGoalReached() {
    if (RANDO_SAVE_OPTIONS[RO_GAME_MODE] == RO_GAME_MODE_STOP_N_SWOP_HUNT) {
        return GetReceivedCount(RITYPE_SNS_EGG, 0) + GetReceivedCount(RITYPE_ICE_KEY, 0) == kStopNSwopItems;
    }
    return fileProgressFlag_get(FILEPROG_FC_DEFEAT_GRUNTY);
}

static void GiveStopNSwopItem(RandoItemType randoItemType) {
    const int32_t eggs = GetReceivedCount(RITYPE_SNS_EGG, 0);
    if (!sIsQuiet) {
        comusic_playTrack(COMUSIC_88_BIG_SNS_FANFARE);
        if (randoItemType == RITYPE_ICE_KEY) {
            func_80324DBC(2.5f, ASSET_DB5_DIALOG_ICE_KEY_TEXT, 0x20, 0, 0, 0, 0);
        } else if (eggs < 3) {
            func_80324DBC(2.5f, (enum asset_e)(ASSET_DB3_DIALOG_SNS_EGG_1_TEXT + eggs - 1), 0x20, 0, 0, 0, 0);
        }
    }
    if (RANDO_SAVE_OPTIONS[RO_GAME_MODE] == RO_GAME_MODE_STOP_N_SWOP_HUNT && IsGoalReached()) {
        gcparade_beginFinalParade();
        CALL_EVENT(OnRandoGoalReached);
    }
}

static void NotifyItem(RandoCheckId randoCheckId, RandoItemId randoItemId, bool isBlocked, bool isFromStart) {
    const bool isOutside = randoCheckId == RC_UNKNOWN;
    const bool isFromJinjos = !isOutside && RANDO_SAVE_OPTIONS[RO_SHUFFLE_JINJOS] &&
                              randoCheckId == GetJinjoReward(StaticData::Checks[randoCheckId].levelId);
    if ((sIsQuiet && !isFromStart) || (!isOutside && !isFromJinjos && !IsShuffled(randoCheckId)) ||
        !CVarGetInteger(CVAR_RANDOMIZER_SETTING("RandoNotifications"), 1)) {
        return;
    }
    const std::string label = GetLabelText(randoCheckId, randoItemId);
    const char* taken = isOutside ? "You received" : isFromJinjos ? "All five Jinjos gave you" : "You collected";
    Notification::Emit({ .message = isBlocked ? "Wonderwing blocked" : taken,
                         .suffix = label.empty() ? StaticData::GetNameWithArticle(randoItemId) : label });
}

static void GiveItem(RandoCheckId randoCheckId, RandoItemId randoItemId) {
    const StaticData::RandoStaticCheck& check = StaticData::Checks[randoCheckId];
    const StaticData::RandoStaticItem& item = StaticData::Items[randoItemId];
    sReceivedCounts[item.randoItemId]++;
    switch (item.randoItemType) {
        case RITYPE_JIGGY: {
            item_adjustByDiffWithoutHud(ITEM_26_JIGGY_TOTAL, 1);
            if (sIsQuiet) {
                const s32 diff = jiggyscore_leveltotal(level_get()) - item_getCount(ITEM_E_JIGGY);
                if (diff != 0) {
                    item_adjustByDiffWithHud(ITEM_E_JIGGY, diff);
                } else {
                    code_73640_printItemCount(ITEM_E_JIGGY);
                }
                break;
            }
            sPendingJigs.push_back(check.randoCheckType == RCTYPE_JIGGY ? check.flag : 0);
            break;
        }
        case RITYPE_EMPTY_HONEYCOMB:
            coMusicPlayer_playMusic(COMUSIC_17_EMPTY_HONEYCOMB_COLLECTED, 28000);
            item_inc(ITEM_13_EMPTY_HONEYCOMB);
            if (item_getCount(ITEM_13_EMPTY_HONEYCOMB) >= 6) {
                gcpausemenu_80314AC8(0);
            }
            break;
        case RITYPE_MUMBO_TOKEN:
            func_8030E760((enum sfx_e)0x401, 1.0f, 0x7fff);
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
            item_inc(ITEM_D_EGGS);
            break;
        case RITYPE_HONEYCOMB:
            coMusicPlayer_playMusic(COMUSIC_16_HONEYCOMB_COLLECTED, 28000);
            item_inc(ITEM_14_HEALTH);
            break;
        case RITYPE_EXTRA_LIFE:
            coMusicPlayer_playMusic(COMUSIC_15_EXTRA_LIFE_COLLECTED, 0x7FFF);
            item_inc(ITEM_16_LIFE);
            break;
        case RITYPE_SNS_EGG:
        case RITYPE_ICE_KEY:
            GiveStopNSwopItem(item.randoItemType);
            break;
        case RITYPE_CHEAT:
            if (check.randoCheckType != RCTYPE_CHEATO_REWARD && !sIsQuiet) {
                ShowCheatReminder(item.randoItemId);
            }
            break;
        case RITYPE_AP_ITEM:
            coMusicPlayer_playMusic(COMUSIC_2B_DING_B, 28000);
            break;
        default:
            break;
    }
    PlayItemVoice(item.randoItemId);
}

static bool CanGive() {
    return getGameMode() == GAME_MODE_3_NORMAL && func_8028F070() && !gctransition_8030BDC0() && level_get() != 0 &&
           gcpausemenu_80314B00() && !player_isDead() && !volatileFlag_get(VOLATILE_FLAG_1F_IN_CHARACTER_PARADE);
}

static bool CanJig() {
    return bs_getState() != BS_44_JIG_JIGGY && bs_getState() != BS_34_JIG_NOTEDOOR &&
           !baflag_isTrue(BA_FLAG_7_TOUCHING_JIGGY);
}

static void StartJig(s32 jiggyId) {
    f32 position[3];
    player_getPosition(position);
    SPAWNQUEUE_ADD_4(__baMarker_8028B904, PackCoordinate(position[0]), PackCoordinate(position[1]),
                     PackCoordinate(position[2]), jiggyId);
}

static void GiveNext() {
    const Entry entry = sQueue.front();
    const RandoCheckId randoCheckId = entry.randoCheckId;
    const bool isOutside = randoCheckId == RC_UNKNOWN;
    const RandoItemId randoItemId = isOutside ? entry.outsideItem : RANDO_SAVE_CHECKS[randoCheckId].randoItemId;
    const RandoItemType randoItemType = StaticData::Items[randoItemId].randoItemType;
    const RandoCheckType randoCheckType = StaticData::Checks[randoCheckId].randoCheckType;
    sIsQuiet = entry.isQuiet;
    const bool isOutOfTurn = isOutside && entry.index != SaveData()->nextOutsideIndex;
    const bool isTrap = randoItemType == RITYPE_TRAP;
    const bool waitsForTalk = randoItemType == RITYPE_SNS_EGG || randoItemType == RITYPE_ICE_KEY ||
                              randoCheckType == RCTYPE_MOLEHILL || randoCheckType == RCTYPE_CHEATO_REWARD;
    if (isOutOfTurn || (waitsForTalk && sQuietFrames < kQuietFrames)) {
        std::rotate(sQueue.begin(), sQueue.begin() + 1, sQueue.end());
        return;
    }
    const bool isWaiting = isTrap && (sQuietFrames < kQuietFrames || !Traps::Spring(randoItemId));
    if (!entry.isAnnounced) {
        NotifyItem(randoCheckId, randoItemId, isTrap && !isWaiting && Traps::IsBlocked(), entry.isFromStart);
    }
    if (isWaiting && !isOutside) {
        sQueue.front().isAnnounced = true;
        std::rotate(sQueue.begin(), sQueue.begin() + 1, sQueue.end());
        return;
    }
    sQueue.pop_front();
    if (isOutside) {
        SaveData()->outsideItems[randoItemId]++;
        SaveData()->nextOutsideIndex = entry.index + 1;
        if (isWaiting) {
            AddTrap(randoItemId);
        }
    } else {
        RANDO_SAVE_CHECKS[randoCheckId].received = true;
    }
    sIsGiving = true;
    GiveItem(randoCheckId, randoItemId);
    sIsGiving = false;
}

static void SpringPendingTrap() {
    for (int32_t id = RI_UNKNOWN + 1; id < RI_MAX; id++) {
        if (SaveData()->pendingTraps[id] != 0 && Traps::Spring((RandoItemId)id)) {
            SaveData()->pendingTraps[id]--;
            return;
        }
    }
}

static void Process() {
    if (!CanGive()) {
        sQuietFrames = 0;
        return;
    }
    sQuietFrames = gcdialog_hasCurrentTextId() ? 0 : std::min(sQuietFrames + 1, kQuietFrames);
    if (sQuietFrames == kQuietFrames) {
        SpringPendingTrap();
    }
    if (!sQueue.empty()) {
        GiveNext();
    }
    if (!sPendingJigs.empty() && CanJig()) {
        StartJig(sPendingJigs.front());
        sPendingJigs.pop_front();
    }
}

RandoCheckId GetCheckByCollectible(int32_t kind, int32_t id) {
    switch (kind) {
        case ANCHOR_COLLECTIBLE_JIGGY:
            return StaticData::GetCheckByFlag(RCTYPE_JIGGY, id);
        case ANCHOR_COLLECTIBLE_HONEYCOMB:
            return StaticData::GetCheckByFlag(RCTYPE_EMPTY_HONEYCOMB, id);
        case ANCHOR_COLLECTIBLE_MUMBO:
            return StaticData::GetCheckByFlag(RCTYPE_MUMBO_TOKEN, id);
        default:
            return RC_UNKNOWN;
    }
}

static void RegisterItemQueue_Init() {
    if (SaveData() != sOwner) {
        sOwner = SaveData();
        sQueue.clear();
        sNextItemIndex = IS_RANDO ? SaveData()->nextOutsideIndex : 0;
    }

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) { Process(); });

    COND_HOOK(OnCollectibleScoreSet, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnCollectibleScoreSet*)event;
        if (ev->value) {
            AddCheck(GetCheckByCollectible(ev->kind, ev->id));
        }
    });

    COND_HOOK(OnSaveLoad, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) { RequeueMissedItems(); });
}

static RegisterShipInitFunc initFunc(RegisterItemQueue_Init, { "IS_RANDO" });

} // namespace ItemQueue

} // namespace Rando
