#include "port/UI/LighthouseMenu.h"

namespace LighthouseGui {
using namespace UIWidgets;

void LighthouseMenu::AddMenuRando() {
    // Add Rando Menu
    AddMenuEntry("Rando", CVAR_SETTING("Menu.RandoSidebarSection"));

    // General
    WidgetPath path = { "Rando", "General", SECTION_COLUMN_1 };
    AddSidebarEntry("Rando", path.sidebarName, 1);

    AddWidget(path, "Enable Rando", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_RANDOMIZER_SETTING("Enable"))
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS, DISABLE_FOR_ROMHACK)
        .Options(CheckboxOptions().Tooltip("Enables Randomizer on the next new save file."));
}

} // namespace LighthouseGui
