#pragma once

#include "port/UI/LighthouseGui.hpp"
#include "port/UI/LighthouseMenu.h"
#include "port/UI/Notification.h"
#include "port/UI/UIWidgets.hpp"

namespace LighthouseGui {
extern std::shared_ptr<LighthouseMenu> mLighthouseMenu;
} // namespace LighthouseGui

namespace RetroAchievements::Port {

inline LighthouseGui::LighthouseMenu& MainMenu() {
    return *LighthouseGui::mLighthouseMenu;
}

inline void Popup(const std::string& title, const std::string& message, const std::string& confirm,
                  const std::string& cancel, std::function<void()> onConfirm) {
    LighthouseGui::RegisterPopup(title, message, confirm, cancel, std::move(onConfirm));
}

inline bool BeginIndicators(float& iconSize) {
    const int position = Notification::OverlayPosition();
    if (position == 4) {
        return false;
    }
    const bool right = position == 0 || position == 2;
    const bool bottom = position == 2 || position == 3;
    const float margin = Notification::kOverlayMargin;
    auto vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowViewport(vp->ID);
    ImGui::SetNextWindowPos(ImVec2(right ? vp->Pos.x + vp->Size.x - margin : vp->Pos.x + margin,
                                   bottom ? vp->Pos.y + vp->Size.y - margin : vp->Pos.y + margin),
                            ImGuiCond_Always, ImVec2(right ? 1.0f : 0.0f, bottom ? 1.0f : 0.0f));
    Notification::PushOverlayStyle();
    ImGui::Begin("RetroAchievementsIndicators", nullptr, Notification::kOverlayFlags);
    ImGui::SetWindowFontScale(Notification::OverlayScale());
    iconSize = Notification::OverlayIconSize();
    return true;
}

inline void EndIndicators() {
    ImGui::End();
    Notification::PopOverlayStyle();
}

} // namespace RetroAchievements::Port
