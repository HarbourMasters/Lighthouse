#define IMGUI_DEFINE_MATH_OPERATORS
#include "HoneyTheme.h"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

#include <libultraship/libultraship.h>

#include "UIWidgets.hpp"
#include "cvar_prefixes.h"
#include "port/Engine.h"

namespace {

constexpr ImVec4 Rgb(int r, int g, int b, int a = 255) {
    return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
}

constexpr ImVec4 kCream(1.00f, 0.95f, 0.82f, 1.0f);
constexpr ImVec4 kHoney(0.98f, 0.72f, 0.16f, 1.0f);
constexpr ImVec4 kAmber(0.80f, 0.47f, 0.07f, 1.0f);
constexpr ImVec4 kBoard(0.36f, 0.19f, 0.07f, 1.0f);
constexpr ImVec4 kDark(0.15f, 0.07f, 0.02f, 1.0f);
constexpr ImVec4 kButton(0.56f, 0.31f, 0.05f, 1.0f);
constexpr ImVec4 kWindow(0.17f, 0.09f, 0.04f, 0.97f);
constexpr ImVec4 kHoneyText(0.25f, 0.11f, 0.02f, 1.0f);
constexpr ImVec4 kHoneyTextShadow(1.0f, 0.90f, 0.55f, 0.8f);

// Sampled from Banjo's house walls and the honeycomb pickup.
constexpr ImVec4 kPlankDark = Rgb(49, 31, 15);
constexpr ImVec4 kPlankLow = Rgb(85, 57, 26);
constexpr ImVec4 kPlankHigh = Rgb(117, 77, 43);
constexpr ImVec4 kPlankLight = Rgb(160, 106, 57);
constexpr ImVec4 kFrame = Rgb(166, 92, 49);
constexpr ImVec4 kFrameLight = Rgb(200, 118, 66);
constexpr ImVec4 kComb = Rgb(237, 201, 7);
constexpr ImVec4 kCombGlint = Rgb(246, 244, 138);

constexpr ImVec4 kWood = Rgb(134, 88, 46);
constexpr ImVec4 kWoodHovered = Rgb(151, 100, 53);
constexpr ImVec4 kSeam = Rgb(30, 18, 8);
constexpr ImVec4 kCombWall = Rgb(222, 178, 10);

bool sOn = false;

ImVec4 Fade(ImVec4 color, float alpha) {
    color.w = alpha;
    return color;
}

ImU32 Paint(const ImVec4& color) {
    return ImGui::GetColorU32(color);
}

float Round() {
    return ImGui::GetFontSize() * 0.4f;
}

float Line() {
    return std::max(2.0f, ImGui::GetFontSize() / 10.0f);
}

const std::pair<ImGuiCol, ImVec4> kColors[] = {
    { ImGuiCol_Text, kCream },
    { ImGuiCol_TextDisabled, ImVec4(0.74f, 0.62f, 0.46f, 1.0f) },
    { ImGuiCol_WindowBg, kWindow },
    { ImGuiCol_PopupBg, ImVec4(0.20f, 0.11f, 0.05f, 0.98f) },
    { ImGuiCol_Border, Fade(kAmber, 0.55f) },
    { ImGuiCol_FrameBg, ImVec4(0.13f, 0.06f, 0.02f, 1.0f) },
    { ImGuiCol_FrameBgHovered, ImVec4(0.22f, 0.11f, 0.04f, 1.0f) },
    { ImGuiCol_FrameBgActive, ImVec4(0.28f, 0.15f, 0.05f, 1.0f) },
    { ImGuiCol_ModalWindowDimBg, ImVec4(0.0f, 0.0f, 0.0f, 0.45f) },
    { ImGuiCol_TitleBg, kBoard },
    { ImGuiCol_TitleBgActive, kButton },
    { ImGuiCol_TitleBgCollapsed, kBoard },
    { ImGuiCol_ScrollbarBg, Fade(kDark, 0.5f) },
    { ImGuiCol_ScrollbarGrab, kAmber },
    { ImGuiCol_ScrollbarGrabHovered, kHoney },
    { ImGuiCol_ScrollbarGrabActive, kHoney },
    { ImGuiCol_CheckMark, kHoney },
    { ImGuiCol_SliderGrab, kHoney },
    { ImGuiCol_SliderGrabActive, kHoney },
    { ImGuiCol_Button, kWood },
    { ImGuiCol_ButtonHovered, kWoodHovered },
    { ImGuiCol_ButtonActive, kPlankHigh },
    { ImGuiCol_Header, Fade(kAmber, 0.5f) },
    { ImGuiCol_HeaderHovered, Fade(kAmber, 0.7f) },
    { ImGuiCol_HeaderActive, Fade(kAmber, 0.9f) },
    { ImGuiCol_Separator, Fade(kHoney, 0.55f) },
    { ImGuiCol_SeparatorHovered, kHoney },
    { ImGuiCol_SeparatorActive, kHoney },
    { ImGuiCol_Tab, kBoard },
    { ImGuiCol_TabHovered, kAmber },
    { ImGuiCol_TabActive, kButton },
    { ImGuiCol_TabSelectedOverline, kHoney },
    { ImGuiCol_TabDimmed, kBoard },
    { ImGuiCol_TabDimmedSelected, Rgb(110, 62, 15) },
    { ImGuiCol_TabDimmedSelectedOverline, Fade(kHoney, 0.5f) },
    { ImGuiCol_ResizeGrip, Fade(kAmber, 0.25f) },
    { ImGuiCol_ResizeGripHovered, Fade(kAmber, 0.7f) },
    { ImGuiCol_ResizeGripActive, kHoney },
    { ImGuiCol_DockingPreview, Fade(kHoney, 0.7f) },
    { ImGuiCol_MenuBarBg, kDark },
    { ImGuiCol_PlotLines, kAmber },
    { ImGuiCol_PlotLinesHovered, kHoney },
    { ImGuiCol_PlotHistogram, kHoney },
    { ImGuiCol_PlotHistogramHovered, kCombGlint },
    { ImGuiCol_TableHeaderBg, kBoard },
    { ImGuiCol_TableBorderStrong, Fade(kAmber, 0.6f) },
    { ImGuiCol_TableBorderLight, Fade(kAmber, 0.3f) },
    { ImGuiCol_TableRowBgAlt, Fade(kHoney, 0.05f) },
    { ImGuiCol_TextSelectedBg, Fade(kAmber, 0.6f) },
    { ImGuiCol_TextLink, kHoney },
    { ImGuiCol_NavHighlight, ImVec4(1.0f, 0.92f, 0.45f, 1.0f) },
};

// 0 to 1
float Noise(uint32_t index, uint32_t salt) {
    uint32_t h = index * 2654435761u + salt * 40503u + 0x9E3779B9u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    h *= 3266489917u;
    h ^= h >> 16;
    return (h >> 8) / 16777216.0f;
}

void Planks(ImDrawList* list, const ImVec2& min, const ImVec2& max, float unit, uint32_t seed) {
    const float width = max.x - min.x, height = max.y - min.y;
    const uint32_t count = std::max(1, (int)(height / (78 * unit) + 0.5f));
    float total = 0;
    for (uint32_t i = 0; i < count; i++) {
        total += 0.85f + 0.3f * Noise(seed + i, 1);
    }
    list->PushClipRect(min, max, true);
    float top = min.y;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t id = seed + i;
        const float bottom = top + height * (0.85f + 0.3f * Noise(id, 1)) / total;
        const float middle = (top + bottom) / 2, plank = bottom - top;
        const ImVec4 base = ImLerp(kPlankLow, kPlankHigh, Noise(id, 2));
        const ImU32 face = Paint(base), edge = Paint(ImLerp(base, kPlankDark, 0.18f));
        list->AddRectFilledMultiColor(ImVec2(min.x, top), ImVec2(max.x, middle), edge, edge, face, face);
        list->AddRectFilledMultiColor(ImVec2(min.x, middle), ImVec2(max.x, bottom), face, face, edge, edge);
        for (uint32_t g = 0; g < 6; g++) {
            const uint32_t streak = id * 16 + g;
            const float grain = top + plank * (0.15f + 0.7f * Noise(streak, 3));
            const float left = min.x + width * 0.8f * Noise(streak, 4);
            const float length = width * (0.2f + 0.5f * Noise(streak, 5));
            const float phase = Noise(streak, 6) * 6;
            ImVec2 points[9];
            for (int k = 0; k < 9; k++) {
                points[k] = ImVec2(left + length * k / 8, grain + 2.2f * unit * sinf(k * 1.1f + phase));
            }
            const ImVec4 color = Noise(streak, 7) < 0.6f ? Fade(kPlankDark, 0.43f) : Fade(kPlankLight, 0.27f);
            list->AddPolyline(points, 9, Paint(color), 0, 1.5f * unit);
        }
        if (Noise(id, 8) < 0.45f) {
            const ImVec2 knot(min.x + width * (0.1f + 0.8f * Noise(id, 9)),
                              top + plank * (0.35f + 0.3f * Noise(id, 10)));
            for (int ring = 0; ring < 2; ring++) {
                list->AddEllipse(knot, ImVec2((20 - ring * 6) * unit, (7 - ring * 2.2f) * unit),
                                 Paint(Fade(kPlankDark, 0.47f - ring * 0.08f)), 0.0f, 0, 1.5f * unit);
            }
            list->AddEllipseFilled(knot, ImVec2(8 * unit, 2.6f * unit), Paint(Fade(kPlankDark, 0.67f)));
        }
        if (i > 0) {
            list->AddRectFilled(ImVec2(min.x, top - 1.5f * unit), ImVec2(max.x, top + 1.5f * unit), Paint(kSeam));
            list->AddRectFilled(ImVec2(min.x, top + 1.5f * unit), ImVec2(max.x, top + 2.5f * unit),
                                Paint(Fade(kPlankLight, 0.2f)));
        }
        const int joints = 1 + (int)(Noise(id, 11) * 2);
        for (int j = 0; j < joints; j++) {
            const float x = min.x + width * ((j + 0.25f + 0.5f * Noise(id * 4 + j, 12)) / joints);
            list->AddRectFilled(ImVec2(x - 1.5f * unit, top), ImVec2(x + 1.5f * unit, bottom), Paint(kSeam));
            for (const float side : { -1.0f, 1.0f }) {
                const ImVec2 nail(x + side * 11 * unit, middle);
                list->AddCircleFilled(nail, 3.2f * unit, Paint(Rgb(18, 10, 4, 230)));
                list->AddCircleFilled(nail - ImVec2(0.8f, 0.8f) * unit, 1.1f * unit, Paint(Rgb(200, 160, 110, 150)));
            }
        }
        top = bottom;
    }
    const ImU32 clear = Paint(Rgb(0, 0, 0, 0)), floor = Paint(Rgb(0, 0, 0, 70));
    list->AddRectFilledMultiColor(ImVec2(min.x, max.y - height * 0.3f), max, clear, clear, floor, floor);
    list->PopClipRect();
}

// A band with no height draws only the drips.
void Comb(ImDrawList* list, const ImVec2& min, const ImVec2& max, float unit, float rounding, float reach,
          uint32_t seed) {
    const float cell = 15 * unit, wall = 2.2f * unit, lip = 5 * unit, across = 1.5f * cell, down = 1.7320508f * cell;
    // Solid at any menu opacity, since its shapes overlap.
    const ImU32 honey = ImGui::ColorConvertFloat4ToU32(kComb), walls = ImGui::ColorConvertFloat4ToU32(kCombWall),
                glint = ImGui::ColorConvertFloat4ToU32(kCombGlint);
    if (max.y > min.y) {
        const ImVec2 inner(min.x + wall + lip, min.y + wall + lip), innerMax(max.x - wall - lip, max.y - lip);
        list->AddRectFilled(min, max, walls, rounding, ImDrawFlags_RoundCornersTop);
        list->AddRectFilled(min + ImVec2(wall, wall), ImVec2(max.x - wall, max.y), honey, rounding - wall,
                            ImDrawFlags_RoundCornersTop);
        list->AddRectFilled(inner, innerMax, walls);
        list->PushClipRect(inner, innerMax, true);
        int column = 0;
        for (float x = min.x + cell * 0.6f; x < max.x + cell; x += across, column++) {
            for (float y = min.y - down * (column % 2 ? 0.0f : 0.5f); y < max.y; y += down) {
                list->AddNgonFilled(ImVec2(x, y), cell - wall, honey, 6);
            }
        }
        list->PopClipRect();
        // Honey spilling over the bottom row, then a slight bulge below the band.
        uint32_t k = seed;
        for (float x = min.x + wall + 9 * unit; x < max.x - wall - 9 * unit; k++) {
            const float r = (4 + 5 * Noise(k, 30)) * unit;
            list->AddCircleFilled(ImVec2(x, max.y - lip - r * 0.2f), r, honey);
            x += (5 + 6 * Noise(k, 31)) * unit;
        }
        for (float x = min.x + wall + 13 * unit; x < max.x - wall - 13 * unit; k++) {
            const float r = (7 + 6 * Noise(k, 32)) * unit;
            list->AddCircleFilled(ImVec2(x, max.y - r * 0.82f), r, honey);
            x += (16 + 18 * Noise(k, 33)) * unit;
        }
    }

    // Kept clear of a modal's title.
    list->PushClipRect(ImVec2(min.x, max.y - lip), ImVec2(max.x, max.y + reach + cell), true);
    int column = 0;
    for (float x = min.x + cell * 0.6f; x < max.x - 2 * cell; x += across, column++) {
        const uint32_t id = seed + column;
        if (x < min.x + 2 * cell || Noise(id, 20) >= 0.32f) {
            continue;
        }
        const float drop = x + cell * 0.3f * (Noise(id, 23) - 0.5f),
                    tip = max.y + reach * (0.3f + 0.7f * Noise(id, 21));
        const float bulb = cell * (0.34f + 0.3f * Noise(id, 22)), root = bulb * 1.5f, neck = bulb * 0.62f;
        const float waist = std::min(max.y + root * 1.1f, tip);
        for (int step = 0; step <= 6; step++) {
            const float t = step / 6.0f;
            list->AddCircleFilled(ImVec2(drop, ImLerp(max.y - root * 0.35f, waist, t)),
                                  ImLerp(root, neck, t * t * (3 - 2 * t)), honey);
        }
        list->AddRectFilled(ImVec2(drop - neck, waist), ImVec2(drop + neck, tip), honey);
        list->AddCircleFilled(ImVec2(drop, tip), bulb, honey);
        list->AddCircleFilled(ImVec2(drop - bulb * 0.35f, tip - bulb * 0.3f), bulb * 0.28f, glint);
    }
    list->PopClipRect();
}

void DrawLabel(ImDrawList* list, const ImVec2& pos, const char* label, const ImVec4& color, const ImVec4& shadow) {
    const char* end = ImGui::FindRenderedTextEnd(label);
    const float by = std::max(1.0f, ImGui::GetFontSize() / 16.0f);
    list->AddText(pos + ImVec2(0, by), Paint(shadow), label, end);
    list->AddText(pos, Paint(color), label, end);
}

void HoneyPlate(ImDrawList* list, const ImVec2& min, const ImVec2& max, float rounding) {
    list->AddRectFilled(min, max, Paint(kComb), rounding);
    list->AddRect(min, max, Paint(kCombWall), rounding, 0, Line());
}

bool Entry(const ImRect& box, ImGuiID id, bool* hovered) {
    ImGui::ItemSize(box);
    if (!ImGui::ItemAdd(box, id)) {
        return false;
    }
    bool held;
    const bool pressed = ImGui::ButtonBehavior(box, id, hovered, &held);
    ImGui::RenderNavHighlight(box, id);
    return pressed;
}

} // namespace

bool HoneyTheme::On() {
    return sOn;
}

void HoneyTheme::Apply() {
    static ImVec4 before[ImGuiCol_COUNT];
    const bool on = CVarGetInteger(CVAR_SETTING("Menu.Theme"), UIWidgets::kDefaultTheme) == UIWidgets::Colors::Honey;
    if (on == sOn) {
        return;
    }
    sOn = on;
    const GameEngine* engine = GameEngine::Instance;
    ImGui::GetIO().FontDefault =
        on && engine->fontHoneyLarger != nullptr ? engine->fontHoneyLarger : engine->fontStandardLarger;
    ImVec4* colors = ImGui::GetStyle().Colors;
    if (!on) {
        std::copy(std::begin(before), std::end(before), colors);
        return;
    }
    std::copy(colors, colors + ImGuiCol_COUNT, before);
    for (const auto& [index, color] : kColors) {
        colors[index] = color;
    }
}

float HoneyTheme::Rounding(float otherwise) {
    return sOn ? Round() : otherwise;
}

float HoneyTheme::Border(float otherwise) {
    return sOn ? Line() : otherwise;
}

ImVec4 HoneyTheme::BorderColor(const ImVec4& otherwise) {
    return sOn ? kCombWall : otherwise;
}

// Returns how far the honey runs below the header.
float HoneyTheme::Panel(ImDrawList* list, const ImVec2& min, const ImVec2& max, float headerBottom) {
    const float unit = ImGui::GetFontSize() / 24.0f;
    const float rounding = 14 * unit, frame = 9 * unit, reach = 38 * unit;
    const auto inset = [](float by) { return ImVec2(by, by); };
    list->AddRectFilled(min, max, Paint(Rgb(22, 10, 3)), rounding);
    Planks(list, min + inset(frame * 0.5f), max - inset(frame * 0.5f), unit, 0);
    float by = frame * 0.65f;
    list->AddRect(min + inset(by), max - inset(by), Paint(Rgb(26, 12, 4)), rounding - by, 0, frame * 1.3f);
    by = 2 * unit + frame * 0.375f;
    list->AddRect(min + inset(by), max - inset(by), Paint(kFrame), rounding - by, 0, frame * 0.75f);
    by = 3 * unit;
    list->AddRect(min + inset(by), max - inset(by), Paint(kFrameLight), rounding - by, 0, 2 * unit);
    by = frame * 0.55f;
    Comb(list, min + inset(by), ImVec2(max.x - by, headerBottom), unit, rounding * 0.7f, reach, 0);
    return reach * 0.6f;
}

void HoneyTheme::Divider(ImDrawList* list, const ImVec2& min, const ImVec2& max) {
    const float middle = (min.x + max.x) / 2;
    list->AddRectFilled(min, ImVec2(middle, max.y), Paint(Fade(kDark, 0.8f)), 2);
    list->AddRectFilled(ImVec2(middle, min.y), max, Paint(Fade(kAmber, 0.45f)), 2);
}

void HoneyTheme::CheckBox(ImDrawList* list, const ImVec2& min, const ImVec2& max, bool on, bool mixed, bool hovered) {
    const ImVec2 center = (min + max) * 0.5f;
    const float r = (max.y - min.y) * 0.5f; // as wide as the box
    const float cell = r * 0.78f;
    const bool full = on && !mixed;
    list->AddNgonFilled(center, r, Paint(hovered ? kCombGlint : kCombWall), 6);
    list->AddNgonFilled(center, cell, Paint(full ? kComb : kDark), 6);
    if (mixed) {
        list->PushClipRect(ImVec2(min.x, center.y), max, true);
        list->AddNgonFilled(center, cell, Paint(kComb), 6);
        list->PopClipRect();
    } else if (full) {
        list->AddCircleFilled(center - ImVec2(0.3f, 0.34f) * r, r * 0.12f, Paint(kCombGlint));
        const float size = r * 0.92f;
        ImGui::RenderCheckMark(list, center - ImVec2(size, size) * 0.5f, Paint(kHoneyText), size);
    }
}

bool HoneyTheme::HeaderEntry(const char* label, bool selected) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImGuiStyle& style = ImGui::GetStyle();
    const ImVec2 size = ImGui::CalcTextSize(label, nullptr, true) + style.FramePadding * 2;
    const ImVec2 pos = window->DC.CursorPos;
    const ImRect box(pos, pos + size);
    bool hovered = false;
    const bool pressed = Entry(box, window->GetID((std::string(label) + "##Header").c_str()), &hovered);
    const float rounding = Round();
    if (selected) {
        window->DrawList->AddRectFilled(box.Min, box.Max, Paint(kBoard), rounding);
        window->DrawList->AddRect(box.Min, box.Max, Paint(kDark), rounding, 0, 2);
    } else if (hovered) {
        window->DrawList->AddRectFilled(box.Min, box.Max, Paint(Fade(kBoard, 0.35f)), rounding);
    }
    DrawLabel(window->DrawList, pos + style.FramePadding, label, selected ? kCream : kHoneyText,
              selected ? kDark : kHoneyTextShadow);
    return pressed;
}

bool HoneyTheme::SidebarEntry(const char* label, bool selected) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImGuiStyle& style = ImGui::GetStyle();
    const float font = ImGui::GetFontSize();
    const ImVec2 pos = window->DC.CursorPos;
    const ImRect box(pos, ImVec2(window->WorkRect.Max.x, pos.y + font + style.FramePadding.y * 2));
    bool hovered = false;
    const bool pressed = Entry(box, window->GetID((std::string(label) + "##Sidebar").c_str()), &hovered);
    const float rounding = font * 0.45f;
    if (selected) {
        HoneyPlate(window->DrawList, box.Min, box.Max, rounding);
    } else {
        window->DrawList->AddRectFilled(box.Min, box.Max, Paint(hovered ? kWood : Fade(kDark, 0.45f)), rounding);
    }
    const float width = ImGui::CalcTextSize(label, nullptr, true).x;
    DrawLabel(window->DrawList, ImVec2((box.Min.x + box.Max.x - width) / 2, box.Min.y + style.FramePadding.y), label,
              selected ? kHoneyText : kCream, selected ? kHoneyTextShadow : kDark);
    return pressed;
}

bool HoneyTheme::BeginModal(const char* title, ImGuiWindowFlags flags) {
    if (!sOn) {
        return ImGui::BeginPopupModal(title, nullptr, flags);
    }
    const float unit = ImGui::GetFontSize() / 20.0f, edge = 4 * unit;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10 * unit);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(26 * unit, 20 * unit));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(14 * unit, 9 * unit)); // the title bar's height
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, edge);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowTitleAlign, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, kComb);
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, kComb);
    ImGui::PushStyleColor(ImGuiCol_Border, kFrame);
    ImGui::PushStyleColor(ImGuiCol_Text, kHoneyText);
    const bool open = ImGui::BeginPopupModal(title, nullptr, flags);
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(5);
    if (!open) {
        return false;
    }
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    ImDrawList* list = window->DrawList;
    const ImVec2 min(window->Pos.x + edge, window->Pos.y + window->TitleBarHeight);
    const ImVec2 max = window->Pos + window->Size - ImVec2(edge, edge);
    list->PushClipRect(window->Pos, window->Pos + window->Size, false);
    Planks(list, min, max, unit, 64);
    Comb(list, ImVec2(window->Pos.x, min.y), ImVec2(window->Pos.x + window->Size.x, min.y), unit, 0.0f, 20 * unit, 64);
    list->PopClipRect();
    ImGui::Dummy(ImVec2(0, 14 * unit)); // clears the drips
    return true;
}

ImFont* HoneyTheme::LargestFont(ImFont* otherwise) {
    ImFont* font = GameEngine::Instance->fontHoneyLargest;
    return sOn && font != nullptr ? font : otherwise;
}

ImVec4 HoneyTheme::SearchColor(const ImVec4& otherwise) {
    return sOn ? ImVec4(0.25f, 0.12f, 0.03f, 0.9f) : otherwise;
}

ImVec4 HoneyTheme::OverlayColor(const ImVec4& otherwise) {
    return sOn ? Fade(kWindow, otherwise.w) : otherwise;
}

ImVec4 HoneyTheme::OverlayEdge(const ImVec4& otherwise) {
    return sOn ? kHoney : otherwise;
}

ImVec4 HoneyTheme::Writing(const ImVec4& otherwise) {
    const bool cool = otherwise.z > otherwise.x && otherwise.z >= otherwise.y;
    return sOn && cool ? Fade(kHoney, otherwise.w) : otherwise;
}
