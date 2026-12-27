/*
 *  The rando's dialog lines, read from rando/lang/en_US.json in lighthouse.o2r.
 *
 *  {name}: the item (JIGGY)
 *  {a}:    the item with an article in front (A JIGGY)
 */

#include "RandoDialogs.h"

#include <algorithm>
#include <cctype>
#include <memory>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <ship/Context.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/type/Json.h>
#include <spdlog/fmt/fmt.h>
#include <spdlog/spdlog.h>

#include "port/Rando/ShuffleBehavior/DialogText.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ResourceHelpers.h"

namespace Rando {
namespace Dialogs {
constexpr const char* kLanguagePath = "rando/lang/en_US.json";

struct Line {
    int32_t box;
    int32_t index;
    std::optional<std::string> text;
};

struct Language {
    std::unordered_map<int32_t, std::vector<Line>> dialogs;
    std::unordered_map<std::string, std::string> sharedLines;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> items;
};

static std::vector<Line> ReadLines(const nlohmann::json& dialog) {
    std::vector<Line> lines;
    for (const auto& [place, text] : dialog.items()) {
        lines.push_back({ std::stoi(place), std::stoi(place.substr(place.find('.') + 1)),
                          text.is_null() ? std::nullopt : std::optional<std::string>(text.get<std::string>()) });
    }
    return lines;
}

static Language LoadLanguage() {
    Language language;
    auto initData = std::make_shared<Ship::ResourceInitData>();
    initData->Format = RESOURCE_FORMAT_BINARY;
    initData->Type = static_cast<uint32_t>(Ship::ResourceType::Json);
    initData->ResourceVersion = 0;
    try {
        const auto file = std::static_pointer_cast<Ship::Json>(
            Ship::Context::GetRawInstance()->GetResourceManager()->LoadResource(kLanguagePath, true, initData));
        if (file == nullptr) {
            throw std::runtime_error("it isn't in lighthouse.o2r");
        }
        const nlohmann::json& randomizer = file->Data.at("randomizer");
        randomizer.at("shared_lines").get_to(language.sharedLines);
        if (randomizer.contains("items")) {
            randomizer.at("items").get_to(language.items);
        }
        if (randomizer.contains("dialogs")) {
            for (const auto& [name, dialog] : randomizer.at("dialogs").items()) {
                try {
                    language.dialogs[std::stoi(name, nullptr, 16)] = ReadLines(dialog);
                } catch (const std::exception& e) {
                    SPDLOG_ERROR("Can't read {} in {}: {}", name, kLanguagePath, e.what());
                }
            }
        }
    } catch (const std::exception& e) { SPDLOG_ERROR("Can't read {}: {}", kLanguagePath, e.what()); }
    return language;
}

static const Language& GetLanguage() {
    static const Language language = LoadLanguage();
    return language;
}

static std::string GetItemForm(RandoItemId randoItemId, const std::string& form) {
    const StaticData::RandoStaticItem& item = StaticData::Items[randoItemId];
    const auto forms = GetLanguage().items.find(item.key);
    if (forms != GetLanguage().items.end() && forms->second.contains(form)) {
        return forms->second.at(form);
    }
    std::string name = form == "a" ? StaticData::GetNameWithArticle(randoItemId) : item.name;
    const size_t world = name.find(" (");
    if (world != std::string::npos && name.back() == ')') {
        name.pop_back();
        name.replace(world, 2, " for ");
    }
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::toupper(c); });
    return ResourceMgr_GetLangString(name.c_str());
}

static std::string FillPlaceholders(std::string text, RandoItemId randoItemId) {
    size_t open = text.find('{');
    while (open != std::string::npos) {
        const size_t close = text.find('}', open);
        if (close == std::string::npos) {
            break;
        }
        const std::string form = GetItemForm(randoItemId, text.substr(open + 1, close - open - 1));
        text.replace(open, close - open + 1, form);
        open = text.find('{', open + form.size());
    }
    return text;
}

std::string ReplaceLines(const char* dialog, int32_t asset, RandoItemId randoItemId) {
    const auto replaced = GetLanguage().dialogs.find(asset);
    if (replaced == GetLanguage().dialogs.end()) {
        return "";
    }
    DialogLines lines = ParseDialog(dialog);
    std::vector<std::pair<int32_t, int32_t>> removed;
    for (const Line& line : replaced->second) {
        if (line.box < 0 || line.box >= (int32_t)lines.size() || line.index < 0 ||
            line.index >= (int32_t)lines[line.box].size()) {
            return "";
        }
        DialogLine& target = lines[line.box][line.index];
        if (line.text && IsSpoken(target)) {
            target.text = FillPlaceholders(ResourceMgr_GetLangString(line.text->c_str()), randoItemId);
        } else if (!line.text && target.command == kCodeWord) {
            removed.push_back({ line.box, line.index });
        } else {
            return "";
        }
    }
    std::sort(removed.rbegin(), removed.rend());
    for (const auto& [box, index] : removed) {
        lines[box].erase(lines[box].begin() + index);
    }
    return MakeDialog(lines);
}

std::string GetSharedLine(const char* key, RandoItemId randoItemId) {
    const auto line = GetLanguage().sharedLines.find(key);
    if (line == GetLanguage().sharedLines.end()) {
        return "";
    }
    return FillPlaceholders(ResourceMgr_GetLangString(line->second.c_str()), randoItemId);
}

} // namespace Dialogs

} // namespace Rando
