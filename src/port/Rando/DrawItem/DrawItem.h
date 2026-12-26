#ifndef RANDO_DRAW_ITEM_H
#define RANDO_DRAW_ITEM_H

#include "port/Rando/Types.h"

#include "functions.h"

namespace Rando {
bool CanDrawItem(RandoItemId randoItemId);
void PlayItemVoice(RandoItemId randoItemId);
bool LooksTheSame(RandoItemId a, RandoItemId b);
void DrawItem(RandoItemId randoItemId, Actor* actor, Gfx** gfx, Mtx** mtx);
void DrawItem(RandoItemId randoItemId, const Prop* spriteProp, Gfx** gfx, Mtx** mtx);
void DrawItem(RandoItemId randoItemId, const f32 position[3], Gfx** gfx, Mtx** mtx);
} // namespace Rando

#endif // RANDO_DRAW_ITEM_H
