#include <libultraship/bridge.h>
#include <cstring>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Resource/Importers/ModelFactory.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/model.h"

extern ActorInfo gWorldExitPad;
}

// World exit pads are solid platforms in this hack
// On map 0x29 TOXIC WASTE TRANSPORT they ride two conveyor belts
namespace {

constexpr s32 kConveyorMap = MAP_29_MMM_NOTE_ROOM;

constexpr f32 kPadStarts[][3] = {
    { 740.0f, 349.0f, -1655.0f },   { 30.0f, 349.0f, -1655.0f },    { -680.0f, 349.0f, -1655.0f },
    { -1390.0f, 349.0f, -1655.0f }, { -2100.0f, 349.0f, -1655.0f }, { -2810.0f, 349.0f, -1655.0f },
    { 740.0f, 349.0f, 1930.0f },    { 30.0f, 349.0f, 1930.0f },     { -680.0f, 349.0f, 1930.0f },
    { -1390.0f, 349.0f, 1930.0f },  { -2100.0f, 349.0f, 1930.0f },  { -2810.0f, 349.0f, 1930.0f },
};
constexpr f32 kPadSpeed = 240.0f;
constexpr f32 kPadFadeOutX = -2810.0f;
constexpr f32 kPadFadeInX = 740.0f;
constexpr f32 kPadWrapX = -3165.0f;
constexpr f32 kPadRestartX = 1095.0f;

struct PadLocal {
    u8 pad0[6];
    u8 slot;
    u8 pad7;
    bool riding;
};

// The alpha's high four bits step a frame at a time
void ExitPad_StepFade(Actor* pad, s32 step) {
    const s32 nibble = (pad->alpha_124_19 >> 4) + step;
    if (nibble >= 0 && nibble <= 0xF) {
        pad->alpha_124_19 = (pad->alpha_124_19 & 0xF) | (nibble << 4);
    }
}

// Vanilla's update doesn't run
void ExitPad_Update(Actor* self) {
    CorruptedJiggies_SetSolid(self, true);
    auto* local = (PadLocal*)&self->local;
    if (!local->riding) {
        if (gsworld_getMap() != kConveyorMap) {
            return;
        }
        for (s32 i = 0; i < (s32)std::size(kPadStarts); i++) {
            f32 start[3] = { kPadStarts[i][0], kPadStarts[i][1], kPadStarts[i][2] };
            if (ml_vec3f_distance(self->position, start) < 50.0f) {
                local->riding = true;
                local->slot = (u8)i;
                break;
            }
        }
        if (!local->riding) {
            return;
        }
    }
    self->position[0] -= time_getDelta() * kPadSpeed;
    if (self->position[0] < kPadFadeOutX) {
        ExitPad_StepFade(self, -1);
    }
    if (self->position[0] > kPadFadeInX) {
        ExitPad_StepFade(self, 1);
    }
    if (self->position[0] < kPadWrapX) {
        self->position[0] = kPadRestartX;
    }
}

// -------------------------------------------------------------- Belt texture

// The belt is the opaque map model's texture 8, a 32x32 CI4 that rolls one row up every other frame
constexpr s32 kBeltTexture = 8;
constexpr s32 kBeltRowBytes = 16;
constexpr s32 kBeltRows = 32;

BKModelBin* sBeltModel = nullptr;
u8* sBeltPixels = nullptr;
f32 sBeltRoll = 0.0f;
bool sBeltRolled = false;

// Points the display list at the model's belt pixels, which the roll edits
u8* ExitPad_FindBelt(BKModelBin* bin) {
    if (bin->texture_list_offset == 0 || bin->gfx_list_offset == 0) {
        return nullptr;
    }
    BKTextureList* textures = modelbin_getTextureList(bin);
    if (textures->count <= kBeltTexture) {
        return nullptr;
    }
    // A texture pack's belt can be another size
    BKTextureInfo* texture = textureList_getTextureInfo(textures, kBeltTexture);
    const s32 pixelBytes = textureInfo_getTextureSize(texture) - textureInfo_getPaletteSize(texture);
    if (texture->height != kBeltRows || pixelBytes != kBeltRows * kBeltRowBytes) {
        return nullptr;
    }
    u8* pixels = textureList_getDataPtr(textures) + texture->offset + textureInfo_getPaletteSize(texture);
    BKGfxList* gfxList = modelbin_getGfxList(bin);
    for (u32 k = 0; k < gfxList->size; k++) {
        Gfx& cmd = gfxList->list[k];
        bool isPalette = false;
        if ((u8)(cmd.words.w0 >> 24) == 0xFD &&
            Factories::ModelTextureIndex(cmd.words.w1, &isPalette) == kBeltTexture && !isPalette) {
            cmd.words.w1 = (uintptr_t)pixels;
        }
    }
    return pixels;
}

void ExitPad_RollBelt() {
    if (getGameMode() != GAME_MODE_3_NORMAL || gsworld_getMap() != kConveyorMap) {
        return;
    }
    BKModelBin* bin = mapModel_getModelBin(0);
    if (bin == nullptr) {
        return;
    }
    if (bin != sBeltModel) {
        sBeltModel = bin;
        sBeltPixels = ExitPad_FindBelt(bin);
    }
    sBeltRoll += 0.5f;
    const s32 rows = (s32)sBeltRoll;
    sBeltRoll -= rows;
    if (sBeltPixels == nullptr || rows == 0) {
        return;
    }
    for (s32 i = 0; i < rows; i++) {
        u8 top[kBeltRowBytes];
        std::memcpy(top, sBeltPixels, kBeltRowBytes);
        std::memmove(sBeltPixels, sBeltPixels + kBeltRowBytes, (kBeltRows - 1) * kBeltRowBytes);
        std::memcpy(sBeltPixels + (kBeltRows - 1) * kBeltRowBytes, top, kBeltRowBytes);
    }
    sBeltRolled = true;
}

} // namespace

void CorruptedJiggies_EnableExitPadConveyor() {
    gWorldExitPad.update_func = ExitPad_Update;
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { ExitPad_RollBelt(); });
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        sBeltModel = nullptr;
        sBeltPixels = nullptr;
    });
    // Dropped from the renderer's cache, since the roll changed it
    REGISTER_LISTENER(OnWorldDraw, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        if (!sBeltRolled || sBeltPixels == nullptr || gsworld_getMap() != kConveyorMap) {
            return;
        }
        sBeltRolled = false;
        gSPInvalidateTexCache((*((OnWorldDraw*)event)->gfx)++, (uintptr_t)sBeltPixels);
    });
}
