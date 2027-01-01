#pragma once

#include "libultraship/libultra/types.h"
#include "port/UI/cvar_prefixes.h"
#include "enums.h"

void LoadGuiTextures();

#ifdef __cplusplus
#include <nlohmann/json.hpp>
#define WIDGET_COLOR UIWidgets::Colors(CVarGetInteger(CVAR_SETTING("Menu.Theme"), UIWidgets::kDefaultTheme))
extern int32_t gSelectedFileNum;

using nlohmann::json;
json Ship_RetrieveSaveFile(int32_t filenum);
extern std::vector<std::string> abilityNameList;

void TableCellCenteredSetCursorPosY(float size);
std::string Ship_FormatTimeDisplay(uint64_t value);

template <typename T, typename Container> bool ContainerContains(const T& element, const Container& container) {
    return std::find(container.begin(), container.end(), element) != container.end();
}

extern "C" {
#endif

uint64_t GetUnixTimestamp();
bool Ship_IsCStringEmpty(const char* str);

struct actor_s;
void Ship_RefuseGameStart(struct actor_s* actor, s32 gameNumber);

// SPDLOG level wrappers callable from C
void BK_LOG_DEBUG(const char* fmt, ...);
void BK_LOG_INFO(const char* fmt, ...);
void BK_LOG_WARN(const char* fmt, ...);
void BK_LOG_ERROR(const char* fmt, ...);

// Flag: when true, audio spin-waits should force-stop immediately.
extern int gPortResetPending;

// Get the name of a map by its ID
const char* Ship_GetMapName(int map_id);

// Get the boot sequence setting (0=Default, 1=Authentic, 2=FileSelect)
int Ship_GetBootSequence(void);
int Ship_BootsUnloaded(void);
void Ship_SetWarpDestination(const f32 position[3], f32 yaw, s32 exit);

// Currently selected game number (0-2), set at file pick. -1 if none.
extern s32 gSelectedGameNum;

// True in the non-interactive demo modes and the pause menu
bool IsDemoMode(void);

#ifdef __cplusplus
}
#endif
