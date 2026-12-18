#include <libultraship/bridge.h>
#include <algorithm>
#include <string>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Interpolation/FrameInterpolation.h"
#include "port/ResourceHelpers.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/model.h"
#include "core2/modelRender.h"
}

namespace {

bool GreycliffBay_HiddenVertex(const Vtx& vertex) {
    return vertex.v.cn[0] == 0x00 && vertex.v.cn[1] == 0x00 && vertex.v.cn[2] == 0x32;
}

// Blubber's ship loses each face whose three vertices are all colored (0, 0, 0x32)
void GreycliffBay_HideMarkedFaces(BKModelBin* bin) {
    if (bin->gfx_list_offset == 0 || bin->vtx_list_offset == 0) {
        return;
    }
    BKGfxList* gfxList = modelbin_getGfxList(bin);
    const BKVertexList* vertexList = modelbin_getVtxList(bin);
    const u32 vertexCount = (u16)vertexList->count;
    for (u32 i = 0; i < gfxList->size; i++) {
        const uintptr_t w0 = gfxList->list[i].words.w0;
        const uintptr_t w1 = gfxList->list[i].words.w1;
        if ((w0 >> 24) == 0x04 && (w1 & 0xFFFFFE) / sizeof(Vtx) + ((w0 >> 10) & 0x3F) > vertexCount) {
            return;
        }
    }
    if (vertexCount == 0) {
        return;
    }
    const Vtx* vertices = vertexList->vertices;
    u32 loaded[0x80] = {};
    const auto hidden = [&](uintptr_t word) {
        return GreycliffBay_HiddenVertex(vertices[loaded[(word >> 17) & 0x7F]]) &&
               GreycliffBay_HiddenVertex(vertices[loaded[(word >> 9) & 0x7F]]) &&
               GreycliffBay_HiddenVertex(vertices[loaded[(word >> 1) & 0x7F]]);
    };
    for (u32 i = 0; i < gfxList->size; i++) {
        Gfx& cmd = gfxList->list[i];
        const uintptr_t w0 = cmd.words.w0;
        const uintptr_t w1 = cmd.words.w1;
        switch (w0 >> 24) {
            case 0x04: {
                const u32 first = (u32)((w1 & 0xFFFFFE) / sizeof(Vtx));
                const u32 slot = (w0 >> 17) & 0x7F;
                const u32 count = (w0 >> 10) & 0x3F;
                for (u32 k = 0; k < count && slot + k < 0x80; k++) {
                    loaded[slot + k] = first + k;
                }
                break;
            }
            case 0xBF:
                if (hidden(w1)) {
                    gSPNoOp(&cmd);
                }
                break;
            case 0xB1: {
                const bool firstHidden = hidden(w0);
                const bool secondHidden = hidden(w1);
                if (firstHidden && secondHidden) {
                    gSPNoOp(&cmd);
                } else if (firstHidden) {
                    gSP1Triangle(&cmd, (w1 >> 17) & 0x7F, (w1 >> 9) & 0x7F, (w1 >> 1) & 0x7F, 0);
                } else if (secondHidden) {
                    gSP1Triangle(&cmd, (w0 >> 17) & 0x7F, (w0 >> 9) & 0x7F, (w0 >> 1) & 0x7F, 0);
                }
                break;
            }
            default:
                break;
        }
    }
}

constexpr s32 kExtraModelMap = MAP_6_TTC_NIPPERS_SHELL;
constexpr s32 kExtraModel = 0x162C;
constexpr f32 kExtraModelPosition[3] = { 406.0f, 439.0f, 1066.0f };

void GreycliffBay_DrawExtraModel(Gfx** gfx, Mtx** mtx) {
    if (gsworld_getMap() != kExtraModelMap) {
        return;
    }
    BKModelBin* model = (BKModelBin*)assetcache_get(CorruptedJiggies_Asset(kExtraModel));
    if (model == nullptr) {
        return;
    }
    f32 position[3] = { kExtraModelPosition[0], kExtraModelPosition[1], kExtraModelPosition[2] };
    f32 rotation[3] = { 0.0f, 0.0f, 0.0f };
    f32 offset[3] = { 0.0f, 0.0f, 0.0f };
    FrameInterpolation_RecordOpenChild("tcj_map_model", 0);
    modelRender_setDepthMode(MODEL_RENDER_DEPTH_FULL);
    modelRender_draw(gfx, mtx, position, rotation, 1.0f, offset, model);
    FrameInterpolation_RecordCloseChild();
}

} // namespace

void CorruptedJiggies_EnableGreycliffBay() {
    REGISTER_LISTENER(OnModelBinBuilt, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnModelBinBuilt*)event;
        std::string path = ResourceHelpers_GetActiveAssetPath(ASSET_146F_MODEL_TTC_BLUBBERS_SHIP_OPA);
        std::replace(path.begin(), path.end(), '\\', '/');
        if (path == ev->path) {
            GreycliffBay_HideMarkedFaces((BKModelBin*)ev->bin);
        }
    });

    REGISTER_LISTENER(OnPlayerDraw, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnPlayerDraw*)event;
        GreycliffBay_DrawExtraModel(ev->gfx, ev->mtx);
    });
}
