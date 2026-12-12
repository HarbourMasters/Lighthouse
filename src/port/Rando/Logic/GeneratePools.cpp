#include "Logic.h"
#include "port/Rando/Traps/Traps.h"
// #include "port/Rando/Spoiler/Spoiler.h"
#include "port/UI/Notification.h"
#include "port/UI/cvar_prefixes.h"
#include <libultraship/bridge/consolevariablebridge.h>
#include <sstream>
#include <random>
#include <spdlog/spdlog.h>

#include "enums.h"

int32_t randoFinalSeed = 0;

namespace Rando {

namespace Logic {
std::vector<RandoCheckId> checkPool;
std::vector<std::tuple<actor_e, int32_t, RandoCheckId>> itemPool;

std::vector<RandoCheckId> abilityCheckPool;
std::vector<std::tuple<actor_e, int32_t, RandoCheckId>> abilityItemPool;

std::vector<RandoSaveCheck> shuffledPool;

uint32_t GetRandoSeed(const std::string& input) {
    if (CVarGetInteger(CVAR_RANDOMIZER_SETTING("ManualInput"), 0) && !input.empty()) {
        return Ship_Hash(input);
    }
    std::string randoHash = std::to_string(GetUnixTimestamp());
    return Ship_Hash(randoHash);
}

void ShuffleRandoItems(const std::string& input, std::vector<std::tuple<actor_e, int32_t, RandoCheckId>>& pool) {
    uint32_t seed = GetRandoSeed(input);

    std::mt19937 rando(seed);
    Shuffle(pool.begin(), pool.end(), rando);

    randoFinalSeed = seed;
}

bool GenerateShufflePool(SaveData* saveData) {
    checkPool.clear();
    itemPool.clear();
    abilityCheckPool.clear();
    abilityItemPool.clear();
    shuffledPool.clear();

    for (auto& [randoCheckId, randoStaticCheck] : Rando::StaticData::Checks) {
        if (randoStaticCheck.randoCheckType == RCTYPE_BLUE_EGG &&
            CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_BLUE_EGGS].cvar, 0) == RO_GENERIC_OFF) {
            continue;
        }

        if (randoStaticCheck.randoCheckType == RCTYPE_EMPTY_HONEYCOMB &&
            CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_EMPTY_HONEYCOMBS].cvar, 0) == RO_GENERIC_OFF) {
            continue;
        }

        if (randoStaticCheck.randoCheckType == RCTYPE_EXTRA_LIFE &&
            CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_EXTRA_LIVES].cvar, 0) == RO_GENERIC_OFF) {
            continue;
        }

        if (randoStaticCheck.randoCheckType == RCTYPE_HONEYCOMB &&
            CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_BEEHIVE_HONEYCOMBS].cvar, 0) == RO_GENERIC_OFF) {
            continue;
        }

        if (randoStaticCheck.randoCheckType == RCTYPE_JIGGY &&
            CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_JIGGIES].cvar, 0) == RO_GENERIC_OFF) {
            continue;
        }

        if (randoStaticCheck.randoCheckType == RCTYPE_JINJO &&
            CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_JINJOS].cvar, 0) == RO_GENERIC_OFF) {
            continue;
        }

        if (randoStaticCheck.randoCheckType == RCTYPE_MOLEHILL) {
            int32_t moleMode = CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_MOLEHILLS].cvar, 0);
            if (moleMode == RO_SHUFFLE_MOLEHILLS_ANYWHERE) {
                checkPool.push_back(randoCheckId);
                itemPool.push_back({ Rando::StaticData::GetActorIdByRandoItemId(randoStaticCheck.randoItemId),
                                     randoStaticCheck.collectionId, randoCheckId });
            } else if (moleMode == RO_SHUFFLE_MOLEHILLS_ONLY) {
                abilityCheckPool.push_back(randoCheckId);
                abilityItemPool.push_back({ Rando::StaticData::GetActorIdByRandoItemId(randoStaticCheck.randoItemId),
                                            randoStaticCheck.collectionId, randoCheckId });
            }
            continue;
        }

        if (randoStaticCheck.randoCheckType == RCTYPE_MUMBO_TOKEN &&
            CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_MUMBO_TOKENS].cvar, 0) == RO_GENERIC_OFF) {
            continue;
        }

        if (randoStaticCheck.randoCheckType == RCTYPE_MUSIC_NOTE &&
            CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_MUSIC_NOTES].cvar, 0) == RO_GENERIC_OFF) {
            continue;
        }

        if (randoStaticCheck.randoCheckType == RCTYPE_STOP_N_SWOP &&
            CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_STOP_N_SWOP].cvar, 0) == RO_GENERIC_OFF) {
            continue;
        }

        checkPool.push_back(randoCheckId);
        itemPool.push_back({ Rando::StaticData::GetActorIdByRandoItemId(randoStaticCheck.randoItemId),
                             randoStaticCheck.collectionId, randoCheckId });
    }

    if (!itemPool.empty()) {
        Rando::Logic::ShuffleRandoItems(CVarGetString(CVAR_RANDOMIZER_SETTING("InputSeed"), ""), itemPool);
    }

    if (!abilityItemPool.empty()) {
        Rando::Logic::ShuffleRandoItems(CVarGetString(CVAR_RANDOMIZER_SETTING("InputSeed"), ""), abilityItemPool);
    }

    if (RANDO_SAVE_OPTIONS[RO_LOGIC].optionValue == RO_LOGIC_GLITCHLESS) {
        // Placement can stall on a bad draw, so retry on the same RNG stream before giving up
        const int maxAttempts = 10;
        bool generated = false;
        Rando::Logic::SeedGlitchlessPlacement(randoFinalSeed);
        for (int attempt = 1; attempt <= maxAttempts && !generated; attempt++) {
            std::vector<RandoCheckId> attemptCheckPool = checkPool;
            std::vector<std::tuple<actor_e, int32_t, RandoCheckId>> attemptItemPool = itemPool;
            std::vector<RandoCheckId> attemptAbilityCheckPool = abilityCheckPool;
            std::vector<std::tuple<actor_e, int32_t, RandoCheckId>> attemptAbilityItemPool = abilityItemPool;

            generated = Rando::Logic::GenerateGlitchlessLogicPool(
                attemptCheckPool, attemptItemPool, attemptAbilityCheckPool, attemptAbilityItemPool, saveData);
            if (generated) {
                checkPool = attemptCheckPool;
                itemPool = attemptItemPool;
                abilityCheckPool = attemptAbilityCheckPool;
                abilityItemPool = attemptAbilityItemPool;
            } else {
                SPDLOG_WARN("Glitchless generation attempt {} of {} failed", attempt, maxAttempts);
            }
        }

        if (!generated) {
            return false;
        }
    } else if (RANDO_SAVE_OPTIONS[RO_LOGIC].optionValue == RO_LOGIC_NO_LOGIC) {
        Rando::Logic::GenerateNoLogicPool(itemPool, abilityItemPool);
    }

    if (checkPool.size() != itemPool.size()) {
        return false;
    }

    for (int i = 0; i < checkPool.size(); i++) {
        RandoSaveCheck randoShuffleEntry = {
            .name = Rando::StaticData::Checks[checkPool[i]].name,
            .randoCheckId = checkPool[i],
            .randoItemId = Rando::StaticData::Checks[std::get<2>(itemPool[i])].randoItemId,
            .isShuffled = checkPool[i] == RC_UNKNOWN ? false : true,
            .eligible = false,
            .skipped = false,
        };

        shuffledPool.push_back(randoShuffleEntry);
        RANDO_SAVE_CHECKS[checkPool[i]] = randoShuffleEntry;
    }

    Rando::Traps::Place(shuffledPool, randoFinalSeed);
    for (auto& entry : shuffledPool) {
        RANDO_SAVE_CHECKS[entry.randoCheckId] = entry;
    }

    if (!abilityCheckPool.empty()) {
        for (int a = 0; a < abilityCheckPool.size(); a++) {
            RandoSaveCheck randoShuffleEntry = {
                .name = Rando::StaticData::Checks[abilityCheckPool[a]].name,
                .randoCheckId = abilityCheckPool[a],
                .randoItemId = Rando::StaticData::Checks[std::get<2>(abilityItemPool[a])].randoItemId,
                .isShuffled = true,
                .eligible = false,
                .skipped = false,
            };

            shuffledPool.push_back(randoShuffleEntry);
            RANDO_SAVE_CHECKS[abilityCheckPool[a]] = randoShuffleEntry;
        }
    }

    for (auto& [optionId, optionValue] : Rando::StaticData::Options) {
        RANDO_SAVE_OPTIONS[optionId].name = optionValue.name;
        RANDO_SAVE_OPTIONS[optionId].optionValue = CVarGetInteger(optionValue.cvar, optionValue.defaultValue);
    }

    saveData->shipSaveData.randoSaveData.seedId = randoFinalSeed;
    return true;
}

void GeneratePoolFromSaveData(SaveData* saveData) {
    for (int i = RC_UNKNOWN; i < RC_MAX; i++) {
        RandoSaveCheck randoSaveCheck = saveData->shipSaveData.randoSaveData.randoSaveCheck[i];

        if (randoSaveCheck.isShuffled == false) {
            continue;
        }

        RandoSaveCheck shuffledObject = {
            .name = Rando::StaticData::Checks[(RandoCheckId)i].name,
            .randoCheckId = randoSaveCheck.randoCheckId,
            .randoItemId = randoSaveCheck.randoItemId,
            .isShuffled = randoSaveCheck.isShuffled,
            .eligible = randoSaveCheck.eligible,
            .received = randoSaveCheck.received,
            .skipped = randoSaveCheck.skipped,
        };

        Rando::Logic::shuffledPool.push_back(shuffledObject);
    }
}

} // namespace Logic

} // namespace Rando