#ifndef RANDO_TYPES_H
#define RANDO_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#include "port/Rando/StaticData/CheckTable.h"
#include "port/Rando/StaticData/ItemTable.h"

typedef enum {
    RCTYPE_UNKNOWN,
    RCTYPE_BLUE_EGG,
    RCTYPE_EMPTY_HONEYCOMB,
    RCTYPE_EXTRA_LIFE,
    RCTYPE_HONEYCOMB,
    RCTYPE_JIGGY,
    RCTYPE_JINJO,
    RCTYPE_MOLEHILL,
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
    RITYPE_BLUE_EGG,
    RITYPE_EMPTY_HONEYCOMB,
    RITYPE_EXTRA_LIFE,
    RITYPE_HONEYCOMB,
    RITYPE_ICE_KEY,
    RITYPE_JIGGY,
    RITYPE_JINJO,
    RITYPE_MUMBO_TOKEN,
    RITYPE_MUSIC_NOTE,
    RITYPE_SNS_EGG,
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

typedef enum {
    RO_SHUFFLE_EMPTY_HONEYCOMBS,
    RO_SHUFFLE_JIGGIES,
    RO_SHUFFLE_MUMBO_TOKENS,
    RO_MAX,
} RandoOptionId;

typedef enum {
    RO_GENERIC_OFF,
    RO_GENERIC_ON,
} RandoOptionGenericOffOn;

typedef struct {
    RandoItemId randoItemId;
    bool received;
    bool skipped;
} RandoSaveCheck;

typedef struct {
    char seed[32];
    int32_t randoSaveOptions[RO_MAX];
    RandoSaveCheck randoSaveChecks[RC_MAX];
} RandoSaveData;

#endif // RANDO_TYPES_H
