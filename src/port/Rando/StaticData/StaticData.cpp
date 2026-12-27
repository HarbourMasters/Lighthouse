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

} // namespace StaticData

} // namespace Rando
