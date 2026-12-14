#pragma once

#ifdef USE_RETROACHIEVEMENTS

#include <filesystem>
#include <vector>

namespace RetroAchievements::RetroArch {

std::vector<std::filesystem::path> BadgeFolders();
std::vector<std::filesystem::path> UnlockSounds();

} // namespace RetroAchievements::RetroArch

#endif
