#ifndef RANDO_TYPES_H
#define RANDO_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#include "port/Rando/StaticData/CheckTable.h"
#include "port/Rando/StaticData/EventTable.h"
#include "port/Rando/StaticData/ItemTable.h"
#include "port/Rando/StaticData/RegionTable.h"

typedef enum {
    RCTYPE_UNKNOWN,
    RCTYPE_BLUE_EGG,
    RCTYPE_CHEATO_REWARD,
    RCTYPE_EMPTY_HONEYCOMB,
    RCTYPE_EXTRA_LIFE,
    RCTYPE_HONEYCOMB,
    RCTYPE_JIGGY,
    RCTYPE_JINJO,
    RCTYPE_MOLEHILL,
    RCTYPE_MUMBO_PAYMENT,
    RCTYPE_MUMBO_TOKEN,
    RCTYPE_MUSIC_NOTE,
    RCTYPE_STOP_N_SWOP,
    RCTYPE_MAX,
} RandoCheckType;

// clang-format off
typedef enum {
    RC_UNKNOWN,
#define RC(id, ...) id,
    RANDO_CHECK_TABLE(RC)
#undef RC
    RC_MAX,
} RandoCheckId;
// clang-format on

typedef enum {
    RITYPE_UNKNOWN,
    RITYPE_ABILITY,
    RITYPE_AP_ITEM,
    RITYPE_BLUE_EGG,
    RITYPE_CHEAT,
    RITYPE_EMPTY_HONEYCOMB,
    RITYPE_EXTRA_LIFE,
    RITYPE_HONEYCOMB,
    RITYPE_ICE_KEY,
    RITYPE_JIGGY,
    RITYPE_JINJO,
    RITYPE_MUMBO_TOKEN,
    RITYPE_MUSIC_NOTE,
    RITYPE_SNS_EGG,
    RITYPE_TRANSFORMATION,
    RITYPE_TRAP,
    RITYPE_MAX,
} RandoItemType;

// clang-format off
typedef enum {
    RI_UNKNOWN,
#define RI(id, ...) id,
    RANDO_ITEM_TABLE(RI)
#undef RI
    RI_MAX,
} RandoItemId;
// clang-format on

// clang-format off
typedef enum {
    RR_UNKNOWN,
#define RR(id) id,
    RANDO_REGION_TABLE(RR)
#undef RR
    RR_MAX,
} RandoRegionId;

typedef enum {
    RA_UNKNOWN,
#define RA(id) id,
    RANDO_EVENT_TABLE(RA)
#undef RA
    RA_MAX,
} RandoEventId;
// clang-format on

typedef enum {
    RO_GAME_MODE,
    RO_LOGIC,
    RO_NOTE_BUNDLE_SIZE,
    RO_SHUFFLE_BEEHIVE_HONEYCOMBS,
    RO_SHUFFLE_BLUE_EGGS,
    RO_SHUFFLE_CHEATO_REWARDS,
    RO_SHUFFLE_EMPTY_HONEYCOMBS,
    RO_SHUFFLE_EXTRA_LIVES,
    RO_SHUFFLE_JIGGIES,
    RO_SHUFFLE_JINJOS,
    RO_SHUFFLE_MOLEHILLS,
    RO_SHUFFLE_MUMBO_TOKENS,
    RO_SHUFFLE_MUSIC_NOTES,
    RO_SHUFFLE_NOTE_DOORS,
    RO_SHUFFLE_STOP_N_SWOP,
    RO_SHUFFLE_SWITCHES,
    RO_SHUFFLE_TRANSFORMATIONS,
    RO_SHUFFLE_WORLD_ENTRANCES,
    RO_SHUFFLE_WORLD_PUZZLES,
    RO_STARTING_ABILITIES,
    RO_STARTING_CONSUMABLES,
    RO_TRAPS,
    RO_TRAP_PERCENTAGE,
    RO_MAX,
} RandoOptionId;

typedef enum {
    RO_GENERIC_OFF,
    RO_GENERIC_ON,
} RandoOptionGenericOffOn;

typedef enum {
    RO_GAME_MODE_STANDARD,
    RO_GAME_MODE_STOP_N_SWOP_HUNT,
} RandoOptionGameMode;

typedef enum {
    RO_LOGIC_GLITCHLESS,
    RO_LOGIC_NO_LOGIC,
} RandoOptionLogic;

typedef enum {
    RO_MOLEHILLS_OFF,
    RO_MOLEHILLS_ANYWHERE,
    RO_MOLEHILLS_BETWEEN_MOLEHILLS,
} RandoOptionMolehills;

typedef struct {
    RandoItemId randoItemId;
    bool received;
    bool skipped;
    bool eligible;
} RandoSaveCheck;

typedef struct {
    char itemName[64];
    char playerName[32];
} RandoSaveLabel;

#define RANDO_NOTE_DOORS 8
#define RANDO_WORLDS 9
#define RANDO_SWITCHES 15

typedef struct {
    char seed[32];
    int32_t randoSaveOptions[RO_MAX];
    int16_t noteDoors[RANDO_NOTE_DOORS];
    int8_t worldEntrances[RANDO_WORLDS];
    int8_t worldPuzzles[RANDO_WORLDS];
    int8_t switches[RANDO_SWITCHES];
    RandoSaveCheck randoSaveChecks[RC_MAX];
    RandoSaveLabel randoSaveLabels[RC_MAX];
    uint16_t outsideItems[RI_MAX];
    uint16_t pendingTraps[RI_MAX];
    int32_t nextOutsideIndex;
} RandoSaveData;

#endif // RANDO_TYPES_H
