#ifdef USE_RETROACHIEVEMENTS

#include "Library.h"

#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>

#include <rc_api_runtime.h>
#include <rc_api_user.h>
#include <rc_client.h>

#include "Badges.h"
#include "HTTP.h"
#include "RetroAchievements.h"

namespace RetroAchievements::Library {

namespace {

struct Fetched {
    bool definitionsDone = false;
    bool unlocksDone = false;
    std::string error;
    std::vector<Achievement> achievements;
    std::set<uint32_t> unlockedIds;
};

std::string sUserAgent;

std::mutex sMutex;         // guards the state below: HTTP threads write it, the menu reads it
std::string sUsername;     // whose progress the state below holds
uintptr_t sGeneration = 0; // bumped on a new user, so answers to the old one's requests are dropped
bool sListRequested = false;
std::string sListError;
std::vector<Game> sGames;
std::map<uint32_t, Fetched> sSets;

// Caller holds sMutex.
void ResetFor(const std::string& username) {
    if (username == sUsername) {
        return;
    }
    sUsername = username;
    sGeneration++;
    sListRequested = false;
    sListError.clear();
    sGames.clear();
    sSets.clear();
}

void Send(const rc_api_request_t& request, std::function<void(const rc_api_server_response_t&)> handler) {
    HTTP::Request(request.url, request.post_data ? request.post_data : "",
                  request.content_type ? request.content_type : "application/x-www-form-urlencoded", sUserAgent,
                  [handler](int status, std::string body) {
                      rc_api_server_response_t response = {};
                      response.body = body.c_str();
                      response.body_length = body.size();
                      response.http_status_code = status;
                      handler(response);
                  });
}

void TitlesCallback(int, const char*, rc_client_game_title_list_t* list, rc_client_t*, void* generation) {
    if (list == nullptr) {
        return;
    }
    for (uint32_t i = 0; i < list->num_entries; i++) {
        const rc_client_game_title_entry_t& entry = list->entries[i];
        const std::string badge = std::string("game_") + entry.badge_name;
        Badges::Request(entry.game_id, badge, entry.badge_url, sUserAgent);
        std::lock_guard lock(sMutex);
        if ((uintptr_t)generation != sGeneration) {
            break;
        }
        for (Game& game : sGames) {
            if (game.id == entry.game_id) {
                game.title = entry.title;
                game.badge = badge;
            }
        }
    }
    rc_client_destroy_game_title_list(list);
}

void ProgressCallback(int, const char*, rc_client_all_user_progress_t* list, rc_client_t*, void* generation) {
    if (list == nullptr) {
        return;
    }
    {
        std::lock_guard lock(sMutex);
        if ((uintptr_t)generation == sGeneration) {
            // A set with no achievements isn't in the list.
            for (Game& game : sGames) {
                game.counted = true;
            }
            for (uint32_t i = 0; i < list->num_entries; i++) {
                const rc_client_all_user_progress_entry_t& entry = list->entries[i];
                for (Game& game : sGames) {
                    if (game.id == entry.game_id) {
                        game.unlocked = entry.num_unlocked_achievements;
                        game.total = entry.num_achievements;
                    }
                }
            }
        }
    }
    rc_client_destroy_all_user_progress(list);
}

struct ListRequest {
    uintptr_t generation;
    std::vector<LibraryGame> listed;
};

// The hash library has some hashes in uppercase, and rc_hash writes them in lowercase.
std::string Lowercase(std::string hash) {
    std::transform(hash.begin(), hash.end(), hash.begin(), [](unsigned char c) { return std::tolower(c); });
    return hash;
}

void HashLibraryCallback(int result, const char* error, rc_client_hash_library_t* library, rc_client_t* client,
                         void* userdata) {
    std::unique_ptr<ListRequest> request((ListRequest*)userdata);
    if (library == nullptr) {
        std::lock_guard lock(sMutex);
        if (request->generation == sGeneration) {
            sListError = error ? error : rc_error_str(result);
        }
        return;
    }
    std::map<std::string, uint32_t> gameIds;
    for (uint32_t i = 0; i < library->num_entries; i++) {
        gameIds[Lowercase(library->entries[i].hash)] = library->entries[i].game_id;
    }
    rc_client_destroy_hash_library(library);

    std::vector<Game> games;
    std::vector<uint32_t> ids;
    for (const LibraryGame& listed : request->listed) {
        const auto id = gameIds.find(Lowercase(listed.hash));
        if (id == gameIds.end()) {
            continue;
        }
        // Versions of a game share one set.
        auto game = std::find_if(games.begin(), games.end(), [&](const Game& g) { return g.id == id->second; });
        if (game != games.end()) {
            game->installed |= listed.installed;
            continue;
        }
        games.push_back({ id->second, listed.installed, "", "", 0, 0, false });
        ids.push_back(id->second);
    }
    {
        std::lock_guard lock(sMutex);
        if (request->generation != sGeneration) {
            return;
        }
        sGames = games;
    }
    void* generation = (void*)request->generation;
    rc_client_begin_fetch_game_titles(client, ids.data(), (uint32_t)ids.size(), TitlesCallback, generation);
    rc_client_begin_fetch_all_user_progress(client, Port::ConsoleId(), ProgressCallback, generation);
}

// Not on the menu's thread, since Port::LibraryGames() can take a while.
void RequestList(uintptr_t generation) {
    std::thread([generation] {
        rc_client_begin_fetch_hash_library(GetClient(), Port::ConsoleId(), HashLibraryCallback,
                                           new ListRequest{ generation, Port::LibraryGames() });
    }).detach();
}

// Caller holds sMutex. Records the error and returns nullptr when the answer is a failure or out of date.
Fetched* Answer(uint32_t gameId, uintptr_t generation, int result, const rc_api_response_t& response) {
    if (generation != sGeneration) {
        return nullptr;
    }
    Fetched& set = sSets[gameId];
    if (result != RC_OK || !response.succeeded) {
        set.error = response.error_message ? response.error_message : rc_error_str(result);
        return nullptr;
    }
    return &set;
}

void RequestSet(uint32_t gameId, uintptr_t generation) {
    const rc_client_user_t* user = rc_client_get_user_info(GetClient());
    if (user == nullptr) {
        return;
    }
    const std::string username = user->username;
    const std::string token = user->token;

    rc_api_request_t request;
    rc_api_fetch_game_sets_request_t setsParams = { username.c_str(), token.c_str(), gameId, nullptr };
    if (rc_api_init_fetch_game_sets_request(&request, &setsParams) == RC_OK) {
        Send(request, [gameId, generation](const rc_api_server_response_t& server) {
            rc_api_fetch_game_sets_response_t response;
            const int result = rc_api_process_fetch_game_sets_server_response(&response, &server);
            std::vector<Achievement> achievements;
            for (uint32_t i = 0; result == RC_OK && i < response.num_sets; i++) {
                const rc_api_achievement_set_definition_t& set = response.sets[i];
                for (uint32_t j = 0; set.type == RC_ACHIEVEMENT_SET_TYPE_CORE && j < set.num_achievements; j++) {
                    const rc_api_achievement_definition_t& achievement = set.achievements[j];
                    if (achievement.category != RC_ACHIEVEMENT_CATEGORY_CORE || IsClientWarning(achievement.id)) {
                        continue;
                    }
                    Badges::Request(gameId, achievement.badge_name, achievement.badge_url, sUserAgent);
                    Badges::Request(gameId, std::string(achievement.badge_name) + "_lock", achievement.badge_locked_url,
                                    sUserAgent);
                    achievements.push_back({ achievement.id, achievement.title, achievement.description,
                                             achievement.badge_name, achievement.points, (uint8_t)achievement.type,
                                             achievement.rarity, false });
                }
            }
            {
                std::lock_guard lock(sMutex);
                if (Fetched* set = Answer(gameId, generation, result, response.response)) {
                    set->achievements = std::move(achievements);
                    set->definitionsDone = true;
                }
            }
            rc_api_destroy_fetch_game_sets_response(&response);
        });
        rc_api_destroy_request(&request);
    }

    rc_api_fetch_user_unlocks_request_t unlocksParams = { username.c_str(), token.c_str(), gameId, 0 };
    if (rc_api_init_fetch_user_unlocks_request(&request, &unlocksParams) == RC_OK) {
        Send(request, [gameId, generation](const rc_api_server_response_t& server) {
            rc_api_fetch_user_unlocks_response_t response;
            const int result = rc_api_process_fetch_user_unlocks_server_response(&response, &server);
            {
                std::lock_guard lock(sMutex);
                if (Fetched* set = Answer(gameId, generation, result, response.response)) {
                    set->unlockedIds.insert(response.achievement_ids,
                                            response.achievement_ids + response.num_achievement_ids);
                    set->unlocksDone = true;
                }
            }
            rc_api_destroy_fetch_user_unlocks_response(&response);
        });
        rc_api_destroy_request(&request);
    }
}

} // namespace

void Init(const std::string& userAgent) {
    sUserAgent = userAgent;
}

// Requests the list on the first call for each user.
std::vector<Game> GetGames() {
    if (GetLoginState() != LoginState::LoggedIn) {
        return {};
    }
    const std::string username = GetUsername();
    uintptr_t generation;
    {
        std::lock_guard lock(sMutex);
        ResetFor(username);
        if (sListRequested) {
            return sGames;
        }
        sListRequested = true;
        generation = sGeneration;
    }
    RequestList(generation);
    std::lock_guard lock(sMutex);
    return sGames;
}

std::string GetGamesError() {
    std::lock_guard lock(sMutex);
    return sListError;
}

void RetryGames() {
    std::lock_guard lock(sMutex);
    sListRequested = false;
    sListError.clear();
}

// Requests the set on the first call for each user.
Set GetSet(uint32_t gameId) {
    if (GetLoginState() != LoginState::LoggedIn) {
        return { false, "", {} };
    }
    const std::string username = GetUsername();
    uintptr_t generation;
    {
        std::lock_guard lock(sMutex);
        ResetFor(username);
        if (auto it = sSets.find(gameId); it != sSets.end()) {
            const Fetched& fetched = it->second;
            Set set = { fetched.error.empty() && !(fetched.definitionsDone && fetched.unlocksDone), fetched.error,
                        fetched.achievements };
            for (Achievement& achievement : set.achievements) {
                achievement.unlocked = fetched.unlockedIds.count(achievement.id) > 0;
            }
            return set;
        }
        sSets[gameId];
        generation = sGeneration;
    }
    RequestSet(gameId, generation);
    return { true, "", {} };
}

void RetrySet(uint32_t gameId) {
    std::lock_guard lock(sMutex);
    sSets.erase(gameId);
}

// Requests every set, which queues its badges.
void PreloadBadges() {
    for (const Game& game : GetGames()) {
        GetSet(game.id);
    }
}

} // namespace RetroAchievements::Library

#endif
