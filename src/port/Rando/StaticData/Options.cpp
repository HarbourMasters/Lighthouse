#include "StaticData.h"

#include "port/UI/cvar_prefixes.h"

namespace Rando {
namespace StaticData {
#define RO(id, defaultValue) { id, #id, CVAR_RANDOMIZER_SETTING("Options." #id), defaultValue },

// clang-format off
const RandoStaticOption Options[RO_MAX] = {
    RO(RO_GAME_MODE,                  RO_GAME_MODE_STANDARD)
    RO(RO_LOGIC,                      RO_LOGIC_GLITCHLESS)
    RO(RO_NOTE_BUNDLE_SIZE,           1)
    RO(RO_SHUFFLE_BEEHIVE_HONEYCOMBS, RO_GENERIC_OFF)
    RO(RO_SHUFFLE_BLUE_EGGS,          RO_GENERIC_OFF)
    RO(RO_SHUFFLE_CHEATO_REWARDS,     RO_GENERIC_OFF)
    RO(RO_SHUFFLE_EMPTY_HONEYCOMBS,   RO_GENERIC_OFF)
    RO(RO_SHUFFLE_EXTRA_LIVES,        RO_GENERIC_OFF)
    RO(RO_SHUFFLE_JIGGIES,            RO_GENERIC_OFF)
    RO(RO_SHUFFLE_JINJOS,             RO_GENERIC_OFF)
    RO(RO_SHUFFLE_MOLEHILLS,          RO_MOLEHILLS_OFF)
    RO(RO_SHUFFLE_MUMBO_TOKENS,       RO_GENERIC_OFF)
    RO(RO_SHUFFLE_MUSIC_NOTES,        RO_GENERIC_OFF)
    RO(RO_SHUFFLE_NOTE_DOORS,         RO_GENERIC_OFF)
    RO(RO_SHUFFLE_STOP_N_SWOP,        RO_GENERIC_OFF)
    RO(RO_SHUFFLE_SWITCHES,           RO_GENERIC_OFF)
    RO(RO_SHUFFLE_TRANSFORMATIONS,    RO_GENERIC_OFF)
    RO(RO_SHUFFLE_WORLD_ENTRANCES,    RO_GENERIC_OFF)
    RO(RO_SHUFFLE_WORLD_PUZZLES,      RO_GENERIC_OFF)
    RO(RO_STARTING_ABILITIES,         0)
    RO(RO_STARTING_CONSUMABLES,       0)
    RO(RO_TRAPS,                      RO_GENERIC_OFF)
    RO(RO_TRAP_PERCENTAGE,            10)
};
// clang-format on

#undef RO

} // namespace StaticData

} // namespace Rando
