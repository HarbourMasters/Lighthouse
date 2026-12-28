#include "Spots.h"

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/DrawItem/DrawItem.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

extern "C" {
Cube* cubeList_GetCubeAtPosition_s32(s32 position[3]);
void func_802EDF40(f32 position[3], s32 particle, s32 count, f32 scale, f32 speed, f32 life, f32 rgba[4],
                   f32 velocity[3]);
extern ActorArray* suBaddieActorArray;
extern u8 D_8036366C[];
}

namespace Rando {
constexpr int32_t kDisguiseStride = 7919;
constexpr s32 kEggBurstPasses = 4;

static RandoCheckId GetEggCheck() {
    switch (gsworld_getMap()) {
        case MAP_1D_MMM_CELLAR:
            return RC_MMM_SNS_CYAN_EGG;
        case MAP_61_CCW_WINTER_NABNUTS_HOUSE:
            return RC_CCW_SNS_YELLOW_EGG;
        case MAP_2C_MMM_BATHROOM:
            return RC_MMM_SNS_GREEN_EGG;
        case MAP_3F_RBB_CAPTAINS_CABIN:
            return RC_RBB_SNS_RED_EGG;
        case MAP_92_GV_SNS_CHAMBER:
            return RC_GV_SNS_BLUE_EGG;
        case MAP_8F_TTC_SHARKFOOD_ISLAND:
            return RC_TTC_SNS_PINK_EGG;
        default:
            return RC_UNKNOWN;
    }
}

RandoCheckId GetJinjoCheck(int32_t levelId, int32_t color) {
    return StaticData::GetCheckByFlag(RCTYPE_JINJO, levelId << 4 | (color + 1));
}

RandoCheckId GetCheckOf(Actor* actor) {
    switch (actor->marker->id) {
        case MARKER_52_JIGGY:
            return StaticData::GetCheckByFlag(RCTYPE_JIGGY, chjiggy_getJiggyId(actor));
        case MARKER_53_EMPTY_HONEYCOMB:
            return StaticData::GetCheckByFlag(RCTYPE_EMPTY_HONEYCOMB, func_802CA1C4(actor));
        case MARKER_39_MUMBO_TOKEN:
            return StaticData::GetCheckByFlag(RCTYPE_MUMBO_TOKEN, func_802E0CB0(actor));
        case MARKER_169_SNS_EGG:
            return GetEggCheck();
        case MARKER_168_ICE_KEY:
            return RC_FP_SNS_ICE_KEY;
        case MARKER_5A_JINJO_BLUE:
        case MARKER_5B_JINJO_GREEN:
        case MARKER_5C_JINJO_ORANGE:
        case MARKER_5D_JINJO_PINK:
        case MARKER_5E_JINJO_YELLOW:
            return IsFlyingOff(actor) ? RC_UNKNOWN
                                      : GetJinjoCheck(level_get(), actor->marker->id - MARKER_5A_JINJO_BLUE);
        case MARKER_5F_MUSIC_NOTE:
        case MARKER_60_BLUE_EGG_COLLECTIBLE:
        case MARKER_61_EXTRA_LIFE:
        case MARKER_55_HONEYCOMB:
            return GetPickupCheck(actor);
        default:
            return RC_UNKNOWN;
    }
}

RandoItemId GetShownItem(RandoCheckId randoCheckId) {
    const RandoItemId held = GetHeldItem(randoCheckId);
    if (StaticData::Items[held].randoItemType != RITYPE_TRAP) {
        return held;
    }
    for (int32_t i = 0; i < RC_MAX; i++) {
        const RandoCheckId other = (RandoCheckId)((randoCheckId * kDisguiseStride + i) % RC_MAX);
        const RandoItemId item = RANDO_SAVE_CHECKS[other].randoItemId;
        if (IsShuffled(other) && StaticData::Items[item].randoItemType != RITYPE_TRAP && CanDrawItem(item)) {
            return item;
        }
    }
    return held;
}

void RemoveSpot(RandoCheckId randoCheckId) {
    if (suBaddieActorArray != nullptr) {
        for (Actor* actor = suBaddieActorArray->data; actor < suBaddieActorArray->data + suBaddieActorArray->cnt;
             actor++) {
            if (actor->marker != nullptr && GetCheckOf(actor) == randoCheckId) {
                marker_despawn(actor->marker);
            }
        }
    }
    const StaticData::RandoStaticSpot* spot = StaticData::GetSpot(randoCheckId);
    if (spot == nullptr || spot->mapId != gsworld_getMap()) {
        return;
    }
    s32 position[3] = { spot->position[0], spot->position[1], spot->position[2] };
    Cube* cube = cubeList_GetCubeAtPosition_s32(position);
    if (cube == nullptr) {
        return;
    }
    for (Prop* prop = cube->prop2Ptr; prop < cube->prop2Ptr + cube->prop2Cnt; prop++) {
        if (!prop->isActorProp && !prop->isModelProp &&
            IsPickupSprite(prop->spriteProp.spriteId + SPRITE_ASSET_OFFSET) &&
            prop->spriteProp.position_x == spot->position[0] && prop->spriteProp.position_y == spot->position[1] &&
            prop->spriteProp.position_z == spot->position[2]) {
            prop->spriteProp.isNotFeatherEggOrNote = false;
        }
    }
}

RandoCheckId GetCheckOf(const Prop* prop) {
    if (prop == nullptr) {
        return RC_UNKNOWN;
    }
    if (prop->isActorProp) {
        return GetCheckOf(marker_getActor(prop->actorProp.marker));
    }
    if (prop->isModelProp) {
        return RC_UNKNOWN;
    }
    return StaticData::GetCheckBySpot(gsworld_getMap(), prop->spriteProp.position_x, prop->spriteProp.position_y,
                                      prop->spriteProp.position_z);
}

bool ShowsAnotherItem(RandoCheckId randoCheckId) {
    if (!IsPlaced(randoCheckId)) {
        return false;
    }
    const StaticData::RandoStaticCheck& check = StaticData::Checks[randoCheckId];
    const RandoItemId own = check.randoCheckType == RCTYPE_MUMBO_PAYMENT ? RI_EXTRA_LIFE : check.randoItemId;
    const RandoItemId shown = GetShownItem(randoCheckId);
    return !LooksTheSame(shown, own) && CanDrawItem(shown);
}

static void BreakEgg(s32 color, const f32 position[3]) {
    const u8* rgb = &D_8036366C[3 * (color - 1)];
    FUNC_8030E624(SFX_114_BRICKWALL_BREAKING, 0.8f, 15000);
    for (s32 pass = 0; pass < kEggBurstPasses; pass++) {
        f32 at[3] = { position[0], position[1] + 10.0f + 50.0f * pass, position[2] };
        f32 velocity[3] = { 350.0f - 50.0f * pass, 0.0f, 600.0f + 260.0f * pass };
        const f32 speed = 0.9f - 0.15f * pass;
        const s32 alpha = 0xAA - 0x1E * pass;
        s32 shell[4] = { rgb[0], rgb[1], rgb[2], alpha };
        s32 flash[4] = { 0xFF, 0xFF, 0xFF, alpha };
        func_802EDF40(at, 0x3ED, 0x23, 0.2f, speed, 3.0f, (f32*)shell, velocity);
        func_802EDF40(at, 0x3ED, 0xE, 0.2f, speed, 3.0f, (f32*)flash, velocity);
    }
}

bool PlayShownItemCollected(RandoCheckId randoCheckId, const f32 position[3]) {
    if (!ShowsAnotherItem(randoCheckId)) {
        return false;
    }
    const StaticData::RandoStaticItem& shown = StaticData::Items[GetShownItem(randoCheckId)];
    s16 at[3] = { (s16)position[0], (s16)position[1], (s16)position[2] };
    switch (shown.randoItemType) {
        case RITYPE_JINJO:
            FlyJinjoOff(shown.randoItemId, position);
            break;
        case RITYPE_MUSIC_NOTE:
            fxSparkle_musicNote(at);
            break;
        case RITYPE_BLUE_EGG:
            fxSparkle_blueEgg(at);
            break;
        case RITYPE_EMPTY_HONEYCOMB:
            fxSparkle_emptyHoneycomb(at);
            break;
        case RITYPE_HONEYCOMB:
            fxSparkle_honeycomb(at);
            break;
        case RITYPE_EXTRA_LIFE:
            fxSparkle_extraLife(at);
            break;
        case RITYPE_MUMBO_TOKEN:
            fxSparkle_mumboToken(at);
            break;
        case RITYPE_SNS_EGG:
            BreakEgg(shown.param, position);
            break;
        default:
            break;
    }
    return true;
}

static bool AppearsAsJiggy(RandoCheckId randoCheckId) {
    if (!IsPlaced(randoCheckId)) {
        return false;
    }
    const RandoItemId shown =
        ShowsAnotherItem(randoCheckId) ? GetShownItem(randoCheckId) : StaticData::Checks[randoCheckId].randoItemId;
    return StaticData::Items[shown].randoItemType == RITYPE_JIGGY;
}

static bool GetsDing(s32 jiggyId) {
    const RandoCheckId check = StaticData::GetCheckByFlag(RCTYPE_JIGGY, jiggyId);
    return IsPlaced(check) && !AppearsAsJiggy(check);
}

static void PlayJiggyJingle() {
    coMusicPlayer_playMusic(COMUSIC_3D_JIGGY_SPAWN, 28000);
}

static bool IsDrawnAsAnotherItem(RandoCheckId randoCheckId) {
    if (!ShowsAnotherItem(randoCheckId)) {
        return false;
    }
    return StaticData::Checks[randoCheckId].randoCheckType == RCTYPE_MUMBO_PAYMENT ||
           !ItemQueue::IsEligible(randoCheckId);
}

static void RegisterSpots_Init() {
    COND_VB_SHOULD(VB_DRAW_ACTOR_MODEL, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        Actor* actor = marker_getActor(va_arg(args, ActorMarker*));
        Gfx** gfx = va_arg(args, Gfx**);
        Mtx** mtx = va_arg(args, Mtx**);
        const RandoCheckId check = GetCheckOf(actor);
        if (IsDrawnAsAnotherItem(check)) {
            DrawItem(GetShownItem(check), actor, gfx, mtx);
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_JIGGY_SHINE, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (*should && IsDrawnAsAnotherItem(GetCheckOf(va_arg(args, Actor*)))) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_COLLECTIBLE_SHINE, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (*should && IsDrawnAsAnotherItem(GetCheckOf(va_arg(args, Actor*)))) {
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_PLAY_JIGGY_SPAWN_JINGLE, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        if (GetsDing(va_arg(args, s32))) {
            coMusicPlayer_playMusic(COMUSIC_2B_DING_B, 28000);
            *should = false;
        }
    });

    COND_HOOK(OnJiggySpawnJingle, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnJiggySpawnJingle*)event;
        if (GetsDing(ev->jiggyId)) {
            *ev->jingle = COMUSIC_2B_DING_B;
        }
    });

    COND_VB_SHOULD(VB_SWITCH_HONEYCOMB_DING, EVENT_PRIORITY_HIGH, IS_RANDO, {
        if (*should && AppearsAsJiggy(StaticData::GetCheckByFlag(RCTYPE_EMPTY_HONEYCOMB, va_arg(args, s32)))) {
            PlayJiggyJingle();
            *should = false;
        }
    });

    COND_HOOK(OnHoneycombDropSpawn, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        if (AppearsAsJiggy(
                StaticData::GetCheckByFlag(RCTYPE_EMPTY_HONEYCOMB, ((OnHoneycombDropSpawn*)event)->honeycombId))) {
            PlayJiggyJingle();
        }
    });

    COND_VB_SHOULD(VB_SHOW_COLLECT_SPARKLE, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const RandoCheckId check = GetCheckOf(va_arg(args, Prop*));
        const s16* at = va_arg(args, s16*);
        const f32 position[3] = { (f32)at[0], (f32)at[1], (f32)at[2] };
        if (IsPlaced(check) && !RANDO_SAVE_CHECKS[check].received && PlayShownItemCollected(check, position)) {
            *should = false;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterSpots_Init, { "IS_RANDO" });

} // namespace Rando
