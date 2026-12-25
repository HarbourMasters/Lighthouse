#include "Logic.h"

#include "port/Rando/StaticData/StaticData.h"

namespace Rando {
namespace Logic {
void Generate(RandoSaveData* rando) {
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const StaticData::RandoStaticCheck& check = StaticData::Checks[id];
        rando->randoSaveChecks[id].randoItemId = check.randoOptionId != RO_MAX ? check.randoItemId : RI_UNKNOWN;
    }
}

} // namespace Logic

} // namespace Rando
