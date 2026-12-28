#ifndef RANDO_H
#define RANDO_H

#include <cstdint>
#include <string>
#include <string_view>

#include "port/Rando/Types.h"

#define IS_RANDO (Rando::SaveData() != nullptr)
#define RANDO_SAVE_CHECKS Rando::SaveData()->randoSaveChecks
#define RANDO_SAVE_OPTIONS Rando::SaveData()->randoSaveOptions
#define RANDO_SEED (IS_RANDO ? Rando::GetPlacementHash() : 0)

namespace Rando {
RandoSaveData* SaveData();
std::string NormalizeSeed(std::string_view text);

inline RandoItemId GetHeldItem(RandoCheckId randoCheckId) {
    return SaveData()->randoSaveChecks[randoCheckId].randoItemId;
}

inline bool IsPlaced(RandoCheckId randoCheckId) {
    return GetHeldItem(randoCheckId) != RI_UNKNOWN;
}

bool IsShuffled(RandoCheckId randoCheckId);
void SetLabel(RandoSaveData* rando, RandoCheckId randoCheckId, std::string_view itemName, std::string_view playerName);
const RandoSaveLabel* GetLabel(RandoCheckId randoCheckId);
std::string GetLabelText(RandoCheckId randoCheckId, RandoItemId randoItemId);
uint32_t GetPlacementHash(const RandoSaveData& rando);
uint32_t GetPlacementHash();
void SetRoomGame(const RandoSaveData* game);
uint32_t GetRoomGameHash();

// FNV-1a. std::hash differs between standard libraries.
inline uint32_t Hash(std::string_view text) {
    uint32_t hash = 2166136261u;
    for (const char c : text) {
        hash = (hash ^ (uint8_t)c) * 16777619u;
    }
    return hash;
}
} // namespace Rando

#endif // RANDO_H
