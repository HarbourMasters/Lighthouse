#include "Logic.h"

#include <algorithm>

namespace Rando {
namespace Logic {
static int32_t GetPlaceOrder(RandoItemId randoItemId) {
    switch (StaticData::Items[randoItemId].randoItemType) {
        case RITYPE_ABILITY:
            return 0;
        case RITYPE_JIGGY:
            return 1;
        case RITYPE_MUMBO_TOKEN:
            return 2;
        default:
            return 3;
    }
}

bool ApplyGlitchlessLogic(const std::vector<RandoCheckId>& checkPool, std::vector<RandoItemId> itemPool,
                          Placement& placement, std::mt19937& random) {
    for (const RandoCheckId check : checkPool) {
        placement[check] = RI_UNKNOWN;
    }
    Shuffle(itemPool, random);
    std::stable_sort(itemPool.begin(), itemPool.end(),
                     [](RandoItemId a, RandoItemId b) { return GetPlaceOrder(a) > GetPlaceOrder(b); });
    std::bitset<RC_MAX> everyCheck;
    everyCheck.set();
    const size_t maxRepairs = itemPool.size() * 4;
    size_t repairs = 0;
    while (!itemPool.empty()) {
        const RandoItemId item = itemPool.back();
        itemPool.pop_back();
        State state;
        for (const RandoItemId unplaced : itemPool) {
            Collect(state, unplaced);
        }
        const std::bitset<RC_MAX> reached = Sweep(state, placement, everyCheck);
        std::vector<RandoCheckId> open;
        for (const RandoCheckId check : checkPool) {
            if (placement[check] == RI_UNKNOWN && reached[check]) {
                open.push_back(check);
            }
        }
        if (open.empty()) {
            std::vector<RandoCheckId> filled;
            for (const RandoCheckId check : checkPool) {
                if (placement[check] != RI_UNKNOWN && placement[check] != item) {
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
            continue;
        }
        placement[open[random() % open.size()]] = item;
    }

    State state;
    const std::bitset<RC_MAX> reached = Sweep(state, placement, everyCheck);
    for (const RandoCheckId check : checkPool) {
        if (!reached[check]) {
            return false;
        }
    }
    return state.events[kGoalEvent];
}

} // namespace Logic
} // namespace Rando
