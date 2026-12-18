#include <libultraship/bridge.h>

#include "port/Enhancements/Backports/TitleCards.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

namespace {

struct MapName {
    u8 map;
    const char* name;
};

constexpr MapName kMapNames[] = {
    { 0x01, "SPIRAL MOUNTAIN" },
    { 0x02, "FARM FATALE" },
    { 0x05, "GRUNTY'S ISLAND" },
    { 0x06, "PIRATE CAVE" },
    { 0x07, "GREYCLIFF BAY" },
    { 0x0B, "HABU FOREST" },
    { 0x0C, "THE WINDMILL" },
    { 0x0D, "HAPPY DUMP LAND" },
    { 0x0E, "MRS. BOTTLES' HOME" },
    { 0x11, "WHAT A SHIT!" },
    { 0x12, "HIGH MOUNTAINS" },
    { 0x14, "DEEP MINE" },
    { 0x15, "CRYSTAL CAVE" },
    { 0x1B, "GRUNTY'S EVIL INC." },
    { 0x1D, "TOXIC WASTE SECTION" },
    { 0x21, "THE DEVIL'S THRONE ROOM" },
    { 0x22, "PIRANHA PLANT TEMPLE" },
    { 0x25, "CHANGING ROOM" },
    { 0x27, "GOLDMINE CANYON" },
    { 0x28, "GRIGGY PRODUCTION SECTION" },
    { 0x29, "TOXIC WASTE TRANSPORT" },
    { 0x31, "MUSTY RAT SWAMP" },
    { 0x34, "DEEP SWAMPS" },
    { 0x35, "GLOOMY MUSHROOMS" },
    { 0x36, "MUMBO'S HIDEOUT" },
    { 0x3A, "KLUNGO'S WEIRD INNARDS" },
    { 0x3C, "AVALAR" },
    { 0x41, "BOTTLES' UNDERGROUND" },
    { 0x43, "HEAVEN" },
    { 0x44, "DAMPE'S GRAVEYARD" },
    { 0x45, "HELL" },
    { 0x46, "FUNGUS IDYLL" },
    { 0x64, "VIP AREA" },
    { 0x69, "NEAR THE GOLDMINE" },
    { 0x6A, "IT SMELLS WEIRD" },
    { 0x6B, "THE GRAVEYARD" },
    { 0x6C, "BROKEN ROAD" },
    { 0x6D, "HABU FOREST ENTRANCE" },
    { 0x6E, "GRUNTY'S EVIL INC. ENTRANCE" },
    { 0x6F, "THE HAPPY FARM" },
    { 0x70, "HUBBS VILLAGE" },
    { 0x71, "THE SWAMP" },
    { 0x72, "CRYSTAL MOUNTAINS" },
    { 0x75, "BEFORE THE GREYCLIFF BAY" },
    { 0x76, "END OF THE SWAMP" },
    { 0x79, "HUBBS VILLAGE GRAVEYARD" },
    { 0x8D, "OGRE CAVE" },
    { 0x93, "GRUNTY'S TOWER" },
};

} // namespace

void CorruptedJiggies_EnableMapBanner() {
    TitleCards_ForceEnable();
    REGISTER_LISTENER(OnTitleCard, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnTitleCard*)event;
        *ev->name = "";
        for (const MapName& entry : kMapNames) {
            if (entry.map == ev->map) {
                *ev->name = entry.name;
            }
        }
    });
}
