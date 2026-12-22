#pragma once

#ifdef USE_RETROACHIEVEMENTS

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace RetroAchievements::Sounds {

std::string DefaultFolder();
std::filesystem::path CustomFolder();
void CopySettings();
void Refresh();
std::vector<std::string> List();
std::string Selected();
void Play();
void Mix(int16_t* stereo, size_t frames);

} // namespace RetroAchievements::Sounds

#endif
