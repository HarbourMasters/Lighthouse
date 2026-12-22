#include "MiscBehavior.h"

#include "port/ShipInit.hpp"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Spoiler/Spoiler.h"
#include "port/ShipUtils.h"
#include "port/UI/Notification.h"
#include <spdlog/spdlog.h>

#include "save.h"

extern "C" {
#include "core2/gc/zoombox.h"

extern s8 gameFile_GameIdToFileIdMap[4];
void func_803152C4(GcZoombox* self);
}

static void FinishPortraitCrossfade(GcZoombox* zoombox) {
    func_803152C4(zoombox);
    zoombox->unk1A4_14 = 0;
    zoombox->unk1A4_13 = 0;
    zoombox->unk17C = 0.0f;
}

static bool sSeedGenerationFailed = false;

static void RefuseSeed(const char* message) {
    sSeedGenerationFailed = true;
    Notification::Emit({
        .prefix = "Seed Failure:",
        .prefixColor = ImVec4(1.0f, 0.2f, 0.2f, 1.0f),
        .message = message,
    });
}

void RegisterMiscBehaviourListeners() {
    REGISTER_LISTENER(OnFileSelectPortrait, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        OnFileSelectPortrait* ev = (OnFileSelectPortrait*)event;

        if (ev->zoombox == nullptr || ev->gamenum < 0 || ev->gamenum >= 3) {
            return;
        }

        int32_t fileNum = gameFile_GameIdToFileIdMap[ev->gamenum];
        bool isRando = fileNum >= 0 && fileNum < 4 && gameFile_saveData[fileNum].magic != 0 &&
                       gameFile_saveData[fileNum].shipSaveData.fileType == FILE_TYPE_SAVE_RANDO;
        bool isRetroAchievements = fileNum >= 0 && fileNum < 4 && gameFile_saveData[fileNum].magic != 0 &&
                                   !Ship_IsCStringEmpty(gameFile_saveData[fileNum].shipSaveData.retroAchievementsUser);
        // An empty slot shows what a new file would be
        if (fileNum >= 0 && fileNum < 4 && gameFile_saveData[fileNum].magic == 0) {
            isRando = CVarGetInteger(CVAR_RANDOMIZER_SETTING("Enable"), 0) && !RomhackConfig_IsActive();
            isRetroAchievements = CVarGetInteger(CVAR_PREFIX_RETROACHIEVEMENTS ".Mode", 0);
        }

        // Cheato zoombox sprite for Rando files, a Jiggy for RetroAchievements files, otherwise Vanilla
        GcZoomboxSprite wanted = isRando               ? ZOOMBOX_SPRITE_5B_CHEATO
                                 : isRetroAchievements ? ZOOMBOX_SPRITE_6_JIGGY_PAUSE
                                                       : ZOOMBOX_SPRITE_C_BANJO;
        if (gczoombox_loadSprite((GcZoombox*)ev->zoombox, wanted)) {
            FinishPortraitCrossfade((GcZoombox*)ev->zoombox);
        }
    });

    REGISTER_LISTENER(OnGameLoad, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        OnGameLoad* ev = (OnGameLoad*)event;
        selectedFileNum = ev->fileNum;
        Rando::Logic::shuffledPool.clear();
    });

    REGISTER_LISTENER(OnGameStart, EVENT_PRIORITY_NORMAL, [](IEvent* event) { ShipInit::Init("IS_RANDO"); });

    REGISTER_LISTENER(OnSaveLoad, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        OnSaveLoad* ev = (OnSaveLoad*)event;
        SaveData* saveData = (SaveData*)ev->saveData;

        Rando::Logic::shuffledPool.clear();

        if (saveData->magic != 0) {
            if (saveData->shipSaveData.fileType == FILE_TYPE_SAVE_RANDO) {
                Rando::Logic::GeneratePoolFromSaveData(saveData);
            }
            return;
        }

        if (CVarGetInteger(CVAR_RANDOMIZER_SETTING("Enable"), 0) && !RomhackConfig_IsActive()) {
            Rando::Logic::InitializeSaveData(saveData);
            std::string spoilerPath = CVarGetString(CVAR_RANDOMIZER_SETTING("SpoilerFile"), "");
            if (CVarGetInteger(CVAR_RANDOMIZER_SETTING("UseExistingLog"), 0) && !spoilerPath.empty()) {
                // std::string spoilerPath = CVarGetString(CVAR_RANDOMIZER_SETTING("SpoilerFile"), "");
                bool loaded = false;
                try {
                    loaded = Rando::Spoiler::GenerateFromSpoiler(Rando::Spoiler::LoadFromFile(spoilerPath.c_str()));
                } catch (const std::exception& e) {
                    SPDLOG_ERROR("Spoiler log {} didn't load: {}", spoilerPath, e.what());
                }
                if (!loaded) {
                    RefuseSeed("couldn't load the spoiler log.");
                    return;
                }
            } else {
                if (!Rando::Logic::GenerateShufflePool(saveData)) {
                    RefuseSeed("couldn't place every item. Try again or change settings.");
                    return;
                }
                Rando::Logic::GrantStartingLoadout();
                Rando::Logic::GrantFileProgressFlags();
                std::string spoilerName = std::to_string(saveData->shipSaveData.randoSaveData.seedId).c_str();
                std::erase(spoilerName, '-');
                spoilerName += ".json";
                Rando::Spoiler::SaveToFile(spoilerName, Rando::Spoiler::GenerateFromPoolGeneration());
            }

            saveData->shipSaveData.fileType = FILE_TYPE_SAVE_RANDO;
            saveData->shipSaveData.fileCreatedAt = GetUnixTimestamp();
        }
    });

    // Refuse a new file whose seed failed to generate.
    REGISTER_VB_SHOULD(VB_GAMESELECT_START_GAME, EVENT_PRIORITY_NORMAL, {
        if (sSeedGenerationFailed) {
            Actor* actor = va_arg(args, Actor*);
            s32 gameNumber = va_arg(args, s32);
            sSeedGenerationFailed = false;
            Ship_RefuseGameStart(actor, gameNumber);
            *should = false;
        }
    });

    REGISTER_LISTENER(OnLoadFileSelect, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        OnLoadFileSelect* ev = (OnLoadFileSelect*)event;

        selectedFileNum = DEFAULT_FILE_NUM;
        ShipInit::Init("IS_RANDO");
    });
}

void RegisterMiscBehaviour() {
    COND_HOOK(OnSetJiggyList, EVENT_PRIORITY_NORMAL, IS_RANDO,
              [](IEvent* event) { Rando::Logic::RefreshReachableRegions(); })
}

static RegisterShipInitFunc initFunc(RegisterMiscBehaviour, { "IS_RANDO" });
static RegisterShipInitFunc initListenersFunc(RegisterMiscBehaviourListeners, { "BOOT" });
