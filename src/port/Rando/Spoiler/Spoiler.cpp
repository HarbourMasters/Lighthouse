#include "Spoiler.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>

#include <ship/Context.h>
#include <spdlog/fmt/fmt.h>
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"

using nlohmann::json;
using nlohmann::ordered_json;
namespace fs = std::filesystem;

namespace Rando {
namespace Spoiler {
constexpr int32_t kVersion = 1;
constexpr const char* kFileType = "LIGHTHOUSE_RANDO_SPOILER";
constexpr const char* kLairSwitchNames[] = { "Click Clock Wood Puzzle", "Water Level 1",
                                             "Shock Jump Pad",          "Pipes to Clanker's Cavern",
                                             "Pipe to Brentilda",       "Bubblegloop Swamp Puzzle Grate" };
static std::vector<std::string> sFiles;

static fs::path Folder() {
    return Ship::Context::GetPathRelativeToAppDirectory("randomizer");
}

static fs::path FilePath(const std::string& fileName) {
    return Folder() / fs::path(std::u8string(fileName.begin(), fileName.end()));
}

static ordered_json CountsToJSON(const uint16_t (&counts)[RI_MAX]) {
    ordered_json j = ordered_json::object();
    for (int32_t id = RI_UNKNOWN + 1; id < RI_MAX; id++) {
        if (counts[id] != 0) {
            j[StaticData::Items[id].key] = counts[id];
        }
    }
    return j;
}

static void CountsFromJSON(const json& j, uint16_t (&counts)[RI_MAX]) {
    for (const auto& saved : j.items()) {
        const RandoItemId item = StaticData::GetItemByKey(saved.key());
        if (item == RI_UNKNOWN) {
            throw std::runtime_error("This build doesn't have " + saved.key() + ".");
        }
        counts[item] = saved.value().get<uint16_t>();
    }
}

static const char* GetPlaceName(int32_t place) {
    return place < RANDO_WORLDS ? StaticData::Worlds[place].name : kLairSwitchNames[place - RANDO_WORLDS];
}

static int32_t GetPlaceByName(const std::string& name) {
    const auto lairSwitch = std::find(std::begin(kLairSwitchNames), std::end(kLairSwitchNames), name);
    if (lairSwitch != std::end(kLairSwitchNames)) {
        return RANDO_WORLDS + (int32_t)(lairSwitch - std::begin(kLairSwitchNames));
    }
    const int32_t world = StaticData::GetWorldByName(name);
    return world < RANDO_WORLDS ? world : RANDO_SWITCHES;
}

template <size_t N> static ordered_json OrderToJSON(const int8_t (&order)[N]) {
    ordered_json j = ordered_json::object();
    for (size_t place = 0; place < N; place++) {
        j[GetPlaceName((int32_t)place)] = GetPlaceName(order[place]);
    }
    return j;
}

template <size_t N> static void OrderFromJSON(const json& j, const char* key, const char* kind, int8_t (&order)[N]) {
    std::copy_n(Logic::kSwitchOrder.begin(), N, order);
    if (!j.contains(key)) {
        return;
    }
    for (const auto& saved : j.at(key).items()) {
        const std::string held = saved.value().get<std::string>();
        const size_t place = (size_t)GetPlaceByName(saved.key());
        if (place >= N || (size_t)GetPlaceByName(held) >= N) {
            throw std::runtime_error("This build doesn't have " + (place >= N ? saved.key() : held) + ".");
        }
        order[place] = (int8_t)GetPlaceByName(held);
    }
    if (!std::is_permutation(std::begin(order), std::end(order), Logic::kSwitchOrder.begin())) {
        throw std::runtime_error(std::string("Its ") + kind + " don't match this build's.");
    }
}

ordered_json ToJSON(const RandoSaveData& rando, bool withProgress) {
    ordered_json checks = ordered_json::object();
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const RandoSaveCheck& check = rando.randoSaveChecks[id];
        if (check.randoItemId != RI_UNKNOWN) {
            ordered_json& saved = checks[StaticData::Checks[id].key];
            saved["item"] = StaticData::Items[check.randoItemId].key;
            const RandoSaveLabel& label = rando.randoSaveLabels[id];
            if (label.itemName[0] != '\0') {
                saved["itemName"] = label.itemName;
                saved["playerName"] = label.playerName;
            }
            if (withProgress) {
                saved["received"] = check.received;
                if (check.skipped) {
                    saved["skipped"] = true;
                }
                if (check.eligible) {
                    saved["eligible"] = true;
                }
            }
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
    j["noteDoors"] = rando.noteDoors;
    j["worldEntrances"] = OrderToJSON(rando.worldEntrances);
    j["worldPuzzles"] = OrderToJSON(rando.worldPuzzles);
    j["switches"] = OrderToJSON(rando.switches);
    j["checks"] = checks;
    if (withProgress && rando.nextOutsideIndex != 0) {
        j["outsideItems"] = CountsToJSON(rando.outsideItems);
        j["pendingTraps"] = CountsToJSON(rando.pendingTraps);
        j["nextOutsideIndex"] = rando.nextOutsideIndex;
    }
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
    const std::vector<int16_t> noteDoors =
        j.value("noteDoors", std::vector<int16_t>(Logic::kNoteDoors.begin(), Logic::kNoteDoors.end()));
    if (noteDoors.size() != RANDO_NOTE_DOORS) {
        throw std::runtime_error("Its note doors don't match this build's.");
    }
    std::copy(noteDoors.begin(), noteDoors.end(), rando->noteDoors);
    OrderFromJSON(j, "worldEntrances", "worlds", rando->worldEntrances);
    OrderFromJSON(j, "worldPuzzles", "worlds", rando->worldPuzzles);
    OrderFromJSON(j, "switches", "switches", rando->switches);
    for (const auto& saved : j.at("checks").items()) {
        const RandoCheckId check = StaticData::GetCheckByKey(saved.key());
        const RandoItemId item = StaticData::GetItemByKey(saved.value().at("item").get<std::string>());
        if (check == RC_UNKNOWN || item == RI_UNKNOWN) {
            const std::string missing = check == RC_UNKNOWN ? saved.key() : saved.value().at("item").get<std::string>();
            throw std::runtime_error("This build doesn't have " + missing + ".");
        }
        rando->randoSaveChecks[check] = { item, saved.value().value("received", false),
                                          saved.value().value("skipped", false),
                                          saved.value().value("eligible", false) };
        SetLabel(rando, check, saved.value().value("itemName", ""), saved.value().value("playerName", ""));
    }
    if (j.contains("outsideItems")) {
        CountsFromJSON(j.at("outsideItems"), rando->outsideItems);
    }
    if (j.contains("pendingTraps")) {
        CountsFromJSON(j.at("pendingTraps"), rando->pendingTraps);
    }
    rando->nextOutsideIndex = j.value("nextOutsideIndex", 0);
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        if (StaticData::IsPlacedBy(rando->randoSaveOptions, (RandoCheckId)id) &&
            rando->randoSaveChecks[id].randoItemId == RI_UNKNOWN) {
            throw std::runtime_error(std::string("It leaves out ") + StaticData::Checks[id].key + ".");
        }
    }
}

std::string GetLog(const RandoSaveData& rando) {
    ordered_json j = ordered_json::object();
    j["type"] = kFileType;
    j.update(ToJSON(rando, false));
    return j.dump(4);
}

bool WriteFile(const std::string& seed, const std::string& log) {
    std::error_code ec;
    fs::create_directories(Folder(), ec);
    for (int32_t number = 1;; number++) {
        const fs::path path =
            FilePath(number == 1 ? fmt::format("{}.json", seed) : fmt::format("{}-{}.json", seed, number));
        std::ifstream written(path, std::ios::binary);
        if (!written) {
            std::ofstream file(path, std::ios::binary);
            file << log;
            file.close();
            return !file.fail();
        }
        if (std::string(std::istreambuf_iterator<char>(written), {}) == log) {
            return true;
        }
    }
}

void LoadFile(const std::string& fileName, RandoSaveData* rando) {
    if (fileName.empty()) {
        throw std::runtime_error("Pick a spoiler log first.");
    }
    std::ifstream file(FilePath(fileName));
    if (!file) {
        throw std::runtime_error("It can't be opened.");
    }
    try {
        const json j = json::parse(file);
        if (j.value("type", "") != kFileType) {
            throw std::runtime_error("It isn't a Lighthouse spoiler log.");
        }
        FromJSON(j, rando);
        for (RandoSaveCheck& check : rando->randoSaveChecks) {
            check = { check.randoItemId };
        }
    } catch (const json::exception&) { throw std::runtime_error("It's damaged."); }
}

const std::vector<std::string>& GetFiles() {
    return sFiles;
}

void RefreshFiles() {
    sFiles.clear();
    std::error_code ec;
    for (fs::directory_iterator entry(Folder(), ec), end; !ec && entry != end; entry.increment(ec)) {
        if (entry->path().extension() == ".json") {
            const std::u8string name = entry->path().filename().u8string();
            sFiles.emplace_back(name.begin(), name.end());
        }
    }
    std::sort(sFiles.begin(), sFiles.end());
}

} // namespace Spoiler
} // namespace Rando
