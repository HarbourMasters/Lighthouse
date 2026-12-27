#include "Logic.h"

#include <algorithm>

namespace Rando {
namespace Logic {

void ApplyNoLogic(std::vector<RandoCheckId> checkPool, std::vector<RandoItemId> itemPool, Placement& placement,
                  std::mt19937& random, bool movesAtMolehills) {
    Shuffle(itemPool, random);
    if (movesAtMolehills) {
        std::stable_partition(checkPool.begin(), checkPool.end(), [](RandoCheckId check) {
            return StaticData::Checks[check].randoCheckType == RCTYPE_MOLEHILL;
        });
        std::stable_partition(itemPool.begin(), itemPool.end(),
                              [](RandoItemId item) { return StaticData::Items[item].randoItemType == RITYPE_ABILITY; });
    }
    for (size_t i = 0; i < checkPool.size(); i++) {
        placement[checkPool[i]] = itemPool[i];
    }
}

} // namespace Logic
} // namespace Rando
