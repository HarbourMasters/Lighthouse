#pragma once

#include <imgui.h>

namespace HoneyTheme {
bool On();
void Apply();
float Rounding(float otherwise);
float Border(float otherwise);
ImVec4 BorderColor(const ImVec4& otherwise);
float Panel(ImDrawList* list, const ImVec2& min, const ImVec2& max, float headerBottom);
void Divider(ImDrawList* list, const ImVec2& min, const ImVec2& max);
void CheckBox(ImDrawList* list, const ImVec2& min, const ImVec2& max, bool on, bool mixed, bool hovered);
bool HeaderEntry(const char* label, bool selected);
bool SidebarEntry(const char* label, bool selected);
bool BeginModal(const char* title, ImGuiWindowFlags flags);
ImFont* LargestFont(ImFont* otherwise);
ImVec4 SearchColor(const ImVec4& otherwise);
ImVec4 OverlayColor(const ImVec4& otherwise);
ImVec4 OverlayEdge(const ImVec4& otherwise);
ImVec4 Writing(const ImVec4& otherwise);
} // namespace HoneyTheme
