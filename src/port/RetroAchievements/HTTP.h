#pragma once

#ifdef USE_RETROACHIEVEMENTS

#include <functional>
#include <string>

namespace RetroAchievements::HTTP {

// Request POSTs when postData isn't empty and GETs otherwise. Each request and its callback run on a new thread. The
// status is 0 when no answer came back, and the body then holds the reason.
using Callback = std::function<void(int status, std::string body)>;
void Request(std::string url, std::string postData, std::string contentType, std::string userAgent, Callback callback);
void Shutdown();

// HTTPWinHTTP.cpp and HTTPCurl.cpp each define Fetch, which Request runs on its thread.
struct Response {
    int status;
    std::string body;
};
Response Fetch(const std::string& url, const std::string& postData, const std::string& contentType,
               const std::string& userAgent);

} // namespace RetroAchievements::HTTP

#endif
