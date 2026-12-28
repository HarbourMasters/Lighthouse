#pragma once

#ifdef __cplusplus

#include <string>
#include <cstdint>
#include <ctime>
#include <ship/window/gui/GuiWindow.h>
namespace Notification {

struct Options {
    uint32_t id = 0;
    const char* itemIcon = nullptr;
    std::string prefix = "";
    ImVec4 prefixColor = ImVec4(0.5f, 0.5f, 1.0f, 1.0f);
    std::string message = "";
    ImVec4 messageColor = ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
    std::string suffix = "";
    ImVec4 suffixColor = ImVec4(1.0f, 0.5f, 0.5f, 1.0f);
    float remainingTime = 0.0f; // Seconds
    bool mute = false;
    bool stacked = false;
    uint32_t count = 1;
    std::time_t time = 0;
};

class Window : public Ship::GuiWindow {
public:
    using GuiWindow::GuiWindow;

    void InitElement() override{};
    void DrawElement() override{};
    void Draw() override;
    void UpdateElement() override;
};

class LogWindow : public Ship::GuiWindow {
public:
    using GuiWindow::GuiWindow;

    void InitElement() override{};
    void DrawElement() override;
    void Draw() override;
    void UpdateElement() override{};
};

void Emit(Options notification);

inline constexpr ImGuiWindowFlags kOverlayFlags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNav |
                                                  ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoResize |
                                                  ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
                                                  ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoInputs |
                                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar;
inline constexpr float kOverlayMargin = 30.0f;
int OverlayPosition();
float OverlayScale();
float OverlayIconSize();
void PushOverlayStyle();
void PopOverlayStyle();

} // namespace Notification

#endif // __cplusplus