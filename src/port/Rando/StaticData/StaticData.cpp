#include "StaticData.h"

#include <unordered_map>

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
