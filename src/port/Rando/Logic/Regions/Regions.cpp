#include "port/Rando/Logic/Logic.h"

#include <string_view>

#include "port/Rando/StaticData/StaticData.h"

namespace Rando {
namespace Logic {
Region Regions[RR_MAX];

// clang-format off
const char* const EventNames[RA_MAX] = {
    "",
#define RA(id) #id,
    RANDO_EVENT_TABLE(RA)
#undef RA
};
// clang-format on

std::vector<std::string> Validate() {
    std::vector<std::string> problems;
    int32_t checkRegions[RC_MAX] = {};
    std::bitset<RR_MAX> ledTo;
    std::bitset<RA_MAX> set;
    ledTo.set(kStartRegion);
    for (const Region& region : Regions) {
        for (const CheckRule& check : region.checks) {
            checkRegions[check.randoCheckId]++;
        }
        for (const ConnectionRule& connection : region.connections) {
            ledTo.set(connection.randoRegionId);
        }
        for (const EventRule& event : region.events) {
            set.set(event.randoEventId);
        }
    }
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        if (checkRegions[id] != 1) {
            problems.push_back(std::string(StaticData::Checks[id].key) + " is in " + std::to_string(checkRegions[id]) +
                               " regions");
        }
    }
    for (int32_t id = RR_UNKNOWN + 1; id < RR_MAX; id++) {
        if (!ledTo[id]) {
            problems.push_back("nothing leads to region " + std::to_string(id) + " " + Regions[id].name);
        }
    }
    for (int32_t id = RA_UNKNOWN + 1; id < RA_MAX; id++) {
        if (!set[id] && !std::string_view(EventNames[id]).starts_with("RA_BREAK_OBJECT_")) {
            problems.push_back(std::string("nothing sets ") + EventNames[id]);
        }
    }
    return problems;
}

} // namespace Logic
} // namespace Rando
