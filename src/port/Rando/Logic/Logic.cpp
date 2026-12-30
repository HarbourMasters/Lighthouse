#include "Logic.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"

namespace Rando {
namespace Logic {
constexpr uint32_t kFillAttempts = 20;
constexpr size_t kItemRepairs = 4;
constexpr uint32_t kLayoutFillAttempts = 100;
constexpr size_t kLayoutRepairs = 200;
constexpr uint32_t kLayoutSwaps = 100;
constexpr uint32_t kAttemptsPerHalving = 10;
constexpr int32_t kNoteDoorStep = 5;
constexpr int32_t kNoteDoorLeast = 10;
constexpr int32_t kFirstNoteDoorMost = 130;

struct Picture {
    level_e levelId;
    RandoEventId board;
    int16_t cost;
};

static constexpr Picture kPictures[] = {
    { LEVEL_1_MUMBOS_MOUNTAIN, RA_PUZZLE_BOARD_MUMBOS_MOUNTAIN, 1 },
    { LEVEL_2_TREASURE_TROVE_COVE, RA_PUZZLE_BOARD_TREASURE_TROVE_COVE, 2 },
    { LEVEL_3_CLANKERS_CAVERN, RA_PUZZLE_BOARD_CLANKERS_CAVERN, 5 },
    { LEVEL_4_BUBBLEGLOOP_SWAMP, RA_PUZZLE_BOARD_BUBBLEGLOOP_SWAMP, 7 },
    { LEVEL_5_FREEZEEZY_PEAK, RA_PUZZLE_BOARD_FREEZEEZY_PEAK, 8 },
    { LEVEL_7_GOBIS_VALLEY, RA_PUZZLE_BOARD_GOBIS_VALLEY, 9 },
    { LEVEL_A_MAD_MONSTER_MANSION, RA_PUZZLE_BOARD_MAD_MONSTER_MANSION, 10 },
    { LEVEL_9_RUSTY_BUCKET_BAY, RA_PUZZLE_BOARD_RUSTY_BUCKET_BAY, 12 },
    { LEVEL_8_CLICK_CLOCK_WOOD, RA_PUZZLE_BOARD_CLICK_CLOCK_WOOD, 15 },
    { LEVEL_6_LAIR, RA_PUZZLE_BOARD_GRUNTILDA, 25 },
};

struct Hut {
    transformation_e transId;
    RandoRegionId skull;
    int16_t cost;
};

static constexpr Hut kHuts[] = {
    { TRANSFORM_2_TERMITE, RR_MUMBOS_MOUNTAIN_INTERIOR_MUMBOS_SKULL, 5 },
    { TRANSFORM_5_CROC, RR_BUBBLEGLOOP_SWAMP_INTERIOR_MUMBOS_SKULL, 10 },
    { TRANSFORM_4_WALRUS, RR_FREEZEEZY_PEAK_INTERIOR_MUMBOS_SKULL, 15 },
    { TRANSFORM_3_PUMPKIN, RR_MAD_MONSTER_MANSION_INTERIOR_MUMBOS_SKULL, 20 },
    { TRANSFORM_6_BEE, RR_CLICK_CLOCK_WOOD_SPRING_INTERIOR_MUMBOS_SKULL, 25 },
};

bool CanBreakObject(const State& state, RandoEventId objectType) {
    switch (objectType) {
        case RA_BREAK_OBJECT_BOULDER:
        case RA_BREAK_OBJECT_GNAWTYS_BOULDER:
            return CAN_USE_ABILITY(ABILITY_0_BARGE) || CAN_USE_ABILITY(ABILITY_6_EGGS) ||
                   CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER) || CAN_USE_ABILITY(ABILITY_12_WONDERWING);
        case RA_BREAK_OBJECT_BRICK_WALL:
        case RA_BREAK_OBJECT_CELLAR_CASK:
        case RA_BREAK_OBJECT_WOODEN_DOOR:
            return CAN_USE_ABILITY(ABILITY_0_BARGE) || CAN_USE_ABILITY(ABILITY_12_WONDERWING) ||
                   CAN_USE_ABILITY(ABILITY_B_RATATAT_RAP) || CAN_USE_ABILITY(ABILITY_6_EGGS);
        case RA_BREAK_OBJECT_GRATE:
            return CAN_USE_ABILITY(ABILITY_6_EGGS) || CAN_USE_ABILITY(ABILITY_B_RATATAT_RAP);
        case RA_BREAK_OBJECT_ICE_BALL:
            return CAN_USE_ABILITY(ABILITY_0_BARGE) || CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER) ||
                   CAN_USE_ABILITY(ABILITY_6_EGGS) || CAN_USE_ABILITY(ABILITY_B_RATATAT_RAP) ||
                   CAN_USE_ABILITY(ABILITY_12_WONDERWING);
        case RA_BREAK_OBJECT_IRON_GATE:
            return CAN_USE_ABILITY(ABILITY_0_BARGE) || CAN_USE_ABILITY(ABILITY_12_WONDERWING) ||
                   CAN_USE_ABILITY(ABILITY_B_RATATAT_RAP);
        case RA_BREAK_OBJECT_WEB:
            return CAN_USE_ABILITY(ABILITY_6_EGGS);
        case RA_BREAK_OBJECT_WINDOWS:
            return CAN_USE_ABILITY(ABILITY_6_EGGS) || CAN_USE_ABILITY(ABILITY_12_WONDERWING) ||
                   CAN_USE_ABILITY(ABILITY_B_RATATAT_RAP);
        default:
            return false;
    }
}

bool CanKillEnemy(const State& state, enum actor_e enemyType) {
    switch (enemyType) {
        case ACTOR_124_SIR_SLUSH:
            return CAN_USE_ABILITY(ABILITY_1_BEAK_BOMB) && CAN_USE_ABILITY(ABILITY_9_FLIGHT);
        case ACTOR_29B_ZUBBA:
            return CAN_USE_ABILITY(ABILITY_0_BARGE) || CAN_USE_ABILITY(ABILITY_12_WONDERWING) ||
                   CAN_USE_ABILITY(ABILITY_B_RATATAT_RAP);
        default:
            return false;
    }
}

bool CanOpenWorld(const State& state, enum level_e levelId) {
    int32_t puzzle = 0;
    while (kPictures[puzzle].levelId != levelId) {
        puzzle++;
    }
    if (puzzle < RANDO_WORLDS) {
        puzzle = state.worldPuzzles[puzzle];
    }
    int32_t jiggies = 0;
    for (int32_t i = 0; i <= puzzle; i++) {
        jiggies += kPictures[i].cost;
    }
    return state.jiggies >= jiggies && state.events[kPictures[puzzle].board];
}

bool CanUseTransformation(const State& state, enum transformation_e transId) {
    for (const Hut& hut : kHuts) {
        if (hut.transId == transId) {
            return state.transformations[transId] && state.regions[hut.skull] && CAN_PAY_MUMBO(transId);
        }
    }
    return false;
}

int32_t GetTokenTotal(int32_t price) {
    int32_t tokens = 0;
    for (const Hut& hut : kHuts) {
        tokens += hut.cost;
        if (hut.cost == price) {
            return tokens;
        }
    }
    return price;
}

int32_t GetTransformationCost(enum transformation_e transId) {
    for (const Hut& hut : kHuts) {
        if (hut.transId == transId) {
            return GetTokenTotal(hut.cost);
        }
    }
    return 0;
}

void Shuffle(std::vector<RandoItemId>& items, std::mt19937& random) {
    for (size_t i = items.size(); i > 1; i--) {
        std::swap(items[i - 1], items[random() % i]);
    }
}

static void SetLayout(State& state, const RandoSaveData& rando) {
    std::copy(std::begin(rando.worldEntrances), std::end(rando.worldEntrances), state.worldEntrances.begin());
    std::copy(std::begin(rando.worldPuzzles), std::end(rando.worldPuzzles), state.worldPuzzles.begin());
    std::copy(std::begin(rando.switches), std::end(rando.switches), state.switches.begin());
}

State GetStartState(const RandoSaveData& rando) {
    State state;
    state.abilities = (uint32_t)rando.randoSaveOptions[RO_STARTING_ABILITIES];
    state.abilities.set(ABILITY_3_CAMERA_CONTROL);
    state.abilities.set(ABILITY_A_HOLD_A_JUMP_HIGHER);
    state.abilities.set(ABILITY_13_1ST_NOTEDOOR);
    state.notesPerItem = (int16_t)GetNotesPerItem(rando.randoSaveOptions);
    std::copy(std::begin(rando.noteDoors), std::end(rando.noteDoors), state.noteDoors.begin());
    SetLayout(state, rando);
    state.hasShuffledEntrances = rando.randoSaveOptions[RO_SHUFFLE_WORLD_ENTRANCES] != RO_GENERIC_OFF;
    return state;
}

void Collect(State& state, RandoItemId randoItemId) {
    const StaticData::RandoStaticItem& item = StaticData::Items[randoItemId];
    switch (item.randoItemType) {
        case RITYPE_ABILITY:
            state.abilities.set(item.param);
            for (const auto& [lesson, other] : kTaughtWith) {
                if (lesson == item.param) {
                    state.abilities.set(other);
                }
            }
            break;
        case RITYPE_JIGGY:
            state.jiggies++;
            break;
        case RITYPE_JINJO:
            state.jinjos[item.levelId]++;
            break;
        case RITYPE_MUMBO_TOKEN:
            state.tokens++;
            break;
        case RITYPE_MUSIC_NOTE:
            state.notes += state.notesPerItem;
            break;
        case RITYPE_TRANSFORMATION:
            state.transformations.set(item.param);
            break;
        default:
            break;
    }
}

static RandoRegionId GetDestination(const State& state, int32_t from, RandoRegionId to) {
    for (int32_t door = 0; state.hasShuffledEntrances && door < RANDO_WORLDS; door++) {
        const StaticData::RandoStaticWorld& entrance = StaticData::Worlds[door];
        const StaticData::RandoStaticWorld& world = StaticData::Worlds[state.worldEntrances[door]];
        if (from == entrance.lobbyRegion && to == entrance.entranceRegion) {
            return world.entranceRegion;
        }
        if (from == world.entranceRegion && to == world.lobbyRegion) {
            return entrance.lobbyRegion;
        }
    }
    return to;
}

static RandoEventId GetSwitchAt(const State& state, RandoEventId event) {
    for (int32_t place = 0; place < RANDO_SWITCHES; place++) {
        if (StaticData::Switches[place].randoEventId == event) {
            return StaticData::Switches[state.switches[place]].randoEventId;
        }
    }
    return event;
}

std::bitset<RC_MAX> Sweep(State& state, const Placement& placement, const std::bitset<RC_MAX>& counted) {
    std::bitset<RC_MAX> reached;
    state.regions.set(kStartRegion);
    for (bool changed = true; changed;) {
        changed = false;
        for (int32_t id = RR_UNKNOWN + 1; id < RR_MAX; id++) {
            if (!state.regions[id]) {
                continue;
            }
            const Region& region = Regions[id];
            for (const ConnectionRule& connection : region.connections) {
                const RandoRegionId destination = GetDestination(state, id, connection.randoRegionId);
                if (!state.regions[destination] && connection.rule(state)) {
                    state.regions.set(destination);
                    changed = true;
                }
            }
            for (const EventRule& event : region.events) {
                const RandoEventId reached = GetSwitchAt(state, event.randoEventId);
                if (!state.events[reached] && event.rule(state)) {
                    state.events.set(reached);
                    changed = true;
                }
            }
            for (const CheckRule& check : region.checks) {
                if (!reached[check.randoCheckId] && check.rule(state)) {
                    reached.set(check.randoCheckId);
                    if (counted[check.randoCheckId] && placement[check.randoCheckId] != RI_UNKNOWN) {
                        Collect(state, placement[check.randoCheckId]);
                    }
                    changed = true;
                }
            }
        }
    }
    return reached;
}

std::bitset<RC_MAX> GetStartChecks(const RandoSaveData& rando, enum level_e levelId) {
    State state = GetStartState(rando);
    Placement placement{};
    std::bitset<RC_MAX> inLevel;
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const RandoItemId held = rando.randoSaveChecks[id].randoItemId;
        placement[id] = held != RI_UNKNOWN ? held : StaticData::Checks[id].randoItemId;
        inLevel[id] = StaticData::Checks[id].levelId == levelId;
    }
    return Sweep(state, placement, inLevel) & inLevel;
}

State GetReceivedState(const RandoSaveData& rando) {
    State state = GetStartState(rando);
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const RandoSaveCheck& check = rando.randoSaveChecks[id];
        if (check.randoItemId != RI_UNKNOWN && check.received) {
            Collect(state, check.randoItemId);
        }
    }
    for (int32_t id = RI_UNKNOWN + 1; id < RI_MAX; id++) {
        for (int32_t count = rando.outsideItems[id]; count > 0; count--) {
            Collect(state, (RandoItemId)id);
        }
    }
    return state;
}

std::bitset<RC_MAX> GetChecksInLogic(const RandoSaveData& rando) {
    State state = GetReceivedState(rando);
    Placement placement{};
    std::bitset<RC_MAX> counted;
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        if (rando.randoSaveChecks[id].randoItemId == RI_UNKNOWN) {
            placement[id] = StaticData::Checks[id].randoItemId;
            counted.set(id);
        }
    }
    return Sweep(state, placement, counted);
}

static void PlaceNoteDoors(RandoSaveData* rando, uint32_t attempt) {
    std::copy(kNoteDoors.begin(), kNoteDoors.end(), rando->noteDoors);
    if (!rando->randoSaveOptions[RO_SHUFFLE_NOTE_DOORS]) {
        return;
    }
    const int32_t last = kNoteDoors[RANDO_NOTE_DOORS - 1];
    const uint32_t choices = (last - 2 * kNoteDoorLeast) / kNoteDoorStep + 1;
    std::mt19937 random(Hash(std::string(rando->seed) + " note doors") + attempt);
    for (bool placed = false; !placed;) {
        for (int32_t door = 0; door < RANDO_NOTE_DOORS - 1; door++) {
            rando->noteDoors[door] = (int16_t)(kNoteDoorLeast + kNoteDoorStep * (random() % choices));
        }
        std::sort(rando->noteDoors, rando->noteDoors + RANDO_NOTE_DOORS);
        placed = rando->noteDoors[0] <= kFirstNoteDoorMost;
        for (int32_t door = 1; door < RANDO_NOTE_DOORS; door++) {
            placed = placed && rando->noteDoors[door] - rando->noteDoors[door - 1] >= kNoteDoorLeast;
        }
    }
}

static bool IsBeatableOwning(State state, const RandoSaveData& rando, const Placement& placement) {
    static const std::bitset<RC_MAX> kEveryCheck = std::bitset<RC_MAX>().set();
    SetLayout(state, rando);
    return Sweep(state, placement, kEveryCheck).count() == RC_MAX - 1 && state.events[kGoalEvent];
}

static void PlaceLayout(RandoSaveData* rando, uint32_t attempt, uint32_t swaps,
                        const std::vector<RandoCheckId>& checkPool, const std::vector<RandoItemId>& itemPool,
                        Placement placement) {
    std::copy(kWorldOrder.begin(), kWorldOrder.end(), rando->worldEntrances);
    std::copy(kWorldOrder.begin(), kWorldOrder.end(), rando->worldPuzzles);
    std::copy(kSwitchOrder.begin(), kSwitchOrder.end(), rando->switches);
    const bool hasEntrances = rando->randoSaveOptions[RO_SHUFFLE_WORLD_ENTRANCES];
    const bool hasPuzzles = rando->randoSaveOptions[RO_SHUFFLE_WORLD_PUZZLES];
    const bool hasSwitches = rando->randoSaveOptions[RO_SHUFFLE_SWITCHES];
    if (!hasEntrances && !hasPuzzles && !hasSwitches) {
        return;
    }
    State owned = GetStartState(*rando);
    RandoItemId note = RI_UNKNOWN;
    for (const RandoItemId item : itemPool) {
        if (StaticData::Items[item].randoItemType == RITYPE_MUSIC_NOTE) {
            note = item;
        } else {
            Collect(owned, item);
        }
    }
    for (const RandoCheckId check : checkPool) {
        placement[check] = note;
    }
    const bool isGlitchless = rando->randoSaveOptions[RO_LOGIC] == RO_LOGIC_GLITCHLESS;
    std::mt19937 random(Hash(std::string(rando->seed) + " worlds") + attempt);
    for (uint32_t swap = 0; swap < swaps; swap++) {
        int8_t* order = rando->switches;
        uint32_t count = RANDO_SWITCHES;
        if (!hasSwitches || ((hasEntrances || hasPuzzles) && random() % 3 != 0)) {
            order = hasEntrances && (!hasPuzzles || random() % 2 == 0) ? rando->worldEntrances : rando->worldPuzzles;
            count = RANDO_WORLDS;
        }
        int8_t& a = order[random() % count];
        int8_t& b = order[random() % count];
        std::swap(a, b);
        if (isGlitchless && !IsBeatableOwning(owned, *rando, placement)) {
            std::swap(a, b);
        }
    }
}

void Generate(RandoSaveData* rando) {
    std::vector<RandoCheckId> checkPool;
    std::vector<RandoItemId> itemPool;
    GeneratePools(*rando, checkPool, itemPool);
    const bool movesAtMolehills = rando->randoSaveOptions[RO_SHUFFLE_MOLEHILLS] == RO_MOLEHILLS_BETWEEN_MOLEHILLS;
    const bool shufflesLayout = rando->randoSaveOptions[RO_SHUFFLE_WORLD_ENTRANCES] ||
                                rando->randoSaveOptions[RO_SHUFFLE_WORLD_PUZZLES] ||
                                rando->randoSaveOptions[RO_SHUFFLE_SWITCHES];
    const uint32_t attempts = shufflesLayout ? kLayoutFillAttempts : kFillAttempts;

    Placement vanilla{};
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        vanilla[id] = StaticData::Checks[id].randoItemId;
    }
    Placement placement = vanilla;
    if (rando->randoSaveOptions[RO_LOGIC] == RO_LOGIC_NO_LOGIC) {
        std::mt19937 random(Hash(rando->seed));
        PlaceNoteDoors(rando, 0);
        PlaceLayout(rando, 0, kLayoutSwaps, checkPool, itemPool, vanilla);
        ApplyNoLogic(checkPool, itemPool, placement, random, movesAtMolehills);
    } else {
        bool placed = false;
        for (uint32_t attempt = 0; attempt < attempts && !placed; attempt++) {
            std::mt19937 random(Hash(rando->seed) + attempt);
            PlaceNoteDoors(rando, attempt);
            const uint32_t swaps = shufflesLayout ? kLayoutSwaps >> (attempt / kAttemptsPerHalving) : 0;
            PlaceLayout(rando, attempt, swaps, checkPool, itemPool, vanilla);
            const size_t maxRepairs = swaps > 0 ? kLayoutRepairs : itemPool.size() * kItemRepairs;
            const State start = GetStartState(*rando);
            placement = vanilla;
            placed = ApplyGlitchlessLogic(start, checkPool, itemPool, placement, random, movesAtMolehills, maxRepairs);
        }
        if (!placed) {
            throw std::runtime_error("The items couldn't be placed. Try another seed.");
        }
    }
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const bool isPlaced = StaticData::IsPlacedBy(rando->randoSaveOptions, (RandoCheckId)id);
        rando->randoSaveChecks[id].randoItemId = isPlaced ? placement[id] : RI_UNKNOWN;
    }
}

} // namespace Logic
} // namespace Rando
