#ifdef USE_RETROACHIEVEMENTS

#include "Sounds.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include <libultraship/libultraship.h>
#include <vorbis/vorbisfile.h>
#define DR_WAV_IMPLEMENTATION
#include <dr_wav.h>

#include "RetroAchievements.h"
#include "RetroArch.h"

namespace RetroAchievements::Sounds {

namespace {

constexpr const char* kShippedFolder = "sounds/retroachievements/";
constexpr const char* kOff = "Off";

struct Source {
    bool shipped; // in the port's archives, or else a file on disk
    std::string path;
};

std::mutex sMutex; // guards the four below
std::map<std::string, Source> sSources;
std::vector<std::string> sNames = { kOff };
std::map<std::string, std::shared_ptr<const std::vector<int16_t>>> sDecoded;
bool sScanned = false;

std::mutex sPlayingMutex; // guards the two below, which the audio thread reads
std::shared_ptr<const std::vector<int16_t>> sPlaying;
size_t sPosition = 0; // in samples, not frames

std::string Extension(const std::filesystem::path& path) {
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return extension;
}

bool IsSoundFile(const std::filesystem::path& path) {
    const std::string extension = Extension(path);
    return extension == ".ogg" || extension == ".wav";
}

struct MemoryReader {
    const char* data;
    size_t size;
    size_t position;
};

size_t VorbisRead(void* out, size_t size, size_t count, void* source) {
    auto* reader = (MemoryReader*)source;
    const size_t bytes = std::min(size * count, reader->size - reader->position);
    std::memcpy(out, reader->data + reader->position, bytes);
    reader->position += bytes;
    return size ? bytes / size : 0;
}

int VorbisSeek(void* source, ogg_int64_t offset, int whence) {
    auto* reader = (MemoryReader*)source;
    const ogg_int64_t base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? (ogg_int64_t)reader->position : reader->size;
    const ogg_int64_t target = base + offset;
    if (target < 0 || target > (ogg_int64_t)reader->size) {
        return -1;
    }
    reader->position = (size_t)target;
    return 0;
}

long VorbisTell(void* source) {
    return (long)((MemoryReader*)source)->position;
}

// Interleaved stereo at the output rate.
std::vector<int16_t> Decode(const std::vector<char>& bytes, bool ogg) {
    std::vector<int16_t> pcm;
    int channels = 0;
    uint32_t rate = 0;
    if (ogg) {
        MemoryReader reader = { bytes.data(), bytes.size(), 0 };
        const ov_callbacks callbacks = { VorbisRead, VorbisSeek, nullptr, VorbisTell };
        OggVorbis_File file;
        if (ov_open_callbacks(&reader, &file, nullptr, 0, callbacks) != 0) {
            return {};
        }
        const vorbis_info* info = ov_info(&file, -1);
        channels = info->channels;
        rate = (uint32_t)info->rate;
        char buffer[4096];
        int bitstream = 0;
        long got = 0;
        while ((got = ov_read(&file, buffer, sizeof(buffer), 0, 2, 1, &bitstream)) > 0) {
            const int16_t* samples = (const int16_t*)buffer;
            pcm.insert(pcm.end(), samples, samples + got / 2);
        }
        ov_clear(&file);
    } else {
        unsigned int wavChannels = 0;
        unsigned int wavRate = 0;
        drwav_uint64 frames = 0;
        drwav_int16* samples = drwav_open_memory_and_read_pcm_frames_s16(bytes.data(), bytes.size(), &wavChannels,
                                                                         &wavRate, &frames, nullptr);
        if (samples == nullptr) {
            return {};
        }
        pcm.assign(samples, samples + frames * wavChannels);
        drwav_free(samples, nullptr);
        channels = (int)wavChannels;
        rate = wavRate;
    }
    if (channels < 1 || rate == 0 || pcm.size() < (size_t)channels) {
        return {};
    }

    const uint32_t outRate = Port::SampleRate();
    const size_t inFrames = pcm.size() / channels;
    const size_t outFrames = (size_t)((double)inFrames * outRate / rate);
    std::vector<int16_t> stereo(outFrames * 2);
    for (size_t i = 0; i < outFrames; i++) {
        const double at = (double)i * rate / outRate;
        const size_t a = std::min((size_t)at, inFrames - 1);
        const size_t b = std::min(a + 1, inFrames - 1);
        const double t = at - (double)a;
        for (int channel = 0; channel < 2; channel++) {
            const int from = std::min(channel, channels - 1);
            stereo[i * 2 + channel] = (int16_t)(pcm[a * channels + from] * (1.0 - t) + pcm[b * channels + from] * t);
        }
    }
    return stereo;
}

std::vector<char> ReadSource(const Source& source) {
    if (source.shipped) {
        auto file = Ship::Context::GetRawInstance()->GetResourceManager()->GetArchiveManager()->LoadFile(source.path);
        if (file == nullptr || file->Buffer == nullptr) {
            return {};
        }
        return std::vector<char>(file->Buffer->begin() + file->BufferOffset, file->Buffer->end());
    }
    std::ifstream in(source.path, std::ios::binary);
    return std::vector<char>(std::istreambuf_iterator<char>(in), {});
}

// The first unlock of the session can come before the menu has opened the list.
void ScanOnce() {
    {
        std::lock_guard lock(sMutex);
        if (sScanned) {
            return;
        }
    }
    Refresh();
}

std::shared_ptr<const std::vector<int16_t>> Load(const std::string& name) {
    ScanOnce();
    Source source;
    {
        std::lock_guard lock(sMutex);
        if (auto decoded = sDecoded.find(name); decoded != sDecoded.end()) {
            return decoded->second;
        }
        auto found = sSources.find(name);
        if (found == sSources.end()) {
            return nullptr;
        }
        source = found->second;
    }
    auto decoded =
        std::make_shared<const std::vector<int16_t>>(Decode(ReadSource(source), Extension(source.path) == ".ogg"));
    if (decoded->empty()) {
        return nullptr;
    }
    std::lock_guard lock(sMutex);
    sDecoded[name] = decoded;
    return decoded;
}

} // namespace

std::string DefaultFolder() {
    return Ship::Context::GetPathRelativeToAppDirectory("retroachievements/sounds");
}

std::string CustomFolder() {
    const std::string folder = CVarGetString(CVAR_RA("SoundFolder"), "");
    return folder.empty() ? DefaultFolder() : folder;
}

void Refresh() {
    std::map<std::string, Source> sources;
    auto shipped = Ship::Context::GetRawInstance()->GetResourceManager()->GetArchiveManager()->ListFiles(
        std::string(kShippedFolder) + "*");
    if (shipped != nullptr) {
        for (const std::string& path : *shipped) {
            if (IsSoundFile(path)) {
                sources[std::filesystem::path(path).stem().string()] = { true, path };
            }
        }
    }
    if (const auto retroArch = RetroArch::UnlockSounds(); !retroArch.empty()) {
        sources["RetroArch"] = { false, retroArch.front().string() };
    }
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(CustomFolder(), error)) {
        if (entry.is_regular_file() && IsSoundFile(entry.path())) {
            std::string name = entry.path().stem().string();
            if (sources.contains(name) || name == kOff) {
                name += " (custom)";
            }
            sources[name] = { false, entry.path().string() };
        }
    }

    std::vector<std::string> names = { kOff };
    for (const auto& [name, source] : sources) {
        names.push_back(name);
    }
    std::lock_guard lock(sMutex);
    sSources = std::move(sources);
    sNames = std::move(names);
    sDecoded.clear(); // a replaced file decodes again
    sScanned = true;
}

std::vector<std::string> List() {
    std::lock_guard lock(sMutex);
    return sNames;
}

std::string Default() {
    ScanOnce();
    std::lock_guard lock(sMutex);
    return sNames.size() > 1 ? sNames[1] : kOff;
}

void Preload(const std::string& name) {
    std::thread([name] { Load(name); }).detach();
}

void Play(const std::string& name) {
    std::shared_ptr<const std::vector<int16_t>> pcm = Load(name);
    if (pcm == nullptr) {
        return;
    }
    std::lock_guard lock(sPlayingMutex);
    sPlaying = std::move(pcm);
    sPosition = 0;
}

// Audio thread. The buffer is interleaved stereo at Port::SampleRate().
void Mix(int16_t* stereo, size_t frames) {
    std::lock_guard lock(sPlayingMutex);
    if (sPlaying == nullptr) {
        return;
    }
    const size_t count = std::min(frames * 2, sPlaying->size() - sPosition);
    for (size_t i = 0; i < count; i++) {
        stereo[i] = (int16_t)std::clamp(stereo[i] + (*sPlaying)[sPosition + i], -32768, 32767);
    }
    sPosition += count;
    if (sPosition >= sPlaying->size()) {
        sPlaying.reset();
    }
}

} // namespace RetroAchievements::Sounds

#endif
