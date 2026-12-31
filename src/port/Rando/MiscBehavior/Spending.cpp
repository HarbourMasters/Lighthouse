/*
 *  In rando, jigsaw pictures and Mumbo don't take the jiggies and tokens they
 *  ask for. Each asks for its cost plus the costs of the ones before it.
 *
 *  The jiggy count shown at a picture is what that picture can still take. The
 *  game counts it down as pieces go in. Here it's set whenever it's shown.
 *
 *  Mumbo's price signs are left out. He says the running total instead
 *  (ShuffleBehavior/Mumbo.cpp).
 */

#include <algorithm>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Patches/Patches.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Rando.h"
#include "port/ShipInit.hpp"

#include "functions.h"

extern "C" {
#include "lair/jigsawpicture.h"

extern s32 D_80385F30[0x2C];
}

namespace Rando {
static s32 GetPieces(Actor* picture) {
    const s32 index = picture->actorTypeSpecificField - 1;
    return fileProgressFlag_getN((file_progress_e)PICTURE_INFO[index].progress_flag, PICTURE_INFO[index].size_bits);
}

static s32 GetJiggiesFor(Actor* picture) {
    const s32 index = picture->actorTypeSpecificField - 1;
    s32 jiggies = item_getCount(ITEM_26_JIGGY_TOTAL);
    for (s32 i = 0; i < index; i++) {
        jiggies -= PICTURE_INFO[i].cost;
    }
    return jiggies - GetPieces(picture);
}

static void RegisterSpending_Init() {
    const bool hasDoorCosts = IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_NOTE_DOORS];
    NoteDoorNumbers_SetCosts(hasDoorCosts ? SaveData()->noteDoors : nullptr, hasDoorCosts ? RANDO_NOTE_DOORS : 0);

    COND_VB_SHOULD(VB_SPEND_JIGSAW_JIGGY, EVENT_PRIORITY_NORMAL, IS_RANDO, { *should = false; });

    COND_VB_SHOULD(VB_SPEND_MUMBO_TOKENS, EVENT_PRIORITY_NORMAL, IS_RANDO, { *should = false; });

    COND_VB_SHOULD(VB_HAVE_JIGSAW_JIGGY, EVENT_PRIORITY_NORMAL, IS_RANDO,
                   { *should = GetJiggiesFor(va_arg(args, Actor*)) > 0; });

    COND_VB_SHOULD(VB_LACK_JIGSAW_PICTURE_COST, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        Actor* picture = va_arg(args, Actor*);
        *should = GetJiggiesFor(picture) < PICTURE_INFO[picture->actorTypeSpecificField - 1].cost - GetPieces(picture);
    });

    COND_HOOK(OnJigsawPlaceAll, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnJigsawPlaceAll*)event;
        *ev->count = std::clamp(GetJiggiesFor(ev->picture), 0, *ev->count);
    });

    COND_HOOK(OnJigsawCountShown, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        D_80385F30[ITEM_2B_UNKNOWN] = std::max(GetJiggiesFor(((OnJigsawCountShown*)event)->picture), 0);
    });

    COND_VB_SHOULD(VB_AFFORD_MUMBO_PAD, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        *should =
            item_getCount(ITEM_1C_MUMBO_TOKEN) >= Logic::GetTokenTotal(va_arg(args, Actor*)->actorTypeSpecificField);
    });

    COND_HOOK(OnTransformationCost, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnTransformationCost*)event;
        ev->result = Logic::GetTransformationCost((transformation_e)ev->transformation);
        event->Cancelled = true;
    });

    COND_HOOK(OnActorSpawn, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnActorSpawn*)event;
        if (ev->actorId >= ACTOR_368_5_MUMBO_TOKEN_SIGN && ev->actorId <= ACTOR_36C_25_MUMBO_TOKEN_SIGN) {
            ev->result = nullptr;
            event->Cancelled = true;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterSpending_Init, { "IS_RANDO" });

} // namespace Rando
