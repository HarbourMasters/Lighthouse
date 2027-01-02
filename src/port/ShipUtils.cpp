#include "ShipUtils.h"
#include "Save/SaveManager.h"
#include "Save/Types.h"
#include "Engine.h"
#include "GameStatus.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/FrameHost.h"
#include "port/Romhack/RomhackConfig.h"
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <spdlog/spdlog.h>
#include <libultraship/libultraship.h>
#include <fast/Fast3dWindow.h>
#include "UI/cvar_prefixes.h"
#include "UI/enhancementTypes.h"
#include "fast/Fast3dGui.h"
#include "include/functions.h"
#ifdef _WIN32
#include <windows.h>
#endif

#include <fstream>
#include <filesystem>
namespace fs = std::filesystem;

int32_t gSelectedFileNum = 0;

std::vector<std::string> abilityNameList = { "Beak Barge", "Beak Bomb",   "Beak Buster",  "Camera Control",
                                             "Claw Swipe", "Climb",       "Eggs",         "Feathery Flap",
                                             "Flap Flip",  "Flight",      "Jump Higher",  "Ratatat Rap",
                                             "Roll",       "Shock Jump",  "Wading Boots", "Dive",
                                             "Talon Trot", "Turbo Talon", "Wonderwing",   "Note Door" };

// Helper for C-style variadic log functions
static void bk_log_vfmt(spdlog::level::level_enum level, const char* fmt, va_list args) {
    char buf[512];
    vsnprintf(buf, sizeof(buf), fmt, args);
    spdlog::default_logger_raw()->log(spdlog::source_loc{}, level, buf);
}

void TableCellCenteredSetCursorPosY(float size) {
    float textHeight = ImGui::GetTextLineHeight();
    float offsetY = (size - textHeight + 5.0f) * 0.5f;
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + offsetY);
}

extern std::string Ship_FormatTimeDisplay(uint64_t value) {
    uint32_t sec = value / 10;
    uint32_t hh = sec / 3600;
    uint32_t mm = (sec - hh * 3600) / 60;
    uint32_t ss = sec - hh * 3600 - mm * 60;
    return fmt::format("{}:{:0>2}:{:0>2}", hh, mm, ss);
}

extern "C" {

#include "enums.h" // game_mode_e

// Furnace Fun active flag
s32 getGameMode(void);

extern f32 D_8037BFC0[3];
extern f32 D_8037BFCC;
extern f32 D_8037BFD0;

int gPortResetPending = 0;

bool IsDemoMode(void) {
    return (getGameMode() != GAME_MODE_3_NORMAL);
}

uint64_t GetUnixTimestamp() {
    auto time = std::chrono::system_clock::now();
    auto since_epoch = time.time_since_epoch();
    auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(since_epoch);
    long now = static_cast<long>(millis.count());
    return now;
}

bool Ship_IsCStringEmpty(const char* str) {
    return str == NULL || str[0] == '\0';
}

void Ship_RefuseGameStart(Actor* actor, s32 gameNumber) {
    coMusicPlayer_playMusic(COMUSIC_2C_BUZZER, 22000);
    if (gameNumber == 0) { // CH_GAME_SELECT_SAVEFILE_0_BED
        func_802C75A0(actor, 1);
        func_802C74F4(actor, 0, 1.0f);
        func_802C74F4(actor, 1, 1.0f);
    }
    const bool chair = gameNumber == 1; // CH_GAME_SELECT_SAVEFILE_1_GAMING_CHAIR
    if (EventSystem_Should(VB_GAMESELECT_FILE_EXTRAS, chair, actor)) {
        comusic_8025AB44(COMUSIC_73_GAMEBOY, -1, 2000);
    } else {
        func_8025A58C(-1, 2000);
    }
    levelSpecificFlags_set(gameNumber + 0x35, 0);
    if (Actor* furniture = actorArray_findActorFromActorId((enum actor_e)(ACTOR_198_BANJOS_BED + gameNumber))) {
        subaddie_set_state(furniture, 2);
    }
    subaddie_set_state(actor, 2);
    actor_loopAnimation(actor);
}

// Wrappers to use SPDLOG from C code
void BK_LOG_DEBUG(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    bk_log_vfmt(spdlog::level::debug, fmt, args);
    va_end(args);
}

void BK_LOG_INFO(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    bk_log_vfmt(spdlog::level::info, fmt, args);
    va_end(args);
}

void BK_LOG_WARN(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    bk_log_vfmt(spdlog::level::warn, fmt, args);
    va_end(args);
}

void BK_LOG_ERROR(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    bk_log_vfmt(spdlog::level::err, fmt, args);
    va_end(args);
}

const char* Ship_GetMapName(int map_id) {
    if ((enum map_e)map_id == MAP_91_FILE_SELECT) {
        return "File Select";
    }
    return GameStatus_GetLevelName(map_getLevel((enum map_e)map_id));
}

int Ship_GetBootSequence(void) {
    // Globalized romhacks always boot to file select; their intros aren't compatible with the
    // vanilla cutscene/demo path.
    if (RomhackConfig_IsActive() && RomhackConfig_IsGlobalized() &&
        !(RomhackConfig_BootsLikeVanilla() && gSelectedGameNum >= 0))
        return BOOTSEQUENCE_FILESELECT;
    return CVarGetInteger(CVAR_SETTING("BootSequence"), BOOTSEQUENCE_DEFAULT);
}

int Ship_BootsUnloaded(void) {
    return Lighthouse::GetFrameHost() != nullptr;
}

// player_spawnAtMapExit's arrival point for exit 0x63. func_8028FCE8 otherwise fills it
// from the player's position.
void Ship_SetWarpDestination(const f32 position[3], f32 yaw, s32 exit) {
    D_8037BFC0[0] = position[0];
    D_8037BFC0[1] = position[1];
    D_8037BFC0[2] = position[2];
    D_8037BFCC = yaw;
    D_8037BFD0 = (f32)exit;
}

float Ship_GetRumbleScale(void) {
    auto ctx = Ship::Context::GetRawInstance();
    if (!ctx) {
        return 0.5f;
    }

    auto controller = ctx->GetControlDeck()->GetControllerByPort(0);
    if (!controller) {
        return 0.5f;
    }

    auto rumble = controller->GetRumble();
    for (auto& [id, mapping] : rumble->GetAllRumbleMappings()) {
        float low = mapping->GetLowFrequencyIntensityPercentage() / 100.0f;
        float high = mapping->GetHighFrequencyIntensityPercentage() / 100.0f;
        return (low + high) * 0.5f;
    }
    return 1.0f;
}

} // extern "C"

json Ship_RetrieveSaveFile(int32_t filenum) {
    if (filenum < 0 || filenum > 2) {
        return json::object();
    }
    std::string fileName = "file" + std::to_string(SlotToFileIndex(filenum)) + ".json";
    std::string filePath = SaveManager_GetSavePath(fileName);

    if (!std::filesystem::exists(filePath)) {
        return json::object();
    }

    std::ifstream file(filePath);
    json jsonSave;

    file >> jsonSave;

    return jsonSave;
}

typedef struct {
    std::string name;
    std::string texturePath;
    std::string palettePath;
} PaletteTextureLoad;

std::vector<PaletteTextureLoad> paletteTextureLoad = {
    { "Music Note", "assets/sprite/ASSET_81B_LIVE_MUSIC_NOTE_1_0", "assets/sprite/ASSET_81B_LIVE_MUSIC_NOTE_1_TLUT" },
    { "Jiggy", "assets/sprite/ASSET_80D_LIVE_JIGGY_1_0", "assets/sprite/ASSET_80D_LIVE_JIGGY_1_TLUT" },
    { "Empty Honeycomb", "assets/sprite/ASSET_81D_LIVE_EXTRA_HEALTH_MAX_1_0",
      "assets/sprite/ASSET_81D_LIVE_EXTRA_HEALTH_MAX_1_TLUT" },
    { "Mumbo Token", "assets/sprite/ASSET_41A_MUMBO_TOKEN_1_0", "assets/sprite/ASSET_41A_MUMBO_TOKEN_1_TLUT" },
    { "Blue Jinjo", "assets/sprite/ASSET_804_JINJO_BLUE_0_0", "assets/sprite/ASSET_804_JINJO_BLUE_0_TLUT" },
    { "Green Jinjo", "assets/sprite/ASSET_803_JINJO_GREEN_0_0", "assets/sprite/ASSET_803_JINJO_GREEN_0_TLUT" },
    { "Orange Jinjo", "assets/sprite/ASSET_806_JINJO_ORANGE_0_0", "assets/sprite/ASSET_806_JINJO_ORANGE_0_TLUT" },
    { "Pink Jinjo", "assets/sprite/ASSET_805_JINJO_PINK_0_0", "assets/sprite/ASSET_805_JINJO_PINK_0_TLUT" },
    { "Yellow Jinjo", "assets/sprite/ASSET_802_JINJO_YELLOW_0_0", "assets/sprite/ASSET_802_JINJO_YELLOW_0_TLUT" },
};

extern "C" {
extern u16 D_8036A070[0xD][0x10]; // the jinjo head's palettes, one for each frame
}

constexpr const char* kJinjoHeadPath = "assets/sprite/ASSET_7DF_UNNAMED_9_0";
constexpr int kJinjoHeadFrame = 9;
constexpr int kJinjoHeadSize = 32;
constexpr const char* kJinjoHeadNames[] = { "Blue Jinjo", "Green Jinjo", "Orange Jinjo", "Pink Jinjo", "Yellow Jinjo" };

static u16 JinjoHeadColor(u16 rgba, int jinjo) {
    s32 red = (rgba >> 11) & 0x1F;
    s32 green = (rgba >> 6) & 0x1F;
    s32 blue = (rgba >> 1) & 0x1F;
    const s32 pinkGreen = green;
    if (red < 0x10 || green < 0x10 || blue < 0x10) {
        switch (jinjo) {
            case 0:
                red = (s32)(red * 0.25);
                green = (s32)(pinkGreen * 1.5);
                break;
            case 1:
                red = (s32)(red * 0.2);
                green = blue;
                blue = (s32)(blue * 0.2);
                break;
            case 2:
                green = (s32)(blue * 0.6);
                blue = (s32)(pinkGreen * 0.4);
                break;
            case 4:
                green = blue;
                blue = (s32)(pinkGreen * 0.4);
                break;
        }
    }
    return (u16)((red << 11) | (green << 6) | (blue << 1) | (rgba & 1));
}

static void LoadJinjoHeadTextures(const std::shared_ptr<Fast::Fast3dGui>& gui) {
    const auto head = std::static_pointer_cast<Fast::Texture>(
        Ship::Context::GetRawInstance()->GetResourceManager()->LoadResource(kJinjoHeadPath, true));
    if (head->Type != Fast::TextureType::Palette4bpp || head->Width != kJinjoHeadSize ||
        head->Height > kJinjoHeadSize) {
        return;
    }
    const int top = (kJinjoHeadSize - head->Height) / 2;
    for (int jinjo = 0; jinjo < 5; jinjo++) {
        Fast::Texture texture;
        texture.Type = Fast::TextureType::RGBA32bpp;
        texture.Width = kJinjoHeadSize;
        texture.Height = kJinjoHeadSize;
        texture.ImageDataSize = kJinjoHeadSize * kJinjoHeadSize * 4;
        texture.ImageData = new uint8_t[texture.ImageDataSize]();
        for (int i = 0; i < head->Width * head->Height; i++) {
            const uint8_t pair = head->ImageData[i / 2];
            const u16 color = JinjoHeadColor(D_8036A070[kJinjoHeadFrame][i % 2 == 0 ? pair >> 4 : pair & 0xF], jinjo);
            uint8_t* pixel = &texture.ImageData[(top * kJinjoHeadSize + i) * 4];
            pixel[0] = ((color >> 11) & 0x1F) * 0xFF / 0x1F;
            pixel[1] = ((color >> 6) & 0x1F) * 0xFF / 0x1F;
            pixel[2] = ((color >> 1) & 0x1F) * 0xFF / 0x1F;
            pixel[3] = (color & 1) * 0xFF;
        }
        gui->LoadGuiTexture(kJinjoHeadNames[jinjo], texture, "", ImVec4(1, 1, 1, 1));
    }
}

void LoadGuiTextures() {
    auto gui = std::dynamic_pointer_cast<Fast::Fast3dGui>(Ship::Context::GetRawInstance()->GetWindow()->GetGui());
    if (RomhackConfig_IsActive()) {
        LoadJinjoHeadTextures(gui);
    }
    for (const auto entry : paletteTextureLoad) {
        if (!gui->HasTextureByName(entry.name)) {
            gui->LoadGuiTexture(entry.name, entry.texturePath, entry.palettePath, ImVec4(1, 1, 1, 1));
        }
    }
}
