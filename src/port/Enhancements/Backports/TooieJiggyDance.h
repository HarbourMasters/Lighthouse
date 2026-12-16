#pragma once

#include <libultraship/libultra/types.h>

constexpr s32 kJiggyDanceSparkle = 0x70F;

void TooieJiggyDance_SetMapSuppression(const s32* maps, s32 count);
void TooieJiggyDance_ForceEnable(s32 trailSprite = kJiggyDanceSparkle, s32 burstSprite = kJiggyDanceSparkle);
