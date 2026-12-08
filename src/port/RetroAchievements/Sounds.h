#pragma once

#ifdef USE_RETROACHIEVEMENTS

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace RetroAchievements::Sounds {

std::string DefaultFolder();
std::string CustomFolder();
void Refresh();
std::vector<std::string> List();
std::string Default();
void Preload(const std::string& name);
void Play(const std::string& name);
void Mix(int16_t* stereo, size_t frames);

} // namespace RetroAchievements::Sounds

#endif
