#include <libultraship/bridge.h>
#include <fast/resource/type/Texture.h>
#include <ship/Context.h>
#include <ship/resource/File.h>
#include <ship/resource/ResourceLoader.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/archive/Archive.h>
#include <ship/resource/archive/ArchiveManager.h>
#include <spdlog/spdlog.h>
#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "port/GameVersion/BaseGameVersion.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Patches/Patches.h"
#include "port/Resource/Alt/AltPathPool.h"
#include "port/Resource/Importers/ModelFactory.h"
#include "port/ShipInit.hpp"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "actor.h"
#include "core2/model.h"
#include "core2/modelRender.h"

extern s16 D_8039347C[12];
}

static int sCosts[12];
static int sCostCount = 0;

// A door's cost (0 to 11)
extern "C" int NoteDoorNumbers_GetCost(int doorIdx) {
    if (doorIdx < sCostCount) {
        return sCosts[doorIdx];
    }
    const int cost = RomhackConfig_GetNoteDoor(doorIdx);
    return cost >= 0 ? cost : D_8039347C[doorIdx];
}

namespace {

constexpr s32 kNoteDoorCount = 12;
// Where each door's number list starts, as its geo selector loads it
constexpr s32 kNoteDoorNumberList[kNoteDoorCount] = { 45, 66, 93, 120, 147, 174, 201, 228, 255, 282, 309, 336 };
constexpr s32 kTwoDigitList = 45;    // door 0 (50)
constexpr s32 kThreeDigitList = 255; // door 8 (828)
constexpr s32 kTwoDigitLength = 21;
constexpr s32 kThreeDigitLength = 27;
constexpr s32 kDigitImageCmd[3] = { 3, 14, 20 }; // each digit's G_SETTIMG within a template
constexpr s32 kDigitVertexCmd = 12;              // the first quad's G_VTX in the three-digit template
// The texture for each digit 0-8; the model has no '9'
constexpr s32 kDigitTexture[9] = { 2, 4, 5, 6, 7, 8, 9, 10, 11 };
constexpr s32 kSixTexture = 9;

bool sComposeNoteDoors = false;
bool sNoteDoorsComposed = false;
bool sNoteDoorsUnmatched = false;
std::vector<u64> sComposedNoteDoorList;
Gfx sNoteDoorNumberLists[kNoteDoorCount][kThreeDigitLength];
uintptr_t sDigitImages[10];

u8 GfxOpcode(const Gfx& gfx) {
    return (u8)(gfx.words.w0 >> 24);
}

// Hacks can replace the note door model, so only compose one laid out like vanilla's
bool NoteDoorModelMatches(BKGfxList* gfxList, BKVertexList* vertexList, BKTextureList* textureList) {
    if (gfxList->size <= (u32)kNoteDoorNumberList[kNoteDoorCount - 1] + 1 || vertexList->count < 168 ||
        textureList->count < 12) {
        return false;
    }
    for (s32 start : kNoteDoorNumberList) {
        if (GfxOpcode(gfxList->list[start]) != 0xB6) { // G_CLEARGEOMETRYMODE
            return false;
        }
    }
    for (s32 cmd : kDigitImageCmd) {
        if (GfxOpcode(gfxList->list[kThreeDigitList + cmd]) != 0xFD) { // G_SETTIMG
            return false;
        }
    }
    return GfxOpcode(gfxList->list[kTwoDigitList + kDigitImageCmd[0]]) == 0xFD &&
           GfxOpcode(gfxList->list[kTwoDigitList + kDigitImageCmd[1]]) == 0xFD &&
           GfxOpcode(gfxList->list[kThreeDigitList + kDigitVertexCmd]) == 0x04; // G_VTX
}

// A texture's data, palette included, runs to where the next one starts
bool IsBlank(BKTextureList* textureList, s32 texture) {
    const u8* data = textureList_getDataPtr(textureList);
    const s32 start = textureList_getTextureInfo(textureList, texture)->offset;
    s32 end = textureList->size - (s32)(data - (const u8*)textureList);
    for (s32 i = 0; i < textureList->count; i++) {
        const s32 next = textureList_getTextureInfo(textureList, i)->offset;
        if (next > start && next < end) {
            end = next;
        }
    }
    return std::all_of(data + start, data + end, [](u8 b) { return b == 0; });
}

// A texture pack's alt copy still comes first
bool ServeBaseFile(Ship::Archive& base, const std::string& path) {
    auto file = base.LoadFile(path);
    if (file == nullptr) {
        return false;
    }
    auto resourceManager = Ship::Context::GetRawInstance()->GetResourceManager();
    auto resource = resourceManager->GetResourceLoader()->LoadResource(path, file);
    if (resource == nullptr) {
        return false;
    }
    resourceManager->CacheExternalResource(path, resource);
    return true;
}

// The Corrupted Jiggies leaves these blank and copies them in at load
void ServeBaseTextures(BKTextureList* textureList, const std::string& model) {
    const std::string basePath = Lighthouse::BaseArchivePath();
    // A local, since a range-for over *GetArchives() frees the list before the loop runs
    auto archives = Ship::Context::GetRawInstance()->GetResourceManager()->GetArchiveManager()->GetArchives();
    auto base = std::find_if(archives->begin(), archives->end(),
                             [&](const auto& archive) { return archive->GetPath() == basePath; });
    if (base == archives->end()) {
        SPDLOG_WARN("[NoteDoorNumbers] No base archive at '{}'", basePath);
        return;
    }
    for (s32 texture = 0; texture < textureList->count; texture++) {
        if (!IsBlank(textureList, texture)) {
            continue;
        }
        const std::string path = model + "_tex_" + std::to_string(texture);
        if (!ServeBaseFile(**base, path)) {
            SPDLOG_WARN("[NoteDoorNumbers] No base copy of {}", path);
        }
        ServeBaseFile(**base, path + "_TLUT");
    }
}

std::shared_ptr<Fast::Texture> UpsideDown(const Fast::Texture& texture, const std::string& path) {
    auto initData = std::make_shared<Ship::ResourceInitData>();
    initData->Path = path;
    auto flipped = std::make_shared<Fast::Texture>(initData);
    flipped->Type = texture.Type;
    flipped->Width = texture.Width;
    flipped->Height = texture.Height;
    flipped->Flags = texture.Flags;
    flipped->HByteScale = texture.HByteScale;
    flipped->VPixelScale = texture.VPixelScale;
    flipped->ImageDataSize = texture.ImageDataSize;
    flipped->mImageBuffer = std::make_shared<std::vector<char>>(texture.ImageDataSize);
    flipped->ImageData = (uint8_t*)flipped->mImageBuffer->data();
    const size_t texels = texture.ImageDataSize / sizeof(u32);
    for (size_t i = 0; i < texels; i++) {
        std::memcpy(flipped->ImageData + i * sizeof(u32), texture.ImageData + (texels - 1 - i) * sizeof(u32),
                    sizeof(u32));
    }
    return flipped;
}

// The '6' upside down, at "<model>_nine", and from a texture pack's '6' at its alt path
const char* ServeNine(const std::string& sixPath) {
    const std::string ninePath = sixPath.substr(0, sixPath.rfind("_tex_")) + "_nine";
    auto resourceManager = Ship::Context::GetRawInstance()->GetResourceManager();
    for (const std::string& prefix : { std::string(), Ship::IResource::gAltAssetPrefix }) {
        if (!prefix.empty() && !resourceManager->GetArchiveManager()->HasFile(prefix + sixPath)) {
            continue;
        }
        auto six = std::static_pointer_cast<Fast::Texture>(resourceManager->LoadResource(prefix + sixPath, true));
        if (six != nullptr && six->ImageData != nullptr && six->Type == Fast::TextureType::RGBA32bpp) {
            resourceManager->CacheExternalResource(prefix + ninePath, UpsideDown(*six, prefix + ninePath));
        }
    }
    return InternAltPath("__OTR__" + ninePath);
}

// Digits draw by path, since a texture pack can replace them
bool FindDigitImages(BKGfxList* gfxList, BKTextureList* textureList) {
    uintptr_t byTexture[12] = {};
    for (u32 i = 0; i < gfxList->size; i++) {
        if (GfxOpcode(gfxList->list[i]) != 0xFD) {
            continue;
        }
        const uintptr_t image = gfxList->list[i].words.w1;
        const int texture = Factories::ModelTextureIndex(image);
        if (texture >= 0 && texture < 12) {
            byTexture[texture] = image;
        }
    }
    for (s32 digit = 0; digit < 9; digit++) {
        sDigitImages[digit] = byTexture[kDigitTexture[digit]];
        if (sDigitImages[digit] == 0) {
            return false;
        }
    }
    const std::string sixPath = (const char*)byTexture[kSixTexture] + std::strlen("__OTR__");
    ServeBaseTextures(textureList, sixPath.substr(0, sixPath.rfind("_tex_")));
    sDigitImages[9] = (uintptr_t)ServeNine(sixPath);
    return true;
}

void BuildNoteDoorNumberList(Gfx* out, const Gfx* model, u32 cost) {
    u32 digits = 0;
    u32 rest = cost;
    do {
        digits++;
        rest /= 10;
    } while (rest != 0);

    const u32 ones = cost % 10;
    const u32 tens = cost / 10 % 10;
    const u32 hundreds = cost / 100 % 10;
    if (digits == 1) {
        // The three-digit template up to its first quad
        memcpy(out, &model[kThreeDigitList], (kDigitVertexCmd + 2) * sizeof(Gfx));
        out[kDigitVertexCmd].words.w1 -= 4 * sizeof(Vtx); // the lone-digit quad, vertices 116-119
        gSPEndDisplayList(&out[kDigitVertexCmd + 2]);
        out[kDigitImageCmd[0]].words.w1 = sDigitImages[ones];
    } else if (digits == 2) {
        memcpy(out, &model[kTwoDigitList], kTwoDigitLength * sizeof(Gfx));
        out[kDigitImageCmd[0]].words.w1 = sDigitImages[tens];
        out[kDigitImageCmd[1]].words.w1 = sDigitImages[ones];
    } else {
        // Four digits keep the last three
        memcpy(out, &model[kThreeDigitList], kThreeDigitLength * sizeof(Gfx));
        out[kDigitImageCmd[0]].words.w1 = sDigitImages[hundreds];
        out[kDigitImageCmd[1]].words.w1 = sDigitImages[tens];
        out[kDigitImageCmd[2]].words.w1 = sDigitImages[ones];
    }
}

// The shared vertex list gets the composed digit positions once per load of the model.
// Fixed layouts, not centered: one digit uses 116-119 (a copy of 124-127, moved), three digits get new X and S on
// 124-131, two digits keep door 0's quads.
void LayOutNoteDoorDigits(BKVertexList* vertexList) {
    Vtx* v = vertexList->vertices;
    if (v[116].v.ob[0] == 182.0f && v[124].v.ob[0] == 158.0f) {
        return;
    }
    memcpy(&v[116], &v[124], 4 * sizeof(Vtx));
    v[116].v.ob[0] = 182.0f;
    v[117].v.ob[0] = 182.0f;
    v[117].v.ob[1] = 168.0f;
    v[118].v.ob[0] = 46.0f;
    v[118].v.ob[1] = 168.0f;
    v[119].v.ob[0] = 46.0f;
    v[124].v.ob[0] = v[125].v.ob[0] = 158.0f;
    v[124].v.tc[0] = v[125].v.tc[0] = 0x800;
    v[126].v.ob[0] = v[127].v.ob[0] = 64.0f;
    v[126].v.tc[0] = v[127].v.tc[0] = 0;
    v[128].v.ob[0] = v[129].v.ob[0] = 248.0f;
    v[128].v.tc[0] = v[129].v.tc[0] = 0x800;
    v[130].v.ob[0] = v[131].v.ob[0] = 152.0f;
    v[130].v.tc[0] = v[131].v.tc[0] = 0;
}

BKGfxList* ComposeNoteDoors(BKModelBin* bin) {
    if (bin == nullptr || sNoteDoorsUnmatched) {
        return nullptr;
    }
    BKGfxList* gfxList = modelbin_getGfxList(bin);
    BKVertexList* vertexList = modelbin_getVtxList(bin);
    if (!sNoteDoorsComposed) {
        BKTextureList* textureList = modelbin_getTextureList(bin);
        if (!NoteDoorModelMatches(gfxList, vertexList, textureList) || !FindDigitImages(gfxList, textureList)) {
            sNoteDoorsUnmatched = true;
            return nullptr;
        }
        // +1 for the G_ENDDL the model factory appends; u64 storage keeps the copy's Gfx 8-byte aligned
        const size_t bytes = sizeof(BKGfxList) + (gfxList->size + 1) * sizeof(Gfx);
        sComposedNoteDoorList.assign((bytes + sizeof(u64) - 1) / sizeof(u64), 0);
        BKGfxList* composed = (BKGfxList*)sComposedNoteDoorList.data();
        memcpy(composed, gfxList, bytes);
        // Each door's list becomes a call to its composed number and an end; the geo selectors don't change
        for (s32 door = 0; door < kNoteDoorCount; door++) {
            BuildNoteDoorNumberList(sNoteDoorNumberLists[door], gfxList->list, (u16)NoteDoorNumbers_GetCost(door));
            gSPDisplayList(&composed->list[kNoteDoorNumberList[door]], sNoteDoorNumberLists[door]);
            gSPEndDisplayList(&composed->list[kNoteDoorNumberList[door] + 1]);
        }
        sNoteDoorsComposed = true;
    }
    LayOutNoteDoorDigits(vertexList);
    return (BKGfxList*)sComposedNoteDoorList.data();
}

void DrawComposedNoteDoor(IEvent* event) {
    ActorMarker* marker = ((OnActorDrawBegin*)event)->actor->marker;
    BKModelBin* bin = (BKModelBin*)assetcache_get((enum asset_e)marker->modelId);
    BKGfxList* composed = ComposeNoteDoors(bin);
    assetcache_release(bin);
    if (composed != nullptr) {
        modelRender_setDisplayList(composed);
    }
}

void ApplyNoteDoorNumbers() {
    // Doors open at the hack's costs
    COND_VB_SHOULD(VB_NOTEDOOR_ENOUGH_NOTES, EVENT_PRIORITY_NORMAL, RomhackConfig_IsActive() || sCostCount > 0, {
        Actor* door = va_arg(args, Actor*);
        *should = itemscore_noteScores_getTotal() >= NoteDoorNumbers_GetCost(door->actorTypeSpecificField - 1);
    });

    // Hide the baked number mesh on doors the hack retunes, unless the composer replaced it
    COND_VB_SHOULD(VB_NOTEDOOR_DRAW_NUMBER, EVENT_PRIORITY_NORMAL, RomhackConfig_IsActive() || sCostCount > 0, {
        Actor* door = va_arg(args, Actor*);
        if (!sNoteDoorsComposed && door->actorTypeSpecificField >= 1 &&
            (door->actorTypeSpecificField - 1 < sCostCount ||
             RomhackConfig_GetNoteDoor(door->actorTypeSpecificField - 1) >= 0)) {
            *should = false;
        }
    });

    // Draw the substitute mesh, cleared after a skipped draw so it can't reach the next model
    COND_ID_HOOK(OnActorDrawBegin, ACTOR_203_NOTE_DOOR, EVENT_PRIORITY_NORMAL, sComposeNoteDoors || sCostCount > 0,
                 DrawComposedNoteDoor);
    COND_ID_HOOK(OnActorDrawEnd, ACTOR_203_NOTE_DOOR, EVENT_PRIORITY_NORMAL, sComposeNoteDoors || sCostCount > 0,
                 [](IEvent*) { modelRender_setDisplayList(nullptr); });
}

RegisterShipInitFunc noteDoorNumberInit(ApplyNoteDoorNumbers, { "BOOT" });

} // namespace

extern "C" void NoteDoorNumbers_EnableComposer(void) {
    sComposeNoteDoors = true;
    ApplyNoteDoorNumbers();
}

extern "C" void NoteDoorNumbers_SetCosts(const int16_t* costs, int count) {
    sCostCount = std::clamp(count, 0, kNoteDoorCount);
    std::copy(costs, costs + sCostCount, sCosts);
    sNoteDoorsComposed = false;
    ApplyNoteDoorNumbers();
}
