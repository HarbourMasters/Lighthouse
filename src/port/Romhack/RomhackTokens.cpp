#include <algorithm>
#include <array>
#include <map>
#include <mutex>
#include <set>
#include <tuple>
#include <vector>

#include <libultraship/libultraship.h>
#include "factories/bk64/MapFactory.h"

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Localization/Language.h"
#include "port/ResourceHelpers.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/ShipInit.hpp"

extern "C" {
#include "functions.h"
}

namespace {

// Where sWarpFunctions' warps send the player in the base game (warp_dispatch.c)
// clang-format off
constexpr u8 kWarpMaps[][2] = {
    /*   0 */ {}, {}, {}, {}, {}, { 0x1A }, { 0x12 }, {},
    /*   8 */ {}, { 0x47 }, { 0x0D }, { 0x07 }, { 0x07 }, { 0x0B }, { 0x0D }, { 0x12 },
    /*  16 */ { 0x1B }, { 0x31 }, { 0x65 }, { 0x66 }, { 0x67 }, { 0x68 }, { 0x0E }, { 0x02 },
    /*  24 */ { 0x0C }, { 0x02 }, { 0x0C }, { 0x02 }, { 0x1E }, {}, { 0x20 }, {},
    /*  32 */ {}, {}, { 0x6B }, { 0x71 }, { 0x70 }, { 0x70 }, { 0x6B }, { 0x6B },
    /*  40 */ { 0x6D }, { 0x62 }, { 0x63 }, { 0x64 }, { 0x46 }, { 0x45 }, { 0x46 }, { 0x0B },
    /*  48 */ { 0x0B }, { 0x0B }, { 0x0B }, {}, {}, {}, {}, {},
    /*  56 */ { 0x77 }, { 0x77 }, { 0x6B }, { 0x6C }, { 0x6A }, { 0x6B }, { 0x71 }, { 0x6A },
    /*  64 */ { 0x48 }, { 0x41 }, { 0x53 }, { 0x27 }, { 0x27 }, { 0x27 }, { 0x11 }, { 0x06 },
    /*  72 */ {}, {}, {}, {}, {}, {}, {}, {},
    /*  80 */ { 0x69 }, { 0x69 }, {}, { 0x6E }, { 0x6E }, { 0x6F }, { 0x69 }, { 0x6E },
    /*  88 */ { 0x43 }, { 0x44 }, { 0x45 }, { 0x46 }, { 0x13 }, { 0x14 }, { 0x15 }, { 0x15 },
    /*  96 */ { 0x16 }, { 0x12 }, { 0x12 }, { 0x12 }, { 0x12 }, { 0x11 }, { 0x10 }, { 0x10 },
    /* 104 */ { 0x0D }, { 0x0D }, { 0x0D }, { 0x0A }, { 0x07 }, { 0x07 }, { 0x05 }, { 0x05 },
    /* 112 */ { 0x07 }, { 0x07 }, { 0x07 }, { 0x27 }, { 0x90, 0x95 }, { 0x07 }, { 0x07 }, { 0x93 },
    /* 120 */ { 0x8E }, { 0x26 }, { 0x26 }, { 0x25 }, { 0x24 }, { 0x10, 0x1C }, { 0x2B }, { 0x2F },
    /* 128 */ { 0x2F }, { 0x1D }, { 0x2A }, { 0x28 }, { 0x29 }, { 0x2E }, { 0x2D }, { 0x2C },
    /* 136 */ { 0x1B }, { 0x1B }, { 0x1B }, { 0x1B }, { 0x1B }, { 0x1B }, { 0x1B }, { 0x1B },
    /* 144 */ { 0x1B }, { 0x1B }, { 0x1B }, { 0x1B }, { 0x1B }, { 0x1B }, { 0x1B }, { 0x1B },
    /* 152 */ { 0x1B }, { 0x1B }, { 0x30 }, { 0x22 }, { 0x22 }, { 0x22 }, { 0x23 }, { 0x02 },
    /* 160 */ { 0x3F }, { 0x39 }, { 0x34 }, { 0x3C }, { 0x3D }, { 0x3B }, { 0x34 }, { 0x35 },
    /* 168 */ { 0x36 }, { 0x37 }, { 0x3E }, { 0x38 }, { 0x31 }, { 0x31 }, { 0x31 }, { 0x31 },
    /* 176 */ { 0x31 }, { 0x31 }, { 0x31 }, { 0x31 }, { 0x31 }, { 0x31 }, { 0x31 }, { 0x31 },
    /* 184 */ { 0x3A }, { 0x35 }, { 0x31 }, { 0x32 }, { 0x52 }, { 0x51 }, { 0x51 }, { 0x42 },
    /* 192 */ { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 },
    /* 200 */ { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 },
    /* 208 */ { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x32 }, { 0x40 }, { 0x40 },
    /* 216 */ { 0x40 }, { 0x40 }, { 0x46 }, { 0x43 }, { 0x44 }, { 0x45 }, { 0x12 }, { 0x43 },
    /* 224 */ { 0x44 }, { 0x45 }, { 0x46 }, { 0x4A }, { 0x4B }, { 0x4C }, { 0x4D }, { 0x5E },
    /* 232 */ { 0x5F }, { 0x60 }, {}, { 0x43 }, { 0x44 }, { 0x45 }, { 0x46 }, { 0x6F },
    /* 240 */ { 0x6F }, { 0x74 }, {}, {}, {}, {}, {}, {},
    /* 248 */ {}, { 0x07 }, { 0x77 }, { 0x72 }, { 0x27 }, { 0x7F }, { 0x7A }, { 0x75 },
    /* 256 */ { 0x71 }, { 0x72 }, { 0x75 }, { 0x74 }, { 0x6F }, { 0x76 }, { 0x76 }, { 0x76 },
    /* 264 */ { 0x76 }, { 0x77 }, { 0x79 }, { 0x79 }, { 0x6F }, { 0x5B }, { 0x5A }, { 0x5C },
    /* 272 */ { 0x43 }, { 0x44 }, { 0x45 }, { 0x78 }, { 0x78 }, { 0x71 }, { 0x79 }, { 0x80 },
    /* 280 */ { 0x8C }, { 0x01 }, { 0x69 }, { 0x01 }, { 0x31 }, { 0x8B }, { 0x25 }, { 0x1B },
    /* 288 */ { 0x2C }, { 0x8D }, { 0x40 }, { 0x5E }, { 0x5F }, { 0x60 }, { 0x61 }, { 0x43 },
    /* 296 */ { 0x44 }, { 0x45 }, { 0x46 }, { 0x92 }, { 0x12 }, { 0x69, 0x82 }, {}, {},
    /* 304 */ {}, {}, {}, {}, {}, {}, {},
};
// clang-format on
constexpr s32 kWarpSmExitBanjosHouse = 281;
constexpr s32 kWarpLairEnterLairFromSm = 301;

// Actors that send the player to another map in the base game
constexpr std::pair<s32, u8> kActorWarps[] = {
    { ACTOR_1E_LEAKY, 0x0A },
    { ACTOR_44_CLANKER_TOKEN_TOOTH_EXTERIOR, 0x22 },
    { ACTOR_45_CLANKER_JIGGY_TOOTH_EXTERIOR, 0x22 },
    { ACTOR_37F_LOGGO, 0x8D },
    { ACTOR_25C_SHARKFOOD_ISLAND, 0x8F },
    { 0x1CB, 0x8B }, // chAnchorCtrl
    { ACTOR_175_RUSTY_BUCKET_REAR_PROPELLER, 0x34 },
    { ACTOR_1C7_ANCHOR_SWITCH, 0x31 },
    { ACTOR_176_RBB_GREEN_PROPELLOR_SWITCH, 0x31 },
    { ACTOR_15F_XMAS_TREE, 0x53 },
};

// Maps whose own code sends the player on: Clanker's Cavern, the sandcastle and Gobi's Valley's water pyramid
constexpr std::pair<u8, u8> kMapWarps[] = {
    { 0x0B, 0x21 }, { 0x0B, 0x22 }, { 0x0A, 0x07 }, { 0x12, 0x15 }, { 0x15, 0x12 },
};

// Node categories (warpDispatch_touchNode, cube_collectZones)
constexpr s32 kCategoryWarp = 3;
constexpr s32 kCategoryActor = 6;
constexpr s32 kCategoryEnemyBoundary = 7;
constexpr s32 kCategoryFlag = 0xA;

constexpr s32 kSetupAssetBase = 0x71C; // file_openMap
constexpr s32 kLastMap = 0x9A;
constexpr s32 kTokenFlagOffset = 199; // func_802E0A90
constexpr s32 kTokenIdCount = 126;    // mumboscore.c's MUMBO_TOKEN_COUNT

struct Circle {
    s32 x;
    s32 z;
    s32 radius;
};

struct FlagGroup {
    s32 id;
    std::vector<Circle> circles;
};

struct SetupNodes {
    std::set<s32> actors;
    std::vector<s32> warps;
    std::vector<FlagGroup> flags;
    std::vector<std::array<s32, 3>> tokens;
};

struct MapTokens {
    s32 level;
    std::set<s32> ids;
};

bool RomhackTokens_Touch(const Circle& a, const Circle& b) {
    const s64 dx = a.x - b.x;
    const s64 dz = a.z - b.z;
    const s64 reach = a.radius + b.radius;
    return dx * dx + dz * dz < reach * reach;
}

// collectibleZones_addCylinder's groups. __code7AF80_concatElementsAndRemoveEmpty merges touching groups of one id, but only on maps
// with an enemy boundary
std::vector<FlagGroup> RomhackTokens_GroupFlags(const std::vector<FlagGroup>& flags, bool enemyBoundary) {
    std::vector<FlagGroup> groups;
    for (const FlagGroup& flag : flags) {
        const Circle& circle = flag.circles[0];
        auto group = std::find_if(groups.begin(), groups.end(), [&](const FlagGroup& g) {
            return g.id == flag.id && std::any_of(g.circles.begin(), g.circles.end(),
                                                  [&](const Circle& c) { return RomhackTokens_Touch(c, circle); });
        });
        if (group != groups.end()) {
            group->circles.push_back(circle);
        } else {
            groups.push_back(flag);
        }
    }
    if (!enemyBoundary) {
        return groups;
    }
    for (size_t a = 0; a < groups.size(); a++) {
        for (size_t b = a + 1; b < groups.size(); b++) {
            FlagGroup& first = groups[a];
            FlagGroup& second = groups[b];
            if (first.id != second.id || first.circles.empty() || second.circles.empty()) {
                continue;
            }
            const bool touch = std::any_of(first.circles.begin(), first.circles.end(), [&](const Circle& c) {
                return std::any_of(second.circles.begin(), second.circles.end(),
                                   [&](const Circle& d) { return RomhackTokens_Touch(c, d); });
            });
            if (touch) {
                first.circles.insert(first.circles.end(), second.circles.begin(), second.circles.end());
                second.circles.clear();
                b = a;
            }
        }
    }
    std::erase_if(groups, [](const FlagGroup& g) { return g.circles.empty(); });
    return groups;
}

std::mutex sSetupsMutex;
std::map<s32, SetupNodes> sSetups;

void RomhackTokens_RecordSetup(const char* path, const BK64::MapData& data) {
    uint32_t asset = 0;
    if (!Lighthouse::AssetHexFromPath(path, asset)) {
        return;
    }
    // sCubeList's order, x fastest
    std::vector<const BK64::CubeData*> cubes;
    for (const BK64::CubeData& cube : data.mCubes) {
        cubes.push_back(&cube);
    }
    std::sort(cubes.begin(), cubes.end(), [](const BK64::CubeData* a, const BK64::CubeData* b) {
        return std::make_tuple(a->z, a->y, a->x) < std::make_tuple(b->z, b->y, b->x);
    });
    SetupNodes nodes;
    bool enemyBoundary = false;
    for (const BK64::CubeData* cube : cubes) {
        for (const BK64::NodeProp& node : cube->nodeProps) {
            if (node.bit6 == kCategoryWarp) {
                nodes.warps.push_back(node.unk8);
            } else if (node.bit6 == kCategoryEnemyBoundary) {
                enemyBoundary = true;
            } else if (node.bit6 == kCategoryFlag) {
                nodes.flags.push_back({ node.unk8, { { node.position[0], node.position[2], node.radius } } });
            } else if (node.bit6 == kCategoryActor) {
                nodes.actors.insert(node.unk8);
                if (node.unk8 == ACTOR_2D_MUMBO_TOKEN) {
                    nodes.tokens.push_back({ node.position[0], node.position[1], node.position[2] });
                }
            }
        }
    }
    nodes.flags = RomhackTokens_GroupFlags(nodes.flags, enemyBoundary);
    std::lock_guard lock(sSetupsMutex);
    sSetups[(s32)asset - kSetupAssetBase] = std::move(nodes);
}

// collectibleZones_findAt and func_802E0A90: the first flag group with a circle around the token
std::set<s32> RomhackTokens_TokenIds(s32 map, const SetupNodes& nodes) {
    std::set<s32> ids;
    for (std::array<s32, 3> position : nodes.tokens) {
        s32 id = 0;
        for (auto group = nodes.flags.begin(); group != nodes.flags.end() && id == 0; group++) {
            for (const Circle& circle : group->circles) {
                if (RomhackTokens_Touch({ position[0], position[2], 0 }, circle)) {
                    id = group->id - kTokenFlagOffset;
                    break;
                }
            }
        }
        CALL_EVENT(OnMumboTokenIdResolve, &id, position.data(), map);
        if (id > 0 && id < kTokenIdCount) {
            ids.insert(id);
        }
    }
    return ids;
}

std::vector<s32> RomhackTokens_WarpMaps(s32 warp) {
    s32 dest = -1;
    if (warp == kWarpSmExitBanjosHouse) {
        dest = RomhackConfig_GetNamedWarpDest(WARP_ID_SM_EXIT_BANJOS_HOUSE);
    } else if (warp == kWarpLairEnterLairFromSm) {
        dest = RomhackConfig_GetNamedWarpDest(WARP_ID_LAIR_ENTER_LAIR_FROM_SM_LEVEL);
    }
    if (dest < 0) {
        dest = RomhackConfig_GetWarpDest(warp);
    }
    if (dest >= 0) {
        return { dest >> 8 };
    }
    std::vector<s32> maps;
    if (warp >= 0 && warp < (s32)std::size(kWarpMaps)) {
        for (const u8 map : kWarpMaps[warp]) {
            if (map != 0) {
                maps.push_back(map);
            }
        }
    }
    return maps;
}

std::set<s32> RomhackTokens_Reachable(const std::map<s32, SetupNodes>& setups) {
    const s32 start = RomhackConfig_GetNewGameMap();
    std::vector<s32> todo =
        start > 0 ? std::vector<s32>{ start } : std::vector<s32>{ MAP_8C_SM_BANJOS_HOUSE, MAP_1_SM_SPIRAL_MOUNTAIN };
    std::set<s32> reached;
    while (!todo.empty()) {
        const s32 map = todo.back();
        todo.pop_back();
        if (!reached.insert(map).second) {
            continue;
        }
        for (const auto& [from, to] : kMapWarps) {
            if (from == map) {
                todo.push_back(to);
            }
        }
        if (auto it = setups.find(map); it != setups.end()) {
            for (const auto& [actor, to] : kActorWarps) {
                if (it->second.actors.contains(actor)) {
                    todo.push_back(to);
                }
            }
            for (const s32 warp : it->second.warps) {
                for (const s32 dest : RomhackTokens_WarpMaps(warp)) {
                    todo.push_back(dest);
                }
            }
        }
    }
    return reached;
}

// Rooms that mostly hold ids other levels place
void RomhackTokens_DropRepeatRooms(std::map<s32, MapTokens>& maps) {
    while (true) {
        auto worst = maps.end();
        size_t worstShared = 0;
        for (auto it = maps.begin(); it != maps.end(); it++) {
            size_t shared = 0;
            for (const s32 id : it->second.ids) {
                shared += std::any_of(maps.begin(), maps.end(), [&](const auto& other) {
                    return other.second.level != it->second.level && other.second.ids.contains(id);
                });
            }
            if (it->second.ids.size() >= 4 && shared * 2 > it->second.ids.size() && shared > worstShared) {
                worst = it;
                worstShared = shared;
            }
        }
        if (worst == maps.end()) {
            return;
        }
        maps.erase(worst);
    }
}

std::map<s32, std::set<s32>> RomhackTokens_Build() {
    // Setups the player hasn't loaded yet go through MapFactory now, and stay cached for when they do
    for (s32 map = 1; map <= kLastMap; map++) {
        const std::string path = ResourceHelpers_GetActiveAssetPath(map + kSetupAssetBase);
        if (!path.empty()) {
            GetResourceByName(path.c_str());
        }
    }
    std::map<s32, SetupNodes> setups;
    {
        std::lock_guard lock(sSetupsMutex);
        setups = sSetups;
    }

    // A map the hack changed counts even when no warp leads there
    const std::set<s32> reached = RomhackTokens_Reachable(setups);
    std::map<s32, MapTokens> maps;
    for (const auto& [map, nodes] : setups) {
        std::string archive;
        std::string path;
        const bool changed = ResourceHelpers_GetOverlayAsset(map + kSetupAssetBase, archive, path);
        std::set<s32> ids = RomhackTokens_TokenIds(map, nodes);
        if (!ids.empty() && (changed || reached.contains(map))) {
            maps[map] = { map_getLevel((enum map_e)map), std::move(ids) };
        }
    }
    RomhackTokens_DropRepeatRooms(maps);

    std::map<s32, std::set<s32>> levels;
    for (const auto& [map, tokens] : maps) {
        levels[tokens.level].insert(tokens.ids.begin(), tokens.ids.end());
    }
    return levels;
}

} // namespace

static void RegisterRomhackTokens_Init() {
    const bool romhack = RomhackConfig_IsActive();
    COND_HOOK(OnMapSetupRead, EVENT_PRIORITY_NORMAL, romhack, [](IEvent* event) {
        auto* ev = (OnMapSetupRead*)event;
        RomhackTokens_RecordSetup(ev->path, *(const BK64::MapData*)ev->map);
    });
    // After a hack's own count, if it has one
    COND_HOOK(OnMumboTokenLevelTotal, EVENT_PRIORITY_LOW, romhack, [](IEvent* event) {
        auto* ev = (OnMumboTokenLevelTotal*)event;
        if (*ev->max != 0) {
            return;
        }
        static const std::map<s32, std::set<s32>> sLevels = RomhackTokens_Build();
        if (auto it = sLevels.find(ev->level); it != sLevels.end()) {
            for (const s32 id : it->second) {
                (*ev->max)++;
                *ev->count += mumboscore_get((enum mumbotoken_e)id);
            }
        }
    });
}

static RegisterShipInitFunc romhackTokensInitFunc(RegisterRomhackTokens_Init, { "BOOT" });
