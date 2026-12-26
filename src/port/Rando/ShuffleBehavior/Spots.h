#ifndef RANDO_SPOTS_H
#define RANDO_SPOTS_H

#include "port/Rando/Types.h"

#include "functions.h"

namespace Rando {
RandoCheckId GetJinjoCheck(int32_t levelId, int32_t color);
RandoCheckId GetCheckOf(Actor* actor);
s32 GetOwnedJinjos(int32_t levelId);
} // namespace Rando

#endif // RANDO_SPOTS_H
