#include "Notification.h"
#include "port/UI/cvar_prefixes.h"
#include "port/UI/HoneyTheme.h"
#include <libultraship/libultraship.h>
#include <fast/Fast3dGui.h>
#include <algorithm>
#include <mutex>
#include <vector>

namespace Notification {

static constexpr size_t kLogSize = 200;

static uint32_t nextId = 0;
static std::vector<Options> notifications = {};
static std::vector<Options> notificationLog = {};
// Emit() runs on the game thread; Draw()/UpdateElement() run on the render thread.
static std::mutex notificationsMutex;

#define ABS(x) ((x) >= 0 ? (x) : -(x))

static size_t FindLineEnd(const std::string& text, size_t start, float room) {
    size_t end = text.size();
    while (ImGui::CalcTextSize(&text[start], &text[end]).x > room) {
        end = text.rfind(' ', end - 1);
        if (end == std::string::npos || end <= start) {
            return start;
        }
    }
    return end;
}

static void DrawWrappedText(const ImVec4& color, const std::string& text, float left, float right) {
    size_t start = 0;
    while (start < text.size()) {
        const float x = ImGui::GetCursorPosX();
        size_t end = FindLineEnd(text, start, right - x);
        if (end == start && x > left) {
            ImGui::NewLine();
            ImGui::SetCursorPosX(left);
            continue;
        }
        if (end == start) {
            end = std::min(text.find(' ', start + 1), text.size());
        }
        ImGui::TextColored(color, "%.*s", (int)(end - start), &text[start]);
        start = text.find_first_not_of(' ', end);
        if (start < text.size()) {
            ImGui::SetCursorPosX(left);
        }
    }
}

static void DrawNotificationText(const Options& notification, bool stacked, float left, float right) {
    if (!notification.prefix.empty()) {
        DrawWrappedText(HoneyTheme::Writing(notification.prefixColor), notification.prefix, left, right);
        if (!stacked) {
            ImGui::SameLine();
        }
    }
    DrawWrappedText(notification.messageColor, notification.message, left, right);
    if (!notification.suffix.empty()) {
        ImGui::SameLine();
        DrawWrappedText(notification.suffixColor, notification.suffix, left, right);
    }
    if (notification.count > 1) {
        ImGui::SameLine();
        DrawWrappedText(notification.messageColor, "x" + std::to_string(notification.count), left, right);
    }
}

void Window::Draw() {
    auto vp = ImGui::GetMainViewport();

    const float margin = kOverlayMargin;
    const float padding = 10.0f;

    int position = OverlayPosition();

    // Top Left
    ImVec2 basePosition;
    switch (position) {
        case 0: // Top Left
            basePosition = ImVec2(vp->Pos.x + margin, vp->Pos.y + margin);
            break;
        case 1: // Top Right
            basePosition = ImVec2(vp->Pos.x + vp->Size.x - margin, vp->Pos.y + margin);
            break;
        case 2: // Bottom Left
            basePosition = ImVec2(vp->Pos.x + margin, vp->Pos.y + vp->Size.y - margin);
            break;
        case 3: // Bottom Right
            basePosition = ImVec2(vp->Pos.x + vp->Size.x - margin, vp->Pos.y + vp->Size.y - margin);
            break;
        case 4: // Hidden
            return;
    }

    PushOverlayStyle();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f * OverlayScale(), 6.0f));

    // Render from a snapshot rather than the live vector, so a concurrent Emit() can
    // reallocate without invalidating anything this loop is reading.
    std::vector<Options> snapshot;
    {
        std::lock_guard<std::mutex> lock(notificationsMutex);
        snapshot = notifications;
    }

    float heightOffset = 0.0f;
    for (size_t index = 0; index < snapshot.size(); ++index) {
        auto& notification = snapshot[index];
        int inverseIndex = -ABS((int)index - (int)(snapshot.size() - 1));

        ImGui::SetNextWindowViewport(vp->ID);
        if (notification.remainingTime < 4.0f) {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, (notification.remainingTime - 1) / 3.0f);
        } else {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1.0f);
        }

        ImGui::Begin(("notification#" + std::to_string(notification.id)).c_str(), nullptr, kOverlayFlags);

        ImGui::SetWindowFontScale(OverlayScale());

        ImVec2 notificationPos;

        switch (position) {
            case 0: // Top Left
                notificationPos = ImVec2(basePosition.x, basePosition.y + heightOffset);
                break;
            case 1: // Top Right
                notificationPos = ImVec2(basePosition.x - ImGui::GetWindowSize().x, basePosition.y + heightOffset);
                break;
            case 2: // Bottom Left
                notificationPos = ImVec2(basePosition.x, basePosition.y - heightOffset - ImGui::GetWindowSize().y);
                break;
            case 3: // Bottom Right
                notificationPos = ImVec2(basePosition.x - ImGui::GetWindowSize().x,
                                         basePosition.y - heightOffset - ImGui::GetWindowSize().y);
                break;
        }

        ImGui::SetWindowPos(notificationPos);
        heightOffset += ImGui::GetWindowSize().y + padding;
        ImGui::AlignTextToFramePadding();

        if (notification.itemIcon != nullptr) {
            const float iconSize = notification.stacked
                                       ? ImGui::GetTextLineHeight() * 2 + ImGui::GetStyle().ItemSpacing.y
                                       : OverlayIconSize();
            ImGui::Image(
                std::static_pointer_cast<Fast::Fast3dGui>(Ship::Context::GetRawInstance()->GetWindow()->GetGui())
                    ->GetTextureByName(notification.itemIcon),
                ImVec2(iconSize, iconSize));
            ImGui::SameLine();
        }
        if (notification.stacked) {
            ImGui::BeginGroup();
        }
        const float left = ImGui::GetCursorPosX();
        const float right = vp->Size.x - 2 * margin - ImGui::GetStyle().WindowPadding.x;
        DrawNotificationText(notification, notification.stacked, left, right);
        if (notification.stacked) {
            ImGui::EndGroup();
        }

        ImGui::End();
        ImGui::PopStyleVar();
    }

    ImGui::PopStyleVar();
    PopOverlayStyle();
}

int OverlayPosition() {
    return CVarGetInteger(CVAR_SETTING("Notifications.Position"), 3);
}

float OverlayScale() {
    return CVarGetFloat(CVAR_SETTING("Notifications.Size"), 1.8f);
}

float OverlayIconSize() {
    return 22 * OverlayScale();
}

void PushOverlayStyle() {
    const bool honey = HoneyTheme::On();
    const float opacity = CVarGetFloat(CVAR_SETTING("Notifications.BgOpacity"), 0.5f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, HoneyTheme::OverlayColor(ImVec4(0, 0, 0, opacity)));
    ImGui::PushStyleColor(ImGuiCol_Border, HoneyTheme::OverlayEdge(ImVec4(0, 0, 0, 0)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, honey ? 6.0f * OverlayScale() : 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f * OverlayScale(), 8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,
                        honey ? std::max(2.0f, 1.5f * OverlayScale()) : ImGui::GetStyle().WindowBorderSize);
}

void PopOverlayStyle() {
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

void Window::UpdateElement() {
    std::lock_guard<std::mutex> lock(notificationsMutex);
    for (int index = 0; index < notifications.size(); ++index) {
        auto& notification = notifications[index];

        // decrement remainingTime
        notification.remainingTime -= ImGui::GetIO().DeltaTime;

        // remove notification if it has expired
        if (notification.remainingTime <= 0) {
            notifications.erase(notifications.begin() + index);
            --index;
        }
    }
}

void LogWindow::Draw() {
    PushOverlayStyle();
    GuiWindow::Draw();
    PopOverlayStyle();
}

void LogWindow::DrawElement() {
    if (ImGui::BeginChild("NotificationLog")) {
        std::lock_guard<std::mutex> lock(notificationsMutex);
        if (notificationLog.empty()) {
            ImGui::TextDisabled("No notifications yet.");
        }
        for (auto it = notificationLog.rbegin(); it != notificationLog.rend(); ++it) {
            char time[16];
            std::strftime(time, sizeof(time), "%H:%M", std::localtime(&it->time));
            ImGui::TextDisabled("%s", time);
            ImGui::SameLine();
            const float left = ImGui::GetCursorPosX();
            DrawNotificationText(*it, false, left, left + ImGui::GetContentRegionAvail().x);
        }
    }
    ImGui::EndChild();
}

static void Add(std::vector<Options>& list, const Options& notification) {
    Options* newest = list.empty() ? nullptr : &list.back();
    if (newest != nullptr && newest->prefix == notification.prefix && newest->message == notification.message &&
        newest->suffix == notification.suffix && newest->itemIcon == notification.itemIcon) {
        newest->count++;
        newest->remainingTime = notification.remainingTime;
        newest->time = notification.time;
    } else {
        list.push_back(notification);
    }
}

void Emit(Options notification) {
    if (notification.remainingTime == 0.0f) {
        notification.remainingTime = CVarGetFloat(CVAR_SETTING("Notifications.Duration"), 10.0f);
    }
    notification.time = std::time(nullptr);
    {
        std::lock_guard<std::mutex> lock(notificationsMutex);
        notification.id = nextId++;
        Add(notifications, notification);
        Add(notificationLog, notification);
        if (notificationLog.size() > kLogSize) {
            notificationLog.erase(notificationLog.begin());
        }
    }
    if (!notification.mute) {
        // TODO: play game notification sound
    }
}

} // namespace Notification
