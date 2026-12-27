#include "DrawItem.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Interpolation/FrameInterpolation.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

extern "C" {
#include "core2/code_C31A0.h"
#include "core2/gc/zoombox.h"
#include "core2/modelRender.h"

struct gczoomboxSfx {
    s16 sfx_id;
    s16 unk2;
    f32 pitch;
};
struct gczoomboxPortraitInfo {
    s16 spite_id;
    s8 unk2;
    s8 unk3;
    gczoomboxSfx soundInfo[5];
};
extern gczoomboxPortraitInfo D_8036C6C0[];

void actor_postdrawMethod(ActorMarker* marker);
void func_803257A4(ActorMarker* marker);
void viewport_getRotation_vec3f(f32 dst[3]);
Actor* chCollectible_draw(ActorMarker* marker, Gfx** gfx, Mtx** mtx, Vtx** vtx);

extern f32 D_80383708;
extern f32 D_8038370C;
extern bool D_80383710;
extern f32 D_8036E580[3];
extern f32 D_8036E58C[3];
}

namespace Rando {
struct Look {
    enum asset_e asset;
    bool isSprite;
    f32 scale;
    f32 spin;
    enum asset_e idle;
    f32 idleDuration;
    f32 rise;
    f32 idleStart;
    f32 idleEnd;
};

constexpr f32 kJiggySpin = 230.0f;
constexpr f32 kHoneycombSpin = 200.0f;
constexpr f32 kSnsEggSpin = 42.0f;
constexpr f32 kSnsEggScale = 0.5f;
constexpr s32 kSnsEggColors = 6;
constexpr f32 kIceKeySpin = 60.0f;
constexpr f32 kIceKeyScale = 0.5f;
constexpr f32 kIceKeyRise = -50.0f;
constexpr f32 kNoteScale = 0.42857143f;
constexpr f32 kBundleSpread = 20.0f;
constexpr f32 kExtraLifeScale = 0.8f;
constexpr f32 kPropDrawDistance = 3700.0f;
constexpr f32 kBottlesScale = 0.8f;
constexpr f32 kBottlesIdleDuration = 7.0f;
constexpr f32 kBottlesRise = 30.0f;
constexpr f32 kJinjoRestDuration = 1000000.0f;
constexpr f32 kJinjoCallDuration = 1.5f;
constexpr f32 kJinjoCallChance = 0.015f;
constexpr f32 kJinjoCallSoundAt = 0.2f;
constexpr f32 kJinjoVision = 55.0f;
constexpr f32 kCheatoScale = 0.3f;
constexpr f32 kCheatoIdleDuration = 0.8f;
constexpr enum asset_e kConcertMumboModel = (enum asset_e)0x3B1;
constexpr f32 kConcertMumboScale = 0.2f;
constexpr f32 kConcertSeconds = 20.0f;
constexpr s32 kConcertMumboEyes = 1;
constexpr s32 kConcertMumboEyesOpen = 1;
constexpr s32 kConcertMumboEyesShut = 4;
constexpr s32 kPlayBackwards = 0;

struct Instrument {
    f32 start;
    f32 end;
    s32 part;
    f32 rise;
    s32 eyes;
};

static constexpr Instrument kMumbosInstruments[] = {
    { 0.06f, 0.30f, 6, 0.0f, kConcertMumboEyesShut },
    { 0.36f, 0.60f, 7, -10.0f, kConcertMumboEyesOpen },
    { 0.72f, 0.97f, 5, 0.0f, kConcertMumboEyesShut },
};

static const Instrument& GetInstrument(const StaticData::RandoStaticItem& transformation) {
    return kMumbosInstruments[(Hash(SaveData()->seed) + transformation.param) % std::size(kMumbosInstruments)];
}

constexpr s32 kVoiceSounds = 4;
constexpr f32 kVoiceGap = 4.0f / 30.0f;
constexpr f32 kVoicePitchDrop = 0.2f;
constexpr f32 kVoicePitchLowest = 0.1f;

static constexpr enum asset_e kJinjoModels[] = {
    ASSET_3C0_MODEL_JINJO_BLUE, ASSET_3C2_MODEL_JINJO_GREEN,  ASSET_3BC_MODEL_JINJO_ORANGE,
    ASSET_3C1_MODEL_JINJO_PINK, ASSET_3BB_MODEL_JINJO_YELLOW,
};

static bool IsNoteBundle(RandoItemId randoItemId) {
    return StaticData::Items[randoItemId].randoItemType == RITYPE_MUSIC_NOTE &&
           Logic::GetNotesPerItem(RANDO_SAVE_OPTIONS) > 1;
}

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
            return { kJinjoModels[item.param], false, 1.0f, 0.0f, ASSET_2D_ANIM_JINJO_IDLE, kJinjoRestDuration };
        case RITYPE_ABILITY:
            return { ASSET_387_MODEL_BOTTLES, false,       kBottlesScale, 0.0f, ASSET_13B_ANIM_BOTTLES_IDLE,
                     kBottlesIdleDuration,    kBottlesRise };
        case RITYPE_CHEAT:
            return { ASSET_54F_MODEL_CHEATO, false, kCheatoScale, 0.0f, ASSET_272_ANIM_unk, kCheatoIdleDuration };
        case RITYPE_TRANSFORMATION: {
            const Instrument& instrument = GetInstrument(item);
            return { kConcertMumboModel, false,           kConcertMumboScale, 0.0f,          ASSET_79_ANIM_unk,
                     kConcertSeconds,    instrument.rise, instrument.start,   instrument.end };
        }
        case RITYPE_ICE_KEY:
            return { ASSET_50C_MODEL_ICE_KEY, false, kIceKeyScale, kIceKeySpin, (enum asset_e)0, 0.0f, kIceKeyRise };
        case RITYPE_SNS_EGG:
            return { ASSET_50D_MODEL_SNS_EGG, false, kSnsEggScale, (item.param & 1) ? -kSnsEggSpin : kSnsEggSpin };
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

void PlayItemVoice(RandoItemId randoItemId) {
    s32 speaker;
    switch (StaticData::Items[randoItemId].randoItemType) {
        case RITYPE_ABILITY:
            speaker = ZOOMBOX_SPRITE_F_BOTTLES;
            break;
        case RITYPE_CHEAT:
            speaker = ZOOMBOX_SPRITE_5B_CHEATO;
            break;
        case RITYPE_TRANSFORMATION:
            speaker = ZOOMBOX_SPRITE_10_MUMBO;
            break;
        default:
            return;
    }
    const gczoomboxSfx* sounds = D_8036C6C0[speaker].soundInfo;
    for (s32 i = 0; i < kVoiceSounds; i++) {
        s32 index;
        do {
            index = randi2(0, (s32)std::size(D_8036C6C0[speaker].soundInfo));
        } while (sounds[index].unk2 == 0);
        const f32 pitch = sounds[index].pitch;
        timed_playSfx(i * kVoiceGap, (enum sfx_e)sounds[index].sfx_id,
                      randf2(std::max(pitch - kVoicePitchDrop, kVoicePitchLowest), pitch), sounds[index].unk2);
    }
}

bool LooksTheSame(RandoItemId a, RandoItemId b) {
    if (IsNoteBundle(a) || IsNoteBundle(b)) {
        return false;
    }
    const StaticData::RandoStaticItem& first = StaticData::Items[a];
    const StaticData::RandoStaticItem& second = StaticData::Items[b];
    const bool isColored = first.randoItemType == RITYPE_JINJO || first.randoItemType == RITYPE_SNS_EGG;
    return first.randoItemType == second.randoItemType && (!isColored || first.param == second.param);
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

struct Idle {
    enum asset_e animation;
    f32 start;
    AnimCtrl* ctrl;
    s32 frame;
    bool isCalling;
    bool hasCalled;
    enum sfx_e call;
};

static std::vector<Idle> sIdles;

static void Play(AnimCtrl* ctrl, enum asset_e animation, f32 duration, enum anctrl_playback_e playback,
                 f32 start = 0.0f, f32 end = 0.0f) {
    anctrl_reset(ctrl);
    anctrl_setIndex(ctrl, animation);
    anctrl_setDuration(ctrl, duration);
    if (end != 0.0f) {
        anctrl_setSubRange(ctrl, start, end);
        anctrl_setStart(ctrl, start);
    }
    anctrl_setPlaybackType(ctrl, playback);
    _anctrl_start(ctrl, __FILE__, __LINE__);
}

static void StepWaitingJinjo(Idle& idle, const Look& look, f32* position) {
    if (!idle.isCalling) {
        if (randf() < kJinjoCallChance) {
            const bool seesPlayer = func_8028AED4(position, kJinjoVision);
            idle.isCalling = true;
            idle.hasCalled = false;
            idle.call = seesPlayer ? SFX_27_JINJO_HI : SFX_17_JINJO_WHISTLE;
            Play(idle.ctrl, seesPlayer ? ASSET_2F_ANIM_JINJO_HELP : look.idle, kJinjoCallDuration, ANIMCTRL_ONCE);
        }
        return;
    }
    if (!idle.hasCalled && anctrl_getAnimTimer(idle.ctrl) >= kJinjoCallSoundAt) {
        idle.hasCalled = true;
        sfx_playFadeShorthandDefault(idle.call, 1.0f, 22000, position, 120, 1200);
    }
    if (anctrl_isStopped(idle.ctrl)) {
        idle.isCalling = false;
        Play(idle.ctrl, look.idle, look.idleDuration, ANIMCTRL_LOOP);
    }
}

static void SetPose(const Look& look, bool isJinjo, f32* position) {
    Idle* idle = nullptr;
    for (Idle& known : sIdles) {
        if (known.animation == look.idle && known.start == look.idleStart) {
            idle = &known;
        }
    }
    if (idle == nullptr) {
        idle = &sIdles.emplace_back(Idle{ look.idle, look.idleStart, anctrl_new(0), globalTimer_getTime() - 1 });
        Play(idle->ctrl, look.idle, look.idleDuration, look.idleEnd != 0.0f ? ANIMCTRL_SUBRANGE_LOOP : ANIMCTRL_LOOP,
             look.idleStart, look.idleEnd);
    }
    if (idle->frame != globalTimer_getTime()) {
        idle->frame = globalTimer_getTime();
        if (isJinjo) {
            StepWaitingJinjo(*idle, look, position);
        }
        if (look.idleEnd != 0.0f) {
            const f32 timer = anctrl_getAnimTimer(idle->ctrl);
            const f32 step = time_getDelta() / look.idleDuration;
            if (timer + step >= look.idleEnd) {
                anctrl_setDirection(idle->ctrl, kPlayBackwards);
            } else if (timer - step <= look.idleStart) {
                anctrl_setDirection(idle->ctrl, mvmt_dir_forwards);
            }
        }
        anctrl_update(idle->ctrl);
        anim_update(anctrl_getAnimPtr(idle->ctrl));
    }
    anim_drawSetup(anctrl_getAnimPtr(idle->ctrl));
}

static double sSpinTime;
static s32 sSpinFrame;

struct Place {
    f32 position[3];
    ActorMarker* marker;
    const Prop* prop;
    bool isSprite;
    bool isLifted;
    s32 alpha;
    enum model_render_depth_mode_e depthMode;
};

static void DrawSprite(const Look& look, const Loaded& loaded, const Place& place, f32* position, Gfx** gfx,
                       Mtx** mtx) {
    modelRender_reset();
    if (loaded.sprite == nullptr || loaded.display == nullptr) {
        return;
    }
    f32 scale[3] = { look.scale, look.scale, look.scale };
    codeAEDA0_setPrimaryColorRGB(0xFF, 0xFF, 0xFF);
    codeAEDA0_setSpriteDrawMode((codeBD100_getSpriteType(loaded.display) & 0xB00) ? 0xB : 0xE);
    if (place.marker != nullptr) {
        func_80344C38(&func_803257A4, place.marker);
    }
    codeAEDA0_drawSprite(gfx);
    bool isMirrored;
    const s32 frame = GetSpriteFrame(loaded.sprite, place.prop, &isMirrored);
    func_80344138(loaded.display, frame, isMirrored, position, scale, gfx, mtx);
    codeAEDA0_postDrawSprite(gfx);
}

static void Draw(RandoItemId randoItemId, const Place& place, Gfx** gfx, Mtx** mtx) {
    const Look look = GetLook(randoItemId);
    Loaded& loaded = Load(randoItemId, look);
    f32 position[3] = { place.position[0], place.position[1] - look.rise, place.position[2] };
    if (place.isLifted && look.isSprite != place.isSprite) {
        position[1] += look.isSprite ? -D_8036E58C[1] : D_8036E58C[1];
    }
    Vec3fArray* refPoints = place.marker != nullptr ? place.marker->unk44 : nullptr;
    if ((uintptr_t)refPoints > 1) {
        for (s32 point = 5; point <= 8; point++) {
            vec3fArray_set_vec3f(refPoints, point, position);
        }
    }
    if (look.isSprite) {
        if (!IsNoteBundle(randoItemId)) {
            DrawSprite(look, loaded, place, position, gfx, mtx);
            return;
        }
        // Three notes, spread across the camera's view from any angle.
        static constexpr f32 kCluster[3][2] = { { -1.0f, -0.4f }, { 1.0f, -0.4f }, { 0.0f, 0.7f } };
        f32 camera[3];
        viewport_getRotation_vec3f(camera);
        const f32 yaw = camera[1] * (f32)(M_PI / 180.0);
        for (s32 i = 0; i < 3; i++) {
            f32 at[3] = { position[0] + kCluster[i][0] * kBundleSpread * std::cos(yaw),
                          position[1] + kCluster[i][1] * kBundleSpread,
                          position[2] - kCluster[i][0] * kBundleSpread * std::sin(yaw) };
            // Each sprite needs its own interpolation id, or they swap between frames.
            FrameInterpolation_RecordOpenChild("note_bundle", (uintptr_t)i);
            DrawSprite(look, loaded, place, at, gfx, mtx);
            FrameInterpolation_RecordCloseChild();
        }
        return;
    }
    if (loaded.model == nullptr) {
        modelRender_reset();
        return;
    }
    const f32 drawDistance = D_80383708;
    const f32 drawDistanceScale = D_8038370C;
    const bool fadesOut = D_80383710;
    modelRender_reset();
    if (place.marker != nullptr) {
        modelRender_func_8033A244(drawDistance);
        modelRender_func_8033A280(drawDistanceScale);
        modelRender_func_8033A28C(fadesOut);
        modelRender_setPostDrawCallback((model_render_post_draw_callback_f)actor_postdrawMethod, (void*)place.marker);
    } else {
        modelRender_func_8033A244(kPropDrawDistance);
        modelRender_func_8033A28C(true);
    }
    if (place.alpha < 0xFF) {
        modelRender_setAlpha(place.alpha);
    }
    modelRender_setDepthMode(place.depthMode);
    if ((uintptr_t)refPoints > 1) {
        modelRender_setRefPoints(refPoints);
    }
    if (sSpinFrame != globalTimer_getTime()) {
        sSpinFrame = globalTimer_getTime();
        sSpinTime += time_getDelta();
    }
    f32 rotation[3] = { 0.0f, (f32)std::fmod(sSpinTime * look.spin + position[0] + position[2], 360.0), 0.0f };
    const StaticData::RandoStaticItem& item = StaticData::Items[randoItemId];
    if (look.idle != 0) {
        f32 target[3];
        if (item.randoItemType == RITYPE_JINJO) {
            player_getPosition(target);
        } else {
            viewport_getPosition_vec3f(target);
        }
        func_80257F18(position, target, &rotation[1]);
        SetPose(look, item.randoItemType == RITYPE_JINJO, position);
    }
    if (item.randoItemType == RITYPE_SNS_EGG) {
        for (s32 color = 1; color <= kSnsEggColors; color++) {
            modelRender_setAppendageVisibility(color, color == item.param);
        }
    } else if (item.randoItemType == RITYPE_ABILITY) {
        modelRender_setAppendageVisibility(3, 0);
        modelRender_setAppendageVisibility(4, 0);
    } else if (item.randoItemType == RITYPE_CHEAT) {
        modelRender_setAppendageVisibility(3, 1);
        modelRender_setAppendageVisibility(4, 1);
    } else if (item.randoItemType == RITYPE_TRANSFORMATION) {
        const Instrument& instrument = GetInstrument(item);
        modelRender_setAppendageVisibility(kConcertMumboEyes, instrument.eyes);
        for (const Instrument& other : kMumbosInstruments) {
            modelRender_setAppendageVisibility(other.part, other.part == instrument.part);
        }
    }
    modelRender_draw(gfx, mtx, position, rotation, look.scale, place.isLifted ? D_8036E580 : nullptr, loaded.model);
}

void DrawItem(RandoItemId randoItemId, Actor* actor, Gfx** gfx, Mtx** mtx) {
    Draw(randoItemId,
         { { actor->position[0], actor->position[1], actor->position[2] },
           actor->marker,
           (const Prop*)actor->marker->propPtr,
           actor->marker->drawFunc == fxTouchSparkle_draw || actor->marker->drawFunc == chCollectible_draw,
           actor->unk104 != nullptr,
           (s32)actor->alpha_124_19,
           (enum model_render_depth_mode_e)actor->depth_mode },
         gfx, mtx);
}

void DrawItem(RandoItemId randoItemId, const Prop* spriteProp, Gfx** gfx, Mtx** mtx) {
    const s16* position = spriteProp->spriteProp.position;
    Draw(randoItemId,
         { { (f32)position[0], (f32)position[1], (f32)position[2] },
           nullptr,
           spriteProp,
           true,
           false,
           0xFF,
           MODEL_RENDER_DEPTH_FULL },
         gfx, mtx);
}

void DrawItem(RandoItemId randoItemId, const f32 position[3], Gfx** gfx, Mtx** mtx) {
    Draw(randoItemId,
         { { position[0], position[1], position[2] }, nullptr, nullptr, false, false, 0xFF, MODEL_RENDER_DEPTH_FULL },
         gfx, mtx);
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
        for (Idle& idle : sIdles) {
            anctrl_free(idle.ctrl);
        }
        sIdles.clear();
    });
}

static RegisterShipInitFunc initFunc(RegisterDrawItem_Init);

} // namespace Rando
