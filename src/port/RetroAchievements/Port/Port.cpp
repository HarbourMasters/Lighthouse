/*
 * This is Lighthouse's side of RetroAchievements. It gives the core what it asks the port for, and calls the core
 * from the game's hooks.
 *
 * A file plays for achievements once it has an owner. A new file gets one when it starts with RetroAchievements Mode
 * on. Only a reset ends a session, since Jiggies of Time's set watches the intro after save and quit.
 *
 * The lock turns checkboxes off and sets everything else to its default. Rando's settings stay unlocked, since they
 * only shape the next seed. At the file select the lock reloads its settings right away, since the file's save loads
 * in the same call.
 */

#ifdef USE_RETROACHIEVEMENTS

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <set>

#include <libultraship/libultraship.h>
#include <rc_consoles.h>
#include <ship/utils/StringHelper.h>
#include <spdlog/fmt/fmt.h>
#include <spdlog/spdlog.h>
#include <zip.h>

#include "port/Engine.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/FrameHost.h"
#include "port/Patches/Patches.h"
#include "port/RetroAchievements/Menu.h"
#include "port/RetroAchievements/Port/Lock.h"
#include "port/RetroAchievements/RetroAchievements.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Romhack/RomhackTable.h"
#include "port/Save/SaveManager.h"
#include "port/SettingLocks.h"
#include "port/ShipInit.hpp"
#include "port/ShipUtils.h"
#include "port/UI/LighthouseMenu.h"
#include "port/UI/Notification.h"
#include "port/UI/cvar_prefixes.h"
#include "port/build.h"
#ifdef USE_NETWORKING
#include "port/Network/Anchor/Anchor.h"
#endif

#include "functions.h"
#include "save.h"

extern "C" SaveData gameFile_saveData[4];
extern "C" s8 gameFile_GameIdToFileIdMap[4];
extern "C" uint32_t GameEngine_GetSampleRate();

namespace LighthouseGui {
extern std::shared_ptr<LighthouseMenu> mLighthouseMenu;
} // namespace LighthouseGui

namespace {

// The US 1.0 ROM's hash, which the Banjo-Kazooie set links.
constexpr const char* kUs10Hash = "b29599651a13f681c9923d69354bf4a3";

// Has no menu widget, so LockMenu locks it by name.
constexpr const char* kTriggerFFParade = CVAR_DEVELOPER_TOOLS("TriggerFFParade");

constexpr const char* kLockOwner = "RetroAchievements Mode";

// The file the file select shows, or -1.
int32_t sShownFile = -1;
std::atomic<bool> sLocked = false;

SaveData& FileSave(int32_t file) {
    return gameFile_saveData[gameFile_GameIdToFileIdMap[file]];
}

bool BecomesRetroAchievementsFile(const SaveData& save) {
    return save.magic == 0 && CVarGetInteger(CVAR_RA("Mode"), 0) &&
           !CVarGetInteger(CVAR_RANDOMIZER_SETTING("Enable"), 0);
}

bool IsRetroAchievementsFile(const SaveData& save) {
    return !Ship_IsCStringEmpty(save.shipSaveData.retroAchievementsUser) || BecomesRetroAchievementsFile(save);
}

// The lock is only for a RetroAchievements file.
bool WantsLock() {
    return RetroAchievements::IsRetroAchievementsFileInPlay() ||
           (sShownFile >= 0 && IsRetroAchievementsFile(FileSave(sShownFile)));
}

void SelectFile(int32_t file) {
    SaveManager_SetGlobalOwner("");
    sShownFile = file;
    RetroAchievements::OnFileSelected(file);
    if (RetroAchievements::IsModeActive()) {
        RetroAchievements::Port::LockSettings();
    }
    SettingLocks::ReloadNow();
}

void RegisterRetroAchievements() {
    RetroAchievements::Init();

    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_LOW, [](IEvent*) { RetroAchievements::OnGameFrame(); });

    REGISTER_LISTENER(OnLoadFileSelect, EVENT_PRIORITY_LOW, [](IEvent*) { SelectFile(gameSelect_getGameNumber()); });

    REGISTER_LISTENER(OnReset, EVENT_PRIORITY_LOW,
                      [](IEvent*) { Lighthouse::RunOnGameThread([] { SelectFile(-1); }); });

    // The start hook below has already given a new file its owner.
    REGISTER_LISTENER(OnGameStart, EVENT_PRIORITY_LOW, [](IEvent*) {
        SaveManager_SetGlobalOwner(FileSave(gSelectedGameNum).shipSaveData.retroAchievementsUser);
        sShownFile = -1;
        RetroAchievements::OnFileStarted(gSelectedGameNum);
    });

    // Low priority, so a file another start hook refuses doesn't get an owner.
    REGISTER_VB_SHOULD(VB_GAMESELECT_START_GAME, EVENT_PRIORITY_LOW, {
        Actor* actor = va_arg(args, Actor*);
        s32 gameNumber = va_arg(args, s32);
        SaveData& save = FileSave(gameNumber);
        if (*should && IsRetroAchievementsFile(save)) {
            // Read once, so the file can't start without an owner.
            const std::string user = RetroAchievements::GetUsername();
            const bool newFile = BecomesRetroAchievementsFile(save);
            std::string reason = RetroAchievements::Port::ModeBlocker();
            if (reason.empty() && newFile && user.empty()) {
                reason = "Log in to RetroAchievements first, or turn off RetroAchievements Mode.";
            }
            if (!reason.empty()) {
                SPDLOG_INFO("[RetroAchievements] File {} didn't start: {}", gameNumber, reason);
                Ship_RefuseGameStart(actor, gameNumber);
                RetroAchievements::Port::Notify("RetroAchievements:", reason);
                *should = false;
            } else if (newFile) {
                save.shipSaveData.retroAchievementsRevoked = 0;
                std::snprintf(save.shipSaveData.retroAchievementsUser, sizeof(save.shipSaveData.retroAchievementsUser),
                              "%s", user.c_str());
            }
        }
    });
}

void LockMenu(std::vector<std::string>& changed) {
    auto gui = Ship::Context::GetRawInstance()->GetWindow()->GetGui();

    auto hide = [&](const char* name) {
        if (auto window = gui->GetGuiWindow(name); window != nullptr && window->IsVisible()) {
            window->Hide();
            changed.push_back(name);
        }
    };
    auto lockInt = [&](WidgetInfo& widget, int32_t codeDefault, int32_t vanilla) {
        if (CVarGetInteger(widget.cVar, codeDefault) != vanilla) {
            SettingLocks::LockInt(kLockOwner, widget.cVar, vanilla);
            changed.push_back(widget.name);
        }
    };
    LighthouseGui::mLighthouseMenu->ForEachWidget([&](const std::string& menu, WidgetInfo& widget) {
        if (widget.HasOverride(SAFE_FOR_RETROACHIEVEMENTS)) {
            return;
        }
        if (menu == "Rando") {
            return;
        }
        if (widget.type == WIDGET_WINDOW_BUTTON) {
            hide(widget.windowName);
            return;
        }
        if (widget.cVar == nullptr) {
            return;
        }
        switch (widget.type) {
            case WIDGET_CVAR_CHECKBOX:
                lockInt(widget, std::static_pointer_cast<UIWidgets::CheckboxOptions>(widget.options)->defaultValue, 0);
                break;
            case WIDGET_CVAR_COMBOBOX: {
                const int32_t codeDefault =
                    (int32_t)std::static_pointer_cast<UIWidgets::ComboboxOptions>(widget.options)->defaultIndex;
                lockInt(widget, codeDefault, codeDefault);
            } break;
            case WIDGET_CVAR_SLIDER_INT: {
                const int32_t codeDefault =
                    std::static_pointer_cast<UIWidgets::IntSliderOptions>(widget.options)->defaultValue;
                lockInt(widget, codeDefault, codeDefault);
            } break;
            case WIDGET_CVAR_SLIDER_FLOAT: {
                const float codeDefault =
                    std::static_pointer_cast<UIWidgets::FloatSliderOptions>(widget.options)->defaultValue;
                if (CVarGetFloat(widget.cVar, codeDefault) != codeDefault) {
                    SettingLocks::LockFloat(kLockOwner, widget.cVar, codeDefault);
                    changed.push_back(widget.name);
                }
            } break;
            default:
                break;
        }
    });

    if (CVarGetInteger(kTriggerFFParade, 0) != 0) {
        SettingLocks::LockInt(kLockOwner, kTriggerFFParade, 0);
        changed.push_back("Trigger Furnace Fun Parade");
    }
    hide("Console");
}

// Keeps the core's pages usable while the mode locks the rest of the menu.
void RegisterRetroAchievementsMenu() {
    RetroAchievements::Menu::Register();
    LighthouseGui::mLighthouseMenu->ForEachWidget([](const std::string& menu, WidgetInfo& widget) {
        if (menu == "RetroAchievements") {
            widget.OverrideFor(SAFE_FOR_RETROACHIEVEMENTS);
        }
    });
}

// Turning one of the two switches for new files on turns the other off.
void OnNewFileSwitchChanged() {
    static bool sRandoWasOn = false;
    const bool rando = CVarGetInteger(CVAR_RANDOMIZER_SETTING("Enable"), 0) != 0;
    if (rando && CVarGetInteger(CVAR_RA("Mode"), 0) != 0) {
        // The mode was the one turned on if rando was on before.
        CVarSetInteger(sRandoWasOn ? CVAR_RANDOMIZER_SETTING("Enable") : CVAR_RA("Mode"), 0);
        Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    }
    sRandoWasOn = CVarGetInteger(CVAR_RANDOMIZER_SETTING("Enable"), 0) != 0;
}

std::set<std::string> InstalledRomhackHashes() {
    std::set<std::string> hashes;
    std::error_code error;
    const std::filesystem::path folder =
        std::filesystem::path(Ship::Context::GetPathRelativeToAppDirectory("mods")) / "~romhacks";
    // A range-for could throw from its increment, and this runs on a background thread.
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        const std::filesystem::directory_entry& entry = *it;
        if (!StringHelper::IEquals(entry.path().extension().string(), ".o2r")) {
            continue;
        }
        int zipError = 0;
        zip_t* archive = zip_open(entry.path().string().c_str(), ZIP_RDONLY, &zipError);
        if (archive == nullptr) {
            continue;
        }
        if (zip_file_t* file = zip_fopen(archive, "raHash", 0)) {
            char hash[32];
            if (zip_fread(file, hash, sizeof(hash)) == sizeof(hash)) {
                hashes.emplace(hash, sizeof(hash));
            }
            zip_fclose(file);
        }
        zip_close(archive);
    }
    return hashes;
}

} // namespace

namespace RetroAchievements::Port {

// RetroAchievements reads the client name up to the first slash.
// So owner/name becomes owner-name.
std::string Product() {
    std::string client = gGitRepo[0] != '\0' ? gGitRepo : "Lighthouse";
    std::replace(client.begin(), client.end(), '/', '-');
    std::string product =
        fmt::format("{}/{}.{}.{}", client, gBuildVersionMajor, gBuildVersionMinor, gBuildVersionPatch);
    if (gGitCommitHash[0] != '\0') {
        product += fmt::format("-g{}{}", gGitCommitHash, gGitDirty ? "-dirty" : "");
    }
    return product;
}

std::string Name() {
    return "Lighthouse";
}

std::string IssuesUrl() {
    return gGitRepoUrl[0] != '\0' ? std::string(gGitRepoUrl) + "/issues" : "";
}

std::string GameHash(std::string& unavailable) {
    if (RomhackConfig_IsActive()) {
        auto file = Ship::Context::GetRawInstance()->GetResourceManager()->GetArchiveManager()->LoadFile("raHash");
        if (file == nullptr || !file->IsLoaded) {
            unavailable = "This romhack was generated before RetroAchievements support. Generate it again to play it "
                          "for achievements.";
            return "";
        }
        return std::string(file->Buffer->begin(), file->Buffer->end());
    }
    return kUs10Hash;
}

uint32_t ConsoleId() {
    return RC_CONSOLE_NINTENDO_64;
}

std::vector<Rom> Roms() {
    const std::set<std::string> installed = InstalledRomhackHashes();
    std::vector<Rom> roms = { { kUs10Hash, true } };
    for (const Lighthouse::RomhackTableEntry& entry : Lighthouse::kRomhackTable) {
        for (const char* hash : entry.setHashes) {
            if (hash != nullptr) {
                roms.push_back({ hash, installed.contains(hash) });
            }
        }
    }
    return roms;
}

int FramesPerTick() {
    return GameEngine::CurrentViPerTick();
}

uint32_t SampleRate() {
    return GameEngine_GetSampleRate();
}

std::string ModeBlocker() {
#ifdef USE_NETWORKING
    if (Anchor::GetInstance()->isEnabled) {
        return "Anchor is connected. Disconnect it first.";
    }
#endif
    return "";
}

std::vector<std::string> LockSettings() {
    std::vector<std::string> changed;
    sLocked = WantsLock();
    if (!sLocked) {
        SettingLocks::Unlock(kLockOwner);
        return changed;
    }
    // The menu and its windows belong to the render thread.
    Graphics_RunOnRenderThread([](void* changed) { LockMenu(*(std::vector<std::string>*)changed); }, &changed);
    return changed;
}

size_t UnlockSettings() {
    sLocked = false;
    return SettingLocks::Unlock(kLockOwner);
}

bool AreSettingsLocked() {
    return sLocked;
}

bool IsFileRevoked(int32_t file) {
    return FileSave(file).shipSaveData.retroAchievementsRevoked != 0;
}

void RevokeFile(int32_t file) {
    FileSave(file).shipSaveData.retroAchievementsRevoked = 1;
}

std::string FileOwner(int32_t file) {
    return FileSave(file).shipSaveData.retroAchievementsUser;
}

void Notify(const std::string& prefix, const std::string& message) {
    Notification::Emit({ .prefix = prefix, .message = message });
}

void Toast(const char* badge, const std::string& heading, const std::string& title, const std::string& suffix,
           float seconds) {
    Notification::Emit({
        .itemIcon = badge,
        .prefix = heading,
        .prefixColor = UIWidgets::ColorValues.at(UIWidgets::Colors::Gold),
        .message = title,
        .suffix = suffix,
        .remainingTime = seconds,
        .stacked = true,
    });
}

} // namespace RetroAchievements::Port

static RegisterShipInitFunc initFunc(RegisterRetroAchievements, { "BOOT" });
static RegisterShipInitFunc newFileSwitchFunc(OnNewFileSwitchChanged,
                                              { CVAR_RA("Mode"), CVAR_RANDOMIZER_SETTING("Enable") });
static RegisterMenuInitFunc menuInitFunc(RegisterRetroAchievementsMenu);

#endif
