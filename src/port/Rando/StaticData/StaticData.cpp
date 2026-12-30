#include "StaticData.h"

#include <cstdlib>
#include <unordered_map>

#include "SpotTable.h"

namespace Rando {
namespace StaticData {
// clang-format off
const RandoStaticCheck Checks[RC_MAX] = {
    { RC_UNKNOWN, "", "", RCTYPE_UNKNOWN, 0, (level_e)0, RI_UNKNOWN, RO_MAX },
#define RC(id, name, type, flag, level, item, option) { id, #id, name, type, flag, level, item, option },
    RANDO_CHECK_TABLE(RC)
#undef RC
};

const RandoStaticItem Items[RI_MAX] = {
    { RI_UNKNOWN, "", "", "", RITYPE_UNKNOWN, (level_e)0, 0 },
#define RI(id, article, name, type, level, param) { id, #id, article, name, type, (level_e)level, param },
    RANDO_ITEM_TABLE(RI)
#undef RI
};

const RandoStaticWorld Worlds[RANDO_WORLDS] = {
    { "Mumbo's Mountain", LEVEL_1_MUMBOS_MOUNTAIN, RR_GRUNTILDAS_LAIR_LOBBY, RR_MUMBOS_MOUNTAIN_ENTRANCE,
      MAP_69_GL_MM_LOBBY, WARP_GL_MM_LOBBY_2_MM_ENTRANCE, MAP_2_MM_MUMBOS_MOUNTAIN, WARP_MM_5_WORLD_ENTRACE,
      ACTOR_20E_MM_ENTRANCE_DOOR },
    { "Treasure Trove Cove", LEVEL_2_TREASURE_TROVE_COVE, RR_GRUNTILDAS_LAIR_NEAR_ENTRANCE_TREASURE_TROVE_COVE, RR_TREASURE_TROVE_COVE_ENTRANCE,
      MAP_6D_GL_TTC_LOBBY, WARP_GL_TTC_LOBBY_4_TTC_ENTRANCE, MAP_7_TTC_TREASURE_TROVE_COVE, WARP_TTC_4_WORLD_ENTRANCE,
      ACTOR_211_TTC_ENTRANCE_CHEST_LID },
    { "Clanker's Cavern", LEVEL_3_CLANKERS_CAVERN, RR_GRUNTILDAS_LAIR_NEAR_ENTRANCE_CLANKERS_CAVERN, RR_CLANKERS_CAVERN_ENTRANCE,
      MAP_70_GL_CC_LOBBY, WARP_GL_CC_LOBBY_2_CC_ENTRANCE, MAP_B_CC_CLANKERS_CAVERN, WARP_CC_5_WORLD_ENTRANCE,
      ACTOR_212_CC_ENTRANCE_BARS },
    { "Bubblegloop Swamp", LEVEL_4_BUBBLEGLOOP_SWAMP, RR_GRUNTILDAS_LAIR_NEAR_ENTRANCE_BUBBLEGLOOP_SWAMP, RR_BUBBLEGLOOP_SWAMP,
      MAP_72_GL_BGS_LOBBY, WARP_GL_BGS_LOBBY_2_BGS_ENTRANCE, MAP_D_BGS_BUBBLEGLOOP_SWAMP, WARP_BGS_2_WORLD_ENTRANCE,
      ACTOR_210_BGS_ENTRANCE_DOOR },
    { "Freezeezy Peak", LEVEL_5_FREEZEEZY_PEAK, RR_GRUNTILDAS_LAIR_NEAR_ENTRANCE_FREEZEEZY_PEAK, RR_FREEZEEZY_PEAK_ENTRANCE,
      MAP_6F_GL_FP_LOBBY, WARP_GL_FP_LOBBY_6_FP_ENTRANCE, MAP_27_FP_FREEZEEZY_PEAK, WARP_FP_1_WORLD_ENTRANCE,
      ACTOR_235_FP_ENTRANCE_DOOR_LEFT },
    { "Gobi's Valley", LEVEL_7_GOBIS_VALLEY, RR_GRUNTILDAS_LAIR_NEAR_ENTRANCE_GOBIS_VALLEY, RR_GOBIS_VALLEY_ENTRANCE,
      MAP_6E_GL_GV_LOBBY, WARP_GL_GV_LOBBY_3_GV_ENTRANCE, MAP_12_GV_GOBIS_VALLEY, WARP_GV_8_WORLD_ENTRANCE,
      ACTOR_226_GV_ENTRANCE },
    { "Mad Monster Mansion", LEVEL_A_MAD_MONSTER_MANSION, RR_GRUNTILDAS_LAIR_NEAR_ENTRANCE_MAD_MONSTER_MANSION, RR_MAD_MONSTER_MANSION_ENTRANCE,
      MAP_75_GL_MMM_LOBBY, WARP_GL_MMM_LOBBY_2_MMM_ENTRANCE, MAP_1B_MMM_MAD_MONSTER_MANSION, WARP_MMM_14_WORLD_ENTRANCE,
      ACTOR_228_MMM_ENTRANCE_DOOR },
    { "Rusty Bucket Bay", LEVEL_9_RUSTY_BUCKET_BAY, RR_GRUNTILDAS_LAIR_NEAR_ENTRANCE_RUSTY_BUCKET_BAY, RR_RUSTY_BUCKET_BAY_ENTRANCE,
      MAP_77_GL_RBB_LOBBY, WARP_GL_RBB_LOBBY_2_RBB_ENTRANCE, MAP_31_RBB_RUSTY_BUCKET_BAY, WARP_RBB_10_WORLD_ENTRANCE,
      ACTOR_20F_RBB_ENTRANCE_DOOR },
    { "Click Clock Wood", LEVEL_8_CLICK_CLOCK_WOOD, RR_GRUNTILDAS_LAIR_NEAR_ENTRANCE_CLICK_CLOCK_WOOD, RR_CLICK_CLOCK_WOOD_ENTRANCE,
      MAP_79_GL_CCW_LOBBY, WARP_GL_CCW_LOBBY_6_CCW_ENTRANCE, MAP_40_CCW_HUB, WARP_CCW_7_WORLD_ENTRANCE,
      ACTOR_234_CCW_ENTRANCE_DOOR },
};

const RandoStaticSwitch Switches[RANDO_SWITCHES] = {
    { RA_WITCH_SWITCH_MUMBOS_MOUNTAIN, ACTOR_204_MM_WITCH_SWITCH, FILEPROG_18_MM_WITCH_SWITCH_JIGGY_PRESSED, 0x4 },
    { RA_WITCH_SWITCH_TREASURE_TROVE_COVE, ACTOR_208_TTC_WITCH_SWITCH, FILEPROG_1A_TTC_WITCH_SWITCH_JIGGY_PRESSED, 0x14 },
    { RA_WITCH_SWITCH_CLANKERS_CAVERN, ACTOR_25B_CC_WITCH_SWITCH, FILEPROG_9A_CC_WITCH_SWITCH_PRESSED, 0x14 },
    { RA_WITCH_SWITCH_BUBBLEGLOOP_SWAMP, ACTOR_257_BGS_WITCH_SWITCH, FILEPROG_9F_BGS_WITCH_SWITCH_JIGGY_PRESSED, 0x14 },
    { RA_WITCH_SWITCH_FREEZEEZY_PEAK, ACTOR_239_FP_WITCH_SWITCH, FILEPROG_47_FP_WITCH_SWITCH_JIGGY_PRESSED, 0x15 },
    { RA_WITCH_SWITCH_GOBIS_VALLEY, ACTOR_256_GV_WITCH_SWITCH, FILEPROG_A0_GV_WITCH_SWITCH_JIGGY_PRESSED, 0x14 },
    { RA_WITCH_SWITCH_MAD_MONSTER_MANSION, ACTOR_206_MMM_WITCH_SWITCH, FILEPROG_19_MMM_WITCH_SWITCH_JIGGY_PRESSED, 0x14 },
    { RA_WITCH_SWITCH_RUSTY_BUCKET_BAY, ACTOR_20B_RBB_WITCH_SWITCH, FILEPROG_1C_RBB_WITCH_SWITCH_JIGGY_PRESSED, 0xE },
    { RA_WITCH_SWITCH_CLICK_CLOCK_WOOD, ACTOR_237_CCW_WITCH_SWITCH, FILEPROG_46_CCW_WITCH_SWITCH_JIGGY_PRESSED, 0x15 },
    { RA_TRIGGER_SWITCH_GL_CCW_PUZZLE_BOARD_PLATFORM, ACTOR_23C_CCW_PUZZLE_SWITCH, FILEPROG_54_CCW_PUZZLE_PODIUM_ACTIVE, 0x12 },
    { RA_TRIGGER_SWITCH_GL_WATER_LEVEL_1, ACTOR_221_LEVEL_1_WATER_SWITCH, FILEPROG_23_LAIR_WATER_LEVEL_1, 0xA },
    { RA_TRIGGER_SWITCH_GL_SHOCK_PAD, ACTOR_248_SHOCK_JUMP_PAD_SWITCH, FILEPROG_C7_LAIR_JUMP_PAD_ACTIVE, 0 },
    { RA_TRIGGER_SWITCH_GL_UNDERWATER_PIPES, ACTOR_217_RAISE_PIPE_TO_CC_ENTRANCE_SWITCH, FILEPROG_1F_CC_LOBBY_PIPE_1_RAISED, 0 },
    { RA_TRIGGER_SWITCH_GL_ABOVE_WATER_PIPE, ACTOR_219_RAISE_PIPE_TO_BRENTILDA_SWITCH, FILEPROG_21_CC_LOBBY_PIPE_3_RAISED, 0 },
    { RA_TRIGGER_SWITCH_GL_BGS_PUZZLE_BOARD_GRATE, ACTOR_214_RAISE_GRATE_TO_BGS_PUZZLE_SWITCH, FILEPROG_1E_LAIR_GRATE_TO_BGS_PUZZLE_OPEN, 0 },
};
// clang-format on

static const RandoStaticSpot kSpots[] = {
#define RS(check, map, x, y, z) { check, map, { x, y, z } },
    RANDO_SPOT_TABLE(RS)
#undef RS
};

struct RandoStaticDrop {
    RandoCheckId randoCheckId;
    map_e mapId;
    bundle_e bundleId;
    int32_t index;
    int16_t x, z;
};

static const RandoStaticDrop kDrops[] = {
#define RD(check, map, bundle, index, x, z) { check, map, bundle, index, x, z },
    RANDO_DROP_TABLE(RD)
#undef RD
};

static uint64_t MakeSpotKey(int32_t mapId, int32_t x, int32_t y, int32_t z) {
    return (uint64_t)(uint16_t)mapId << 48 | (uint64_t)(uint16_t)x << 32 | (uint64_t)(uint16_t)y << 16 | (uint16_t)z;
}

RandoCheckId GetCheckBySpot(int32_t mapId, int32_t x, int32_t y, int32_t z) {
    static const std::unordered_map<uint64_t, RandoCheckId> checks = [] {
        std::unordered_map<uint64_t, RandoCheckId> map;
        for (const RandoStaticSpot& spot : kSpots) {
            map[MakeSpotKey(spot.mapId, spot.position[0], spot.position[1], spot.position[2])] = spot.randoCheckId;
        }
        return map;
    }();
    auto it = checks.find(MakeSpotKey(mapId, x, y, z));
    return it != checks.end() ? it->second : RC_UNKNOWN;
}

const RandoStaticSpot* GetSpot(RandoCheckId randoCheckId) {
    for (const RandoStaticSpot& spot : kSpots) {
        if (spot.randoCheckId == randoCheckId) {
            return &spot;
        }
    }
    return nullptr;
}

RandoCheckId GetCheckByDrop(int32_t mapId, int32_t bundleId, int32_t index, int32_t x, int32_t z) {
    constexpr int32_t kNear = 2;
    for (const RandoStaticDrop& drop : kDrops) {
        if (drop.mapId == mapId && drop.bundleId == bundleId && drop.index == index &&
            (drop.bundleId != BUNDLE_18__HONEYCOMB ||
             (std::abs(drop.x - x) <= kNear && std::abs(drop.z - z) <= kNear))) {
            return drop.randoCheckId;
        }
    }
    return RC_UNKNOWN;
}

RandoCheckId GetCheckByFlag(RandoCheckType randoCheckType, int32_t flag) {
    static const std::unordered_map<int32_t, RandoCheckId> checks = [] {
        std::unordered_map<int32_t, RandoCheckId> map;
        for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
            if (Checks[id].flag != 0) {
                map[Checks[id].randoCheckType << 16 | Checks[id].flag] = Checks[id].randoCheckId;
            }
        }
        return map;
    }();
    auto it = checks.find(randoCheckType << 16 | flag);
    return it != checks.end() ? it->second : RC_UNKNOWN;
}

RandoCheckId GetCheckByKey(std::string_view key) {
    static const std::unordered_map<std::string_view, RandoCheckId> checks = [] {
        std::unordered_map<std::string_view, RandoCheckId> map;
        for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
            map[Checks[id].key] = Checks[id].randoCheckId;
        }
        return map;
    }();
    auto it = checks.find(key);
    return it != checks.end() ? it->second : RC_UNKNOWN;
}

RandoItemId GetItemByKey(std::string_view key) {
    static const std::unordered_map<std::string_view, RandoItemId> items = [] {
        std::unordered_map<std::string_view, RandoItemId> map;
        for (int32_t id = RI_UNKNOWN + 1; id < RI_MAX; id++) {
            map[Items[id].key] = Items[id].randoItemId;
        }
        return map;
    }();
    auto it = items.find(key);
    return it != items.end() ? it->second : RI_UNKNOWN;
}

std::string GetNameWithArticle(RandoItemId randoItemId) {
    const RandoStaticItem& item = Items[randoItemId];
    return *item.article ? std::string(item.article) + " " + item.name : item.name;
}

RandoOptionId GetOptionByName(std::string_view name) {
    for (const RandoStaticOption& option : Options) {
        if (name == option.name) {
            return option.randoOptionId;
        }
    }
    return RO_MAX;
}

int32_t GetWorldByName(std::string_view name) {
    int32_t world = 0;
    while (world < RANDO_WORLDS && name != Worlds[world].name) {
        world++;
    }
    return world;
}

int32_t GetWorldByDoor(int32_t actorId) {
    int32_t world = 0;
    while (world < RANDO_WORLDS && Worlds[world].doorActor != actorId) {
        world++;
    }
    return world;
}

} // namespace StaticData

} // namespace Rando
