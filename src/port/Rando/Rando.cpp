#include "Rando.h"

#include <algorithm>
#include <exception>
#include <optional>
#include <random>
#include <string>
#include <utility>

#include <libultraship/bridge/consolevariablebridge.h>
#include <spdlog/fmt/fmt.h>
#include <spdlog/spdlog.h>
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/FrameHost.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Spoiler/Spoiler.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Save/SaveManager.h"
#include "port/ShipInit.hpp"
#include "port/ShipUtils.h"
#include "port/UI/Notification.h"
#include "port/UI/cvar_prefixes.h"

extern "C" {
extern SaveData gameFile_saveData[4];
extern s8 gameFile_GameIdToFileIdMap[4];
}

namespace Rando {
static RandoSaveData* sSaveData;

enum class Notice { None, Generated, Loaded, Room };
static std::string sPendingLog;
static Notice sPendingNotice = Notice::None;
static std::optional<RandoSaveData> sRoomGame;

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

bool IsShuffled(RandoCheckId randoCheckId) {
    return StaticData::IsShuffledBy(RANDO_SAVE_OPTIONS, randoCheckId);
}

static void CopyText(char* to, size_t size, std::string_view text) {
    size_t length = std::min(text.size(), size - 1);
    while (length > 0 && length < text.size() && ((uint8_t)text[length] & 0xC0) == 0x80) {
        length--;
    }
    text.copy(to, length);
}

void SetLabel(RandoSaveData* rando, RandoCheckId randoCheckId, std::string_view itemName, std::string_view playerName) {
    RandoSaveLabel& label = rando->randoSaveLabels[randoCheckId];
    label = {};
    CopyText(label.itemName, sizeof(label.itemName), itemName);
    CopyText(label.playerName, sizeof(label.playerName), playerName);
}

const RandoSaveLabel* GetLabel(RandoCheckId randoCheckId) {
    const RandoSaveLabel& label = sSaveData->randoSaveLabels[randoCheckId];
    const bool isPlaceholder = StaticData::Items[GetHeldItem(randoCheckId)].randoItemType == RITYPE_AP_ITEM;
    return isPlaceholder && label.itemName[0] != '\0' ? &label : nullptr;
}

std::string GetLabelText(RandoCheckId randoCheckId, RandoItemId randoItemId) {
    const RandoSaveLabel* label = GetLabel(randoCheckId);
    if (label == nullptr) {
        const int32_t notes = Logic::GetNotesPerItem(RANDO_SAVE_OPTIONS);
        const bool isBundle = StaticData::Items[randoItemId].randoItemType == RITYPE_MUSIC_NOTE && notes > 1;
        return isBundle ? fmt::format("{} Notes", notes) : "";
    }
    return label->playerName[0] != '\0' ? fmt::format("{} for {}", label->itemName, label->playerName)
                                        : label->itemName;
}

uint32_t GetPlacementHash(const RandoSaveData& rando) {
    uint32_t hash = Hash(rando.seed);
    // Files with one placement can still differ in these two options.
    for (const RandoOptionId option : { RO_GAME_MODE, RO_STARTING_CONSUMABLES }) {
        hash = (hash ^ (uint32_t)rando.randoSaveOptions[option]) * 16777619u;
    }
    for (const int16_t cost : rando.noteDoors) {
        hash = (hash ^ (uint32_t)cost) * 16777619u;
    }
    for (int32_t door = 0; door < RANDO_WORLDS; door++) {
        hash = (hash ^ (uint32_t)rando.worldEntrances[door]) * 16777619u;
        hash = (hash ^ (uint32_t)rando.worldPuzzles[door]) * 16777619u;
    }
    for (const int8_t standing : rando.switches) {
        hash = (hash ^ (uint32_t)standing) * 16777619u;
    }
    for (const RandoSaveCheck& check : rando.randoSaveChecks) {
        hash = (hash ^ (uint32_t)check.randoItemId) * 16777619u;
    }
    return hash;
}

uint32_t GetPlacementHash() {
    return GetPlacementHash(*SaveData());
}

// The Anchor room's game, or nullptr for none. A new rando file copies it instead of the menu's seed and settings.
void SetRoomGame(const RandoSaveData* game) {
    sRoomGame = game != nullptr ? std::optional(*game) : std::nullopt;
}

uint32_t GetRoomGameHash() {
    return sRoomGame ? GetPlacementHash(*sRoomGame) : 0;
}

static std::string GetSeed() {
    std::string seed = NormalizeSeed(CVarGetString(CVAR_RANDOMIZER_SETTING("InputSeed"), ""));
    if (seed.empty()) {
        static const char kAlphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
        std::random_device random;
        for (int32_t i = 0; i < 8; i++) {
            seed += kAlphabet[random() & 0x1F];
        }
    }
    return seed;
}

static void EmitFailure(const char* prefix, const char* message) {
    Notification::Emit({
        .prefix = prefix,
        .prefixColor = ImVec4(1.0f, 0.2f, 0.2f, 1.0f),
        .message = message,
    });
}

static bool Generate(RandoSaveData* rando) {
    const bool usesLog = !sRoomGame && CVarGetInteger(CVAR_RANDOMIZER_SETTING("UseExistingLog"), 0);
    try {
        if (sRoomGame) {
            *rando = *sRoomGame;
            sPendingLog = Spoiler::GetLog(*rando);
            sPendingNotice = Notice::Room;
        } else if (usesLog) {
            Spoiler::LoadFile(CVarGetString(CVAR_RANDOMIZER_SETTING("SpoilerFile"), ""), rando);
            sPendingNotice = Notice::Loaded;
        } else {
            GetSeed().copy(rando->seed, sizeof(rando->seed) - 1);
            for (const StaticData::RandoStaticOption& option : StaticData::Options) {
                rando->randoSaveOptions[option.randoOptionId] = CVarGetInteger(option.cvar, option.defaultValue);
            }
            Logic::Generate(rando);
            sPendingLog = Spoiler::GetLog(*rando);
            sPendingNotice = Notice::Generated;
        }
        return true;
    } catch (const std::exception& e) {
        EmitFailure(usesLog ? "Spoiler Log:" : "Seed Failure:", e.what());
        return false;
    }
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
        sPendingLog.clear();
        sPendingNotice = Notice::None;
        if (save.magic == 0) {
            ship->fileType = FILE_TYPE_SAVE_VANILLA;
            ship->randoSaveData = {};
            if (CVarGetInteger(CVAR_RANDOMIZER_SETTING("Enable"), 0) && !RomhackConfig_IsActive()) {
                if (Generate(&ship->randoSaveData)) {
                    ship->fileType = FILE_TYPE_SAVE_RANDO;
                } else {
                    Ship_RefuseGameStart(actor, gameNumber);
                    *should = false;
                }
            }
        } else if (ship->fileType == FILE_TYPE_SAVE_RANDO && ship->randoSaveData.seed[0] == '\0') {
            EmitFailure("Randomizer:", "This file is from another version of the randomizer and can't be played.");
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
            const std::string log = std::exchange(sPendingLog, {});
            if (!log.empty() && !Spoiler::WriteFile(sSaveData->seed, log)) {
                EmitFailure("Spoiler Log:", "It couldn't be written.");
            }
            ItemQueue::RequeueMissedItems();
            const Notice notice = std::exchange(sPendingNotice, Notice::None);
            if (notice == Notice::Generated) {
                Notification::Emit({ .message = "Seed Generation completed!" });
            } else if (notice == Notice::Loaded) {
                Notification::Emit({ .message = "Loaded from Spoiler Log.", .messageColor = ImVec4(0, 0.85f, 0, 1) });
            } else if (notice == Notice::Room) {
                Notification::Emit({ .message = "Made from the room's seed.", .messageColor = ImVec4(0, 0.85f, 0, 1) });
            }
        }
    });

    COND_HOOK(OnGameErase, EVENT_PRIORITY_HIGH, true,
              [](IEvent* event) { SetSaveData(SaveManager_GetActiveShipData()); });

    COND_HOOK(OnGruntyJinjonatorComplete, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        if (IS_RANDO && RANDO_SAVE_OPTIONS[RO_GAME_MODE] == RO_GAME_MODE_STANDARD) {
            CALL_EVENT(OnRandoGoalReached);
        }
    });

    COND_HOOK(OnReset, EVENT_PRIORITY_NORMAL, true,
              [](IEvent* event) { Lighthouse::RunOnGameThread([] { SetSaveData(nullptr); }); });
}

static RegisterShipInitFunc initFunc(RegisterRando_Init);

#ifdef _DEBUG
static RegisterShipInitFunc validateFunc(
    []() {
        for (const std::string& problem : Logic::Validate()) {
            SPDLOG_ERROR("[Rando] {}", problem);
        }
    },
    { "BOOT" });
#endif

} // namespace Rando
