#ifdef USE_RETROACHIEVEMENTS

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <functional>
#include <vector>

#include <SDL2/SDL.h>
#include <libultraship/libultraship.h>
#include <fast/Fast3dGui.h>
#include <imgui_internal.h>

#include "port/RetroAchievements/Badges.h"
#include "port/RetroAchievements/Library.h"
#include "port/RetroAchievements/RetroAchievements.h"
#include "port/RetroAchievements/Sounds.h"
#include "port/UI/LighthouseGui.hpp"
#include "port/UI/LighthouseMenu.h"
#include "port/UI/UIWidgets.hpp"
#include "port/UI/cvar_prefixes.h"

namespace LighthouseGui {
extern std::shared_ptr<LighthouseMenu> mLighthouseMenu;
} // namespace LighthouseGui

namespace {

std::string sUsername;
std::string sPassword;
bool sAddingAccount = false;
std::string sSelectedProfile;
uint32_t sOpenGame = 0; // the set the Achievements page shows, or 0 for the list of sets

void LoginError() {
    const std::string error = RetroAchievements::GetLoginError();
    if (error.empty()) {
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Red), "%s", error.c_str());
    ImGui::PopTextWrapPos();
    if (UIWidgets::Button("Dismiss##LoginError", UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
        RetroAchievements::DismissLoginError();
    }
}

void LoginForm(RetroAchievements::LoginState state) {
    using namespace RetroAchievements;
    ImGui::SeparatorText("Log In");
    ImGui::TextWrapped("Lighthouse plays in casual mode and never stores your password.");
    ImGui::Spacing();

    ImGui::BeginDisabled(state == LoginState::LoggingIn);
    ImGui::Text("Username");
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    UIWidgets::InputString("##RAUsername", &sUsername, UIWidgets::InputOptions().Color(THEME_COLOR));
    ImGui::Text("Password");
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    UIWidgets::InputString("##RAPassword", &sPassword, UIWidgets::InputOptions().IsSecret(true).Color(THEME_COLOR));
    ImGui::Spacing();

    ImGui::BeginDisabled(sUsername.empty() || sPassword.empty());
    UIWidgets::PushStyleButton(UIWidgets::ColorValues.at(UIWidgets::Colors::Green));
    if (ImGui::Button(state == LoginState::LoggingIn ? "Logging In..." : "Log In", ImVec2(-1.0f, 0.0f))) {
        Login(sUsername, sPassword);
        sPassword.clear();
        sAddingAccount = false;
    }
    UIWidgets::PopStyleButton();
    ImGui::EndDisabled();
    ImGui::EndDisabled();

    LoginError();
}

// Empty uses the default, which the placeholder shows.
void FolderInput(const char* label, const char* cvar, std::string placeholder) {
    std::string folder = CVarGetString(cvar, "");
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    if (UIWidgets::InputString(label, &folder,
                               UIWidgets::InputOptions().PlaceholderText(std::move(placeholder)).Color(THEME_COLOR))) {
        CVarSetString(cvar, folder.c_str());
        Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    }
}

ImVec2 HalfRow() {
    return ImVec2((ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2, 0);
}

void DrawTexture(const char* texture, float size) {
    if (texture == nullptr) {
        ImGui::Dummy(ImVec2(size, size));
        return;
    }
    auto gui = std::static_pointer_cast<Fast::Fast3dGui>(Ship::Context::GetRawInstance()->GetWindow()->GetGui());
    ImGui::Image(gui->GetTextureByName(texture), ImVec2(size, size));
}

void SavedProfiles(const std::string& current) {
    using namespace RetroAchievements;
    std::vector<std::string> others;
    for (const std::string& name : GetProfiles()) {
        if (name != current) {
            others.push_back(name);
        }
    }
    if (others.empty()) {
        return;
    }
    if (std::find(others.begin(), others.end(), sSelectedProfile) == others.end()) {
        sSelectedProfile = others.front();
    }

    ImGui::SeparatorText("Saved Profiles");
    ImGui::BeginDisabled(GetLoginState() == LoginState::LoggingIn);
    UIWidgets::PushStyleCombobox(THEME_COLOR);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    if (ImGui::BeginCombo("##SavedProfile", sSelectedProfile.c_str())) {
        for (const std::string& name : others) {
            if (ImGui::Selectable(name.c_str(), name == sSelectedProfile)) {
                sSelectedProfile = name;
            }
        }
        ImGui::EndCombo();
    }
    UIWidgets::PopStyleCombobox();

    const ImVec2 half = HalfRow();
    // The login form above has a Log In button too.
    if (UIWidgets::Button(current.empty() ? "Log In##SavedProfile" : "Switch##SavedProfile",
                          UIWidgets::ButtonOptions().Size(half).Color(THEME_COLOR))) {
        SwitchProfile(sSelectedProfile);
    }
    ImGui::SameLine();
    UIWidgets::PushStyleButton(UIWidgets::ColorValues.at(UIWidgets::Colors::Red));
    if (ImGui::Button("Forget##SavedProfile", half)) {
        ForgetProfile(sSelectedProfile);
    }
    UIWidgets::PopStyleButton();
    ImGui::EndDisabled();
}

void AccountMenu(WidgetInfo& info) {
    using namespace RetroAchievements;
    const LoginState state = GetLoginState();
    if (state != LoginState::LoggedIn) {
        LoginForm(state);
        SavedProfiles("");
        return;
    }

    const rc_client_user_t* user = rc_client_get_user_info(GetClient());
    if (user == nullptr) {
        return;
    }
    // Logging out below clears the user.
    const std::string username = user->username;
    ImGui::SeparatorText("Account");
    DrawTexture(Badges::AvatarTexture(username), ImGui::GetFontSize() * 4.0f);
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::Text("%s", user->display_name);
    ImGui::Text("%u casual points", user->score_softcore);
    ImGui::TextDisabled("%u hardcore points", user->score);
    if (user->num_unread_messages > 0) {
        ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Orange), "%u unread message%s",
                           user->num_unread_messages, user->num_unread_messages == 1 ? "" : "s");
    }
    ImGui::EndGroup();

    const ImVec2 half = HalfRow();
    if (UIWidgets::Button("View Profile", UIWidgets::ButtonOptions().Size(half).Color(THEME_COLOR))) {
        SDL_OpenURL(("https://retroachievements.org/user/" + username).c_str());
    }
    ImGui::SameLine();
    UIWidgets::PushStyleButton(UIWidgets::ColorValues.at(UIWidgets::Colors::Red));
    if (ImGui::Button("Log Out", half)) {
        Logout();
    }
    UIWidgets::PopStyleButton();
    ImGui::SetItemTooltip("Forgets this account on this machine.");

    if (sAddingAccount) {
        LoginForm(state);
        if (UIWidgets::Button("Cancel", UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
            sAddingAccount = false;
        }
    } else {
        LoginError();
        if (UIWidgets::Button("Add Account", UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
            DismissLoginError();
            sAddingAccount = true;
        }
    }
    SavedProfiles(username);
}

void ConfigMenu(WidgetInfo& info) {
    using namespace RetroAchievements;
    ImGui::SeparatorText("RetroAchievements Mode");
    ImGui::TextWrapped("New files started with the mode on play for achievements, and keep doing so with it off. While "
                       "the mode is on or one of those files is loaded, anything that could affect an achievement is "
                       "turned off and locked.");
    const bool modeOn = CVarGetInteger(CVAR_RA("Mode"), 0) != 0;
    const bool loggedIn = GetLoginState() == LoginState::LoggedIn;
    const std::string blocker = Port::ModeBlocker();
    ImGui::BeginDisabled((!modeOn && (!loggedIn || !blocker.empty())) || (modeOn && IsRetroAchievementsFileInPlay()));
    UIWidgets::CVarCheckbox("RetroAchievements Mode", CVAR_RA("Mode"), UIWidgets::CheckboxOptions().Color(THEME_COLOR));
    ImGui::EndDisabled();
    if (!modeOn && !loggedIn) {
        ImGui::TextDisabled("Log in under Account first.");
    } else if (!modeOn && !blocker.empty()) {
        ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Orange), "%s", blocker.c_str());
    }
    const std::string changes = GetLockChanges();
    if (IsModeActive() && !changes.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("Turned off when the mode started: %s", changes.c_str());
        ImGui::PopTextWrapPos();
    }

    ImGui::SeparatorText("Notifications");
    UIWidgets::CVarCheckbox("Show Progress", CVAR_RA("ProgressNotifications"),
                            UIWidgets::CheckboxOptions().Color(THEME_COLOR).DefaultValue(true));
    ImGui::TextDisabled("Shows the count toward an achievement each time it goes up.");

    ImGui::SeparatorText("Unlock Sound");
    std::string current = CVarGetString(CVAR_RA("UnlockSoundName"), "");
    if (current.empty()) {
        current = Sounds::Default();
    }
    UIWidgets::PushStyleCombobox(THEME_COLOR);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    if (ImGui::BeginCombo("##UnlockSound", current.c_str())) {
        if (ImGui::IsWindowAppearing()) {
            Sounds::Refresh();
        }
        for (const std::string& name : Sounds::List()) {
            if (ImGui::Selectable(name.c_str(), name == current)) {
                CVarSetString(CVAR_RA("UnlockSoundName"), name.c_str());
                Sounds::Preload(name);
                Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            }
        }
        ImGui::EndCombo();
    }
    UIWidgets::PopStyleCombobox();

    ImGui::Text("Sounds Folder");
    FolderInput("##RASoundFolder", CVAR_RA("SoundFolder"), Sounds::DefaultFolder());
    if (UIWidgets::Button("Open Sounds Folder", UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
        const std::filesystem::path folder = Sounds::CustomFolder();
        std::error_code error;
        std::filesystem::create_directories(folder, error);
        SDL_OpenURL(("file:///" + std::filesystem::absolute(folder).string()).c_str());
    }
    ImGui::TextDisabled("Put .ogg or .wav files there.");

    ImGui::SeparatorText("Badges");
    ImGui::Text("Badge Folder");
    FolderInput("##RABadgeFolder", CVAR_RA("BadgeFolder"), Badges::DefaultFolder());
    ImGui::TextDisabled("Use RetroArch's thumbnails/cheevos/badges folder to share its badges.");
    if (loggedIn) {
        if (const Badges::DownloadProgress downloads = Badges::Downloads(); downloads.total > 0) {
            const std::string progress =
                "Downloading " + std::to_string(downloads.done) + " of " + std::to_string(downloads.total);
            ImGui::ProgressBar((float)downloads.done / downloads.total, ImVec2(-1.0f, 0.0f), progress.c_str());
        } else if (UIWidgets::Button("Download All Badges", UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
            Library::PreloadBadges();
        }
    }

    ImGui::SeparatorText("Testing");
    bool testMode = IsTestMode();
    if (UIWidgets::Checkbox("Test Mode", &testMode, UIWidgets::CheckboxOptions().Color(THEME_COLOR))) {
        SetTestMode(testMode);
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled(
        "Replays the achievements you've unlocked without sending anything to RetroAchievements. It turns off "
        "when Lighthouse closes.");
    ImGui::PopTextWrapPos();
    const ImVec2 half = HalfRow();
    if (UIWidgets::Button("Test Unlock", UIWidgets::ButtonOptions().Size(half).Color(THEME_COLOR))) {
        TestUnlockToast();
    }
    ImGui::SameLine();
    if (UIWidgets::Button("Test Mastery", UIWidgets::ButtonOptions().Size(half).Color(THEME_COLOR))) {
        TestMasteryToast();
    }
}

std::string Date(time_t time) {
    char date[32] = {};
    std::strftime(date, sizeof(date), "%b %d, %Y", std::localtime(&time));
    return date;
}

// Sets use emoji as icons, and the font has none.
std::string WithoutMissingGlyphs(const std::string& text) {
    ImFont* font = ImGui::GetFont();
    std::string kept;
    const char* end = text.c_str() + text.size();
    for (const char* at = text.c_str(); at < end;) {
        unsigned int c = 0;
        const int length = ImTextCharFromUtf8(&c, at, end);
        if (font->FindGlyphNoFallback((ImWchar)c) != nullptr) {
            kept.append(at, length);
        }
        at += length;
    }
    return kept;
}

void TypeTag(uint8_t type) {
    switch (type) {
        case RC_CLIENT_ACHIEVEMENT_TYPE_MISSABLE:
            ImGui::SameLine();
            ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Orange), "Missable");
            break;
        case RC_CLIENT_ACHIEVEMENT_TYPE_PROGRESSION:
            ImGui::SameLine();
            ImGui::TextDisabled("Progression");
            break;
        case RC_CLIENT_ACHIEVEMENT_TYPE_WIN:
            ImGui::SameLine();
            ImGui::TextDisabled("Win Condition");
            break;
        default:
            break;
    }
}

void Achievement(uint32_t id, const char* title, uint32_t points, uint8_t type, const char* description,
                 const char* badge, float iconSize, const std::function<void()>& details) {
    ImGui::PushID((int)id);
    DrawTexture(badge, iconSize);
    ImGui::SameLine();
    ImGui::BeginGroup();
    if (ImGui::TextLink(title)) {
        SDL_OpenURL(("https://retroachievements.org/achievement/" + std::to_string(id)).c_str());
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(%u)", points);
    TypeTag(type);
    ImGui::TextWrapped("%s", description);
    details();
    ImGui::EndGroup();
    ImGui::PopID();
}

void SetHeader(uint32_t gameId, const char* title, const char* badge, uint32_t unlocked, uint32_t total,
               uint32_t pointsUnlocked, uint32_t points, float iconSize, const std::function<void()>& details) {
    DrawTexture(badge, iconSize);
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::TextUnformatted(title);
    ImGui::Text("%u of %u achievements, %u of %u points", unlocked, total, pointsUnlocked, points);
    ImGui::ProgressBar(total ? (float)unlocked / total : 0.0f, ImVec2(-1.0f, 0.0f));
    details();
    if (UIWidgets::Button("View Game", UIWidgets::ButtonOptions().Color(THEME_COLOR))) {
        SDL_OpenURL(("https://retroachievements.org/game/" + std::to_string(gameId)).c_str());
    }
    ImGui::TextDisabled("Achievement not working? Report it on");
    ImGui::SameLine();
    if (ImGui::TextLink("Lighthouse's issue tracker")) {
        SDL_OpenURL("https://github.com/HarbourMasters/Lighthouse/issues");
    }
    ImGui::EndGroup();
}

void LoadedSet(rc_client_t* client, float iconSize) {
    using namespace RetroAchievements;
    if (!IsClientRecognized()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Orange),
                           "RetroAchievements doesn't recognize this Lighthouse build yet. Unlocks still count.");
        ImGui::PopTextWrapPos();
    }
    rc_client_user_game_summary_t summary;
    rc_client_get_user_game_summary(client, &summary);
    const rc_client_game_t* game = rc_client_get_game_info(client);
    SetHeader(game->id, game->title, GetGameBadge(), summary.num_unlocked_achievements, summary.num_core_achievements,
              summary.points_unlocked, summary.points_core, iconSize, [&] {
                  if (summary.num_unsupported_achievements > 0) {
                      ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Orange),
                                         "%u not supported by Lighthouse yet", summary.num_unsupported_achievements);
                  }
                  if (summary.beaten_time != 0) {
                      ImGui::Text("Beaten %s", Date(summary.beaten_time).c_str());
                  }
              });

    rc_client_achievement_list_t* list = rc_client_create_achievement_list(
        client, RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE, RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_PROGRESS);
    for (uint32_t i = 0; i < list->num_buckets; i++) {
        const rc_client_achievement_bucket_t& bucket = list->buckets[i];
        bool headed = false;
        for (uint32_t j = 0; j < bucket.num_achievements; j++) {
            const rc_client_achievement_t* achievement = bucket.achievements[j];
            if (IsClientWarning(achievement->id)) {
                continue;
            }
            if (!headed) {
                ImGui::SeparatorText(bucket.label);
                headed = true;
            }
            Achievement(
                achievement->id, achievement->title, achievement->points, achievement->type, achievement->description,
                Badges::Texture(std::string(achievement->badge_name) + (achievement->unlocked ? "" : "_lock")),
                iconSize, [&] {
                    if (bucket.bucket_type == RC_CLIENT_ACHIEVEMENT_BUCKET_UNSUPPORTED) {
                        ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Orange), "Not supported yet");
                    } else if (!achievement->unlocked && achievement->measured_progress[0] != '\0') {
                        ImGui::ProgressBar(achievement->measured_percent / 100.0f, ImVec2(-1.0f, 0.0f),
                                           achievement->measured_progress);
                    }
                    if (achievement->unlocked) {
                        ImGui::TextDisabled("Unlocked %s - %.1f%% unlock rate", Date(achievement->unlock_time).c_str(),
                                            achievement->rarity);
                    } else {
                        ImGui::TextDisabled("%.1f%% unlock rate", achievement->rarity);
                    }
                });
        }
    }
    rc_client_destroy_achievement_list(list);
}

// Without unlock dates: the only request that returns them also starts a session.
void BrowsedSet(const RetroAchievements::Library::Game& game, float iconSize) {
    using namespace RetroAchievements;
    const Library::Set set = Library::GetSet(game.id);
    uint32_t unlocked = 0;
    uint32_t pointsUnlocked = 0;
    uint32_t points = 0;
    for (const Library::Achievement& achievement : set.achievements) {
        points += achievement.points;
        if (achievement.unlocked) {
            unlocked++;
            pointsUnlocked += achievement.points;
        }
    }
    SetHeader(game.id, game.title.c_str(), Badges::Texture(game.badge), unlocked, (uint32_t)set.achievements.size(),
              pointsUnlocked, points, iconSize, [&] {
                  if (!game.installed) {
                      ImGui::TextDisabled("Not installed");
                  }
              });

    if (set.loading) {
        ImGui::TextDisabled("Loading...");
        return;
    }
    if (!set.error.empty()) {
        ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Orange), "Couldn't load the set: %s",
                           set.error.c_str());
        if (UIWidgets::Button("Retry", UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline))) {
            Library::RetrySet(game.id);
        }
        return;
    }
    if (set.achievements.empty()) {
        ImGui::TextDisabled("This set has no achievements yet.");
        return;
    }
    for (const bool section : { true, false }) {
        bool headed = false;
        for (const Library::Achievement& achievement : set.achievements) {
            if (achievement.unlocked != section) {
                continue;
            }
            if (!headed) {
                ImGui::SeparatorText(section ? "Unlocked" : "Locked");
                headed = true;
            }
            Achievement(achievement.id, achievement.title.c_str(), achievement.points, achievement.type,
                        achievement.description.c_str(),
                        Badges::Texture(achievement.badge + (achievement.unlocked ? "" : "_lock")), iconSize, [&] {
                            if (achievement.unlocked) {
                                ImGui::TextDisabled("Unlocked - %.1f%% unlock rate", achievement.rarity);
                            } else {
                                ImGui::TextDisabled("%.1f%% unlock rate", achievement.rarity);
                            }
                        });
        }
    }
}

void SetList(rc_client_t* client, float iconSize) {
    using namespace RetroAchievements;
    const uint32_t loaded = rc_client_is_game_loaded(client) ? rc_client_get_game_info(client)->id : 0;
    std::vector<Library::Game> games = Library::GetGames();
    std::stable_sort(games.begin(), games.end(), [loaded](const Library::Game& a, const Library::Game& b) {
        return std::make_pair(a.id != loaded, !a.installed) < std::make_pair(b.id != loaded, !b.installed);
    });
    UIWidgets::CVarCheckbox("Hide Sets Without Achievements", CVAR_RA("HideEmptySets"),
                            UIWidgets::CheckboxOptions().Color(THEME_COLOR).DefaultValue(true));
    const bool hideEmpty = CVarGetInteger(CVAR_RA("HideEmptySets"), 1);
    if (const std::string error = Library::GetGamesError(); games.empty() && !error.empty()) {
        ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Orange), "Couldn't load the sets: %s",
                           error.c_str());
        if (UIWidgets::Button("Retry", UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline))) {
            Library::RetryGames();
        }
    } else if (games.empty()) {
        ImGui::TextDisabled("Loading...");
    }
    for (const Library::Game& game : games) {
        if (hideEmpty && game.counted && game.total == 0 && game.id != loaded) {
            continue;
        }
        uint32_t unlocked = game.unlocked;
        uint32_t total = game.total;
        if (game.id == loaded) {
            rc_client_user_game_summary_t summary;
            rc_client_get_user_game_summary(client, &summary);
            unlocked = summary.num_unlocked_achievements;
            total = summary.num_core_achievements;
        }
        ImGui::PushID((int)game.id);
        if (!game.installed) {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
        }
        const ImVec2 start = ImGui::GetCursorPos();
        if (ImGui::Selectable("##set", false, ImGuiSelectableFlags_AllowOverlap, ImVec2(0.0f, iconSize))) {
            sOpenGame = game.id;
        }
        ImGui::SetCursorPos(start);
        DrawTexture(Badges::Texture(game.badge), iconSize);
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::TextUnformatted(game.title.empty() ? "Loading..." : game.title.c_str());
        if (game.id == loaded) {
            ImGui::SameLine();
            ImGui::TextColored(UIWidgets::ColorValues.at(UIWidgets::Colors::Green), "Playing");
        } else if (!game.installed) {
            ImGui::SameLine();
            ImGui::TextDisabled("Not installed");
        }
        if (total > 0) {
            const std::string progress = std::to_string(unlocked) + " of " + std::to_string(total);
            ImGui::ProgressBar((float)unlocked / total, ImVec2(-1.0f, 0.0f), progress.c_str());
        }
        ImGui::EndGroup();
        if (!game.installed) {
            ImGui::PopStyleVar();
        }
        ImGui::PopID();
    }
}

void AchievementsMenu(WidgetInfo& info) {
    using namespace RetroAchievements;
    rc_client_t* client = GetClient();
    ImGui::TextWrapped("%s", GetSessionStatus().c_str());
    if (const std::string presence = WithoutMissingGlyphs(GetRichPresence()); !presence.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", presence.c_str());
        ImGui::PopTextWrapPos();
    }
    if (GetLoginState() != LoginState::LoggedIn) {
        sOpenGame = 0;
        return;
    }
    ImGui::Spacing();
    const float iconSize = ImGui::GetFontSize() * 3.0f;
    if (sOpenGame == 0) {
        SetList(client, iconSize);
        return;
    }
    if (UIWidgets::Button("< All Sets", UIWidgets::ButtonOptions().Size(UIWidgets::Sizes::Inline))) {
        sOpenGame = 0;
        return;
    }
    if (rc_client_is_game_loaded(client) && rc_client_get_game_info(client)->id == sOpenGame) {
        LoadedSet(client, iconSize);
        return;
    }
    for (const Library::Game& game : Library::GetGames()) {
        if (game.id == sOpenGame) {
            BrowsedSet(game, iconSize);
        }
    }
}

class IndicatorWindow : public Ship::GuiWindow {
public:
    using GuiWindow::GuiWindow;

    void InitElement() override {
    }
    void DrawElement() override {
    }
    void UpdateElement() override {
    }
    void Draw() override;
};

// On the notifications' edge of the screen, in the other corner.
void IndicatorWindow::Draw() {
    using namespace RetroAchievements;
    const int position = CVarGetInteger(CVAR_SETTING("Notifications.Position"), 3);
    if (position == 4) { // Hidden
        return;
    }
    const std::vector<std::string> challenges = GetChallengeBadges();
    ProgressIndicator progress;
    if (CVarGetInteger(CVAR_RA("ProgressNotifications"), 1)) {
        progress = GetProgressIndicator();
    }
    const Badges::DownloadProgress downloads = Badges::Downloads();
    if (challenges.empty() && progress.progress.empty() && downloads.total == 0) {
        return;
    }
    const bool right = position == 0 || position == 2;
    const bool bottom = position == 2 || position == 3;
    const float margin = 30.0f;
    const float size = CVarGetFloat(CVAR_SETTING("Notifications.Size"), 1.8f);
    const float iconSize = 22 * size; // Notification.cpp's icon size

    auto vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowViewport(vp->ID);
    ImGui::SetNextWindowPos(ImVec2(right ? vp->Pos.x + vp->Size.x - margin : vp->Pos.x + margin,
                                   bottom ? vp->Pos.y + vp->Size.y - margin : vp->Pos.y + margin),
                            ImGuiCond_Always, ImVec2(right ? 1.0f : 0.0f, bottom ? 1.0f : 0.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg,
                          ImVec4(0, 0, 0, CVarGetFloat(CVAR_SETTING("Notifications.BgOpacity"), 0.5f)));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f * size, 8.0f));
    ImGui::Begin("RetroAchievementsIndicators", nullptr,
                 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
                     ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoScrollbar);
    ImGui::SetWindowFontScale(size);

    for (size_t i = 0; i < challenges.size(); i++) {
        if (i > 0) {
            ImGui::SameLine();
        }
        DrawTexture(Badges::Texture(challenges[i]), iconSize);
    }
    if (!progress.progress.empty()) {
        DrawTexture(Badges::Texture(progress.badge), iconSize);
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s", progress.progress.c_str());
    }
    if (downloads.total > 0) {
        const std::string count = std::to_string(downloads.done) + "/" + std::to_string(downloads.total);
        ImGui::Text("Downloading badges");
        ImGui::ProgressBar((float)downloads.done / downloads.total, ImVec2(ImGui::GetFontSize() * 10.0f, 0.0f),
                           count.c_str());
    }

    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

void RegisterRetroAchievementsMenu() {
    auto& menu = LighthouseGui::mLighthouseMenu;
    menu->AddMenuEntry("RetroAchievements", CVAR_SETTING("Menu.RetroAchievementsSidebarSection"));
    // The second column stays empty, keeping Account at a settings column's width.
    menu->AddSidebarEntry("RetroAchievements", "Account", 2);
    menu->AddSidebarEntry("RetroAchievements", "Config", 1);
    menu->AddSidebarEntry("RetroAchievements", "Achievements", 1);

    WidgetPath path = { "RetroAchievements", "Account", SECTION_COLUMN_1 };
    menu->AddWidget(path, "RetroAchievementsAccount", WIDGET_CUSTOM)
        .CustomFunction(AccountMenu)
        .HideInSearch(true)
        .RASafe();
    path.sidebarName = "Config";
    menu->AddWidget(path, "RetroAchievementsConfig", WIDGET_CUSTOM)
        .CustomFunction(ConfigMenu)
        .HideInSearch(true)
        .RASafe();
    path.sidebarName = "Achievements";
    menu->AddWidget(path, "RetroAchievementsList", WIDGET_CUSTOM)
        .CustomFunction(AchievementsMenu)
        .HideInSearch(true)
        .RASafe();

    RetroAchievements::Badges::AddUploadWindow();
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->AddGuiWindow(
        std::make_shared<IndicatorWindow>("", true, "RetroAchievements Indicators"));
}

} // namespace

static RegisterMenuInitFunc menuInitFunc(RegisterRetroAchievementsMenu);

#endif
