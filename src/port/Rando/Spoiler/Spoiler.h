#ifndef RANDO_SPOILER_H
#define RANDO_SPOILER_H

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "port/Rando/Types.h"

namespace Rando {
namespace Spoiler {
nlohmann::ordered_json ToJSON(const RandoSaveData& rando, bool withProgress);
void FromJSON(const nlohmann::json& j, RandoSaveData* rando);

std::string GetLog(const RandoSaveData& rando);
bool WriteFile(const std::string& seed, const std::string& log);
void LoadFile(const std::string& fileName, RandoSaveData* rando);
const std::vector<std::string>& GetFiles();
void RefreshFiles();
} // namespace Spoiler
} // namespace Rando

#endif // RANDO_SPOILER_H
