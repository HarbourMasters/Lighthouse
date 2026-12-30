#include "LighthouseMenu.h"
#include "port/Engine.h"
#include "Notification.h"
#include "LighthouseInputEditorWindow.h"
#include "LighthouseModals.h"
#include "port/Network/Discord/DiscordRichPresence.h"
#include "port/ResourceHelpers.h"
#include "UIWidgets.hpp"
#include <spdlog/fmt/fmt.h>

#include "variables.h"

namespace LighthouseGui {

void LighthouseMenu::AddMenuNetwork() {
    // Add Network Menu
    AddMenuEntry("Network", CVAR_SETTING("Menu.NetworkSidebarSection"));
    WidgetPath path;

#ifdef USE_NETWORKING
    AddSidebarEntry("Network", "Anchor", 2);
#else
    path = { "Network", "Info", SECTION_COLUMN_1 };
    AddSidebarEntry("Network", path.sidebarName, 2);

    AddWidget(path,
              ICON_FA_EXCLAMATION_TRIANGLE " Anchor is unavailable because Lighthouse was compiled "
                                           "without network support (\"USE_NETWORKING\" build flag).",
              WIDGET_TEXT)
        .Options(UIWidgets::TextOptions().Color(UIWidgets::Colors::Orange));
#endif

#ifdef DISCORD_PRESENCE_SUPPORTED
    // Discord is reached over a local socket, so this needs no network support
    path = { "Network", "Discord", SECTION_COLUMN_1 };
    AddSidebarEntry("Network", path.sidebarName, 2);

    AddWidget(path, "Discord Rich Presence", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_DISCORD_PRESENCE)
        .RaceDisable(false)
        .Options(UIWidgets::CheckboxOptions()
                     .Tooltip("Shows what you're playing on your Discord profile.")
                     .DefaultValue(true));

    static const struct {
        const char* name;
        const char* cVar;
        const char* tooltip;
        const char* needs = nullptr; // the setting this one is part of
    } kDiscordShows[] = {
        { "Show Location", CVAR_DISCORD_SHOW_LOCATION,
          "The level you're in, or the title screen or file select. A romhack's name comes first." },
        { "Show Area", CVAR_DISCORD_SHOW_AREA,
          "The part of the level you're in, like Ticker's Tower. A romhack only shows its level.",
          CVAR_DISCORD_SHOW_LOCATION },
        { "Show Collectibles", CVAR_DISCORD_SHOW_COLLECTIBLES, "The level's notes, jiggies and Mumbo tokens." },
        { "Show Anchor Players", CVAR_DISCORD_SHOW_ANCHOR_PLAYERS, "The number of players in your Anchor room." },
        { "Show Elapsed Time", CVAR_DISCORD_SHOW_ELAPSED_TIME, "How long you've been playing." },
    };
    for (const auto& show : kDiscordShows) {
        AddWidget(path, show.name, WIDGET_CVAR_CHECKBOX)
            .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
            .CVar(show.cVar)
            .RaceDisable(false)
            .PreFunc([needs = show.needs](WidgetInfo& info) {
                if (!CVarGetInteger(CVAR_DISCORD_PRESENCE, 1)) {
                    info.options->disabled = true;
                    info.options->disabledTooltip = "Discord Rich Presence is off";
                } else if (needs != nullptr && !CVarGetInteger(needs, 1)) {
                    info.options->disabled = true;
                    info.options->disabledTooltip = "Show Location is off";
                }
            })
            .Options(UIWidgets::CheckboxOptions().Tooltip(show.tooltip).DefaultValue(true));
    }
#endif
}

} // namespace LighthouseGui
