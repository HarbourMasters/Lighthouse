#include <libultraship/bridge.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <unordered_map>

#include "port/Enhancements/Backports/TooieJiggyDance.h"
#include "port/Enhancements/Cutscenes/CutsceneSkips.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Resource/Importers/ModelFactory.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Romhack/Shared/HackShared.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "macros.h"
#include "actor.h"
#include "core1/midichannel.h"
#include "core2/modelRender.h"
#include "core2/timedfunc.h"
#include "MM/ch/hut.h"

extern s32 D_803726F0[2];
extern ActorInfo D_80394C70; // the {MARKER_29A_FF_PRIZE, 0x3C6, 0x34C} prize

typedef struct {
    s16 map_id;
    s16 track_id;
    s16 secondary_track_id;
    s16 flags;
} MapMusicInfo;
extern MapMusicInfo sCore2_9B650MapMusicList[];
}

namespace {

// ------------------------------------------------------------ Shared by both

constexpr s16 kSnackerBay[][2] = { { 3600, 3500 }, { -300, 4500 }, { -2900, -2200 }, { -450, -3900 } };

bool Gruntylvania_InSnackerBay(const f32* position) {
    // The hack tests the position truncated to s16
    const s16 x = (s16)(s32)position[0];
    const s16 z = (s16)(s32)position[2];
    bool inside = false;
    for (s32 i = 0, j = ARRAY_COUNT(kSnackerBay) - 1; i < ARRAY_COUNT(kSnackerBay); j = i++) {
        const f32 xi = kSnackerBay[i][0], zi = kSnackerBay[i][1];
        const f32 xj = kSnackerBay[j][0], zj = kSnackerBay[j][1];
        if ((zi > z) != (zj > z) && x < xi + (xj - xi) * (z - zi) / (zj - zi)) {
            inside = !inside;
        }
    }
    return inside;
}

// Snacker attacks only inside the bay, between y -1000 and 120
void Gruntylvania_EnableSnackerZone() {
    REGISTER_VB_SHOULD(VB_SNACKER_TTC_ZONE, EVENT_PRIORITY_NORMAL, {
        const f32* position = va_arg(args, f32*);
        *should = position[1] >= -1000.0f && position[1] <= 120.0f && Gruntylvania_InSnackerBay(position);
    });
}

void Gruntylvania_EnableCommon() {
    Gruntylvania_EnableSnackerZone();
    TooieJiggyDance_ForceEnable();
    // Sparkle projectiles use asset 0x70F instead of the yellow sparkle
    D_803726F0[0] = -1;
    HackShared_EnableForceAbilitiesUsed(kAllUsedAbilities);
    HackShared_EnableFileSelectGameOver();
    HackShared_EnableVoidOutKeepsLevel();
    HackShared_EnablePodiumCheck();
    CluckerCutscene_ForceSkip();
}

// ------------------------------------------------------ Snacker's Coral Bay

constexpr int kSnackerSuppressedDialogs[] = { 0xF74, 0xF75, 0xF76, 0xF77 };

constexpr int kSnackerFullChanMaskMaps[] = { MAP_7_TTC_TREASURE_TROVE_COVE, MAP_71_GL_STATUE_ROOM };

// ------------------------------------------------------------- Gruntylvania

constexpr enum jiggy_e kGalleryJiggy = (enum jiggy_e)3;

constexpr int kGruntylvaniaSuppressedDialogs[] = {
    ASSET_D96_DIALOG_BEEHIVE_MEET,
    ASSET_D97_DIALOG_JINJO_MEET_YELLOW,
    ASSET_D98_DIALOG_JINJO_MEET_BLUE,
    ASSET_D99_DIALOG_JINJO_MEET_GREEN,
    ASSET_D9A_DIALOG_JINJO_MEET_PINK,
    ASSET_D9B_DIALOG_JINJO_MEET_ORANGE,
    0xF74,
    0xF75,
    0xF76,
    0xF77,
};

constexpr SpawnRewrite kGruntylvaniaSpawnRewrites[] = {
    { ACTOR_F_CHIMPY, 0, 0x400, 0x8000 },
    // ACTOR_FLAG_UNKNOWN_2 and _19 keep leaf boats out of the map savestate
    { ACTOR_F1_LEAF_BOAT, 0, 0x400 | ACTOR_FLAG_UNKNOWN_2 | ACTOR_FLAG_UNKNOWN_19, 0x8000 },
    { ACTOR_340_XMAS_TREE_ICE, 0, 0x400, 0x8000 },
    { ACTOR_131_GOBI_2, 0x02, 0x40, 0 },
};

constexpr int kMask7FFFMaps[] = { 0x0D, 0x1A, 0x1B, 0x26, 0x2E, 0x2F, 0x6F };
constexpr int kMask3FFFMaps[] = { 0x02, 0x07, 0x0C, 0x15, 0x16, 0x22, 0x24, 0x27, 0x29,
                                  0x2A, 0x2B, 0x2C, 0x2D, 0x46, 0x53, 0x71, 0x7F };
constexpr AmbienceMasks kGruntylvaniaAmbience[] = {
    { kMask7FFFMaps, ARRAY_COUNT(kMask7FFFMaps), 0x7FFF, 0x8000 },
    { kMask3FFFMaps, ARRAY_COUNT(kMask3FFFMaps), 0x3FFF, 0xC000 },
};

constexpr int kMusicGroup15[] = { 0x15, 0x22, 0x27, 0x29, 0x46 };
constexpr int kMusicGroup02[] = { 0x02, 0x0C };
constexpr int kMusicGroup1B[] = { 0x1B, 0x6F, 0x1A };
constexpr int kMusicGroup2E[] = { 0x2E };
constexpr WarpMusicGroup kGruntylvaniaMusicGroups[] = {
    { kMusicGroup15, ARRAY_COUNT(kMusicGroup15) },
    { kMusicGroup02, ARRAY_COUNT(kMusicGroup02) },
    { kMusicGroup1B, ARRAY_COUNT(kMusicGroup1B) },
    { kMusicGroup2E, ARRAY_COUNT(kMusicGroup2E) },
};

// Every map applies the volumes VB_AMBIENCE_TRACK_VOLUMES sets
void Gruntylvania_AmbienceVolumes(s32*, s32*) {
    midichannel_func_8024AAB0();
    midichannel_func_8024A9EC(0);
}

bool sUpperTrack = false;
bool sFirstVolumesOfMap = true;

// On 0x1A the main track plays at the bottom and the second near the top; second tracks are silent elsewhere
void Gruntylvania_EnableTrackVolumes() {
    REGISTER_VB_SHOULD(VB_AMBIENCE_TRACK_VOLUMES, EVENT_PRIORITY_NORMAL, {
        const s32* playerPos = va_arg(args, s32*);
        s32* trackId = va_arg(args, s32*);
        // Music starts before the player is stable, so arriving at the top keeps the main track silent
        const bool first = sFirstVolumesOfMap;
        sFirstVolumesOfMap = false;
        *should = false;
        if (gsworld_getMap() != MAP_1A_GV_INSIDE_JINXY) {
            trackId[3] = 0;
            return;
        }
        if (playerPos[1] > -100 && (first || player_isStable())) {
            sUpperTrack = true;
        } else if (playerPos[1] <= -300) {
            sUpperTrack = false;
        }
        if (sUpperTrack) {
            trackId[2] = 0;
        } else {
            trackId[3] = 0;
        }
    });

    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        sUpperTrack = false;
        sFirstVolumesOfMap = true;
    });
}

// 0x1A loads its second track and starts without resetting other music
void Gruntylvania_EnableMusicRow() {
    REGISTER_LISTENER(OnGetMapMusicTrack, EVENT_PRIORITY_HIGH, [](IEvent* event) {
        auto* ev = (OnGetMapMusicTrack*)event;
        if (ev->map == MAP_1A_GV_INSIDE_JINXY && ev->secondary) {
            ev->result = COMUSIC_38_MOTZAND_BEATEN;
            event->Cancelled = true;
        }
    });
    for (MapMusicInfo* row = sCore2_9B650MapMusicList; row->map_id != 0; row++) {
        if (row->map_id == MAP_1A_GV_INSIDE_JINXY) {
            row->flags |= 1;
        }
    }
}

constexpr int kJiggyToMM[] = { 0x2E };
constexpr int kJiggyToMMM[] = { 0x20, 0x23 };
constexpr JiggyRelocation kGruntylvaniaJiggyRelocations[] = {
    { LEVEL_1_MUMBOS_MOUNTAIN, kJiggyToMM, ARRAY_COUNT(kJiggyToMM) },
    { LEVEL_A_MAD_MONSTER_MANSION, kJiggyToMMM, ARRAY_COUNT(kJiggyToMMM) },
};

constexpr s32 kWorldJiggies = 5;
constexpr s32 kHubJiggies = 8; // MMM
constexpr s32 kDialogAllKurkoins = 0xAD3;

void Gruntylvania_EnableJiggyTally() {
    HackShared_EnableJiggyRelocation(kGruntylvaniaJiggyRelocations);
    RomhackConfig_OverrideJiggiesPerWorld(kWorldJiggies);
    REGISTER_LISTENER(OnLevelItemMax, EVENT_PRIORITY_HIGH, [](IEvent* event) {
        auto* ev = (OnLevelItemMax*)event;
        if (ev->item == ITEM_E_JIGGY && ev->level == LEVEL_A_MAD_MONSTER_MANSION) {
            *ev->max = kHubJiggies;
        }
    });

    // The jig checks before the count goes up, the fanfare (NULL marker) after
    REGISTER_VB_SHOULD(VB_LAST_JIGGY_FANFARE, EVENT_PRIORITY_NORMAL, {
        ActorMarker* marker = va_arg(args, ActorMarker*);
        const s32 last = level_get() == LEVEL_A_MAD_MONSTER_MANSION ? kHubJiggies : kWorldJiggies;
        *should = item_getCount(ITEM_E_JIGGY) + (marker != NULL) == last;
        if (*should && marker == NULL && !gcdialog_hasCurrentTextId()) {
            gcdialog_showDialog(kDialogAllKurkoins, 0, NULL, NULL, NULL, NULL);
        }
    });
}

// The gallery jiggy opens the church's secret room, removes the chimney on 0x02 and reveals the Red X on 0x24
constexpr s32 kWarpChurchSecretRoom = 0x7E;
constexpr s32 kActorFpChimney = 0x3B0;

constexpr f32 kGalleryHintPos[3] = { -1880.0f, -950.0f, -2900.0f };
constexpr ProximityDialogPage kGalleryHint[] = {
    { { -1900.0f, -1000.0f, -2800.0f }, 200.0f, 0xA82, 0x8A, 0, 0x0001, -1, kGalleryHintPos, kGalleryJiggy },
};
constexpr ProximityDialogMap kGruntylvaniaDialogs[] = {
    { MAP_2_MM_MUMBOS_MOUNTAIN, kGalleryHint, ARRAY_COUNT(kGalleryHint), nullptr },
};

void Gruntylvania_EnableGalleryGates() {
    REGISTER_VB_SHOULD(VB_WARP_DISPATCH, EVENT_PRIORITY_NORMAL, {
        if (va_arg(args, int) == kWarpChurchSecretRoom && !jiggyscore_isCollected(kGalleryJiggy)) {
            *should = false;
        }
    });

    COND_ID_HOOK(ShouldActorUpdate, kActorFpChimney, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        auto* ev = (ShouldActorUpdate*)event;
        ev->actor->marker->propPtr->unk8_3 = !jiggyscore_isCollected(kGalleryJiggy);
        *ev->should = false;
    });
    COND_ID_HOOK(ShouldActorDraw, kActorFpChimney, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        if (jiggyscore_isCollected(kGalleryJiggy)) {
            *((ShouldActorDraw*)event)->should = false;
        }
    });

    COND_ID_HOOK(ShouldActorUpdate, ACTOR_55_RED_X, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        auto* ev = (ShouldActorUpdate*)event;
        ev->actor->marker->propPtr->unk8_3 = jiggyscore_isCollected(kGalleryJiggy);
        *ev->should = false;
    });
    COND_ID_HOOK(ShouldActorDraw, ACTOR_55_RED_X, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        if (!jiggyscore_isCollected(kGalleryJiggy)) {
            *((ShouldActorDraw*)event)->should = false;
        }
    });

    ProximityDialogs_Enable(kGruntylvaniaDialogs);
}

// Once per power-on, 5 s after the walrus reaches Banjo's idle or the swim drone
constexpr s32 kDialogWalrusJoke = 0xA12;
bool sWalrusJokeQueued = false;

void Gruntylvania_ShowWalrusJoke() {
    gcdialog_showDialog(kDialogWalrusJoke, 0, NULL, NULL, NULL, NULL);
}

void Gruntylvania_EnableWalrusJoke() {
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        const s32 state = bs_getState();
        if (sWalrusJokeQueued || player_getTransformation() != TRANSFORM_4_WALRUS ||
            (state != BS_1_IDLE && state != BS_77_SWIM_LOOKAT_DRONE) || gcdialog_hasCurrentTextId()) {
            return;
        }
        sWalrusJokeQueued = true;
        timedFunc_set_0(5.0f, Gruntylvania_ShowWalrusJoke);
    });
}

// Only START responds on the leaf-boat ride
void Gruntylvania_EnableLeafBoatRide() {
    REGISTER_LISTENER(OnControllerRead, EVENT_PRIORITY_HIGH, [](IEvent* event) {
        if (gsworld_getMap() != MAP_16_GV_RUBEES_CHAMBER || getGameMode() == GAME_MODE_4_PAUSED) {
            return;
        }
        auto* pad = static_cast<OSContPad*>(((OnControllerRead*)event)->pad);
        pad->button &= START_BUTTON;
        pad->stick_x = pad->stick_y = 0;
    });
}

// Up to three FF prizes rock and bob around a base 20 below their spawn
constexpr s32 kActorFfPrize = 0x3C6;
constexpr f32 kPrizePhaseWrap = 31.415926f; // 10 pi

struct PrizeBob {
    ActorMarker* marker;
    bool placed;
    f32 baseY;
    f32 baseYaw;
    f32 rockPhase;
    f32 bobPhase;
};
PrizeBob sPrizeBobs[3];
f32 sPrizeShadowScale;

f32 Gruntylvania_StepPhase(f32 phase, f32 step) {
    phase += step;
    return phase > kPrizePhaseWrap ? phase - kPrizePhaseWrap : phase;
}

void Gruntylvania_EnableActorTweaks() {
    // Smashed huts vanish
    COND_ID_HOOK(ShouldActorUpdate, ACTOR_9_MM_HUT, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        auto* ev = (ShouldActorUpdate*)event;
        if (ev->actor->state != HUT_STATE_0_INTACT) {
            marker_despawn(ev->actor->marker);
            *ev->should = false;
        }
    });

    sPrizeShadowScale = D_80394C70.shadow_scale;
    COND_ID_HOOK(OnActorTick, kActorFfPrize, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        Actor* actor = ((OnActorTick*)event)->actor;
        PrizeBob* bob = nullptr;
        for (PrizeBob& slot : sPrizeBobs) {
            if (slot.marker == nullptr) {
                slot.marker = actor->marker;
                if (!slot.placed) {
                    slot.placed = true;
                    slot.baseY = actor->position[1] - 20.0f;
                    slot.baseYaw = actor->yaw;
                }
            }
            if (slot.marker == actor->marker) {
                bob = &slot;
                break;
            }
        }
        if (bob == nullptr) {
            return;
        }
        bob->rockPhase = Gruntylvania_StepPhase(bob->rockPhase, 0.05f);
        bob->bobPhase = Gruntylvania_StepPhase(bob->bobPhase, 0.07f);
        const f32 height = sinf(bob->bobPhase);
        actor->yaw = bob->baseYaw + sinf(bob->rockPhase) * 15.0f;
        actor->position[1] = bob->baseY + height * 30.0f;
        D_80394C70.shadow_scale = sPrizeShadowScale - height * 0.31f;
    });
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        // A prize's base is only read once, since the map savestate keeps where it bobbed to
        for (PrizeBob& slot : sPrizeBobs) {
            slot.marker = nullptr;
        }
    });
}

// Napper's Room in red: listed models' vertex shading and masked palettes go red monochrome
struct RedModel {
    s32 modelId;
    u32 paletteMask; // bit N: texture N's palette
};
constexpr RedModel kRedModels[] = {
    { ASSET_2DD_MODEL_SHOCK_JUMP_PAD, 0b10 },      { 0x2E8, 0b10 },
    { ASSET_489_MODEL_SHOCKSPRING_PAD, 0b10 },     { ASSET_48A_MODEL_FLIGHT_PAD, 0b10 },
    { ASSET_4FD_MODEL_WHIPCRACK, 0b11 },           { ASSET_34D_MODEL_BANJOKAZOOIE_LOW_POLY, 0 },
    { ASSET_34E_MODEL_BANJOKAZOOIE_HIGH_POLY, 0 }, { ASSET_4CC_MODEL_LIMBO, 0 },
};

struct RedCopy {
    const void* sourceBin = nullptr;
    std::unique_ptr<u64[]> vertices;
    std::unique_ptr<u64[]> textures;
    std::unique_ptr<u64[]> displayList;
};
std::unordered_map<s32, RedCopy> sRedCopies;

// Rec. 709 luma
s32 Gruntylvania_RedLevel(s32 red, s32 green, s32 blue, s32 cap) {
    return std::min((s32)(0.2126f * red + 0.7152f * green + 0.0722f * blue), cap);
}

template <typename T> T* Gruntylvania_Copy(std::unique_ptr<u64[]>& buffer, const T* source, size_t bytes) {
    buffer = std::make_unique<u64[]>((bytes + 7) / 8);
    std::memcpy(buffer.get(), source, bytes);
    return (T*)buffer.get();
}

void Gruntylvania_RedVertices(BKVertexList* list) {
    for (s32 i = 0; i < list->count; i++) {
        u8* color = list->vertices[i].v.cn;
        color[0] = (u8)Gruntylvania_RedLevel(color[0], color[1], color[2], 0xCC);
        color[1] = color[2] = 0;
        color[3] = 0xFF;
    }
}

void Gruntylvania_RedPalettes(BKTextureList* list, u32 mask) {
    u8* pixelBase = (u8*)list + sizeof(BKTextureList) + (size_t)list->count * sizeof(BKTextureInfo);
    for (s32 i = 0; i < list->count && i < 32; i++) {
        BKTextureInfo* texture = &list->texture_infos[i];
        const s32 bytes = textureInfo_getPaletteSize(texture);
        if (!(mask & (1u << i)) || bytes <= 0 || texture->offset + bytes > list->size) {
            continue;
        }
        // RGBA5551, big-endian
        u8* palette = pixelBase + texture->offset;
        for (s32 entry = 0; entry < bytes; entry += 2) {
            const u16 color = (u16)((palette[entry] << 8) | palette[entry + 1]);
            const s32 red = Gruntylvania_RedLevel((color >> 11) & 0x1F, (color >> 6) & 0x1F, (color >> 1) & 0x1F, 27);
            const u16 recolored = (u16)((red << 11) | (color & 1));
            palette[entry] = (u8)(recolored >> 8);
            palette[entry + 1] = (u8)(recolored & 0xFF);
        }
    }
}

RedCopy* Gruntylvania_RedCopy(const RedModel& model, BKModelBin* bin) {
    RedCopy& copy = sRedCopies[model.modelId];
    if (copy.sourceBin == bin) {
        return copy.vertices != nullptr ? &copy : nullptr;
    }
    // The interpreter caches palettes by address, so a palette copy is never freed for other bytes to reuse
    (void)copy.textures.release();
    copy = {};
    copy.sourceBin = bin;
    if (bin->vtx_list_offset == 0) {
        return nullptr;
    }
    const BKVertexList* vertices = modelbin_getVtxList(bin);
    Gruntylvania_RedVertices(
        Gruntylvania_Copy(copy.vertices, vertices, sizeof(BKVertexList) + (size_t)vertices->count * sizeof(Vtx)));
    // Without the display list copy the palettes load by path and the texture list copy is never read
    if (model.paletteMask != 0 && Factories::VanillaDisplayList(copy.displayList, bin, false) != nullptr) {
        const BKTextureList* textures = modelbin_getTextureList(bin);
        const size_t bytes =
            sizeof(BKTextureList) + (size_t)textures->count * sizeof(BKTextureInfo) + (size_t)textures->size;
        Gruntylvania_RedPalettes(Gruntylvania_Copy(copy.textures, textures, bytes), model.paletteMask);
    }
    return &copy;
}

void Gruntylvania_EnableNapperRed() {
    // After PlayerColors, which sets Banjo's palettes
    REGISTER_LISTENER(OnModelDraw, EVENT_PRIORITY_HIGH, [](IEvent* event) {
        auto* ev = (OnModelDraw*)event;
        if (gsworld_getMap() != MAP_26_MMM_NAPPERS_ROOM || ev->modelBin == nullptr) {
            return;
        }
        for (const RedModel& model : kRedModels) {
            if (model.modelId != ev->modelId) {
                continue;
            }
            if (RedCopy* copy = Gruntylvania_RedCopy(model, (BKModelBin*)ev->modelBin)) {
                modelRender_setVertexList((BKVertexList*)copy->vertices.get());
                if (copy->textures != nullptr) {
                    modelRender_setDisplayList((BKGfxList*)copy->displayList.get());
                    modelRender_setTextureList((BKTextureList*)copy->textures.get());
                }
            }
            return;
        }
    });
}

} // namespace

// ------------------------------------------------------- Patch registration
void RegisterSnackersCoralBayPatches() {
    Gruntylvania_EnableCommon();
    HackShared_EnableDialogSuppression(kSnackerSuppressedDialogs);
    HackShared_EnableFullChanMask(kSnackerFullChanMaskMaps);
}

void RegisterGruntylvaniaPatches() {
    Gruntylvania_EnableCommon();
    HackShared_EnableDialogSuppression(kGruntylvaniaSuppressedDialogs);
    HackShared_EnableSpawnRewrites(kGruntylvaniaSpawnRewrites);
    REGISTER_VB_SHOULD(VB_PROGRESS_FLAG_DIALOG, EVENT_PRIORITY_NORMAL, { *should = false; });
    HackShared_EnableAmbienceTable(kGruntylvaniaAmbience, Gruntylvania_AmbienceVolumes, true);
    Gruntylvania_EnableTrackVolumes();
    Gruntylvania_EnableMusicRow();
    HackShared_EnableWarpMusicGroups(kGruntylvaniaMusicGroups);
    Gruntylvania_EnableJiggyTally();
    Gruntylvania_EnableGalleryGates();
    Gruntylvania_EnableWalrusJoke();
    Gruntylvania_EnableLeafBoatRide();
    Gruntylvania_EnableActorTweaks();
    Gruntylvania_EnableNapperRed();
}
