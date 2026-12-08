#if defined(USE_RETROACHIEVEMENTS) && !defined(_WIN32)

#include "HTTP.h"

#include <mutex>

#include <curl/curl.h>

namespace RetroAchievements::HTTP {

namespace {

size_t Append(char* data, size_t size, size_t count, void* userdata) {
    static_cast<std::string*>(userdata)->append(data, size * count);
    return size * count;
}

} // namespace

Response Fetch(const std::string& url, const std::string& postData, const std::string& contentType,
               const std::string& userAgent) {
    static std::once_flag sInit;
    std::call_once(sInit, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });

    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        return { 0, "Couldn't start libcurl" };
    }

    std::string body;
    curl_slist* headers = nullptr;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, userAgent.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, Append);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    if (!postData.empty()) {
        headers = curl_slist_append(headers, ("Content-Type: " + contentType).c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, postData.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)postData.size());
    }

    const CURLcode result = curl_easy_perform(curl);
    long status = 0;
    if (result == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    } else {
        body = std::string("Couldn't reach the server (") + curl_easy_strerror(result) + ")";
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    return { (int)status, std::move(body) };
}

} // namespace RetroAchievements::HTTP

#endif
