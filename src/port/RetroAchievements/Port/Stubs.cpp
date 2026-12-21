/*
 * RetroAchievements Core asks the port for these. A port will replace this file with its own versions,
 * and call the core from its hooks.
 *
 * Init: called at startup
 * OnGameFrame: called every game tick
 * OnFileSelected, OnFileStarted: from file select
 * Sounds::Mix: when audio is played
 * Menu::Register: when the port builds its menu
 */

#ifdef USE_RETROACHIEVEMENTS

#include "port/RetroAchievements/RetroAchievements.h"

namespace RetroAchievements::Port {

std::string Product() {
    return "";
}

std::string Name() {
    return "";
}

std::string IssuesUrl() {
    return "";
}

std::string GameHash(std::string& unavailable) {
    return "";
}

uint32_t ConsoleId() {
    return 0;
}

std::vector<Rom> Roms() {
    return {};
}

void UpdateMemory() {
}

int FramesPerTick() {
    return 1;
}

uint32_t SampleRate() {
    return 0;
}

std::string ModeBlocker() {
    return "";
}

std::vector<std::string> LockSettings() {
    return {};
}

size_t UnlockSettings() {
    return 0;
}

bool IsFileRevoked(int32_t file) {
    return false;
}

void RevokeFile(int32_t file) {
}

std::string FileOwner(int32_t file) {
    return "";
}

void Notify(const std::string& prefix, const std::string& message) {
}

void Toast(const char* badge, const std::string& heading, const std::string& title, const std::string& suffix,
           float seconds) {
}

} // namespace RetroAchievements::Port

#endif
