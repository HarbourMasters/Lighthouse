/*
 *  The rando's dialog lines, read from the lang files in lighthouse.o2r.
 *
 *  {name}: the item (JIGGY)
 *  {a}:    the item with an article in front (A JIGGY)
 *
 *  A bundle of notes is named by its count, for both.
 *
 *  Another player's item is named by its label (HOOKSHOT FOR ALICE), left to
 *  the characters the dialog font draws.
 *
 *  A language's "glyphs" put a line's characters in its dialog font's slots,
 *  and its "line_start" begins every line.
 */

#include "RandoDialogs.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

#include <libultraship/bridge/consolevariablebridge.h>
#include <nlohmann/json.hpp>
#include <ship/Context.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/type/Json.h>
#include <spdlog/fmt/fmt.h>
#include <spdlog/spdlog.h>
#include "port/Localization/Language.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Rando.h"
#include "port/Rando/ShuffleBehavior/DialogText.h"
#include "port/Rando/ShuffleBehavior/Spots.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ResourceHelpers.h"
#include "port/UI/cvar_prefixes.h"

namespace Rando {
namespace Dialogs {
constexpr const char* kLanguageFiles = "rando/lang/*";
constexpr const char* kDefaultLanguage = "English (US)";
constexpr const char* kWorldForm = "{item} FOR {world}";
constexpr std::string_view kNameCharacters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!',-.?";

struct Line {
    int32_t box;
    int32_t index;
    std::optional<std::string> text;
};

struct Language {
    std::unordered_map<int32_t, std::vector<Line>> dialogs;
    std::unordered_map<std::string, std::string> sharedLines;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> items;
    std::unordered_map<std::string, std::string> glyphs;
    std::string lineStart;
};

static std::vector<Line> ReadLines(const nlohmann::json& dialog) {
    std::vector<Line> lines;
    for (const auto& [place, text] : dialog.items()) {
        lines.push_back({ std::stoi(place), std::stoi(place.substr(place.find('.') + 1)),
                          text.is_null() ? std::nullopt : std::optional<std::string>(text.get<std::string>()) });
    }
    return lines;
}

static Language ReadLanguage(const nlohmann::json& file, const std::string& path) {
    Language language;
    const nlohmann::json& randomizer = file.at("randomizer");
    randomizer.at("shared_lines").get_to(language.sharedLines);
    if (randomizer.contains("items")) {
        randomizer.at("items").get_to(language.items);
    }
    if (randomizer.contains("dialogs")) {
        for (const auto& [name, dialog] : randomizer.at("dialogs").items()) {
            try {
                language.dialogs[std::stoi(name, nullptr, 16)] = ReadLines(dialog);
            } catch (const std::exception& e) { SPDLOG_ERROR("[Rando] Can't read {} in {}: {}", name, path, e.what()); }
        }
    }
    if (file.contains("glyphs")) {
        for (const auto& [character, slot] : file.at("glyphs").items()) {
            language.glyphs[character] =
                slot.is_number() ? std::string(1, (char)slot.get<int32_t>()) : slot.get<std::string>();
        }
    }
    for (const int32_t slot : file.value("line_start", std::vector<int32_t>())) {
        language.lineStart += (char)slot;
    }
    return language;
}

static std::unordered_map<int32_t, Language> LoadLanguages() {
    std::unordered_map<int32_t, Language> languages;
    auto initData = std::make_shared<Ship::ResourceInitData>();
    initData->Format = RESOURCE_FORMAT_BINARY;
    initData->Type = static_cast<uint32_t>(Ship::ResourceType::Json);
    initData->ResourceVersion = 0;
    const auto resources = Ship::Context::GetRawInstance()->GetResourceManager();
    std::vector<std::string> paths = *resources->GetArchiveManager()->ListFiles(kLanguageFiles);
    std::sort(paths.begin(), paths.end());
    for (const std::string& path : paths) {
        try {
            const auto file = std::static_pointer_cast<Ship::Json>(resources->LoadResource(path, true, initData));
            if (file == nullptr) {
                throw std::runtime_error("it can't be loaded");
            }
            const std::string name = file->Data.at("language_name").get<std::string>();
            languages[Lighthouse::LanguageKey(name)] = ReadLanguage(file->Data, path);
        } catch (const std::exception& e) { SPDLOG_ERROR("[Rando] Can't read {}: {}", path, e.what()); }
    }
    return languages;
}

static const Language& GetLanguage() {
    static const std::unordered_map<int32_t, Language> languages = LoadLanguages();
    static const Language none;
    auto active = languages.find(CVarGetInteger(CVAR_SETTING("DialogLanguage"), 0));
    if (active == languages.end()) {
        active = languages.find(Lighthouse::LanguageKey(kDefaultLanguage));
    }
    return active != languages.end() ? active->second : none;
}

static std::string Encode(const Language& language, const std::string& text) {
    if (language.glyphs.empty()) {
        return text;
    }
    std::string slots;
    for (size_t at = 0; at < text.size();) {
        const uint8_t lead = (uint8_t)text[at];
        const size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        const std::string character = text.substr(at, length);
        const auto glyph = language.glyphs.find(character);
        slots += glyph != language.glyphs.end() ? glyph->second : character;
        at += length;
    }
    return slots;
}

static void Fill(std::string& text, const char* placeholder, const std::string& part) {
    const size_t at = text.find(placeholder);
    if (at != std::string::npos) {
        text.replace(at, std::strlen(placeholder), part);
    }
}

static std::string GetItemForm(const Language& language, RandoItemId randoItemId, const std::string& form) {
    const StaticData::RandoStaticItem& item = StaticData::Items[randoItemId];
    const int32_t notes = Logic::GetNotesPerItem(RANDO_SAVE_OPTIONS);
    const auto bundle = language.sharedLines.find("note_bundle");
    if (item.randoItemType == RITYPE_MUSIC_NOTE && notes > 1 && bundle != language.sharedLines.end()) {
        std::string counted = ResourceMgr_GetLangString(bundle->second.c_str());
        Fill(counted, "{count}", std::to_string(notes));
        return counted;
    }
    const auto forms = language.items.find(item.key);
    if (forms != language.items.end() && forms->second.contains(form)) {
        return forms->second.at(form);
    }
    std::string name = form == "a" ? StaticData::GetNameWithArticle(randoItemId) : item.name;
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::toupper(c); });
    const size_t world = name.find(" (");
    if (world == std::string::npos || name.back() != ')') {
        return ResourceMgr_GetLangString(name.c_str());
    }
    const std::string base = name.substr(0, world);
    const std::string code = name.substr(world + 2, name.size() - world - 3);
    const std::string whole = base + " FOR " + code;
    const std::string translated = ResourceMgr_GetLangString(whole.c_str());
    if (translated != whole) {
        return translated;
    }
    std::string composed = ResourceMgr_GetLangString(kWorldForm);
    Fill(composed, "{item}", ResourceMgr_GetLangString(base.c_str()));
    Fill(composed, "{world}", ResourceMgr_GetLangString(code.c_str()));
    return composed;
}

static std::string GetDrawnName(const Language& language, std::string_view name) {
    const bool mapsLatin = language.glyphs.contains("A");
    std::string drawn;
    for (size_t at = 0; at < name.size();) {
        const uint8_t lead = (uint8_t)name[at];
        const size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        std::string character(name.substr(at, length));
        if (length == 1) {
            character[0] = (char)std::toupper(lead);
        }
        const bool isPlain = !mapsLatin && length == 1 && kNameCharacters.find(character[0]) != std::string_view::npos;
        if (character != " " && (isPlain || language.glyphs.contains(character))) {
            drawn += character;
        } else if (!drawn.empty() && drawn.back() != ' ') {
            drawn += ' ';
        }
        at += length;
    }
    if (!drawn.empty() && drawn.back() == ' ') {
        drawn.pop_back();
    }
    return drawn;
}

static std::string GetLabelForm(const Language& language, RandoCheckId randoCheckId) {
    const RandoSaveLabel* label = GetLabel(randoCheckId);
    if (label == nullptr) {
        return "";
    }
    std::string item = GetDrawnName(language, label->itemName);
    if (item.empty()) {
        item = GetItemForm(language, GetHeldItem(randoCheckId), "name");
    }
    const std::string player = GetDrawnName(language, label->playerName);
    const auto form = language.sharedLines.find("player_item");
    if (player.empty() || form == language.sharedLines.end()) {
        return item;
    }
    std::string composed = ResourceMgr_GetLangString(form->second.c_str());
    Fill(composed, "{item}", item);
    Fill(composed, "{player}", player);
    return composed;
}

static std::string FillPlaceholders(const Language& language, std::string text, RandoItemId randoItemId,
                                    const std::string& label) {
    size_t open = text.find('{');
    while (open != std::string::npos) {
        const size_t close = text.find('}', open);
        if (close == std::string::npos) {
            break;
        }
        const std::string form =
            label.empty() ? GetItemForm(language, randoItemId, text.substr(open + 1, close - open - 1)) : label;
        text.replace(open, close - open + 1, form);
        open = text.find('{', open + form.size());
    }
    return text;
}

std::string ReplaceLines(const char* dialog, int32_t asset, RandoCheckId randoCheckId) {
    const Language& language = GetLanguage();
    const auto replaced = language.dialogs.find(asset);
    if (replaced == language.dialogs.end()) {
        return "";
    }
    const RandoItemId shown = GetShownItem(randoCheckId);
    const std::string label = GetLabelForm(language, randoCheckId);
    DialogLines lines = ParseDialog(dialog);
    std::vector<std::pair<int32_t, int32_t>> removed;
    for (const Line& line : replaced->second) {
        if (line.box < 0 || line.box >= (int32_t)lines.size() || line.index < 0 ||
            line.index >= (int32_t)lines[line.box].size()) {
            return "";
        }
        DialogLine& target = lines[line.box][line.index];
        if (line.text && IsSpoken(target)) {
            const std::string text = ResourceMgr_GetLangString(line.text->c_str());
            target.text = language.lineStart + Encode(language, FillPlaceholders(language, text, shown, label));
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

static std::string GetLine(const char* key, RandoItemId randoItemId, const std::string& label) {
    const Language& language = GetLanguage();
    const auto line = language.sharedLines.find(key);
    if (line == language.sharedLines.end()) {
        return "";
    }
    return FillPlaceholders(language, ResourceMgr_GetLangString(line->second.c_str()), randoItemId, label);
}

std::string GetSharedLine(const char* key, RandoItemId randoItemId) {
    return GetLine(key, randoItemId, "");
}

std::string GetSharedLineForCheck(const char* key, RandoCheckId randoCheckId) {
    return GetLine(key, GetShownItem(randoCheckId), GetLabelForm(GetLanguage(), randoCheckId));
}

std::string MakeSpokenDialog(char speaker, const std::string& line) {
    const Language& language = GetLanguage();
    DialogLines lines;
    for (size_t at = 0; at <= line.size();) {
        const size_t end = std::min(line.find('\n', at), line.size());
        lines[0].push_back({ speaker, language.lineStart + Encode(language, line.substr(at, end - at)) });
        at = end + 1;
    }
    lines[0].push_back({ kCloseBox, "" });
    lines[1].push_back({ kCloseBox, "" });
    return MakeDialog(lines);
}

} // namespace Dialogs

} // namespace Rando
