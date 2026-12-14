#if defined(USE_RETROACHIEVEMENTS) && defined(_WIN32)

#include "HTTP.h"

#include <windows.h>
#include <winhttp.h>

namespace RetroAchievements::HTTP {

namespace {

std::wstring Widen(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0);
    std::wstring wide(length, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), wide.data(), length);
    return wide;
}

} // namespace

Response Fetch(const std::string& url, const std::string& postData, const std::string& contentType,
               const std::string& userAgent) {
    const std::wstring wideUrl = Widen(url);
    URL_COMPONENTS parts = {};
    parts.dwStructSize = sizeof(parts);
    // -1 asks WinHttpCrackUrl for pointers into the URL rather than copies.
    parts.dwHostNameLength = (DWORD)-1;
    parts.dwUrlPathLength = (DWORD)-1;
    parts.dwExtraInfoLength = (DWORD)-1;
    if (!WinHttpCrackUrl(wideUrl.c_str(), 0, 0, &parts)) {
        return { 0, "Invalid URL" };
    }
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    // The query string follows the path in the same buffer.
    const std::wstring object(parts.lpszUrlPath, parts.dwUrlPathLength + parts.dwExtraInfoLength);
    const bool post = !postData.empty();

    int status = 0;
    std::string body;
    DWORD error = 0;

    HINTERNET session = WinHttpOpen(Widen(userAgent).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (session) {
        WinHttpSetTimeouts(session, 10000, 10000, 30000, 30000);
    }
    HINTERNET connection = session ? WinHttpConnect(session, host.c_str(), parts.nPort, 0) : nullptr;
    HINTERNET request = connection
                            ? WinHttpOpenRequest(connection, post ? L"POST" : L"GET", object.c_str(), nullptr,
                                                 WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                 parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)
                            : nullptr;
    if (request) {
        const std::wstring headers = post ? L"Content-Type: " + Widen(contentType) : L"";
        if (WinHttpSendRequest(request, headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(),
                               headers.empty() ? 0 : (DWORD)-1L, post ? (LPVOID)postData.data() : nullptr,
                               (DWORD)postData.size(), (DWORD)postData.size(), 0) &&
            WinHttpReceiveResponse(request, nullptr)) {
            DWORD code = 0;
            DWORD size = sizeof(code);
            WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX);
            status = (int)code;

            DWORD available = 0;
            while (WinHttpQueryDataAvailable(request, &available) && available > 0) {
                const size_t offset = body.size();
                body.resize(offset + available);
                DWORD read = 0;
                if (!WinHttpReadData(request, body.data() + offset, available, &read)) {
                    body.resize(offset);
                    break;
                }
                body.resize(offset + read);
            }
        }
    }
    if (status == 0) {
        error = GetLastError();
    }

    if (request) {
        WinHttpCloseHandle(request);
    }
    if (connection) {
        WinHttpCloseHandle(connection);
    }
    if (session) {
        WinHttpCloseHandle(session);
    }

    if (status == 0) {
        return { 0, "Couldn't reach the server (WinHTTP error " + std::to_string(error) + ")" };
    }
    return { status, std::move(body) };
}

} // namespace RetroAchievements::HTTP

#endif
