#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

// Clanker isn't in this hack; he neither draws nor creaks
void CorruptedJiggies_EnableHabuForest() {
    REGISTER_VB_SHOULD(VB_CLANKER_CREAK_SFX, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_VB_SHOULD(VB_CLANKER_DRAW, EVENT_PRIORITY_NORMAL, { *should = false; });
}
