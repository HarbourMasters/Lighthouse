#ifdef USE_RETROACHIEVEMENTS

#include <algorithm>
#include <cstdio>
#include <cstring>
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
#include "port/Rando/Rando.h"
#include "port/RetroAchievements/RetroAchievements.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Romhack/RomhackTable.h"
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

extern "C" s8 gameFile_GameIdToFileIdMap[4];
extern "C" uint32_t GameEngine_GetSampleRate();

namespace LighthouseGui {
extern std::shared_ptr<LighthouseMenu> mLighthouseMenu;
} // namespace LighthouseGui

namespace {

// Set 10210's US 1.0 .z64. Lighthouse runs US 1.0 logic whatever ROM or language pack its assets came from.
constexpr const char* kUs10Hash = "b29599651a13f681c9923d69354bf4a3";

// No menu widget.
constexpr const char* kTriggerFFParade = CVAR_DEVELOPER_TOOLS("TriggerFFParade");

bool BecomesRetroAchievementsFile(const SaveData& save) {
    return save.magic == 0 && CVarGetInteger(CVAR_RA("Mode"), 0) &&
           !CVarGetInteger(CVAR_RANDOMIZER_SETTING("Enable"), 0);
}

bool IsRetroAchievementsFile(int32_t fileNum) {
    if (fileNum < 0 || fileNum >= 4) {
        return false;
    }
    const SaveData& save = gameFile_saveData[fileNum];
    return !Ship_IsCStringEmpty(save.shipSaveData.retroAchievementsUser) || BecomesRetroAchievementsFile(save);
}

// gameSelect.c's buzzer for an empty file, then the file's actor back to idle.
void RefuseGameStart(Actor* actor, s32 gameNumber, const std::string& reason) {
    coMusicPlayer_playMusic(COMUSIC_2C_BUZZER, 22000);
    if (gameNumber == 0) { // CH_GAME_SELECT_SAVEFILE_0_BED
        func_802C75A0(actor, 1);
    }
    subaddie_set_state(actor, 1);
    actor_loopAnimation(actor);
    RetroAchievements::Port::Notify("RetroAchievements:", reason);
}

void RegisterRetroAchievements() {
    // Applying a preset runs every init function again.
    if (RetroAchievements::GetClient() != nullptr) {
        return;
    }
    RetroAchievements::Init();

    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_LOW, [](IEvent*) { RetroAchievements::OnGameFrame(); });

    REGISTER_LISTENER(OnGameLoad, EVENT_PRIORITY_LOW, [](IEvent* event) {
        const int32_t fileNum = ((OnGameLoad*)event)->fileNum;
        RetroAchievements::OnFileLoaded(fileNum, IsRetroAchievementsFile(fileNum));
    });

    REGISTER_LISTENER(OnSaveLoad, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        SaveData* saveData = (SaveData*)((OnSaveLoad*)event)->saveData;
        if (!BecomesRetroAchievementsFile(*saveData)) {
            return;
        }
        saveData->shipSaveData.retroAchievementsRevoked = 0;
        std::snprintf(saveData->shipSaveData.retroAchievementsUser,
                      sizeof(saveData->shipSaveData.retroAchievementsUser), "%s",
                      RetroAchievements::GetUsername().c_str());
    });

    REGISTER_VB_SHOULD(VB_GAMESELECT_START_GAME, EVENT_PRIORITY_NORMAL, {
        Actor* actor = va_arg(args, Actor*);
        s32 gameNumber = va_arg(args, s32);
        const int32_t fileNum = (gameNumber >= 0 && gameNumber < 4) ? gameFile_GameIdToFileIdMap[gameNumber] : -1;
        std::string reason;
        if (*should && IsRetroAchievementsFile(fileNum)) {
            reason = RetroAchievements::Port::ModeBlocker();
            if (reason.empty() && BecomesRetroAchievementsFile(gameFile_saveData[fileNum]) &&
                RetroAchievements::GetUsername().empty()) {
                reason = "Log in to RetroAchievements first, or turn off RetroAchievements Mode.";
            }
        }
        if (!reason.empty()) {
            SPDLOG_INFO("[RetroAchievements] File {} didn't start: {}", fileNum, reason);
            RefuseGameStart(actor, gameNumber, reason);
            *should = false;
        }
    });
}

// Vanilla is off for a checkbox, even a fix that defaults on, and the default for anything else.
void LockMenu(std::vector<std::string>& changed) {
    auto gui = Ship::Context::GetRawInstance()->GetWindow()->GetGui();

    auto lockInt = [&](WidgetInfo& widget, int32_t codeDefault, int32_t vanilla) {
        if (CVarGetInteger(widget.cVar, codeDefault) != vanilla) {
            RetroAchievements::LockInt(widget.cVar, vanilla);
            changed.push_back(widget.name);
        }
    };
    LighthouseGui::mLighthouseMenu->ForEachWidget([&](const std::string& menu, WidgetInfo& widget) {
        if (widget.raSafe) {
            return;
        }
        // Rando settings only shape the next seed, and RA files are never rando files, so only its switch is locked.
        if (menu == "Rando" &&
            (widget.cVar == nullptr || std::strcmp(widget.cVar, CVAR_RANDOMIZER_SETTING("Enable")) != 0)) {
            return;
        }
        if (widget.type == WIDGET_WINDOW_BUTTON) {
            if (widget.windowName != nullptr && widget.windowName[0] != '\0') {
                auto window = gui->GetGuiWindow(widget.windowName);
                if (window != nullptr && window->IsVisible()) {
                    window->Hide();
                    changed.push_back(widget.windowName);
                }
            }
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
                    RetroAchievements::LockFloat(widget.cVar, codeDefault);
                    changed.push_back(widget.name);
                }
            } break;
            default:
                break;
        }
    });

    if (CVarGetInteger(kTriggerFFParade, 0) != 0) {
        RetroAchievements::LockInt(kTriggerFFParade, 0);
        changed.push_back("Trigger Furnace Fun Parade");
    }
    auto console = gui->GetGuiWindow("Console");
    if (console != nullptr && console->IsVisible()) {
        console->Hide();
        changed.push_back("Console");
    }

    if (!changed.empty()) {
        gui->SaveConsoleVariablesNextFrame();
    }
}

std::set<std::string> InstalledRomhackHashes() {
    std::set<std::string> hashes;
    std::error_code error;
    const std::filesystem::path folder =
        std::filesystem::path(Ship::Context::GetPathRelativeToAppDirectory("mods")) / "~romhacks";
    // A range-for's increment can throw, and this runs off the main thread.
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
        zip_stat_t stat;
        zip_file_t* file = nullptr;
        if (zip_stat(archive, "raHash", 0, &stat) == 0 && (file = zip_fopen_index(archive, stat.index, 0)) != nullptr) {
            std::string hash(stat.size, '\0');
            const bool read = zip_fread(file, hash.data(), hash.size()) == (zip_int64_t)hash.size();
            zip_fclose(file);
            if (read) {
                hashes.insert(hash);
            }
        }
        zip_close(archive);
    }
    return hashes;
}

} // namespace

namespace RetroAchievements::Port {

// RetroAchievements reads the client name up to the first slash, so the repository's becomes a hyphen.
std::string Product() {
    std::string client = gGitRepo[0] != '\0' ? std::string(gGitRepo) : fmt::format("HarbourMasters/{}", gProjectName);
    std::replace(client.begin(), client.end(), '/', '-');
    std::string product =
        fmt::format("{}/{}.{}.{}", client, gBuildVersionMajor, gBuildVersionMinor, gBuildVersionPatch);
    if (gGitCommitHash[0] != '\0') {
        product += fmt::format("-g{}{}", gGitCommitHash, gGitDirty ? "-dirty" : "");
    }
    return product;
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

std::vector<LibraryGame> LibraryGames() {
    const std::set<std::string> installed = InstalledRomhackHashes();
    std::vector<LibraryGame> games = { { kUs10Hash, true } };
    for (const char* hash : Lighthouse::kRomhackSetHashes) {
        games.push_back({ hash, installed.count(hash) > 0 });
    }
    return games;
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
    // The menu and its windows belong to the window thread.
    Graphics_RunOnRenderThread([](void* changed) { LockMenu(*(std::vector<std::string>*)changed); }, &changed);
    return changed;
}

// Hooks are registered by a setting's value at init, so they're registered again. Between frames, since this can run
// while an event is being sent.
void ReloadSetting(const char* cvar) {
    Lighthouse::RunOnGameThread([path = std::string(cvar)] { ShipInit::Init(path); });
}

bool IsFileRevoked(int32_t file) {
    return gameFile_saveData[file].shipSaveData.retroAchievementsRevoked != 0;
}

void RevokeFile(int32_t file) {
    gameFile_saveData[file].shipSaveData.retroAchievementsRevoked = 1;
}

std::string FileOwner(int32_t file) {
    return gameFile_saveData[file].shipSaveData.retroAchievementsUser;
}

void Notify(const std::string& prefix, const std::string& message) {
    Notification::Emit({ .prefix = prefix, .message = message });
}

void Toast(const char* badge, const std::string& heading, const std::string& title, const std::string& suffix,
           float seconds) {
    Notification::Emit({
        .itemIcon = badge,
        .prefix = heading,
        .prefixColor = ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
        .message = title,
        .suffix = suffix,
        .remainingTime = seconds,
        .stacked = true,
    });
}

} // namespace RetroAchievements::Port

static RegisterShipInitFunc initFunc(RegisterRetroAchievements);

#endif
