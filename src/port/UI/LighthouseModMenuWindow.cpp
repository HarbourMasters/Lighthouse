#include <map>
#include <mutex>
#include <set>
#include <vector>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <optional>
#include <algorithm>
#include <cctype>
#include <memory>
#include <thread>
#include <functional>

#include <libultraship/libultraship.h>
#include <libultraship/bridge/consolevariablebridge.h>
#include <fast/Fast3dGui.h>
#include <ship/window/gui/resource/GuiTexture.h>
#include <ship/utils/StringHelper.h>
#include <ship/Context.h>
#include <ship/window/Window.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/archive/ArchiveManager.h>
#include <spdlog/spdlog.h>
#include <SDL2/SDL.h>
#include <zip.h>
#include <stb_image.h>

#include "LighthouseModMenuWindow.h"
#include "LighthouseGui.hpp"
#include "LighthouseMenu.h"
#include "Menu.h"
#include "MenuTypes.h"
#include "UIWidgets.hpp"
#include "port/Engine.h"
#include "port/Extractor/GameExtractor.h"
#include "port/GameVersion/BaseGameVersion.h"
#include "port/ResourceHelpers.h"
#include "port/Localization/Language.h"
#include "port/Romhack/RomhackConfig.h"
#include "HoneyTheme.h"

std::vector<std::string> enabledModFiles;
std::vector<std::string> disabledModFiles;
std::vector<std::string> unsupportedFiles;
std::map<std::string, std::filesystem::path> filePaths;
static int dragSourceIndex = -1;
static int dragTargetIndex = -1;

enum class ModCategory {
    Base,
    Romhack,
    Scoped,
    Shared,
};

// Category for each discovered mod (keyed by basename, mirroring filePaths), plus
// the owning romhack basename for Scoped mods. Rebuilt every UpdateModFiles().
std::map<std::string, ModCategory> modCategory;
std::map<std::string, std::string> modScopeHack;

struct InstalledRomhack {
    std::string name;
    std::string raHash;
};

// Written by UpdateModFiles(), and read off the render thread for GetInstalledRomhackHashes()
static std::map<std::string, InstalledRomhack> sInstalledRomhacks; // by basename
static std::mutex sInstalledRomhacksMutex;

namespace LighthouseGui {
extern std::shared_ptr<LighthouseMenu> mLighthouseMenu;
}

static WidgetInfo enableModsWidget;
static WidgetInfo tabHotkeyWidget;
static WidgetInfo generateRomhackWidget;

static std::atomic<bool> sInlineExtracting{ false };
static std::atomic<int> sInlineResult{ -1 }; // -1 idle, 0 running, 1 success, 2 failure
static std::atomic<size_t> sInlineCount{ 0 };
static std::atomic<size_t> sInlineTotal{ 0 };
static std::string sInlineFile;
static std::atomic<bool> sInlineLangPack{ false };

static std::vector<std::string> sQuarantinedConflicts;
static std::vector<std::string> sOutdatedRomhacks;
static std::vector<std::string> sOutdatedLanguagePacks;

#define CVAR_ENABLED_MODS_NAME CVAR_SETTING("EnabledMods")
#define CVAR_ENABLED_MODS_DEFAULT ""
#define CVAR_ENABLED_MODS_VALUE CVarGetString(CVAR_ENABLED_MODS_NAME, CVAR_ENABLED_MODS_DEFAULT)
#define CVAR_DISABLED_MODS_NAME CVAR_SETTING("DisabledMods")
#define CVAR_DISABLED_MODS_DEFAULT ""
#define CVAR_DISABLED_MODS_VALUE CVarGetString(CVAR_DISABLED_MODS_NAME, CVAR_DISABLED_MODS_DEFAULT)

// "|" was chosen as the separator due to
// it being an invalid character in NTFS
// and being rarely used in ext4
// it is also an ASCII character
// improving portability
#define SEPARATOR "|"

// Romhacks and universally shared mods get special folders
// The lang folder is skipped in scans
#define ROMHACKS_DIR "~romhacks"
#define SHARED_DIR "~shared"
#define LANG_DIR "~lang"

static std::string JoinModList(const std::vector<std::string>& list) {
    std::string s;
    for (const auto& name : list) {
        s += name + SEPARATOR;
    }
    if (!s.empty()) {
        s.pop_back();
    }
    return s;
}

void SetEnabledModsCVarValue() {
    CVarSetString(CVAR_ENABLED_MODS_NAME, JoinModList(enabledModFiles).c_str());
    CVarSetString(CVAR_DISABLED_MODS_NAME, JoinModList(disabledModFiles).c_str());
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
}

void AfterModChange() {
    std::sort(disabledModFiles.begin(), disabledModFiles.end(), [](const std::string& a, const std::string& b) {
        return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                            [](char c1, char c2) { return std::tolower(c1) < std::tolower(c2); });
    });
}

void ModsPostDragAndDrop() {
    if (dragTargetIndex != -1) {
        std::string file = enabledModFiles[dragSourceIndex];
        enabledModFiles.erase(enabledModFiles.begin() + dragSourceIndex);
        enabledModFiles.insert(enabledModFiles.begin() + dragTargetIndex, file);
        dragTargetIndex = dragSourceIndex = -1;
        AfterModChange();
    }
}

void ModsHandleDragAndDrop(std::vector<std::string>& objectList, int targetIndex, const std::string& itemName,
                           ImGuiDragDropFlags flags = ImGuiDragDropFlags_SourceAllowNullID) {
    if (ImGui::BeginDragDropSource(flags)) {
        ImGui::SetDragDropPayload("DragMove", &targetIndex, sizeof(uint32_t));
        ImGui::Text("Move %s", itemName.c_str());
        ImGui::EndDragDropSource();
    }

    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("DragMove")) {
            IM_ASSERT(payload->DataSize == sizeof(uint32_t));
            dragSourceIndex = *(const int*)payload->Data;
            dragTargetIndex = targetIndex;
        }
        ImGui::EndDragDropTarget();
    }
}

std::vector<std::string> GetEnabledModsFromCVar() {
    std::string enabledModsCVarValue = CVAR_ENABLED_MODS_VALUE;
    if (enabledModsCVarValue.empty())
        return {};
    return StringHelper::Split(enabledModsCVarValue, SEPARATOR);
}

std::vector<std::string> GetDisabledModsFromCVar() {
    std::string disabledModsCVarValue = CVAR_DISABLED_MODS_VALUE;
    if (disabledModsCVarValue.empty())
        return {};
    return StringHelper::Split(disabledModsCVarValue, SEPARATOR);
}

std::vector<std::string>& GetModFiles(bool enabled) {
    return enabled ? enabledModFiles : disabledModFiles;
}

std::shared_ptr<Ship::ArchiveManager> GetArchiveManager() {
    return Ship::Context::GetRawInstance()->GetResourceManager()->GetArchiveManager();
}

bool IsValidExtension(std::string extension) {
    return StringHelper::IEquals(extension, ".o2r");
}

static std::vector<char> ReadZipEntry(zip_t* z, const char* name) {
    zip_stat_t stat;
    if (zip_stat(z, name, 0, &stat) != 0 || !(stat.valid & ZIP_STAT_SIZE)) {
        return {};
    }
    std::vector<char> data(stat.size);
    zip_file_t* file = zip_fopen(z, name, 0);
    if (file == nullptr) {
        return {};
    }
    const zip_int64_t read = zip_fread(file, data.data(), data.size());
    zip_fclose(file);
    return read == (zip_int64_t)data.size() ? data : std::vector<char>();
}

// Ensure the archive being loaded is a BK o2r
static bool ArchiveHasGameConfig(const std::filesystem::path& archivePath, InstalledRomhack* romhack = nullptr) {
    int err = 0;
    zip_t* z = zip_open(archivePath.string().c_str(), ZIP_RDONLY, &err);
    if (z == nullptr) {
        return false;
    }
    bool found = zip_name_locate(z, "assets/aGameConfig", 0) >= 0;
    if (found && romhack != nullptr) {
        const std::vector<char> raHash = ReadZipEntry(z, "raHash");
        romhack->raHash.assign(raHash.begin(), raHash.end());
        romhack->name = RomhackConfig_GetHackName(romhack->raHash, ReadZipEntry(z, "assets/aGameConfig"));
    }
    zip_close(z);
    return found;
}

static bool IsReservedModPath(const std::filesystem::path& modsRoot, const std::filesystem::path& file) {
    std::error_code ec;
    std::filesystem::path rel = std::filesystem::relative(file, modsRoot, ec);
    if (ec) {
        return false;
    }
    auto it = rel.begin();
    return it != rel.end() && it->generic_string() == LANG_DIR;
}

static ModCategory CategorizeMod(const std::filesystem::path& modsRoot, const std::filesystem::path& file,
                                 bool isOverlay, const std::set<std::string>& hackNames, std::string& outScopeHack) {
    outScopeHack.clear();
    if (isOverlay) {
        return ModCategory::Romhack;
    }
    std::error_code ec;
    std::filesystem::path rel = std::filesystem::relative(file, modsRoot, ec);
    if (ec) {
        return ModCategory::Base;
    }
    std::vector<std::string> parts;
    for (const auto& comp : rel) {
        parts.push_back(comp.generic_string());
    }

    if (parts.size() >= 2 && parts[0] == SHARED_DIR) {
        return ModCategory::Shared;
    }
    if (parts.size() >= 2 && hackNames.count(parts[0]) > 0) {
        outScopeHack = parts[0];
        return ModCategory::Scoped;
    }
    return ModCategory::Base;
}

// True if `name` is a discovered romhack overlay (an .o2r carrying an
// aGameConfig). Single source of truth for "is this a romhack", reused by the
// active-hack lookup, the Romhack Menu filter, the scoped-folder check, and the
// conflict quarantine. Valid after the UpdateModFiles() scan populates modCategory.
static bool IsRomhackOverlay(const std::string& name) {
    auto it = modCategory.find(name);
    return it != modCategory.end() && it->second == ModCategory::Romhack;
}

static std::string GetActiveHack() {
    for (const auto& mod : enabledModFiles) {
        if (IsRomhackOverlay(mod)) {
            return mod;
        }
    }
    return "";
}

std::string GetActiveRomhackBasename() {
    return GetActiveHack();
}

static bool ShownInModMenu(const std::string& name, const std::string& activeHack) {
    auto it = modCategory.find(name);
    if (it == modCategory.end()) {
        return false;
    }
    switch (it->second) {
        case ModCategory::Romhack:
            return false;
        case ModCategory::Base:
            return activeHack.empty();
        case ModCategory::Shared:
            return true;
        case ModCategory::Scoped:
            return !activeHack.empty() && modScopeHack[name] == activeHack;
    }
    return false;
}

bool IsScopedModFolderName(const std::string& topLevelName) {
    // A top-level mods/<name>/ folder is a scoped bucket when it shares a name
    // with a romhack overlay.
    return IsRomhackOverlay(topLevelName);
}

static bool DetectAndQuarantineGameConfigConflicts() {
    std::vector<std::string> withConfig;
    for (const auto& name : enabledModFiles) {
        if (IsRomhackOverlay(name)) {
            withConfig.push_back(name);
        }
    }

    if (withConfig.size() <= 1) {
        return false;
    }

    for (const auto& name : withConfig) {
        SPDLOG_WARN("[ModMenu] Quarantining '{}' due to aGameConfig conflict (multiple romhack overlays enabled)",
                    name);
        auto it = std::find(enabledModFiles.begin(), enabledModFiles.end(), name);
        if (it != enabledModFiles.end()) {
            enabledModFiles.erase(it);
            disabledModFiles.push_back(name);
        }
    }
    sQuarantinedConflicts = withConfig;
    return true;
}

// Romhacks extracted before 1.2 carry no portVersion
static bool DisableOutdatedRomhacks() {
    for (auto it = enabledModFiles.begin(); it != enabledModFiles.end();) {
        auto path = filePaths.find(*it);
        if (!IsRomhackOverlay(*it) || path == filePaths.end() ||
            Lighthouse::ReadArchiveStamp(path->second.generic_string()) == Lighthouse::ArchiveStamp::Current) {
            ++it;
            continue;
        }
        SPDLOG_WARN("[ModMenu] Disabling romhack overlay '{}': extracted by another version of Lighthouse", *it);
        sOutdatedRomhacks.push_back(*it);
        it = enabledModFiles.erase(it);
    }
    return !sOutdatedRomhacks.empty();
}

void UpdateModFiles(bool init, bool reset) {
    if (init || reset) {
        enabledModFiles.clear();
        enabledModFiles = GetEnabledModsFromCVar();
        disabledModFiles = GetDisabledModsFromCVar();
    } else {
        disabledModFiles.clear();
    }
    unsupportedFiles.clear();
    filePaths.clear();
    modCategory.clear();
    modScopeHack.clear();
    std::map<std::string, InstalledRomhack> installedRomhacks;
    bool changed = false;
    std::string modsPath = Ship::Context::GetPathRelativeToAppDirectory("mods");
    std::map<std::string, std::string> tempMods;
    if (modsPath.length() > 0 && std::filesystem::exists(modsPath)) {
        std::vector<std::filesystem::path> enabledFiles;
        if (std::filesystem::is_directory(modsPath)) {
            std::vector<std::filesystem::path> candidates;
            std::set<std::string> hackNames;
            std::set<std::string> overlayPaths;
            for (const std::filesystem::directory_entry& p : std::filesystem::recursive_directory_iterator(
                     modsPath, std::filesystem::directory_options::follow_directory_symlink)) {
                if (p.is_directory()) {
                    continue;
                }
                if (!IsValidExtension(p.path().extension().generic_string())) {
                    continue;
                }
                // Skip reserved folders (e.g. mods/~lang/ language packs) — they
                // aren't user-toggleable mods and must not appear in either menu.
                if (IsReservedModPath(modsPath, p.path())) {
                    continue;
                }
                candidates.push_back(p.path());
                InstalledRomhack romhack;
                if (ArchiveHasGameConfig(p.path(), &romhack)) {
                    hackNames.insert(p.path().stem().generic_string());
                    overlayPaths.insert(p.path().generic_string());
                    installedRomhacks[p.path().stem().generic_string()] = std::move(romhack);
                }
            }

            for (const std::filesystem::path& path : candidates) {
                std::string filename = path.stem().generic_string();
                std::string scopeHack;
                bool isOverlay = overlayPaths.count(path.generic_string()) > 0;
                ModCategory category = CategorizeMod(modsPath, path, isOverlay, hackNames, scopeHack);
                modCategory[filename] = category;
                modScopeHack[filename] = scopeHack;
                bool enabled =
                    std::find(enabledModFiles.begin(), enabledModFiles.end(), filename) != enabledModFiles.end();
                bool userDisabled =
                    std::find(disabledModFiles.begin(), disabledModFiles.end(), filename) != disabledModFiles.end();
                if (!enabled && !userDisabled) {
                    tempMods.emplace(path.lexically_normal().generic_string(), filename);
                }
                filePaths.emplace(filename, path);
            }
            if (tempMods.size() > 0) {
                changed = true;
                for (auto [path, name] : tempMods) {
                    enabledModFiles.push_back(name);
                }
                tempMods.clear();
            }
            // Drop entries whose backing file vanished, before we resolve conflicts.
            auto vanished = [](const std::string& n) { return filePaths.find(n) == filePaths.end(); };
            auto enabledBefore = enabledModFiles.size();
            enabledModFiles.erase(std::remove_if(enabledModFiles.begin(), enabledModFiles.end(), vanished),
                                  enabledModFiles.end());
            if (enabledModFiles.size() != enabledBefore)
                changed = true;
            auto disabledBefore = disabledModFiles.size();
            disabledModFiles.erase(std::remove_if(disabledModFiles.begin(), disabledModFiles.end(), vanished),
                                   disabledModFiles.end());
            if (disabledModFiles.size() != disabledBefore)
                changed = true;

            if (init && DisableOutdatedRomhacks()) {
                changed = true;
            }
            if (DetectAndQuarantineGameConfigConflicts()) {
                changed = true;
            }

            // Build the disabled list from anything in filePaths that isn't
            // currently in enabledModFiles. Sort comes from AfterModChange().
            for (const auto& [name, _] : filePaths) {
                if (std::find(enabledModFiles.begin(), enabledModFiles.end(), name) == enabledModFiles.end()) {
                    if (std::find(disabledModFiles.begin(), disabledModFiles.end(), name) == disabledModFiles.end()) {
                        disabledModFiles.push_back(name);
                    }
                }
            }
            AfterModChange();

            if (init) {
                const std::string activeHack = GetActiveHack();

                if (!activeHack.empty()) {
                    std::error_code ec;
                    std::filesystem::create_directories(std::filesystem::path(modsPath) / activeHack, ec);
                    std::filesystem::create_directories(std::filesystem::path(modsPath) / LANG_DIR / activeHack, ec);
                }

                auto loadCategory = [&](ModCategory want) {
                    for (const std::string& mod : enabledModFiles) {
                        auto cit = modCategory.find(mod);
                        if (cit == modCategory.end() || cit->second != want)
                            continue;
                        auto it = filePaths.find(mod);
                        if (it == filePaths.end())
                            continue;
                        if (want == ModCategory::Scoped && modScopeHack[mod] != activeHack)
                            continue;
                        SPDLOG_INFO("[ModMenu] Loading mod '{}'", it->second.generic_string());
                        GetArchiveManager()->AddArchive(it->second.generic_string());
                    }
                };

                if (activeHack.empty()) {
                    loadCategory(ModCategory::Base);
                }
                loadCategory(ModCategory::Romhack);
                loadCategory(ModCategory::Scoped);
                loadCategory(ModCategory::Shared);
            }
        }
        if (changed) {
            SetEnabledModsCVarValue();
        }
    }
    std::lock_guard lock(sInstalledRomhacksMutex);
    sInstalledRomhacks = std::move(installedRomhacks);
}

std::set<std::string> GetInstalledRomhackHashes() {
    std::set<std::string> hashes;
    std::lock_guard lock(sInstalledRomhacksMutex);
    for (const auto& [name, romhack] : sInstalledRomhacks) {
        if (!romhack.raHash.empty()) {
            hashes.insert(romhack.raHash);
        }
    }
    return hashes;
}

void EnableMod(std::string file) {
    auto it = std::find(disabledModFiles.begin(), disabledModFiles.end(), file);
    if (it == disabledModFiles.end())
        return;
    disabledModFiles.erase(it);
    enabledModFiles.insert(enabledModFiles.begin(), file);

    // TODO: runtime changes
    // GetArchiveManager()->AddArchive(file);
    AfterModChange();
}

void DisableMod(std::string file) {
    auto it = std::find(enabledModFiles.begin(), enabledModFiles.end(), file);
    if (it == enabledModFiles.end())
        return;
    enabledModFiles.erase(it);
    disabledModFiles.insert(disabledModFiles.begin(), file);

    // TODO: runtime changes
    // GetArchiveManager()->RemoveArchive(file);
    AfterModChange();
}

static void DrawModInfo(std::string file) {
    ImGui::SameLine();
    ImGui::Text("%s", file.c_str());
}

using ModFilter = std::function<bool(const std::string&)>;

static void DrawMods(bool enabled, const ModFilter& shown) {
    std::vector<std::string>& selectedModFiles = GetModFiles(enabled);

    std::vector<size_t> visible;
    for (size_t i = 0; i < selectedModFiles.size(); i++) {
        if (shown(selectedModFiles[i])) {
            visible.push_back(i);
        }
    }
    if (visible.empty()) {
        return;
    }

    bool madeAnyChange = false;
    size_t switchFromIndex = 0;
    size_t switchToIndex = 0;
    std::string pendingMoveFile;

    for (size_t k = 0; k < visible.size(); k++) {
        size_t vpos = visible.size() - 1 - k;
        size_t i = visible[vpos];
        std::string file = selectedModFiles[i];
        if (enabled) {
            ImGui::BeginGroup();
        }

        // Move-between-columns toggle: enabled mods get an arrow pointing right
        // (to the disabled list), disabled mods get an arrow pointing left.
        if (UIWidgets::StateButton((file + "_left_right").c_str(), enabled ? ICON_FA_ARROW_RIGHT : ICON_FA_ARROW_LEFT,
                                   ImVec2(25, 25), UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
            pendingMoveFile = file;
        }

        if (enabled) {
            const bool atTop = (vpos == visible.size() - 1);
            const bool atBottom = (vpos == 0);

            ImGui::SameLine();
            if (atTop) {
                ImGui::BeginDisabled();
            }
            if (UIWidgets::StateButton((file + "_up").c_str(), ICON_FA_ARROW_UP, ImVec2(25, 25),
                                       UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
                madeAnyChange = true;
                switchFromIndex = i;
                switchToIndex = visible[vpos + 1];
            }
            if (atTop) {
                ImGui::EndDisabled();
            }

            ImGui::SameLine();
            if (atBottom) {
                ImGui::BeginDisabled();
            }
            if (UIWidgets::StateButton((file + "_down").c_str(), ICON_FA_ARROW_DOWN, ImVec2(25, 25),
                                       UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
                madeAnyChange = true;
                switchFromIndex = i;
                switchToIndex = visible[vpos - 1];
            }
            if (atBottom) {
                ImGui::EndDisabled();
            }
        }

        DrawModInfo(filePaths.at(file).filename().generic_string());
        if (enabled) {
            ImGui::EndGroup();
            ModsHandleDragAndDrop(selectedModFiles, (int)i, file);
        }
    }

    if (enabled) {
        ModsPostDragAndDrop();
    }

    if (madeAnyChange) {
        std::iter_swap(selectedModFiles.begin() + switchFromIndex, selectedModFiles.begin() + switchToIndex);
        AfterModChange();
    }

    if (!pendingMoveFile.empty()) {
        if (enabled) {
            DisableMod(pendingMoveFile);
        } else {
            EnableMod(pendingMoveFile);
        }
    }
}

static bool editing = false;

static void SaveModsAndRelaunch() {
    SetEnabledModsCVarValue();
    Ship::Context::GetRawInstance()->GetConsoleVariables()->Save();
    GameEngine::RequestRelaunch();
    Ship::Context::GetRawInstance()->GetWindow()->Close();
}

static void DrawModManager(const char* tableId, const ModFilter& shown) {
    auto editOpts = UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline).Color(THEME_COLOR);
    editOpts.Disabled(editing);
    editOpts.DisabledTooltip("Already editing...");
    if (UIWidgets::Button("Edit", editOpts)) {
        editing = true;
    }
    if (editing) {
        ImGui::SameLine();
        if (UIWidgets::Button("Cancel", UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline))) {
            editing = false;
            UpdateModFiles(false, true);
        }
        ImGui::SameLine();
        if (UIWidgets::Button("Clear List", UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline))) {
            LighthouseGui::RegisterPopup("Clear List",
                                         "Disable every mod shown in this list and force a rebuild on next boot.\n"
                                         "Click Apply & Restart to save this change.",
                                         "Clear", "Cancel", [shown]() {
                                             for (auto it = enabledModFiles.begin(); it != enabledModFiles.end();) {
                                                 if (shown(*it)) {
                                                     disabledModFiles.push_back(*it);
                                                     it = enabledModFiles.erase(it);
                                                 } else {
                                                     ++it;
                                                 }
                                             }
                                             AfterModChange();
                                         });
        }
        ImGui::SameLine();
        if (UIWidgets::Button("Apply & Restart",
                              UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline).Color(THEME_COLOR))) {
            LighthouseGui::RegisterPopup(
                "Apply & Restart", "Applying mods requires a restart. Save the mod list and relaunch Lighthouse now?",
                "Restart", "Cancel", []() { SaveModsAndRelaunch(); });
        }
    }
    ImGui::BeginDisabled(!editing);
    if (ImGui::BeginTable(tableId, 2, ImGuiTableFlags_BordersH | ImGuiTableFlags_BordersV)) {
        ImGui::TableSetupColumn("Enabled Mods", ImGuiTableColumnFlags_WidthStretch, 200.0f);
        ImGui::TableSetupColumn("Disabled Mods", ImGuiTableColumnFlags_WidthStretch, 200.0f);
        ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
        ImGui::TableHeadersRow();
        ImGui::PopItemFlag();
        ImGui::TableNextRow();

        ImGui::TableNextColumn();

        if (ImGui::BeginChild("Enabled Mods", ImVec2(0, -8))) {
            DrawMods(true, shown);
        }
        ImGui::EndChild();

        ImGui::TableNextColumn();

        if (ImGui::BeginChild("Disabled Mods", ImVec2(0, -8))) {
            DrawMods(false, shown);
        }
        ImGui::EndChild();

        ImGui::EndTable();
    }
    ImGui::EndDisabled();
}

void LighthouseModMenuWindow::DrawElement() {
    LighthouseGui::mLighthouseMenu->MenuDrawItem(enableModsWidget, 200,
                                                 static_cast<UIWidgets::Colors>(LighthouseGui::GetMenuThemeColor()));
    ImGui::SameLine();
    LighthouseGui::mLighthouseMenu->MenuDrawItem(tabHotkeyWidget, 200,
                                                 static_cast<UIWidgets::Colors>(LighthouseGui::GetMenuThemeColor()));

    const std::string activeHack = GetActiveHack();
    if (activeHack.empty()) {
        ImGui::TextColored(HoneyTheme::Writing(UIWidgets::ColorValues.at(UIWidgets::Colors::Cyan)),
                           "No romhack active. Displaying mods compatible with base game.");
    } else {
        ImGui::TextColored(HoneyTheme::Writing(UIWidgets::ColorValues.at(UIWidgets::Colors::Cyan)),
                           "Displaying eligible mods for mods/~romhacks/%s.o2r. If you do not see an eligible mod,\n"
                           "add one to mods/~shared/ or mods/%s/",
                           activeHack.c_str(), activeHack.c_str());
    }

    ImGui::TextColored(
        UIWidgets::ColorValues.at(UIWidgets::Colors::Yellow),
        "Mods are currently not reloaded at runtime. Close and re-open Lighthouse for the changes to take effect.\n"
        "Drag ordering for the enabled list is available.\nMod priority is top to bottom. They override mods listed "
        "below them.");

    ImGui::TextDisabled("Looking for mods? Find them on");
    ImGui::SameLine();
    if (ImGui::TextLink("GameBanana")) {
        SDL_OpenURL("https://gamebanana.com/games/25172");
    }

    DrawModManager("tableMods", [activeHack](const std::string& name) { return ShownInModMenu(name, activeHack); });
}

static const std::string& RomhackLabel(const std::string& name) {
    const auto it = sInstalledRomhacks.find(name);
    return it != sInstalledRomhacks.end() && !it->second.name.empty() ? it->second.name : name;
}

struct DecodedArt {
    uint8_t* pixels = nullptr;
    int width = 0;
    int height = 0;
};

struct BoxArt {
    std::string texture;
    ImVec2 size;
};

constexpr int kBoxArtMaxSize = 1024;
constexpr float kBoxArtMinPageWidth = 36.0f; // font heights

static std::map<std::string, std::future<DecodedArt>> sBoxArtLoads;
static std::map<std::string, std::optional<BoxArt>> sBoxArts;
static std::optional<std::string> sChosenHack;

static std::shared_ptr<Fast::Fast3dGui> GetFast3dGui() {
    return std::static_pointer_cast<Fast::Fast3dGui>(Ship::Context::GetRawInstance()->GetWindow()->GetGui());
}

static DecodedArt DecodeBoxArt(std::filesystem::path path) {
    std::ifstream file(path, std::ios::binary);
    const std::string bytes(std::istreambuf_iterator<char>(file), {});
    DecodedArt art;
    int channels = 0;
    art.pixels =
        stbi_load_from_memory((const stbi_uc*)bytes.data(), (int)bytes.size(), &art.width, &art.height, &channels, 4);
    const int scale = (std::max(art.width, art.height) + kBoxArtMaxSize - 1) / kBoxArtMaxSize;
    if (art.pixels == nullptr || scale <= 1) {
        return art;
    }
    // Averages each scale x scale block into the same buffer: every write lands at or before the block it reads
    const int width = art.width / scale, height = art.height / scale;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            uint32_t sum[4] = {};
            for (int dy = 0; dy < scale; dy++) {
                for (int dx = 0; dx < scale; dx++) {
                    const uint8_t* pixel = art.pixels + ((size_t)(y * scale + dy) * art.width + x * scale + dx) * 4;
                    for (int c = 0; c < 4; c++) {
                        sum[c] += pixel[c];
                    }
                }
            }
            uint8_t* out = art.pixels + ((size_t)y * width + x) * 4;
            for (int c = 0; c < 4; c++) {
                out[c] = (uint8_t)(sum[c] / (scale * scale));
            }
        }
    }
    art.width = width;
    art.height = height;
    return art;
}

static const BoxArt* GetBoxArt(const std::string& name) {
    if (const auto done = sBoxArts.find(name); done != sBoxArts.end()) {
        return done->second ? &*done->second : nullptr;
    }
    if (const auto loading = sBoxArtLoads.find(name); loading != sBoxArtLoads.end()) {
        if (loading->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            return nullptr;
        }
        const DecodedArt art = loading->second.get();
        sBoxArtLoads.erase(loading);
        std::optional<BoxArt>& result = sBoxArts[name];
        if (art.pixels == nullptr) {
            return nullptr;
        }
        auto initData = std::make_shared<Ship::ResourceInitData>();
        initData->Path = "romhack-art:" + name;
        auto texture = std::make_shared<Ship::GuiTexture>(initData);
        texture->Data = art.pixels;
        texture->DataSize = (size_t)art.width * art.height * 4;
        texture->Metadata.Width = art.width;
        texture->Metadata.Height = art.height;
        GetFast3dGui()->LoadTextureFromResource(initData->Path, texture);
        result = BoxArt{ initData->Path, ImVec2((float)art.width, (float)art.height) };
        return &*result;
    }
    std::vector<std::filesystem::path> images;
    if (const auto overlay = filePaths.find(name); overlay != filePaths.end()) {
        for (const char* extension : { ".png", ".jpg", ".jpeg" }) {
            images.push_back(std::filesystem::path(overlay->second).replace_extension(extension));
        }
        for (const char* extension : { ".png", ".jpg", ".jpeg" }) {
            images.push_back(overlay->second.parent_path() / (const char8_t*)(RomhackLabel(name) + extension).c_str());
        }
    }
    for (const std::filesystem::path& image : images) {
        std::error_code error;
        if (std::filesystem::is_regular_file(image, error)) {
            sBoxArtLoads.emplace(name, std::async(std::launch::async, DecodeBoxArt, image));
            return nullptr;
        }
    }
    sBoxArts[name] = std::nullopt;
    return nullptr;
}

void LighthouseRomhackMenuWindow::DrawElement() {
    const std::string activeHack = GetActiveHack();
    std::vector<std::string> hacks;
    for (const auto& [name, category] : modCategory) {
        if (category == ModCategory::Romhack) {
            hacks.push_back(name);
        }
    }
    std::sort(hacks.begin(), hacks.end(), [](const std::string& a, const std::string& b) {
        const std::string& left = RomhackLabel(a);
        const std::string& right = RomhackLabel(b);
        return std::lexicographical_compare(left.begin(), left.end(), right.begin(), right.end(),
                                            [](char c1, char c2) { return std::tolower(c1) < std::tolower(c2); });
    });
    hacks.insert(hacks.begin(), "");
    if (!sChosenHack || std::find(hacks.begin(), hacks.end(), *sChosenHack) == hacks.end()) {
        sChosenHack = activeHack;
    }

    const BoxArt* art = sChosenHack->empty() ? nullptr : GetBoxArt(*sChosenHack);
    const bool showArt = art != nullptr &&
                         ImGui::GetContentRegionAvail().x >= ImGui::GetFontSize() * kBoxArtMinPageWidth &&
                         ImGui::BeginTable("romhackMenu", 2, ImGuiTableFlags_SizingStretchProp);
    if (showArt) {
        ImGui::TableSetupColumn("Choice", ImGuiTableColumnFlags_WidthStretch, 0.55f);
        ImGui::TableSetupColumn("Box Art", ImGuiTableColumnFlags_WidthStretch, 0.45f);
        ImGui::TableNextColumn();
    }

    LighthouseGui::mLighthouseMenu->MenuDrawItem(generateRomhackWidget, 200,
                                                 static_cast<UIWidgets::Colors>(LighthouseGui::GetMenuThemeColor()));

    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(
        UIWidgets::ColorValues.at(UIWidgets::Colors::Yellow),
        "Pick a romhack here, then use the Mod Menu to manage that hack's mods. Romhack overlays live "
        "in mods/~romhacks/, and changes require a restart. A .png or .jpg beside an overlay, named "
        "after it or after the romhack, shows as box art when the menu is wide enough. About 1000 pixels on "
        "the longest side, such as 940x654, works best.");
    ImGui::PopTextWrapPos();

    std::vector<std::string> labels = { "None" };
    for (size_t i = 1; i < hacks.size(); i++) {
        labels.push_back(RomhackLabel(hacks[i]));
    }
    size_t index = std::find(hacks.begin(), hacks.end(), *sChosenHack) - hacks.begin();
    auto comboOptions = UIWidgets::ComboboxOptions().Color(THEME_COLOR);
    comboOptions.disabled = editing;
    comboOptions.disabledTooltip = "Finish editing the Mod Menu's list first.";
    if (UIWidgets::Combobox<size_t>("Romhack", &index, labels, comboOptions)) {
        sChosenHack = hacks[index];
    }
    if (*sChosenHack != activeHack &&
        UIWidgets::Button("Apply & Restart",
                          UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline).Color(THEME_COLOR))) {
        LighthouseGui::RegisterPopup("Apply & Restart",
                                     "Switching romhacks requires a restart. Relaunch Lighthouse now?", "Restart",
                                     "Cancel", [chosen = *sChosenHack]() {
                                         for (const std::string& name : std::vector<std::string>(enabledModFiles)) {
                                             if (IsRomhackOverlay(name)) {
                                                 DisableMod(name);
                                             }
                                         }
                                         if (!chosen.empty()) {
                                             EnableMod(chosen);
                                         }
                                         SaveModsAndRelaunch();
                                     });
    }

    if (showArt) {
        ImGui::TableNextColumn();
        const float width = ImGui::GetContentRegionAvail().x;
        const float tallest = std::min(width * 1.25f, ImGui::GetMainViewport()->Size.y * 0.55f);
        const float scale = std::min(width / art->size.x, tallest / art->size.y);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (width - art->size.x * scale) / 2);
        ImGui::Image(GetFast3dGui()->GetTextureByName(art->texture), art->size * scale);
        ImGui::EndTable();
    }
}

static void RegisterModMenuWidgets() {
    enableModsWidget = { .name = "Enable Mods", .type = WidgetType::WIDGET_CVAR_CHECKBOX };
    enableModsWidget.CVar(CVAR_SETTING("Mods.AlternateAssets"))
        .RaceDisable(false)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .Options(UIWidgets::CheckboxOptions()
                     .DisabledTooltip("Temporarily disabled while editing mods list.")
                     .Color(THEME_COLOR)
                     .Tooltip("Toggle mods. For graphics mods, this means toggling between default and mod graphics.")
                     .DefaultValue(true))
        .PreFunc([&](WidgetInfo& info) {
            auto options = std::static_pointer_cast<UIWidgets::CheckboxOptions>(info.options);
            options->disabled = editing;
        });
    LighthouseGui::mLighthouseMenu->AddSearchWidget(
        { enableModsWidget, "Settings", "Mod Menu", "Top", "alternate assets" });

    tabHotkeyWidget = { .name = "Mods Tab Hotkey", .type = WidgetType::WIDGET_CVAR_CHECKBOX };
    tabHotkeyWidget.CVar(CVAR_SETTING("Mods.AlternateAssetsHotkey"))
        .RaceDisable(false)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .Options(UIWidgets::CheckboxOptions()
                     .Color(THEME_COLOR)
                     .Tooltip("Allows pressing the Tab key to toggle mods")
                     .DefaultValue(true));
    LighthouseGui::mLighthouseMenu->AddSearchWidget(
        { tabHotkeyWidget, "Settings", "Mod Menu", "Top", "alternate assets tab hotkey" });

    generateRomhackWidget = { .name = "Generate Romhack from ROM", .type = WidgetType::WIDGET_BUTTON };
    generateRomhackWidget.RaceDisable(false)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .Callback([](WidgetInfo& info) {
            LighthouseGui::RegisterPopup(
                "Generate Romhack from ROM",
                "Select a romhack ROM to extract as a mod overlay. Torch will\n"
                "generate a slim mod o2r in your mods/~romhacks/ folder alongside\n"
                "the existing bk.o2r. Lighthouse closes when extraction finishes so\n"
                "the mod loads on the next launch.",
                "Select ROM", "Cancel", []() { RequestInlineModExtraction(); }, nullptr);
        })
        .Options(UIWidgets::ButtonOptions()
                     .Size(UIWidgets::Sizes::Inline)
                     .Tooltip("Pick a romhack ROM and extract it as a slim mod overlay into the mods/~romhacks/ "
                              "folder. Lighthouse closes afterward so the mod loads on the next launch."));
    LighthouseGui::mLighthouseMenu->AddSearchWidget(
        { generateRomhackWidget, "Settings", "Romhack Menu", "Top", "generate romhack rom extract overlay" });
}

static RegisterMenuInitFunc menuInitFunc(RegisterModMenuWidgets);

void MaybeShowModConflictPopup() {
    if (sQuarantinedConflicts.empty()) {
        return;
    }
    std::string body = "Multiple romhack mods were enabled, each carrying their own game config.\n"
                       "Loading more than one would cause problems, so all of them have been\n"
                       "disabled for this session.\n\n"
                       "The disabled romhacks are:\n";
    for (const auto& name : sQuarantinedConflicts) {
        body += "  - " + name + "\n";
    }
    body += "\nPick one in Settings -> Romhack Menu.";
    LighthouseGui::RegisterPopup("Romhack Mod Conflict", body, "OK", "", nullptr, nullptr);
    sQuarantinedConflicts.clear();
}

void NoteOutdatedLanguagePack(const std::string& name) {
    sOutdatedLanguagePacks.push_back(name);
}

void MaybeShowOutdatedArchivesPopup() {
    if (sOutdatedRomhacks.empty() && sOutdatedLanguagePacks.empty()) {
        return;
    }
    std::string body = "These were extracted by a different version of Lighthouse and weren't loaded.\n"
                       "Extract each one again from its ROM.\n";
    if (!sOutdatedRomhacks.empty()) {
        body += "\nRomhacks, from Settings -> Romhack Menu -> \"Generate Romhack from ROM\":\n";
        for (const auto& name : sOutdatedRomhacks) {
            body += "  - " + name + "\n";
        }
    }
    if (!sOutdatedLanguagePacks.empty()) {
        body += "\nLanguage packs, from Settings -> General -> Languages -> \"Add Language Pack from ROM\":\n";
        for (const auto& name : sOutdatedLanguagePacks) {
            body += "  - " + name + "\n";
        }
    }
    LighthouseGui::RegisterPopup("Outdated Archives", body, "OK", "", nullptr, nullptr);
    sOutdatedRomhacks.clear();
    sOutdatedLanguagePacks.clear();
}

void SetSoleEnabledRomhack(const std::string& keepBasename) {
    const std::string modsPath = Ship::Context::GetPathRelativeToAppDirectory("mods");
    if (modsPath.empty() || !std::filesystem::is_directory(modsPath)) {
        SPDLOG_WARN("[ModMenu] modsPath empty or not a directory: '{}'", modsPath);
        return;
    }
    SPDLOG_INFO("[ModMenu] modsPath='{}', keep='{}', initial enabled='{}', disabled='{}'", modsPath, keepBasename,
                CVarGetString(CVAR_SETTING("EnabledMods"), ""), CVarGetString(CVAR_SETTING("DisabledMods"), ""));

    auto enabled = GetEnabledModsFromCVar();
    auto disabled = GetDisabledModsFromCVar();
    bool changed = false;

    auto eraseFrom = [&](std::vector<std::string>& v, const std::string& name) {
        auto it = std::find(v.begin(), v.end(), name);
        if (it != v.end()) {
            v.erase(it);
            return true;
        }
        return false;
    };

    for (const auto& entry : std::filesystem::recursive_directory_iterator(
             modsPath, std::filesystem::directory_options::follow_directory_symlink)) {
        if (entry.is_directory())
            continue;
        if (!StringHelper::IEquals(entry.path().extension().string(), ".o2r"))
            continue;
        if (!ArchiveHasGameConfig(entry.path()))
            continue;

        std::string basename = entry.path().stem().string();
        if (basename == keepBasename) {
            // The file we just generated: make sure it's enabled (covers the
            // in-place re-extract case where its name was already on the list).
            bool wasDisabled = eraseFrom(disabled, basename);
            if (std::find(enabled.begin(), enabled.end(), basename) == enabled.end()) {
                enabled.push_back(basename);
                changed = true;
            } else if (wasDisabled) {
                changed = true;
            }
            if (wasDisabled) {
                SPDLOG_INFO("[ModMenu] Keeping freshly-generated romhack overlay '{}' enabled", basename);
            }
        } else if (eraseFrom(enabled, basename) ||
                   std::find(disabled.begin(), disabled.end(), basename) == disabled.end()) {
            // A different romhack overlay: disable it so the new one is the
            // sole enabled aGameConfig carrier.
            if (std::find(disabled.begin(), disabled.end(), basename) == disabled.end()) {
                disabled.push_back(basename);
            }
            SPDLOG_INFO("[ModMenu] Disabling existing romhack overlay '{}' so the freshly-generated mod boots cleanly",
                        basename);
            changed = true;
        }
    }

    if (changed) {
        // Write the updated lists directly to the CVars. We can't go through
        // the in-memory enabledModFiles/disabledModFiles + SetEnabledModsCVarValue
        // path because UpdateModFiles hasn't run yet and those vectors are stale.
        std::string e, d;
        for (size_t i = 0; i < enabled.size(); i++) {
            if (i)
                e += '|';
            e += enabled[i];
        }
        for (size_t i = 0; i < disabled.size(); i++) {
            if (i)
                d += '|';
            d += disabled[i];
        }
        CVarSetString(CVAR_SETTING("EnabledMods"), e.c_str());
        CVarSetString(CVAR_SETTING("DisabledMods"), d.c_str());
        Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    }
}

bool IsInlineModExtractionBusy() {
    return sInlineExtracting.load();
}

// Kick off the (detached) extraction worker for a ROM the user already picked + loaded.
static void BeginInlineExtraction(std::shared_ptr<GameExtractor> extractor, bool langPack) {
    sInlineFile = extractor->GetRomPath();
    sInlineCount = 0;
    sInlineTotal = 0;
    sInlineResult = 0;
    sInlineLangPack = langPack;
    sInlineExtracting = true;
    std::thread([ex = std::move(extractor)]() mutable {
        const bool ok = ex->GenerateOTR(sInlineCount, sInlineTotal, "bk");
        sInlineResult = ok ? 1 : 2;
        sInlineExtracting = false;
    }).detach();
}

// Shared body of the two public requests: pick a ROM, load it, and start extraction. Language packs
// add a couple of region gates before the common kickoff. The extractor is a shared_ptr so it stays
// alive across the async pick (captured in the callback) and the detached extraction thread.
static void StartInlineRomExtraction(bool langPack) {
    if (sInlineExtracting.load()) {
        return;
    }
    auto extractor = std::make_shared<GameExtractor>();
    extractor->SelectGameFromUI([extractor, langPack](bool ok) {
        if (!ok) {
            return; // cancelled or failed to load
        }
        if (langPack) {
            if (extractor->IsRomhack()) {
                LighthouseGui::RegisterPopup("Not a Retail ROM",
                                             "That file is a romhack, not a retail Banjo-Kazooie ROM.\n"
                                             "\n"
                                             "To extract it as a mod overlay instead, use\n"
                                             "Settings -> Romhack Menu -> \"Generate Romhack from ROM\".",
                                             "OK", "", nullptr, nullptr);
                return;
            }
            // Refuse a pack when we already have it as bk.o2r.
            const std::string region = extractor->GetRegionSlug();
            if (region.empty()) {
                LighthouseGui::RegisterPopup("Unrecognized ROM",
                                             "That file isn't a recognized Banjo-Kazooie ROM, so no\n"
                                             "language pack could be made from it.",
                                             "OK", "", nullptr, nullptr);
                return;
            }
            if (region == Lighthouse::BaseRegionSlug()) {
                LighthouseGui::RegisterPopup("Already Have This Language",
                                             "Your base game data (bk.o2r) already provides this region's\n"
                                             "dialog, so there's no need to add it as a language pack.",
                                             "OK", "", nullptr, nullptr);
                return;
            }
            // Re-extracting a region overwrites its existing pack (e.g. to refresh it after an
            // update), so a pre-existing mods/~lang/bk<region>.o2r is fine.
            std::error_code ec;
            std::filesystem::create_directories(Ship::Context::GetPathRelativeToAppDirectory("mods/~lang"), ec);
            extractor->SetDialogPack(true);
        } else if (!extractor->IsRomhack()) {
            LighthouseGui::RegisterPopup("Not a Romhack",
                                         "That file is a retail Banjo-Kazooie ROM, not a romhack.\n"
                                         "Extracting it here would overwrite your base game data.\n"
                                         "\n"
                                         "To add its dialog as another language instead, use\n"
                                         "Settings -> Languages -> \"Add Language Pack from ROM\".",
                                         "OK", "", nullptr, nullptr);
            return;
        }
        BeginInlineExtraction(extractor, langPack);
    });
}

void RequestInlineModExtraction() {
    StartInlineRomExtraction(false);
}

void RequestInlineLanguagePackExtraction() {
    StartInlineRomExtraction(true);
}

void DrawInlineModExtraction() {
    if (GameExtractor::sCustomCodePromptRequested.exchange(false)) {
        LighthouseGui::RegisterPopup(
            "Custom Code Romhack Detected",
            "This romhack ships custom code.\n"
            "Lighthouse cannot extract this code, so expected\n"
            "behavior will be missing or broken when playing.\n"
            "\n"
            "Continue extraction anyway?",
            "Continue", "Cancel",
            []() {
                GameExtractor::sCustomCodePromptResult = 1;
                GameExtractor::sCustomCodePromptActive = false;
            },
            []() {
                GameExtractor::sCustomCodePromptResult = 0;
                GameExtractor::sCustomCodePromptActive = false;
            });
    }

    // Completion handling.
    const int result = sInlineResult.load();
    if (result == 1 && sInlineLangPack.exchange(false)) {
        sInlineResult = -1;
        // A language pack is an additive archive (no game re-init like a romhack),
        // so a freshly-extracted pack always loads live: register it and rescan.
        const std::string packPath = GameExtractor::sLastOutputPath;
        if (!packPath.empty() && GetArchiveManager()->AddArchive(packPath) == nullptr) {
            // Shouldn't happen for an o2r we just wrote; if it does, the pack is
            // still in mods/~lang and loads on the next launch.
            SPDLOG_WARN("[Lang] Pack '{}' didn't register live; it will load on the next launch.", packPath);
        }
        Lighthouse::RescanLanguages();
        LighthouseGui::RegisterPopup("Language Pack Added",
                                     "The language pack was added and is ready to use.\n"
                                     "Pick it from Settings -> General -> Languages.",
                                     "OK", "", nullptr, nullptr);
    } else if (result == 1) {
        sInlineResult = -1;
        try {
            std::filesystem::path produced(GameExtractor::sLastOutputPath);
            if (std::filesystem::exists(produced) && ArchiveHasGameConfig(produced)) {
                std::filesystem::path romhacksDir =
                    std::filesystem::path(Ship::Context::GetPathRelativeToAppDirectory("mods")) / ROMHACKS_DIR;
                std::filesystem::path dest = romhacksDir / produced.filename();
                std::error_code same;
                if (!std::filesystem::equivalent(produced, dest, same)) {
                    std::filesystem::create_directories(romhacksDir);
                    std::error_code rec;
                    std::filesystem::remove(dest, rec); // replace a prior overlay of the same name
                    std::filesystem::rename(produced, dest);
                    GameExtractor::sLastOutputPath = dest.generic_string();
                    SPDLOG_INFO("[ModMenu] Moved romhack overlay '{}' into {}/", produced.filename().generic_string(),
                                ROMHACKS_DIR);
                }
            }
        } catch (const std::filesystem::filesystem_error& e) {
            SPDLOG_WARN("[ModMenu] Could not relocate romhack overlay into {}/: {}", ROMHACKS_DIR, e.what());
        }
        // Make the freshly-generated romhack the sole enabled overlay so the
        // boot-time aGameConfig conflict check doesn't quarantine it.
        const std::string keep = std::filesystem::path(GameExtractor::sLastOutputPath).stem().string();
        SetSoleEnabledRomhack(keep);
        Ship::Context::GetRawInstance()->GetConsoleVariables()->Save();
        LighthouseGui::RegisterPopup(
            "Mod Installed",
            "The romhack mod was extracted into your mods folder.\n"
            "Lighthouse needs to restart to load it.\n\n"
            "Restart now?",
            "Restart", "Later",
            []() {
                GameEngine::RequestRelaunch();
                Ship::Context::GetRawInstance()->GetWindow()->Close();
            },
            nullptr);
    } else if (result == 2) {
        sInlineResult = -1;
        std::string body = GameExtractor::sLastError.empty()
                               ? "Extraction failed. Check logs/Lighthouse.log for details."
                               : ("Extraction failed:\n\n" + GameExtractor::sLastError);
        LighthouseGui::RegisterPopup("Extraction Failed", body, "OK", "", nullptr, nullptr);
    }

    const bool wantProgress = sInlineExtracting.load() && !GameExtractor::sCustomCodePromptActive.load();
    if (wantProgress && !ImGui::IsPopupOpen("ROM Extraction")) {
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::OpenPopup("ROM Extraction");
    }
    if (!ImGui::IsPopupOpen("ROM Extraction")) {
        return;
    }

    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 8.0f));
    auto color = UIWidgets::ColorValues.at(THEME_COLOR);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(color.x, color.y, color.z, 0.6f));
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(color.x, color.y, color.z, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.3f));
    if (HoneyTheme::BeginModal("ROM Extraction", ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize |
                                                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                                                     ImGuiWindowFlags_NoSavedSettings)) {
        if (!wantProgress) {
            ImGui::CloseCurrentPopup();
        } else {
            const int phase = GameExtractor::sPhase;
            float progress =
                phase == 3 ? 100.0f : (sInlineTotal > 0 ? (float)sInlineCount / (float)sInlineTotal : 0.0f) * 100.0f;
            if (progress > 100.0f) {
                progress = 100.0f;
            }

            const auto filename = std::filesystem::path(sInlineFile).filename().string();
            if (phase == 3) {
                ImGui::Text("Done!");
            } else if (phase >= 1) {
                ImGui::Text("Processing %s... (Step %d/2)", filename.c_str(), phase);
                if (Companion::Instance != nullptr && !Companion::Instance->GetCurrentAssetName().empty()) {
                    auto assetName = Companion::Instance->GetCurrentAssetName();
                    const float maxWidth = 600.0f - ImGui::GetStyle().WindowPadding.x * 2;
                    if (ImGui::CalcTextSize(assetName.c_str()).x > maxWidth) {
                        const std::string ellipsis = "...";
                        const float ellipsisWidth = ImGui::CalcTextSize(ellipsis.c_str()).x;
                        while (assetName.size() > 3 &&
                               ImGui::CalcTextSize(assetName.c_str()).x > maxWidth - ellipsisWidth) {
                            assetName.pop_back();
                        }
                        assetName += ellipsis;
                    }
                    ImGui::Text("%s", assetName.c_str());
                }
            } else {
                ImGui::Text("Starting up...");
            }

            std::string overlay;
            if (sInlineTotal > 0 && sInlineCount > 0) {
                overlay = std::to_string((int)progress) + "%";
            } else if (phase >= 1) {
                overlay = "Reading ROM, please wait...";
            } else {
                overlay = "Starting up...";
            }
            ImGui::ProgressBar(progress / 100.0f, ImVec2(600.0f, 50.0f), overlay.c_str());
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(2);
}
