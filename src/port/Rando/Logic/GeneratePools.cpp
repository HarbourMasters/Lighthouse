#include "Logic.h"

#include "port/Rando/StaticData/StaticData.h"

namespace Rando {
namespace Logic {

void GeneratePools(const RandoSaveData& rando, std::vector<RandoCheckId>& checkPool,
                   std::vector<RandoItemId>& itemPool) {
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const StaticData::RandoStaticCheck& check = StaticData::Checks[id];
        if (StaticData::IsShuffledBy(rando.randoSaveOptions, check.randoCheckId)) {
            checkPool.push_back(check.randoCheckId);
            itemPool.push_back(check.randoItemId);
        }
    }
}

} // namespace Logic
} // namespace Rando
