#include <libultraship/bridge.h>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core1/sns.h"
#include "core2/spawnqueue.h"
#include "core2/timedfunc.h"

void func_8031CB50(enum map_e map, s32 exit, s32 transition);
}

// Stop 'N' Swop's eggs are Gruntycoins in this hack, one in each level, kept in file flags
// All ten open Spiral Mountain's portal, and the key ends the game
namespace {

constexpr s32 kItemFlag = 0xD; // items 1 to 11 are file flags 0xE to 0x18
constexpr s32 kItemCount = 0xC;
constexpr s32 kFirstEggFlag = 0xE;
constexpr s32 kEggCount = 10;
constexpr s32 kLevelEggFlags[] = { -1, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x17, 0x13, 0x16, 0x15, 0x14 };

// Map 0x2A explains the eggs
constexpr s32 kEggRoom = MAP_2A_MMM_FEATHER_ROOM;

// Play flags
constexpr s32 kHintShown = 0xC;
constexpr s32 kRevealQueued = 0x10;

constexpr s32 kAllEggsText = 0xE3A;
constexpr s32 kHintText = 0xADA;

bool sKeyEndingDue = false;
bool sKeyTextShown = false; // since the pickup

s32 StopNSwop_LevelEggFlag() {
    const s32 level = level_get();
    return (level > 0 && level < (s32)std::size(kLevelEggFlags)) ? kLevelEggFlags[level] : -1;
}

void StopNSwop_ShowText(uintptr_t textId, uintptr_t hackFlags) {
    CorruptedJiggies_ShowDialog((s32)textId, (s32)hackFlags);
}

void StopNSwop_Hint() {
    if (gcdialog_hasCurrentTextId()) {
        timedFunc_set_0(1.0f, StopNSwop_Hint);
        return;
    }
    CorruptedJiggies_ShowDialog(kHintText, 0xA);
}

// Once the key's text has shown and gone: THE END, then the title room
void StopNSwop_KeyEnding() {
    sKeyTextShown = sKeyTextShown || gcdialog_getCurrentTextId() == ASSET_DB5_DIALOG_ICE_KEY_TEXT;
    if (!sKeyTextShown || gcdialog_hasCurrentTextId()) {
        timedFunc_set_0(0.5f, StopNSwop_KeyEnding);
        return;
    }
    spawnQueue_actor_s32(ACTOR_19C_MODEL_THE_END_SIGN, 0, 0, 0);
    timedFunc_set_0(4.0f, [] { func_8031CB50((enum map_e)kTitleRoom, 1, 0); });
}

// Once map 0x2A is seen: a hint while eggs are missing, and the portal scene when all are in
void StopNSwop_RewardTick() {
    if (!CorruptedJiggies_InPlay()) {
        return;
    }
    if (gsworld_getMap() != kEggRoom && !gcdialog_hasCurrentTextId() && CorruptedJiggies_GetFileFlag(kEggRoomFlag)) {
        if (CorruptedJiggies_CountGruntycoins() < kEggCount) {
            if (!CorruptedJiggies_GetPlayFlag(kHintShown)) {
                CorruptedJiggies_SetPlayFlag(kHintShown, true);
                timedFunc_set_0(2.5f, StopNSwop_Hint);
            }
        } else if (!CorruptedJiggies_GetPlayFlag(kRevealPlayed) && !CorruptedJiggies_GetPlayFlag(kRevealQueued)) {
            CorruptedJiggies_SetPlayFlag(kRevealQueued, true);
            timedFunc_set_0((CorruptedJiggies_FramesSinceMapLoad() < 60) ? 2.5f : 1.5f,
                            [] { CorruptedJiggies_SetPlayFlag(kRevealWanted, true); });
        }
    }
    // Only the pickup starts the ending; a file that already holds the key plays on
    if (sKeyEndingDue) {
        sKeyEndingDue = false;
        CorruptedJiggies_LockPlayer(true);
        StopNSwop_KeyEnding();
    }
}

} // namespace

s32 CorruptedJiggies_CountGruntycoins() {
    s32 count = 0;
    for (s32 i = 0; i < kEggCount; i++) {
        count += CorruptedJiggies_GetFileFlag(kFirstEggFlag + i);
    }
    return count;
}

void CorruptedJiggies_EnableStopNSwop() {
    REGISTER_LISTENER(OnSnSItemState, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnSnSItemState*)event;
        if (ev->snsItem <= 0 || ev->snsItem >= kItemCount) {
            ev->result = false;
        } else {
            ev->result = ev->set == SNS_UNLOCKED || CorruptedJiggies_GetFileFlag(kItemFlag + ev->snsItem);
        }
        event->Cancelled = true;
    });

    REGISTER_VB_SHOULD(VB_SNS_SET_ITEM_STATE, EVENT_PRIORITY_NORMAL, {
        const s32 item = va_arg(args, s32);
        const s32 set = va_arg(args, s32);
        const s32 state = va_arg(args, s32);
        if (set == SNS_COLLECTED && item > 0 && item < kItemCount) {
            CorruptedJiggies_SetFileFlag(kItemFlag + item, state);
        }
        *should = false;
    });

    // Every item is unlocked, and vanilla changes the music once one is
    REGISTER_VB_SHOULD(VB_SNS_MUSIC_UNLOCKED, EVENT_PRIORITY_NORMAL, { *should = false; });

    // An egg belongs to its level, not its map
    REGISTER_VB_SHOULD(VB_RUN_SNS_MAP_CHECK, EVENT_PRIORITY_NORMAL, {
        const s32 site = va_arg(args, s32);
        Actor* egg = va_arg(args, Actor*);
        const s32 flag = StopNSwop_LevelEggFlag();
        *should = false;
        if (flag < 0) {
            return;
        }
        if (site == SNS_MAP_CHECK_PICKUP) {
            CorruptedJiggies_SetFileFlag(flag, true);
        } else if (CorruptedJiggies_GetFileFlag(flag)) {
            marker_despawn(egg->marker);
        }
    });

    REGISTER_VB_SHOULD(VB_ICE_KEY_COLLECTED, EVENT_PRIORITY_NORMAL,
                       { *should = CorruptedJiggies_GetFileFlag(kKeyFlag); });
    REGISTER_VB_SHOULD(VB_ICE_KEY_PICKUP_COLLECT, EVENT_PRIORITY_NORMAL, {
        CorruptedJiggies_SetFileFlag(kKeyFlag, true);
        sKeyEndingDue = true;
        sKeyTextShown = false;
        *should = false;
    });

    // Until map 0x2A is seen, the first two eggs and the tenth get a line
    REGISTER_VB_SHOULD(VB_SNS_EGG_PICKUP_DIALOG, EVENT_PRIORITY_NORMAL, {
        *should = false;
        if (CorruptedJiggies_GetFileFlag(kEggRoomFlag)) {
            return;
        }
        const s32 eggs = CorruptedJiggies_CountGruntycoins();
        if (eggs == 1 || eggs == 2) {
            timedFunc_set_2(2.5f, StopNSwop_ShowText, ASSET_DB3_DIALOG_SNS_EGG_1_TEXT + eggs - 1, 0);
        } else if (eggs == kEggCount) {
            timedFunc_set_2(2.5f, StopNSwop_ShowText, kAllEggsText, 0xA);
        }
    });

    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_NORMAL, [](IEvent*) { StopNSwop_RewardTick(); });
}
