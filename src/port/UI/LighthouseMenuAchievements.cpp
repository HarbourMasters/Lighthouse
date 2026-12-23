#include "LighthouseMenu.h"
#include "port/RetroAchievements/Menu.h"

namespace LighthouseGui {

void LighthouseMenu::AddMenuAchievements() {
#ifndef USE_RETROACHIEVEMENTS
    AddMenuEntry("Achievements", CVAR_SETTING("Menu.AchievementsSidebarSection"));
    WidgetPath path = { "Achievements", "Info", SECTION_COLUMN_1 };
    AddSidebarEntry("Achievements", path.sidebarName, 2);

    AddWidget(path,
              ICON_FA_EXCLAMATION_TRIANGLE " RetroAchievements is unavailable because Lighthouse was compiled without "
                                           "retroachievements (\"USE_RETROACHIEVEMENTS\" build flag).",
              WIDGET_TEXT)
        .Options(UIWidgets::TextOptions().Color(UIWidgets::Colors::Orange));
#else
    RetroAchievements::Menu::Register();
    // Keeps the core's pages usable while the mode locks the rest of the menu.
    ForEachWidget([](const std::string& menu, WidgetInfo& widget) {
        if (menu == "Achievements") {
            widget.OverrideFor(SAFE_FOR_RETROACHIEVEMENTS);
        }
    });
#endif
}

} // namespace LighthouseGui
