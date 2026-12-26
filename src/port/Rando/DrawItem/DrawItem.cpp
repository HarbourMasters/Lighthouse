#include "DrawItem.h"

#include <cmath>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

extern "C" {
#include "core2/code_C31A0.h"
#include "core2/modelRender.h"

void actor_postdrawMethod(ActorMarker* marker);
void func_803257A4(ActorMarker* marker);

extern f32 D_8036E580[3];
extern f32 D_8036E58C[3];
}

namespace Rando {
struct Look {
    enum asset_e asset;
    bool isSprite;
    f32 scale;
    f32 spin;
};

constexpr f32 kJiggySpin = 230.0f;
constexpr f32 kHoneycombSpin = 200.0f;
constexpr f32 kNoteScale = 0.42857143f;
constexpr f32 kExtraLifeScale = 0.8f;

static constexpr enum asset_e kJinjoModels[] = {
    ASSET_3C0_MODEL_JINJO_BLUE, ASSET_3C2_MODEL_JINJO_GREEN,  ASSET_3BC_MODEL_JINJO_ORANGE,
    ASSET_3C1_MODEL_JINJO_PINK, ASSET_3BB_MODEL_JINJO_YELLOW,
};

static Look GetLook(RandoItemId randoItemId) {
    const StaticData::RandoStaticItem& item = StaticData::Items[randoItemId];
    switch (item.randoItemType) {
        case RITYPE_JIGGY:
            return { ASSET_35F_MODEL_JIGGY, false, 1.0f, kJiggySpin };
        case RITYPE_EMPTY_HONEYCOMB:
            return { ASSET_361_MODEL_EMPTY_HONEYCOMB, false, 1.0f, kHoneycombSpin };
        case RITYPE_HONEYCOMB:
            return { ASSET_363_MODEL_HONEYCOMB, false, 1.0f, kHoneycombSpin };
        case RITYPE_JINJO:
            return { kJinjoModels[item.param], false, 1.0f, 0.0f };
        case RITYPE_ICE_KEY:
            return { ASSET_50C_MODEL_ICE_KEY, false, 1.0f, 0.0f };
        case RITYPE_SNS_EGG:
            return { ASSET_50D_MODEL_SNS_EGG, false, 1.0f, 0.0f };
        case RITYPE_MUMBO_TOKEN:
            return { ASSET_41A_SPRITE_MUMBO_TOKEN, true, 1.0f, 0.0f };
        case RITYPE_MUSIC_NOTE:
            return { ASSET_6D6_SPRITE_MUSIC_NOTE, true, kNoteScale, 0.0f };
        case RITYPE_BLUE_EGG:
            return { ASSET_36D_SPRITE_BLUE_EGG, true, 1.0f, 0.0f };
        case RITYPE_EXTRA_LIFE:
            return { ASSET_36E_MODEL_EXTRA_LIFE, true, kExtraLifeScale, 0.0f };
        default:
            return {};
    }
}

struct Loaded {
    BKModelBin* model;
    BKSprite* sprite;
    BKSpriteDisplayData* display;
};

static Loaded sLoaded[RITYPE_MAX][std::size(kJinjoModels)];

static Loaded& Load(RandoItemId randoItemId, const Look& look) {
    const StaticData::RandoStaticItem& item = StaticData::Items[randoItemId];
    Loaded& loaded = sLoaded[item.randoItemType][item.randoItemType == RITYPE_JINJO ? item.param : 0];
    if (look.isSprite) {
        if (loaded.sprite == nullptr) {
            loaded.sprite = codeB3A80_getSprite(look.asset, &loaded.display);
        }
    } else if (loaded.model == nullptr) {
        loaded.model = (BKModelBin*)assetcache_get(look.asset);
    }
    return loaded;
}

bool CanDrawItem(RandoItemId randoItemId) {
    return GetLook(randoItemId).asset != 0;
}

static s32 GetSpriteFrame(const BKSprite* sprite, const Prop* prop, bool* isMirrored) {
    const s32 speed = sprite->unkC.bit31;
    const s32 type = sprite->unkC.bit27;
    const s32 frames = sprite->frameCnt;
    *isMirrored = false;
    if (type == 0 || speed == 0 || frames <= 0) {
        return 0;
    }
    const bool bounces = type == 1 || type == 2;
    const s32 cycle = type == 3 ? frames : (frames - bounces) * 2;
    if (cycle == 0) {
        return 0;
    }
    const s32 phase = (prop->spriteProp.unk8_10 * cycle) / 32;
    s32 frame = ((globalTimer_getTime() % (cycle * speed)) / speed + phase) % cycle;
    bool flips = false;
    switch (sprite->unkC.bit24) {
        case 1:
            flips = prop->spriteProp.unk8_10 & 2;
            break;
        case 2:
            flips = true;
            break;
        case 3:
            flips = prop->spriteProp.isMirrored;
            break;
        default:
            break;
    }
    bool isPastEnd = false;
    switch (type) {
        case 4:
            isPastEnd = frames <= frame;
            [[fallthrough]];
        case 1:
            *isMirrored = frames <= frame;
            break;
        case 2:
            isPastEnd = frames <= frame;
            [[fallthrough]];
        default:
            switch (sprite->unkC.bit22) {
                case 1:
                    *isMirrored = prop->spriteProp.unk8_10 & 1;
                    break;
                case 2:
                    *isMirrored = true;
                    break;
                default:
                    *isMirrored = prop->isActorProp ? prop->isMirrored : prop->spriteProp.isMirrored;
                    break;
            }
            break;
    }
    if (*isMirrored ^ flips ^ isPastEnd) {
        frame = cycle - frame;
    }
    frame += bounces ? flips : -(s32)flips;
    return frame < 0 ? frame + frames : frame % frames;
}

static double sSpinTime;
static s32 sSpinFrame;

void DrawItem(RandoItemId randoItemId, Actor* actor, Gfx** gfx, Mtx** mtx) {
    const Look look = GetLook(randoItemId);
    Loaded& loaded = Load(randoItemId, look);
    const bool isLifted = actor->unk104 != nullptr;
    f32 position[3] = { actor->position[0], actor->position[1], actor->position[2] };
    if (isLifted && look.isSprite != (actor->marker->drawFunc == fxTouchSparkle_draw)) {
        position[1] += look.isSprite ? -D_8036E58C[1] : D_8036E58C[1];
    }
    Vec3fArray* refPoints = actor->marker->unk44;
    if ((uintptr_t)refPoints > 1) {
        for (s32 point = 5; point <= 8; point++) {
            vec3fArray_set_vec3f(refPoints, point, position);
        }
    }
    if (look.isSprite) {
        modelRender_reset();
        if (loaded.sprite == nullptr || loaded.display == nullptr) {
            return;
        }
        f32 scale[3] = { look.scale, look.scale, look.scale };
        codeAEDA0_setPrimaryColorRGB(0xFF, 0xFF, 0xFF);
        codeAEDA0_setSpriteDrawMode((codeBD100_getSpriteType(loaded.display) & 0xB00) ? 0xB : 0xE);
        func_80344C38(&func_803257A4, actor->marker);
        codeAEDA0_drawSprite(gfx);
        bool isMirrored;
        const s32 frame = GetSpriteFrame(loaded.sprite, (const Prop*)actor->marker->propPtr, &isMirrored);
        func_80344138(loaded.display, frame, isMirrored, position, scale, gfx, mtx);
        codeAEDA0_postDrawSprite(gfx);
        return;
    }
    if (loaded.model == nullptr) {
        modelRender_reset();
        return;
    }
    modelRender_setPreDrawCallback(nullptr, nullptr);
    modelRender_setPostDrawCallback((model_render_post_draw_callback_f)actor_postdrawMethod, (void*)actor->marker);
    if (actor->alpha_124_19 < 0xFF) {
        modelRender_setAlpha(actor->alpha_124_19);
    }
    modelRender_setDepthMode((enum model_render_depth_mode_e)actor->depth_mode);
    if ((uintptr_t)refPoints > 1) {
        modelRender_setRefPoints(refPoints);
    }
    if (sSpinFrame != globalTimer_getTime()) {
        sSpinFrame = globalTimer_getTime();
        sSpinTime += time_getDelta();
    }
    f32 rotation[3] = { 0.0f, (f32)std::fmod(sSpinTime * look.spin + actor->position[0] + actor->position[2], 360.0),
                        0.0f };
    modelRender_draw(gfx, mtx, position, rotation, look.scale, isLifted ? D_8036E580 : nullptr, loaded.model);
}

static void RegisterDrawItem_Init() {
    COND_HOOK(OnActorArrayFree, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        for (auto& kind : sLoaded) {
            for (Loaded& loaded : kind) {
                if (loaded.model != nullptr) {
                    assetcache_release(loaded.model);
                }
                if (loaded.sprite != nullptr) {
                    codeB3A80_releaseSprite(&loaded.sprite, &loaded.display);
                }
                loaded = {};
            }
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterDrawItem_Init);

} // namespace Rando
