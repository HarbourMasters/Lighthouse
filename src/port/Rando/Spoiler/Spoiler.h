#ifndef RANDO_SPOILER_H
#define RANDO_SPOILER_H


#include <nlohmann/json.hpp>

#include "port/Rando/Types.h"

namespace Rando {
namespace Spoiler {
nlohmann::ordered_json ToJSON(const RandoSaveData& rando);
void FromJSON(const nlohmann::json& j, RandoSaveData* rando);
} // namespace Spoiler
} // namespace Rando

#endif // RANDO_SPOILER_H
