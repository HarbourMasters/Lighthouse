/*
 *  The file select's portrait: Cheato for a rando file, a Jiggy for a
 *  RetroAchievements file and Banjo otherwise. An empty slot shows what a new
 *  file would be.
 *
 *  The hook is always on. It draws every file's portrait.
 */

#include <libultraship/bridge/consolevariablebridge.h>
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/ShipInit.hpp"
#include "port/ShipUtils.h"
#include "port/UI/cvar_prefixes.h"

#include "save.h"

extern "C" {
#include "core2/gc/zoombox.h"

extern SaveData gameFile_saveData[4];
extern s8 gameFile_GameIdToFileIdMap[4];
void func_803152C4(GcZoombox* self);
}

static void FinishPortraitCrossfade(GcZoombox* zoombox) {
    func_803152C4(zoombox);
    zoombox->unk1A4_14 = 0;
    zoombox->unk1A4_13 = 0;
    zoombox->unk17C = 0.0f;
}

static void RegisterFileSelect_Init() {
    COND_HOOK(OnFileSelectPortrait, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        OnFileSelectPortrait* ev = (OnFileSelectPortrait*)event;

        if (ev->zoombox == nullptr || ev->gamenum < 0 || ev->gamenum >= 3) {
            return;
        }

        int32_t fileNum = gameFile_GameIdToFileIdMap[ev->gamenum];
        bool isRando = fileNum >= 0 && fileNum < 4 && gameFile_saveData[fileNum].magic != 0 &&
                       gameFile_saveData[fileNum].shipSaveData.fileType == FILE_TYPE_SAVE_RANDO;
        bool isRetroAchievements = fileNum >= 0 && fileNum < 4 && gameFile_saveData[fileNum].magic != 0 &&
                                   !Ship_IsCStringEmpty(gameFile_saveData[fileNum].shipSaveData.retroAchievementsUser);
        if (fileNum >= 0 && fileNum < 4 && gameFile_saveData[fileNum].magic == 0) {
            isRando = CVarGetInteger(CVAR_RANDOMIZER_SETTING("Enable"), 0) && !RomhackConfig_IsActive();
            isRetroAchievements = CVarGetInteger(CVAR_PREFIX_RETROACHIEVEMENTS ".Mode", 0);
        }

        GcZoomboxSprite wanted = isRando               ? ZOOMBOX_SPRITE_5B_CHEATO
                                 : isRetroAchievements ? ZOOMBOX_SPRITE_6_JIGGY_PAUSE
                                                       : ZOOMBOX_SPRITE_C_BANJO;
        if (gczoombox_loadSprite((GcZoombox*)ev->zoombox, wanted)) {
            FinishPortraitCrossfade((GcZoombox*)ev->zoombox);
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterFileSelect_Init);
