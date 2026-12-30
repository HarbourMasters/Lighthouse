#include <bitset>
#include <iterator>
#include <string>

#include <libultraship/bridge/consolevariablebridge.h>
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Rando.h"
#include "port/ShipInit.hpp"
#include "port/UI/cvar_prefixes.h"

#include "functions.h"

namespace Rando {
static constexpr enum item_e kConsumables[] = { ITEM_D_EGGS, ITEM_F_RED_FEATHER, ITEM_10_GOLD_FEATHER };

static constexpr enum file_progress_e kSeenAtStart[] = {
    FILEPROG_3_MUSIC_NOTE_TEXT,
    FILEPROG_4_MUMBO_TOKEN_TEXT,
    FILEPROG_5_BLUE_EGG_TEXT,
    FILEPROG_6_RED_FEATHER_TEXT,
    FILEPROG_7_GOLD_FEATHER_TEXT,
    FILEPROG_8_ORANGE_TEXT,
    FILEPROG_9_GOLD_BULLION_TEXT,
    FILEPROG_A_HONEYCOMB_TEXT,
    FILEPROG_B_EMPTY_HONEYCOMB_TEXT,
    FILEPROG_C_EXTRA_LIFE_TEXT,
    FILEPROG_D_BEEHIVE_TEXT,
    FILEPROG_E_JINJO_TEXT,
    FILEPROG_F_HAS_TOUCHED_PIRANHA_WATER,
    FILEPROG_10_HAS_TOUCHED_SAND_EEL_SAND,
    FILEPROG_11_HAS_MET_MUMBO,
    FILEPROG_12_HAS_TRANSFORMED_BEFORE,
    FILEPROG_14_HAS_TOUCHED_FP_ICY_WATER,
    FILEPROG_16_STOOD_ON_JIGSAW_PODIUM,
    FILEPROG_17_HAS_HAD_ENOUGH_JIGSAW_PIECES,
    FILEPROG_1B_MET_YELLOW_FLIBBITS,
    FILEPROG_1D_MMM_DINNING_ROOM_CUTSCENE,
    FILEPROG_55_FF_BK_SQUARE_INSTRUCTIONS,
    FILEPROG_56_FF_PICTURE_SQUARE_INSTRUCTIONS,
    FILEPROG_57_FF_MUSIC_SQUARE_INSTRUCTIONS,
    FILEPROG_58_FF_MINIGAME_SQUARE_INSTRUCTIONS,
    FILEPROG_59_FF_GRUNTY_SQUARE_INSTRUCTIONS,
    FILEPROG_5A_FF_DEATH_SQUARE_INSTRUCTIONS,
    FILEPROG_5B_FF_JOKER_SQUARE_INSTRUCTIONS,
    FILEPROG_82_MET_TWINKLIES,
    FILEPROG_83_MAGIC_GET_WEAK_TEXT,
    FILEPROG_84_MAGIC_ALL_GONE_TEXT,
    FILEPROG_86_HAS_TOUCHED_MMM_THORN_HEDGE,
    FILEPROG_88_TRIED_LOGGO_AS_BEAR,
    FILEPROG_8F_MET_BEE_INFESTED_BEEHIVE,
    FILEPROG_96_MET_BRENTILDA,
    FILEPROG_97_ENTERED_LAIR_TEXT,
    FILEPROG_98_EXITED_LEVEL_TEXT,
    FILEPROG_99_PAST_50_NOTE_DOOR_TEXT,
    FILEPROG_A7_NEAR_PUZZLE_PODIUM_TEXT,
    FILEPROG_A8_HAS_DIED,
    FILEPROG_AB_SWIM_OILY_WATER,
    FILEPROG_AC_DIVE_OILY_WATER,
    FILEPROG_BA_HAS_SEEN_TREX_TEXT,
    FILEPROG_BD_ENTER_LAIR_CUTSCENE,
    FILEPROG_C1_BADDIES_ESCAPE_TEXT,
    FILEPROG_DC_HAS_HAD_ENOUGH_TOKENS_BEFORE,
    FILEPROG_DD_HAS_TOUCHED_CCW_ICY_WATER,
    FILEPROG_DE_USED_ALL_YOUR_PUZZLE_PIECES,
    FILEPROG_DF_CAN_REMOVE_ALL_PUZZLE_PIECES,
    FILEPROG_E0_CAN_PLACE_ALL_PUZZLE_PIECES,
    FILEPROG_F3_MET_DINGPOT,
};

static constexpr enum ability_used_e kUsedAtStart[] = {
    ABILITY_USED_3_SWIM, ABILITY_USED_4_CLIMB, ABILITY_USED_5_BEAK_BARGE, ABILITY_USED_6_SLIDE, ABILITY_USED_8_FLY,
};

static void RegisterNewFile_Init() {
    COND_HOOK(OnNewGame, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        const auto abilities = Logic::GetStartState(*SaveData()).abilities;
        for (s32 ability = 0; ability <= ABILITY_13_1ST_NOTEDOOR; ability++) {
            if (abilities[ability]) {
                player_unlockAbility((enum ability_e)ability);
            }
        }
        for (size_t i = 0; i < std::size(kConsumables); i++) {
            if (RANDO_SAVE_OPTIONS[RO_STARTING_CONSUMABLES] >> i & 1) {
                item_setMaxCount(kConsumables[i]);
            }
        }
        for (const enum file_progress_e flag : kSeenAtStart) {
            fileProgressFlag_set(flag, true);
        }
        for (const enum ability_used_e move : kUsedAtStart) {
            ability_setUsed(move);
        }
        if (CVarGetInteger(CVAR_ENHANCEMENT("Gameplay.SkipSMTutorial"), 0)) {
            const std::bitset<RC_MAX> inReach = Logic::GetStartChecks(*SaveData(), LEVEL_B_SPIRAL_MOUNTAIN);
            for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
                if (inReach[id]) {
                    ItemQueue::AdoptCheck((RandoCheckId)id, true);
                }
            }
        }
    });

    COND_VB_SHOULD(VB_FF_PATTERN_ROLL, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        fileProgressFlag_setN(FILEPROG_D3_FF_PATTERN, Hash(std::string(SaveData()->seed) + " furnace fun") & 0xFF, 8);
        *should = false;
    });
}

static RegisterShipInitFunc initFunc(RegisterNewFile_Init, { "IS_RANDO" });

} // namespace Rando
