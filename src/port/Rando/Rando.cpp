#include "Rando.h"

#include <random>
#include <string>

#include <libultraship/bridge/consolevariablebridge.h>
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/FrameHost.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Save/SaveManager.h"
#include "port/ShipInit.hpp"
#include "port/UI/cvar_prefixes.h"

extern "C" {
extern SaveData gameFile_saveData[4];
extern s8 gameFile_GameIdToFileIdMap[4];
}

namespace Rando {
static RandoSaveData* sSaveData;

RandoSaveData* SaveData() {
    return sSaveData;
}

std::string NormalizeSeed(std::string_view text) {
    std::string seed;
    for (const char c : text) {
        const bool kept = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' ||
                          c == '_' || (c == ' ' && !seed.empty());
        if (kept && seed.size() < sizeof(RandoSaveData::seed) - 1) {
            seed += c;
        }
    }
    while (!seed.empty() && seed.back() == ' ') {
        seed.pop_back();
    }
    return seed;
}

static std::string GetSeed() {
    static const char kAlphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    std::random_device random;
    std::string seed;
    for (int32_t i = 0; i < 8; i++) {
        seed += kAlphabet[random() & 0x1F];
    }
    return seed;
}

static void Generate(RandoSaveData* rando) {
    GetSeed().copy(rando->seed, sizeof(rando->seed) - 1);
    for (const StaticData::RandoStaticOption& option : StaticData::Options) {
        rando->randoSaveOptions[option.randoOptionId] = CVarGetInteger(option.cvar, option.defaultValue);
    }
    Logic::Generate(rando);
}

static void SetSaveData(ShipSaveData* ship) {
    const bool isRando = ship != nullptr && ship->fileType == FILE_TYPE_SAVE_RANDO &&
                         ship->randoSaveData.seed[0] != '\0' && !RomhackConfig_IsActive();
    RandoSaveData* rando = isRando ? &ship->randoSaveData : nullptr;
    if (rando != sSaveData) {
        sSaveData = rando;
        ShipInit::Init("IS_RANDO");
    }
}

static void RegisterRando_Init() {
    COND_VB_SHOULD(VB_GAMESELECT_START_GAME, EVENT_PRIORITY_NORMAL, true, {
        Actor* actor = va_arg(args, Actor*);
        s32 gameNumber = va_arg(args, s32);
        auto& save = gameFile_saveData[gameFile_GameIdToFileIdMap[gameNumber]];
        ShipSaveData* ship = &save.shipSaveData;
        if (save.magic == 0) {
            ship->fileType = FILE_TYPE_SAVE_VANILLA;
            ship->randoSaveData = {};
            if (CVarGetInteger(CVAR_RANDOMIZER_SETTING("Enable"), 0) && !RomhackConfig_IsActive()) {
                Generate(&ship->randoSaveData);
                ship->fileType = FILE_TYPE_SAVE_RANDO;
            }
        } else if (ship->fileType == FILE_TYPE_SAVE_RANDO && ship->randoSaveData.seed[0] == '\0') {
            Ship_RefuseGameStart(actor, gameNumber);
            *should = false;
        }
    });

    COND_HOOK(OnLoadFileSelect, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) { SetSaveData(nullptr); });

    COND_HOOK(OnGameLoad, EVENT_PRIORITY_NORMAL, true,
              [](IEvent* event) { SetSaveData(&gameFile_saveData[((OnGameLoad*)event)->fileNum].shipSaveData); });

    COND_HOOK(OnGameStart, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        SetSaveData(SaveManager_GetActiveShipData());
        if (IS_RANDO) {
            ItemQueue::RequeueMissedItems();
        }
    });

    COND_HOOK(OnGameErase, EVENT_PRIORITY_HIGH, true,
              [](IEvent* event) { SetSaveData(SaveManager_GetActiveShipData()); });

    COND_HOOK(OnReset, EVENT_PRIORITY_NORMAL, true,
              [](IEvent* event) { Lighthouse::RunOnGameThread([] { SetSaveData(nullptr); }); });
}

static RegisterShipInitFunc initFunc(RegisterRando_Init);

} // namespace Rando
