#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <libultraship/bridge.h>
#include "port/Enhancements/Backports/TooieJiggyDance.h"
#include "port/Enhancements/Cutscenes/CutsceneSkips.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Patches/Patches.h"
#include "port/ResourceHelpers.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Romhack/Shared/HackShared.h"

#include "port/Interpolation/FrameInterpolation.h"

#include "save.h"

extern "C" {
#include "enums.h"
#include "structs.h"
#include "functions.h"
#include "macros.h"
#include "core1/core1.h"
#include "core1/ml.h"
#include "core1/sns.h"
#include "core1/viewport.h"
#include "core2/core2.h"
#include "core2/gc/pauseMenu.h"
#include "core2/gc/zoombox.h"
#include "core2/model.h"
#include "core2/modelRender.h"

extern struct1Bs D_8036C560[];
extern ActorInfo D_80394C70; // the unused {MARKER_29A_FF_PRIZE, 0x3C6, 0x34C} prize slot
extern ActorInfo gChCubMoggy;
extern u8 D_8036366C[]; // SNS egg collect-burst colours, 6 RGB triples
extern SaveData gameFile_saveData[4];

extern s32 D_80385F30[0x2C]; // item / score counters, indexed by enum item_e
extern s32 D_803726F0[2];    // sparkle sprite config {offset from ASSET_710, size}
extern struct {
    u32 unk0;
    u32 unk4;
    u8 unk8[8];
} D_80383320; // levelSpecificFlags
extern struct {
    u8 D_803832C0[0xD];
    u8 D_803832CD[0xD];
} jiggyscore;
extern struct {
    u8 unk0;
    u8 level;
} sLevelState;
void sns_set_item_state(enum StopNSwop_Item item, s32 set, s32 state);
void _levelSpecificFlags_updateCRC1(void);
void _levelSpecificFlags_updateCRC2(void);
}

namespace {

// Tooie Jiggy Anim is enforced except for these maps
constexpr s32 kDanceSuppressedMaps[] = {
    MAP_16_GV_RUBEES_CHAMBER, MAP_1B_MMM_MAD_MONSTER_MANSION, MAP_1C_MMM_CHURCH,           MAP_1D_MMM_CELLAR,
    MAP_26_MMM_NAPPERS_ROOM,  MAP_34_RBB_ENGINE_ROOM,         MAP_8F_TTC_SHARKFOOD_ISLAND, MAP_92_GV_SNS_CHAMBER,
};

// Pause menu
constexpr s32 kExitEntry = 1; // vanilla "EXIT TO WITCH'S LAIR"
u8 kExitLevelLabel[] = "EXIT LEVEL";

// Lair-lobby table repoints
constexpr s32 kLobbyRemapIndex[] = { 4, 9 };
constexpr s16 kLobbyRemapExit[] = { 2, 3 };

bool SnowGlow_ExitLevelAvailable(s32 level) {
    return (u32)(level - 1) < (u32)(LEVEL_C_BOSS - 1) && level != LEVEL_6_LAIR;
}

void SnowGlow_EnablePauseMenu() {
    for (s32 i = 0; i < (s32)ARRAY_COUNT(kLobbyRemapIndex); i++) {
        D_8036C560[kLobbyRemapIndex[i]].map = MAP_77_GL_RBB_LOBBY;
        D_8036C560[kLobbyRemapIndex[i]].exit = kLobbyRemapExit[i];
    }

    // Listeners run lowest-priority first, force RTL for this hack
    REGISTER_VB_SHOULD(VB_INIT_RETURN_TO_LAIR, EVENT_PRIORITY_HIGH, {
        auto* menu = va_arg(args, struct1As*);
        menu[kExitEntry].str = kExitLevelLabel;

        if (SnowGlow_ExitLevelAvailable(level_get())) {
            menu[0].y = 46;
            menu[1].y = 76;
            menu[2].y = 106;
            menu[3].y = 136;
            menu[1].delay = 0.1f;
            menu[2].delay = 0.2f;
            menu[3].delay = 0.3f;
            menu[1].portrait = ZOOMBOX_SPRITE_5_GRUNTILDA_PAUSE;
            *should = false;
        } else {
            menu[0].y = 55;
            menu[1].y = -100;
            menu[2].y = 90;
            menu[3].y = 125;
            menu[1].delay = 0.3f;
            menu[2].delay = 0.1f;
            menu[3].delay = 0.2f;
            menu[1].portrait = ZOOMBOX_SPRITE_4_BANJO_PAUSE;
            *should = true;
        }
    });
}

// Cutscenes
void SnowGlow_EnableCutsceneSkips() {
    REGISTER_VB_SHOULD(VB_INTRO_CUTSCENE_SKIPPABLE, EVENT_PRIORITY_NORMAL, { *should = true; });
    REGISTER_VB_SHOULD(VB_LAIR_CUTSCENE_SKIPPABLE, EVENT_PRIORITY_NORMAL, { *should = true; });
    REGISTER_VB_SHOULD(VB_GAME_OVER_CUTSCENE_SKIPPABLE, EVENT_PRIORITY_NORMAL, { *should = true; });
    REGISTER_VB_SHOULD(VB_GAME_OVER_SKIP_BEGIN, EVENT_PRIORITY_NORMAL, { *should = true; });

    REGISTER_LISTENER(OnGameOverReturnMap, EVENT_PRIORITY_NORMAL,
                      [](IEvent* event) { *((OnGameOverReturnMap*)event)->map = MAP_77_GL_RBB_LOBBY; });
}

// Load resets
void SnowGlow_DisableLevelLoadResets() {
    REGISTER_VB_SHOULD(VB_LEVEL_LOAD_RESET_SCORES, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_VB_SHOULD(VB_LEVEL_LOAD_RESET_MAP_SETPIECES, EVENT_PRIORITY_NORMAL, { *should = false; });

    REGISTER_VB_SHOULD(VB_MAP_SAVESTATE_CLEAR_ALL, EVENT_PRIORITY_NORMAL,
                       { *should = gsworld_getMap() == MAP_91_FILE_SELECT; });

    // The Boggy race reloads at 0 lives with a full map transition.
    REGISTER_LISTENER(OnBoggyRaceReload, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnBoggyRaceReload*)event;
        transitionToMap((enum map_e)ev->map, ev->exit, 1);
        event->Cancelled = true;
    });
}

// Pause-menu totals rows
void SnowGlow_EnablePauseRowVisibility() {
    HackShared_SetPauseRowsVisible(LEVEL_6_LAIR, 1 << 3);
}

// Dialog gates
constexpr int kSnowGlowSuppressedDialogs[] = {
    ASSET_D96_DIALOG_BEEHIVE_MEET,
    ASSET_D97_DIALOG_JINJO_MEET_YELLOW,
    ASSET_D98_DIALOG_JINJO_MEET_BLUE,
    ASSET_D99_DIALOG_JINJO_MEET_GREEN,
    ASSET_D9A_DIALOG_JINJO_MEET_PINK,
    ASSET_D9B_DIALOG_JINJO_MEET_ORANGE,
    ASSET_D9C_DIALOG_MUSIC_NOTE_MEET,
    ASSET_D9D_DIALOG_MUMBO_TOKEN_MEET,
    ASSET_D9E_DIALOG_BLUE_EGG_MEET,
    ASSET_D9F_DIALOG_RED_FEATHER_MEET,
    ASSET_DA0_DIALOG_GOLD_FEATHER_MEET,
    ASSET_DA1_DIALOG_HONEYCOMB_MEET,
    ASSET_DA3_DIALOG_EXTRA_LIFE_MEET,
    0xF74,
    0xF75,
    0xF76,
    0xF77,
};

void SnowGlow_EnableDialogGates() {
    REGISTER_VB_SHOULD(VB_PROGRESS_FLAG_DIALOG, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_VB_SHOULD(VB_LAIR_GRUNTY_TAUNTS, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_VB_SHOULD(VB_REFUSE_DIALOG, EVENT_PRIORITY_LOW, {
        const s32 textId = va_arg(args, s32);
        if (*should ||
            (textId != ASSET_DAA_DIALOG_MUMBO_HAS_ENOUGH_TOKENS &&
             textId != ASSET_DAB_DIALOG_MUMBO_NOT_ENOUGH_TOKENS) ||
            gsworld_getMap() != MAP_48_FP_MUMBOS_SKULL || !jiggyscore_isCollected((enum jiggy_e)3)) {
            return;
        }
        // Release the player, as the skipped dialog would have
        func_80324E38(0.0f, 0);
        *should = true;
    });
}

constexpr int kForceCollectedJiggies[] = { JIGGY_2C_FP_BOGGY_3, JIGGY_2E_FP_PRESENTS };

void SnowGlow_EnableForcedJiggies() {
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        for (const s32 id : kForceCollectedJiggies) {
            jiggyscore_setCollected((enum jiggy_e)id, 1);
        }
    });
}

// Progress-counter caps
struct ProgressCap {
    u8 cap;
    u8 bits;
    s32 flag;
};
constexpr ProgressCap kProgressCaps[] = {
    { 1, 1, 0x5D },  { 2, 2, 0x5E },  { 5, 3, 0x60 }, { 7, 3, 0x63 },  { 8, 4, 0x66 }, { 9, 4, 0x6A },
    { 10, 4, 0x6E }, { 20, 5, 0x72 }, { 0, 1, 0x77 }, { 25, 5, 0x78 }, { 4, 3, 0x7D },
};

void SnowGlow_EnableProgressCaps() {
    REGISTER_LISTENER(OnMapLoadStub, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        for (const auto& entry : kProgressCaps) {
            if (entry.cap < fileProgressFlag_getN((enum file_progress_e)entry.flag, entry.bits)) {
                fileProgressFlag_setN((enum file_progress_e)entry.flag, entry.cap, entry.bits);
            }
        }
    });
}

// Per-level world state
constexpr s32 kLevelSlotStride = 0x88;
constexpr s32 kLevelSlotCount = 14;
constexpr s32 kSlotItems = 0x00;
constexpr s32 kSlotLevelFlags = 0x70;
constexpr s32 kSlotJiggyBits = 0x78;
constexpr s32 kSavedItemBytes = 0x70;
constexpr s32 kJiggyBitBytes = 0xD;
constexpr s32 kAirRefill = 0xE10;
constexpr s32 kRestoredItemOffsets[] = { 0x00, 0x1C, 0x24, 0x10, 0x28, 0x2C, 0x08, 0x20, 0x30, 0x38,
                                         0x48, 0x60, 0x64, 0x8C, 0x68, 0x6C, 0x7C, 0x80, 0x84, 0x88 };

u8 sLevelSlots[kLevelSlotStride * kLevelSlotCount + 8];
bool sLevelSlotsSeeded = false;

u8* SnowGlow_LevelSlot(s32 level) {
    if ((u32)level >= (u32)kLevelSlotCount) {
        level = 0;
    }
    return &sLevelSlots[level * kLevelSlotStride];
}

void SnowGlow_SaveLevelState(s32 level) {
    u8* slot = SnowGlow_LevelSlot(level);
    memcpy(slot + kSlotItems, D_80385F30, kSavedItemBytes);
    memcpy(slot + kSlotLevelFlags, D_80383320.unk8, sizeof(D_80383320.unk8));
    memcpy(slot + kSlotJiggyBits, jiggyscore.D_803832CD, kJiggyBitBytes);
}

void SnowGlow_LoadLevelState(s32 level) {
    u8* slot = SnowGlow_LevelSlot(level);
    for (const s32 offset : kRestoredItemOffsets) {
        memcpy((u8*)D_80385F30 + offset, slot + offset, sizeof(s32));
    }
    D_80385F30[ITEM_17_AIR] = kAirRefill;
    itemPrint_reset();
    memcpy(jiggyscore.D_803832CD, slot + kSlotJiggyBits, kJiggyBitBytes);
    memcpy(D_80383320.unk8, slot + kSlotLevelFlags, sizeof(D_80383320.unk8));
    _levelSpecificFlags_updateCRC1();
    _levelSpecificFlags_updateCRC2();
}

void SnowGlow_EnableLevelStateSlots() {
    REGISTER_VB_SHOULD(VB_LEVEL_LOAD_SAVESTATE_INIT, EVENT_PRIORITY_NORMAL, {
        const s32 prevLevel = va_arg(args, s32);
        *should = false;

        if (gsworld_getMap() == MAP_91_FILE_SELECT) {
            mapSavestate_init();
            itemscore_levelReset((enum level_e)sLevelState.level);
            jiggyscore_clearAllSpawned();
            if (!sLevelSlotsSeeded) {
                sLevelSlotsSeeded = true;
                for (s32 i = 0; i < kLevelSlotCount; i++) {
                    memcpy(&sLevelSlots[i * kLevelSlotStride], D_80385F30, kSavedItemBytes);
                }
            }
            return;
        }

        SnowGlow_SaveLevelState(prevLevel);
        SnowGlow_LoadLevelState(sLevelState.level);
    });
}

// Jiggy totals
constexpr int kJiggiesMovedToFP[] = {
    JIGGY_03_MM_MUMBOS_SKULL, JIGGY_25_BGS_MAZE, JIGGY_02_MM_TICKERS_TOWER, JIGGY_4_MM_JUJU, JIGGY_27_BGS_TIPTUP,
};
constexpr JiggyRelocation kSnowGlowJiggyRelocations[] = {
    { LEVEL_5_FREEZEEZY_PEAK, kJiggiesMovedToFP, ARRAY_COUNT(kJiggiesMovedToFP) },
};

// Honeycomb totals
constexpr s32 kHoneycombsMovedToFP[] = {
    HONEYCOMB_4_TTC_FLOATING_BOX,
    HONEYCOMB_F_RBB_BOAT_HOUSE,
    HONEYCOMB_C_GV_GOBI_3,
    HONEYCOMB_B_GV_CACTUS,
};
constexpr s32 kHoneycombsMovedToMMM[] = {
    HONEYCOMB_1_MM_HILL,       HONEYCOMB_2_MM_JUJU,        HONEYCOMB_3_TTC_UNDERWATER,
    HONEYCOMB_5_CC_UNDERWATER, HONEYCOMB_6_CC_ABOVE_WATER, HONEYCOMB_14_SM_WATERFALL,
};

bool SnowGlow_HoneycombRelocated(s32 index) {
    for (const s32 moved : kHoneycombsMovedToFP) {
        if (moved == index) {
            return true;
        }
    }
    for (const s32 moved : kHoneycombsMovedToMMM) {
        if (moved == index) {
            return true;
        }
    }
    return false;
}

void SnowGlow_EnableHoneycombTotals() {
    REGISTER_LISTENER(OnHoneycombScoreLevelTotal, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnHoneycombScoreLevelTotal*)event;
        const s32 level = ev->level;

        event->Cancelled = true;

        if (level <= 0 || level == LEVEL_6_LAIR || level >= LEVEL_C_BOSS) {
            return;
        }

        // Vanilla's range
        const s32 start = (level < LEVEL_7_GOBIS_VALLEY) ? level * 2 - 1 : level * 2 - 3;
        const s32 end = (level * 2 - 1 == 0x15) ? start + 6 : start + 2;

        s32 total = 0;
        for (s32 i = start; i < end; i++) {
            if (!SnowGlow_HoneycombRelocated(i) && honeycombscore_get((enum honeycomb_e)i)) {
                total++;
            }
        }

        if (level == LEVEL_5_FREEZEEZY_PEAK) {
            for (const s32 moved : kHoneycombsMovedToFP) {
                total += honeycombscore_get((enum honeycomb_e)moved);
            }
        } else if (level == LEVEL_A_MAD_MONSTER_MANSION) {
            for (const s32 moved : kHoneycombsMovedToMMM) {
                total += honeycombscore_get((enum honeycomb_e)moved);
            }
        }

        ev->result = total;
    });
}

// Per-map SNS pickup dialog
struct SnsEggDialog {
    s32 map;
    s32 textId;
};
constexpr SnsEggDialog kSnsEggDialogs[] = {
    { MAP_3E_RBB_CONTAINER_2, 0xC11 },
    { MAP_25_MMM_WELL, 0xC12 },
    { MAP_92_GV_SNS_CHAMBER, ASSET_DB3_DIALOG_SNS_EGG_1_TEXT },
};

struct SnsEggItem {
    s32 map;
    enum StopNSwop_Item item;
    bool needsUnlocked;
};
constexpr SnsEggItem kSnsEggItems[] = {
    { MAP_3E_RBB_CONTAINER_2, SNS_ITEM_EGG_CYAN, true },       // was MAP_1D_MMM_CELLAR
    { MAP_92_GV_SNS_CHAMBER, SNS_ITEM_EGG_PINK, false },       // swapped with 0x8F
    { MAP_8F_TTC_SHARKFOOD_ISLAND, SNS_ITEM_EGG_BLUE, false }, // swapped with 0x92
    { MAP_2C_MMM_BATHROOM, SNS_ITEM_EGG_GREEN, true },
    { MAP_3F_RBB_CAPTAINS_CABIN, SNS_ITEM_EGG_RED, true },
    { MAP_61_CCW_WINTER_NABNUTS_HOUSE, SNS_ITEM_EGG_YELLOW, true },
};

constexpr s32 kSnsEggTextLo = ASSET_DB3_DIALOG_SNS_EGG_1_TEXT - 1;
constexpr s32 kSnsEggTextHi = ASSET_DB5_DIALOG_ICE_KEY_TEXT;
constexpr f32 kSnsEggDialogDelay = 2.5f;
bool sEmittingSnsDialog = false;

struct SnsEggBurstColor {
    s32 appendage;
    u8 rgb[3];
};
constexpr SnsEggBurstColor kSnsEggBurstColors[] = {
    { 2, { 0x9F, 0xCF, 0xFF } },
    { 5, { 0xFF, 0x7F, 0x00 } },
    { 6, { 0x9F, 0x5F, 0x00 } },
};

void SnowGlow_RecolorSnsEggBursts() {
    for (const auto& entry : kSnsEggBurstColors) {
        u8* row = &D_8036366C[3 * (entry.appendage - 1)];
        row[0] = entry.rgb[0];
        row[1] = entry.rgb[1];
        row[2] = entry.rgb[2];
    }
}

// The hack's pink egg is orange and its cyan egg brown. Each 5-bit channel of its palettes is
// fitted over {r, g, b, r*r, g*g, r*g, 1} of the vanilla color.
struct SnsEggPaletteFit {
    s32 texture;
    f32 channel[3][7];
};
constexpr SnsEggPaletteFit kSnsEggPaletteFits[] = {
    { 4,
      { { 1.1836f, -0.0172f, -0.3263f, 0.0f, 0.0f, 0.0f, 4.6328f },
        { 1.5387f, 0.4889f, -1.0573f, 0.0f, 0.0f, 0.0f, 1.9088f },
        { -0.2065f, 0.9897f, 0.3624f, 0.0f, 0.0f, 0.0f, -1.8458f } } },
    { 5,
      { { -0.3607f, -0.2209f, 0.4289f, -0.0272f, 0.0134f, 0.0542f, -6.0658f },
        { 0.8751f, 0.0748f, 0.6073f, 0.0125f, -0.0032f, -0.0217f, -10.9947f },
        { 3.0209f, 2.3332f, -0.1072f, 0.0474f, -0.0358f, -0.1227f, -32.6009f } } },
};

void SnowGlow_RecolorSnsEggPalettes(BKModelBin* bin) {
    BKTextureList* textureList = modelbin_getTextureList(bin);
    for (const auto& fit : kSnsEggPaletteFits) {
        // CI8 palette, big-endian RGBA5551
        u8* palette =
            textureList_getDataPtr(textureList) + textureList_getTextureInfo(textureList, fit.texture)->offset;
        for (s32 index = 0; index < 256; index++) {
            u8* entry = palette + 2 * index;
            const u16 color = (entry[0] << 8) | entry[1];
            if (!(color & 1)) {
                continue;
            }
            const f32 red = (color >> 11) & 0x1F;
            const f32 green = (color >> 6) & 0x1F;
            const f32 blue = (color >> 1) & 0x1F;
            const f32 terms[7] = { red, green, blue, red * red, green * green, red * green, 1.0f };
            u16 recolored = 1;
            for (s32 channel = 0; channel < 3; channel++) {
                f32 level = 0.0f;
                for (s32 term = 0; term < 7; term++) {
                    level += fit.channel[channel][term] * terms[term];
                }
                recolored |= std::clamp((s32)std::floor(level + 0.5f), 0, 31) << (11 - 5 * channel);
            }
            entry[0] = recolored >> 8;
            entry[1] = recolored & 0xFF;
        }
    }
}

void SnowGlow_EnableSnsEggPalettes() {
    REGISTER_LISTENER(OnModelBinBuilt, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = reinterpret_cast<OnModelBinBuilt*>(event);
        std::string eggPath = ResourceHelpers_GetActiveAssetPath(ASSET_50D_MODEL_SNS_EGG);
        std::replace(eggPath.begin(), eggPath.end(), '\\', '/');
        if (eggPath == ev->path) {
            SnowGlow_RecolorSnsEggPalettes((BKModelBin*)ev->bin);
        }
    });
}

bool SnowGlow_AllSnsCollected() {
    return sns_get_item_state(SNS_ITEM_EGG_PINK, SNS_COLLECTED) &&
           sns_get_item_state(SNS_ITEM_EGG_CYAN, SNS_COLLECTED) && sns_get_item_state(SNS_ITEM_ICE_KEY, SNS_COLLECTED);
}

// Stop 'N' Swop items save per file in this hack
constexpr enum StopNSwop_Item kFileSnsItems[] = { SNS_ITEM_EGG_PINK, SNS_ITEM_EGG_CYAN, SNS_ITEM_ICE_KEY };

void SnowGlow_EnableFileSnsItems() {
    REGISTER_LISTENER(OnSaveLoad, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        const SaveData* file = (SaveData*)((OnSaveLoad*)event)->saveData;
        for (s32 i = 0; i < (s32)ARRAY_COUNT(kFileSnsItems); i++) {
            sns_set_item_state(kFileSnsItems[i], SNS_COLLECTED, (file->shipSaveData.romhack.data[0] >> i) & 1);
        }
    });
    REGISTER_LISTENER(OnGameSave, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        u8& items = gameFile_saveData[((OnGameSave*)event)->fileNum].shipSaveData.romhack.data[0];
        items = 0;
        for (s32 i = 0; i < (s32)ARRAY_COUNT(kFileSnsItems); i++) {
            items |= sns_get_item_state(kFileSnsItems[i], SNS_COLLECTED) << i;
        }
    });
}

// Selectively enable SNS
void SnowGlow_EnableStopNSwop() {
    REGISTER_LISTENER(OnSaveLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        gSaveData.sns.uEggPink = 1;
        gSaveData.sns.uEggCyan = 1;
        gSaveData.sns.uIceKey = 1;
    });

    REGISTER_LISTENER(OnSnSItemState, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = reinterpret_cast<OnSnSItemState*>(event);
        switch (ev->snsItem) {
            case SNS_ITEM_EGG_YELLOW:
            case SNS_ITEM_EGG_RED:
            case SNS_ITEM_EGG_GREEN:
            case SNS_ITEM_EGG_BLUE:
                ev->result = false;
                event->Cancelled = true;
                break;
            default:
                break;
        }
    });

    REGISTER_VB_SHOULD(VB_RUN_SNS_MAP_CHECK, EVENT_PRIORITY_NORMAL, {
        const s32 site = va_arg(args, s32);
        const s32 map = gsworld_getMap();

        if (site == SNS_MAP_CHECK_PICKUP) {
            for (const auto& entry : kSnsEggItems) {
                if (entry.map == map) {
                    sns_set_item_and_update_payload(entry.item, SNS_COLLECTED, 1);
                    break;
                }
            }
            *should = false;
            return;
        }

        Actor* self = va_arg(args, Actor*);
        bool keep = false;
        for (const auto& entry : kSnsEggItems) {
            if (entry.map != map) {
                continue;
            }
            keep = !sns_get_item_state(entry.item, SNS_COLLECTED) &&
                   (!entry.needsUnlocked || sns_get_item_state(entry.item, SNS_UNLOCKED));
            break;
        }
        if (!keep && self != NULL && self->marker != NULL) {
            marker_despawn(self->marker);
        }
        *should = false;
    });

    REGISTER_VB_SHOULD(VB_QUEUE_TIMED_DIALOG, EVENT_PRIORITY_NORMAL, {
        const s32 textId = va_arg(args, s32);
        if (sEmittingSnsDialog || textId < kSnsEggTextLo || textId > kSnsEggTextHi) {
            return;
        }
        const s32 map = gsworld_getMap();
        for (const auto& entry : kSnsEggDialogs) {
            if (entry.map != map) {
                continue;
            }
            *should = false;
            sEmittingSnsDialog = true;
            func_80324DBC(kSnsEggDialogDelay, (enum asset_e)entry.textId, 0x20, NULL, NULL, NULL, NULL);
            sEmittingSnsDialog = false;
            return;
        }
    });
}

Actor* (*sMoggyDraw)(ActorMarker*, Gfx**, Mtx**, Vtx**) = nullptr;
constexpr s32 kMoggyAppendageEnd = 0xF; // hide 1..0xE, leaving only the base mesh

// Don't spawn Gobi2
void SnowGlow_SuppressGobi2() {
    REGISTER_LISTENER(OnActorSpawn, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = reinterpret_cast<OnActorSpawn*>(event);
        if (ev->actorId == ACTOR_131_GOBI_2) {
            ev->result = nullptr;
            event->Cancelled = true;
        }
    });
}

// Sparkle projectiles use asset 0x70F instead of the yellow sparkle
void SnowGlow_RepointSparkleSprite() {
    D_803726F0[0] = -1;
}

// Music carries across warps between these three maps
constexpr int kVillageMusicMaps[] = { MAP_3F_RBB_CAPTAINS_CABIN, MAP_64_CCW_WINTER_NABNUTS_WATER_SUPPLY,
                                      MAP_38_RBB_CONTAINER_3 };
constexpr WarpMusicGroup kSnowGlowMusicGroups[] = {
    { kVillageMusicMaps, ARRAY_COUNT(kVillageMusicMaps) },
};

// ------------------------------------------------- Ambience + proximity music

constexpr s32 kAmbienceAllChanMaps[] = {
    0x05, 0x0C, 0x14, 0x15, 0x25, 0x27, 0x28, 0x29, 0x2A, 0x2D, 0x2E,
    0x36, 0x38, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x48, 0x64, 0x77,
};
constexpr s32 kAmbienceEngineRoom[] = { MAP_34_RBB_ENGINE_ROOM };
constexpr AmbienceMasks kSnowGlowAmbience[] = {
    { kAmbienceAllChanMaps, ARRAY_COUNT(kAmbienceAllChanMaps), 0x7FFF, 0x8000 },
    { kAmbienceEngineRoom, ARRAY_COUNT(kAmbienceEngineRoom), 0x43FE, 0x800 },
};

constexpr MusicZone kSnowGlowMusicZones[] = {
    { MAP_3A_RBB_BOSS_BOOM_BOX, { 500.0f, 100.0f, 300.0f }, 400.0f, 150.0f, 0x7B },
    { MAP_3B_RBB_STORAGE_ROOM, { -500.0f, 100.0f, 280.0f }, 400.0f, 150.0f, 0x7C },
    { MAP_3C_RBB_KITCHEN, { 500.0f, 100.0f, -350.0f }, 400.0f, 150.0f, 0x7D },
};

void SnowGlow_AmbienceUpdate(s32* playerPos, s32* trackId) {
    HackShared_UpdateMusicZones(kSnowGlowMusicZones, playerPos, trackId);
}

// ------------------------------------------------------ Stop 'N' Swop pause page

struct SnsPageSlot {
    s32 item;      // SNS item / egg-model appendage
    s32 angleSlot; // which unk3E/unk4C entry tracks this slot
    s16 spinRate;  // degrees per second, written every frame like the blob does
    f32 x;         // viewport x offset
    f32 yOffset;   // model-position y offset
    f32 rotZ;
    f32 scale;
    bool iceKey;
};
constexpr SnsPageSlot kSnsPageSlots[] = {
    { SNS_ITEM_EGG_PINK, 5, 79, -290.0f, 100.0f, 0.0f, 0.8f, false },
    { SNS_ITEM_EGG_CYAN, 6, -31, 290.0f, 100.0f, 0.0f, 0.8f, false },
    { SNS_ITEM_ICE_KEY, 0, 79, 0.0f, 0.0f, 45.0f, 1.0f, true },
};
constexpr s32 kSnsGhostAlpha = 0x50;

void SnowGlow_DrawSnsPage(Gfx** gfx, Mtx** mtx, s32 snsAlpha, s16* angles, BKModelBin* eggModel, BKModelBin* keyModel) {
    const f32 dt = time_getDelta();
    for (const auto& slot : kSnsPageSlots) {
        FrameInterpolation_RecordOpenChild("sgv_sns", (uintptr_t)slot.item);
        const f32 angle = mlNormalizeAngle((f32)angles[slot.angleSlot] + (f32)slot.spinRate * dt);
        angles[slot.angleSlot] = (s16)angle;

        viewport_backupState();
        f32 vpPos[3] = { slot.x, 0.0f, 1000.0f };
        f32 vpRot[3] = { 0.0f, 0.0f, 0.0f };
        viewport_setPosition_vec3f(vpPos);
        viewport_setRotation_vec3f(vpRot);
        viewport_update();
        viewport_setRenderViewportAndPerspectiveMatrix(gfx, mtx);

        f32 pos[3] = { 0.0f, 0.0f, 0.0f };
        f32 rot[3] = { 0.0f, angle, slot.rotZ };
        f32 offset[3] = { 0.0f, slot.yOffset, 0.0f };
        for (s32 j = 1; j < 7; j++) {
            modelRender_setAppendageVisibility(j, j == slot.item);
        }
        modelRender_setDepthMode(MODEL_RENDER_DEPTH_NONE);
        const bool collected = sns_get_item_state((enum StopNSwop_Item)slot.item, SNS_COLLECTED);
        modelRender_setAlpha(collected ? snsAlpha : MIN(snsAlpha, kSnsGhostAlpha));
        modelRender_draw(gfx, mtx, pos, rot, slot.scale, offset, slot.iceKey ? keyModel : eggModel);
        viewport_restoreState();
        viewport_setRenderViewportAndPerspectiveMatrix(gfx, mtx);
        FrameInterpolation_RecordCloseChild();
    }
}

void SnowGlow_EnableSnsPausePage() {
    REGISTER_LISTENER(OnPauseSnsItems, EVENT_PRIORITY_NORMAL,
                      [](IEvent* event) { *((OnPauseSnsItems*)event)->items = 1; });

    REGISTER_VB_SHOULD(VB_PAUSEMENU_SNS_DRAW, EVENT_PRIORITY_NORMAL, {
        if (!*should) {
            return;
        }
        Gfx** gfx = va_arg(args, Gfx**);
        Mtx** mtx = va_arg(args, Mtx**);
        const s32 snsAlpha = va_arg(args, s32);
        s16* angles = va_arg(args, s16*);
        BKModelBin* eggModel = va_arg(args, BKModelBin*);
        BKModelBin* keyModel = va_arg(args, BKModelBin*);
        *should = false;
        SnowGlow_DrawSnsPage(gfx, mtx, snsAlpha, angles, eggModel, keyModel);
    });

    // The hack draws the left joystick twice on this page, which only shows while it fades
    // REGISTER_LISTENER(OnPauseMenuDraw, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
    //     auto* ev = (OnPauseMenuDraw*)event;
    //     if (D_80383010.sns_alpha != 0) {
    //         gcpausemenu_drawSprite(ev->gfx, ev->mtx, ev->vtx, D_80383010.joystick_sprite, D_80383010.joystick_frame,
    //                                30.0f, 196.0f, 1, (u8)D_80383010.left_joystick_alpha);
    //     }
    // });
}

// -------------------------------------------------------------- Story dialogs

constexpr s32 kStoryMap = MAP_15_GV_WATER_PYRAMID;
constexpr s32 kStoryJiggies = 20; // FP's and MMM's
constexpr s32 kStoryCamera = 3;
constexpr f32 kStoryDialogDelay = 1.5f;

// Always set in this hack
constexpr enum file_progress_e kStoryFlags[] = {
    FILEPROG_16_STOOD_ON_JIGSAW_PODIUM,      FILEPROG_17_HAS_HAD_ENOUGH_JIGSAW_PIECES,
    FILEPROG_CF_HAS_ENTERED_FINAL_FIGHT,     FILEPROG_DF_CAN_REMOVE_ALL_PUZZLE_PIECES,
    FILEPROG_E0_CAN_PLACE_ALL_PUZZLE_PIECES,
};

constexpr ProximityDialogPage kLobbyDialog[] = {
    { { 200.0f, 268.0f, -335.0f }, 600.0f, 0xA7D, 0x8A, 0, 0, MUMBOTOKEN_10_CC_CHOMPA_BEHIND_CLANKERS_TAIL },
};
constexpr ProximityDialogPage kSnsMissingDialog[] = {
    { { 2150.0f, -3560.0f, -50.0f }, 300.0f, 0xA28, 0x8A, 0, 0x0001, -1 },
};
constexpr ProximityDialogPage kSnsCompleteDialog[] = {
    { { 2150.0f, -3560.0f, -50.0f }, 300.0f, 0xA13, 0x8A, 0, 0, MUMBOTOKEN_11_CC_ABOVE_LEVEL_ENTRANCE },
};
constexpr ProximityDialogMap kSnsMissingDialogs[] = {
    { MAP_77_GL_RBB_LOBBY, kLobbyDialog, ARRAY_COUNT(kLobbyDialog), nullptr },
    { MAP_5_TTC_BLUBBERS_SHIP, kSnsMissingDialog, ARRAY_COUNT(kSnsMissingDialog), nullptr },
};
constexpr ProximityDialogMap kSnsCompleteDialogs[] = {
    { MAP_77_GL_RBB_LOBBY, kLobbyDialog, ARRAY_COUNT(kLobbyDialog), nullptr },
    { MAP_5_TTC_BLUBBERS_SHIP, kSnsCompleteDialog, ARRAY_COUNT(kSnsCompleteDialog), nullptr },
};

bool sStoryMapEntered = false;
bool sStoryIntroShown = false;
bool sStoryJiggiesShown = false;
bool sStoryReleaseDue = false;

void SnowGlow_StoryMapDialog() {
    if (jiggyscore_leveltotal(LEVEL_5_FREEZEEZY_PEAK) + jiggyscore_leveltotal(LEVEL_A_MAD_MONSTER_MANSION) ==
        kStoryJiggies) {
        if (!fileProgressFlag_get(FILEPROG_38_RBB_OPEN) && !sStoryJiggiesShown) {
            sStoryJiggiesShown = true;
            func_80324DBC(kStoryDialogDelay, (enum asset_e)0xF59, 0, NULL, NULL, NULL, NULL);
        }
        return;
    }
    if (sStoryIntroShown) {
        func_80324DBC(kStoryDialogDelay, (enum asset_e)0xF5A, 0, NULL, NULL, NULL, NULL);
        return;
    }
    // The player is held until the dialog closes
    sStoryIntroShown = true;
    func_80324DBC(kStoryDialogDelay, (enum asset_e)0xF58, 0x2, NULL, NULL, NULL, NULL);
    func_80324E38(0.1f, 3);
    timed_setStaticCameraToNode(2.7f, kStoryCamera);
    timedFunc_set_0(3.3f, [] { sStoryReleaseDue = true; });
}

void SnowGlow_StoryUpdate() {
    if (getGameMode() != GAME_MODE_3_NORMAL) {
        return;
    }
    for (const auto flag : kStoryFlags) {
        if (!fileProgressFlag_get(flag)) {
            fileProgressFlag_set(flag, true);
        }
    }
    if (gcdialog_hasCurrentTextId()) {
        return;
    }
    if (sStoryReleaseDue) {
        sStoryReleaseDue = false;
        timed_exitStaticCamera(0.0f);
        func_80324E38(0.0f, 0);
    }
    if (gsworld_getMap() == kStoryMap && !sStoryMapEntered) {
        sStoryMapEntered = true;
        SnowGlow_StoryMapDialog();
    }
    if (SnowGlow_AllSnsCollected()) {
        ProximityDialogs_Run(kSnsCompleteDialogs, ARRAY_COUNT(kSnsCompleteDialogs));
    } else {
        ProximityDialogs_Run(kSnsMissingDialogs, ARRAY_COUNT(kSnsMissingDialogs));
    }
}

void SnowGlow_EnableStoryDialogs() {
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { SnowGlow_StoryUpdate(); });
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) { sStoryMapEntered = false; });
}

} // namespace

// Recycled unused 4th FF prize slot
extern "C" void SnowGlow_PrizeUpdate(Actor* thisx) {
    if (SnowGlow_AllSnsCollected()) {
        marker_despawn(thisx->marker);
    }
}

// Moggy's slot is reused with a replaced ASSET_44C
extern "C" Actor* SnowGlow_MoggyDraw(ActorMarker* marker, Gfx** gfx, Mtx** mtx, Vtx** vtx) {
    for (s32 i = 1; i < kMoggyAppendageEnd; i++) {
        modelRender_setAppendageVisibility(i, FALSE);
    }
    return sMoggyDraw(marker, gfx, mtx, vtx);
}

// These maps shrink the podium, so its standing check is adjusted to compensate
constexpr PodiumFloor kSnowGlowPodiumFloors[] = {
    { MAP_15_GV_WATER_PYRAMID, -240.0f },
};

void RegisterSnowGlowVillagePatches() {
    D_80394C70.update_func = SnowGlow_PrizeUpdate;
    sMoggyDraw = gChCubMoggy.draw_func;
    gChCubMoggy.draw_func = SnowGlow_MoggyDraw;

    TooieJiggyDance_ForceEnable();
    TooieJiggyDance_SetMapSuppression(kDanceSuppressedMaps, (s32)ARRAY_COUNT(kDanceSuppressedMaps));

    SnowGlow_EnablePauseMenu();
    SnowGlow_DisableLevelLoadResets();
    SnowGlow_EnableCutsceneSkips();
    SnowGlow_EnablePauseRowVisibility();
    SnowGlow_EnableDialogGates();
    HackShared_EnableDialogSuppression(kSnowGlowSuppressedDialogs);
    SnowGlow_EnableForcedJiggies();
    SnowGlow_EnableProgressCaps();
    SnowGlow_EnableLevelStateSlots();
    HackShared_EnableJiggyRelocation(kSnowGlowJiggyRelocations, kForceCollectedJiggies);
    SnowGlow_EnableHoneycombTotals();
    SnowGlow_RecolorSnsEggBursts();
    SnowGlow_EnableSnsEggPalettes();
    SnowGlow_EnableFileSnsItems();
    SnowGlow_EnableStopNSwop();
    SnowGlow_EnableSnsPausePage();
    SnowGlow_EnableStoryDialogs();
    SnowGlow_SuppressGobi2();
    CluckerCutscene_ForceSkip();
    SnowGlow_RepointSparkleSprite();
    HackShared_EnableAmbienceTable(kSnowGlowAmbience, SnowGlow_AmbienceUpdate);
    HackShared_EnableWarpMusicGroups(kSnowGlowMusicGroups);
    HackShared_EnableMumboReward();
    HackShared_EnableVoidOutKeepsLevel();
    HackShared_EnableForceAbilitiesUsed(kAllUsedAbilities);
    HackShared_EnablePodiumCheck(kSnowGlowPodiumFloors);
    NoteDoorNumbers_EnableComposer();
    RomhackConfig_OverrideHoneycombsPerWorld(6);
}
