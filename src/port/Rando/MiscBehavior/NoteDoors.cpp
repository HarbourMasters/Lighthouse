#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Patches/Patches.h"
#include "port/Rando/Rando.h"
#include "port/ShipInit.hpp"

#include "functions.h"

namespace Rando {
constexpr s32 kFirstNoteDoorText = 0xF74;

static void RegisterNoteDoors_Init() {
    const bool isShuffled = IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_NOTE_DOORS];
    NoteDoorNumbers_SetCosts(isShuffled ? SaveData()->noteDoors : nullptr, isShuffled ? RANDO_NOTE_DOORS : 0);

    COND_VB_SHOULD(VB_REFUSE_DIALOG, EVENT_PRIORITY_NORMAL, isShuffled, {
        if (va_arg(args, s32) == kFirstNoteDoorText) {
            *should = true;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterNoteDoors_Init, { "IS_RANDO" });

} // namespace Rando
