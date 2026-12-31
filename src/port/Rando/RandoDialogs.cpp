/*
 *  The rando's dialog lines, read from the lang files in lighthouse.o2r.
 *
 *  {name}: the item (JIGGY)
 *  {a}:    the item with an article in front (A JIGGY)
 *
 *  A bundle of notes is named by its count, for both.
 *
 *  {world}, {count} and {have} are filled by the caller. A world's name comes
 *  from the language's "worlds", or else the game's.
 *
 *  Another player's item is named by its label (HOOKSHOT FOR ALICE), left to
 *  the characters the dialog font draws.
 *
 *  A language's "glyphs" put a line's characters in its dialog font's slots,
 *  and its "line_start" begins every line.
 */

#include "RandoDialogs.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <libultraship/bridge/consolevariablebridge.h>
#include <nlohmann/json.hpp>
#include <ship/Context.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/type/Json.h>
#include <spdlog/fmt/fmt.h>
#include <spdlog/spdlog.h>
#include "port/GameStatus.h"
#include "port/Localization/Language.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Rando.h"
#include "port/Rando/ShuffleBehavior/Spots.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ResourceHelpers.h"
#include "port/ShipInit.hpp"
#include "port/UI/cvar_prefixes.h"

namespace Rando {
namespace Dialogs {
constexpr const char* kLanguageFiles = "rando/lang/*";
constexpr const char* kDefaultLanguage = "English (US)";
constexpr const char* kWorldForm = "{item} FOR {world}";
constexpr std::string_view kNameCharacters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!',-.?";
constexpr char kCloseBox = 0x04;
constexpr char kCodeWord = 0x08;
constexpr size_t kLongestLine = 254;
constexpr s32 kFirstNoteDoorText = 0xF74;
constexpr s32 kHighScoreText = 0xF76;

struct CheckDialog {
    s32 textId;
    RandoCheckId randoCheckId;
};

static const CheckDialog kCheckDialogs[] = {
    { ASSET_B3B_DIALOG_CONGA_ORANGE_PAD_JIGGY, RC_MM_JIGGY_ORANGE_PADS },
    { ASSET_A18_DIALOG_TREASUREHUNT_FOLLOW_CLUES, RC_TTC_JIGGY_RED_X },
    { ASSET_C81_DIALOG_YELLOW_FLIBBITS_MEET, RC_BGS_JIGGY_FLIBBITS },
    { ASSET_C84_DIALOG_YELLOW_FLIBBITS_MEET_AS_CROCODILE, RC_BGS_JIGGY_FLIBBITS },
    { ASSET_C82_DIALOG_YELLOW_FLIBBITS_COMPLETE, RC_BGS_JIGGY_FLIBBITS },
    { ASSET_C8B_DIALOG_GRUNTY_LONG_SWITCH_MISS, RC_BGS_JIGGY_ELEVATED_WALKWAY },
    { ASSET_BFF_DIALOG_BOGGY_MEET, RC_FP_JIGGY_SLED_TO_BOGGY },
    { ASSET_C07_DIALOG_BOGGY_SLED_WALRUS_COMPLETE, RC_FP_JIGGY_BOGGY_RACE_1 },
    { ASSET_C0D_DIALOG_BOGGY_SLED_BEAR_COMPLETE, RC_FP_JIGGY_BOGGY_RACE_2 },
    { ASSET_A78_DIALOG_GRABBA_MEET, RC_GV_JIGGY_GRABBA },
    { ASSET_AD5_DIALOG_MOTZAND_COMPLETE, RC_MMM_JIGGY_MOTZAND },
    { ASSET_AD8_DIALOG_NAPPER_HIT, RC_MMM_JIGGY_MANSION_TABLE },
    { ASSET_AD9_DIALOG_NAPPER_COMPLETE, RC_MMM_JIGGY_MANSION_TABLE },
    { ASSET_B9E_DIALOG_BOSS_BOOM_BOX_MEET, RC_RBB_JIGGY_BOSS_BOOM_BOX },
    { ASSET_CE1_DIALOG_ZUBBA_MEET_SPRING, RC_CCW_JIGGY_ZUBBAS },
    { ASSET_CE2_DIALOG_ZUBBA_MEET_SUMMER, RC_CCW_JIGGY_ZUBBAS },
};

struct DialogLine {
    char command;
    std::string text;
};

using DialogLines = std::array<std::vector<DialogLine>, 2>;

struct Line {
    int32_t box;
    int32_t index;
    std::optional<std::string> text;
};

struct Language {
    std::unordered_map<int32_t, std::vector<Line>> dialogs;
    std::unordered_map<std::string, std::string> sharedLines;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> items;
    std::unordered_map<std::string, std::string> worlds;
    std::unordered_map<std::string, std::string> glyphs;
    std::string lineStart;
};

static std::unordered_set<std::string> sDialogs;

static bool IsSpoken(const DialogLine& line) {
    return (uint8_t)line.command >= 0x20;
}

static DialogLines ParseDialog(const char* dialog) {
    DialogLines lines;
    const uint8_t* at = (const uint8_t*)dialog;
    for (std::vector<DialogLine>& box : lines) {
        for (int32_t left = *at++; left > 0; left--) {
            const uint8_t length = at[1];
            box.push_back({ (char)at[0], std::string((const char*)at + 2, length > 0 ? length - 1 : 0) });
            at += 2 + length;
        }
    }
    return lines;
}

static std::string MakeDialog(const DialogLines& lines) {
    std::string dialog;
    for (const std::vector<DialogLine>& box : lines) {
        dialog += (char)box.size();
        for (const DialogLine& line : box) {
            const size_t length = std::min(line.text.size(), kLongestLine);
            dialog += { line.command, (char)(length + 1) };
            dialog.append(line.text, 0, length);
            dialog += '\0';
        }
    }
    return dialog;
}

void UseDialog(OnDialogLoaded* event, const std::string& dialog) {
    if (dialog.empty()) {
        return;
    }
    event->result = (char*)sDialogs.insert(dialog).first->data();
    event->Event.Cancelled = true;
}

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
    if (randomizer.contains("worlds")) {
        randomizer.at("worlds").get_to(language.worlds);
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

static std::string GetLine(const char* key, RandoItemId randoItemId, const std::string& label,
                           const LineParts& parts = {}) {
    const Language& language = GetLanguage();
    const auto line = language.sharedLines.find(key);
    if (line == language.sharedLines.end()) {
        return "";
    }
    std::string text = ResourceMgr_GetLangString(line->second.c_str());
    for (const auto& [placeholder, part] : parts) {
        Fill(text, placeholder, part);
    }
    return FillPlaceholders(language, text, randoItemId, label);
}

std::string GetSharedLine(const char* key, RandoItemId randoItemId, const LineParts& parts) {
    return GetLine(key, randoItemId, "", parts);
}

std::string GetSharedLineForCheck(const char* key, RandoCheckId randoCheckId) {
    return GetLine(key, GetShownItem(randoCheckId), GetLabelForm(GetLanguage(), randoCheckId));
}

std::string GetWorldName(level_e levelId) {
    const char* name = GameStatus_GetLevelName(levelId);
    const Language& language = GetLanguage();
    const auto world = language.worlds.find(name);
    return world != language.worlds.end() ? world->second : ResourceMgr_GetLangString(name);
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

static bool HoldsOtherKind(RandoCheckId randoCheckId) {
    const RandoItemId held = GetHeldItem(randoCheckId);
    const RandoItemId own = StaticData::Checks[randoCheckId].randoItemId;
    return held != RI_UNKNOWN && StaticData::Items[held].randoItemType != StaticData::Items[own].randoItemType;
}

static bool IsSkipped(s32 textId) {
    switch (textId) {
        case ASSET_B51_DIALOG_BOTTLES_HOW_TO_EXIT_LEVEL:
        case ASSET_F7F_DIALOG_BOTTLES_MM_ENTRANCE_BEFORE_OPENING_BEFORE_PODIUM:
        case ASSET_F80_DIALOG_BOTTLES_MM_ENTRANCE_BEFORE_OPENING_AFTER_PODIUM:
        case kFirstNoteDoorText:
            return true;
        case kHighScoreText:
            return RANDO_SAVE_OPTIONS[RO_SHUFFLE_MUSIC_NOTES];
        default:
            return false;
    }
}

static void RegisterDialogs_Init() {
    COND_HOOK(OnDialogLoaded, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnDialogLoaded*)event;
        for (const CheckDialog& dialog : kCheckDialogs) {
            if (dialog.textId != ev->textId || !HoldsOtherKind(dialog.randoCheckId)) {
                continue;
            }
            UseDialog(ev, ReplaceLines(ev->text, ev->textId, dialog.randoCheckId));
            return;
        }
    });

    COND_VB_SHOULD(VB_REFUSE_DIALOG, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (IsSkipped(va_arg(args, s32))) {
            *should = true;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterDialogs_Init, { "IS_RANDO" });

} // namespace Dialogs

} // namespace Rando
