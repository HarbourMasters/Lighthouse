#include <libultraship/libultra/AudioDmaRegistry.h>
#include <ship/Context.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/archive/ArchiveManager.h>
#include <algorithm>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "port/Enhancements/Backports/EggAim.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Resource/Alt/AltPathPool.h"
#include "port/Resource/Importers/ModelFactory.h"
#include "port/ResourceHelpers.h"
#include "port/Romhack/Shared/HackShared.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "actor.h"
#include "bk_string.h"
#include "core1/music.h"
#include "core2/modelRender.h"
#include "core2/particle.h"
#include "core2/print.h"
#include "core2/gc/zoombox.h"

typedef struct {
    u8 map;
    s8 exit;
    s16 x;
    const char* str;
    s8 unk8;
} ParadeInfo;

typedef struct {
    u8 code[20];
    s16 flagBitMask;
    s16 codeCharacterIdx;
} CheatCode;

typedef struct Struct_core2_9B180_0 {
    s16 unk0;
    void* unk4;
    void (*unk8)(struct Struct_core2_9B180_0*);
    void (*unkC)(struct Struct_core2_9B180_0*);
    void (*unk10)(struct Struct_core2_9B180_0*);
} Struct_core2_9B180_0;

extern void* baModelBin;
extern f32 baModelScale;
extern u8 baModelDirection;
extern ALBank* sSfxSoundBank;
extern ParticleEmitter* gEggShatter_controller;
extern ActorInfo gcBanjoKazooieSign;
extern ParadeInfo D_8036D9A0[0x1B]; // the Furnace Fun parade
extern CheatCode sCheatCodes[0xD];
extern Struct_core2_9B180_0 D_8036DE00[6]; // the cutscene triggers
extern struct8s D_80369960[];              // the score counters
extern f32 D_80381EB8;                     // the life counter's scale

void func_802C71F0(Actor* actor);
}

namespace {

constexpr s32 kEndingMaps[] = { MAP_20_CS_END_NOT_100, MAP_95_CS_END_ALL_100, MAP_96_CS_END_BEACH_1,
                                MAP_97_CS_END_BEACH_2 };

template <size_t N> bool Tooty_Contains(const s32 (&list)[N], s32 value) {
    return std::find(std::begin(list), std::end(list), value) != std::end(list);
}

std::string Tooty_AssetPath(s32 assetId) {
    std::string path = ResourceHelpers_GetActiveAssetPath(assetId);
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

// -------------------------------------------------------------------- Player

constexpr s32 kMusicStateWadingBoots = 2; // ba_musicstate.c's D_80383310

bool Tooty_InWadingBoots() {
    return func_80321960() == kMusicStateWadingBoots;
}

u8 sBlinkFrame = 1;
bool sTootyScaled = false;
bool sEggGlitterQueued = false;

bool Tooty_IsConcert() {
    return ability_hasLearned(ABILITY_6_EGGS) && !sEggGlitterQueued;
}

void Tooty_SetAppendages() {
    modelRender_setAppendageVisibility(1, sBlinkFrame);
    if (!Tooty_IsConcert()) {
        modelRender_setAppendageVisibility(4, 1);
        modelRender_setAppendageVisibility(5, 1);
    }
}

// Banjo-Kazooie is Tooty in this hack
// She's concert Tooty once she learns eggs, and Ugly Tooty in the wading boots
void Tooty_EnablePlayerModel() {
    // Before PlayerColors (LOW runs first), since Banjo's colors crash on Tooty's models
    REGISTER_LISTENER(OnModelDraw, EVENT_PRIORITY_LOW, [](IEvent* event) {
        auto* ev = (OnModelDraw*)event;
        if (ev->modelBin != baModelBin || ev->modelId != baModel_getModelId()) {
            return;
        }
        if (ev->modelId != ASSET_34D_MODEL_BANJOKAZOOIE_LOW_POLY &&
            ev->modelId != ASSET_34E_MODEL_BANJOKAZOOIE_HIGH_POLY) {
            if (sTootyScaled) {
                baModelScale = 1.0f;
                sTootyScaled = false;
            }
            return;
        }
        const bool concert = Tooty_IsConcert();
        enum asset_e model = concert ? ASSET_35A_MODEL_CONCERT_TOOTY : ASSET_35B_MODEL_TOOTY;
        f32 scale = concert ? 0.3125f : 0.75f;
        if (Tooty_InWadingBoots()) {
            model = ASSET_469_MODEL_UGLY_TOOTY;
            scale = 0.125f;
        }
        void* bin = assetcache_get(model);
        if (bin == nullptr) {
            return;
        }
        baModelBin = bin;
        baModelScale = scale;
        sTootyScaled = true;
        ev->modelId = model;
        ev->modelBin = bin;
        Tooty_SetAppendages();
        // Tooty's blink uses the slots for Kazooie's upper half
        for (s32 slot : { 9, 0xC, 0xF }) {
            modelRender_setAppendageVisibility(slot, sBlinkFrame);
        }
    });
}

constexpr int kTootyModels[] = { ASSET_35A_MODEL_CONCERT_TOOTY, ASSET_35B_MODEL_TOOTY, ASSET_469_MODEL_UGLY_TOOTY };

constexpr s32 kMoleEggFiring = 5; // mole.c's MOLE_ABILITY_LEARN_ACTION_5_EGG_FIRING

// Learning eggs turns Tooty into concert Tooty, with the level-entry glitter
void Tooty_EnableEggGlitter() {
    REGISTER_LISTENER(OnAbilityLearned, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnAbilityLearned*)event;
        if (ev->move == ABILITY_6_EGGS && ev->value) {
            sEggGlitterQueued = true;
        }
    });
    REGISTER_LISTENER(OnMoleLearnAction, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        if (((OnMoleLearnAction*)event)->action == kMoleEggFiring) {
            sEggGlitterQueued = false;
            badrone_set_type(BA_DRONE_ENTER);
            bs_setState(BS_98_WALK_DRONE);
        }
    });
    // Leaving the lesson early still makes her concert Tooty
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) { sEggGlitterQueued = false; });
}

constexpr s32 kAnimRemaps[][2] = {
    { 0x08, 0x4F }, { 0x0C, 0x93 }, { 0x15, 0x17 }, { 0x16, 0x17 }, { 0x17, 0xA2 }, { 0x19, 0x76 }, { 0x26, 0x17 },
    { 0x27, 0x4B }, { 0x2A, 0xE4 }, { 0x2B, 0x09 }, { 0x40, 0x17 }, { 0x41, 0x17 }, { 0x44, 0x17 }, { 0x95, 0x83 },
};
constexpr s32 kUglyAnims[] = { 0x07, 0x17, 0x40, 0x42 };
constexpr s32 kUglyAnim = 0x93;
constexpr s32 kConcertStartAnim = 0x7D;
constexpr s32 kDanceAnim = 0x83;
constexpr s32 kFlapAnim = 0xA2;
constexpr f32 kFlapDuration = 0.001983642578125f;
constexpr f32 kFlapVelocity = 112.0f;

s32 Tooty_RemapAnim(s32 index) {
    if (Tooty_InWadingBoots() && Tooty_Contains(kUglyAnims, index)) {
        return kUglyAnim;
    }
    if (index == ASSET_6F_ANIM_BSSTAND_IDLE) {
        return Tooty_IsConcert() ? kConcertStartAnim : kDanceAnim;
    }
    for (const auto& remap : kAnimRemaps) {
        if (remap[0] == index) {
            return remap[1];
        }
    }
    return index;
}

// The Talon Trot is a flap in this hack: its walk is remapped every frame, from 0x15 to 0x17 to 0xA2
// Every actor's animations are remapped, not only the player's
void Tooty_EnableAnimRemap() {
    REGISTER_LISTENER(OnAnimCtrlSetDuration, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnAnimCtrlSetDuration*)event;
        AnimCtrl* ctrl = ev->ctrl;
        s32 index = Tooty_RemapAnim(ctrl->index);
        if (index == kDanceAnim && ctrl->index != kDanceAnim) {
            *ev->duration = 1.0f;
        }
        baModelDirection =
            ctrl->index == ASSET_19_ANIM_BSBPECK_ENTER ? PLAYER_MODEL_DIR_KAZOOIE : PLAYER_MODEL_DIR_BANJO;
        if (index == kFlapAnim) {
            *ev->duration = kFlapDuration;
            baphysics_set_vertical_velocity(kFlapVelocity);
        }
        if (index == ASSET_3D_ANIM_BSLONGLEG_JUMP) {
            index = ASSET_8_ANIM_BSJUMP;
        }
        ctrl->index = index;
        // The hack switches to these three right away; the others show when the animation next starts
        if (index == ASSET_8_ANIM_BSJUMP || index == kUglyAnim || index == ASSET_17_ANIM_BSBFLAP) {
            anim_setIndex(ctrl->animation, (enum asset_e)index);
        }
    });
}

f32 Tooty_ActorScale(s32 model, s32 map, f32 scale) {
    const bool fileSelect = map == MAP_91_FILE_SELECT;
    switch (model) {
        case ASSET_35B_MODEL_TOOTY:
            return Tooty_Contains(kEndingMaps, map) ? 0.5f : fileSelect ? scale : 1.0f;
        case ASSET_458_MODEL_BANJO_TOP_SLEEPING:
            return fileSelect ? scale : 0.6875f;
        case ASSET_532_MODEL_BANJO_KAZOOIE_CUTSCENES:
            return 0.6875f;
        case ASSET_459_MODEL_BANJOS_BED:
            return 0.9375f;
        case ASSET_469_MODEL_UGLY_TOOTY:
            return 2.0f;
        case ASSET_366_MODEL_WADING_BOOTS:
            return 0.1875f;
    }
    return scale;
}

void Tooty_EnableActorScales() {
    REGISTER_LISTENER(OnActorDrawBegin, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        Actor* actor = ((OnActorDrawBegin*)event)->actor;
        actor->scale = Tooty_ActorScale(actor->actor_info->modelId, gsworld_getMap(), actor->scale);
    });
}

constexpr s32 kBlinkEvery = 90; // frames
constexpr s32 kBedFile = 0;     // gameSelect.c's CH_GAME_SELECT_SAVEFILE_0_BED
constexpr s32 kBedEyes = 4;
constexpr s32 kBedActor = 0x195; // gameSelect_banjoSleeping

struct CutsceneEyes {
    s32 map;
    s32 slots[4]; // 0 ends the list
};

constexpr CutsceneEyes kCutsceneEyes[] = {
    { MAP_7D_CS_SPIRAL_MOUNTAIN_1, { 0x1C, 0x1D, 0x20, 0x21 } },
    { MAP_82_CS_ENTERING_GL_MACHINE_ROOM, { 0x1C, 0x1D, 0x20, 0x21 } },
    { MAP_86_CS_SPIRAL_MOUNTAIN_4, { 0x1A, 0x1B } },
    { MAP_20_CS_END_NOT_100, { 0x1A, 0x1B, 0x1C, 0x1D } },
    { MAP_94_CS_INTRO_SPIRAL_7, { 0x1A, 0x1B, 0x1C, 0x1D } },
    { MAP_95_CS_END_ALL_100, { 0x1A, 0x1B, 0x1C, 0x1D } },
    { MAP_96_CS_END_BEACH_1, { 0x1A, 0x1B, 0x1C, 0x1D } },
    { MAP_97_CS_END_BEACH_2, { 0x1A, 0x1B, 0x1C, 0x1D } },
};

s32 sBlinkClock = 0;
bool sBedAwake = false;

const CutsceneEyes* Tooty_CutsceneEyes(s32 map) {
    for (const CutsceneEyes& eyes : kCutsceneEyes) {
        if (eyes.map == map) {
            return &eyes;
        }
    }
    return nullptr;
}

// Tooty blinks, with two more eye frames in cutscenes
void Tooty_StepBlink() {
    const s32 end = Tooty_CutsceneEyes(gsworld_getMap()) != nullptr ? 7 : 5;
    sBlinkClock++;
    sBlinkFrame = sBlinkClock < kBlinkEvery ? 1 : 2 + sBlinkClock - kBlinkEvery;
    if (sBlinkFrame >= end) {
        sBlinkClock = 0;
        sBlinkFrame = 1;
    }
}

void Tooty_ActorEyes(Actor* actor) {
    const f32* eyes = (const f32*)&actor->local; // ActorLocal_Core2_400F0's unk0
    switch (actor->modelCacheIndex) {
        // Four eye frames in this hack, six in vanilla
        case ACTOR_8E_CONCERT_BANJO:
        case 0xAC:
        case 0xB8:
            modelRender_setAppendageVisibility(1, (s32)ml_interpolate_f(eyes[0], 1.0f, 4.0f));
            modelRender_setAppendageVisibility(2, (s32)ml_interpolate_f(eyes[1], 1.0f, 4.0f));
            break;
        default:
            func_802C71F0(actor);
            break;
    }
    // Tooty's eyes stay shut in bed until her file starts
    if (gsworld_getMap() == MAP_91_FILE_SELECT) {
        // States 3 and 4 start the file
        if (actor->modelCacheIndex == kBedActor && (actor->state == 3 || actor->state == 4)) {
            sBedAwake = true;
        }
        const bool asleep = gameSelect_getGameNumber() == kBedFile && !sBedAwake;
        modelRender_setAppendageVisibility(1, asleep ? kBedEyes : sBlinkFrame);
    }
}

void Tooty_EnableBlink() {
    // Appendages carry over from one model to the next in this hack
    REGISTER_VB_SHOULD(VB_MODEL_APPENDAGES_CLEAR, EVENT_PRIORITY_NORMAL, { *should = false; });
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { Tooty_StepBlink(); });
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) { sBedAwake = false; });
    REGISTER_LISTENER(OnActorDrawBegin, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        Actor* actor = ((OnActorDrawBegin*)event)->actor;
        if (actor->unk130 == func_802C71F0) {
            actor->unk130 = Tooty_ActorEyes;
        }
        const s32 map = gsworld_getMap();
        const CutsceneEyes* eyes = Tooty_CutsceneEyes(map);
        if (eyes == nullptr) {
            return;
        }
        for (s32 slot : eyes->slots) {
            if (slot != 0) {
                modelRender_setAppendageVisibility(slot, sBlinkFrame);
            }
        }
        if (map == MAP_7D_CS_SPIRAL_MOUNTAIN_1 || map == MAP_82_CS_ENTERING_GL_MACHINE_ROOM) {
            modelRender_setAppendageVisibility(9, 1);
        }
    });
}

// ---------------------------------------------------------- Assets and world

constexpr s32 kAllMaps = -1;
constexpr s32 kOtherMaps = -2; // maps without a row

struct AssetRemap {
    s32 map;
    s32 from;
    s32 to;
};

// Banjo and Tooty trade places in cutscenes, and Tooty's portrait replaces Banjo's and Kazooie's elsewhere
// The wading boots are the beauty machine in this hack
constexpr AssetRemap kAssetRemaps[] = {
    { kAllMaps, 0x1589, 0x1585 }, { 0x7B, 0x454, 0x44F },       { 0x7D, 0x35B, 0x34E },
    { 0x7D, 0x815, 0x7EF },       { 0x7C, 0x458, 0x35B },       { 0x7C, 0x45B, 0x89D },
    { 0x7C, 0x32E, 0x89D },       { 0x7C, 0x47C, 0x6D7 },       { 0x86, 0x35B, 0x34E },
    { 0x86, 0x815, 0x7EF },       { 0x89, 0x458, 0x35B },       { 0x89, 0x45B, 0x89D },
    { 0x89, 0x32E, 0x89D },       { 0x89, 0x47C, 0x6D7 },       { 0x82, 0x35B, 0x34E },
    { 0x83, 0x35B, 0x34E },       { 0x83, 0x469, 0x385 },       { 0x8E, 0x35B, 0x34E },
    { 0x20, 0x35B, 0x532 },       { 0x20, 0x532, 0x35B },       { 0x20, 0x7F4, 0x815 },
    { 0x95, 0x35B, 0x532 },       { 0x95, 0x532, 0x35B },       { 0x95, 0x7F4, 0x815 },
    { 0x96, 0x35B, 0x532 },       { 0x96, 0x532, 0x35B },       { 0x96, 0x7F4, 0x815 },
    { 0x97, 0x35B, 0x532 },       { 0x97, 0x532, 0x35B },       { 0x97, 0x7F4, 0x815 },
    { 0x94, 0x35B, 0x34E },       { 0x94, 0x532, 0x35B },       { 0x91, 0x532, 0x35A },
    { 0x91, 0x7EF, 0x815 },       { 0x91, 0x7F4, 0x815 },       { kOtherMaps, 0x7F4, 0x815 },
    { kOtherMaps, 0x7EF, 0x815 }, { kOtherMaps, 0x712, 0x717 }, { kOtherMaps, 0x366, 0x340 },
};

bool Tooty_OtherMap(s32 map) {
    return std::none_of(std::begin(kAssetRemaps), std::end(kAssetRemaps),
                        [map](const AssetRemap& row) { return row.map == map; });
}

bool Tooty_RemapApplies(const AssetRemap& remap, s32 map) {
    return remap.map == kAllMaps || remap.map == map || (remap.map == kOtherMaps && Tooty_OtherMap(map));
}

void Tooty_PointAsset(s32 assetId, s32 to) {
    const std::string path = Tooty_AssetPath(to);
    if (!path.empty()) {
        ResourceMgr_RegisterAssetOverride(assetId, path.c_str());
    }
}

void Tooty_EnableAssetRemaps() {
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnMapLoad*)event;
        for (const AssetRemap& remap : kAssetRemaps) {
            if (Tooty_RemapApplies(remap, ev->prevMap)) {
                Tooty_PointAsset(remap.from, remap.from);
            }
        }
        for (const AssetRemap& remap : kAssetRemaps) {
            if (Tooty_RemapApplies(remap, ev->nextMap)) {
                Tooty_PointAsset(remap.from, remap.to);
            }
        }
    });
}

s32 Tooty_DrawnModel(s32 model, s32 map) {
    for (const AssetRemap& remap : kAssetRemaps) {
        if (remap.from == model && Tooty_RemapApplies(remap, map)) {
            return remap.to;
        }
    }
    return model;
}

// Every Tooty blinks, not only the player
void Tooty_EnableActorAppendages() {
    REGISTER_LISTENER(OnActorDrawBegin, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        Actor* actor = ((OnActorDrawBegin*)event)->actor;
        if (Tooty_DrawnModel(actor->actor_info->modelId, gsworld_getMap()) == ASSET_35B_MODEL_TOOTY) {
            Tooty_SetAppendages();
        }
    });
}

// The intro can be skipped on a new save
void Tooty_EnableIntroSkip() {
    D_8036DE00[0].unk8 = nullptr;
    D_8036DE00[1].unk8 = nullptr;
    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        if (gsworld_getMap() == MAP_1F_CS_START_RAREWARE) {
            print_bold_overlapping(80, 208, -0.625f, (u8*)"PRESS START TO SKIP");
        }
    });
}

// The egg and feather codes are new in this hack
// On N64 PURPLEMELODY can't be entered and GOLDMELODY gives red feathers; here all three work
void Tooty_EnableSandcastleCodes() {
    bk_strcpy((char*)sCheatCodes[1].code, "r4i81jb6le");   // PINKMELODY, was BLUEEGGS
    bk_strcpy((char*)sCheatCodes[2].code, "rg9rbj1jb6le"); // PURPLEMELODY, was REDFEATHERS
    bk_strcpy((char*)sCheatCodes[3].code, "56bl1jb6le");   // GOLDMELODY, was GOLDFEATHERS
}

void Tooty_EnableHudScales() {
    D_80369960[2].unk40 = 1.0f; // red feathers
    D_80369960[3].unk40 = 1.0f; // gold feathers
    // The life counter, reset by fxlifescore_new
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { D_80381EB8 = 1.125f; });
}

// --------------------------------------------------------------------- Audio

constexpr s32 kVanillaVoiceMaps[] = {
    MAP_7C_CS_INTRO_BANJOS_HOUSE_1,
    MAP_7D_CS_SPIRAL_MOUNTAIN_1,
    MAP_82_CS_ENTERING_GL_MACHINE_ROOM,
    MAP_83_CS_GAME_OVER_MACHINE_ROOM,
    MAP_86_CS_SPIRAL_MOUNTAIN_4,
    MAP_89_CS_INTRO_BANJOS_HOUSE_2,
    MAP_8E_GL_FURNACE_FUN,
    MAP_94_CS_INTRO_SPIRAL_7,
};

// Banjo and Kazooie talk in Tooty's voice in this hack, except in cutscenes and Furnace Fun
void Tooty_EnableVoices() {
    REGISTER_LISTENER(OnZoomboxLoadSfx, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        int32_t* portrait = ((OnZoomboxLoadSfx*)event)->portrait;
        const s32 map = gsworld_getMap();
        if (Tooty_Contains(kVanillaVoiceMaps, map)) {
            return;
        }
        if (*portrait == ZOOMBOX_SPRITE_D_KAZOOIE ||
            (*portrait == ZOOMBOX_SPRITE_C_BANJO && !Tooty_Contains(kEndingMaps, map))) {
            *portrait = ZOOMBOX_SPRITE_58_TOOTY_TRANSFORMING;
        }
    });
}

// sfxsource plays ids past 0x3E8 from the music bank
ALSound* Tooty_Sound(s32 sfx) {
    return sfx > 0x3E8 ? musicInstruments_getSoundBank()->instArray[0]->soundArray[sfx - 0x3E9]
                       : sSfxSoundBank->instArray[0]->soundArray[sfx];
}

struct SfxPitch {
    s32 sfx;
    u8 keyBase; // semitones, mostly 0x30 in vanilla; silent from 0xA0 up
};

// Banjo's and Kazooie's sounds are pitched up into Tooty's voice, and some are silent
constexpr SfxPitch kSfxPitches[] = {
    { SFX_2_CLAW_SWIPE, 0x3C },          { SFX_4_KAZOOIE_RUUUUUH, 0x38 },
    { SFX_21_EGG_BOUNCE_1, 0xFF },       { SFX_2D_KABOING, 0xFF },
    { SFX_31_BANJO_OHHWAAOOO, 0x3C },    { SFX_32_BANJO_EGHEE, 0x3C },
    { SFX_33_BANJO_AHOO, 0x3C },         { SFX_34_BANJO_AGHOAA, 0x3C },
    { SFX_35_BANJO_WOAH, 0x3C },         { SFX_36_BANJO_DOH, 0x3C },
    { SFX_37_BANJO_OHWW, 0x3C },         { SFX_38_BANJO_AYE_1, 0x3C },
    { SFX_39_BANJO_AYE_2, 0x3C },        { SFX_3A_BANJO_HOUW, 0x3C },
    { SFX_3B_BANJO_GAAH, 0x3C },         { SFX_42_KAZOOIE_RAH, 0x38 },
    { SFX_43_KAZOOIE_RUH, 0x38 },        { SFX_44_KAZOOIE_AUW, 0xFF },
    { SFX_45_KAZOOIE_HUGHH, 0x38 },      { SFX_46_KAZOOIE_CHOKING_UP, 0x38 },
    { SFX_47_KAZOOIE_HEUGH, 0xFF },      { SFX_48_KAZOOIE_RUUH, 0xFF },
    { SFX_49_KAZOOIE_RA, 0x18 },         { SFX_4B_GULPING, 0xFF },
    { SFX_4E_KAZOOIE_BRUIII, 0x38 },     { SFX_4F_BANJO_WAHOO, 0x3C },
    { SFX_50_KAZOOIE_RRRUH, 0x37 },      { SFX_52_BANJO_YAH_OH, 0x3C },
    { SFX_53_BANJO_HUIII, 0x3C },        { SFX_54_BANJO_HOO_1, 0x3C },
    { SFX_55_BANJO_HOO_2, 0x3C },        { SFX_56_BANJO_HUI, 0x3C },
    { SFX_57_KAZOOIE_HEGH, 0x38 }, // shares SFX_46's keymap on N64
    { SFX_62_BANJO_ERGHH, 0xFF },        { SFX_63_BANJO_UWAAAAOOH, 0x3C },
    { SFX_6F_BANJO_HEADSCRATCH, 0xFF },  { SFX_8B_KAZOOIE_RAWW, 0xFF },
    { SFX_A0_COUGHING, 0xFF },           { SFX_A3_BANJO_DOUBLE_COUGH, 0xFF },
    { SFX_A4_BANJO_SINGLE_COUGH, 0xFF }, { SFX_AF_BANJO_CATCHING_BREATH, 0x3C },
    { SFX_CB_BANJO_DROWNING_2, 0x3C },   { SFX_14D_BANJO_FREEZING, 0x3C },
    { SFX_3EA_BANJO_GUH_HUH, 0x36 },     { SFX_3EB_UNKNOWN, 0xA0 },
    { SFX_3F1_UNKNOWN, 0xA0 },
};

constexpr s32 kWakeUpMaps[] = { MAP_7C_CS_INTRO_BANJOS_HOUSE_1, MAP_89_CS_INTRO_BANJOS_HOUSE_2, MAP_91_FILE_SELECT };
constexpr SfxPitch kWakeUpPitches[] = {
    { SFX_5D_BANJO_RAAOWW, 0xFF },
    { SFX_5E_BANJO_PHEWWW, 0x3C },
    { SFX_105_EYRIE_YAWN, 0x3C },
};
constexpr SfxPitch kVanillaWakeUpPitches[] = {
    { SFX_5D_BANJO_RAAOWW, 0x30 },
    { SFX_5E_BANJO_PHEWWW, 0x30 },
    { SFX_105_EYRIE_YAWN, 0x2E },
};

void Tooty_SetPitch(const SfxPitch& pitch) {
    Tooty_Sound(pitch.sfx)->keyMap->keyBase = pitch.keyBase;
}

void Tooty_EnablePitches() {
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        for (const SfxPitch& pitch : kSfxPitches) {
            Tooty_SetPitch(pitch);
        }
        const bool wakeUp = Tooty_Contains(kWakeUpMaps, ((OnMapLoad*)event)->nextMap);
        for (const SfxPitch& pitch : wakeUp ? kWakeUpPitches : kVanillaWakeUpPitches) {
            Tooty_SetPitch(pitch);
        }
    });
}

constexpr s32 kBoingProgram = 45; // the MIDI program sharing SFX_3F2_BOING's wave

std::shared_ptr<Ship::IResource> sBoingSample;
ALSound* sBoingSounds[2] = {};
ALWaveTable* sVanillaBoings[2] = {};
ALWaveTable sTootyBoing;
bool sTootyBoingOn = false;

void Tooty_SetBoing(bool tooty) {
    if (tooty == sTootyBoingOn || sBoingSample == nullptr) {
        return;
    }
    if (sBoingSounds[0] == nullptr) {
        sBoingSounds[0] = Tooty_Sound(SFX_3F2_BOING);
        sBoingSounds[1] = musicInstruments_getSoundBank()->instArray[kBoingProgram]->soundArray[0];
        for (s32 i = 0; i < 2; i++) {
            sVanillaBoings[i] = sBoingSounds[i]->wavetable;
        }
        sTootyBoing = *sVanillaBoings[0];
        sTootyBoing.base = (u8*)sBoingSample->GetRawPointer();
        sTootyBoing.len = (s32)sBoingSample->GetPointerSize();
        AudioDma_Register(sTootyBoing.base, sTootyBoing.len);
    }
    sTootyBoingOn = tooty;
    for (s32 i = 0; i < 2; i++) {
        sBoingSounds[i]->wavetable = tooty ? &sTootyBoing : sVanillaBoings[i];
    }
}

// The boing changes to another sample once blue eggs or their portrait show up
// The wading boots and the file select's bed bring the old one back
void Tooty_EnableBoingSample() {
    sBoingSample = GetResourceByName("assets/romhack/TootysAdventure/sfx_3F2_sample");
    if (sBoingSample != nullptr && sBoingSample->GetRawPointer() == nullptr) {
        sBoingSample = nullptr;
    }
    REGISTER_LISTENER(OnAssetCacheGet, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        const s32 asset = ((OnAssetCacheGet*)event)->assetId;
        if (asset == ASSET_24E_ANIM_FSS_BANJO_SLEEPING_unk) {
            Tooty_SetBoing(false);
        } else if (Tooty_OtherMap(gsworld_getMap())) {
            if (asset == ASSET_366_MODEL_WADING_BOOTS) {
                Tooty_SetBoing(false);
            } else if (asset == ASSET_547_MODEL_BLUE_EGG_REFILL_PILLOW || asset == ASSET_81E_SPRITE_LIVE_BLUE_EGG) {
                Tooty_SetBoing(true);
            }
        }
    });
}

// ---------------------------------------------------------------- Title logo

constexpr s32 kLogoFrames = 6;
constexpr s32 kLogoCycle = 17; // updates; frame k shows from update 5 + 2k

struct LogoTexture {
    Gfx* command;
    const char* frames[kLogoFrames];
};

std::vector<LogoTexture> sLogoTextures;
s32 sLogoTick = 0;
void (*sSignUpdate)(Actor*) = nullptr;

void Tooty_FindLogoTextures(const std::string& path, BKModelBin* bin) {
    sLogoTextures.clear();
    if (!Ship::Context::GetRawInstance()->GetResourceManager()->GetArchiveManager()->HasFile(path + "_tex_0_frame_0")) {
        return;
    }
    BKGfxList* gfxList = modelbin_getGfxList(bin);
    for (u32 i = 0; i < gfxList->size; i++) {
        Gfx& cmd = gfxList->list[i];
        const int texture = (u8)(cmd.words.w0 >> 24) == 0xFD ? Factories::ModelTextureIndex(cmd.words.w1) : -1;
        if (texture < 0) {
            continue;
        }
        LogoTexture& logo = sLogoTextures.emplace_back();
        logo.command = &cmd;
        for (s32 frame = 0; frame < kLogoFrames; frame++) {
            logo.frames[frame] =
                InternAltPath("__OTR__" + path + "_tex_" + std::to_string(texture) + "_frame_" + std::to_string(frame));
        }
    }
}

void Tooty_SignUpdate(Actor* self) {
    sSignUpdate(self);
    sLogoTick++;
    if (sLogoTick >= 5 && sLogoTick % 2 == 1 && sLogoTick < 5 + 2 * kLogoFrames) {
        for (LogoTexture& logo : sLogoTextures) {
            logo.command->words.w1 = (uintptr_t)logo.frames[(sLogoTick - 5) / 2];
        }
    }
    if (sLogoTick == kLogoCycle) {
        sLogoTick = 0;
    }
}

// The BANJO-KAZOOIE title sign is animated in this hack
void Tooty_EnableTitleLogo() {
    sSignUpdate = gcBanjoKazooieSign.update_func;
    gcBanjoKazooieSign.update_func = Tooty_SignUpdate;
    REGISTER_LISTENER(OnModelBinBuilt, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnModelBinBuilt*)event;
        const std::string path = Tooty_AssetPath(ASSET_54D_MODEL_BANJO_KAZOOIE_SIGN);
        if (path == ev->path) {
            Tooty_FindLogoTextures(path, (BKModelBin*)ev->bin);
        }
    });
}

} // namespace

// -------------------------------------------------------- Patch registration

void RegisterTootysAdventurePatches() {
    Tooty_EnablePlayerModel();
    HackShared_EnablePickupPoints(kTootyModels);
    Tooty_EnableEggGlitter();
    Tooty_EnableAnimRemap();
    Tooty_EnableActorScales();
    Tooty_EnableBlink();
    // Tooty aims eggs in first person and fires them with R
    EggAim_ForceEnable(BUTTON_R, false);
    Tooty_EnableAssetRemaps();
    Tooty_EnableActorAppendages();
    // Shattered eggs throw pink Jinjo swirls
    REGISTER_LISTENER(OnMapLoaded, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        particleEmitter_setModel(gEggShatter_controller, ASSET_559_MODEL_PINK_JINJO_BLAST);
    });
    // With full depth, the swirls cut out whatever draws after them
    REGISTER_VB_SHOULD(VB_PARTICLE_MODEL_DEPTH_MODE, EVENT_PRIORITY_NORMAL, {
        if (va_arg(args, ParticleEmitter*) == gEggShatter_controller) {
            modelRender_setDepthMode(MODEL_RENDER_DEPTH_COMPARE);
            *should = false;
        }
    });
    REGISTER_LISTENER(OnDefaultBoldFontTexture, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        *((OnDefaultBoldFontTexture*)event)->texture = SPRITE_BOLD_FONT_PURPLE_SPHERE_TEXTURE;
    });
    Tooty_EnableIntroSkip();
    // Banjo and Tooty trade names in the Furnace Fun parade
    D_8036D9A0[1].str = "BANJO";
    D_8036D9A0[26].str = "TOOTY";
    Tooty_EnableSandcastleCodes();
    Tooty_EnableHudScales();
    Tooty_EnableVoices();
    Tooty_EnablePitches();
    Tooty_EnableBoingSample();
    Tooty_EnableTitleLogo();
}
