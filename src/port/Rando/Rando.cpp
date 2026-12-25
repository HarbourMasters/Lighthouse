#include "Rando.h"
#include <libultraship/bridge/consolevariablebridge.h>
#include "MiscBehavior/MiscBehavior.h"

void Rando::Init() {
    CVarSetInteger(CVAR_RANDOMIZER_SETTING("Enable"), 0);

    Rando::MiscBehavior::InitFileSelectBehavior();
}
