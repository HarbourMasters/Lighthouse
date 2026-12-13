#include "Logic.h"
#include <libultraship/bridge/consolevariablebridge.h>
#include "port/UI/Notification.h"
#include <random>
#include <spdlog/spdlog.h>

extern "C" f32 itemPrintValues[0x2C];
extern "C" s32 D_80385F30[0x2C];

using PoolItem = std::tuple<actor_e, int32_t, RandoCheckId>;

typedef struct {
    int32_t actorId;
    int32_t collectionId;
    RandoCheckId shuffledCheckId;
} PlacedCheckObject;

std::mt19937 placementRng;

static std::vector<bool> baseAbilities;      // abilities owned before any placement (starting loadout)
static std::vector<RandoCheckId> fixedMoles; // molehills that keep their own ability (not shuffled)
static int32_t baseNotes, baseJiggies, baseTokens;

static bool AbilitiesAnywhere() {
    return CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_MOLEHILLS].cvar, 0) == RO_SHUFFLE_MOLEHILLS_ANYWHERE;
}

static bool IsShuffledOn(RandoOptionId option) {
    return CVarGetInteger(Rando::StaticData::Options[option].cvar, 0) == RO_GENERIC_ON;
}

void ResetSaveData() {
    // [port] `data` is the 112-byte vanilla payload, not the whole SaveData, which is
    // ~43 KB once shipSaveData (rando checks, note/jinjo retention) is counted.
    for (size_t s = 0; s < sizeof(gameFile_saveData[selectedFileNum].data); s++) {
        gameFile_saveData[selectedFileNum].data[s] = 0;
    }

    for (int a = ABILITY_0_BARGE; a < ABILITY_13_1ST_NOTEDOOR; a++) {
        ability_setLearned((ability_e)a, false);
    }

    for (int f = FILEPROG_90_PAID_TERMITE_COST; f <= FILEPROG_94_PAID_BEE_COST; f++) {
        fileProgressFlag_set((file_progress_e)f, 0);
    }

    D_80385F30[ITEM_C_NOTE] = 0;
    D_80385F30[ITEM_E_JIGGY] = 0;
    D_80385F30[ITEM_26_JIGGY_TOTAL] = 0;
    D_80385F30[ITEM_1C_MUMBO_TOKEN] = 0;
    D_80385F30[ITEM_25_MUMBO_TOKEN_TOTAL] = 0;

    itemscore_noteScores_clear();
}

void SetUnlockedAbility(ability_e abilityId) {
    player_unlockAbility((ability_e)abilityId);

    if (abilityId == ABILITY_8_FLAP_FLIP) {
        player_unlockAbility(ABILITY_A_HOLD_A_JUMP_HIGHER);
        player_unlockAbility(ABILITY_7_FEATHERY_FLAP);
    } else if (abilityId == ABILITY_4_CLAW_SWIPE) {
        player_unlockAbility(ABILITY_C_ROLL);
        player_unlockAbility(ABILITY_B_RATATAT_RAP);
    }
}

bool UpdateAccessibility(RandoRegionId randoRegionId, bool& accessChanged) {
    const auto& regionData = Rando::Logic::Regions[randoRegionId];

    for (auto& availableConnections : regionData.connections) {
        if (!reachableRegions[availableConnections.first].canAccess && availableConnections.second.first()) {
            reachableRegions[availableConnections.first].canAccess = true;
            accessChanged = true;
        }
    }
    for (auto& availableEvents : regionData.events) {
        if (!reachableEvents[availableEvents.first].canAccess && availableEvents.second()) {
            reachableEvents[availableEvents.first].canAccess = true;
            accessChanged = true;
        }
    }
    for (auto& availableChecks : regionData.checks) {
        if (!reachableChecks[availableChecks.first].canAccess && availableChecks.second.first()) {
            reachableChecks[availableChecks.first].canAccess = true;
            accessChanged = true;
        }
    }

    return accessChanged;
}

static bool IsMove(const PoolItem& item) {
    return std::get<0>(item) == ACTOR_12C_MOLEHILL;
}

static bool IsJinjo(const PoolItem& item) {
    return Rando::StaticData::Checks[std::get<2>(item)].randoCheckType == RCTYPE_JINJO;
}

static bool IsProgression(const PoolItem& item) {
    switch (std::get<0>(item)) {
        case ACTOR_12C_MOLEHILL:
        case ACTOR_46_JIGGY:
        case ACTOR_51_MUSIC_NOTE:
        case ACTOR_2D_MUMBO_TOKEN:
            return true;
        default:
            return IsJinjo(item);
    }
}

static bool CanPlaceAt(const PoolItem& item, RandoCheckId check) {
    if (AbilitiesAnywhere()) {
        return true;
    }
    return IsMove(item) == (Rando::StaticData::Checks[check].randoCheckType == RCTYPE_MOLEHILL);
}

// Notes, jiggies and tokens are all the same, so swapping one for another can't change what is reachable.
static bool Interchangeable(const PoolItem& a, const PlacedCheckObject& b) {
    actor_e actor = std::get<0>(a);
    return actor == (actor_e)b.actorId &&
           (actor == ACTOR_46_JIGGY || actor == ACTOR_51_MUSIC_NOTE || actor == ACTOR_2D_MUMBO_TOKEN);
}

static void Sweep(const std::vector<PoolItem>& assumed, const std::vector<RandoCheckId>& placedList,
                  const PlacedCheckObject (&placed)[RC_MAX]) {
    int32_t notes = baseNotes, jiggies = baseJiggies, tokens = baseTokens;

    for (int a = ABILITY_0_BARGE; a < ABILITY_13_1ST_NOTEDOOR; a++) {
        ability_setLearned((ability_e)a, baseAbilities[a - ABILITY_0_BARGE]);
    }
    for (int f = FILEPROG_90_PAID_TERMITE_COST; f <= FILEPROG_94_PAID_BEE_COST; f++) {
        fileProgressFlag_set((file_progress_e)f, 0);
    }

    auto collect = [&](int32_t actorId, int32_t collectionId) {
        switch (actorId) {
            case ACTOR_46_JIGGY:
                jiggies++;
                break;
            case ACTOR_51_MUSIC_NOTE:
                notes++;
                break;
            case ACTOR_2D_MUMBO_TOKEN:
                tokens++;
                break;
            case ACTOR_12C_MOLEHILL:
                SetUnlockedAbility((ability_e)collectionId);
                break;
            default:
                break;
        }
    };

    // CAN_COLLECT_JINJOS wants a world's five jinjos at reachable checks. Unplaced jinjos are assumed owned,
    // so they sit at RC_UNKNOWN, which is always reachable.
    Rando::Logic::shuffledPool.clear();
    auto addJinjo = [](RandoCheckId location, RandoCheckId origin) {
        Rando::Logic::shuffledPool.push_back({ .name = "",
                                               .randoCheckId = location,
                                               .randoItemId = Rando::StaticData::Checks[origin].randoItemId,
                                               .isShuffled = true,
                                               .eligible = false,
                                               .skipped = false });
    };
    if (!IsShuffledOn(RO_SHUFFLE_JINJOS)) {
        for (auto& [checkId, checkData] : Rando::StaticData::Checks) {
            if (checkData.randoCheckType == RCTYPE_JINJO) {
                addJinjo(RC_UNKNOWN, checkId);
            }
        }
    }
    for (auto& item : assumed) {
        collect(std::get<0>(item), std::get<1>(item));
        if (IsJinjo(item)) {
            addJinjo(RC_UNKNOWN, std::get<2>(item));
        }
    }
    for (auto& location : placedList) {
        if (Rando::StaticData::Checks[placed[location].shuffledCheckId].randoCheckType == RCTYPE_JINJO) {
            addJinjo(location, placed[location].shuffledCheckId);
        }
    }

    for (auto& region : reachableRegions) {
        region.canAccess = false;
    }
    for (auto& event : reachableEvents) {
        event.canAccess = false;
    }
    for (auto& check : reachableChecks) {
        check.canAccess = false;
    }
    reachableRegions[RR_SPIRAL_MOUNTAIN_ENTRANCE].canAccess = true;
    reachableChecks[RC_UNKNOWN].canAccess = true;

    std::vector<bool> collected(RC_MAX, false);
    for (bool changed = true; changed;) {
        changed = false;

        D_80385F30[ITEM_C_NOTE] = notes;
        D_80385F30[ITEM_E_JIGGY] = jiggies;
        D_80385F30[ITEM_1C_MUMBO_TOKEN] = tokens;
        D_80385F30[ITEM_25_MUMBO_TOKEN_TOTAL] = tokens;

        for (int i = RR_UNKNOWN + 1; i < RR_MAX; i++) {
            if (reachableRegions[i].canAccess) {
                UpdateAccessibility((RandoRegionId)i, changed);
            }
        }
        for (auto& location : placedList) {
            if (!collected[location] && reachableChecks[location].canAccess) {
                collected[location] = true;
                collect(placed[location].actorId, placed[location].collectionId);
                changed = true;
            }
        }
        for (auto& mole : fixedMoles) {
            if (!collected[mole] && reachableChecks[mole].canAccess) {
                collected[mole] = true;
                collect(ACTOR_12C_MOLEHILL, Rando::StaticData::Checks[mole].collectionId);
                changed = true;
            }
        }
    }
}

static bool PullForward(const PoolItem& item, std::vector<PoolItem>& pool, const std::vector<PoolItem>& extras,
                        std::vector<RandoCheckId>& placedList, PlacedCheckObject (&placed)[RC_MAX]) {
    // Each trial sweeps and overwrites the flags, so decide from what was reachable when the item got stuck.
    std::vector<bool> accessible(RC_MAX);
    for (int i = 0; i < RC_MAX; i++) {
        accessible[i] = reachableChecks[i].canAccess;
    }

    std::vector<RandoCheckId> beyond;
    for (auto& location : placedList) {
        if (!accessible[location]) {
            beyond.push_back(location);
        }
    }
    Rando::Logic::Shuffle(beyond.begin(), beyond.end(), placementRng);
    std::stable_partition(beyond.begin(), beyond.end(),
                          [&](RandoCheckId location) { return placed[location].actorId == ACTOR_12C_MOLEHILL; });

    int32_t tries = 0;
    for (auto& from : beyond) {
        PlacedCheckObject pulledObject = placed[from];
        PoolItem pulled = { (actor_e)pulledObject.actorId, pulledObject.collectionId, pulledObject.shuffledCheckId };
        std::vector<RandoCheckId> targets;
        for (int i = RC_UNKNOWN + 1; i < RC_MAX; i++) {
            if (accessible[i] && reachableChecks[i].isShuffled && CanPlaceAt(pulled, (RandoCheckId)i) &&
                (!reachableChecks[i].isFilled || !Interchangeable(pulled, placed[i]))) {
                targets.push_back((RandoCheckId)i);
            }
        }
        if (targets.empty()) {
            continue;
        }
        if (tries++ >= 10) {
            break;
        }

        RandoCheckId to = targets[placementRng() % targets.size()];
        PlacedCheckObject displaced = placed[to];
        bool wasFilled = reachableChecks[to].isFilled;
        if (wasFilled) {
            pool.push_back({ (actor_e)displaced.actorId, displaced.collectionId, displaced.shuffledCheckId });
        } else {
            placedList.push_back(to);
            reachableChecks[to].isFilled = true;
        }
        placed[to] = pulledObject;
        placed[from] = {};
        reachableChecks[from].isFilled = false;
        placedList.erase(std::find(placedList.begin(), placedList.end(), from));

        std::vector<PoolItem> assumed = pool;
        assumed.insert(assumed.end(), extras.begin(), extras.end());
        Sweep(assumed, placedList, placed);
        for (int i = RC_UNKNOWN + 1; i < RC_MAX; i++) {
            if (reachableChecks[i].canAccess && reachableChecks[i].isShuffled && !reachableChecks[i].isFilled &&
                CanPlaceAt(item, (RandoCheckId)i)) {
                return true;
            }
        }

        // No room opened up, so undo it.
        placed[from] = pulledObject;
        reachableChecks[from].isFilled = true;
        placedList.push_back(from);
        placed[to] = displaced;
        if (wasFilled) {
            pool.pop_back();
        } else {
            reachableChecks[to].isFilled = false;
            placedList.erase(std::find(placedList.begin(), placedList.end(), to));
        }
    }
    return false;
}

static bool TryFill(std::vector<PoolItem> pool, std::vector<RandoCheckId>& placedList,
                    PlacedCheckObject (&placed)[RC_MAX], int32_t maxSwaps) {
    Rando::Logic::Shuffle(pool.begin(), pool.end(), placementRng);

    int32_t swaps = 0;
    while (!pool.empty()) {
        PoolItem item = pool.back();
        pool.pop_back();

        // Notes are interchangeable and plentiful, so place them in batches to save sweeps.
        // Sweeping with the whole batch missing is stricter than needed, so it stays valid.
        std::vector<PoolItem> extras;
        if (std::get<0>(item) == ACTOR_51_MUSIC_NOTE) {
            for (size_t i = pool.size(); i > 0 && extras.size() < 9; i--) {
                if (std::get<0>(pool[i - 1]) == ACTOR_51_MUSIC_NOTE) {
                    extras.push_back(pool[i - 1]);
                    pool.erase(pool.begin() + (i - 1));
                }
            }
        }
        std::vector<RandoCheckId> reachable, empty;
        auto refresh = [&] {
            Sweep(pool, placedList, placed);
            reachable.clear();
            empty.clear();
            for (int i = RC_UNKNOWN + 1; i < RC_MAX; i++) {
                if (!reachableChecks[i].canAccess || !reachableChecks[i].isShuffled ||
                    !CanPlaceAt(item, (RandoCheckId)i)) {
                    continue;
                }
                reachable.push_back((RandoCheckId)i);
                if (!reachableChecks[i].isFilled) {
                    empty.push_back((RandoCheckId)i);
                }
            }
        };
        refresh();

        if (empty.empty() && !extras.empty()) {
            pool.insert(pool.end(), extras.begin(), extras.end());
            extras.clear();
            refresh();
        }

        auto placeAt = [&](const PoolItem& it, RandoCheckId location) {
            reachableChecks[location].isFilled = true;
            placedList.push_back(location);
            placed[location] = { std::get<0>(it), std::get<1>(it), std::get<2>(it) };
        };

        if (!empty.empty()) {
            size_t pick = placementRng() % empty.size();
            placeAt(item, empty[pick]);
            empty[pick] = empty.back();
            empty.pop_back();
        } else {
            std::vector<RandoCheckId> swappable;
            for (auto& candidate : reachable) {
                if (!Interchangeable(item, placed[candidate])) {
                    swappable.push_back(candidate);
                }
            }
            if (swaps < maxSwaps && PullForward(item, pool, extras, placedList, placed)) {
                swaps++;
                pool.push_back(item);
                pool.insert(pool.end(), extras.begin(), extras.end());
                continue;
            }
            if (swappable.empty() || swaps >= maxSwaps) {
                SPDLOG_WARN("Assumed fill stuck with {} items left ({} swaps)", pool.size() + 1, swaps);
                return false;
            }
            RandoCheckId location = swappable[placementRng() % swappable.size()];
            pool.push_back(
                { (actor_e)placed[location].actorId, placed[location].collectionId, placed[location].shuffledCheckId });
            placed[location] = { std::get<0>(item), std::get<1>(item), std::get<2>(item) };
            swaps++;
        }

        for (auto& extra : extras) {
            if (empty.empty()) {
                pool.push_back(extra);
                continue;
            }
            size_t pick = placementRng() % empty.size();
            placeAt(extra, empty[pick]);
            empty[pick] = empty.back();
            empty.pop_back();
        }
    }
    return true;
}

namespace Rando {

namespace Logic {

void SeedGlitchlessPlacement(int32_t seed) {
    placementRng.seed(seed);
}

bool GenerateGlitchlessLogicPool(std::vector<RandoCheckId>& checkPool, std::vector<PoolItem>& itemPool,
                                 std::vector<RandoCheckId>& abilityCheckPool, std::vector<PoolItem>& abilityItemPool,
                                 SaveData* saveData) {
    PlacedCheckObject placed[RC_MAX] = {};
    std::vector<RandoCheckId> placedList;

    for (auto& [regionId, regionData] : Rando::Logic::Regions) {
        reachableRegions[regionId].name = regionData.regionName;
    }
    for (auto& [checkId, checkData] : Rando::StaticData::Checks) {
        reachableChecks[checkId].name = checkData.name;
        reachableChecks[checkId].isFilled = false;
        reachableChecks[checkId].isShuffled = false;
    }
    for (auto& shuffledCheck : checkPool) {
        reachableChecks[shuffledCheck].isShuffled = true;
    }
    for (auto& shuffledAbility : abilityCheckPool) {
        reachableChecks[shuffledAbility].isShuffled = true;
    }

    // Starting loadout: owned from the start, so neither the molehill nor its move is in play.
    Rando::Logic::GrantStartingLoadout();
    for (auto& [ability, abilityInfo] : abilityLoadoutMap) {
        if (!CVarGetInteger(abilityInfo.second, 0)) {
            continue;
        }

        RandoCheckId abilityCheck = Rando::StaticData::GetCheckByAbilityId(ability);
        auto& moleCheckPool = AbilitiesAnywhere() ? checkPool : abilityCheckPool;
        auto& moleItemPool = AbilitiesAnywhere() ? itemPool : abilityItemPool;

        auto it = std::find(moleCheckPool.begin(), moleCheckPool.end(), abilityCheck);
        if (it == moleCheckPool.end()) {
            continue;
        }
        moleCheckPool.erase(it);
        reachableChecks[abilityCheck].isShuffled = false;

        auto item = std::find_if(moleItemPool.begin(), moleItemPool.end(), [&](const PoolItem& abilityItem) {
            return IsMove(abilityItem) && std::get<1>(abilityItem) == (int32_t)ability;
        });
        if (item != moleItemPool.end()) {
            moleItemPool.erase(item);
        }
    }

    baseAbilities.clear();
    for (int a = ABILITY_0_BARGE; a < ABILITY_13_1ST_NOTEDOOR; a++) {
        baseAbilities.push_back(player_isAbilityUnlocked((ability_e)a));
    }

    // A category that isn't shuffled is simply owned in full, as the old step tables assumed.
    baseNotes = IsShuffledOn(RO_SHUFFLE_MUSIC_NOTES) ? 0 : 900;
    baseJiggies = IsShuffledOn(RO_SHUFFLE_JIGGIES) ? 0 : 100;
    baseTokens = IsShuffledOn(RO_SHUFFLE_MUMBO_TOKENS) ? 0 : 100;

    // Unshuffled molehills still teach their own move (Shuffle Molehills: Off), except ones already owned.
    fixedMoles.clear();
    for (auto& [checkId, checkData] : Rando::StaticData::Checks) {
        if (checkData.randoCheckType == RCTYPE_MOLEHILL && !reachableChecks[checkId].isShuffled &&
            !baseAbilities[checkData.collectionId - ABILITY_0_BARGE]) {
            fixedMoles.push_back(checkId);
        }
    }

    std::vector<PoolItem> progression;
    for (auto* pool : { &itemPool, &abilityItemPool }) {
        for (auto it = pool->begin(); it != pool->end();) {
            if (IsProgression(*it)) {
                progression.push_back(*it);
                it = pool->erase(it);
            } else {
                ++it;
            }
        }
    }

    auto fail = [] {
        Rando::Logic::shuffledPool.clear();
        RefreshMetrics("Seed Failed to Generate");
        ResetSaveData();
        return false;
    };

    if (!TryFill(progression, placedList, placed, 200)) {
        return fail();
    }

    // Beatability: with nothing assumed, the placed items alone must open everything and finish the game.
    Sweep({}, placedList, placed);
    bool beatable = reachableEvents[RA_GAME_COMPLETE].canAccess;
    for (auto& location : placedList) {
        beatable = beatable && reachableChecks[location].canAccess;
    }
    if (!beatable) {
        SPDLOG_WARN("Assumed fill produced an unbeatable seed");
        return fail();
    }
    Rando::Logic::shuffledPool.clear();

    // Everything left is filler and can go anywhere it is allowed.
    std::vector<RandoCheckId> empty;
    for (int i = RC_UNKNOWN + 1; i < RC_MAX; i++) {
        if (reachableChecks[i].isShuffled && !reachableChecks[i].isFilled) {
            empty.push_back((RandoCheckId)i);
        }
    }
    for (auto* pool : { &itemPool, &abilityItemPool }) {
        for (auto& item : *pool) {
            // The RC_UNKNOWN pair is a dummy slot; it is never placed and rides along unchanged.
            if (std::get<2>(item) == RC_UNKNOWN) {
                continue;
            }
            if (empty.empty()) {
                SPDLOG_WARN("Assumed fill ran out of checks for filler");
                return fail();
            }
            size_t pick = placementRng() % empty.size();
            placed[empty[pick]] = { std::get<0>(item), std::get<1>(item), std::get<2>(item) };
            reachableChecks[empty[pick]].isFilled = true;
            empty[pick] = empty.back();
            empty.pop_back();
        }
    }

    itemPool.clear();
    abilityItemPool.clear();
    for (auto& check : checkPool) {
        itemPool.push_back(
            { (actor_e)placed[check].actorId, placed[check].collectionId, placed[check].shuffledCheckId });
    }
    for (auto& mole : abilityCheckPool) {
        abilityItemPool.push_back(
            { (actor_e)placed[mole].actorId, placed[mole].collectionId, placed[mole].shuffledCheckId });
    }

    RefreshMetrics("Generation Complete");
    ResetSaveData();
    Notification::Emit({ .message = "Seed Generation completed!" });
    return true;
}

} // namespace Logic

} // namespace Rando
