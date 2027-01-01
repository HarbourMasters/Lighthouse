#ifndef RANDO_ITEM_QUEUE_H
#define RANDO_ITEM_QUEUE_H

#include <cstdint>
#include <vector>

#include "port/Rando/Types.h"

namespace Rando {
namespace ItemQueue {
void RequeueMissedItems();
int32_t GetReceivedCount(RandoItemType randoItemType, int32_t levelId);
int32_t GetReceivedCount(RandoItemId randoItemId);
bool IsEligible(const RandoSaveData& rando, RandoCheckId randoCheckId);
bool IsEligible(RandoCheckId randoCheckId);
void AddCheck(RandoCheckId randoCheckId);
bool AddItem(RandoItemId randoItemId, int32_t index);
int32_t GetNextItemIndex();
void SetCollected(RandoCheckId randoCheckId, bool collected);
void AddTrap(RandoItemId randoItemId);
void AdoptCheck(RandoCheckId randoCheckId, bool isFromStart = false);
bool IsGiving();
bool IsGivingQuietly();
bool IsGoalReached();
std::vector<uint8_t> GetTeamChecks();
void SetTeamChecks(const std::vector<uint8_t>& collected);
RandoCheckId GetCheckByCollectible(int32_t kind, int32_t id);
} // namespace ItemQueue
} // namespace Rando

#endif // RANDO_ITEM_QUEUE_H
