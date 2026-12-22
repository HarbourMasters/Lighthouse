#pragma once

namespace RetroAchievements::Port {

#ifdef USE_RETROACHIEVEMENTS
bool AreSettingsLocked();
#else
inline bool AreSettingsLocked() {
    return false;
}
#endif

} // namespace RetroAchievements::Port
