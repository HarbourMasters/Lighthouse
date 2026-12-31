#include "port/Romhack/RomhackConfig.h"
#include "RomhackTable.h"
#include "factories/bk64/ConfigFactory.h"
#include "port/Localization/Language.h"

#include <unordered_map>
#include <unordered_set>
#include <string>
#include <cstring>
#include <cstdlib>
#include <spdlog/spdlog.h>
#include <libultraship/libultraship.h>

#include "functions.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/ShipInit.hpp"
extern "C" {
#include "core2/gc/pauseMenu.h"
#include "core2/gc/sky.h"
#include "core2/map/mapModel.h"
#include "lair/jigsawpicture.h"

extern struct1Bs D_8036C560[11];
}

/*
    RomhackConfig loads and parses the aGameConfig blob from romhack
    o2r archives and exposes the relevant overrides to the decompilation
    (through its listeners and the RomhackConfig_* accessors declared
    in RomhackConfig.h).
    It is what makes romhacks function properly beyond simple asset swaps.
*/

static bool sGameConfigLoaded = false;
static bool sIsRomhack = false;

static std::unordered_map<int, int> sSceneRemaps;
static std::unordered_map<int, std::pair<int, int>> sMusicAssign;
struct SkyboxLayerData {
    int models[3];
    float scales[3];
    float rotations[3];
};
static std::unordered_map<int, SkyboxLayerData> sSkyboxAssign;
struct SceneDefData {
    int opa;
    int xlu;
    short min[3];
    short max[3];
    float scale;
};
static std::unordered_map<int, SceneDefData> sSceneDefs;

static int sNewGameMap = -1;
static int sStartLevel1 = -1;
static int sStartLevel2 = -1;
static int sKnowAllMoves = -1;
static int sMumboCostTermite = -1;
static int sMumboCostCroc = -1;
static int sMumboCostWalrus = -1;
static int sMumboCostPumpkin = -1;
static int sMumboCostBee = -1;
static int sEggsNormalMax = -1;
static int sEggsCheatomax = -1;
static int sRedFeathersNormalMax = -1;
static int sRedFeathersCheatomax = -1;
static int sGoldFeathersNormalMax = -1;
static int sGoldFeathersCheatomax = -1;
static int sNotesMax = -1;
static int sJiggiesPerWorld = -1;
static int sHoneycombsPerWorld = -1;
static int sExtraHcStart = -1;
static int sWarpExitBanjosHouse = -1;
static int sWarpEnterLair = -1;
static int sSpecialLevel = -1;
static int sHideJiggiesLevel = -1;
static int sHideCollectiblesLevel = -1;
static int sNoteDoors[12] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static int sJiggyCosts[11] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static int sJiggySizes[11] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static int sJiggyFlags[11] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static char* sLevelNames[13] = {};
static std::unordered_map<int, int> sWarpDests;
static std::unordered_map<int, std::pair<int, int>> sReturnToLair;
static std::string sRomName;

// Custom code anchor populated by the CUSTOM_CODE section. Empty when the
// loaded romhack has no detectable injected MIPS code.
static std::string sCustomCodeHashHex;
static uint32_t sCustomCodeRamBase = 0;
static int sCustomCodeKind = -1;
static std::shared_ptr<Ship::File> sCustomCode;

// ROM SHA1 — populated by the ROM_HASH section. Always emitted by Torch for
// any romhack; serves as the fallback identifier when no custom-code blob is
// present.
static std::string sRomHashHex;
static std::string sRaHash;

// Indexed by BK64::CodeConstantKey.
static int* const sConstants[] = {
    &sNewGameMap,       &sStartLevel1,          &sStartLevel2,           &sKnowAllMoves,
    &sMumboCostTermite, &sMumboCostCroc,        &sMumboCostWalrus,       &sMumboCostPumpkin,
    &sMumboCostBee,     &sEggsNormalMax,        &sRedFeathersNormalMax,  &sGoldFeathersNormalMax,
    &sEggsCheatomax,    &sRedFeathersCheatomax, &sGoldFeathersCheatomax, &sNotesMax,
    &sJiggiesPerWorld,  &sHoneycombsPerWorld,   &sExtraHcStart,          &sWarpExitBanjosHouse,
    &sWarpEnterLair,    &sSpecialLevel,         &sHideJiggiesLevel,      &sHideCollectiblesLevel,
};
static_assert(std::size(sConstants) == static_cast<size_t>(BK64::CodeConstantKey::COUNT));

static std::string HexString(const uint8_t* bytes, size_t count) {
    std::string out;
    for (size_t i = 0; i < count; i++) {
        char hex[3];
        std::snprintf(hex, sizeof(hex), "%02x", bytes[i]);
        out += hex;
    }
    return out;
}

static const Lighthouse::RomhackTableEntry* FindEntry(const std::string& customCodeHash, const std::string& romHash) {
    // Custom-code blob hash takes precedence — for hacks that ship MIPS code,
    // the blob hash is the most reliable signal of "what code is running" and
    // multiple ROM versions may share one blob.
    if (const auto* entry = Lighthouse::LookupRomhackEntry(customCodeHash.c_str())) {
        return entry;
    }
    // Fall back to the ROM SHA1 for data-only hacks (e.g. Banjo-Dreamie) and
    // for custom-code hacks whose blob hash isn't yet in RomhackTable.h.
    return Lighthouse::LookupRomhackEntry(romHash.c_str());
}

static void LoadGameConfig() {
    if (sGameConfigLoaded) {
        return;
    }
    sGameConfigLoaded = true;

    auto rm = Ship::Context::GetRawInstance()->GetResourceManager();
    auto archive = rm->GetArchiveManager();

    auto res = archive->LoadFile("assets/aGameConfig");
    if (!res || !res->IsLoaded || !res->Buffer) {
        return;
    }

    BK64::GameConfigData config;
    std::string error;
    if (!BK64::ReadGameConfig(*res->Buffer, config, error)) {
        SPDLOG_WARN("[GameConfig] {}", error);
        return;
    }
    sRomName = config.romName;
    if (auto raHash = archive->LoadFile("raHash"); raHash != nullptr && raHash->IsLoaded) {
        sRaHash.assign(raHash->Buffer->begin(), raHash->Buffer->end());
    }
    sIsRomhack = true;

    for (const auto& constant : config.constants) {
        if (constant.key < std::size(sConstants)) {
            *sConstants[constant.key] = constant.value;
        }
    }
    // START_LEVEL_1 is the house door warp's map half, and wins where the two disagree
    if (sStartLevel1 >= 0) {
        const int dest =
            sWarpExitBanjosHouse >= 0 ? sWarpExitBanjosHouse : (MAP_1_SM_SPIRAL_MOUNTAIN << 8) + WARP_SM_12_FROM_HOUSE;
        sWarpExitBanjosHouse = (sStartLevel1 << 8) | (dest & 0xFF);
    }
    for (const auto& entry : config.worldByMap) {
        sSceneRemaps[entry.map] = entry.level;
    }
    for (const auto& entry : config.returnToLair) {
        if (entry.world < 11) {
            sReturnToLair[entry.world] = { (int16_t)entry.map, (int16_t)entry.exit };
        }
    }
    for (const auto& entry : config.music) {
        sMusicAssign[entry.map] = { entry.track, entry.alternate };
    }
    for (const auto& entry : config.skybox) {
        SkyboxLayerData& sky = sSkyboxAssign[entry.map];
        for (int layer = 0; layer < 3; layer++) {
            sky.models[layer] = entry.layers[layer].model;
            sky.scales[layer] = entry.layers[layer].scale;
            sky.rotations[layer] = entry.layers[layer].spin;
        }
    }
    for (const auto& entry : config.levelModels) {
        SceneDefData& sd = sSceneDefs[entry.map];
        sd.opa = entry.opaque;
        sd.xlu = entry.translucent;
        for (int b = 0; b < 3; b++) {
            sd.min[b] = entry.cubeMin[b];
            sd.max[b] = entry.cubeMax[b];
        }
        sd.scale = entry.scale;
    }
    for (const auto& entry : config.noteDoors) {
        if (entry.door < 12) {
            sNoteDoors[entry.door] = entry.notes;
        }
    }
    for (const auto& entry : config.puzzles) {
        if (entry.picture < 11) {
            sJiggyCosts[entry.picture] = entry.cost;
            sJiggySizes[entry.picture] = entry.size;
            sJiggyFlags[entry.picture] = entry.flag;
        }
    }
    for (const auto& entry : config.titles) {
        if (entry.index < 13) {
            free(sLevelNames[entry.index]);
            sLevelNames[entry.index] = static_cast<char*>(malloc(entry.text.size() + 1));
            memcpy(sLevelNames[entry.index], entry.text.c_str(), entry.text.size() + 1);
        }
    }

    // Validate warp destinations
    std::unordered_set<uint32_t> setupIds;
    if (auto files = archive->ListFiles("assets/setup/*")) {
        for (const auto& path : *files) {
            uint32_t id = 0;
            if (Lighthouse::AssetHexFromPath(path, id)) {
                setupIds.insert(id);
            }
        }
    }
    for (const auto& entry : config.warps) {
        if (!setupIds.contains((entry.dest >> 8) + 0x71C)) { // file_openMap's setup id
            SPDLOG_DEBUG("[GameConfig] WARP_DESTINATIONS entry {} targets map 0x{:02X}, "
                         "which has no setup — dropping override",
                         entry.warp, entry.dest >> 8);
            continue;
        }
        sWarpDests[entry.warp] = entry.dest;
    }

    if (config.hasCustomCode) {
        sCustomCodeRamBase = config.customCodeRamBase;
        sCustomCodeHashHex = HexString(config.customCodeSha1, sizeof(config.customCodeSha1));
        sCustomCode = archive->LoadFile("assets/aCustomCode");
    }
    sCustomCodeKind = static_cast<int>(config.customCodeKind);
    if (config.hasRomHash) {
        sRomHashHex = HexString(config.romHash, sizeof(config.romHash));
    }

    if (sCustomCodeHashHex.empty()) {
        // Data-only romhack — BB patches only, no injected MIPS to identify.
        // Fall back to the o2r-derived name for visibility.
        SPDLOG_INFO("[GameConfig] Loaded romhack: {}", sRomName.empty() ? "<unnamed>" : sRomName);
    } else if (const auto* entry = Lighthouse::LookupRomhackEntry(sCustomCodeHashHex.c_str())) {
        SPDLOG_INFO("[GameConfig] Loaded romhack: {}", entry->identifier);
        // No warning when the custom code is just the BB globalized-overlay
        // framework or is already ported. Only injected, not-yet-ported code merits one.
        // isPorted=false means analysis confirmed real un-ported custom code,
        // regardless of how the blob is shipped (Nostalgia 64's lives inside a
        // globalization-kind blob).
        if (!entry->isPorted) {
            SPDLOG_WARN("[GameConfig] {} ships injected custom code that is not ported yet; "
                        "scripted behavior driven by it will be absent.",
                        entry->identifier);
        }
    } else if (sCustomCodeKind == 1 /* BB_GLOBALIZATION */) {
        const char* romId = sRomHashHex.empty() ? nullptr : Lighthouse::LookupRomhackIdentifier(sRomHashHex.c_str());
        SPDLOG_INFO("[GameConfig] Loaded romhack: {}",
                    romId ? romId : (sRomName.empty() ? "<unnamed>" : sRomName.c_str()));
    } else {
        // Custom code present but the SHA1 is not in RomhackTable.h.
        SPDLOG_WARN("[GameConfig] Custom-code SHA1 {} is not identified! This romhack's scripted "
                    "behavior will be absent until a port is added (ramBase=0x{:08X}).",
                    sCustomCodeHashHex, sCustomCodeRamBase);
        SPDLOG_INFO("[GameConfig] Loaded romhack: unidentified custom-code");
    }
}

// All accessors callable from C. Fast path: after first load, vanilla ROMs hit one branch.

#define ROMHACK_GUARD_INT \
    if (!sIsRomhack) {    \
        LoadGameConfig(); \
        if (!sIsRomhack)  \
            return -1;    \
    }
#define ROMHACK_GUARD_NULL \
    if (!sIsRomhack) {     \
        LoadGameConfig();  \
        if (!sIsRomhack)   \
            return NULL;   \
    }

extern "C" bool RomhackConfig_IsActive(void) {
    LoadGameConfig();
    return sIsRomhack;
}

extern "C" const char* RomhackConfig_GetName(void) {
    LoadGameConfig();
    return sRomName.empty() ? "" : sRomName.c_str();
}

extern "C" const char* RomhackConfig_GetRaHash(void) {
    LoadGameConfig();
    return sRaHash.c_str();
}

extern "C" const char* RomhackConfig_GetIdentifier(void) {
    LoadGameConfig();
    const auto* entry = FindEntry(sCustomCodeHashHex, sRomHashHex);
    return entry != nullptr ? entry->identifier : nullptr;
}

std::string RomhackConfig_GetHackName(const std::string& raHash, const std::vector<char>& gameConfig) {
    if (const auto* entry = Lighthouse::LookupRomhackEntryBySetHash(raHash.c_str())) {
        return entry->name;
    }
    BK64::GameConfigData config;
    std::string error;
    if (!BK64::ReadGameConfig(gameConfig, config, error)) {
        return "";
    }
    const auto* entry =
        FindEntry(config.hasCustomCode ? HexString(config.customCodeSha1, sizeof(config.customCodeSha1)) : "",
                  config.hasRomHash ? HexString(config.romHash, sizeof(config.romHash)) : "");
    return entry != nullptr ? entry->name : "";
}

extern "C" bool RomhackConfig_BootsLikeVanilla(void) {
    const char* identifier = RomhackConfig_GetIdentifier();
    return identifier != nullptr &&
           (std::strcmp(identifier, "JiggiesOfTime") == 0 || std::strcmp(identifier, "TootysAdventure") == 0);
}

// Tooty's Adventure patches the vanilla game, whose overlays aren't globalized.
extern "C" bool RomhackConfig_IsGlobalized(void) {
    const char* identifier = RomhackConfig_GetIdentifier();
    return identifier == nullptr || std::strcmp(identifier, "TootysAdventure") != 0;
}

// `size` bytes of the hack's code at RAM `address`, or nullptr if it doesn't hold them.
extern "C" const unsigned char* RomhackConfig_GetCustomCode(unsigned int address, unsigned int size) {
    LoadGameConfig();
    if (sCustomCode == nullptr || !sCustomCode->IsLoaded || !sCustomCode->Buffer || address < sCustomCodeRamBase ||
        address - sCustomCodeRamBase + size > sCustomCode->Buffer->size()) {
        return nullptr;
    }
    return reinterpret_cast<const unsigned char*>(sCustomCode->Buffer->data()) + (address - sCustomCodeRamBase);
}

extern "C" int RomhackConfig_GetNewGameMap(void) {
    ROMHACK_GUARD_INT;
    return sNewGameMap;
}
extern "C" int RomhackConfig_GetMaxEggs(void) {
    ROMHACK_GUARD_INT;
    return sEggsNormalMax;
}
extern "C" int RomhackConfig_GetMaxRedFeathers(void) {
    ROMHACK_GUARD_INT;
    return sRedFeathersNormalMax;
}
extern "C" int RomhackConfig_GetMaxGoldFeathers(void) {
    ROMHACK_GUARD_INT;
    return sGoldFeathersNormalMax;
}
extern "C" void RomhackConfig_OverrideJiggiesPerWorld(int value) {
    sJiggiesPerWorld = value;
}
extern "C" void RomhackConfig_OverrideHoneycombsPerWorld(int value) {
    sHoneycombsPerWorld = value;
}
extern "C" int RomhackConfig_GetKnowAllMoves(void) {
    ROMHACK_GUARD_INT;
    return sKnowAllMoves;
}
extern "C" int RomhackConfig_GetHideJiggiesLevel(void) {
    ROMHACK_GUARD_INT;
    return sHideJiggiesLevel;
}
extern "C" int RomhackConfig_GetHideCollectiblesLevel(void) {
    ROMHACK_GUARD_INT;
    return sHideCollectiblesLevel;
}

extern "C" int RomhackConfig_GetMumboCost(int transform_id) {
    ROMHACK_GUARD_INT;
    switch (transform_id) {
        case 2:
            return sMumboCostTermite;
        case 5:
            return sMumboCostCroc;
        case 4:
            return sMumboCostWalrus;
        case 3:
            return sMumboCostPumpkin;
        case 6:
            return sMumboCostBee;
        default:
            return -1;
    }
}

extern "C" int RomhackConfig_GetNoteDoor(int door_index) {
    ROMHACK_GUARD_INT;
    if (door_index >= 0 && door_index < 12) {
        return sNoteDoors[door_index];
    }
    return -1;
}

extern "C" int RomhackConfig_GetJiggyPuzzleSize(int puzzle_index) {
    ROMHACK_GUARD_INT;
    if (puzzle_index >= 0 && puzzle_index < 11) {
        return sJiggySizes[puzzle_index];
    }
    return -1;
}

extern "C" int RomhackConfig_GetJiggyPuzzleFlag(int puzzle_index) {
    ROMHACK_GUARD_INT;
    if (puzzle_index >= 0 && puzzle_index < 11) {
        return sJiggyFlags[puzzle_index];
    }
    return -1;
}

extern "C" const char* RomhackConfig_GetLevelName(int level_index) {
    ROMHACK_GUARD_NULL;
    if (level_index >= 0 && level_index < 13) {
        return sLevelNames[level_index];
    }
    return NULL;
}

extern "C" int RomhackConfig_GetWarpDest(int warp_index) {
    ROMHACK_GUARD_INT;
    auto it = sWarpDests.find(warp_index);
    return (it != sWarpDests.end()) ? it->second : -1;
}

extern "C" int RomhackConfig_GetNamedWarpDest(int warp_id) {
    ROMHACK_GUARD_INT;
    s32 dest = -1;
    if (warp_id == WARP_ID_SM_EXIT_BANJOS_HOUSE) {
        dest = sWarpExitBanjosHouse;
    } else if (warp_id == WARP_ID_LAIR_ENTER_LAIR_FROM_SM_LEVEL) {
        dest = sWarpEnterLair;
    }
    return dest;
}

extern "C" void RomhackConfig_ClearWarpDest(int warp_index) {
    LoadGameConfig();
    sWarpDests.erase(warp_index);
}

extern "C" void RomhackConfig_ClearNamedWarps(void) {
    LoadGameConfig();
    sWarpExitBanjosHouse = -1;
    sWarpEnterLair = -1;
}

static MapSkyInfo sSkyOverride;
static MapModelDescription sSceneDefOverride;

static void RegisterRomhackConfig_Init() {
    const bool romhack = RomhackConfig_IsActive();
    if (romhack) {
        for (int i = 0; i < 11; i++) {
            if (sJiggyCosts[i] >= 0) {
                PICTURE_INFO[i].cost = (u8)sJiggyCosts[i];
            }
            if (sJiggySizes[i] >= 0) {
                PICTURE_INFO[i].size_bits = (u8)sJiggySizes[i];
            }
            if (sJiggyFlags[i] >= 0) {
                PICTURE_INFO[i].progress_flag = (u16)sJiggyFlags[i];
            }
        }
        for (const auto& [world, dest] : sReturnToLair) {
            D_8036C560[world].map = (s16)dest.first;
            D_8036C560[world].exit = (s16)dest.second;
        }
    }
    COND_HOOK(OnGetMapSkyInfo, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnGetMapSkyInfo*)event;
        auto it = sSkyboxAssign.find(ev->map);
        if (it == sSkyboxAssign.end()) {
            return;
        }
        sSkyOverride.map = (s16)ev->map;
        for (int i = 0; i < 3; i++) {
            sSkyOverride.sky_list[i].model_id = (s16)it->second.models[i];
            sSkyOverride.sky_list[i].scale = it->second.scales[i];
            sSkyOverride.sky_list[i].rotation_speed = it->second.rotations[i];
        }
        ev->result = &sSkyOverride;
        event->Cancelled = true;
    });
    COND_HOOK(OnGetMapModelDescription, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnGetMapModelDescription*)event;
        auto it = sSceneDefs.find(ev->map);
        if (it == sSceneDefs.end()) {
            return;
        }
        sSceneDefOverride.map_id = (s16)ev->map;
        sSceneDefOverride.opa_model_id = (s16)it->second.opa;
        sSceneDefOverride.xlu_model_id = (s16)it->second.xlu;
        for (int i = 0; i < 3; i++) {
            sSceneDefOverride.cube_min_offset[i] = it->second.min[i];
            sSceneDefOverride.cube_max_offset[i] = it->second.max[i];
        }
        sSceneDefOverride.scale = it->second.scale;
        ev->result = &sSceneDefOverride;
        event->Cancelled = true;
    });
    COND_HOOK(OnGetMapMusicTrack, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnGetMapMusicTrack*)event;
        auto it = sMusicAssign.find(ev->map);
        if (it == sMusicAssign.end()) {
            return;
        }
        ev->result = ev->secondary ? it->second.second : it->second.first;
        event->Cancelled = true;
    });
    COND_HOOK(OnGetMapLevel, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnGetMapLevel*)event;
        auto it = sSceneRemaps.find(ev->map);
        if (it == sSceneRemaps.end() || it->second < 0) {
            return;
        }
        ev->result = it->second;
        event->Cancelled = true;
    });
    COND_HOOK(OnGetCommonAnim, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnGetCommonAnim*)event;
        if (ev->asset < ROMHACK_ASSETS_BEGIN || ev->asset >= ROMHACK_ASSETS_END) {
            return;
        }
        ev->result = assetcache_get((enum asset_e)ev->asset);
        event->Cancelled = true;
    });
    COND_HOOK(OnWarpDispatch, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnWarpDispatch*)event;
        auto it = sWarpDests.find(ev->warpIndex);
        if (it == sWarpDests.end() || it->second < 0) {
            return;
        }
        func_8031CC8C((NodeProp*)ev->nodeProp, it->second);
        event->Cancelled = true;
    });
    COND_HOOK(OnNamedWarp, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnNamedWarp*)event;
        const s32 dest = RomhackConfig_GetNamedWarpDest(ev->warpId);
        if (dest >= 0) {
            func_8031CC8C((NodeProp*)ev->nodeProp, dest);
            event->Cancelled = true;
        }
    });
    COND_HOOK(OnTransformationCost, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnTransformationCost*)event;
        const s32 cost = RomhackConfig_GetMumboCost(ev->transformation);
        if (cost >= 0) {
            ev->result = cost;
            event->Cancelled = true;
        }
    });
    COND_HOOK(OnItemMax, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnItemMax*)event;
        s32 max = -1;
        switch (ev->item) {
            case ITEM_D_EGGS:
                max = fileProgressFlag_get(FILEPROG_BE_CHEATO_BLUEEGGS) ? sEggsCheatomax : sEggsNormalMax;
                break;
            case ITEM_F_RED_FEATHER:
                max = fileProgressFlag_get(FILEPROG_BF_CHEATO_REDFEATHERS) ? sRedFeathersCheatomax
                                                                           : sRedFeathersNormalMax;
                break;
            case ITEM_10_GOLD_FEATHER:
                max = fileProgressFlag_get(FILEPROG_C0_CHEATO_GOLDFEATHERS) ? sGoldFeathersCheatomax
                                                                            : sGoldFeathersNormalMax;
                break;
        }
        if (max >= 0) {
            *ev->max = max;
        }
    });
    COND_HOOK(OnLevelItemMax, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnLevelItemMax*)event;
        switch (ev->item) {
            case ITEM_C_NOTE:
                if (sNotesMax >= 0) {
                    *ev->max = sNotesMax;
                }
                break;
            case ITEM_E_JIGGY:
                if (sJiggiesPerWorld >= 0) {
                    *ev->max = sJiggiesPerWorld;
                }
                break;
            case ITEM_13_EMPTY_HONEYCOMB:
                if (sSpecialLevel >= 0 || sHoneycombsPerWorld >= 0 || sExtraHcStart >= 0) {
                    const s32 special = sSpecialLevel >= 0 ? sSpecialLevel : LEVEL_B_SPIRAL_MOUNTAIN;
                    *ev->max = ev->level == special ? (sExtraHcStart >= 0 ? sExtraHcStart : 6)
                                                    : (sHoneycombsPerWorld >= 0 ? sHoneycombsPerWorld : 2);
                }
                break;
        }
    });
}

static RegisterShipInitFunc romhackConfigInitFunc(RegisterRomhackConfig_Init, { "BOOT" });
