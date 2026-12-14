#ifdef USE_RETROACHIEVEMENTS

#include "HTTP.h"

#include <mutex>
#include <shared_mutex>
#include <thread>

namespace RetroAchievements::HTTP {

namespace {

// Never destroyed, since a request thread can still be running after main returns.
struct Callbacks {
    std::shared_mutex mutex; // shared while a callback runs
    bool stopped = false;
};
Callbacks& sCallbacks = *new Callbacks;

} // namespace

void Request(std::string url, std::string postData, std::string contentType, std::string userAgent, Callback callback) {
    std::thread([url = std::move(url), postData = std::move(postData), contentType = std::move(contentType),
                 userAgent = std::move(userAgent), callback = std::move(callback)] {
        Response response = Fetch(url, postData, contentType, userAgent);
        std::shared_lock lock(sCallbacks.mutex);
        if (!sCallbacks.stopped) {
            callback(response.status, std::move(response.body));
        }
    }).detach();
}

// Waits for the callbacks already running, and drops any later ones.
void Shutdown() {
    std::unique_lock lock(sCallbacks.mutex);
    sCallbacks.stopped = true;
}

} // namespace RetroAchievements::HTTP

#endif
