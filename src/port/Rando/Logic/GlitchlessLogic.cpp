#include "Logic.h"

#include <algorithm>

namespace Rando {
namespace Logic {
constexpr int32_t kMaxRun = 64;
constexpr int32_t kMovesAWorld = 3;
constexpr int32_t kMovesOutsideWorlds = 1;

static const std::bitset<RC_MAX> kEveryCheck = std::bitset<RC_MAX>().set();

static int32_t GetPlaceOrder(RandoItemId randoItemId) {
    switch (StaticData::Items[randoItemId].randoItemType) {
        case RITYPE_MUSIC_NOTE:
            return 0;
        case RITYPE_ABILITY:
        case RITYPE_TRANSFORMATION:
            return 1;
        case RITYPE_JIGGY:
            return 2;
        case RITYPE_MUMBO_TOKEN:
            return 3;
        default:
            return 4;
    }
}

static std::array<int32_t, RI_MAX> GetItemKinds(const std::vector<RandoItemId>& itemPool) {
    std::array<int32_t, RI_MAX> kinds;
    kinds.fill(-1);
    std::vector<State> changes = { State() };
    for (const RandoItemId item : itemPool) {
        if (kinds[item] >= 0) {
            continue;
        }
        State change;
        Collect(change, item);
        const auto known = std::find(changes.begin(), changes.end(), change);
        kinds[item] = (int32_t)(known - changes.begin());
        if (known == changes.end()) {
            changes.push_back(change);
        }
    }
    return kinds;
}

static std::bitset<RC_MAX> SweepOwning(const State& start, const std::vector<RandoItemId>& itemPool,
                                       const Placement& placement, const std::array<int32_t, RI_MAX>& kinds,
                                       int32_t kind, int32_t withheld) {
    State state = start;
    for (const RandoItemId item : itemPool) {
        if (withheld > 0 && kinds[item] == kind) {
            withheld--;
        } else {
            Collect(state, item);
        }
    }
    return Sweep(state, placement, kEveryCheck);
}

static bool IsMove(RandoItemId randoItemId) {
    return StaticData::Items[randoItemId].randoItemType == RITYPE_ABILITY;
}

static std::array<int32_t, LEVEL_D_CUTSCENE + 1> GetRoomForMoves(const std::vector<RandoCheckId>& checkPool,
                                                                 const Placement& placement, bool hasBundles) {
    std::array<int32_t, LEVEL_D_CUTSCENE + 1> room;
    room.fill(kMovesAWorld);
    if (hasBundles) {
        room[LEVEL_B_SPIRAL_MOUNTAIN] = kMovesOutsideWorlds;
        room[LEVEL_6_LAIR] = kMovesOutsideWorlds;
    }
    for (const RandoCheckId check : checkPool) {
        room[StaticData::Checks[check].levelId] -= IsMove(placement[check]);
    }
    return room;
}

static bool FitsCheck(RandoCheckId randoCheckId, RandoItemId randoItemId, bool movesAtMolehills,
                      const Placement& placement, const std::array<int32_t, LEVEL_D_CUTSCENE + 1>& room) {
    const StaticData::RandoStaticCheck& check = StaticData::Checks[randoCheckId];
    if (movesAtMolehills) {
        return (check.randoCheckType == RCTYPE_MOLEHILL) == IsMove(randoItemId);
    }
    return !IsMove(randoItemId) || room[check.levelId] + IsMove(placement[randoCheckId]) > 0;
}

bool ApplyGlitchlessLogic(const State& start, const std::vector<RandoCheckId>& checkPool,
                          std::vector<RandoItemId> itemPool, Placement& placement, std::mt19937& random,
                          bool movesAtMolehills) {
    for (const RandoCheckId check : checkPool) {
        placement[check] = RI_UNKNOWN;
    }
    Shuffle(itemPool, random);
    std::stable_sort(itemPool.begin(), itemPool.end(),
                     [](RandoItemId a, RandoItemId b) { return GetPlaceOrder(a) > GetPlaceOrder(b); });
    const std::array<int32_t, RI_MAX> kinds = GetItemKinds(itemPool);

    const std::bitset<RC_MAX> reachedOwningAll = SweepOwning(start, itemPool, placement, kinds, 0, 0);
    std::bitset<RC_MAX> reachedInRun;
    int32_t runKind = 0;
    int32_t runLeft = 0;
    std::array<int32_t, RI_MAX> held{};
    std::array<int32_t, RI_MAX> failed;
    failed.fill(kMaxRun + 1);

    const size_t maxRepairs = itemPool.size() * 4;
    size_t repairs = 0;
    while (!itemPool.empty()) {
        const RandoItemId item = itemPool.back();
        itemPool.pop_back();
        const int32_t kind = kinds[item];
        if (kind != 0 && kind == runKind && runLeft > 0) {
            runLeft--;
        } else if (kind != 0) {
            reachedInRun = SweepOwning(start, itemPool, placement, kinds, kind, 0);
            runKind = kind;
            runLeft = 0;
            int32_t next = 0;
            for (auto unplaced = itemPool.rbegin(); unplaced != itemPool.rend() && next < kMaxRun; unplaced++) {
                if (kinds[*unplaced] == kind) {
                    next++;
                } else if (kinds[*unplaced] != 0) {
                    break;
                }
            }
            const int32_t withheld = std::min(next, (held[kind] + failed[kind]) / 2);
            if (withheld > 0) {
                if (SweepOwning(start, itemPool, placement, kinds, kind, withheld) == reachedInRun) {
                    runLeft = withheld;
                    held[kind] = std::max(held[kind], withheld);
                } else {
                    failed[kind] = withheld;
                    held[kind] = std::min(held[kind], withheld / 2);
                }
            }
        }
        const std::bitset<RC_MAX>& reached = kind == 0 ? reachedOwningAll : reachedInRun;
        const std::array<int32_t, LEVEL_D_CUTSCENE + 1> room =
            GetRoomForMoves(checkPool, placement, start.notesPerItem > 1);
        std::vector<RandoCheckId> open;
        for (const RandoCheckId check : checkPool) {
            if (placement[check] == RI_UNKNOWN && reached[check] &&
                FitsCheck(check, item, movesAtMolehills, placement, room)) {
                open.push_back(check);
            }
        }
        if (open.empty()) {
            std::vector<RandoCheckId> filled;
            for (const RandoCheckId check : checkPool) {
                if (placement[check] != RI_UNKNOWN && placement[check] != item &&
                    FitsCheck(check, item, movesAtMolehills, placement, room)) {
                    filled.push_back(check);
                }
            }
            if (filled.empty() || ++repairs > maxRepairs) {
                return false;
            }
            const RandoCheckId check = filled[random() % filled.size()];
            itemPool.push_back(placement[check]);
            if (reached[check]) {
                placement[check] = item;
            } else {
                placement[check] = RI_UNKNOWN;
                itemPool.push_back(item);
            }
            runLeft = 0;
            continue;
        }
        placement[open[random() % open.size()]] = item;
    }

    State state = start;
    const std::bitset<RC_MAX> reached = Sweep(state, placement, kEveryCheck);
    for (const RandoCheckId check : checkPool) {
        if (!reached[check]) {
            return false;
        }
    }
    return state.events[kGoalEvent];
}

} // namespace Logic
} // namespace Rando
