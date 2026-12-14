#pragma once

#ifdef USE_RETROACHIEVEMENTS

#include <cstdint>
#include <ctime>
#include <string>

namespace RetroAchievements::Badges {

struct DownloadProgress {
    int done = 0;
    int total = 0; // 0 while nothing downloads
};

std::string DefaultFolder();
void AddUploadWindow();
void Request(uint32_t gameId, const std::string& key, const char* url, const std::string& userAgent);
void RequestAvatar(const std::string& username, const char* url, time_t updated, const std::string& userAgent);
const char* Texture(const std::string& key);
const char* AvatarTexture(const std::string& username);
DownloadProgress Downloads();

} // namespace RetroAchievements::Badges

#endif
