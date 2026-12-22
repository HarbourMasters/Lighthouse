#include <libultraship/bridge.h>
#include <algorithm>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Interpolation/FrameInterpolation.h"
#include "port/Romhack/Shared/HackShared.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core1/main.h"
#include "core2/fileprogress.h"
#include "core2/model.h"
#include "core2/modelRender.h"
#include "lair/jigsawpicture.h"

extern ActorInfo JIGSAW_PICTURE_ACTOR;
extern ActorInfo JIGSAW_PICTURE_ACTOR_2;

void propModelList_drawSprite(Gfx** gfx, Mtx** mtx, Vtx** vtx, f32 position[3], f32 scale, s32 sprite, Cube* cube,
                              s32 removeRed, s32 removeGreen, s32 removeBlue, s32 mirrored, s32 frame);
}

// Each lobby's jigsaw picture is a model in this hack, whose pieces fade in as they're placed
// Picture 10, in map 0x93 GRUNTY'S TOWER, is a cloud of sparkles
namespace {

constexpr s32 kSpritePicture = 10;

// A picture on its map, using PICTURE_INFO at the same index
struct PictureEntry {
    u8 map;
    u8 picture;
    f32 offset[3];
    f32 rotation[3];
};

constexpr PictureEntry kPictures[] = {
    { 0x69, 5, { -3.0f, -1.0f, 1.0f }, { 0.0f, 180.0f, 0.0f } },
    { 0x6D, 3, { -3.0f, -1.0f, -1.0f }, { 0.0f, 270.0f, 0.0f } },
    { 0x6A, 4, { -3.0f, -1.0f, 1.0f }, { 0.0f, 180.0f, 0.0f } },
    { 0x72, 7, { -3.0f, -1.0f, 1.0f }, { 0.0f, 180.0f, 0.0f } },
    { 0x70, 1, { 1.0f, -1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f } },
    { 0x76, 9, { -3.0f, -1.0f, -3.0f }, { 0.0f, 0.0f, 0.0f } },
    { 0x6C, 2, { 7.0f, 2.0f, 3.0f }, { 0.0f, 0.0f, 0.0f } },
    { 0x71, 8, { -3.0f, -1.0f, 1.0f }, { 0.0f, 180.0f, 0.0f } },
    { 0x6B, 6, { 2.0f, -1.0f, 1.0f }, { 0.0f, 180.0f, 0.0f } },
    { 0x93, kSpritePicture, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 0x3C, 11, { -2281.0f, 1351.0f, 5181.0f }, { 0.0f, 0.0f, 0.0f } },
};
constexpr s32 kPictureCount = (s32)std::size(kPictures);

constexpr s32 kPictureModels[] = {
    0, 0x162F, 0x1630, 0x1631, 0x1632, 0x1633, 0x1634, 0x1635, 0x1636, 0x1637, 0, 0x162D
};

// ------------------------------------------------------------ Picture models

constexpr s32 kMaxPieces = 16;
constexpr u16 kTaggedModel = 0x100; // in vertex 0's flag
constexpr s32 kSnapFrames = 30;
constexpr f32 kFadePerSecond = 390.0f;

struct PieceFade {
    bool dirty;
    u8 alpha;
};

PieceFade sPieceFades[kPictureCount][kMaxPieces];

// A vertex whose red and green are both 0 or both 0xFF belongs to the piece its blue names
// Tagging turns it white and keeps its piece in its flag's low byte
void Pictures_TagPieces(BKVertexList* list, s32 cost, PieceFade* fades) {
    Vtx* vertices = list->vertices;
    const s32 count = (u16)list->count;
    if (count == 0 || (vertices[0].v.flag & 0xFF00) == kTaggedModel) {
        return;
    }
    vertices[0].v.flag = (vertices[0].v.flag & 0xFF) | kTaggedModel;
    for (s32 i = 0; i < count; i++) {
        u8* color = vertices[i].v.cn;
        const bool keyed = (color[0] == 0xFF && color[1] == 0xFF) || (color[0] == 0 && color[1] == 0);
        const s32 piece = color[2];
        if (!keyed || piece > cost) {
            continue;
        }
        vertices[i].v.flag = (vertices[i].v.flag & 0xFF00) | piece;
        color[0] = color[1] = color[2] = 0xFF;
        if (piece != 0) {
            fades[piece - 1] = { true, 0 };
        }
    }
}

// Placed pieces fade in and the rest fade out, at once in the map's first frames
void Pictures_FadePieces(PieceFade* fades, s32 cost, s32 placed) {
    const s32 step = (s32)(time_getDelta() * kFadePerSecond);
    for (s32 i = 0; i < cost; i++) {
        PieceFade& fade = fades[i];
        const u8 target = (i < placed) ? 0xFF : 0;
        if (fade.alpha == target) {
            continue;
        }
        fade.dirty = true;
        if (CorruptedJiggies_UpdatesSinceMapLoad() < kSnapFrames) {
            fade.alpha = target;
        } else if (target != 0) {
            fade.alpha = (u8)std::min(fade.alpha + step, 0xFF);
        } else {
            fade.alpha = (u8)std::max(fade.alpha - step, 0);
        }
    }
}

void Pictures_ApplyFades(BKVertexList* list, PieceFade* fades, s32 cost) {
    const s32 count = (u16)list->count;
    for (s32 i = 0; i < count; i++) {
        Vtx& vertex = list->vertices[i];
        const s32 piece = vertex.v.flag & 0xFF;
        if (piece != 0 && piece <= cost && fades[piece - 1].dirty) {
            vertex.v.cn[3] = fades[piece - 1].alpha;
        }
    }
    for (s32 i = 0; i < cost; i++) {
        fades[i].dirty = false;
    }
}

void Pictures_DrawModels(Gfx** gfx, Mtx** mtx) {
    const s32 map = gsworld_getMap();
    for (s32 i = 0; i < kPictureCount; i++) {
        const PictureEntry& entry = kPictures[i];
        if (entry.map != map || entry.picture == kSpritePicture || kPictureModels[entry.picture] == 0) {
            continue;
        }
        BKModelBin* model = (BKModelBin*)assetcache_get(CorruptedJiggies_Asset(kPictureModels[entry.picture]));
        if (model == nullptr) {
            continue;
        }
        const Struct_lair_86F0_0& info = PICTURE_INFO[i];
        const s32 cost = std::min((s32)info.cost, kMaxPieces);
        if (model->vtx_list_offset != 0) {
            BKVertexList* list = modelbin_getVtxList(model);
            Pictures_TagPieces(list, cost, sPieceFades[i]);
            if (cost != 0) {
                const s32 placed = (s32)fileProgressFlag_getN((enum file_progress_e)info.progress_flag, info.size_bits);
                Pictures_FadePieces(sPieceFades[i], cost, std::min(placed, cost));
                Pictures_ApplyFades(list, sPieceFades[i], cost);
            }
        }
        FrameInterpolation_RecordOpenChild("tcj_picture", (uintptr_t)i);
        f32 position[3] = { entry.offset[0], entry.offset[1], entry.offset[2] };
        f32 rotation[3] = { entry.rotation[0], entry.rotation[1], entry.rotation[2] };
        f32 pivot[3] = { 0.0f, 0.0f, 0.0f };
        modelRender_setDepthMode(MODEL_RENDER_DEPTH_FULL);
        modelRender_draw(gfx, mtx, position, rotation, 1.0f, pivot, model);
        FrameInterpolation_RecordCloseChild();
    }
}

// ----------------------------------------------------- Picture 10's sparkles

// One sparkle per piece, shown while the piece is placed
struct PieceSparkle {
    f32 position[3];
    f32 shown; // 0 to 1
    u32 frameOffset;
    bool mirrored;
};

PieceSparkle sSparkles[] = {
    { { -375.0f, -400.0f, 400.0f }, 0.0f, 4, true }, { { 200.0f, -400.0f, -460.0f }, 0.0f, 2, false },
    { { -350.0f, -220.0f, 425.0f }, 0.0f, 7, true }, { { 230.0f, -220.0f, -450.0f }, 0.0f, 0, true },
    { { -325.0f, 25.0f, 425.0f }, 0.0f, 8, false },  { { 220.0f, 25.0f, -440.0f }, 0.0f, 3, false },
    { { -260.0f, 260.0f, 340.0f }, 0.0f, 4, true },  { { 150.0f, 260.0f, -380.0f }, 0.0f, 9, false },
    { { -130.0f, 450.0f, 280.0f }, 0.0f, 1, true },  { { 150.0f, 450.0f, -210.0f }, 0.0f, 4, true },
    { { 15.0f, 630.0f, 30.0f }, 0.0f, 5, false },
};
constexpr f32 kSparkleShift[3] = { 100.0f, -20.0f, 55.0f };
constexpr s32 kSparkleSprite = 0x166;
constexpr s32 kSparkleSnapFrames = 60;

void Pictures_ShiftSparkles() {
    for (PieceSparkle& sparkle : sSparkles) {
        for (s32 k = 0; k < 3; k++) {
            sparkle.position[k] += kSparkleShift[k];
        }
    }
}

void Pictures_DrawSparkles(Gfx** gfx, Mtx** mtx, Vtx** vtx) {
    const s32 map = gsworld_getMap();
    s32 index = -1;
    for (s32 i = 0; i < kPictureCount; i++) {
        if (kPictures[i].map == map && kPictures[i].picture == kSpritePicture) {
            index = i;
            break;
        }
    }
    if (index < 0) {
        return;
    }
    const Struct_lair_86F0_0& info = PICTURE_INFO[index];
    const s32 placed = (s32)fileProgressFlag_getN((enum file_progress_e)info.progress_flag, info.size_bits);
    BKSprite* sprite = propModelList_getSprite(kSparkleSprite);
    if (sprite == NULL || sprite->frameCnt <= 0) {
        return;
    }
    const u32 time = (u32)globalTimer_getTime();
    const f32 dt = time_getDelta();
    for (s32 i = 0; i < (s32)std::size(sSparkles); i++) {
        PieceSparkle& sparkle = sSparkles[i];
        const bool show = i < placed;
        if (CorruptedJiggies_UpdatesSinceMapLoad() < kSparkleSnapFrames) {
            sparkle.shown = show ? 1.0f : 0.0f;
        } else {
            sparkle.shown = std::clamp(sparkle.shown + (show ? dt : -dt), 0.0f, 1.0f);
        }
        if (sparkle.shown == 0.0f) {
            continue;
        }
        propModelList_drawSprite(gfx, mtx, vtx, sparkle.position, 1.0f, kSparkleSprite, NULL, 8, 0, 0xC,
                                 sparkle.mirrored, (s32)((time + sparkle.frameOffset) % (u32)sprite->frameCnt));
    }
}

// ------------------------------------------------------------- Lair pictures

void (*sPictureUpdate)(Actor*) = nullptr;

// A podium puffs now and then, unless the player is held on it
void Pictures_PodiumUpdate(Actor* self) {
    if (sPictureUpdate != nullptr) {
        sPictureUpdate(self);
    }
    if (bs_getState() == BS_74_UNKNOWN || !(randf() < 0.13f)) {
        return;
    }
    const f32 dx = (randf() * 2.0f - 1.0f) * 50.0f;
    const f32 dy = (randf() * 2.0f - 1.0f) * 5.0f;
    const f32 dz = (randf() * 2.0f - 1.0f) * 50.0f;
    f32 position[3] = { self->position[0] + dx, self->position[1] + dy + 100.0f, self->position[2] + dz };
    f32 velocity[3] = { dx * 3.0f, dy * 3.0f + 70.0f + randf() * 60.0f, dz * 3.0f };
    CorruptedJiggies_NextPuffIsShine();
    func_80352CF4(position, velocity, 180.0f, 4.0f);
}

void Pictures_EnablePodiums() {
    HackShared_EnablePodiumCheck();

    sPictureUpdate = JIGSAW_PICTURE_ACTOR.update_func;
    JIGSAW_PICTURE_ACTOR.update_func = Pictures_PodiumUpdate;
    JIGSAW_PICTURE_ACTOR_2.update_func = Pictures_PodiumUpdate;
}

} // namespace

void CorruptedJiggies_EnableJigsawPictures() {
    Pictures_EnablePodiums();
    Pictures_ShiftSparkles();
    REGISTER_LISTENER(OnWorldDraw, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnWorldDraw*)event;
        Pictures_DrawModels(ev->gfx, ev->mtx);
        Pictures_DrawSparkles(ev->gfx, ev->mtx, ev->vtx);
    });
}
