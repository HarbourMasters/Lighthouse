#ifdef USE_RETROACHIEVEMENTS

#include "RetroArch.h"

#include <cstdlib>
#include <fstream>
#include <string>
#include <utility>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace RetroAchievements::RetroArch {

namespace {

namespace fs = std::filesystem;

fs::path EnvPath(const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr ? fs::path(value) : fs::path();
}

#if defined(_WIN32)
std::wstring RegistryString(HKEY root, const wchar_t* key, const wchar_t* value) {
    wchar_t buffer[MAX_PATH] = {};
    DWORD size = sizeof(buffer);
    if (RegGetValueW(root, key, value, RRF_RT_REG_SZ, nullptr, buffer, &size) != ERROR_SUCCESS) {
        return L"";
    }
    return buffer;
}
#endif

// The folders RetroArch keeps retroarch.cfg in.
std::vector<fs::path> Bases() {
    std::vector<fs::path> bases;
#if defined(_WIN32)
    // RetroArch keeps everything beside its exe, found through the installer's uninstall entry or Steam's libraries.
    constexpr const wchar_t* kUninstall = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RetroArch";
    constexpr const wchar_t* kUninstall32 =
        L"Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RetroArch";
    for (const auto& [root, key] :
         { std::pair{ HKEY_CURRENT_USER, kUninstall }, std::pair{ HKEY_LOCAL_MACHINE, kUninstall },
           std::pair{ HKEY_LOCAL_MACHINE, kUninstall32 } }) {
        std::wstring exe = RegistryString(root, key, L"DisplayIcon");
        std::erase(exe, L'"');
        if (const size_t end = exe.find(L".exe"); end != std::wstring::npos) {
            bases.push_back(fs::path(exe.substr(0, end + 4)).parent_path());
        }
    }
    const std::wstring steam = RegistryString(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");
    std::ifstream libraries(steam.empty() ? fs::path() : fs::path(steam) / "steamapps/libraryfolders.vdf");
    for (std::string line; std::getline(libraries, line);) {
        // "path"		"D:\\SteamLibrary"
        const size_t key = line.find("\"path\"");
        const size_t open = key == std::string::npos ? key : line.find('"', key + 6);
        const size_t close = line.rfind('"');
        if (open == std::string::npos || open >= close) {
            continue;
        }
        std::string library;
        for (size_t i = open + 1; i < close; i++) {
            library += line[i];
            if (line[i] == '\\' && line[i + 1] == '\\') {
                i++;
            }
        }
        bases.push_back(fs::path(library) / "steamapps/common/RetroArch");
    }
#elif defined(__APPLE__)
    if (const fs::path home = EnvPath("HOME"); !home.empty()) {
        bases.push_back(home / "Library/Application Support/RetroArch");
    }
#else
    if (const fs::path xdg = EnvPath("XDG_CONFIG_HOME"); !xdg.empty()) {
        bases.push_back(xdg / "retroarch");
    }
    if (const fs::path home = EnvPath("HOME"); !home.empty()) {
        bases.push_back(home / ".config/retroarch");
        bases.push_back(home / ".var/app/org.libretro.RetroArch/config/retroarch"); // Flatpak
        bases.push_back(home / "snap/retroarch/current/.config/retroarch");
    }
#endif
    return bases;
}

// A folder setting from retroarch.cfg, or <base>/<fallback> while it's unset. In its paths, ~ is the home folder and :
// is the base.
fs::path Folder(const fs::path& base, const std::string& setting, const char* fallback) {
    std::ifstream cfg(base / "retroarch.cfg");
    for (std::string line; std::getline(cfg, line);) {
        if (line.rfind(setting + " ", 0) != 0 && line.rfind(setting + "=", 0) != 0) {
            continue;
        }
        const size_t open = line.find('"');
        const size_t close = line.rfind('"');
        const std::string value = open < close ? line.substr(open + 1, close - open - 1) : "";
        if (value.empty() || value == "default") {
            break;
        }
        if (value[0] != '~' && value[0] != ':') {
            return value;
        }
        const fs::path root = value[0] == '~' ? EnvPath("HOME") : base;
        const size_t rest = value.find_first_not_of("/\\", 1);
        return rest == std::string::npos ? root : root / value.substr(rest);
    }
    return base / fallback;
}

} // namespace

std::vector<std::filesystem::path> BadgeFolders() {
    std::vector<fs::path> folders;
    for (const fs::path& base : Bases()) {
        const fs::path folder = Folder(base, "thumbnails_directory", "thumbnails") / "cheevos/badges";
        std::error_code error;
        if (fs::is_directory(folder, error)) {
            folders.push_back(folder);
        }
    }
    return folders;
}

std::vector<std::filesystem::path> UnlockSounds() {
    std::vector<fs::path> sounds;
    for (const fs::path& base : Bases()) {
        const fs::path folder = Folder(base, "assets_directory", "assets") / "sounds";
        for (const char* name : { "unlock.ogg", "unlock.wav" }) {
            std::error_code error;
            if (fs::is_regular_file(folder / name, error)) {
                sounds.push_back(folder / name);
            }
        }
    }
    return sounds;
}

} // namespace RetroAchievements::RetroArch

#endif
