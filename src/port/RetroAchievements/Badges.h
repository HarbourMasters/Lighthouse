#pragma once

#ifdef USE_RETROACHIEVEMENTS

#include <cstdint>
#include <ctime>
#include <string>

namespace RetroAchievements::Badges {

std::string DefaultFolder();
void AddUploadWindow();
void Request(uint32_t gameId, const std::string& key, const char* url, const std::string& userAgent);
void RequestAvatar(const std::string& username, const char* url, time_t updated, const std::string& userAgent);
const char* Texture(const std::string& key);
const char* AvatarTexture(const std::string& username);

} // namespace RetroAchievements::Badges

#endif
