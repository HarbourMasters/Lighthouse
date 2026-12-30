#include "port/UI/LighthouseMenu.h"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <utility>

#include <spdlog/fmt/fmt.h>
#include "port/Rando/Spoiler/Spoiler.h"
#include "port/Rando/StaticData/StaticData.h"

extern "C" {
#include "core2/abilityprogress.h"
}

namespace LighthouseGui {
using namespace UIWidgets;

static const std::vector<std::pair<int32_t, const char*>> kGameModeLabels = {
    { RO_GAME_MODE_STANDARD, "Standard" },
    { RO_GAME_MODE_STOP_N_SWOP_HUNT, "Stop 'N' Swop Hunt" },
};

static const std::vector<std::pair<int32_t, const char*>> kLogicLabels = {
    { RO_LOGIC_GLITCHLESS, "Glitchless" },
    { RO_LOGIC_NO_LOGIC, "No Logic" },
};

static const std::vector<std::pair<int32_t, const char*>> kMolehillLabels = {
    { RO_MOLEHILLS_OFF, "Off" },
    { RO_MOLEHILLS_ANYWHERE, "Anywhere" },
    { RO_MOLEHILLS_BETWEEN_MOLEHILLS, "Between Molehills" },
};

static constexpr int32_t kNoteBundleSizes[] = { 1, 10, 20 };
static const std::vector<const char*> kNoteBundleLabels = { "Off", "10 Notes", "20 Notes" };

static const std::pair<enum ability_e, const char*> kStartingAbilities[] = {
    { ABILITY_0_BARGE, "Beak Barge" },
    { ABILITY_1_BEAK_BOMB, "Beak Bomb" },
    { ABILITY_2_BEAK_BUSTER, "Beak Buster" },
    { ABILITY_4_CLAW_SWIPE, "Claw Swipe" },
    { ABILITY_5_CLIMB, "Climb" },
    { ABILITY_6_EGGS, "Eggs" },
    { ABILITY_7_FEATHERY_FLAP, "Feathery Flap" },
    { ABILITY_8_FLAP_FLIP, "Flap Flip" },
    { ABILITY_9_FLIGHT, "Flight" },
    { ABILITY_B_RATATAT_RAP, "Rat-a-tat Rap" },
    { ABILITY_C_ROLL, "Roll" },
    { ABILITY_D_SHOCK_JUMP, "Shock Jump" },
    { ABILITY_E_WADING_BOOTS, "Wading Boots" },
    { ABILITY_F_DIVE, "Dive" },
    { ABILITY_10_TALON_TROT, "Talon Trot" },
    { ABILITY_11_TURBO_TALON, "Turbo Talon" },
    { ABILITY_12_WONDERWING, "Wonderwing" },
};

static const char* const kStartingConsumables[] = { "Blue Eggs", "Red Feathers", "Gold Feathers" };

static void SetMask(const char* cvar, int32_t mask) {
    CVarSetInteger(cvar, mask);
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
}

static void DrawBit(const char* label, const char* cvar, int32_t bit, const std::string& tooltip) {
    const int32_t mask = CVarGetInteger(cvar, 0);
    bool isOn = mask >> bit & 1;
    if (Checkbox(label, &isOn, CheckboxOptions().Color(WIDGET_COLOR).Tooltip(tooltip.c_str()))) {
        SetMask(cvar, isOn ? mask | 1 << bit : mask & ~(1 << bit));
    }
}

static void DrawAllButtons(const char* cvar, int32_t all) {
    ImGui::PushID(cvar);
    if (Button("Enable All",
               ButtonOptions().Color(Colors::Green).Size(ImVec2(ImGui::GetContentRegionAvail().x * 0.5f, 0)))) {
        SetMask(cvar, all);
    }
    ImGui::SameLine();
    if (Button("Disable All", ButtonOptions().Color(Colors::Red))) {
        SetMask(cvar, 0);
    }
    ImGui::PopID();
}

void LighthouseMenu::AddMenuRando() {
    Rando::Spoiler::RefreshFiles();

    // Add Rando Menu
    AddMenuEntry("Rando", CVAR_SETTING("Menu.RandoSidebarSection"));

    // General
    WidgetPath path = { "Rando", "General", SECTION_COLUMN_1 };
    AddSidebarEntry("Rando", path.sidebarName, 1);

    AddWidget(path, "Enable Rando", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_RANDOMIZER_SETTING("Enable"))
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS, DISABLE_FOR_ROMHACK)
        .Options(CheckboxOptions().Tooltip("Enables Randomizer on the next new save file."));
    AddWidget(path, "Seed", WIDGET_CUSTOM).OverrideFor(SAFE_FOR_RETROACHIEVEMENTS).CustomFunction([](WidgetInfo& info) {
        CVarInputString("Seed", CVAR_RANDOMIZER_SETTING("InputSeed"),
                        InputOptions()
                            .Color(WIDGET_COLOR)
                            .PlaceholderText("Random")
                            .Tooltip("Leave empty for a random seed. Up to 31 letters, numbers, spaces, - and _."));
    });
    AddWidget(path, "Game Mode", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_GAME_MODE].cvar)
        .Options(ComboboxOptions()
                     .ComboMap(kGameModeLabels)
                     .DefaultIndex(RO_GAME_MODE_STANDARD)
                     .Tooltip("Standard is won by defeating Gruntilda.\n"
                              "In Stop 'N' Swop Hunt the game ends when all of the SNS items are found."));
    AddWidget(path, "Logic", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_LOGIC].cvar)
        .Options(ComboboxOptions()
                     .ComboMap(kLogicLabels)
                     .DefaultIndex(RO_LOGIC_GLITCHLESS)
                     .Tooltip("Glitchless places items so that every seed can be finished without glitches.\n"
                              "No Logic places items anywhere, so a seed may be impossible to finish."));
    AddWidget(path, "Load Existing Spoiler Log", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_RANDOMIZER_SETTING("UseExistingLog"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip("Uses a Spoiler Log in the randomizer folder."));
    AddWidget(path, "Available Spoiler Logs", WIDGET_CUSTOM)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CustomFunction([](WidgetInfo& info) {
            const std::vector<std::string>& files = Rando::Spoiler::GetFiles();
            const std::string picked = CVarGetString(CVAR_RANDOMIZER_SETTING("SpoilerFile"), "");
            int32_t index = (int32_t)(std::find(files.begin(), files.end(), picked) - files.begin());
            ImGui::BeginDisabled(!CVarGetInteger(CVAR_RANDOMIZER_SETTING("UseExistingLog"), 0));
            if (Combobox("Spoiler Log", &index, files, ComboboxOptions().Color(WIDGET_COLOR)) &&
                index < (int32_t)files.size()) {
                CVarSetString(CVAR_RANDOMIZER_SETTING("SpoilerFile"), files[index].c_str());
                Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            }
            if (Button("Refresh", ButtonOptions().Color(WIDGET_COLOR).Tooltip("Refreshes the list of Spoiler Logs."))) {
                Rando::Spoiler::RefreshFiles();
            }
            ImGui::EndDisabled();
        });
    AddWidget(path, "Send Collection Notifications", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_RANDOMIZER_SETTING("RandoNotifications"))
        .Options(CheckboxOptions()
                     .Tooltip("Sends notifications when you or a teammate collects a Rando Item.")
                     .DefaultValue(true));

    // Shuffle Options
    path = { "Rando", "Shuffle Options", SECTION_COLUMN_1 };
    AddSidebarEntry("Rando", path.sidebarName, 2);

    AddWidget(path, "Collectibles", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Shuffle Empty Honeycombs", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_EMPTY_HONEYCOMBS].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles Empty Honeycombs into the Pool."));
    AddWidget(path, "Shuffle Jiggies", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_JIGGIES].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles Jiggies into the Pool."));
    AddWidget(path, "Shuffle Jinjos", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_JINJOS].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles Jinjos into the Pool."));
    AddWidget(path, "Shuffle Mumbo Tokens", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_MUMBO_TOKENS].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles Mumbo Tokens into the Pool."));
    AddWidget(path, "Shuffle Music Notes", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_MUSIC_NOTES].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles Music Notes into the Pool."));
    AddWidget(path, "Note Bundle Size", WIDGET_CUSTOM)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .PreFunc([](WidgetInfo& info) {
            info.isHidden = !CVarGetInteger(Rando::StaticData::Options[RO_SHUFFLE_MUSIC_NOTES].cvar, RO_GENERIC_OFF);
        })
        .CustomFunction([](WidgetInfo& info) {
            const char* cvar = Rando::StaticData::Options[RO_NOTE_BUNDLE_SIZE].cvar;
            const auto size =
                std::find(std::begin(kNoteBundleSizes), std::end(kNoteBundleSizes), CVarGetInteger(cvar, 1));
            int32_t index = size != std::end(kNoteBundleSizes) ? (int32_t)(size - std::begin(kNoteBundleSizes)) : 0;
            if (Combobox("Note Bundle Size", &index, kNoteBundleLabels,
                         ComboboxOptions()
                             .Color(WIDGET_COLOR)
                             .Tooltip("How many notes each shuffled note is worth. The spare note spots hold Blue "
                                      "Eggs and Honeycombs."))) {
                CVarSetInteger(cvar, kNoteBundleSizes[index]);
                Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            }
        });
    AddWidget(path, "Shuffle Stop 'N' Swop", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_STOP_N_SWOP].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles the Stop 'N' Swop eggs and the ice key into the Pool."));

    AddWidget(path, "Abilities", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Shuffle Cheato's Rewards", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_CHEATO_REWARDS].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles Cheato's three codes into the Pool. Each Cheato gives what his "
                                           "spot holds, and a code works at the sandcastle once you own it."));
    AddWidget(path, "Shuffle Transformations", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_TRANSFORMATIONS].cvar)
        .Options(
            CheckboxOptions().Tooltip("Shuffles Mumbo's five transformations into the Pool. Mumbo accepts tokens for "
                                      "a reward, and then will transform you if you own the transformation."));
    AddWidget(path, "Shuffle Molehills", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_MOLEHILLS].cvar)
        .Options(ComboboxOptions()
                     .ComboMap(kMolehillLabels)
                     .DefaultIndex(RO_MOLEHILLS_OFF)
                     .Tooltip("Anywhere shuffles the moves Bottles teaches into the Pool.\n"
                              "Between Molehills shuffles them among his molehills."));

    AddWidget(path, "Lair", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Shuffle Note Doors", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_NOTE_DOORS].cvar)
        .Options(
            CheckboxOptions().Tooltip("Gives each note door a different cost. The last one still needs 810 notes."));
    AddWidget(path, "Shuffle Switches", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_SWITCHES].cvar)
        .Options(CheckboxOptions().Tooltip(
            "Shuffles the witch switches and six of the lair's switches among their fifteen spots."));
    AddWidget(path, "Shuffle World Entrances", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_WORLD_ENTRANCES].cvar)
        .Options(CheckboxOptions().Tooltip(
            "Shuffles which world each entrance leads to. Transformations wear off at a world's "
            "entrance, and skull pads in the lair cast the ones you own."));
    AddWidget(path, "Shuffle World Puzzles", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_WORLD_PUZZLES].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles the jigsaw puzzle locations."));

    path.column = SECTION_COLUMN_2;

    AddWidget(path, "Consumables", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Shuffle Beehive Honeycombs", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_BEEHIVE_HONEYCOMBS].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles Beehive Honeycombs into the Pool."));
    AddWidget(path, "Shuffle Blue Eggs", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_BLUE_EGGS].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles Blue Eggs into the Pool."));
    AddWidget(path, "Shuffle Extra Lives", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_SHUFFLE_EXTRA_LIVES].cvar)
        .Options(CheckboxOptions().Tooltip("Shuffles Extra Lives into the Pool."));

    AddWidget(path, "Traps", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Enable Traps", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_TRAPS].cvar)
        .Options(CheckboxOptions().Tooltip("Replaces some shuffled Beehive Honeycombs, Blue Eggs and Extra Lives with "
                                           "traps, including those from Note Bundles. Needs one of those shuffles "
                                           "or Note Bundles enabled."));
    AddWidget(path, "Trap Percentage", WIDGET_CVAR_SLIDER_INT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(Rando::StaticData::Options[RO_TRAP_PERCENTAGE].cvar)
        .PreFunc([](WidgetInfo& info) {
            info.isHidden = CVarGetInteger(Rando::StaticData::Options[RO_TRAPS].cvar, RO_GENERIC_OFF) == RO_GENERIC_OFF;
        })
        .Options(IntSliderOptions()
                     .Min(0)
                     .Max(100)
                     .DefaultValue(Rando::StaticData::Options[RO_TRAP_PERCENTAGE].defaultValue)
                     .ShowButtons(true)
                     .Format("%d%%")
                     .Tooltip("Share of Honeycombs, Blue Eggs and Extra Lives in the pool that become traps."));

    // Starting Loadout
    path = { "Rando", "Starting Loadout", SECTION_COLUMN_1 };
    AddSidebarEntry("Rando", path.sidebarName, 1);

    AddWidget(path, "Starting Abilities", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Abilities", WIDGET_CUSTOM)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CustomFunction([](WidgetInfo& info) {
            const char* cvar = Rando::StaticData::Options[RO_STARTING_ABILITIES].cvar;
            int32_t all = 0;
            for (const auto& [ability, name] : kStartingAbilities) {
                all |= 1 << ability;
            }
            DrawAllButtons(cvar, all);
            if (ImGui::BeginTable("Abilities Table", 3, ImGuiTableFlags_SizingStretchSame)) {
                for (const auto& [ability, name] : kStartingAbilities) {
                    ImGui::TableNextColumn();
                    DrawBit(name, cvar, ability, fmt::format("Starts the file with {} unlocked.", name));
                }
                ImGui::EndTable();
            }
        });

    AddWidget(path, "Starting Consumables", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Consumables", WIDGET_CUSTOM)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CustomFunction([](WidgetInfo& info) {
            const char* cvar = Rando::StaticData::Options[RO_STARTING_CONSUMABLES].cvar;
            const int32_t count = (int32_t)std::size(kStartingConsumables);
            DrawAllButtons(cvar, (1 << count) - 1);
            if (ImGui::BeginTable("Items Table", 3, ImGuiTableFlags_SizingStretchSame)) {
                for (int32_t i = 0; i < count; i++) {
                    ImGui::TableNextColumn();
                    DrawBit(kStartingConsumables[i], cvar, i,
                            fmt::format("Starts the file with max {}.", kStartingConsumables[i]));
                }
                ImGui::EndTable();
            }
        });

    // Check Tracker
    path = { "Rando", "Check Tracker", SECTION_COLUMN_1 };
    AddSidebarEntry("Rando", path.sidebarName, 1);
    AddWidget(path, "Popout Settings", WIDGET_WINDOW_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_WINDOW("CheckTrackerSettings"))
        .WindowName("Check Tracker Settings")
        .HideInSearch(true);
}
} // namespace LighthouseGui
