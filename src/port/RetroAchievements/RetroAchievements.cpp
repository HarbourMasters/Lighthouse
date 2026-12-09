#ifdef USE_RETROACHIEVEMENTS

#include "RetroAchievements.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <vector>

#include <libultraship/libultraship.h>
#include <spdlog/fmt/fmt.h>
#include <spdlog/spdlog.h>

#include "Badges.h"
#include "HTTP.h"
#include "Library.h"
#include "ShadowRdram.h"
#include "Sounds.h"

namespace RetroAchievements {

namespace {

// The first ID RetroAchievements uses for the pseudo-achievement it sends a client whose User-Agent it doesn't
// recognize yet (rc_client.c's RC_CLIENT_ACHIEVEMENT_WARNING_ID).
constexpr uint32_t kClientWarningId = 101000001;
constexpr auto kLoginRetryDelay = std::chrono::minutes(1);

enum class SetState { NotRequested, Unavailable, Loading, Loaded, Failed };

struct Profile {
    std::string username;
    std::string token;
};

rc_client_t* sClient = nullptr;
std::string sUserAgent;
// Held through each game frame and around the menu's unloads, since rc_client_do_frame reads the set before it locks.
std::mutex sFrameMutex;

std::mutex sMutex; // guards the state below: HTTP threads, the game thread and the menu all use it
LoginState sLoginState = LoginState::LoggedOut;
std::string sLoginError;
SetState sSetState = SetState::NotRequested;
std::string sSetError;
std::string sFileBlocker;
std::string sLockChanges;
std::vector<Profile> sProfiles;
std::string sActiveProfile; // the username logged in, or logging in at boot
std::string sPendingProfile;
std::string sReturnProfile; // who to log back in if the pending login fails
bool sReturning = false;
std::optional<std::chrono::steady_clock::time_point> sRetryAt;
bool sRetrying = false;

// Written on the game thread, read by the menu.
std::atomic<bool> sSessionActive = false;
std::atomic<int32_t> sSessionFile = -1;              // the RA file loaded or last played, until another file loads
std::atomic<bool> sMemoryIsRetroAchievements = true; // false while another file's progress is in memory
std::mutex sRichPresenceMutex;
std::string sRichPresence;

// Game thread only, or a thread it waits on in Port::LockSettings.
bool sModeWasActive = false;
int sBackstopFrames = 0;
bool sReportPending = false;
std::vector<std::string> sLocked;

std::atomic<bool> sTestMode = false; // set from the menu

std::mutex sIndicatorMutex; // guards the indicators below: rc_client's events write them, the overlay reads them
std::map<uint32_t, std::string> sChallengeBadges; // by achievement ID
ProgressIndicator sProgress;

// Kept out of the settings file, which players share. "RALG", a version byte, the active username, a count byte, then
// each username and token. Strings are a little-endian u16 length and the bytes.
constexpr char kProfilesMagic[4] = { 'R', 'A', 'L', 'G' };
constexpr uint8_t kProfilesVersion = 1;
std::mutex sProfilesFileMutex;

std::filesystem::path ProfilesPath() {
    return Ship::Context::GetPathRelativeToAppDirectory("retroachievements/login.bin");
}

bool ReadString(std::istream& in, std::string& value) {
    uint8_t length[2] = {};
    in.read((char*)length, sizeof(length));
    value.resize(length[0] | length[1] << 8);
    in.read(value.data(), value.size());
    return (bool)in;
}

void WriteString(std::ostream& out, const std::string& value) {
    out.put((char)(value.size() & 0xFF));
    out.put((char)(value.size() >> 8));
    out.write(value.data(), value.size());
}

void LoadProfiles() {
    std::lock_guard fileLock(sProfilesFileMutex);
    std::ifstream in(ProfilesPath(), std::ios::binary);
    char magic[sizeof(kProfilesMagic)] = {};
    char version = 0;
    std::string active;
    char count = 0;
    in.read(magic, sizeof(magic));
    in.get(version);
    if (!in || std::memcmp(magic, kProfilesMagic, sizeof(magic)) != 0 || version != kProfilesVersion ||
        !ReadString(in, active) || !in.get(count)) {
        return;
    }
    std::vector<Profile> profiles((uint8_t)count);
    for (Profile& profile : profiles) {
        if (!ReadString(in, profile.username) || !ReadString(in, profile.token)) {
            return;
        }
    }
    std::lock_guard lock(sMutex);
    sProfiles = std::move(profiles);
    sActiveProfile = active;
}

void SaveProfiles() {
    std::lock_guard fileLock(sProfilesFileMutex);
    std::vector<Profile> profiles;
    std::string active;
    {
        std::lock_guard lock(sMutex);
        profiles = sProfiles;
        active = sActiveProfile;
    }
    const std::filesystem::path path = ProfilesPath();
    std::error_code error;
    if (profiles.empty()) {
        std::filesystem::remove(path, error);
        return;
    }
    std::filesystem::create_directories(path.parent_path(), error);
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out.write(kProfilesMagic, sizeof(kProfilesMagic));
        out.put(kProfilesVersion);
        WriteString(out, active);
        out.put((char)profiles.size());
        for (const Profile& profile : profiles) {
            WriteString(out, profile.username);
            WriteString(out, profile.token);
        }
    }
    std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                                 std::filesystem::perm_options::replace, error);
}

// RetroAchievements usernames ignore case.
bool SameUser(const std::string& a, const std::string& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower((unsigned char)x) == std::tolower((unsigned char)y);
           });
}

// Caller holds sMutex.
std::vector<Profile>::iterator FindProfile(const std::string& username) {
    return std::find_if(sProfiles.begin(), sProfiles.end(),
                        [&](const Profile& profile) { return SameUser(profile.username, username); });
}

void EndLogin() {
    {
        std::lock_guard frameLock(sFrameMutex);
        rc_client_logout(sClient);
    }
    std::lock_guard lock(sMutex);
    sLoginState = LoginState::LoggedOut;
    sSetState = SetState::NotRequested;
    sRetryAt.reset();
    sRetrying = false;
}

void LeaveForLogin(const std::string& username) {
    const std::string previous = GetUsername();
    EndLogin();
    std::lock_guard lock(sMutex);
    sLoginState = LoginState::LoggingIn;
    sLoginError.clear();
    sPendingProfile = username;
    sReturnProfile = SameUser(previous, username) ? "" : previous;
    sReturning = false;
}

void LoginCallback(int result, const char* errorMessage, rc_client_t* client, void*);

bool BeginTokenLogin(const std::string& username) {
    std::string token;
    {
        std::lock_guard lock(sMutex);
        auto profile = FindProfile(username);
        if (profile == sProfiles.end()) {
            return false;
        }
        token = profile->token;
    }
    rc_client_begin_login_with_token(sClient, username.c_str(), token.c_str(), LoginCallback, nullptr);
    return true;
}

uint32_t ReadMemory(uint32_t address, uint8_t* buffer, uint32_t numBytes, rc_client_t*) {
    return ShadowRdram::Read(address, buffer, numBytes);
}

void ServerCall(const rc_api_request_t* request, rc_client_server_callback_t callback, void* callbackData,
                rc_client_t*) {
    HTTP::Request(request->url, request->post_data ? request->post_data : "",
                  request->content_type ? request->content_type : "application/x-www-form-urlencoded", sUserAgent,
                  [callback, callbackData](int status, std::string body) {
                      rc_api_server_response_t response = {};
                      response.body = body.c_str();
                      response.body_length = body.size();
                      // No answer may be a passing network problem, which rc_client retries.
                      response.http_status_code = status != 0 ? status : RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
                      callback(&response, callbackData);
                  });
}

void Log(const char* message, const rc_client_t*) {
    SPDLOG_ERROR("[RetroAchievements] {}", message);
}

std::string GameBadgeKey() {
    return std::string("game_") + rc_client_get_game_info(sClient)->badge_name;
}

std::string UnlockSoundName() {
    const std::string name = CVarGetString(CVAR_RA("UnlockSoundName"), "");
    return name.empty() ? Sounds::Default() : name;
}

void PlayUnlockSound() {
    Sounds::Play(UnlockSoundName());
}

void ShowUnlockToast(const char* badge, const std::string& title, uint32_t points) {
    Port::Toast(badge, sTestMode ? "Achievement Triggered" : "Achievement Unlocked", title, fmt::format("({})", points),
                8.0f);
    PlayUnlockSound();
}

void ShowMasteryToast(const char* badge, const std::string& title) {
    Port::Toast(badge, "Completed", title, "", 10.0f);
    PlayUnlockSound();
}

void HandleEvent(const rc_client_event_t* event, rc_client_t* client) {
    switch (event->type) {
        case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED: {
            const rc_client_achievement_t* achievement = event->achievement;
            if (IsClientWarning(achievement->id)) {
                break;
            }
            SPDLOG_INFO("[RetroAchievements] Unlocked {}: {}{}", achievement->id, achievement->title,
                        sTestMode ? " (test mode)" : "");
            ShowUnlockToast(Badges::Texture(achievement->badge_name), achievement->title, achievement->points);
            // rc_client marks the unlock before raising this event. beaten_time equals unlock_time only for the unlock
            // that beat the game.
            rc_client_user_game_summary_t summary;
            rc_client_get_user_game_summary(client, &summary);
            if ((achievement->type == RC_CLIENT_ACHIEVEMENT_TYPE_PROGRESSION ||
                 achievement->type == RC_CLIENT_ACHIEVEMENT_TYPE_WIN) &&
                summary.beaten_time == achievement->unlock_time) {
                Port::Toast(GetGameBadge(), "Beaten", rc_client_get_game_info(client)->title, "", 10.0f);
            }
        } break;
        case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_SHOW: {
            std::lock_guard lock(sIndicatorMutex);
            sChallengeBadges[event->achievement->id] = event->achievement->badge_name;
        } break;
        case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_HIDE: {
            std::lock_guard lock(sIndicatorMutex);
            sChallengeBadges.erase(event->achievement->id);
        } break;
        case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_SHOW:
        case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_UPDATE: {
            std::lock_guard lock(sIndicatorMutex);
            sProgress = { event->achievement->badge_name, event->achievement->measured_progress };
        } break;
        case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_HIDE: {
            std::lock_guard lock(sIndicatorMutex);
            sProgress = {};
        } break;
        case RC_CLIENT_EVENT_GAME_COMPLETED:
            ShowMasteryToast(GetGameBadge(), rc_client_get_game_info(client)->title);
            break;
        case RC_CLIENT_EVENT_SERVER_ERROR:
            SPDLOG_WARN("[RetroAchievements] {} failed: {}", event->server_error->api,
                        event->server_error->error_message);
            Port::Notify("RetroAchievements:", event->server_error->error_message);
            break;
        case RC_CLIENT_EVENT_DISCONNECTED:
            SPDLOG_WARN("[RetroAchievements] Offline, holding unlocks until the connection is back");
            Port::Notify("RetroAchievements:",
                         "Offline. Unlocks are sent once the connection is back, so keep the game open until then.");
            break;
        case RC_CLIENT_EVENT_RECONNECTED:
            SPDLOG_INFO("[RetroAchievements] Back online");
            Port::Notify("RetroAchievements:", "Back online.");
            break;
        default:
            break;
    }
}

void LoginCallback(int result, const char* errorMessage, rc_client_t* client, void*) {
    // A switch canceled this login, and the next one is already underway.
    if (result == RC_ABORTED) {
        return;
    }
    if (result != RC_OK) {
        const std::string reason = errorMessage ? errorMessage : rc_error_str(result);
        std::string returnTo;
        {
            std::lock_guard lock(sMutex);
            const bool retrying = sRetrying;
            sRetrying = false;
            // Still no answer. The error from the first try stays, or stays dismissed.
            if (retrying && result == RC_NO_RESPONSE) {
                sRetryAt = std::chrono::steady_clock::now() + kLoginRetryDelay;
                sLoginState = LoginState::LoggedOut;
                return;
            }
            if (sReturning) {
                sLoginError += " Couldn't log back in as " + sPendingProfile + ": " + reason;
            } else {
                sLoginError = "Couldn't log in as " + sPendingProfile + ": " + reason;
            }
            if (result == RC_INVALID_CREDENTIALS || result == RC_EXPIRED_TOKEN) {
                if (auto profile = FindProfile(sPendingProfile); profile != sProfiles.end()) {
                    sProfiles.erase(profile);
                    sLoginError += " Its saved login was forgotten.";
                }
                if (SameUser(sActiveProfile, sPendingProfile)) {
                    sActiveProfile.clear();
                }
            }
            returnTo = sReturning ? "" : sReturnProfile;
            sReturnProfile.clear();
            sReturning = !returnTo.empty();
            sPendingProfile = returnTo;
            sLoginState = sReturning ? LoginState::LoggingIn : LoginState::LoggedOut;
            if (!sReturning && result == RC_NO_RESPONSE && FindProfile(sActiveProfile) != sProfiles.end()) {
                sRetryAt = std::chrono::steady_clock::now() + kLoginRetryDelay;
                sLoginError += " Trying again every minute.";
            }
        }
        SaveProfiles();
        if (!returnTo.empty() && !BeginTokenLogin(returnTo)) {
            std::lock_guard lock(sMutex);
            sReturning = false;
            sLoginState = LoginState::LoggedOut;
        }
        return;
    }

    const rc_client_user_t* user = rc_client_get_user_info(client);
    {
        std::lock_guard lock(sMutex);
        if (auto profile = FindProfile(user->username); profile != sProfiles.end()) {
            *profile = { user->username, user->token };
        } else {
            sProfiles.push_back({ user->username, user->token });
        }
        sActiveProfile = user->username;
        sLoginState = LoginState::LoggedIn;
        if (!sReturning) {
            sLoginError.clear();
        }
        sReturning = false;
        sReturnProfile.clear();
    }
    SaveProfiles();
    SPDLOG_INFO("[RetroAchievements] Logged in as {}", user->username);
    Badges::RequestAvatar(user->username, user->avatar_url, user->avatar_last_updated, sUserAgent);
    Port::Notify("RetroAchievements:", std::string("Logged in as ") + user->display_name);
}

// Game thread.
void RetryLogin() {
    std::string username;
    {
        std::lock_guard lock(sMutex);
        if (!sRetryAt || std::chrono::steady_clock::now() < *sRetryAt) {
            return;
        }
        sRetryAt.reset();
        sRetrying = true;
        sLoginState = LoginState::LoggingIn;
        sPendingProfile = username = sActiveProfile;
    }
    BeginTokenLogin(username);
}

// The achievements outlive the list, which only points into the set.
std::vector<const rc_client_achievement_t*> CoreAchievements() {
    std::vector<const rc_client_achievement_t*> achievements;
    rc_client_achievement_list_t* list = rc_client_create_achievement_list(
        sClient, RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE, RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE);
    for (uint32_t i = 0; i < list->num_buckets; i++) {
        for (uint32_t j = 0; j < list->buckets[i].num_achievements; j++) {
            if (!IsClientWarning(list->buckets[i].achievements[j]->id)) {
                achievements.push_back(list->buckets[i].achievements[j]);
            }
        }
    }
    rc_client_destroy_achievement_list(list);
    return achievements;
}

void RequestBadges(rc_client_t* client, const std::vector<const rc_client_achievement_t*>& achievements) {
    const rc_client_game_t* game = rc_client_get_game_info(client);
    Badges::Request(game->id, GameBadgeKey(), game->badge_url, sUserAgent);
    for (const rc_client_achievement_t* achievement : achievements) {
        Badges::Request(game->id, achievement->badge_name, achievement->badge_url, sUserAgent);
        Badges::Request(game->id, std::string(achievement->badge_name) + "_lock", achievement->badge_locked_url,
                        sUserAgent);
    }
}

void LoadGameCallback(int result, const char* errorMessage, rc_client_t* client, void*) {
    // A logout or test mode switch canceled this load, and the set is requested again.
    if (result == RC_ABORTED) {
        return;
    }
    if (result != RC_OK) {
        const std::string error = errorMessage ? errorMessage : rc_error_str(result);
        SPDLOG_WARN("[RetroAchievements] Couldn't load the set: {}", error);
        std::lock_guard lock(sMutex);
        sSetState = SetState::Failed;
        sSetError = error;
        return;
    }
    {
        std::lock_guard lock(sMutex);
        sSetState = SetState::Loaded;
        sSetError.clear();
    }
    const std::vector<const rc_client_achievement_t*> achievements = CoreAchievements();
    RequestBadges(client, achievements);
    Sounds::Preload(UnlockSoundName());
    std::string unsupported;
    for (const rc_client_achievement_t* achievement : achievements) {
        if (achievement->state == RC_CLIENT_ACHIEVEMENT_STATE_DISABLED) {
            unsupported += (unsupported.empty() ? "" : ", ") + std::to_string(achievement->id);
        }
    }
    const rc_client_game_t* game = rc_client_get_game_info(client);
    SPDLOG_INFO("[RetroAchievements] Loaded set {} \"{}\": {} achievements{}", game->id, game->title,
                achievements.size(), unsupported.empty() ? "" : ", unsupported: " + unsupported);
}

// Game thread.
void RequestSet() {
    {
        std::lock_guard lock(sMutex);
        if (sLoginState != LoginState::LoggedIn || sSetState != SetState::NotRequested) {
            return;
        }
    }
    std::string unavailable;
    const std::string hash = Port::GameHash(unavailable);
    {
        std::lock_guard lock(sMutex);
        sSetState = hash.empty() ? SetState::Unavailable : SetState::Loading;
        sSetError = unavailable;
    }
    if (!hash.empty()) {
        rc_client_begin_load_game(sClient, hash.c_str(), LoadGameCallback, nullptr);
    }
}

std::string Join(const std::vector<std::string>& names) {
    std::string joined;
    for (const std::string& name : names) {
        joined += (joined.empty() ? "" : ", ") + name;
    }
    return joined;
}

void TrackLock(const char* cvar) {
    if (std::find(sLocked.begin(), sLocked.end(), cvar) == sLocked.end()) {
        sLocked.push_back(cvar);
    }
    Port::ReloadSetting(cvar);
}

void UnlockSettings() {
    auto cvars = Ship::Context::GetRawInstance()->GetConsoleVariables();
    for (const std::string& cvar : sLocked) {
        cvars->ClearOverride(cvar.c_str());
        Port::ReloadSetting(cvar.c_str());
    }
    const size_t count = sLocked.size();
    sLocked.clear();
    {
        std::lock_guard lock(sMutex);
        sLockChanges.clear();
    }
    Port::Notify("RetroAchievements Mode:", fmt::format("Restored {} setting{}.", count, count == 1 ? "" : "s"));
}

// Game thread.
void UpdateMode() {
    const bool active = IsModeActive();
    if (active && !sModeWasActive) {
        const std::vector<std::string> changed = Port::LockSettings();
        const std::string names = Join(changed);
        {
            std::lock_guard lock(sMutex);
            sLockChanges = names;
        }
        if (!changed.empty()) {
            Port::Notify("RetroAchievements Mode:",
                         fmt::format("Turned off {} setting{}.", changed.size(), changed.size() == 1 ? "" : "s"));
        }
        sBackstopFrames = 0;
    } else if (active && (sBackstopFrames += Port::FramesPerTick()) >= 60) {
        // About once a second. A change while an RA file is loaded got past the lock, so the file is revoked.
        sBackstopFrames = 0;
        const std::vector<std::string> changed = Port::LockSettings();
        const int32_t file = sSessionFile;
        if (!changed.empty() && file >= 0) {
            Port::RevokeFile(file);
            SPDLOG_WARN("[RetroAchievements] File {} revoked: {} changed while it was in play", file, Join(changed));
            const char* badge = nullptr;
            {
                std::lock_guard frameLock(sFrameMutex);
                badge = GetGameBadge();
            }
            Port::Toast(badge, "RetroAchievements",
                        "This file no longer plays for achievements: a locked setting changed.", "", 0.0f);
        }
    } else if (!active && sModeWasActive && !sLocked.empty()) {
        UnlockSettings();
    }
    sModeWasActive = active;
}

// Game thread. When the file plays, the session's toast already said so.
void ReportFile(bool active) {
    if (!sReportPending) {
        return;
    }
    const int32_t file = sSessionFile;
    if (active) {
        sReportPending = false;
        SPDLOG_INFO("[RetroAchievements] File {} plays for achievements as {}{}", file, GetUsername(),
                    sTestMode ? ", in test mode" : "");
        return;
    }
    {
        std::lock_guard lock(sMutex);
        if (sLoginState == LoginState::LoggingIn ||
            (sLoginState == LoginState::LoggedIn &&
             (sSetState == SetState::NotRequested || sSetState == SetState::Loading))) {
            return;
        }
    }
    sReportPending = false;
    const std::string status = GetSessionStatus();
    SPDLOG_INFO("[RetroAchievements] File {} doesn't play for achievements: {}", file, status);
    Port::Toast(GetGameBadge(), "RetroAchievements", status, "", 0.0f);
}

// Game thread, since it reads the save. Why the RA file in play doesn't count, or nothing.
std::string FileBlocker(int32_t file) {
    if (file < 0) {
        return "";
    }
    if (Port::IsFileRevoked(file)) {
        return "This file no longer plays for achievements: it was edited outside the game, or a locked setting "
               "changed while it was in play.";
    }
    if (const std::string owner = Port::FileOwner(file); !SameUser(owner, GetUsername())) {
        return "This file belongs to " + owner + ". Switch to that profile to play it for achievements.";
    }
    return "";
}

std::string BuildUserAgent() {
#if defined(_WIN32)
    const char* system = "Windows";
#elif defined(__APPLE__)
    const char* system = "macOS";
#else
    const char* system = "Linux";
#endif
    char clause[64] = {};
    rc_client_get_user_agent_clause(sClient, clause, sizeof(clause));
    return fmt::format("{} ({}) {}", Port::Product(), system, clause);
}

} // namespace

void Init() {
    sClient = rc_client_create(ReadMemory, ServerCall);
    // Errors only. The log is for support, and the core writes its own lines for logins, sets and unlocks.
    rc_client_enable_logging(sClient, RC_CLIENT_LOG_LEVEL_ERROR, Log);
    rc_client_set_event_handler(sClient, HandleEvent);
    // Casual only: RetroAchievements hasn't opened hardcore to decomps. rc_client starts in hardcore otherwise.
    rc_client_set_hardcore_enabled(sClient, 0);
    // Address checks then run inside do_frame and idle, on the game thread that fills the shadow.
    rc_client_set_allow_background_memory_reads(sClient, 0);
    sUserAgent = BuildUserAgent();
    Library::Init(sUserAgent);
    std::atexit(HTTP::Shutdown); // before the statics its callbacks use are destroyed

    LoadProfiles();
    std::string active;
    {
        std::lock_guard lock(sMutex);
        active = sActiveProfile;
    }
    if (!active.empty()) {
        SwitchProfile(active);
    }
}

void OnGameFrame() {
    // Outside the frame lock: Port::LockSettings may wait on the menu's thread, which can be waiting on the lock.
    UpdateMode();
    std::lock_guard frameLock(sFrameMutex);

    // Before idle or do_frame: rc_client validates the set's addresses inside them, and an empty image would leave
    // every achievement Unsupported.
    Port::UpdateMemory();

    RetryLogin();
    RequestSet();

    // Runs between files too, but never over another file's progress.
    const std::string fileBlocker = FileBlocker(sSessionFile);
    {
        std::lock_guard lock(sMutex);
        sFileBlocker = fileBlocker;
    }
    const bool active = rc_client_is_game_loaded(sClient) && IsModeActive() && sMemoryIsRetroAchievements &&
                        fileBlocker.empty() && Port::ModeBlocker().empty();
    if (active && !sSessionActive) {
        // Nothing already in memory may count as an unlock.
        rc_client_reset(sClient);
        rc_client_user_game_summary_t summary;
        rc_client_get_user_game_summary(sClient, &summary);
        Port::Toast(GetGameBadge(), "RetroAchievements",
                    fmt::format("{} of {} achievements unlocked", summary.num_unlocked_achievements,
                                summary.num_core_achievements),
                    "", 0.0f);
    }
    sSessionActive = active;
    ReportFile(active);

    if (!active) {
        rc_client_idle(sClient);
        return;
    }
    // RetroAchievements counts frames at the N64's 60 Hz video rate, and a game tick spans several.
    const int frames = Port::FramesPerTick();
    for (int i = 0; i < frames; i++) {
        rc_client_do_frame(sClient);
    }

    // Built on the game thread, since rich presence can read memory through a pointer.
    char richPresence[256] = {};
    rc_client_get_rich_presence_message(sClient, richPresence, sizeof(richPresence));
    std::lock_guard lock(sRichPresenceMutex);
    sRichPresence = richPresence;
}

// Locks before the file's first frame.
void OnFileLoaded(int32_t file, bool retroAchievementsFile) {
    sSessionFile = retroAchievementsFile ? file : -1;
    sMemoryIsRetroAchievements = retroAchievementsFile;
    sReportPending = retroAchievementsFile;
    UpdateMode();
}

rc_client_t* GetClient() {
    return sClient;
}

LoginState GetLoginState() {
    std::lock_guard lock(sMutex);
    return sLoginState;
}

std::string GetLoginError() {
    std::lock_guard lock(sMutex);
    return sLoginError;
}

void DismissLoginError() {
    std::lock_guard lock(sMutex);
    sLoginError.clear();
}

std::string GetUsername() {
    std::lock_guard lock(sMutex);
    return sLoginState == LoginState::LoggedIn ? sActiveProfile : "";
}

std::vector<std::string> GetProfiles() {
    std::lock_guard lock(sMutex);
    std::vector<std::string> names;
    for (const Profile& profile : sProfiles) {
        names.push_back(profile.username);
    }
    return names;
}

void Login(const std::string& username, const std::string& password) {
    LeaveForLogin(username);
    rc_client_begin_login_with_password(sClient, username.c_str(), password.c_str(), LoginCallback, nullptr);
}

void SwitchProfile(const std::string& username) {
    {
        std::lock_guard lock(sMutex);
        if (FindProfile(username) == sProfiles.end()) {
            return;
        }
    }
    LeaveForLogin(username);
    BeginTokenLogin(username);
}

void ForgetProfile(const std::string& username) {
    bool active;
    {
        std::lock_guard lock(sMutex);
        active = SameUser(sActiveProfile, username);
    }
    if (active) {
        EndLogin();
    }
    {
        std::lock_guard lock(sMutex);
        if (auto profile = FindProfile(username); profile != sProfiles.end()) {
            sProfiles.erase(profile);
        }
        if (active) {
            sActiveProfile.clear();
        }
    }
    SaveProfiles();
}

void Logout() {
    ForgetProfile(GetUsername());
}

bool IsModeActive() {
    return CVarGetInteger(CVAR_RA("Mode"), 0) != 0 || sSessionFile >= 0;
}

bool IsRetroAchievementsFileInPlay() {
    return sSessionFile >= 0;
}

std::string GetSessionStatus() {
    // Outside the lock, since a port's ModeBlocker may call back in.
    const std::string blocker = Port::ModeBlocker();
    std::lock_guard lock(sMutex);
    if (sLoginState != LoginState::LoggedIn) {
        return "Log in to play for achievements.";
    }
    switch (sSetState) {
        case SetState::NotRequested:
            return "Waiting for the game to start.";
        case SetState::Unavailable:
            return sSetError;
        case SetState::Loading:
            return "Loading achievements...";
        case SetState::Failed:
            return "Couldn't load the achievements: " + sSetError;
        case SetState::Loaded:
            break;
    }
    if (sSessionActive) {
        return sTestMode ? "Test mode: nothing is sent to RetroAchievements." : "Playing for achievements (casual).";
    }
    if (!sFileBlocker.empty()) {
        return sFileBlocker;
    }
    if (sSessionFile >= 0 && !blocker.empty()) {
        return blocker;
    }
    if (!sMemoryIsRetroAchievements) {
        return "Another file was loaded. Load or start a RetroAchievements file to play for achievements.";
    }
    return "Load or start a RetroAchievements file to play for achievements.";
}

std::string GetRichPresence() {
    if (!sSessionActive) {
        return "";
    }
    std::lock_guard lock(sRichPresenceMutex);
    return sRichPresence;
}

std::string GetLockChanges() {
    std::lock_guard lock(sMutex);
    return sLockChanges;
}

const char* GetGameBadge() {
    return rc_client_is_game_loaded(sClient) ? Badges::Texture(GameBadgeKey()) : nullptr;
}

// A stopped session raises no hide events. The reset that starts the next one hides what's left.
std::vector<std::string> GetChallengeBadges() {
    std::vector<std::string> badges;
    if (!sSessionActive) {
        return badges;
    }
    std::lock_guard lock(sIndicatorMutex);
    for (const auto& [id, badge] : sChallengeBadges) {
        badges.push_back(badge);
    }
    return badges;
}

ProgressIndicator GetProgressIndicator() {
    std::lock_guard lock(sIndicatorMutex);
    return sProgress;
}

void TestUnlockToast() {
    const char* badge = nullptr;
    std::string title = "Example Achievement";
    uint32_t points = 10;
    if (rc_client_is_game_loaded(sClient)) {
        const std::vector<const rc_client_achievement_t*> achievements = CoreAchievements();
        if (!achievements.empty()) {
            const rc_client_achievement_t* achievement = achievements[std::rand() % achievements.size()];
            badge = Badges::Texture(achievement->badge_name);
            title = achievement->title;
            points = achievement->points;
        }
    }
    ShowUnlockToast(badge, title, points);
}

void TestMasteryToast() {
    ShowMasteryToast(GetGameBadge(),
                     rc_client_is_game_loaded(sClient) ? rc_client_get_game_info(sClient)->title : "Example Game");
}

bool IsTestMode() {
    return sTestMode;
}

// Encore mode re-arms achievements already unlocked, and spectator mode sends nothing. rc_client applies both when a
// set loads, so the set loads again.
void SetTestMode(bool on) {
    SPDLOG_INFO("[RetroAchievements] Test mode {}", on ? "on" : "off");
    sTestMode = on;
    {
        std::lock_guard frameLock(sFrameMutex);
        rc_client_unload_game(sClient);
        rc_client_set_spectator_mode_enabled(sClient, on);
        rc_client_set_encore_mode_enabled(sClient, on);
    }
    std::lock_guard lock(sMutex);
    if (sSetState != SetState::Unavailable) {
        sSetState = SetState::NotRequested;
    }
}

bool IsClientWarning(uint32_t achievementId) {
    return achievementId >= kClientWarningId;
}

bool IsClientRecognized() {
    return rc_client_get_achievement_info(sClient, kClientWarningId) == nullptr;
}

void LockInt(const char* cvar, int32_t value) {
    Ship::Context::GetRawInstance()->GetConsoleVariables()->SetOverrideInteger(cvar, value);
    TrackLock(cvar);
}

void LockFloat(const char* cvar, float value) {
    Ship::Context::GetRawInstance()->GetConsoleVariables()->SetOverrideFloat(cvar, value);
    TrackLock(cvar);
}

} // namespace RetroAchievements

#endif
