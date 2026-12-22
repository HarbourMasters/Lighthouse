/*
 * This copies the game's state into the RDRAM image, at the addresses the achievement sets read it from.
 *
 * The addresses are US 1.0's, from its symbol map. Only what a set reads is filled, and rc_client turns off an
 * achievement that reads a byte we don't fill. The comment above each block names the sets that read it.
 */

#ifdef USE_RETROACHIEVEMENTS

#include <atomic>
#include <cstring>

#include <libultraship/libultra.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/RetroAchievements/RdramImage.h"
#include "port/RetroAchievements/RetroAchievements.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"
#include "port/Save/Types.h"
#include "port/ShipInit.hpp"

#include "functions.h"
#include "core2/abilityprogress.h"
#include "core2/fileprogress.h"

extern "C" {
#include "core1/music.h"
#include "core1/sns.h"

extern s32 D_80385F30[0x2C]; // item counts, by item_e
extern CoMusic* comusicTracks;
extern s32 gameNumber;
extern u8 hideTurboTrainersModel;
extern s32 ncCameraType;
extern u8 s_active; // flap.c
extern u8 s_length; // balookat.c
extern MusicSlot sMusicSlots[];
extern ActorArray* suBaddieActorArray;
int bakey_heldCount(s32 button_indx);

// The decomp leaves these structs unnamed. They're copied from gameloop.c, binload.c, world_reset.c, bsStoredState.c
// and jiggyscore.c.
struct GameStateLayout {
    s32 unk0;
    s32 game_mode;
    f32 unk8;
    s32 unkC;
    f32 unk10;
    // transition, map, exit, map_transition, reset_level, map_transition_style, unk1A, unk1B, keep_level_state
    u8 bytes[9];
};
extern GameStateLayout sGameState;

struct DialogBinLayout {
    u8 unk0;
    char* ptr;
    s32 index;
};
extern DialogBinLayout s_dialogBin;

struct LevelStateLayout {
    u8 entered_from_lair;
    u8 level;
};
extern LevelStateLayout sLevelState;

struct StoredStateLayout {
    f32 longleg_timer;
    f32 turbo_timer;
    u8 transformation;
};
extern StoredStateLayout bsStoredState;

struct JiggyScoreLayout {
    u8 D_803832C0[0xD];
    u8 D_803832CD[0xD];
};
extern JiggyScoreLayout jiggyscore;
}

u8 FortFun_GetDeaths();

using namespace RetroAchievements::RdramImage;

namespace {

// Steel Lungs finds Clanker's key through suBaddieActorArray. We keep a copy of that array at unused addresses, with
// only the key in it, in the first slot after the 8-byte header. rc_client reads the other slots as 0.
constexpr uint32_t kActorArray = 0x80700000;
constexpr uint32_t kKeySlot = kActorArray + 8;
constexpr uint32_t kKeyInfo = 0x80710000;

// Where an N64 keeps the music tracks (musicplayer.c's comusicTracks). Hack sets read the array's address, and Snow
// Glow Village reads track ids inside it. The N64 reboots to start a file, which moves the array. Lighthouse doesn't
// reboot, and OnGameStart and OnReset switch between the two.
constexpr uint32_t kBootTracks = 0x800AD440;
constexpr uint32_t kGameTracks = 0x800AD410;

const s32 kNoPosition[3] = {};
const s32* sPlayerPosition = kNoPosition; // the position audio_ambience.c uses
s32 sFileTextGame = -1;                   // the file gameSelect.c last wrote text for
std::atomic<bool> sGameStarted = false;
f32 sBundleYawSpeed = 400.0f; // bundle.c's D_80366C4C, which flips each time a bundle spawns

void PutSaveBytes(uint32_t n64, void (*getSizeAndPtr)(s32*, u8**)) {
    s32 size = 0;
    u8* data = nullptr;
    getSizeAndPtr(&size, &data);
    PutBytes(n64, data, size);
}

// The N64 compiler packs bitfields from the top bit, and PC compilers from the bottom.
uint32_t StopNSwopWord() {
    const StopNSwop_Bitfield& sns = gSaveData.sns;
    const uint32_t bits[] = { sns.uEggYellow, sns.uEggRed,  sns.uEggGreen,  sns.uEggBlue, sns.uEggPink,
                              sns.uEggCyan,   sns.uIceKey,  sns.cEggYellow, sns.cEggRed,  sns.cEggGreen,
                              sns.cEggBlue,   sns.cEggPink, sns.cEggCyan,   sns.cIceKey };
    uint32_t word = 0;
    for (uint32_t i = 0; i < sizeof(bits) / sizeof(bits[0]); i++) {
        word |= (bits[i] & 1) << (31 - i);
    }
    return word;
}

const Actor* FindClankerKey() {
    if (suBaddieActorArray == nullptr) {
        return nullptr;
    }
    for (s32 i = 0; i < suBaddieActorArray->cnt; i++) {
        const Actor& actor = suBaddieActorArray->data[i];
        if (actor.modelCacheIndex == ACTOR_3C_CC_KEY && !actor.despawn_flag) {
            return &actor;
        }
    }
    return nullptr;
}

// The N64's offsets, without the unk18 pointer.
void PutCoMusic(uint32_t n64, const CoMusic& track) {
    PutFloat(n64, track.volume_change_wait_timer);
    PutFloat(n64 + 0x4, track.unk4);
    PutWord(n64 + 0x8, track.volume);
    PutWord(n64 + 0xC, track.destination_volume);
    PutHalf(n64 + 0x10, track.track_id);
    PutHalf(n64 + 0x12, track.volume_change);
    PutByte(n64 + 0x14, track.unk14);
    PutByte(n64 + 0x15, track.unk15);
    for (s32 i = 0; i < 0xE; i++) {
        PutWord(n64 + 0x1C + i * 4, track.unk1C[i]);
    }
}

void RegisterHooks() {
    REGISTER_VB_SHOULD(VB_AMBIENCE_MAP_UPDATE, EVENT_PRIORITY_LOW, { sPlayerPosition = va_arg(args, s32*); });
    REGISTER_LISTENER(OnLoadFileSelect, EVENT_PRIORITY_NORMAL, [](IEvent*) { sFileTextGame = gameNumber; });
    REGISTER_LISTENER(OnGameStart, EVENT_PRIORITY_NORMAL, [](IEvent*) { sGameStarted = true; });
    REGISTER_LISTENER(OnReset, EVENT_PRIORITY_NORMAL, [](IEvent*) { sGameStarted = false; });
    REGISTER_VB_SHOULD(VB_SPAWN_BUNDLE_ACTOR, EVENT_PRIORITY_LOW, { sBundleYawSpeed *= -1; });
}

} // namespace

void RetroAchievements::Port::UpdateMemory() {
    // Grunty's Mansion, Jiggies of Time. The first instruction in N64 memory, from libultra's TLB miss handler.
    // Jiggies of Time names it in a part of a condition that rcheevos throws away, and rc_client still checks that it
    // can be read.
    PutWord(0x80000000, 0x3C1A8027);

    // Bubbling Bog, Cave of Dreams, Dreamie, Fort Fun, The Gruntch, Grunty's Mansion, NightBear, Snow Glow Village
    {
        const uint32_t tracks = comusicTracks == nullptr ? 0 : sGameStarted ? kGameTracks : kBootTracks;
        PutWord(0x80276E30, tracks);
        for (s32 i = 0; tracks != 0 && i < NUM_MUSIC_SLOTS; i++) {
            PutCoMusic(tracks + i * 0x54, comusicTracks[i]);
        }
    }

    // NightBear
    PutWord(0x80276E40, snsToRestoreItems);

    // Banjo-Kazooie, Dreamie, Fort Fun, The Gruntch, Grunty's Mansion, New Horizons, Nostalgia 64, Santa's Village
    PutWord(0x802806F8, sPlayerPosition[0]);
    PutWord(0x802806FC, sPlayerPosition[1]);
    PutWord(0x80280700, sPlayerPosition[2]);

    // Ft. Minecraft, Nostalgia 64
    PutHalf(0x8028189A, sMusicSlots[0].index_cpy);

    // Banjo-Kazooie, Bear Waker, Cave of Dreams, Jiggies of Time, Lair Witch Project, Nostalgia 64
    PutWord(0x80283400, StopNSwopWord());

    // Corrupted Jiggies
    PutWord(0x80365E00, gameNumber);

    // Grunty's Mansion
    PutFloat(0x80366C4C, sBundleYawSpeed);

    // Banjo-Kazooie
    const Actor* key = FindClankerKey();
    PutWord(0x8036E560, kActorArray);
    PutWord(kKeySlot + 0x12C, key != nullptr ? kKeyInfo : 0);
    PutHalf(kKeyInfo + 2, ACTOR_3C_CC_KEY);
    PutByte(kKeySlot + 0x7F, key != nullptr ? ((const u8*)&key->local)[3] : 0);

    // Dreamie
    PutByte(0x8037BFE0, s_active);

    // Bear Waker, Bubbling Bog, Cave of Dreams, Corrupted Jiggies, Dreamie, Gruntylvania, Nostalgia 64
    PutWord(0x8037C2D0, func_80294A4C());

    // Nostalgia 64
    for (s32 i = 0; i < BUTTON_max; i++) {
        PutWord(0x8037C310 + i * 4, bakey_heldCount(i));
    }

    // Banjo-Kazooie, Dreamie, Gruntilda's Mask, Jiggies of Time
    {
        s32 size = 0;
        u8* data = nullptr;
        ability_getSizeAndPtr(&size, &data);
        const u32* abilities = (const u32*)data; // learned, then used
        PutWord(0x8037C3A0, abilities[0]);
        PutWord(0x8037C3A4, abilities[1]);
    }

    // Snow Glow Village
    f32 position[3];
    player_getPosition(position);
    PutFloat(0x8037C5A0, position[0]);
    PutFloat(0x8037C5A4, position[1]);
    PutFloat(0x8037C5A8, position[2]);

    // Cave of Dreams
    PutByte(0x8037C670, s_length);

    // Banjo-Kazooie, Jiggies of Time
    PutFloat(0x8037D180, bsStoredState.longleg_timer);
    PutFloat(0x8037D184, bsStoredState.turbo_timer);
    PutByte(0x8037D188, bsStoredState.transformation);

    // Banjo-Kazooie, Fort Fun
    PutByte(0x8037D237, hideTurboTrainersModel);

    // Santa's Village
    PutWord(0x8037D8C0, ncCameraType);

    // Dreamie, Gruntilda's Mask. The digit gameSelect.c shows for the file.
    PutByte(0x8037DD4D, sFileTextGame < 0 ? 0 : '0' + SlotToFileIndex(sFileTextGame));

    // Banjo-Kazooie
    PutWord(0x8037DF68, chBottlesBonus_getPuzzleIndex());

    // Banjo-Kazooie and most hacks
    PutWord(0x8037E8E0, sGameState.unk0);
    PutWord(0x8037E8E4, sGameState.game_mode);
    PutFloat(0x8037E8E8, sGameState.unk8);
    PutWord(0x8037E8EC, sGameState.unkC);
    PutFloat(0x8037E8F0, sGameState.unk10);
    PutBytes(0x8037E8F4, sGameState.bytes, sizeof(sGameState.bytes));

    // Banjo-Kazooie, Cave of Dreams, Corrupted Jiggies, Fort Fun, Gruntilda's Mask, Grunty's Mansion, Gruntylvania,
    // Lair Witch Project, Snow Glow Village
    PutByte(0x80383158, s_dialogBin.unk0);
    PutWord(0x80383160, s_dialogBin.index);

    // Banjo-Kazooie and most hacks
    PutSaveBytes(0x803831A8, fileProgressFlag_getSizeAndPtr);

    // Banjo-Kazooie
    PutSaveBytes(0x803831D8, volatileFlag_getSizeAndPtr);

    // Banjo-Kazooie and most hacks
    PutBytes(0x803832C0, (const u8*)&jiggyscore, sizeof(jiggyscore)); // the collected and the active jiggies
    PutSaveBytes(0x803832E0, honeycombscore_getSizeAndPtr);

    // Dreamie. rc_client reads a 24-bit value as four bytes, and for the honeycomb scores the fourth is an unused byte
    // after them.
    PutByte(0x803832E7, 0);

    // Banjo-Kazooie and most hacks
    PutSaveBytes(0x803832F0, mumboscore_getSizeAndPtr);
    PutByte(0x80383300, sLevelState.entered_from_lair);
    PutByte(0x80383301, sLevelState.level);

    // The Gruntch. These are the unused bytes after sLevelState.
    PutHalf(0x80383302, 0);
    PutWord(0x80383304, 0);

    // Dreamie, Jiggies of Time
    PutHalf(0x80383340, core2_9B650_getCurrentMusicTrack());
    PutHalf(0x80383342, core2_9B650_getCurrentSecondaryMusicTrack());
    PutHalf(0x80383344, core2_9B650_getCurrentMusicFlags());

    // Banjo-Kazooie and most hacks
    for (s32 i = 0; i < 0x2C; i++) {
        PutWord(0x80385F30 + i * 4, D_80385F30[i]);
    }

    // Banjo-Kazooie and most hacks. The N64's array has 0xB scores. Ours is longer, and the extra ones land in the
    // unused bytes after it.
    PutSaveBytes(0x80385FF0, itemscore_noteScores_getSizeAndPtr);

    // Each of these is kept by one hack's code and read only by that hack's set.
    const char* id = RomhackConfig_GetIdentifier();
    if (id != nullptr && std::strcmp(id, "SnowGlowVillage") == 0) {
        const StopNSwop_Bitfield& sns = gSaveData.sns;
        PutHalf(0x80796C64, (sns.cEggPink & 1) << 5 | (sns.cEggCyan & 1) << 3 | (sns.cIceKey & 1) << 2);
    } else if (id != nullptr && std::strcmp(id, "FortFun") == 0) {
        PutByte(0x8037C5BD, FortFun_GetDeaths());
    } else if (id != nullptr && std::strcmp(id, "CorruptedJiggies") == 0) {
        u8 globalBlock[kGlobalFlagsSize];
        CorruptedJiggies_GetGlobalFlags(globalBlock);
        PutBytes(0x8073428C, globalBlock, sizeof(globalBlock));
        PutBytes(0x8073184C, globalBlock, sizeof(globalBlock));
    }
}

static RegisterShipInitFunc initFunc(RegisterHooks, { "BOOT" });

#endif
