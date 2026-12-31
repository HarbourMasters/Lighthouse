#include "Spots.h"

#include <algorithm>
#include <string>
#include <utility>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/Rando/RandoDialogs.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

namespace Rando {
struct Molehill {
    s32 bottlesId;
    RandoCheckId randoCheckId;
    s32 refresher;
};

// clang-format off
static const Molehill kMolehills[] = {
    { CH_SM_MOLE_ID_2_CAMERA_CONTROL,  RC_SM_MOLEHILL_CAMERA_CONTROL, ASSET_DF5_DIALOG_BOTTLES_CAMERA_CONTROL_REFRESHER },
    { CH_SM_MOLE_ID_3_DIVE,            RC_SM_MOLEHILL_DIVE,           ASSET_DFE_DIALOG_BOTTLES_DIVE_REFRESHER },
    { CH_SM_MOLE_ID_4_ATTACK_TUTORIAL, RC_SM_MOLEHILL_ATTACK,         ASSET_E00_DIALOG_BOTTLES_ATTACK_REFRESHER },
    { CH_SM_MOLE_ID_5_BEAK_BARGE,      RC_SM_MOLEHILL_BEAK_BARGE,     ASSET_E06_DIALOG_BOTTLES_BEAK_BARGE_REFRESHER },
    { CH_SM_MOLE_ID_6_JUMP_TUTORIAL,   RC_SM_MOLEHILL_JUMP,           ASSET_DFA_DIALOG_BOTTLES_JUMP_REFRESHER },
    { CH_SM_MOLE_ID_7_CLIMB,           RC_SM_MOLEHILL_CLIMB,          ASSET_E03_DIALOG_BOTTLES_CLIMB_REFRESHER },
    { CH_MOLE_ID_9_BEAK_BOMB,          RC_FP_MOLEHILL_BEAK_BOMB,      ASSET_C24_DIALOG_BEAKBOMB_REFRESHER },
    { CH_MOLE_ID_A_EGG_FIRING,         RC_MM_MOLEHILL_USE_EGGS,       ASSET_B4B_DIALOG_EGGS_REFRESHER },
    { CH_MOLE_ID_B_BEAK_BUSTER,        RC_MM_MOLEHILL_BEAK_BUSTER,    ASSET_B4C_DIALOG_BEAKBUSTER_REFRESHER },
    { CH_MOLE_ID_C_TALON_TROT,         RC_MM_MOLEHILL_TALON_TROT,     ASSET_B4A_DIALOG_TALON_TROT_REFRESHER },
    { CH_MOLE_ID_D_SHOCK_JUMP,         RC_TTC_MOLEHILL_SHOCK_JUMP,    ASSET_A23_DIALOG_SHOCKJUMP_REFRESHER },
    { CH_MOLE_ID_E_FLIGHT,             RC_TTC_MOLEHILL_FLIGHT,        ASSET_A22_DIALOG_FLY_REFRESHER },
    { CH_MOLE_ID_F_WONDERWING,         RC_CC_MOLEHILL_WONDERWING,     ASSET_D36_DIALOG_WONDERWING_REFRESHER },
    { CH_MOLE_ID_10_STILT_STRIDE,      RC_BGS_MOLEHILL_WADING_BOOTS,  ASSET_C89_DIALOG_WADING_BOOTS_REFRESHER },
    { CH_MOLE_ID_11_TURBO_TALON_TROT,  RC_GV_MOLEHILL_TURBO_TALON,    ASSET_A85_DIALOG_TURBOTRAINERS_REFRESHER },
};
// clang-format on

static const Molehill* GetMolehill(Actor* bottles) {
    const auto molehill = std::find_if(std::begin(kMolehills), std::end(kMolehills), [bottles](const Molehill& m) {
        return m.bottlesId == (s32)bottles->actorTypeSpecificField;
    });
    return molehill != std::end(kMolehills) && IsPlaced(molehill->randoCheckId) ? molehill : nullptr;
}

static RandoItemId GetOwnItem(RandoCheckId randoCheckId) {
    return StaticData::Checks[randoCheckId].randoItemId;
}

static s32 GetRefresher(RandoItemId move) {
    return std::find_if(std::begin(kMolehills), std::end(kMolehills),
                        [move](const Molehill& m) { return GetOwnItem(m.randoCheckId) == move; })
        ->refresher;
}

struct PadLine {
    s32 textId;
    const char* key;
    RandoItemId move;
};

static const PadLine kPadLines[] = {
    { ASSET_A24_DIALOG_JUMP_PAD_DISCOVERED, "shock_jump_pad", RI_MOLEHILL_SHOCK_JUMP },
    { ASSET_A25_DIALOG_FLY_DISC_DISCOVERED, "flight_pad", RI_MOLEHILL_FLIGHT },
};

static RandoCheckId sReplaced;
static bool sReplacedLesson;

// The check marker.c makes for the actor pads.
static bool CanUsePad(enum ability_e ability, enum volatile_flags_e seenFlag, s32 textId) {
    if (player_isAbilityUnlocked(ability)) {
        return true;
    }
    if (!volatileFlag_getAndSet(seenFlag, 1)) {
        gcdialog_showDialog(textId, 4, nullptr, nullptr, nullptr, nullptr);
    }
    return false;
}

static std::string GetReplacedLine(s32 textId) {
    const auto pad = std::find_if(std::begin(kPadLines), std::end(kPadLines),
                                  [textId](const PadLine& p) { return p.textId == textId; });
    if (pad != std::end(kPadLines)) {
        return RANDO_SAVE_OPTIONS[RO_SHUFFLE_MOLEHILLS] ? Dialogs::GetSharedLine(pad->key, pad->move) : "";
    }
    if (sReplaced == RC_UNKNOWN) {
        return "";
    }
    const s32 replaced =
        sReplacedLesson ? (s32)ASSET_E08_DIALOG_BOTTLES_FIND_ANOTHER_MOLEHILL : GetRefresher(GetOwnItem(sReplaced));
    if (textId != replaced) {
        return "";
    }
    const RandoCheckId molehill = std::exchange(sReplaced, RC_UNKNOWN);
    return Dialogs::GetSharedLineForCheck(sReplacedLesson ? "bottles_lesson" : "bottles_refresher", molehill);
}

static void RegisterMolehill_Init() {
    sReplaced = RC_UNKNOWN;

    COND_VB_SHOULD(VB_MOLEHILL_ABILITY_LEARNED, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const Molehill* molehill = GetMolehill(va_arg(args, Actor*));
        if (molehill == nullptr) {
            return;
        }
        *should = RANDO_SAVE_CHECKS[molehill->randoCheckId].eligible;
        const bool holdsOther = GetHeldItem(molehill->randoCheckId) != GetOwnItem(molehill->randoCheckId);
        sReplaced = *should && holdsOther ? molehill->randoCheckId : RC_UNKNOWN;
        sReplacedLesson = false;
    });

    COND_VB_SHOULD(VB_TEACH_MOLEHILL_ABILITY, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const Molehill* molehill = GetMolehill(va_arg(args, Actor*));
        s32* textId = va_arg(args, s32*);
        if (molehill == nullptr) {
            return;
        }
        const RandoItemId held = GetHeldItem(molehill->randoCheckId);
        sReplaced = RC_UNKNOWN;
        if (StaticData::Items[held].randoItemType != RITYPE_ABILITY) {
            *textId = ASSET_E08_DIALOG_BOTTLES_FIND_ANOTHER_MOLEHILL;
            sReplaced = molehill->randoCheckId;
            sReplacedLesson = true;
        } else if (held != GetOwnItem(molehill->randoCheckId)) {
            *textId = GetRefresher(held);
        } else if (*textId == -1) {
            *textId = molehill->refresher;
        }
        ItemQueue::SetCollected(molehill->randoCheckId, true);
        *should = false;
    });

    COND_VB_SHOULD(VB_GIVE_MOLEHILL_ITEMS, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (GetMolehill(va_arg(args, Actor*)) != nullptr) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_PLAY_MOLEHILL_PAD_SOUND, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (GetMolehill(va_arg(args, Actor*)) != nullptr) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_FLAG_ON_FLIGHT_PAD, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        *should =
            CanUsePad(ABILITY_9_FLIGHT, VOLATILE_FLAG_D_HAS_SEEN_FLIGHT_PAD, ASSET_A25_DIALOG_FLY_DISC_DISCOVERED);
    });

    COND_VB_SHOULD(VB_FLAG_ON_SPRING_PAD, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        *should =
            CanUsePad(ABILITY_D_SHOCK_JUMP, VOLATILE_FLAG_C_HAS_SEEN_SPRING_PAD, ASSET_A24_DIALOG_JUMP_PAD_DISCOVERED);
    });

    COND_VB_SHOULD(VB_SM_TUTORIAL_MOVES_LEARNED, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (GetMolehill(va_arg(args, Actor*)) != nullptr) {
            *should = true;
        }
    });

    COND_VB_SHOULD(VB_SM_ABILITIES_LEARNED, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (gsworld_getMap() != MAP_91_FILE_SELECT) {
            *should = true;
        } else if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_MOLEHILLS]) {
            *should = std::all_of(std::begin(kMolehills), std::end(kMolehills), [](const Molehill& molehill) {
                return molehill.bottlesId > CH_SM_MOLE_ID_7_CLIMB || !IsPlaced(molehill.randoCheckId) ||
                       RANDO_SAVE_CHECKS[molehill.randoCheckId].eligible;
            });
        }
    });

    COND_VB_SHOULD(VB_LAIR_BOTTLES_LEVEL_MOVES, EVENT_PRIORITY_NORMAL,
                   IS_RANDO &&
                       (RANDO_SAVE_OPTIONS[RO_SHUFFLE_MOLEHILLS] || RANDO_SAVE_OPTIONS[RO_SHUFFLE_WORLD_ENTRANCES]),
                   { *should = false; });

    COND_HOOK(OnDialogLoaded, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnDialogLoaded*)event;
        const std::string line = GetReplacedLine(ev->textId);
        if (!line.empty()) {
            Dialogs::UseDialog(ev, Dialogs::MakeSpokenDialog(Dialogs::kBottlesSpeaks, line));
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterMolehill_Init, { "IS_RANDO" });

} // namespace Rando
