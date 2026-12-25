#ifndef RANDO_LOGIC_H
#define RANDO_LOGIC_H

#include <array>
#include <random>
#include <vector>

#include "port/Rando/Types.h"

namespace Rando {
namespace Logic {
using Placement = std::array<RandoItemId, RC_MAX>;

void Shuffle(std::vector<RandoItemId>& items, std::mt19937& random);
void Generate(RandoSaveData* rando);

void GeneratePools(const RandoSaveData& rando, std::vector<RandoCheckId>& checkPool,
                   std::vector<RandoItemId>& itemPool);
void ApplyNoLogic(const std::vector<RandoCheckId>& checkPool, std::vector<RandoItemId> itemPool, Placement& placement,
                  std::mt19937& random);
} // namespace Logic
} // namespace Rando

#endif // RANDO_LOGIC_H
