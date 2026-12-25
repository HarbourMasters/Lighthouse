#include "Logic.h"

#include <utility>

#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"

namespace Rando {
namespace Logic {
void Shuffle(std::vector<RandoItemId>& items, std::mt19937& random) {
    for (size_t i = items.size(); i > 1; i--) {
        std::swap(items[i - 1], items[random() % i]);
    }
}

void Generate(RandoSaveData* rando) {
    std::vector<RandoCheckId> checkPool;
    std::vector<RandoItemId> itemPool;
    GeneratePools(*rando, checkPool, itemPool);

    Placement placement{};
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        placement[id] = StaticData::Checks[id].randoItemId;
    }
    std::mt19937 random(Hash(rando->seed));
    ApplyNoLogic(checkPool, itemPool, placement, random);
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        rando->randoSaveChecks[id].randoItemId =
            StaticData::Checks[id].randoOptionId != RO_MAX ? placement[id] : RI_UNKNOWN;
    }
}

} // namespace Logic
} // namespace Rando
