#ifndef RANDO_STATIC_DATA_H
#define RANDO_STATIC_DATA_H

#include <string>
#include <string_view>

#include "port/Rando/Types.h"

extern "C" {
#include "enums.h"
}

namespace Rando {

namespace StaticData {

struct RandoStaticCheck {
    RandoCheckId randoCheckId;
    const char* key;
    const char* name;
    RandoCheckType randoCheckType;
    int32_t flag;
    level_e levelId;
    RandoItemId randoItemId;
    RandoOptionId randoOptionId;
};

struct RandoStaticItem {
    RandoItemId randoItemId;
    const char* key;
    const char* article;
    const char* name;
    RandoItemType randoItemType;
    level_e levelId;
    int32_t param;
};

struct RandoStaticSpot {
    RandoCheckId randoCheckId;
    map_e mapId;
    int16_t position[3];
};

struct RandoStaticWorld {
    const char* name;
    level_e levelId;
    RandoRegionId lobbyRegion;
    RandoRegionId entranceRegion;
    map_e lobbyMap;
    int32_t lobbyExit;
    map_e entranceMap;
    int32_t entranceExit;
    actor_e doorActor;
};

struct RandoStaticSwitch {
    RandoEventId randoEventId;
    actor_e actorId;
    file_progress_e sceneFlag;
    int32_t exit;
};

struct RandoStaticOption {
    RandoOptionId randoOptionId;
    const char* name;
    const char* cvar;
    int32_t defaultValue;
};

extern const RandoStaticCheck Checks[RC_MAX];
extern const RandoStaticItem Items[RI_MAX];
extern const RandoStaticOption Options[RO_MAX];
extern const RandoStaticWorld Worlds[RANDO_WORLDS];
extern const RandoStaticSwitch Switches[RANDO_SWITCHES];

// Whether a file with these options shuffles a check.
inline bool IsShuffledBy(const int32_t* options, RandoCheckId randoCheckId) {
    const RandoOptionId option = Checks[randoCheckId].randoOptionId;
    return option != RO_MAX && options[option] != RO_GENERIC_OFF;
}

// Whether a file with these options places a check.
inline bool IsPlacedBy(const int32_t* options, RandoCheckId randoCheckId) {
    const RandoStaticCheck& check = Checks[randoCheckId];
    if (check.randoOptionId == RO_MAX) {
        return false;
    }
    const bool isHunted =
        check.randoCheckType == RCTYPE_STOP_N_SWOP && options[RO_GAME_MODE] == RO_GAME_MODE_STOP_N_SWOP_HUNT;
    return IsShuffledBy(options, randoCheckId) || isHunted || check.randoCheckType == RCTYPE_JIGGY ||
           check.randoCheckType == RCTYPE_EMPTY_HONEYCOMB || check.randoCheckType == RCTYPE_MUMBO_TOKEN;
}

RandoCheckId GetCheckBySpot(int32_t mapId, int32_t x, int32_t y, int32_t z);
const RandoStaticSpot* GetSpot(RandoCheckId randoCheckId);
RandoCheckId GetCheckByDrop(int32_t mapId, int32_t bundleId, int32_t index, int32_t x, int32_t z);
RandoCheckId GetCheckByFlag(RandoCheckType randoCheckType, int32_t flag);
RandoCheckId GetCheckByKey(std::string_view key);
RandoItemId GetItemByKey(std::string_view key);
std::string GetNameWithArticle(RandoItemId randoItemId);
RandoOptionId GetOptionByName(std::string_view name);
int32_t GetWorldByName(std::string_view name);
int32_t GetWorldByDoor(int32_t actorId);

} // namespace StaticData

} // namespace Rando

#endif // RANDO_STATIC_DATA_H
