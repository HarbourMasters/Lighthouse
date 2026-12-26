#ifndef RANDO_ITEM_QUEUE_H
#define RANDO_ITEM_QUEUE_H

#include <cstdint>

#include "port/Rando/Types.h"

namespace Rando {
namespace ItemQueue {
void RequeueMissedItems();
int32_t GetReceivedCount(RandoItemType randoItemType, int32_t levelId);
int32_t GetReceivedCount(RandoItemId randoItemId);
bool IsEligible(const RandoSaveData& rando, RandoCheckId randoCheckId);
bool IsEligible(RandoCheckId randoCheckId);
void AddCheck(RandoCheckId randoCheckId);
void SetCollected(RandoCheckId randoCheckId, bool collected);
void AddTrap(RandoItemId randoItemId);
} // namespace ItemQueue
} // namespace Rando

#endif // RANDO_ITEM_QUEUE_H
