/*
 *  Shuffled world entrances and puzzles. Signs and puzzle pictures are
 *  swapped to match what's behind each door.
 *
 *  Gobi's Valley's picture is 4bpp and the rest are 8bpp. A swap between the
 *  two uses an RGBA copy.
 *
 *  D_80367698 is the exit Banjo returns to after a door's cutscene.
 */

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include <fast/resource/type/Texture.h>
#include <ship/Context.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/archive/ArchiveManager.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Rando.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/Resource/Alt/AltPathPool.h"
#include "port/Resource/Importers/ModelFactory.h"
#include "port/ResourceHelpers.h"
#include "port/ShipInit.hpp"

#include "functions.h"

extern "C" {
#include "core2/map/mapModel.h"
#include "core2/model.h"

extern MapModelDescription sMapModelDescriptions[];
extern s32 D_80367698;
}

namespace Rando {
constexpr s32 kPictureTiles = 20;
constexpr u8 kSetTextureImage = 0xFD;

struct Door {
    enum map_e pictureMap;
    s32 pictureExit;
    u8 pictureTiles[kPictureTiles];
};

// clang-format off
static const Door kDoors[RANDO_WORLDS] = {
    { MAP_69_GL_MM_LOBBY, 0xA,
      { 0x33, 0x32, 0x31, 0x30, 0x2C, 0x2D, 0x2E, 0x2F, 0x2B, 0x2A, 0x29, 0x28, 0x24, 0x25, 0x26, 0x27,
        0x43, 0x44, 0x45, 0x46 } },
    { MAP_6A_GL_TTC_AND_CC_PUZZLE, 0xB,
      { 0x50, 0x4F, 0x4E, 0x4D, 0x49, 0x4A, 0x4B, 0x4C, 0x48, 0x47, 0x46, 0x45, 0x41, 0x42, 0x43, 0x44,
        0x29, 0x2A, 0x2B, 0x2C } },
    { MAP_6A_GL_TTC_AND_CC_PUZZLE, 0xA,
      { 0x40, 0x3F, 0x3E, 0x3D, 0x39, 0x3A, 0x3B, 0x3C, 0x38, 0x37, 0x36, 0x35, 0x31, 0x32, 0x33, 0x34,
        0x2D, 0x2E, 0x2F, 0x30 } },
    { MAP_70_GL_CC_LOBBY, 0xB,
      { 0x37, 0x36, 0x35, 0x34, 0x30, 0x31, 0x32, 0x33, 0x2F, 0x2E, 0x2D, 0x2C, 0x28, 0x29, 0x2A, 0x2B,
        0x24, 0x25, 0x26, 0x27 } },
    { MAP_72_GL_BGS_LOBBY, 0xA,
      { 0x3C, 0x3B, 0x3A, 0x39, 0x35, 0x36, 0x37, 0x38, 0x34, 0x33, 0x32, 0x31, 0x2D, 0x2E, 0x2F, 0x30,
        0x29, 0x2A, 0x2B, 0x2C } },
    { MAP_74_GL_GV_PUZZLE, 0xA,
      { 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13,
        0x16, 0x1C, 0x21, 0x23 } },
    { MAP_78_GL_RBB_AND_MMM_PUZZLE, 0x6,
      { 0x3E, 0x3D, 0x3C, 0x3B, 0x37, 0x38, 0x39, 0x3A, 0x36, 0x35, 0x34, 0x33, 0x2F, 0x30, 0x31, 0x32,
        0x2B, 0x2C, 0x2D, 0x2E } },
    { MAP_78_GL_RBB_AND_MMM_PUZZLE, 0x5,
      { 0x4F, 0x4E, 0x4D, 0x4C, 0x48, 0x49, 0x4A, 0x4B, 0x47, 0x46, 0x45, 0x44, 0x40, 0x41, 0x42, 0x43,
        0x27, 0x28, 0x29, 0x2A } },
    { MAP_6B_GL_180_NOTE_DOOR, 0xB,
      { 0x39, 0x38, 0x37, 0x36, 0x3F, 0x40, 0x41, 0x35, 0x3E, 0x3D, 0x33, 0x32, 0x3A, 0x3B, 0x3C, 0x31,
        0x01, 0x0A, 0x0F, 0x2C } },
};
// clang-format on

static s32 sSignWorld;

static int32_t GetDoorOpenedBy(int32_t puzzle) {
    const int8_t* puzzles = SaveData()->worldPuzzles;
    return (int32_t)(std::find(puzzles, puzzles + RANDO_WORLDS, puzzle) - puzzles);
}

static void SwapDestination(int32_t* map, int32_t* exit) {
    for (int32_t door = 0; door < RANDO_WORLDS; door++) {
        const StaticData::RandoStaticWorld& entrance = StaticData::Worlds[door];
        const StaticData::RandoStaticWorld& world = StaticData::Worlds[SaveData()->worldEntrances[door]];
        if (gsworld_getMap() == entrance.lobbyMap && *map == entrance.entranceMap && *exit == entrance.entranceExit) {
            *map = world.entranceMap;
            *exit = world.entranceExit;
            return;
        }
        if (level_get() == world.levelId && *map == world.lobbyMap && *exit == world.lobbyExit) {
            *map = entrance.lobbyMap;
            *exit = entrance.lobbyExit;
            return;
        }
    }
}

static void ReturnToPicture(int32_t sceneMap) {
    for (int32_t door = 0; door < RANDO_WORLDS; door++) {
        const Door& picture = kDoors[SaveData()->worldPuzzles[door]];
        if (sceneMap == StaticData::Worlds[door].lobbyMap && gsworld_getMap() == picture.pictureMap &&
            D_80367698 == kDoors[door].pictureExit) {
            D_80367698 = picture.pictureExit;
            return;
        }
    }
}

static std::string GetModelPath(enum map_e map) {
    const MapModelDescription* model = sMapModelDescriptions;
    while (model->map_id != map) {
        model++;
    }
    std::string path = ResourceHelpers_GetActiveAssetPath(model->opa_model_id);
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

static std::shared_ptr<Fast::Texture> LoadTexture(const std::string& path) {
    auto resourceManager = Ship::Context::GetRawInstance()->GetResourceManager();
    return std::static_pointer_cast<Fast::Texture>(resourceManager->LoadResource(path, true));
}

static std::shared_ptr<Fast::Texture> MakeFullColor(const Fast::Texture& tile, const Fast::Texture& palette,
                                                    const std::string& path) {
    const size_t texels = (size_t)tile.Width * tile.Height;
    const bool isNibble = tile.Type == Fast::TextureType::Palette4bpp;
    auto initData = std::make_shared<Ship::ResourceInitData>();
    initData->Path = path;
    auto texture = std::make_shared<Fast::Texture>(initData);
    texture->Type = Fast::TextureType::RGBA32bpp;
    texture->Width = tile.Width;
    texture->Height = tile.Height;
    texture->Flags = TEX_FLAG_LOAD_AS_IMG;
    texture->ImageDataSize = (uint32_t)(texels * 4);
    texture->mImageBuffer = std::make_shared<std::vector<char>>(texture->ImageDataSize);
    texture->ImageData = (uint8_t*)texture->mImageBuffer->data();
    for (size_t i = 0; i < texels; i++) {
        const uint8_t index = isNibble ? tile.ImageData[i / 2] >> (i % 2 == 0 ? 4 : 0) & 0xF : tile.ImageData[i];
        const uint16_t color = (uint16_t)(palette.ImageData[index * 2] << 8 | palette.ImageData[index * 2 + 1]);
        for (int32_t channel = 0; channel < 3; channel++) {
            texture->ImageData[i * 4 + channel] = (uint8_t)((color >> (11 - channel * 5) & 0x1F) * 255 / 31);
        }
        texture->ImageData[i * 4 + 3] = (color & 1) != 0 ? 255 : 0;
    }
    return texture;
}

static std::string ServeFullColor(const std::string& tilePath) {
    const std::string path = tilePath + "_rgba";
    auto resourceManager = Ship::Context::GetRawInstance()->GetResourceManager();
    if (resourceManager->GetCachedResource(path, true) != nullptr) {
        return path;
    }
    const auto texture = MakeFullColor(*LoadTexture(tilePath), *LoadTexture(tilePath + "_TLUT"), path);
    resourceManager->CacheExternalResource(path, texture);
    const std::string altPrefix = Ship::IResource::gAltAssetPrefix;
    if (resourceManager->GetArchiveManager()->HasFile(altPrefix + tilePath)) {
        resourceManager->CacheExternalResource(altPrefix + path, LoadTexture(altPrefix + tilePath));
    }
    return path;
}

static void PaintTile(Gfx& command, const std::string& path) {
    bool isPalette = false;
    const int texture = Factories::ModelTextureIndex(command.words.w1, &isPalette);
    for (int32_t puzzle = 0; puzzle < RANDO_WORLDS; puzzle++) {
        const Door& podium = kDoors[puzzle];
        const auto tile = std::find(std::begin(podium.pictureTiles), std::end(podium.pictureTiles), texture);
        if (tile == std::end(podium.pictureTiles) || GetModelPath(podium.pictureMap) != path) {
            continue;
        }
        const Door& shown = kDoors[SaveData()->worldEntrances[GetDoorOpenedBy(puzzle)]];
        const std::string shownTile = GetModelPath(shown.pictureMap) + "_tex_" +
                                      std::to_string(shown.pictureTiles[tile - std::begin(podium.pictureTiles)]);
        if (LoadTexture(path + "_tex_" + std::to_string(texture))->Type == LoadTexture(shownTile)->Type) {
            command.words.w1 = (uintptr_t)InternAltPath("__OTR__" + shownTile + (isPalette ? "_TLUT" : ""));
        } else if (!isPalette) {
            command.words.w1 = (uintptr_t)InternAltPath("__OTR__" + ServeFullColor(shownTile));
        }
        return;
    }
}

static void PaintPictures(const std::string& path, BKModelBin* model) {
    if (std::none_of(std::begin(kDoors), std::end(kDoors),
                     [&](const Door& door) { return GetModelPath(door.pictureMap) == path; })) {
        return;
    }
    BKGfxList* gfxList = modelbin_getGfxList(model);
    for (u32 i = 0; i < gfxList->size; i++) {
        if ((u8)(gfxList->list[i].words.w0 >> 24) == kSetTextureImage) {
            PaintTile(gfxList->list[i], path);
        }
    }
}

static void RegisterWorlds_Init() {
    const bool hasEntrances = IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_WORLD_ENTRANCES];
    const bool hasPuzzles = IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_WORLD_PUZZLES];

    COND_HOOK(OnMapChangeRequest, EVENT_PRIORITY_NORMAL, hasEntrances, [](IEvent* event) {
        auto* ev = (OnMapChangeRequest*)event;
        SwapDestination(ev->map, ev->exit);
    });

    COND_ID_HOOK(OnActorDrawBegin, ACTOR_2E3_LEVEL_ENTRY_SIGNS, EVENT_PRIORITY_NORMAL, hasEntrances, [](IEvent* event) {
        Actor* sign = ((OnActorDrawBegin*)event)->actor;
        sSignWorld = sign->actorTypeSpecificField;
        if (sSignWorld >= 1 && sSignWorld <= RANDO_WORLDS) {
            sign->actorTypeSpecificField = SaveData()->worldEntrances[sSignWorld - 1] + 1;
        }
    });

    COND_ID_HOOK(OnActorDrawEnd, ACTOR_2E3_LEVEL_ENTRY_SIGNS, EVENT_PRIORITY_NORMAL, hasEntrances,
                 [](IEvent* event) { ((OnActorDrawEnd*)event)->actor->actorTypeSpecificField = sSignWorld; });

    COND_VB_SHOULD(VB_PICTURE_OPEN_LEVELDOOR, EVENT_PRIORITY_NORMAL, hasPuzzles, {
        if (*should) {
            const s32 puzzle = va_arg(args, Actor*)->actorTypeSpecificField - 1;
            levelSpecificFlags_set(LEVEL_FLAG_1C_MM_OPEN + GetDoorOpenedBy(puzzle), true);
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_LEVELDOOR_OPEN_FROM_PICTURE, EVENT_PRIORITY_NORMAL, hasPuzzles, {
        const int32_t door = StaticData::GetWorldByDoor(va_arg(args, Actor*)->modelCacheIndex);
        if (*should && door < RANDO_WORLDS) {
            if (jigsawPicture_isJigsawPictureComplete(SaveData()->worldPuzzles[door] + 1)) {
                fileProgressFlag_set((enum file_progress_e)(FILEPROG_31_MM_OPEN + door), true);
            }
            *should = false;
        }
    });

    COND_HOOK(OnCutsceneWarp, EVENT_PRIORITY_NORMAL, hasPuzzles, [](IEvent* event) {
        auto* ev = (OnCutsceneWarp*)event;
        if (ev->progressFlag == 0) {
            ReturnToPicture(ev->map);
        }
    });

    COND_HOOK(OnModelBinBuilt, EVENT_PRIORITY_NORMAL, hasEntrances || hasPuzzles, [](IEvent* event) {
        auto* ev = (OnModelBinBuilt*)event;
        PaintPictures(ev->path, (BKModelBin*)ev->bin);
    });
}

static RegisterShipInitFunc initFunc(RegisterWorlds_Init, { "IS_RANDO" });

} // namespace Rando
