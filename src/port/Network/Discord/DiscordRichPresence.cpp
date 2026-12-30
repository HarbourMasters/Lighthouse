#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <libultraship/bridge/consolevariablebridge.h>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

#include "port/GameStatus.h"
#include "port/Network/Discord/DiscordRichPresence.h"
#include "port/Romhack/RomhackCompat.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/ShipInit.hpp"

extern "C" {
#include "functions.h"
#include "enums.h"
#include "variables.h"
}

#ifdef DISCORD_PRESENCE_SUPPORTED
#ifdef _WIN32
#include <Windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif
#endif

namespace DiscordRichPresence {
#ifdef DISCORD_PRESENCE_SUPPORTED
constexpr char DiscordApplicationId[] = "1587808838872997990";
constexpr char DiscordLogoAssetKey[] = "lighthouse_logo";
typedef enum class DiscordOpcode : uint32_t {
    Handshake,
    Frame,
    Close,
    Ping,
    Pong,
} DiscordOpcode;

struct PresenceState {
    std::string details;
    std::string state;
    bool showElapsedTime = true;

    bool operator==(const PresenceState&) const = default;
};

class DiscordPresenceClient {
public:
    static DiscordPresenceClient& GetInstance() {
        static DiscordPresenceClient instance;
        return instance;
    }

    ~DiscordPresenceClient() {
        Shutdown();
    }

    void Start() {
        std::lock_guard<std::mutex> lock(mutex);
        if (worker.joinable()) {
            return;
        }
        stopRequested = false;
        sessionStart = std::time(nullptr);
        worker = std::thread(&DiscordPresenceClient::Run, this);
    }

    void Update() {
        const std::optional<PresenceState> presence = GetPresenceState();
        if (!presence) {
            return;
        }
        std::lock_guard<std::mutex> lock(mutex);
        if (pendingPresence == presence) {
            return;
        }
        pendingPresence = presence;
        updatePending = true;
        condition.notify_one();
    }

    void Shutdown() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!worker.joinable()) {
                return;
            }
            stopRequested = true;
        }
        condition.notify_one();
        worker.join();
        std::lock_guard<std::mutex> lock(mutex);
        pendingPresence.reset();
        updatePending = false;
    }

private:
#ifdef _WIN32
    HANDLE pipe = INVALID_HANDLE_VALUE;
#else
    int socket = -1;
#endif
    std::condition_variable condition;
    std::mutex mutex;
    std::thread worker;
    std::optional<PresenceState> pendingPresence;
    bool updatePending = false;
    bool stopRequested = false;
    std::optional<PresenceState> lastPresence;
    std::time_t sessionStart = 0;
    uint64_t nextNonce = 0;
    bool ready = false;
    std::vector<uint8_t> receivedData;

    [[nodiscard]] bool IsConnected() const {
#ifdef _WIN32
        return pipe != INVALID_HANDLE_VALUE;
#else
        return socket >= 0;
#endif
    }

    [[nodiscard]] static std::optional<PresenceState> GetPresenceState() {
        const enum map_e map = gsworld_getMap();
        const enum game_mode_e mode = (enum game_mode_e)getGameMode();
        std::string location;
        PresenceState presence;
        if (map == MAP_91_FILE_SELECT) {
            location = "File Select";
        } else if (mode == GAME_MODE_7_ATTRACT_DEMO || map == MAP_1E_CS_START_NINTENDO ||
                   map == MAP_1F_CS_START_RAREWARE) {
            location = "Title Screen";
        } else if (mode != GAME_MODE_3_NORMAL && mode != GAME_MODE_4_PAUSED) {
            return std::nullopt;
        } else {
            const GameStatusTitleData title = GameStatus_GetTitleData(map);
            const GameStatusLocation place = GameStatus_GetLocation(map);
            location = place.level;
            if (!place.area.empty() && CVarGetInteger(CVAR_DISCORD_SHOW_AREA, 1)) {
                location += " (" + place.area + ")";
            }
            if (title.showStats && CVarGetInteger(CVAR_DISCORD_SHOW_COLLECTIBLES, 1)) {
                // Note, puzzle piece and skull emoji, escaped since MSVC reads source as ANSI
                presence.state = "\xF0\x9F\x8E\xB5" + title.notes + " \xF0\x9F\xA7\xA9" + title.jiggies +
                                 " \xF0\x9F\x92\x80" + title.tokens;
            }
        }
        if (RomhackConfig_IsActive()) {
            const std::string known = Lighthouse::CurrentRomhackName();
            const std::string hack = known.empty() ? "Romhack" : known;
            location = location == hack ? hack : hack + " (" + location + ")";
        }
        if (CVarGetInteger(CVAR_DISCORD_SHOW_LOCATION, 1)) {
            presence.details = location;
        }
        const int players = CVarGetInteger(CVAR_DISCORD_SHOW_ANCHOR_PLAYERS, 1) ? GameStatus_GetAnchorPlayers() : 0;
        if (players > 0) {
            if (!presence.state.empty()) {
                presence.state += ' ';
            }
            // Two people emoji
            presence.state += "\xF0\x9F\x91\xA5" + std::to_string(players);
        }
        presence.showElapsedTime = CVarGetInteger(CVAR_DISCORD_SHOW_ELAPSED_TIME, 1);
        return presence;
    }

    void Run() {
        auto nextRetry = std::chrono::steady_clock::now();
        auto nextSend = nextRetry;
        while (true) {
            std::optional<PresenceState> presence;
            {
                std::unique_lock<std::mutex> lock(mutex);
                condition.wait_until(lock, nextRetry, [this] { return stopRequested || updatePending; });
                if (stopRequested) {
                    break;
                }
                updatePending = false;
                presence = pendingPresence;
            }

            if (!presence.has_value()) {
                nextRetry = std::chrono::steady_clock::now() + std::chrono::seconds(5);
                continue;
            }

            if (!IsConnected() && !Connect()) {
                SPDLOG_DEBUG("[Discord] Failed to connect to Discord IPC; retrying in 5 seconds.");
                nextRetry = std::chrono::steady_clock::now() + std::chrono::seconds(5);
                continue;
            }
            if (!ready) {
                if (!ReadAvailable()) {
                    Disconnect();
                    nextRetry = std::chrono::steady_clock::now() + std::chrono::seconds(5);
                    continue;
                }
                nextRetry = std::chrono::steady_clock::now() + std::chrono::milliseconds(100);
                continue;
            }
            if (!lastPresence.has_value() || *lastPresence != *presence) {
                const auto now = std::chrono::steady_clock::now();
                if (now < nextSend) {
                    nextRetry = nextSend;
                    continue;
                }
                if (!SetActivity(*presence)) {
                    Disconnect();
                    nextRetry = std::chrono::steady_clock::now() + std::chrono::seconds(5);
                    continue;
                }
                lastPresence = presence;
                nextSend = now + std::chrono::seconds(4);
            }
            if (!ReadAvailable()) {
                Disconnect();
                lastPresence.reset();
            }
            nextRetry = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        }

        if (IsConnected()) {
            ClearActivity();
        }
        Disconnect();
        lastPresence.reset();
        receivedData.clear();
    }

    [[nodiscard]] bool Connect() {
#ifdef _WIN32
        for (uint32_t index = 0; index < 10; index++) {
            const std::wstring pipeName = L"\\\\?\\pipe\\discord-ipc-" + std::to_wstring(index);
            pipe = CreateFileW(pipeName.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (pipe != INVALID_HANDLE_VALUE) {
                break;
            }
        }
#else
        for (const std::string& directory : GetIpcDirectories()) {
            for (uint32_t index = 0; index < 10; index++) {
                const std::string path = directory + "/discord-ipc-" + std::to_string(index);
                if (path.size() >= sizeof(sockaddr_un{}.sun_path)) {
                    continue;
                }

                const int candidateSocket = ::socket(AF_UNIX, SOCK_STREAM, 0);
                if (candidateSocket < 0) {
                    continue;
                }

#ifdef __APPLE__
                const int disableSigPipe = 1;
                if (setsockopt(candidateSocket, SOL_SOCKET, SO_NOSIGPIPE, &disableSigPipe, sizeof(disableSigPipe)) <
                    0) {
                    close(candidateSocket);
                    continue;
                }
#endif

                sockaddr_un address{};
                address.sun_family = AF_UNIX;
                std::memcpy(address.sun_path, path.c_str(), path.size() + 1);
                const socklen_t addressLength =
                    static_cast<socklen_t>(offsetof(sockaddr_un, sun_path) + path.size() + 1);
                if (::connect(candidateSocket, reinterpret_cast<sockaddr*>(&address), addressLength) == 0) {
                    socket = candidateSocket;
                    break;
                }
                close(candidateSocket);
            }
            if (IsConnected()) {
                break;
            }
        }

        if (IsConnected()) {
            const int flags = fcntl(socket, F_GETFL);
            if (flags < 0 || fcntl(socket, F_SETFL, flags | O_NONBLOCK) < 0) {
                Disconnect();
                return false;
            }
        }
#endif

        if (!IsConnected()) {
            return false;
        }

        const nlohmann::json handshake = {
            { "v", 1 },
            { "client_id", DiscordApplicationId },
        };
        if (!SendFrame(DiscordOpcode::Handshake, handshake)) {
            Disconnect();
            return false;
        }
        return true;
    }

    [[nodiscard]] bool SetActivity(const PresenceState& presence) {
        nlohmann::json activity = {
            { "assets",
              {
                  { "large_image", DiscordLogoAssetKey },
                  { "large_text", "Lighthouse" },
              } },
        };
        if (!presence.details.empty()) {
            activity["details"] = presence.details;
        }
        if (!presence.state.empty()) {
            activity["state"] = presence.state;
        }
        if (presence.showElapsedTime) {
            activity["timestamps"] = { { "start", sessionStart } };
        }
        const nlohmann::json payload = {
            { "cmd", "SET_ACTIVITY" },
            { "nonce", GetNextNonce() },
            { "args",
              {
                  { "pid", GetCurrentProcessId() },
                  { "activity", activity },
              } },
        };
        return SendFrame(DiscordOpcode::Frame, payload);
    }

    void ClearActivity() {
        const nlohmann::json payload = {
            { "cmd", "SET_ACTIVITY" },
            { "nonce", GetNextNonce() },
            { "args",
              {
                  { "pid", GetCurrentProcessId() },
                  { "activity", nullptr },
              } },
        };
        static_cast<void>(SendFrame(DiscordOpcode::Frame, payload));
    }

    [[nodiscard]] bool SendFrame(DiscordOpcode opcode, const nlohmann::json& payload) {
        const std::string serializedPayload = payload.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
        std::vector<uint8_t> frame(8 + serializedPayload.size());
        WriteUint32(frame.data(), static_cast<uint32_t>(opcode));
        WriteUint32(frame.data() + 4, static_cast<uint32_t>(serializedPayload.size()));
        std::memcpy(frame.data() + 8, serializedPayload.data(), serializedPayload.size());
        return WriteAll(frame.data(), frame.size());
    }

    [[nodiscard]] bool ReadAvailable() {
#ifdef _WIN32
        while (true) {
            DWORD bytesAvailable = 0;
            if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &bytesAvailable, nullptr)) {
                return false;
            }
            if (bytesAvailable == 0) {
                break;
            }
            std::vector<uint8_t> buffer(bytesAvailable);
            DWORD bytesRead = 0;
            if (!ReadFile(pipe, buffer.data(), bytesAvailable, &bytesRead, nullptr)) {
                return false;
            }
            receivedData.insert(receivedData.end(), buffer.begin(), buffer.begin() + bytesRead);
        }
#else
        while (true) {
            uint8_t buffer[4096];
            const ssize_t bytesRead = recv(socket, buffer, sizeof(buffer), 0);
            if (bytesRead > 0) {
                receivedData.insert(receivedData.end(), buffer, buffer + bytesRead);
                continue;
            }
            if (bytesRead == 0) {
                return false;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            return false;
        }
#endif
        return ProcessReceivedFrames();
    }

    [[nodiscard]] bool ProcessReceivedFrames() {
        while (receivedData.size() >= 8) {
            const DiscordOpcode opcode = static_cast<DiscordOpcode>(ReadUint32(receivedData.data()));
            const uint32_t payloadSize = ReadUint32(receivedData.data() + 4);
            if (payloadSize > 1024 * 1024) {
                return false;
            }
            if (receivedData.size() < 8 + payloadSize) {
                break;
            }

            if (opcode == DiscordOpcode::Close) {
                return false;
            }
            const std::string payload(reinterpret_cast<const char*>(receivedData.data() + 8), payloadSize);
            if (opcode == DiscordOpcode::Ping) {
                const nlohmann::json ping = nlohmann::json::parse(payload, nullptr, false);
                if (ping.is_discarded() || !SendFrame(DiscordOpcode::Pong, ping)) {
                    return false;
                }
            } else if (opcode == DiscordOpcode::Frame) {
                const nlohmann::json response = nlohmann::json::parse(payload, nullptr, false);
                if (!response.is_discarded() && response.contains("evt") && response["evt"].is_string() &&
                    response["evt"] == "READY") {
                    ready = true;
                }
            }
            receivedData.erase(receivedData.begin(), receivedData.begin() + 8 + payloadSize);
        }
        return true;
    }

    [[nodiscard]] bool WriteAll(const uint8_t* data, size_t size) {
#ifdef _WIN32
        while (size > 0) {
            DWORD bytesWritten = 0;
            if (!WriteFile(pipe, data, static_cast<DWORD>(size), &bytesWritten, nullptr) || bytesWritten == 0) {
                return false;
            }
            data += bytesWritten;
            size -= bytesWritten;
        }
#else
        while (size > 0) {
            const ssize_t bytesWritten = send(socket, data, size,
#ifdef __linux__
                                              MSG_NOSIGNAL
#else
                                              0
#endif
            );
            if (bytesWritten <= 0) {
                return false;
            }
            data += bytesWritten;
            size -= static_cast<size_t>(bytesWritten);
        }
#endif
        return true;
    }

    void Disconnect() {
#ifdef _WIN32
        if (pipe != INVALID_HANDLE_VALUE) {
            CloseHandle(pipe);
            pipe = INVALID_HANDLE_VALUE;
        }
#else
        if (socket >= 0) {
            close(socket);
            socket = -1;
        }
#endif
        ready = false;
        lastPresence.reset();
        receivedData.clear();
    }

    static void WriteUint32(uint8_t* buffer, uint32_t value) {
        buffer[0] = static_cast<uint8_t>(value);
        buffer[1] = static_cast<uint8_t>(value >> 8);
        buffer[2] = static_cast<uint8_t>(value >> 16);
        buffer[3] = static_cast<uint8_t>(value >> 24);
    }

    [[nodiscard]] static uint32_t ReadUint32(const uint8_t* buffer) {
        return static_cast<uint32_t>(buffer[0]) | (static_cast<uint32_t>(buffer[1]) << 8) |
               (static_cast<uint32_t>(buffer[2]) << 16) | (static_cast<uint32_t>(buffer[3]) << 24);
    }

    std::string GetNextNonce() {
        return "lighthouse-presence-" + std::to_string(nextNonce++);
    }

    [[nodiscard]] static uint32_t GetCurrentProcessId() {
#ifdef _WIN32
        return ::GetCurrentProcessId();
#else
        return static_cast<uint32_t>(getpid());
#endif
    }

#ifndef _WIN32
    [[nodiscard]] static std::vector<std::string> GetIpcDirectories() {
        std::vector<std::string> directories;
        for (const char* environmentVariable : { "XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP" }) {
            const char* value = std::getenv(environmentVariable);
            if (value != nullptr && value[0] != '\0') {
                directories.emplace_back(value);
                // Flatpak and Snap Discord keep the socket in a directory of their own
                directories.emplace_back(std::string(value) + "/app/com.discordapp.Discord");
                directories.emplace_back(std::string(value) + "/snap.discord");
            }
        }
        directories.emplace_back("/tmp");
        return directories;
    }
#endif
};

void RegisterDiscordPresence() {
    if (CVarGetInteger(CVAR_DISCORD_PRESENCE, 0)) {
        DiscordPresenceClient::GetInstance().Start();
    } else {
        DiscordPresenceClient::GetInstance().Shutdown();
    }
}

void Update() {
    if (CVarGetInteger(CVAR_DISCORD_PRESENCE, 0)) {
        DiscordPresenceClient::GetInstance().Update();
    }
}

static RegisterShipInitFunc initFunc(RegisterDiscordPresence, { CVAR_DISCORD_PRESENCE });
#else
void Update() {
}
#endif
} // namespace DiscordRichPresence
