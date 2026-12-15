#include <libultraship/bridge.h>
#include <algorithm>
#include <cstring>
#include <string>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Resource/Importers/ModelFactory.h"
#include "port/ResourceHelpers.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/model.h"

extern ActorInfo chMolehill;
}

namespace {

// -------------------------------------------------------------------- Models

// In the hack's code, copied into models
constexpr u32 kDanceJiggyCommands = 0x8072E680; // three commands, N64 words
constexpr u32 kDanceJiggyTexture = 0x8072E698;  // a CI4 32x32's palette, then its pixels
constexpr u32 kPodiumPalette = 0x8072E8B8;
constexpr u32 kPaletteBytes = 0x20;
constexpr u32 kPixelBytes = 0x200;
constexpr s32 kDanceJiggyCommandCount = 3;
constexpr enum asset_e kBetaJiggyPodium = (enum asset_e)0x538;

bool CorruptedJiggies_ReplaceTexture0(BKModelBin* bin, const u8* palette, const u8* pixels) {
    if (bin->texture_list_offset == 0 || bin->gfx_list_offset == 0) {
        return false;
    }
    BKTextureList* textureList = modelbin_getTextureList(bin);
    if (textureList->count < 1) {
        return false;
    }
    BKTextureInfo* texture = textureList_getTextureInfo(textureList, 0);
    if ((u32)textureInfo_getPaletteSize(texture) != kPaletteBytes ||
        (pixels != nullptr && (u32)textureInfo_getTextureSize(texture) != kPaletteBytes + kPixelBytes)) {
        return false;
    }
    BKGfxList* gfxList = modelbin_getGfxList(bin);
    for (u32 i = 0; i < gfxList->size; i++) {
        Gfx& cmd = gfxList->list[i];
        bool isPalette = false;
        if ((u8)(cmd.words.w0 >> 24) != 0xFD || Factories::ModelTextureIndex(cmd.words.w1, &isPalette) != 0) {
            continue;
        }
        if (isPalette) {
            cmd.words.w1 = (uintptr_t)palette;
        } else if (pixels != nullptr) {
            cmd.words.w1 = (uintptr_t)pixels;
        }
    }
    u8* data = textureList_getDataPtr(textureList) + texture->offset;
    std::memcpy(data, palette, kPaletteBytes);
    if (pixels != nullptr) {
        std::memcpy(data + kPaletteBytes, pixels, kPixelBytes);
    }
    return true;
}

void CorruptedJiggies_PatchDanceJiggy(BKModelBin* bin) {
    const u8* commands = RomhackConfig_GetCustomCode(kDanceJiggyCommands, kDanceJiggyCommandCount * 8);
    const u8* texture = RomhackConfig_GetCustomCode(kDanceJiggyTexture, kPaletteBytes + kPixelBytes);
    BKGfxList* gfxList = modelbin_getGfxList(bin);
    if (commands == nullptr || texture == nullptr || gfxList->size < kDanceJiggyCommandCount ||
        !CorruptedJiggies_ReplaceTexture0(bin, texture, texture + kPaletteBytes)) {
        return;
    }
    for (s32 i = 0; i < kDanceJiggyCommandCount; i++) {
        const u8* words = commands + 8 * i;
        gfxList->list[i].words.w0 = ((u32)words[0] << 24) | (words[1] << 16) | (words[2] << 8) | words[3];
        gfxList->list[i].words.w1 = ((u32)words[4] << 24) | (words[5] << 16) | (words[6] << 8) | words[7];
    }
}

void CorruptedJiggies_EnableModels() {
    chMolehill.modelId = CorruptedJiggies_Asset(0x1619);

    REGISTER_LISTENER(OnModelDrawLoad, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnModelDrawLoad*)event;
        if (*ev->modelBin == nullptr && ev->modelId == ASSET_52C_MODEL_GRUBLIN_HOOD) {
            *ev->modelBin = assetcache_get(CorruptedJiggies_Asset(0x1641));
        }
    });

    REGISTER_LISTENER(OnModelBinBuilt, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnModelBinBuilt*)event;
        BKModelBin* bin = (BKModelBin*)ev->bin;
        const auto built = [ev](enum asset_e asset) {
            std::string path = ResourceHelpers_GetActiveAssetPath(asset);
            std::replace(path.begin(), path.end(), '\\', '/');
            return path == ev->path;
        };
        if (built(ASSET_35E_MODEL_JIGSAW_DANCE)) {
            CorruptedJiggies_PatchDanceJiggy(bin);
        } else if (built(ASSET_48B_MODEL_JIGGY_PODIUM) || built(kBetaJiggyPodium)) {
            if (const u8* palette = RomhackConfig_GetCustomCode(kPodiumPalette, kPaletteBytes)) {
                CorruptedJiggies_ReplaceTexture0(bin, palette, nullptr);
            }
        }
    });
}

} // namespace

// -------------------------------------------------------- Patch registration

void RegisterCorruptedJiggiesPatches() {
    CorruptedJiggies_EnableModels();
    CorruptedJiggies_EnableGreycliffBay();
    CorruptedJiggies_EnableHubbLands();
    CorruptedJiggies_EnableFlags();
    CorruptedJiggies_EnableActorHooks();
    CorruptedJiggies_EnableGruntysEvilInc();
    CorruptedJiggies_EnableScripts();
    CorruptedJiggies_EnableFactoryHouses();
    CorruptedJiggies_EnableSwitchPuzzle();
    CorruptedJiggies_EnableMagicCarpets();
    CorruptedJiggies_EnableMustyRatSwamp();
    CorruptedJiggies_EnableSignConveyor();
    CorruptedJiggies_EnableSignEscalators();
    CorruptedJiggies_EnableExitPadConveyor();
    CorruptedJiggies_EnableDecorActors();
    CorruptedJiggies_EnableJigsawPictures();
    CorruptedJiggies_EnableMapBanner();
    CorruptedJiggies_EnableMoneybags();
    CorruptedJiggies_EnableAvalarMoneybags();
    CorruptedJiggies_EnableAvalarOrbs();
    CorruptedJiggies_EnableAvalarSwitches();
    CorruptedJiggies_EnableAvalarTower();
    CorruptedJiggies_EnableAvalarGateAndNpc();
    CorruptedJiggies_EnableSpiralPortal();
    CorruptedJiggies_EnableBottles();
    CorruptedJiggies_EnableHabuForestSwitchGate();
    CorruptedJiggies_EnableHabuForest();
    CorruptedJiggies_EnableDampesGraveyard();
    CorruptedJiggies_EnableSaveData();
    CorruptedJiggies_EnableStopNSwop();
    CorruptedJiggies_EnableFileSelect();
    CorruptedJiggies_EnableWorldFlow();
    CorruptedJiggies_EnableMusic();
    CorruptedJiggies_EnableCollectibles();
    CorruptedJiggies_EnablePauseTotals();
    CorruptedJiggies_EnableDialogs();
    CorruptedJiggies_EnablePlayerCamera();
    CorruptedJiggies_EnableStinger();
    CorruptedJiggies_EnableGoldmineCanyon();
    CorruptedJiggies_EnableRenderFx();
    CorruptedJiggies_EnableNpcTalk();
}
