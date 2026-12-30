#ifndef RANDO_LOGIC_H
#define RANDO_LOGIC_H

#include <array>
#include <bitset>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "port/Rando/StaticData/StaticData.h"
#include "port/Rando/Types.h"

extern "C" {
#include "core2/abilityprogress.h"
}

namespace Rando {
namespace Logic {

enum NoteDoor {
    NOTE_DOOR_50,
    NOTE_DOOR_180,
    NOTE_DOOR_260,
    NOTE_DOOR_350,
    NOTE_DOOR_450,
    NOTE_DOOR_640,
    NOTE_DOOR_765,
    NOTE_DOOR_810,
};

constexpr std::array<int16_t, RANDO_NOTE_DOORS> kNoteDoors = { 50, 180, 260, 350, 450, 640, 765, 810 };

constexpr std::array<int8_t, RANDO_WORLDS> kWorldOrder = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };
constexpr std::array<int8_t, RANDO_SWITCHES> kSwitchOrder = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14 };

constexpr int32_t kNotesALevel = 100;

// How many notes one note item is worth. Only shuffled notes are bundled.
inline int32_t GetNotesPerItem(const int32_t* options) {
    const int32_t size = options[RO_NOTE_BUNDLE_SIZE];
    return options[RO_SHUFFLE_MUSIC_NOTES] && (size == 10 || size == 20) ? size : 1;
}

struct State {
    std::bitset<ABILITY_13_1ST_NOTEDOOR + 1> abilities;
    int16_t jiggies = 0;
    int32_t notes = 0;
    int16_t notesPerItem = 1;
    int16_t tokens = 0;
    std::array<int8_t, LEVEL_D_CUTSCENE + 1> jinjos{};
    std::bitset<TRANSFORM_7_WISHWASHY + 1> transformations;
    std::array<int16_t, RANDO_NOTE_DOORS> noteDoors = kNoteDoors;
    std::array<int8_t, RANDO_WORLDS> worldEntrances = kWorldOrder;
    std::array<int8_t, RANDO_WORLDS> worldPuzzles = kWorldOrder;
    std::array<int8_t, RANDO_SWITCHES> switches = kSwitchOrder;
    bool hasShuffledEntrances = false;
    std::bitset<RA_MAX> events;
    std::bitset<RR_MAX> regions;
    bool operator==(const State& other) const {
        return abilities == other.abilities && jiggies == other.jiggies && notes == other.notes &&
               tokens == other.tokens && jinjos == other.jinjos && transformations == other.transformations &&
               noteDoors == other.noteDoors && worldEntrances == other.worldEntrances &&
               worldPuzzles == other.worldPuzzles && switches == other.switches &&
               hasShuffledEntrances == other.hasShuffledEntrances && events == other.events && regions == other.regions;
    }
};

using Rule = bool (*)(const State& state);

struct CheckRule {
    RandoCheckId randoCheckId;
    Rule rule;
    const char* text;
};

struct ConnectionRule {
    RandoRegionId randoRegionId;
    Rule rule;
    const char* text;
};

struct EventRule {
    RandoEventId randoEventId;
    Rule rule;
    const char* text;
};

struct Region {
    const char* name = "";
    std::vector<CheckRule> checks;
    std::vector<ConnectionRule> connections;
    std::vector<EventRule> events;
};

using Placement = std::array<RandoItemId, RC_MAX>;

constexpr RandoRegionId kStartRegion = RR_SPIRAL_MOUNTAIN_ENTRANCE;
constexpr RandoEventId kGoalEvent = RA_GAME_COMPLETE;

// A lesson's other moves, learned with the one it's named for.
constexpr std::pair<enum ability_e, enum ability_e> kTaughtWith[] = {
    { ABILITY_4_CLAW_SWIPE, ABILITY_C_ROLL },
    { ABILITY_4_CLAW_SWIPE, ABILITY_B_RATATAT_RAP },
    { ABILITY_8_FLAP_FLIP, ABILITY_A_HOLD_A_JUMP_HIGHER },
    { ABILITY_8_FLAP_FLIP, ABILITY_7_FEATHERY_FLAP },
};

extern Region Regions[RR_MAX];
extern const char* const EventNames[RA_MAX];

// clang-format off
#define CHECK(check, condition) { check, [](const State& state) -> bool { return condition; }, #condition }
#define CONNECTION(region, condition) { region, [](const State& state) -> bool { return condition; }, #condition }
#define EVENT(event, condition) { event, [](const State& state) -> bool { return condition; }, #condition }
// clang-format on

bool CanBreakObject(const State& state, RandoEventId objectType);
bool CanKillEnemy(const State& state, enum actor_e enemyType);
bool CanOpenWorld(const State& state, enum level_e levelId);
bool CanUseTransformation(const State& state, enum transformation_e transId);
int32_t GetTokenTotal(int32_t price);
int32_t GetTransformationCost(enum transformation_e transId);

#define CAN_ACCESS(accessId) (state.events[accessId])

#define CAN_ACCESS_REGION(randoRegionId) (state.regions[randoRegionId])

#define CAN_ATTACK                                                                                                   \
    (CAN_USE_ABILITY(ABILITY_B_RATATAT_RAP) || CAN_USE_ABILITY(ABILITY_4_CLAW_SWIPE) ||                              \
     CAN_USE_ABILITY(ABILITY_6_EGGS) || CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER) || CAN_USE_ABILITY(ABILITY_C_ROLL) || \
     CAN_USE_ABILITY(ABILITY_12_WONDERWING) || CAN_USE_ABILITY(ABILITY_0_BARGE))

#define CAN_EXTEND_JUMP_DISTANCE                                                           \
    (CAN_USE_ABILITY(ABILITY_7_FEATHERY_FLAP) || CAN_USE_ABILITY(ABILITY_B_RATATAT_RAP) || \
     CAN_USE_ABILITY(ABILITY_10_TALON_TROT))

#define CAN_BREAK_OBJECT(objectType) Rando::Logic::CanBreakObject(state, objectType)
#define CAN_COLLECT_JINJOS(levelId) (state.jinjos[levelId] >= 5)
#define CAN_KILL_ENEMY(enemyType) Rando::Logic::CanKillEnemy(state, enemyType)
#define CAN_PAY_MUMBO(transId) (state.tokens >= Rando::Logic::GetTransformationCost(transId))
#define CAN_UNLOCK_NOTE_DOOR(noteCount) \
    (state.notes >= state.noteDoors[Rando::Logic::NOTE_DOOR_##noteCount] && CAN_ACCESS(RA_NOTE_DOOR_##noteCount))
#define CAN_UNLOCK_WORLD(levelId) Rando::Logic::CanOpenWorld(state, levelId)
#define CAN_USE_ABILITY(abilityId) (state.abilities[abilityId])
#define CAN_USE_TRANSFORMATION(transId) Rando::Logic::CanUseTransformation(state, transId)

void Shuffle(std::vector<RandoItemId>& items, std::mt19937& random);
State GetStartState(const RandoSaveData& rando);
void Collect(State& state, RandoItemId randoItemId);
std::bitset<RC_MAX> Sweep(State& state, const Placement& placement, const std::bitset<RC_MAX>& counted);
std::bitset<RC_MAX> GetStartChecks(const RandoSaveData& rando, enum level_e levelId);
// What the file's received items add up to, on top of what it started with.
State GetReceivedState(const RandoSaveData& rando);
std::bitset<RC_MAX> GetChecksInLogic(const RandoSaveData& rando);
void Generate(RandoSaveData* rando);

void GeneratePools(const RandoSaveData& rando, std::vector<RandoCheckId>& checkPool,
                   std::vector<RandoItemId>& itemPool);
void ApplyNoLogic(std::vector<RandoCheckId> checkPool, std::vector<RandoItemId> itemPool, Placement& placement,
                  std::mt19937& random, bool movesAtMolehills);
bool ApplyGlitchlessLogic(const State& start, const std::vector<RandoCheckId>& checkPool,
                          std::vector<RandoItemId> itemPool, Placement& placement, std::mt19937& random,
                          bool movesAtMolehills, size_t maxRepairs);

std::vector<std::string> Validate();
} // namespace Logic
} // namespace Rando

#endif // RANDO_LOGIC_H
