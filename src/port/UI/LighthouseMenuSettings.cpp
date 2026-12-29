#include "LighthouseMenu.h"
#include "port/build.h"
#include "port/Engine.h"
#include "Notification.h"
#include "LighthouseInputEditorWindow.h"
#include "LighthouseModals.h"
#include "LighthouseModMenuWindow.h"
//#include <soh/GameVersions.h>
#include "port/ResourceHelpers.h"
#include "port/Controller/ControlSchemes.h"
#include "port/Localization/Language.h"
#include "port/Save/SaveConverter.h"
#include "port/Network/Discord/DiscordRichPresence.h"
#include "UIWidgets.hpp"
#include <cmath>
#include <fast/Fast3dGui.h>
#include <fast/Fast3dWindow.h>
#include <imgui_internal.h>
#include <spdlog/fmt/fmt.h>

#include "variables.h"

namespace LighthouseGui {

extern std::shared_ptr<LighthouseMenu> mLighthouseMenu;
extern std::shared_ptr<LighthouseModalWindow> mModalWindow;
using namespace UIWidgets;

static std::unordered_map<int32_t, const char*> imguiScaleOptions = {
    { 0, "Small" },
    { 1, "Normal" },
    { 2, "Large" },
    { 3, "X-Large" },
};

static const std::unordered_map<int32_t, const char*> menuThemeOptions = {
    { UIWidgets::Colors::Red, "Red" },
    { UIWidgets::Colors::DarkRed, "Dark Red" },
    { UIWidgets::Colors::Orange, "Orange" },
    { UIWidgets::Colors::Green, "Green" },
    { UIWidgets::Colors::DarkGreen, "Dark Green" },
    { UIWidgets::Colors::LightBlue, "Light Blue" },
    { UIWidgets::Colors::Blue, "Blue" },
    { UIWidgets::Colors::DarkBlue, "Dark Blue" },
    { UIWidgets::Colors::Indigo, "Indigo" },
    { UIWidgets::Colors::Violet, "Violet" },
    { UIWidgets::Colors::Purple, "Purple" },
    { UIWidgets::Colors::Brown, "Brown" },
    { UIWidgets::Colors::Gray, "Gray" },
    { UIWidgets::Colors::DarkGray, "Dark Gray" },
};

static const std::unordered_map<int32_t, const char*> textureFilteringMap = {
    { Fast::FILTER_THREE_POINT, "Three-Point" },
    { Fast::FILTER_LINEAR, "Linear" },
    { Fast::FILTER_NONE, "None" },
};

static const std::unordered_map<int32_t, const char*> notificationPosition = {
    { 0, "Top Left" }, { 1, "Top Right" }, { 2, "Bottom Left" }, { 3, "Bottom Right" }, { 4, "Hidden" },
};

static const std::unordered_map<int32_t, const char*> controlSchemeLabels = {
    { CONTROL_SCHEME_RETRO, "Retro" },
    { CONTROL_SCHEME_MODERN, "Modern" },
    { CONTROL_SCHEME_POCKET, "Pocket" },
};

static const std::unordered_map<int32_t, const char*> bootSequenceLabels = {
    { BOOTSEQUENCE_DEFAULT, "Default" },
    { BOOTSEQUENCE_AUTHENTIC, "Authentic" },
    { BOOTSEQUENCE_FILESELECT, "File Select" },
};

static const std::unordered_map<int32_t, const char*> saveConvertSlotLabels = {
    { SaveConverter::kSlotAll, "All games" },
    { 1, "Game 1" },
    { 2, "Game 2" },
    { 3, "Game 3" },
};

static int32_t sAppliedControlScheme = -1;

static void DrawResetAll(WidgetInfo& info) {
    static bool pressed = false;
    bool lastPressed = pressed;
    if (UIWidgets::Button("Reset All Options", UIWidgets::ButtonOptions().Color(WIDGET_COLOR))) {
        if (pressed) {
            pressed = false;
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_SETTING);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_ENHANCEMENT);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_AUDIO);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_COSMETIC);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_CHEAT);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_REMOTE);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_RETROACHIEVEMENTS);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_DEVELOPER_TOOLS);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_RANDOMIZER_SETTING);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_RANDOMIZER_ENHANCEMENT);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_GAMEPLAY_STATS);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_TIME_DISPLAY);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_TRACKER);
            Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_WINDOW);
        } else {
            pressed = true;
        }
    }
    if (ImGui::IsItemHovered()) {
        if (ImGui::BeginTooltip()) {
            ImGui::Text("Resets all menu options to their default state.\nPress twice to activate.");
            if (lastPressed) {
                ImGui::TextColored(
                    ImVec4(0.9f, 0.0f, 0.0f, 1.0f),
                    "PRESSED ONCE. PRESS AGAIN TO RESET EVERYTHING.\nTHIS IS UNRECOVERABLE WITHOUT PRESETS.");
            }
            ImGui::EndTooltip();
        }
    } else {
        pressed = false;
    }
}

static void DrawAbout(WidgetInfo& info) {
    ImGui::PushStyleColor(ImGuiCol_Text, ColorValues.at(Colors::Gray));
    if (gGitCommitTag[0] == 0) {
        ImGui::Text("%s | %s | %s", (char*)gBuildVersion, (char*)gGitBranch, (char*)gGitCommitHash);
    } else {
        ImGui::Text("%s", (char*)gBuildVersion);
    }
    ImGui::PopStyleColor();
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.5f, 0.5f, 1.0f));
    ImGui::SeparatorTextEx(ImGui::GetID("Thank You"), "Thank You", NULL, 25.0f + ImGui::GetStyle().ItemSpacing.x);
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImTextureID jiggy =
        std::dynamic_pointer_cast<Fast::Fast3dGui>(Ship::Context::GetRawInstance()->GetWindow()->GetGui())
            ->GetTextureByName("Jiggy");
    ImGui::Image(jiggy, ImVec2(25.0f, 25.0f));
    ImGui::TextWrapped("Special thanks to our contributors, playtesters, artists, moderators, helpers, and "
                       "everyone in the larger decomp & N64 communities who make this project possible.\n\n");

    if (gContributorCount > 0) {
        ImGui::BeginChild("contributors", ImVec2(0, ImGui::GetMainViewport()->WorkSize.y / 3), 0,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        constexpr int kColumns = 2;
        const float lineHeight = ImGui::GetTextLineHeightWithSpacing();
        const float listHeight = ((gContributorCount + kColumns - 1) / kColumns) * lineHeight;
        ImGui::SetScrollY(fmod(ImGui::GetTime() * 1.5 * ImGui::GetFontSize(), listHeight));

        const int copies = (int)ceilf(ImGui::GetWindowHeight() / listHeight) + 1;
        for (int copy = 0; copy < copies; copy++) {
            for (int column = 0; column < kColumns; column++) {
                if (column > 0) {
                    ImGui::SameLine();
                }
                ImGui::BeginGroup();
                for (int i = column; i < gContributorCount; i += kColumns) {
                    ImGui::Text("%s", gContributors[i]);
                }
                ImGui::EndGroup();
            }
        }
        ImGui::EndChild();
    }
}

void LighthouseMenu::AddMenuSettings() {
    // Add Settings Menu
    AddMenuEntry("Settings", CVAR_SETTING("Menu.SettingsSidebarSection"));
    AddSidebarEntry("Settings", "General", 2);
    WidgetPath path = { "Settings", "General", SECTION_COLUMN_1 };

    // General - Settings
    AddWidget(path, "Menu Settings", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Menu Theme", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Menu.Theme"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .Tooltip("Changes the Theme of the Menu Widgets.")
                     .ComboMap(menuThemeOptions)
                     .DefaultIndex(Colors::LightBlue));
#if not defined(__SWITCH__) and not defined(__WIIU__)
    AddWidget(path, "Menu Controller Navigation", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_IMGUI_CONTROLLER_NAV)
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(
            "Allows controller navigation of the port menu (Settings, Enhancements,...)\nCAUTION: "
            "This will disable game inputs while the menu is visible.\n\nD-pad to move between "
            "items, A to select, B to move up in scope."));
    AddWidget(path, "Menu Background Opacity", WIDGET_CVAR_SLIDER_FLOAT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Menu.BackgroundOpacity"))
        .RaceDisable(false)
        .Options(FloatSliderOptions().DefaultValue(0.85f).IsPercentage().Tooltip(
            "Sets the opacity of the background of the port menu."));

    AddWidget(path, "General Settings", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Reset All Options", WIDGET_CUSTOM).CustomFunction(DrawResetAll);
    AddWidget(path, "Cursor Always Visible", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("CursorVisibility"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            Ship::Context::GetRawInstance()->GetWindow()->SetForceCursorVisibility(
                CVarGetInteger(CVAR_SETTING("CursorVisibility"), 0));
        })
        .Options(CheckboxOptions().Tooltip("Makes the cursor always visible, even in full screen."));
#endif
    AddWidget(path, "Search In Sidebar", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Menu.SidebarSearch"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            if (CVarGetInteger(CVAR_SETTING("Menu.SidebarSearch"), 0)) {
                mLighthouseMenu->InsertSidebarSearch();
            } else {
                mLighthouseMenu->RemoveSidebarSearch();
            }
        })
        .Options(CheckboxOptions().Tooltip(
            "Displays the Search menu as a sidebar entry in Settings instead of in the header."));
    AddWidget(path, "Search Input Autofocus", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Menu.SearchAutofocus"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(
            "Search input box gets autofocus when visible. Does not affect using other widgets."));
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    AddWidget(path, "Discord Rich Presence", WIDGET_CVAR_CHECKBOX)
        .CVar(CVAR_SETTING("DiscordRichPresence"))
        .RaceDisable(false)
        .Callback([](WidgetInfo&) { DiscordRichPresence::Update(); })
        .Options(CheckboxOptions().Tooltip(
            "Displays your game activity on Discord. It shows your current game mode, location and Anchor activity."));
#endif
    AddWidget(path, "Open App Files Folder", WIDGET_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            std::string filesPath = Ship::Context::GetRawInstance()->GetAppDirectoryPath();
            SDL_OpenURL(std::string("file:///" + std::filesystem::absolute(filesPath).string()).c_str());
        })
        .Options(ButtonOptions().Tooltip("Opens the folder that contains the save and mods folders, etc."));

    AddWidget(path, "Boot", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Boot Sequence", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("BootSequence"))
        .RaceDisable(false)
        .PreFunc([](WidgetInfo& info) {
            if (mLighthouseMenu->disabledMap.at(DISABLE_FOR_BOOT_TO_DEBUG_WARP_SCREEN_ON).active)
                info.activeDisables.push_back(DISABLE_FOR_BOOT_TO_DEBUG_WARP_SCREEN_ON);
        })
        .Options(ComboboxOptions()
                     .DefaultIndex(BOOTSEQUENCE_DEFAULT)
                     .LabelPosition(LabelPositions::Far)
                     .ComponentAlignment(ComponentAlignments::Right)
                     .ComboMap(bootSequenceLabels)
                     .Tooltip("Configure what happens when starting or resetting the game.\n\n"
                              "Default: Replace the N64 branding with LUS branding\n"
                              "Authentic: Keep the authentic N64 branding\n"
                              "File Select: Skip to file select menu"));

    AddWidget(path, "Save Conversion", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Save Slot", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("SaveConvertSlot"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .DefaultIndex(SaveConverter::kSlotAll)
                     .ComboMap(saveConvertSlotLabels)
                     .Tooltip("Which game the Import and Export buttons act on. \"All games\" covers every "
                              "slot."));
    AddWidget(path, "Import Save File", WIDGET_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            int slot = CVarGetInteger(CVAR_SETTING("SaveConvertSlot"), SaveConverter::kSlotAll);
            std::string target = slot == SaveConverter::kSlotAll ? "your saves" : ("Game " + std::to_string(slot));
            LighthouseGui::mModalWindow->RegisterPopup(
                "Import Save",
                "This overwrites " + target +
                    " for the game you're playing with a save imported from another platform. "
                    "It can't be undone.\n\n"
                    "Make sure you're playing the same game or romhack as the save you're importing.",
                "Select Save", "Cancel",
                [slot]() {
                    SaveConverter::PickAndImport(slot, [](SaveConverter::Result r) {
                        if (r.message.empty()) {
                            return; // cancelled
                        }
                        LighthouseGui::mModalWindow->RegisterPopup(r.ok ? "Save Import Complete" : "Save Import Failed",
                                                                   r.message, "OK", "", nullptr, nullptr);
                    });
                },
                nullptr);
        })
        .Options(ButtonOptions().Tooltip(
            "Import a save from another platform into the game you're playing. Works for the base game "
            "and romhacks, using whichever you currently have loaded.\n\n"
            "This overwrites your existing saves. Stop 'n' Swop items aren't carried over."));
    AddWidget(path, "Export Save File", WIDGET_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            int slot = CVarGetInteger(CVAR_SETTING("SaveConvertSlot"), SaveConverter::kSlotAll);
            SaveConverter::PickAndExport(slot, [](SaveConverter::Result r) {
                if (r.message.empty()) {
                    return; // cancelled
                }
                LighthouseGui::mModalWindow->RegisterPopup(r.ok ? "Save Export Complete" : "Save Export Failed",
                                                           r.message, "OK", "", nullptr, nullptr);
            });
        })
        .Options(ButtonOptions().Tooltip(
            "Export the save for the game you're playing to a Banjo: Recompiled file. Use the slot above "
            "to pick a single game, or All for every slot.\n\n"
            "Stop 'n' Swop items aren't carried over."));

    AddWidget(path, "Languages", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Dialog Language", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("DialogLanguage"))
        .RaceDisable(false)
        .PreFunc([](WidgetInfo& info) {
            auto opts = std::static_pointer_cast<ComboboxOptions>(info.options);
            opts->comboMap.clear();
            for (const auto& [key, name] : Lighthouse::GetLanguageComboEntries()) {
                opts->comboMap[key] = name;
            }
            int32_t cur = CVarGetInteger(CVAR_SETTING("DialogLanguage"), 0);
            if (!opts->comboMap.empty() && opts->comboMap.find(cur) == opts->comboMap.end()) {
                CVarSetInteger(CVAR_SETTING("DialogLanguage"), opts->comboMap.begin()->first);
            }
            if (mLighthouseMenu->disabledMap.at(DISABLE_FOR_SINGLE_LANGUAGE).active)
                info.activeDisables.push_back(DISABLE_FOR_SINGLE_LANGUAGE);
            if (mLighthouseMenu->disabledMap.at(DISABLE_DURING_PARADE).active)
                info.activeDisables.push_back(DISABLE_DURING_PARADE);
        })
        .Callback([](WidgetInfo& info) {
            int32_t key = CVarGetInteger(CVAR_SETTING("DialogLanguage"), 0);
            for (const auto& name : Lighthouse::GetAvailableLanguageNames()) {
                if (Lighthouse::LanguageKey(name) == key) {
                    Lighthouse::SetActiveLanguage(name);
                    break;
                }
            }
        })
        .Options(ComboboxOptions()
                     .Tooltip("Select the in-game dialog language. Add more languages with the "
                              "\"Add Language Pack from ROM\" button.")
                     .LabelPosition(LabelPositions::Far)
                     .ComponentAlignment(ComponentAlignments::Right));
    AddWidget(path, "Add Language Pack from ROM", WIDGET_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            LighthouseGui::mModalWindow->RegisterPopup(
                "Add Language Pack from ROM", "Select any Banjo-Kazooie ROM whose language you want to add.\n",
                "Select ROM", "Cancel", []() { RequestInlineLanguagePackExtraction(); }, nullptr);
        })
        .Options(ButtonOptions()
                     .Size(Sizes::Inline)
                     .Tooltip("Pick a Banjo-Kazooie ROM and extract only its dialog into a slim language pack."));

    path.column = SECTION_COLUMN_2;
    AddWidget(path, "About", WIDGET_CUSTOM)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .HideInSearch(true)
        .CustomFunction(DrawAbout);

    // Accessibility Options
    AddWidget(path, "Accessibility", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Disable Screen Shake", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("A11yDisableScreenShake"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(
            "Stops the camera shaking on impacts such as Beak Buster landings, boulders and boss attacks. "
            "Controller rumble is unaffected."));

    // Experimental Options
    AddWidget(path, "EXPERIMENTAL", WIDGET_SEPARATOR_TEXT).Options(TextOptions().Color(Colors::Orange));
    AddWidget(path, "ImGui Menu Scaling", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("ImGuiScale"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .ComboMap(imguiScaleOptions)
                     .Tooltip("Changes the scaling of the ImGui menu elements.")
                     .DefaultIndex(1)
                     .ComponentAlignment(ComponentAlignments::Right)
                     .LabelPosition(LabelPositions::Far))
        .Callback([](WidgetInfo& info) { GameEngine::Instance->ScaleImGui(); });

    // Audio Settings
    path.sidebarName = "Audio";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", "Audio", 3);

    AddWidget(path, "Master Volume", WIDGET_CVAR_SLIDER_INT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Volume.Master"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(0).Max(100).DefaultValue(40).ShowButtons(true).Format("%d%%"));
    AddWidget(path, "Music Volume", WIDGET_CVAR_SLIDER_INT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Volume.Music"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(0).Max(100).DefaultValue(100).ShowButtons(true).Format("%d%%"));
    AddWidget(path, "Sound Effects Volume", WIDGET_CVAR_SLIDER_INT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Volume.SFX"))
        .RaceDisable(false)
        .Options(IntSliderOptions().Min(0).Max(100).DefaultValue(100).ShowButtons(true).Format("%d%%"));
    AddWidget(path, "Audio API (Needs reload)", WIDGET_AUDIO_BACKEND)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .RaceDisable(false);

    // Graphics Settings
    static int32_t maxFps = 360;
    const char* tooltip = "Uses Matrix Interpolation to create extra frames, resulting in smoother graphics. This is "
                          "purely visual and does not impact game logic, execution of glitches etc.\n\nA higher target "
                          "FPS than your monitor's refresh rate will waste resources, and might give a worse result.";
    path.sidebarName = "Graphics";
    AddSidebarEntry("Settings", "Graphics", 2);
    AddWidget(path, "Graphics Options", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Toggle Fullscreen", WIDGET_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) { Ship::Context::GetRawInstance()->GetWindow()->ToggleFullscreen(); })
        .Options(ButtonOptions().Tooltip("Toggles Fullscreen On/Off."));
    AddWidget(path, "Internal Resolution", WIDGET_CVAR_SLIDER_FLOAT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_INTERNAL_RESOLUTION)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            Ship::Context::GetRawInstance()->GetWindow()->SetResolutionMultiplier(
                CVarGetFloat(CVAR_INTERNAL_RESOLUTION, 1));
        })
        .PreFunc([](WidgetInfo& info) {
            if (mLighthouseMenu->disabledMap.at(DISABLE_FOR_ADVANCED_RESOLUTION_ON).active &&
                mLighthouseMenu->disabledMap.at(DISABLE_FOR_VERTICAL_RES_TOGGLE_ON).active) {
                info.activeDisables.push_back(DISABLE_FOR_ADVANCED_RESOLUTION_ON);
                info.activeDisables.push_back(DISABLE_FOR_VERTICAL_RES_TOGGLE_ON);
            } else if (mLighthouseMenu->disabledMap.at(DISABLE_FOR_LOW_RES_MODE_ON).active) {
                info.activeDisables.push_back(DISABLE_FOR_LOW_RES_MODE_ON);
            }
        })
        .Options(
            FloatSliderOptions()
                .Tooltip("Multiplies your output resolution by the value inputted, as a more intensive but effective "
                         "form of anti-aliasing.")
                .ShowButtons(false)
                .IsPercentage()
                .Min(0.5f)
                .Max(2.0f));
#ifndef __WIIU__
    AddWidget(path, "Anti-aliasing (MSAA)", WIDGET_CVAR_SLIDER_INT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_MSAA_VALUE)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            Ship::Context::GetRawInstance()->GetWindow()->SetMsaaLevel(CVarGetInteger(CVAR_MSAA_VALUE, 1));
        })
        .Options(
            IntSliderOptions()
                .Tooltip("Activates MSAA (multi-sample anti-aliasing) from 2x up to 8x, to smooth the edges of "
                         "rendered geometry.\n"
                         "Higher sample count will result in smoother edges on models, but may reduce performance.")
                .Min(1)
                .Max(8)
                .DefaultValue(1));
#endif
    auto fps = CVarGetInteger(CVAR_SETTING("InterpolationFPS"), 30);
    const char* fpsFormat = fps == 30 ? "Original (%d)" : "%d";
    AddWidget(path, "Current FPS", WIDGET_CVAR_SLIDER_INT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("InterpolationFPS"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            auto options = std::static_pointer_cast<IntSliderOptions>(info.options);
            int32_t defaultValue = options->defaultValue;
            if (CVarGetInteger(info.cVar, defaultValue) == defaultValue) {
                options->format = "Original (%d)";
            } else {
                options->format = "%d";
            }
        })
        .PreFunc([](WidgetInfo& info) {
            if (mLighthouseMenu->disabledMap.at(DISABLE_FOR_MATCH_REFRESH_RATE_ON).active)
                info.activeDisables.push_back(DISABLE_FOR_MATCH_REFRESH_RATE_ON);
        })
        .Options(IntSliderOptions().Tooltip(tooltip).Min(30).Max(maxFps).DefaultValue(30).Format(fpsFormat));
    AddWidget(path, "Match Refresh Rate", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("MatchRefreshRate"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip("Matches interpolation value to the refresh rate of your display."));
    AddWidget(path, "Renderer API (Needs reload)", WIDGET_VIDEO_BACKEND)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .RaceDisable(false);
    AddWidget(path, "Enable Vsync", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_VSYNC_ENABLED)
        .RaceDisable(false)
        .PreFunc([](WidgetInfo& info) { info.isHidden = mLighthouseMenu->disabledMap.at(DISABLE_FOR_NO_VSYNC).active; })
        .Options(CheckboxOptions()
                     .Tooltip("Removes tearing, but clamps your max FPS to your displays refresh rate.")
                     .DefaultValue(true));
    AddWidget(path, "Windowed Fullscreen", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SDL_WINDOWED_FULLSCREEN)
        .RaceDisable(false)
        .PreFunc([](WidgetInfo& info) {
            info.isHidden = mLighthouseMenu->disabledMap.at(DISABLE_FOR_NO_WINDOWED_FULLSCREEN).active;
        })
        .Options(CheckboxOptions().Tooltip("Enables Windowed Fullscreen Mode."));
    AddWidget(path, "Allow multi-windows", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_ENABLE_MULTI_VIEWPORTS)
        .RaceDisable(false)
        .PreFunc([](WidgetInfo& info) {
            info.isHidden = mLighthouseMenu->disabledMap.at(DISABLE_FOR_NO_MULTI_VIEWPORT).active;
        })
        .Options(CheckboxOptions()
                     .Tooltip("Allows multiple windows to be opened at once. Requires a reload to take effect.")
                     .DefaultValue(true));
    AddWidget(path, "Enable Mipmaps", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Mipmaps"))
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            auto fastWnd = dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow());
            if (auto interpreter = fastWnd ? fastWnd->GetInterpreterWeak().lock() : nullptr) {
                interpreter->SetMipmapsEnabled(CVarGetInteger(CVAR_SETTING("Mipmaps"), 1));
            }
        })
        .Options(CheckboxOptions()
                     .Tooltip("Draws distant textures at lower detail so they don't shimmer. Off draws every "
                              "texture at full size.")
                     .DefaultValue(true));
    AddWidget(path, "Texture Filter", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_TEXTURE_FILTER)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            if (auto fastWnd = dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow())) {
                fastWnd->SetTextureFilter(
                    (Fast::FilteringMode)CVarGetInteger(CVAR_TEXTURE_FILTER, Fast::FILTER_THREE_POINT));
            }
        })
        .Options(ComboboxOptions().Tooltip("Sets the applied Texture Filtering.").ComboMap(textureFilteringMap));

    path.column = SECTION_COLUMN_2;
    AddWidget(path, "Advanced Graphics Options", WIDGET_SEPARATOR_TEXT);

    // Controls
    path.sidebarName = "Controls";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", "Controls", 2);

    AddWidget(path, "Controller Bindings", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Clear Devices", WIDGET_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .Callback([](WidgetInfo& info) {
            LighthouseGui::mModalWindow->RegisterPopup(
                "Clear Config",
                "This will completely erase the controls config, including registered devices.\nContinue?", "Clear",
                "Cancel",
                []() {
                    Ship::Context::GetRawInstance()->GetConsoleVariables()->ClearBlock(CVAR_PREFIX_SETTING
                                                                                       ".Controllers");
                    uint8_t bits = 0;
                    Ship::Context::GetRawInstance()->GetControlDeck()->Init(&bits);
                },
                nullptr);
        })
        .Options(ButtonOptions().Size(Sizes::Inline));
    AddWidget(path, "Popout Bindings Window", WIDGET_WINDOW_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_WINDOW("ControllerConfiguration"))
        .RaceDisable(false)
        .WindowName("Configure Controller")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip("Enables the separate Bindings Window."));

    path.column = SECTION_COLUMN_2;
    AddWidget(path, "Additional Control Settings", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Control Scheme", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Controls.Scheme"))
        .RaceDisable(false)
        .PreFunc([](WidgetInfo& info) {
            if (sAppliedControlScheme < 0) {
                sAppliedControlScheme = CVarGetInteger(CVAR_SETTING("Controls.Scheme"), CONTROL_SCHEME_RETRO);
            }
        })
        .Callback([](WidgetInfo& info) {
            int32_t selected = CVarGetInteger(CVAR_SETTING("Controls.Scheme"), CONTROL_SCHEME_RETRO);
            if (selected == sAppliedControlScheme) {
                return;
            }
            LighthouseGui::mModalWindow->RegisterPopup(
                "Apply Control Scheme", "This overwrites your gamepad bindings with the selected preset.\nContinue?",
                "Apply", "Cancel",
                [selected]() {
                    ControlSchemes_Apply(selected);
                    sAppliedControlScheme = selected;
                },
                []() { CVarSetInteger(CVAR_SETTING("Controls.Scheme"), sAppliedControlScheme); });
        })
        .Options(ComboboxOptions()
                     .Tooltip("Applies a preset gamepad layout (asks to confirm first).\n"
                              "Retro: Traditional N64 controls.\n"
                              "Modern: Xbox Live Arcade controls.\n"
                              "Pocket: D-Pad friendly controls.\n\n"
                              "Applying a scheme overwrites the gamepad bindings; you can still customize "
                              "them afterwards in the bindings window.")
                     .ComboMap(controlSchemeLabels)
                     .DefaultIndex(CONTROL_SCHEME_RETRO));
    AddWidget(path, "Toggle Talon Trot", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Controls.TalonTrotToggle"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip(
            "Talon Trot stays active without holding crouch. Enter the trot as usual, then release "
            "crouch and it sticks; tap crouch again to stop.\nWhen off, Talon Trot lasts only while "
            "you hold crouch."));
    AddWidget(path, "Pocket: Hold to Tip-toe", WIDGET_CVAR_CHECKBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Controls.PocketTipToeHold"))
        .RaceDisable(false)
        .Options(CheckboxOptions().Tooltip("Pocket scheme only. The R2 button slows movement to a tip-toe walk.\n"
                                           "Off: tap R2 to toggle tip-toe on/off.\nOn: tip-toe only "
                                           "while R2 is held."));

    // Input Viewer
    path.sidebarName = "Input Viewer";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", path.sidebarName, 2);
    AddWidget(path, "Input Viewer", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Toggle Input Viewer", WIDGET_WINDOW_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_WINDOW("InputViewer"))
        .RaceDisable(false)
        .WindowName("Input Viewer")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip("Toggles the Input Viewer.").EmbedWindow(false));

    AddWidget(path, "Input Viewer Settings", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Popout Input Viewer Settings", WIDGET_WINDOW_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_WINDOW("InputViewerSettings"))
        .RaceDisable(false)
        .WindowName("Input Viewer Settings")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip("Enables the separate Input Viewer Settings Window."));

    // Notifications
    path.sidebarName = "Notifications";
    path.column = SECTION_COLUMN_1;
    AddSidebarEntry("Settings", path.sidebarName, 3);
    AddWidget(path, "Position", WIDGET_CVAR_COMBOBOX)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Notifications.Position"))
        .RaceDisable(false)
        .Options(ComboboxOptions()
                     .Tooltip("Which corner of the screen notifications appear in.")
                     .ComboMap(notificationPosition)
                     .DefaultIndex(3));
    AddWidget(path, "Duration (seconds):", WIDGET_CVAR_SLIDER_FLOAT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Notifications.Duration"))
        .RaceDisable(false)
        .Options(FloatSliderOptions()
                     .Tooltip("How long notifications are displayed for.")
                     .Format("%.1f")
                     .Step(0.1f)
                     .Min(3.0f)
                     .Max(30.0f)
                     .DefaultValue(10.0f));
    AddWidget(path, "Background Opacity", WIDGET_CVAR_SLIDER_FLOAT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Notifications.BgOpacity"))
        .RaceDisable(false)
        .Options(FloatSliderOptions()
                     .Tooltip("How opaque the background of notifications is.")
                     .DefaultValue(0.5f)
                     .IsPercentage());
    AddWidget(path, "Size:", WIDGET_CVAR_SLIDER_FLOAT)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_SETTING("Notifications.Size"))
        .RaceDisable(false)
        .Options(FloatSliderOptions()
                     .Tooltip("How large notifications are.")
                     .Format("%.1f")
                     .Step(0.1f)
                     .Min(1.0f)
                     .Max(5.0f)
                     .DefaultValue(1.8f));
    AddWidget(path, "Test Notification", WIDGET_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .RaceDisable(false)
        .Callback([](WidgetInfo& info) {
            Notification::Emit({
                .itemIcon = "__OTR__textures/icon_item_24_static/gQuestIconGoldSkulltulaTex",
                .prefix = "This",
                .message = "is a",
                .suffix = "test.",
            });
        })
        .Options(ButtonOptions().Tooltip("Displays a test notification."));

    path.column = SECTION_COLUMN_2;
    AddWidget(path, "Notification Log", WIDGET_SEPARATOR_TEXT);
    AddWidget(path, "Popout Notification Log", WIDGET_WINDOW_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_WINDOW("NotificationLog"))
        .RaceDisable(false)
        .WindowName("Notification Log")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip("Shows this session's notifications in a separate window, newest "
                                               "first."));
    path.column = SECTION_COLUMN_1;

    // Romhack Menu
    path.sidebarName = "Romhack Menu";
    AddSidebarEntry("Settings", path.sidebarName, 1);

    AddWidget(path, "Popout Romhack Menu Window", WIDGET_WINDOW_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_WINDOW("RomhackMenu"))
        .WindowName("Romhack Menu")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip("Enables the separate Romhack Menu Window."));

    // Mod Menu
    path.sidebarName = "Mod Menu";
    AddSidebarEntry("Settings", path.sidebarName, 1);

    AddWidget(path, "Popout Mod Menu Window", WIDGET_WINDOW_BUTTON)
        .OverrideFor(SAFE_FOR_RETROACHIEVEMENTS)
        .CVar(CVAR_WINDOW("ModMenu"))
        .WindowName("Mod Menu")
        .HideInSearch(true)
        .Options(WindowButtonOptions().Tooltip("Enables the separate Mod Menu Window."));
}

} // namespace LighthouseGui
