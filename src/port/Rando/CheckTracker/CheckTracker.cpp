#include "CheckTracker.h"

#include <atomic>
#include <bitset>
#include <memory>
#include <mutex>
#include <string>
#include <tuple>
#include <vector>

#include <spdlog/fmt/fmt.h>
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/FrameHost.h"
#include "port/GameStatus.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"
#include "port/ShipUtils.h"
#include "port/UI/UIWidgets.hpp"

#include "functions.h"

#define DEFAULT_LOGIC_COLOR \
    Color_RGBA8 {           \
        200, 200, 200, 255  \
    }
#define DEFAULT_COLLECTED_COLOR \
    Color_RGBA8 {               \
        100, 255, 100, 255      \
    }
#define DEFAULT_SKIPPED_COLOR \
    Color_RGBA8 {             \
        255, 100, 255, 255    \
    }
#define DEFAULT_ITEM_COLOR \
    Color_RGBA8 {          \
        79, 0, 221, 255    \
    }

#define CVAR_NAME_SHOW_CHECK_TRACKER CVAR_WINDOW("CheckTracker")
#define CVAR_NAME_ENABLE_FLOATING_WINDOW "gRando.CheckTracker.Floating"
#define CVAR_NAME_CHECK_TRACKER_OPACITY "gRando.CheckTracker.Opacity"
#define CVAR_NAME_CHECK_TRACKER_SCALE "gRando.CheckTracker.Scale"
#define CVAR_NAME_SHOW_CURRENT_LEVEL "gRando.CheckTracker.ShowCurrentLevel"
#define CVAR_NAME_HIDE_COMPLETED_WORLD "gRando.CheckTracker.HideCompletedWorld"
#define CVAR_NAME_SHOW_COLLECTED_CHECKS "gRando.CheckTracker.ShowCollectedChecks"
#define CVAR_NAME_SHOW_WORLD_CHECKS "gRando.CheckTracker.ShowWorldChecks"
#define CVAR_NAME_SHOW_LOGIC "gRando.CheckTracker.ShowLogic"
#define CVAR_NAME_SEPARATE_COLLECTED_CHECKS "gRando.CheckTracker.SeparateCollectedChecks"
#define CVAR_NAME_COLLECTED_CHECKS_OPACITY "gRando.CheckTracker.CollectedChecksOpacity"
#define CVAR_NAME_COLLECTED_CHECKS_SCALE "gRando.CheckTracker.CollectedChecksScale"
#define CVAR_NAME_HIDE_COLLECTED "gRando.CheckTracker.HideCollected"
#define CVAR_NAME_LOGIC_COLOR "gRando.CheckTracker.LogicColor"
#define CVAR_NAME_COLLECTED_COLOR "gRando.CheckTracker.CollectedColor"
#define CVAR_NAME_SKIPPED_COLOR "gRando.CheckTracker.SkippedColor"
#define CVAR_NAME_HIDE_SKIPPED "gRando.CheckTracker.HideSkipped"
#define CVAR_NAME_ITEM_COLOR "gRando.CheckTracker.ItemColor"

#define CVAR_SHOW_CHECK_TRACKER CVarGetInteger(CVAR_NAME_SHOW_CHECK_TRACKER, 0)
#define CVAR_ENABLE_FLOATING_WINDOW CVarGetInteger(CVAR_NAME_ENABLE_FLOATING_WINDOW, 0)
#define CVAR_CHECK_TRACKER_OPACITY CVarGetFloat(CVAR_NAME_CHECK_TRACKER_OPACITY, 0.5f)
#define CVAR_CHECK_TRACKER_SCALE CVarGetFloat(CVAR_NAME_CHECK_TRACKER_SCALE, 1.0f)
#define CVAR_SHOW_CURRENT_LEVEL CVarGetInteger(CVAR_NAME_SHOW_CURRENT_LEVEL, 0)
#define CVAR_HIDE_COMPLETED_WORLD CVarGetInteger(CVAR_NAME_HIDE_COMPLETED_WORLD, 0)
#define CVAR_SHOW_COLLECTED_CHECKS CVarGetInteger(CVAR_NAME_SHOW_COLLECTED_CHECKS, 1)
#define CVAR_SHOW_WORLD_CHECKS CVarGetInteger(CVAR_NAME_SHOW_WORLD_CHECKS, 1)
#define CVAR_SHOW_LOGIC CVarGetInteger(CVAR_NAME_SHOW_LOGIC, 0)
#define CVAR_SEPARATE_COLLECTED_CHECKS CVarGetInteger(CVAR_NAME_SEPARATE_COLLECTED_CHECKS, 0)
#define CVAR_COLLECTED_CHECKS_OPACITY CVarGetFloat(CVAR_NAME_COLLECTED_CHECKS_OPACITY, 0.5f)
#define CVAR_COLLECTED_CHECKS_SCALE CVarGetFloat(CVAR_NAME_COLLECTED_CHECKS_SCALE, 1.0f)
#define CVAR_HIDE_COLLECTED CVarGetInteger(CVAR_NAME_HIDE_COLLECTED, 0)
#define CVAR_LOGIC_COLOR CVarGetColor(CVAR_NAME_LOGIC_COLOR ".Value", DEFAULT_LOGIC_COLOR)
#define CVAR_COLLECTED_COLOR CVarGetColor(CVAR_NAME_COLLECTED_COLOR ".Value", DEFAULT_COLLECTED_COLOR)
#define CVAR_SKIPPED_COLOR CVarGetColor(CVAR_NAME_SKIPPED_COLOR ".Value", DEFAULT_SKIPPED_COLOR)
#define CVAR_HIDE_SKIPPED CVarGetInteger(CVAR_NAME_HIDE_SKIPPED, 0)
#define CVAR_ITEM_COLOR CVarGetColor(CVAR_NAME_ITEM_COLOR ".Value", DEFAULT_ITEM_COLOR)

namespace LighthouseGui {
extern std::shared_ptr<Rando::CheckTracker::CheckTrackerWindow> mRandoCheckTrackerWindow;
}

namespace Rando {
namespace CheckTracker {
struct Row {
    RandoCheckId randoCheckId;
    RandoItemId randoItemId;
    bool collected;
    bool skipped;
    bool inLogic;
};

struct Rows {
    std::vector<Row> checks;
    int32_t level;
};

static std::mutex sRowsMutex;
static std::shared_ptr<const Rows> sRows;
static std::atomic<bool> sDrawn;
static int32_t sLogicReceivedCount;
static std::bitset<RC_MAX> sInLogic;

static const std::vector<std::tuple<const char*, Color_RGBA8, const char*>> kCheckColors = {
    { CVAR_NAME_LOGIC_COLOR, DEFAULT_LOGIC_COLOR, "Out of Logic" },
    { CVAR_NAME_COLLECTED_COLOR, DEFAULT_COLLECTED_COLOR, "Check Collected" },
    { CVAR_NAME_SKIPPED_COLOR, DEFAULT_SKIPPED_COLOR, "Check Skipped" },
    { CVAR_NAME_ITEM_COLOR, DEFAULT_ITEM_COLOR, "Obtained Item" },
};

static ImVec4 sBackground = ImVec4{ 0, 0, 0, 0.5f };
static bool sPresetLoaded = false;
static ImVec2 sPresetPos;
static ImVec2 sPresetSize;
static bool sExpandToggle = true;
static bool sExpandState = true;

static void SetRows(std::shared_ptr<const Rows> rows) {
    std::lock_guard<std::mutex> lock(sRowsMutex);
    sRows = rows;
}

static std::shared_ptr<const Rows> GetRows() {
    sDrawn = true;
    std::lock_guard<std::mutex> lock(sRowsMutex);
    return sRows;
}

static void UpdateRows() {
    if (gsworld_getMap() == MAP_91_FILE_SELECT) {
        SetRows(nullptr);
        return;
    }
    int32_t received = 0;
    for (const RandoSaveCheck& check : RANDO_SAVE_CHECKS) {
        received += check.received;
    }
    if (sLogicReceivedCount != received) {
        sLogicReceivedCount = received;
        sInLogic = RANDO_SAVE_OPTIONS[RO_LOGIC] == RO_LOGIC_NO_LOGIC ? std::bitset<RC_MAX>().set()
                                                                     : Logic::GetChecksInLogic(*SaveData());
    }

    auto rows = std::make_shared<Rows>();
    rows->level = level_get();
    for (int32_t id = RC_UNKNOWN + 1; id < RC_MAX; id++) {
        const RandoCheckId randoCheckId = (RandoCheckId)id;
        if (IsShuffled(randoCheckId)) {
            const RandoSaveCheck& check = RANDO_SAVE_CHECKS[id];
            rows->checks.push_back(
                { randoCheckId, check.randoItemId, ItemQueue::IsEligible(randoCheckId), check.skipped, sInLogic[id] });
        }
    }
    SetRows(rows);
}

static void DrawCheckCount(const Rows& rows) {
    int32_t collected = 0;
    for (const Row& row : rows.checks) {
        collected += row.collected || row.skipped;
    }
    ImGui::Text("Checks: %d of %d", collected, (int32_t)rows.checks.size());
}

static void DrawCheckCountWindow(const Rows& rows) {
    const ImVec4 background = ImVec4{ 0, 0, 0, CVAR_COLLECTED_CHECKS_OPACITY };
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, background);
    ImGui::PushStyleColor(ImGuiCol_TitleBg, background);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, background);
    if (ImGui::Begin("CheckCount", nullptr,
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoTitleBar)) {
        ImGui::SetWindowFontScale(CVAR_COLLECTED_CHECKS_SCALE);
        DrawCheckCount(rows);
    }
    ImGui::End();
    ImGui::PopStyleColor(3);
}

static void DrawCheckRow(const Row& row) {
    ImVec4 checkTextColor =
        row.collected ? VecFromRGBA8(CVAR_COLLECTED_COLOR) : UIWidgets::ColorValues.at(UIWidgets::Colors::White);
    ImVec4 itemTextColor = VecFromRGBA8(CVAR_ITEM_COLOR);
    if (row.skipped) {
        checkTextColor = itemTextColor = VecFromRGBA8(CVAR_SKIPPED_COLOR);
    }
    if (!row.collected && !row.inLogic && CVAR_SHOW_LOGIC) {
        checkTextColor = VecFromRGBA8(CVAR_LOGIC_COLOR);
    }

    ImGui::BeginGroup();
    ImGui::TextColored(checkTextColor, "%s", StaticData::Checks[row.randoCheckId].name);
    if (row.collected) {
        ImGui::SameLine();
        ImGui::TextColored(itemTextColor, "(%s)", StaticData::Items[row.randoItemId].name);
    } else if (row.skipped) {
        ImGui::SameLine();
        ImGui::TextColored(itemTextColor, "(Skipped)");
    }
    ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, 0));
    ImGui::EndGroup();
    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0,
                           ImGui::IsItemHovered() ? IM_COL32(255, 255, 0, 128) : IM_COL32(255, 255, 255, 0));
    if (ImGui::IsItemClicked() && !row.collected) {
        const RandoCheckId randoCheckId = row.randoCheckId;
        Lighthouse::RunOnGameThread([randoCheckId] {
            if (IS_RANDO) {
                RANDO_SAVE_CHECKS[randoCheckId].skipped = !RANDO_SAVE_CHECKS[randoCheckId].skipped;
            }
        });
    }
    ImGui::TableNextColumn();
}

static void DrawCheckList(const Rows& rows) {
    if (CVAR_SHOW_COLLECTED_CHECKS && !CVAR_SEPARATE_COLLECTED_CHECKS) {
        DrawCheckCount(rows);
    }

    for (int32_t level = LEVEL_1_MUMBOS_MOUNTAIN; level <= LEVEL_B_SPIRAL_MOUNTAIN; level++) {
        if (CVAR_SHOW_CURRENT_LEVEL && level != rows.level) {
            continue;
        }

        int32_t total = 0;
        int32_t collected = 0;
        for (const Row& row : rows.checks) {
            if (StaticData::Checks[row.randoCheckId].levelId == level) {
                total++;
                collected += row.collected || row.skipped;
            }
        }
        if (total == 0 || (CVAR_HIDE_COMPLETED_WORLD && collected == total)) {
            continue;
        }

        const char* levelName = GameStatus_GetLevelName((level_e)level);
        const std::string headerName =
            CVAR_SHOW_WORLD_CHECKS ? fmt::format("{} {} / {}###{}", levelName, collected, total, levelName) : levelName;

        ImGui::PushID(level);
        ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0, 0, 0, 0.5f));

        if (sExpandState != sExpandToggle) {
            ImGui::SetNextItemOpen(sExpandToggle);
        }

        if (ImGui::CollapsingHeader(headerName.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Indent(20.0f);
            if (ImGui::BeginTable("CheckTrackerTable", 1)) {
                ImGui::TableNextColumn();
                for (const Row& row : rows.checks) {
                    if (StaticData::Checks[row.randoCheckId].levelId != level ||
                        (CVAR_HIDE_COLLECTED && row.collected) || (CVAR_HIDE_SKIPPED && row.skipped)) {
                        continue;
                    }
                    DrawCheckRow(row);
                }
                ImGui::EndTable();
            }
            ImGui::Unindent(20.0f);
        }
        ImGui::PopStyleColor(2);
        ImGui::PopID();
    }
    sExpandState = sExpandToggle;
}

static void DrawTracker(const std::shared_ptr<const Rows>& rows, const char* childName) {
    if (rows == nullptr) {
        ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Orange), "No Rando File Selected...");
        return;
    }
    if (ImGui::BeginChild(childName)) {
        DrawCheckList(*rows);
    }
    ImGui::EndChild();
}

void LoadFromPreset(const nlohmann::json& info) {
    sPresetLoaded = true;
    sPresetPos = { info.at("pos").at("x"), info.at("pos").at("y") };
    sPresetSize = { info.at("size").at("width"), info.at("size").at("height") };
}

void CheckTrackerWindow::Draw() {
    if (!CVAR_SHOW_CHECK_TRACKER) {
        return;
    }
    const std::shared_ptr<const Rows> rows = GetRows();

    if (rows != nullptr && CVAR_SHOW_COLLECTED_CHECKS && CVAR_SEPARATE_COLLECTED_CHECKS) {
        DrawCheckCountWindow(*rows);
    }

    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, sBackground);
    ImGui::PushStyleColor(ImGuiCol_TitleBg, sBackground);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, sBackground);
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 4.0f);

    if (sPresetLoaded) {
        ImGui::SetNextWindowSize(sPresetSize);
        ImGui::SetNextWindowPos(sPresetPos);
        sPresetLoaded = false;
    } else {
        ImGui::SetNextWindowSize(ImVec2(485.0f, 500.0f), ImGuiCond_FirstUseEver);
    }

    ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing;
    if (CVAR_ENABLE_FLOATING_WINDOW) {
        windowFlags |= ImGuiWindowFlags_NoTitleBar;
    }

    if (ImGui::Begin("Check Tracker", nullptr, windowFlags)) {
        sBackground.w = ImGui::IsWindowDocked() ? 1.0f : CVAR_CHECK_TRACKER_OPACITY;
        ImGui::SetWindowFontScale(CVAR_CHECK_TRACKER_SCALE);
        DrawTracker(rows, "CheckTrackerChild");
    }

    ImGui::End();

    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(1);
}

void SettingsWindow::DrawElement() {
    const bool poppedOut = CVAR_SHOW_CHECK_TRACKER;
    UIWidgets::WindowButton(
        poppedOut ? "Return Check Tracker" : "Popout Check Tracker", CVAR_NAME_SHOW_CHECK_TRACKER,
        LighthouseGui::mRandoCheckTrackerWindow,
        { .size = UIWidgets::Sizes::Inline, .color = poppedOut ? UIWidgets::Colors::Red : UIWidgets::Colors::Green });
    if (ImGui::BeginTable("SettingsTable", 2)) {
        ImGui::TableSetupColumn("col1", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("col2", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextColumn();

        ImGui::SeparatorText("Check Tracker");
        if (!poppedOut) {
            DrawTracker(GetRows(), "EmbeddedCheckTrackerChild");
        } else {
            ImGui::TextColored(UIWidgets::ColorValues.at(WIDGET_COLOR), "Tracker popped out");
        }

        ImGui::TableNextColumn();
        ImGui::SeparatorText("Window Settings");
        if (ImGui::BeginChild("WindowSettingsChild")) {
            UIWidgets::CVarCheckbox("Only Show Current Level", CVAR_NAME_SHOW_CURRENT_LEVEL);
            UIWidgets::CVarCheckbox("Dim Out of Logic Checks", CVAR_NAME_SHOW_LOGIC);
            UIWidgets::CVarCheckbox("Hide Completed Worlds", CVAR_NAME_HIDE_COMPLETED_WORLD);
            UIWidgets::CVarCheckbox("Hide Collected Checks", CVAR_NAME_HIDE_COLLECTED);
            UIWidgets::CVarCheckbox("Hide Skipped Checks", CVAR_NAME_HIDE_SKIPPED);
            UIWidgets::CVarCheckbox("Display Total Collected Checks", CVAR_NAME_SHOW_COLLECTED_CHECKS,
                                    UIWidgets::CheckboxOptions().DefaultValue(true));
            UIWidgets::CVarCheckbox("Display Total World Checks", CVAR_NAME_SHOW_WORLD_CHECKS,
                                    UIWidgets::CheckboxOptions().DefaultValue(true));

            ImGui::BeginDisabled(!CVAR_SHOW_COLLECTED_CHECKS);
            UIWidgets::CVarCheckbox("Separate Total Collected Checks", CVAR_NAME_SEPARATE_COLLECTED_CHECKS);
            ImGui::EndDisabled();
            ImGui::BeginDisabled(!CVAR_SEPARATE_COLLECTED_CHECKS || !CVAR_SHOW_COLLECTED_CHECKS);
            UIWidgets::CVarSliderFloat("  ", CVAR_NAME_COLLECTED_CHECKS_OPACITY,
                                       {
                                           .format = "Opacity: %.1f",
                                           .step = 0.01f,
                                           .min = 0.0f,
                                           .max = 1.0f,
                                           .defaultValue = 0.5f,
                                           .labelPosition = UIWidgets::LabelPositions::None,
                                           .color = WIDGET_COLOR,
                                       });
            UIWidgets::CVarSliderFloat("    ", CVAR_NAME_COLLECTED_CHECKS_SCALE,
                                       {
                                           .format = "Scale: %.1f",
                                           .step = 0.10f,
                                           .min = 0.7f,
                                           .max = 2.5f,
                                           .defaultValue = 1.0f,
                                           .labelPosition = UIWidgets::LabelPositions::None,
                                           .color = WIDGET_COLOR,
                                       });
            ImGui::EndDisabled();

            UIWidgets::CVarCheckbox("Toggle Floating Window", CVAR_NAME_ENABLE_FLOATING_WINDOW);

            if (UIWidgets::Button(
                    "Expand/Collapse All Levels",
                    UIWidgets::ButtonOptions{}.Color(WIDGET_COLOR).Size(ImVec2(ImGui::GetContentRegionAvail().x, 0)))) {
                sExpandToggle = !sExpandToggle;
            }

            UIWidgets::CVarSliderFloat("", CVAR_NAME_CHECK_TRACKER_OPACITY,
                                       {
                                           .format = "Opacity: %.1f",
                                           .step = 0.01f,
                                           .min = 0.0f,
                                           .max = 1.0f,
                                           .defaultValue = 0.5f,
                                           .labelPosition = UIWidgets::LabelPositions::None,
                                           .color = WIDGET_COLOR,
                                       });
            UIWidgets::CVarSliderFloat(" ", CVAR_NAME_CHECK_TRACKER_SCALE,
                                       {
                                           .format = "Scale: %.1f",
                                           .step = 0.10f,
                                           .min = 0.7f,
                                           .max = 2.5f,
                                           .defaultValue = 1.0f,
                                           .labelPosition = UIWidgets::LabelPositions::None,
                                           .color = WIDGET_COLOR,
                                       });

            int16_t checkColorIndex = 0;
            for (auto& [cvar, color, label] : kCheckColors) {
                std::string cvarText = cvar;
                cvarText += ".Value";
                std::string colorText = label;
                colorText += " Color";
                std::string widgetLabel = "##";
                widgetLabel += std::to_string(checkColorIndex);

                ImGui::PushID(checkColorIndex);
                UIWidgets::CVarColorPicker(widgetLabel.c_str(), cvar, color, true);
                ImGui::SameLine();
                if (UIWidgets::Button(ICON_FA_REFRESH, { .size = ImVec2(32.0f, 32.0f), .color = WIDGET_COLOR })) {
                    CVarSetColor(cvarText.c_str(), color);
                    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
                }
                ImGui::SameLine();
                ImGui::Text("%s", colorText.c_str());
                ImGui::PopID();
                checkColorIndex++;
            }
        }
        ImGui::EndChild();
        ImGui::EndTable();
    }
}

static void RegisterCheckTracker_Init() {
    if (IS_RANDO) {
        sLogicReceivedCount = -1;
        UpdateRows();
    } else {
        SetRows(nullptr);
    }

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        if (sDrawn.exchange(false)) {
            UpdateRows();
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterCheckTracker_Init, { "IS_RANDO" });

} // namespace CheckTracker
} // namespace Rando
