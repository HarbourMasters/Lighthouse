#include "Spots.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Enhancements/Retention/Retention.h"
#include "port/Rando/DrawItem/DrawItem.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

extern "C" {
extern BundleInfo gBundle_array[];
extern f32 gBundle_yaw;
extern f32 D_8036E58C[3];
extern f32 itemPrintValues[0x2C];
extern ActorArray* suBaddieActorArray;
}

namespace Rando {
constexpr uint32_t kTagMagic = 0x52435054;
constexpr s32 kHighScoreText = 0xF76;
struct Tag {
    uint32_t magic;
    RandoCheckId randoCheckId;
};

static Tag* GetTag(Actor* actor) {
    return reinterpret_cast<Tag*>(actor->unk7C + sizeof(actor->unk7C) - sizeof(Tag));
}

RandoCheckId GetPickupCheck(Actor* actor) {
    const Tag* tag = GetTag(actor);
    if (tag->magic == kTagMagic) {
        return tag->randoCheckId;
    }
    const f32* position = actor->position;
    const RandoCheckId check =
        StaticData::GetCheckBySpot(gsworld_getMap(), (s32)position[0], (s32)position[1], (s32)position[2]);
    if (check != RC_UNKNOWN || actor->unk104 == nullptr) {
        return check;
    }
    return StaticData::GetCheckBySpot(gsworld_getMap(), (s32)(position[0] + D_8036E58C[0]),
                                      (s32)(position[1] + D_8036E58C[1]), (s32)(position[2] + D_8036E58C[2]));
}

Actor* SpawnFallingSpot(RandoCheckId randoCheckId, f32 position[3]) {
    Actor* actor = actor_spawnWithYaw_f32(ACTOR_49_EXTRA_LIFE, position, 0);
    if (actor == nullptr) {
        return nullptr;
    }
    BundleInfo fall = gBundle_array[BUNDLE_6_MM_HUT_EXTRA_LIFE];
    fall.velocity_x = fall.velocity_y = fall.velocity_z = 0.0f;
    fall.randomVelocity_x = fall.randomVelocity_y = fall.randomVelocity_z = 0.0f;
    ApplyBundleActorPhysics(actor, BUNDLE_6_MM_HUT_EXTRA_LIFE, &fall, 0.0f);
    *GetTag(actor) = { kTagMagic, randoCheckId };
    return actor;
}

static bool IsWaiting(RandoCheckId randoCheckId) {
    return IsPlaced(randoCheckId) && !RANDO_SAVE_CHECKS[randoCheckId].eligible;
}

static bool ComesBack(RandoCheckId randoCheckId) {
    const RandoCheckType type = StaticData::Checks[randoCheckId].randoCheckType;
    if (type == RCTYPE_BLUE_EGG || type == RCTYPE_EXTRA_LIFE) {
        return !CVarGetInteger(CVAR_CONSUMABLE_RETENTION, 0);
    }
    return type == RCTYPE_HONEYCOMB;
}

static RandoCheckId sTaken = RC_UNKNOWN;
static s32 sTakenFrame;

static bool Collect(const Prop* prop) {
    const RandoCheckId check = GetCheckOf(prop);
    if (!IsWaiting(check)) {
        // The game asks twice for an extra life (ba/marker.c).
        const bool taken = check == sTaken && sTakenFrame == globalTimer_getTime();
        return IsPlaced(check) && (taken || !ComesBack(check));
    }
    if (StaticData::Checks[check].randoCheckType != RCTYPE_MUMBO_PAYMENT) {
        RANDO_SAVE_CHECKS[check].eligible = true;
    }
    ItemQueue::AddCheck(check);
    sTaken = check;
    sTakenFrame = globalTimer_getTime();
    return true;
}

static bool IsTagged(RandoCheckId randoCheckId) {
    if (suBaddieActorArray == nullptr) {
        return false;
    }
    for (Actor* actor = suBaddieActorArray->data; actor < suBaddieActorArray->data + suBaddieActorArray->cnt; actor++) {
        if (actor->marker != nullptr && GetTag(actor)->magic == kTagMagic &&
            GetTag(actor)->randoCheckId == randoCheckId) {
            return true;
        }
    }
    return false;
}

static s32 sVileFrame;
static s32 sVileLives;

static s32 GetDropIndex(s32 bundleId, s32 index) {
    if (gsworld_getMap() != MAP_10_BGS_MR_VILE || bundleId != BUNDLE_6_MM_HUT_EXTRA_LIFE) {
        return index;
    }
    if (sVileFrame != globalTimer_getTime()) {
        sVileFrame = globalTimer_getTime();
        sVileLives = 0;
    }
    return sVileLives++;
}

bool IsPickupSprite(s32 sprite) {
    return sprite == ASSET_6D6_SPRITE_MUSIC_NOTE || sprite == ASSET_6D7_SPRITE_BLUE_EGGS;
}

static void RegisterPickup_Init() {
    COND_VB_SHOULD(VB_GIVE_MUSIC_NOTE, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (Collect(va_arg(args, Prop*))) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_GIVE_BLUE_EGG, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (Collect(va_arg(args, Prop*))) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_GIVE_HONEYCOMB, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (Collect(va_arg(args, Prop*))) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_GIVE_EXTRA_LIFE, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (Collect(va_arg(args, Prop*))) {
            *should = false;
        }
    });

    COND_HOOK(OnCubePropsRead, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        Cube* cube = ((OnCubePropsRead*)event)->cube;
        for (Prop* prop = cube->prop2Ptr; prop < cube->prop2Ptr + cube->prop2Cnt; prop++) {
            if (prop->isActorProp || prop->isModelProp ||
                !IsPickupSprite(prop->spriteProp.spriteId + SPRITE_ASSET_OFFSET)) {
                continue;
            }
            const RandoCheckId check = GetCheckOf(prop);
            if (IsPlaced(check) && !IsWaiting(check) && !ComesBack(check)) {
                prop->spriteProp.isNotFeatherEggOrNote = false;
            }
        }
    });

    COND_HOOK(OnActorSpawn, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnActorSpawn*)event;
        if (ev->actorId != ACTOR_49_EXTRA_LIFE) {
            return;
        }
        const RandoCheckId check = StaticData::GetCheckBySpot(gsworld_getMap(), ev->posX, ev->posY, ev->posZ);
        if (IsPlaced(check) && !IsWaiting(check) && !ComesBack(check)) {
            ev->result = nullptr;
            event->Cancelled = true;
        }
    });

    COND_VB_SHOULD(VB_SPAWN_BUNDLE_ACTOR, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const s32 bundleId = va_arg(args, s32);
        BundleInfo* bundle = va_arg(args, BundleInfo*);
        const s32 index = va_arg(args, s32);
        f32* position = va_arg(args, f32*);
        Actor** spawned = va_arg(args, Actor**);
        const RandoCheckId check = StaticData::GetCheckByDrop(gsworld_getMap(), bundleId, GetDropIndex(bundleId, index),
                                                              (s32)position[0], (s32)position[2]);
        if (!IsPlaced(check)) {
            if (ConsumableRetention_SpawnDrop(bundleId, bundle, index, position, spawned)) {
                *should = false;
            }
            return;
        }
        if (!IsWaiting(check) && ComesBack(check)) {
            return;
        }
        *should = false;
        if (!IsWaiting(check) || IsTagged(check)) {
            return;
        }
        Actor* actor = actor_spawnWithYaw_f32((enum actor_e)bundle->actor_id, position, 0);
        if (actor == nullptr) {
            return;
        }
        ApplyBundleActorPhysics(actor, bundleId, bundle, gBundle_yaw);
        *GetTag(actor) = { kTagMagic, check };
        *spawned = actor;
    });

    COND_VB_SHOULD(VB_DRAW_PROP_SPRITE, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        Prop* prop = va_arg(args, Prop*);
        Gfx** gfx = va_arg(args, Gfx**);
        Mtx** mtx = va_arg(args, Mtx**);
        if (!IsPickupSprite(prop->spriteProp.spriteId + SPRITE_ASSET_OFFSET)) {
            return;
        }
        const RandoCheckId check = GetCheckOf(prop);
        if (IsWaiting(check)) {
            const RandoItemId item = GetShownItem(check);
            if (!LooksTheSame(item, StaticData::Checks[check].randoItemId) && CanDrawItem(item)) {
                DrawItem(item, prop, gfx, mtx);
                *should = false;
            }
        }
    });

    COND_HOOK(OnLevelReset, EVENT_PRIORITY_NORMAL, IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_MUSIC_NOTES],
              [](IEvent* event) {
                  const s32 owned = itemscore_noteScores_get((enum level_e)((OnLevelReset*)event)->levelId);
                  item_adjustByDiffWithoutHud(ITEM_C_NOTE, owned);
                  itemPrintValues[ITEM_C_NOTE] = (f32)owned;
              });

    COND_HOOK(OnItemPrintValue, EVENT_PRIORITY_NORMAL, IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_MUSIC_NOTES],
              [](IEvent* event) {
                  auto* ev = (OnItemPrintValue*)event;
                  if (ev->item == ITEM_C_NOTE) {
                      *ev->value += itemscore_noteScores_getTotal() - item_getCount(ITEM_C_NOTE);
                  }
              });

    COND_VB_SHOULD(VB_REFUSE_DIALOG, EVENT_PRIORITY_NORMAL, IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_MUSIC_NOTES], {
        const s32 textId = va_arg(args, s32);
        if (textId == 0xD9C || textId == kHighScoreText) {
            *should = true;
        }
    });

    COND_VB_SHOULD(VB_LEVEL_LOAD_NOTES_TEXT, EVENT_PRIORITY_NORMAL,
                   IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_MUSIC_NOTES], { *should = false; });
}

static RegisterShipInitFunc initFunc(RegisterPickup_Init, { "IS_RANDO" });

} // namespace Rando
