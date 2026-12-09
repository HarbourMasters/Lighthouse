#pragma once

#ifdef USE_RETROACHIEVEMENTS

#include <cstdint>
#include <string>
#include <vector>

// Nothing here starts a session, which would show the player in the game on RetroAchievements.
namespace RetroAchievements::Library {

struct Game {
    uint32_t id;
    bool installed;
    std::string title; // empty until the titles arrive
    std::string badge; // texture key
    uint32_t unlocked;
    uint32_t total;
    bool counted; // the progress arrived, so a total of 0 means the set has no achievements
};

struct Achievement {
    uint32_t id;
    std::string title;
    std::string description;
    std::string badge; // texture key, without "_lock"
    uint32_t points;
    uint8_t type;
    float rarity;
    bool unlocked;
};

struct Set {
    bool loading;
    std::string error;
    std::vector<Achievement> achievements;
};

void Init(const std::string& userAgent);
std::vector<Game> GetGames();
std::string GetGamesError();
void RetryGames();
Set GetSet(uint32_t gameId);
void RetrySet(uint32_t gameId);
void PreloadBadges();

} // namespace RetroAchievements::Library

#endif
