#include "Notification.h"
#include "port/UI/cvar_prefixes.h"
#include <libultraship/libultraship.h>
#include <fast/Fast3dGui.h>
#include <mutex>
#include <vector>

namespace Notification {

static uint32_t nextId = 0;
static std::vector<Options> notifications = {};
// Emit() runs on the game thread; Draw()/UpdateElement() run on the render thread.
static std::mutex notificationsMutex;

#define ABS(x) ((x) >= 0 ? (x) : -(x))

void Window::Draw() {
    auto vp = ImGui::GetMainViewport();

    const float margin = 30.0f;
    const float padding = 10.0f;

    int position = CVarGetInteger(CVAR_SETTING("Notifications.Position"), 3);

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

    ImGui::PushStyleColor(ImGuiCol_WindowBg,
                          ImVec4(0, 0, 0, CVarGetFloat(CVAR_SETTING("Notifications.BgOpacity"), 0.5f)));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,
                        ImVec2(8.0f * CVarGetFloat(CVAR_SETTING("Notifications.Size"), 1.8f), 6.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                        ImVec2(8.0f * CVarGetFloat(CVAR_SETTING("Notifications.Size"), 1.8f), 8.0f));

    // Render from a snapshot rather than the live vector, so a concurrent Emit() can
    // reallocate without invalidating anything this loop is reading.
    std::vector<Options> snapshot;
    {
        std::lock_guard<std::mutex> lock(notificationsMutex);
        snapshot = notifications;
    }

    for (size_t index = 0; index < snapshot.size(); ++index) {
        auto& notification = snapshot[index];
        int inverseIndex = -ABS((int)index - (int)(snapshot.size() - 1));

        ImGui::SetNextWindowViewport(vp->ID);
        if (notification.remainingTime < 4.0f) {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, (notification.remainingTime - 1) / 3.0f);
        } else {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1.0f);
        }

        ImGui::Begin(("notification#" + std::to_string(notification.id)).c_str(), nullptr,
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing |
                         ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
                         ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoScrollbar);

        ImGui::SetWindowFontScale(CVarGetFloat(CVAR_SETTING("Notifications.Size"), 1.8f));

        ImVec2 notificationPos;
        float heightOffset = (ImGui::GetWindowSize().y + padding) * index;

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
        ImGui::AlignTextToFramePadding();

        if (notification.itemIcon != nullptr) {
            const float iconSize = notification.stacked
                                       ? ImGui::GetTextLineHeight() * 2 + ImGui::GetStyle().ItemSpacing.y
                                       : 22 * CVarGetFloat(CVAR_SETTING("Notifications.Size"), 1.8f);
            ImGui::Image(
                std::static_pointer_cast<Fast::Fast3dGui>(Ship::Context::GetRawInstance()->GetWindow()->GetGui())
                    ->GetTextureByName(notification.itemIcon),
                ImVec2(iconSize, iconSize));
            ImGui::SameLine();
        }
        if (notification.stacked) {
            ImGui::BeginGroup();
        }
        if (!notification.prefix.empty()) {
            ImGui::TextColored(notification.prefixColor, "%s", notification.prefix.c_str());
            if (!notification.stacked) {
                ImGui::SameLine();
            }
        }
        ImGui::TextColored(notification.messageColor, "%s", notification.message.c_str());
        if (!notification.suffix.empty()) {
            ImGui::SameLine();
            ImGui::TextColored(notification.suffixColor, "%s", notification.suffix.c_str());
        }
        if (notification.stacked) {
            ImGui::EndGroup();
        }

        ImGui::End();
        ImGui::PopStyleVar();
    }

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

void Emit(Options notification) {
    if (notification.remainingTime == 0.0f) {
        notification.remainingTime = CVarGetFloat(CVAR_SETTING("Notifications.Duration"), 10.0f);
    }
    {
        std::lock_guard<std::mutex> lock(notificationsMutex);
        notification.id = nextId++;
        notifications.push_back(notification);
    }
    if (!notification.mute) {
        // TODO: play game notification sound
    }
}

} // namespace Notification
