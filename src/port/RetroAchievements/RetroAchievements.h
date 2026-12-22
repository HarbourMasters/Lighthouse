#pragma once

#ifdef USE_RETROACHIEVEMENTS

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <rc_client.h>

#define CVAR_RA(var) CVAR_PREFIX_RETROACHIEVEMENTS "." var

// Everything in this folder but Port/ is game-agnostic.
namespace RetroAchievements {

enum class LoginState { LoggedOut, LoggingIn, LoggedIn };

struct ProgressIndicator {
    std::string badge;
    std::string progress; // empty while hidden
};

struct User {
    std::string username;
    std::string displayName;
    uint32_t casualPoints = 0;
    uint32_t hardcorePoints = 0;
    uint32_t unreadMessages = 0;
};

struct Rom {
    std::string hash;
    bool installed;
};

// Called at startup.
void Init();

// Called on the game thread every tick.
void OnGameFrame();

// Called when the file select shows a file, before its save loads.
// -1 when the game resets.
void OnFileSelected(int32_t file);

// Called when a file starts, after its save loads and before its first map.
void OnFileStarted(int32_t file);

void OnRenderFrame();
std::unique_lock<std::mutex> LockClient();
rc_client_t* GetClient();
LoginState GetLoginState();
std::string GetLoginError();
void DismissLoginError();
std::string GetUsername();
User GetUser();
std::pair<std::string, std::string> GetUserAndToken();
bool IsDeviceAccount();
std::vector<std::string> GetAccounts();
void Login(const std::string& username, const std::string& password);
void SwitchAccount(const std::string& username);
void ForgetAccount(const std::string& username);
void Logout();
void ForgetAllAccounts();
bool IsModeActive();
bool IsRetroAchievementsFileInPlay();
bool AreUnlocksPending();
std::string GetSessionStatus();
std::string GetRichPresence();
std::string GetLockChanges();
std::vector<std::string> GetChallengeBadges();
ProgressIndicator GetProgressIndicator();
void TestUnlockToast();
void TestMasteryToast();
bool IsTestMode();
void SetTestMode(bool on);
bool IsClientWarning(uint32_t achievementId);
bool IsClientRecognized();

namespace Port {
// The client name and version for the User-Agent.
// <owner>-<repository>/<version>-g<commit> with -dirty added for uncommitted changes.
std::string Product();

// The port's name shown by the menu.
std::string Name();

// The issue tracker the menu links for achievements that don't work.
// Empty hides the link.
std::string IssuesUrl();

// The hash RetroAchievements files the game in play under.
// Returns nothing and sets `unavailable` to the reason when the game has no set.
std::string GameHash(std::string& unavailable);

// The console the sets are filed under.
// An RC_CONSOLE_ value from rc_consoles.h.
uint32_t ConsoleId();

// Every ROM the port supports, with its hash and whether it's installed.
// Called from a background job.
std::vector<Rom> Roms();

// Copies the game's state into the RDRAM image at the addresses the sets read.
// Called on the game thread every tick.
void UpdateMemory();

// The number of N64 video frames in one game tick.
// Achievements are processed that many times per tick.
int FramesPerTick();

// The audio output rate.
// Unlock sounds are resampled to it.
uint32_t SampleRate();

// The reason achievements can't run right now, shown to the player, or nothing.
// Called on the game and render threads.
std::string ModeBlocker();

// Forces every setting that could affect an achievement to its vanilla value and returns the names it changed.
// Called when RetroAchievements Mode starts and once a second after, when any change revokes the file in play.
std::vector<std::string> LockSettings();

// Restores those settings and returns how many.
// Called when RetroAchievements Mode ends.
size_t UnlockSettings();

// Whether a save file is barred from achievements.
bool IsFileRevoked(int32_t file);

// Bars a save file from achievements for good.
void RevokeFile(int32_t file);

// The RetroAchievements user a save file belongs to.
// Empty for a file that isn't a RetroAchievements file.
std::string FileOwner(int32_t file);

// Shows a short status message.
// Called on any thread.
void Notify(const std::string& prefix, const std::string& message);

// Shows an achievement toast: a badge texture, a heading, a title and a suffix such as the points.
// A `seconds` of 0 means the port's usual time.
// Called on any thread.
void Toast(const char* badge, const std::string& heading, const std::string& title, const std::string& suffix,
           float seconds);
} // namespace Port

} // namespace RetroAchievements

#else

namespace RetroAchievements {
inline bool IsModeActive() {
    return false;
}
} // namespace RetroAchievements

#endif
