#pragma once

#ifdef USE_RETROACHIEVEMENTS

#include <cstdint>
#include <string>
#include <vector>

#include <rc_client.h>

#define CVAR_RA(var) CVAR_PREFIX_REMOTE ".RetroAchievements." var

// Everything in this folder but Lighthouse/ is game-agnostic. docs/RETROACHIEVEMENTS.md says how a port uses it.
namespace RetroAchievements {

enum class LoginState { LoggedOut, LoggingIn, LoggedIn };

struct ProgressIndicator {
    std::string badge;
    std::string progress; // empty while hidden
};

struct LibraryGame {
    std::string hash;
    bool installed;
};

void Init();
void OnGameFrame();
void OnFileLoaded(int32_t file, bool retroAchievementsFile);

rc_client_t* GetClient();
LoginState GetLoginState();
std::string GetLoginError();
void DismissLoginError();
std::string GetUsername();
std::vector<std::string> GetProfiles();
void Login(const std::string& username, const std::string& password);
void SwitchProfile(const std::string& username);
void ForgetProfile(const std::string& username);
void Logout();
bool IsModeActive();
bool IsRetroAchievementsFileInPlay();
std::string GetSessionStatus();
std::string GetRichPresence();
std::string GetLockChanges();
const char* GetGameBadge();
std::vector<std::string> GetChallengeBadges();
ProgressIndicator GetProgressIndicator();
void TestUnlockToast();
void TestMasteryToast();
bool IsTestMode();
void SetTestMode(bool on);
bool IsClientWarning(uint32_t achievementId);
bool IsClientRecognized();
void LockInt(const char* cvar, int32_t value);
void LockFloat(const char* cvar, float value);

namespace Port {
std::string Product();
std::string GameHash(std::string& unavailable);
uint32_t ConsoleId();
std::vector<LibraryGame> LibraryGames();
void UpdateMemory();
int FramesPerTick();
uint32_t SampleRate();
std::string ModeBlocker();
std::vector<std::string> LockSettings();
void ReloadSetting(const char* cvar);
bool IsFileRevoked(int32_t file);
void RevokeFile(int32_t file);
std::string FileOwner(int32_t file);
void Notify(const std::string& prefix, const std::string& message);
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
