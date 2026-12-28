#include "Logic.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"

namespace Rando {
namespace Logic {
static constexpr RandoItemId kTraps[] = { RI_TRAP_DAMAGE, RI_TRAP_EXPLOSION, RI_TRAP_SLIDE, RI_TRAP_SLOW,
                                          RI_TRAP_STUN };

static constexpr RandoItemId kJunk[] = { RI_BLUE_EGG, RI_HONEYCOMB };

static bool IsFiller(RandoItemId randoItemId) {
    const RandoItemType type = StaticData::Items[randoItemId].randoItemType;
    return type == RITYPE_BLUE_EGG || type == RITYPE_EXTRA_LIFE || type == RITYPE_HONEYCOMB;
}

static void BundleNotes(int32_t notesPerItem, std::vector<RandoItemId>& itemPool) {
    std::array<int32_t, RI_MAX> notes{};
    size_t filled = 0;
    for (RandoItemId& item : itemPool) {
        if (StaticData::Items[item].randoItemType == RITYPE_MUSIC_NOTE &&
            (notes[item] += notesPerItem) > kNotesALevel) {
            item = kJunk[filled++ % std::size(kJunk)];
        }
    }
}

static void AddTraps(const RandoSaveData& rando, std::vector<RandoItemId>& itemPool) {
    std::vector<size_t> filler;
    for (size_t i = 0; i < itemPool.size(); i++) {
        if (IsFiller(itemPool[i])) {
            filler.push_back(i);
        }
    }
    const size_t traps = filler.size() * std::clamp(rando.randoSaveOptions[RO_TRAP_PERCENTAGE], 0, 100) / 100;
    std::mt19937 random(Hash(std::string(rando.seed) + " traps"));
    for (size_t i = 0; i < traps; i++) {
        std::swap(filler[i], filler[i + random() % (filler.size() - i)]);
        itemPool[filler[i]] = kTraps[random() % std::size(kTraps)];
    }
}

void GeneratePools(const RandoSaveData& rando, std::vector<RandoCheckId>& checkPool,
                   std::vector<RandoItemId>& itemPool) {
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const StaticData::RandoStaticCheck& check = StaticData::Checks[id];
        if (StaticData::IsShuffledBy(rando.randoSaveOptions, check.randoCheckId)) {
            checkPool.push_back(check.randoCheckId);
            itemPool.push_back(check.randoItemId);
        }
    }
    BundleNotes(GetNotesPerItem(rando.randoSaveOptions), itemPool);
    if (rando.randoSaveOptions[RO_TRAPS]) {
        AddTraps(rando, itemPool);
    }
}

} // namespace Logic
} // namespace Rando
