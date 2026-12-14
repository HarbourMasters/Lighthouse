#ifdef USE_RETROACHIEVEMENTS

#include "Badges.h"

#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <libultraship/libultraship.h>
#include <fast/Fast3dGui.h>
#include <ship/window/gui/resource/GuiTexture.h>
#include <stb_image.h>

#include "HTTP.h"
#include "RetroAchievements.h"
#include "RetroArch.h"

namespace RetroAchievements::Badges {

namespace {

struct Download {
    std::filesystem::path cachePath;
    std::string key;
    std::string url;
};

struct Decoded {
    std::string key;
    uint8_t* pixels;
    int width;
    int height;
};

std::mutex sMutex; // guards everything below
std::unordered_set<std::string> sRequested;
std::deque<Download> sQueue;
bool sDownloading = false;
int sBatchDone = 0; // downloads finished, of sBatchTotal queued since the queue last emptied
int sBatchTotal = 0;
std::string sUserAgent;
std::vector<Decoded> sDecoded;
std::unordered_map<std::string, std::string> sTextures; // key -> texture name

void Decode(const std::string& key, const std::string& png) {
    int width = 0;
    int height = 0;
    int channels = 0;
    uint8_t* pixels = stbi_load_from_memory((const stbi_uc*)png.data(), (int)png.size(), &width, &height, &channels, 4);
    if (pixels == nullptr) {
        return;
    }
    std::lock_guard lock(sMutex);
    sDecoded.push_back({ key, pixels, width, height });
}

// One at a time: a set's first load queues a hundred-odd badges.
void StartNext() {
    Download next;
    std::string userAgent;
    {
        std::lock_guard lock(sMutex);
        if (sDownloading || sQueue.empty()) {
            return;
        }
        next = std::move(sQueue.front());
        sQueue.pop_front();
        sDownloading = true;
        userAgent = sUserAgent;
    }
    HTTP::Request(next.url, "", "", userAgent,
                  [cachePath = next.cachePath, key = next.key](int status, std::string body) {
                      const bool downloaded = status == 200 && !body.empty();
                      if (downloaded) {
                          std::error_code error;
                          std::filesystem::create_directories(cachePath.parent_path(), error);
                          std::ofstream(cachePath, std::ios::binary).write(body.data(), (std::streamsize)body.size());
                          Decode(key, body);
                      }
                      {
                          std::lock_guard lock(sMutex);
                          if (!downloaded) {
                              sRequested.erase(key);
                          }
                          sDownloading = false;
                          sBatchDone++;
                      }
                      StartNext();
                  });
}

// Any thread. A download goes to the first path.
void Load(const std::string& key, const std::vector<std::filesystem::path>& paths, const char* url,
          const std::string& userAgent) {
    {
        std::lock_guard lock(sMutex);
        if (!sRequested.insert(key).second) {
            return;
        }
        sUserAgent = userAgent;
    }
    std::ifstream file;
    for (size_t i = 0; !file.is_open() && i < paths.size(); i++) {
        file.open(paths[i], std::ios::binary);
    }
    if (file.is_open()) {
        Decode(key, std::string(std::istreambuf_iterator<char>(file), {}));
        return;
    }
    if (url == nullptr || url[0] == '\0') {
        return;
    }
    {
        std::lock_guard lock(sMutex);
        sQueue.push_back({ paths.front(), key, url });
        if (sBatchDone == sBatchTotal) {
            sBatchDone = sBatchTotal = 0;
        }
        sBatchTotal++;
    }
    StartNext();
}

void UploadPending() {
    std::vector<Decoded> decoded;
    {
        std::lock_guard lock(sMutex);
        decoded.swap(sDecoded);
    }
    if (decoded.empty()) {
        return;
    }
    auto gui = std::static_pointer_cast<Fast::Fast3dGui>(Ship::Context::GetRawInstance()->GetWindow()->GetGui());
    for (const Decoded& badge : decoded) {
        const std::string name = "ra:" + badge.key;
        // A resource needs its init data even outside an archive: its destructor logs the path from it.
        auto initData = std::make_shared<Ship::ResourceInitData>();
        initData->Format = RESOURCE_FORMAT_BINARY;
        initData->Type = static_cast<uint32_t>(RESOURCE_TYPE_GUI_TEXTURE);
        initData->ResourceVersion = 0;
        initData->Path = name;
        auto texture = std::make_shared<Ship::GuiTexture>(initData);
        texture->Data = badge.pixels; // freed by the GuiTexture once uploaded
        texture->DataSize = (size_t)badge.width * badge.height * 4;
        texture->Metadata.Width = badge.width;
        texture->Metadata.Height = badge.height;
        gui->LoadTextureFromResource(name, texture);
        std::lock_guard lock(sMutex);
        sTextures[badge.key] = name;
    }
}

// Textures upload on the render thread, and a window's Draw runs there every frame, menu open or not.
class UploadWindow : public Ship::GuiWindow {
public:
    using GuiWindow::GuiWindow;
    void InitElement() override {
    }
    void DrawElement() override {
    }
    void UpdateElement() override {
    }
    void Draw() override {
        UploadPending();
    }
};

} // namespace

std::string DefaultFolder() {
    return Ship::Context::GetPathRelativeToAppDirectory("retroachievements/badges");
}

void AddUploadWindow() {
    // No visibility CVar, since the window never hides.
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->AddGuiWindow(
        std::make_shared<UploadWindow>("", true, "RetroAchievements Badges"));
}

void Request(uint32_t gameId, const std::string& key, const char* url, const std::string& userAgent) {
    const std::filesystem::path ownPath =
        std::filesystem::path(DefaultFolder()) / std::to_string(gameId) / (key + ".png");
    std::vector<std::filesystem::path> paths = { ownPath };
    // Flat, since the player's folder can be RetroArch's cache.
    if (const std::string folder = CVarGetString(CVAR_RA("BadgeFolder"), ""); !folder.empty()) {
        paths.insert(paths.begin(), std::filesystem::path(folder) / (key + ".png"));
    }
    static const std::vector<std::filesystem::path> sRetroArchFolders = RetroArch::BadgeFolders();
    for (const std::filesystem::path& retroArch : sRetroArchFolders) {
        paths.push_back(retroArch / (key + ".png"));
    }
    Load(key, paths, url, userAgent);
}

// Named for when the avatar last changed, since a new avatar needs a new file.
void RequestAvatar(const std::string& username, const char* url, time_t updated, const std::string& userAgent) {
    const std::filesystem::path path = Ship::Context::GetPathRelativeToAppDirectory(
        "retroachievements/avatars/" + username + "-" + std::to_string((long long)updated) + ".png");
    Load("avatar_" + username, { path }, url, userAgent);
}

// nullptr until the badge is uploaded. The name stays valid for the rest of the session.
const char* Texture(const std::string& key) {
    std::lock_guard lock(sMutex);
    auto it = sTextures.find(key);
    return it != sTextures.end() ? it->second.c_str() : nullptr;
}

const char* AvatarTexture(const std::string& username) {
    return Texture("avatar_" + username);
}

DownloadProgress Downloads() {
    std::lock_guard lock(sMutex);
    if (sBatchDone == sBatchTotal) {
        return {};
    }
    return { sBatchDone, sBatchTotal };
}

} // namespace RetroAchievements::Badges

#endif
