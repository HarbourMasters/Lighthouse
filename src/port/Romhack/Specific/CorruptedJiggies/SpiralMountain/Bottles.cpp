#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"

void player_walkToPosition(f32 position[3], f32 speed, void (*callback)(ActorMarker*), ActorMarker* marker);
void __chSmBottles_setState(Actor* self, s32 next_state);
void __chSmBottles_textCallback(ActorMarker* marker, enum asset_e text_id, s32 arg2);
}

namespace {

constexpr s32 kBottlesTalkedFlag = 0x1E; // file flag
constexpr s32 kBottlesStateIdle = 1;
constexpr s32 kBottlesStateDuck = 2;
constexpr s32 kBottlesStateLeave = 4;
constexpr s32 kBottlesStateTalk = 5;

f32 sBottlesWalkTo[3] = { 3891.0f, -171.0f, 7403.0f };

void Bottles_Reached(ActorMarker* marker) {
    func_8028F94C(2, marker_getActor(marker)->position);
    bs_setState(BS_73_UNKNOWN);
}

// Vanilla's text callback, but the intro ends the talk
void Bottles_Text(Actor* bottles, s32 textId, s32 arg2) {
    if (!mapSpecificFlags_get(SM_SPECIFIC_FLAG_3_ALL_SM_ABILITIES_LEARNED) &&
        chmole_learnedAllSpiralMountainAbilities()) {
        mapSpecificFlags_set(SM_SPECIFIC_FLAG_3_ALL_SM_ABILITIES_LEARNED, true);
        __chSmBottles_textCallback(bottles->marker, ASSET_E12_DIALOG_BOTTLES_LEARNED_TUTORIAL_MOVES, arg2);
        return;
    }
    if (textId != ASSET_E1F_DIALOG_BOTTLES_TUTORIAL_OFFER && textId != ASSET_E1D_DIALOG_BOTTLES_TUTORIAL_OFFER_WAIT) {
        timed_exitStaticCamera(0.0f);
    }
    switch (textId) {
        case ASSET_D38_DIALOG_BOTTLES_ALL_MOVES_LEARNED:
            break;
        case ASSET_E1F_DIALOG_BOTTLES_TUTORIAL_OFFER:
            bottles->unk38_0 = true;
            break;
        case ASSET_E1D_DIALOG_BOTTLES_TUTORIAL_OFFER_WAIT:
            bottles->has_met_before = false;
            bottles->lifetime_value = 0.0f;
            break;
        case ASSET_DF6_DIALOG_BOTTLES_HIGH_JUMP_LEARN:
        case ASSET_DFF_DIALOG_BOTTLES_CLAW_SWIPE_LEARN:
            func_8028F918(0);
            break;
        case ASSET_DF3_DIALOG_BOTTLES_INTRODUCTION:
        case ASSET_E09_DIALOG_BOTTLES_SKIPPED_TUTORIAL:
        case ASSET_E12_DIALOG_BOTTLES_LEARNED_TUTORIAL_MOVES:
            __chSmBottles_setState(bottles, kBottlesStateLeave);
            break;
        default:
            if (bottles->state != kBottlesStateTalk) {
                gcdialog_showDialog(ASSET_D38_DIALOG_BOTTLES_ALL_MOVES_LEARNED, 0x4, NULL, NULL, NULL, NULL);
            }
            __chSmBottles_setState(bottles,
                                   bottles->state == kBottlesStateTalk ? kBottlesStateIdle : kBottlesStateLeave);
            break;
    }
}

} // namespace

// Every talk walks the player to Bottles first, and having talked to him is kept per save file
void CorruptedJiggies_EnableBottles() {
    REGISTER_VB_SHOULD(VB_SM_BOTTLES_TALKED, EVENT_PRIORITY_NORMAL,
                       { *should = CorruptedJiggies_GetFileFlag(kBottlesTalkedFlag); });
    REGISTER_VB_SHOULD(VB_SM_BOTTLES_SET_TALKED, EVENT_PRIORITY_NORMAL, {
        CorruptedJiggies_SetFileFlag(kBottlesTalkedFlag, true);
        *should = false;
    });

    REGISTER_VB_SHOULD(VB_SM_BOTTLES_INTRO_CAMERA, EVENT_PRIORITY_NORMAL, {
        timed_setStaticCameraToNode(0.0f, 1);
        *should = false;
    });

    REGISTER_VB_SHOULD(VB_SM_BOTTLES_LOCK_PLAYER, EVENT_PRIORITY_NORMAL, {
        Actor* bottles = va_arg(args, Actor*);
        player_walkToPosition(sBottlesWalkTo, 1.0f, Bottles_Reached, bottles->marker);
        *should = false;
    });

    // B makes Bottles duck instead of talk
    // The hold check's radius is 5, not 150: the patch that drops the talk leaves that call's argument in the register
    REGISTER_VB_SHOULD(VB_SM_BOTTLES_B_PRESS_TALK, EVENT_PRIORITY_NORMAL, {
        Actor* bottles = va_arg(args, Actor*);
        const s32 moveKnown = va_arg(args, s32);
        if (subaddie_playerIsWithinSphereAndActive(bottles, 5) && !moveKnown) {
            func_8028F45C(9, bottles->position);
        }
        __chSmBottles_setState(bottles, kBottlesStateDuck);
        *should = false;
    });

    REGISTER_VB_SHOULD(VB_RUN_BOTTLES_TEXT_CALLBACK, EVENT_PRIORITY_NORMAL, {
        Actor* bottles = va_arg(args, Actor*);
        const s32 textId = va_arg(args, s32);
        const s32 arg2 = va_arg(args, s32);
        Bottles_Text(bottles, textId, arg2);
        *should = false;
    });
}
