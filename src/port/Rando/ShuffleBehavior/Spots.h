#ifndef RANDO_SPOTS_H
#define RANDO_SPOTS_H

#include "port/Rando/Types.h"

#include "functions.h"

namespace Rando {
RandoCheckId GetJinjoCheck(int32_t levelId, int32_t color);
RandoCheckId GetCheckOf(Actor* actor);
RandoCheckId GetCheckOf(const Prop* prop);
RandoItemId GetShownItem(RandoCheckId randoCheckId);
void RemoveSpot(RandoCheckId randoCheckId);
bool IsPickupSprite(s32 sprite);
bool ShowsAnotherItem(RandoCheckId randoCheckId);
bool PlayShownItemCollected(RandoCheckId randoCheckId, const f32 position[3]);
void FlyJinjoOff(RandoItemId jinjo, const f32 position[3]);
bool IsFlyingOff(Actor* actor);
s32 GetOwnedJinjos(int32_t levelId);
RandoCheckId GetPickupCheck(Actor* actor);
Actor* SpawnFallingSpot(RandoCheckId randoCheckId, f32 position[3]);
void ShowCheatReminder(RandoItemId cheat);
} // namespace Rando

#endif // RANDO_SPOTS_H
