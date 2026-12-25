#include "Spoiler.h"

#include <stdexcept>
#include <string>

#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"

using nlohmann::json;
using nlohmann::ordered_json;

namespace Rando {
namespace Spoiler {
constexpr int32_t kVersion = 1;

ordered_json ToJSON(const RandoSaveData& rando) {
    ordered_json checks = ordered_json::object();
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const RandoSaveCheck& check = rando.randoSaveChecks[id];
        if (check.randoItemId != RI_UNKNOWN) {
            ordered_json& saved = checks[StaticData::Checks[id].key];
            saved["item"] = StaticData::Items[check.randoItemId].key;
            saved["received"] = check.received;
        }
    }
    ordered_json options = ordered_json::object();
    for (const StaticData::RandoStaticOption& option : StaticData::Options) {
        options[option.name] = rando.randoSaveOptions[option.randoOptionId];
    }
    ordered_json j = ordered_json::object();
    j["version"] = kVersion;
    j["seed"] = rando.seed;
    j["options"] = options;
    j["checks"] = checks;
    return j;
}

void FromJSON(const json& j, RandoSaveData* rando) {
    if (j.at("version").get<int32_t>() != kVersion) {
        throw std::runtime_error("It's from another version of the randomizer.");
    }
    const std::string seed = NormalizeSeed(j.at("seed").get<std::string>());
    if (seed.empty()) {
        throw std::runtime_error("It doesn't have a seed.");
    }
    *rando = {};
    seed.copy(rando->seed, sizeof(rando->seed) - 1);
    for (const StaticData::RandoStaticOption& option : StaticData::Options) {
        rando->randoSaveOptions[option.randoOptionId] = option.defaultValue;
    }
    if (j.contains("options")) {
        for (const auto& saved : j.at("options").items()) {
            const RandoOptionId option = StaticData::GetOptionByName(saved.key());
            if (option == RO_MAX) {
                throw std::runtime_error("This build doesn't have " + saved.key() + ".");
            }
            rando->randoSaveOptions[option] = saved.value().get<int32_t>();
        }
    }
    for (const auto& saved : j.at("checks").items()) {
        const RandoCheckId check = StaticData::GetCheckByKey(saved.key());
        const RandoItemId item = StaticData::GetItemByKey(saved.value().at("item").get<std::string>());
        if (check == RC_UNKNOWN || item == RI_UNKNOWN) {
            const std::string missing = check == RC_UNKNOWN ? saved.key() : saved.value().at("item").get<std::string>();
            throw std::runtime_error("This build doesn't have " + missing + ".");
        }
        rando->randoSaveChecks[check] = { item, saved.value().value("received", false) };
    }
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        if (StaticData::Checks[id].randoOptionId != RO_MAX && rando->randoSaveChecks[id].randoItemId == RI_UNKNOWN) {
            throw std::runtime_error(std::string("It leaves out ") + StaticData::Checks[id].key + ".");
        }
    }
}

} // namespace Spoiler

} // namespace Rando
