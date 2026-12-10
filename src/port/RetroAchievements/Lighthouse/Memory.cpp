#ifdef USE_RETROACHIEVEMENTS

#include <cstring>

#include <libultraship/libultra.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/RetroAchievements/RetroAchievements.h"
#include "port/RetroAchievements/ShadowRdram.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/ShipInit.hpp"

#include "functions.h"
#include "core2/abilityprogress.h"
#include "core2/fileprogress.h"

extern "C" {
#include "core1/sns.h"

extern s32 D_80385F30[0x2C]; // item counts, indexed by enum item_e
extern CoMusic* comusicTracks;
extern s32 gameNumber;
extern u8 hideTurboTrainersModel;
extern s32 ncCameraType;
extern ActorArray* suBaddieActorArray;
int bakey_heldCount(s32 button_indx);
s32 core2_9B650_getCurrentMusicFlags(void);

// Mirrors of anonymous structs in gameloop.c, binload.c, world_reset.c, bsStoredState.c and jiggyscore.c.
struct GameStateLayout {
    s32 unk0;
    s32 game_mode;
    f32 unk8;
    s32 unkC;
    f32 unk10;
    u8 bytes[9]; // transition, map, exit, map_transition, reset_level, map_transition_style, unk1A, unk1B,
                 // keep_level_state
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

using namespace RetroAchievements::ShadowRdram;

namespace {

const s32 kNoPosition[3] = {};
const s32* sPlayerPosition = kNoPosition; // audio_ambience.c's, from VB_AMBIENCE_MAP_UPDATE
s32 sFileTextGame = -1;                   // the file gameSelect.c last wrote its text for
bool sGameStarted = false;

void PutSaveBytes(uint32_t n64, void (*getSizeAndPtr)(s32*, u8**)) {
    s32 size = 0;
    u8* data = nullptr;
    getSizeAndPtr(&size, &data);
    PutBytes(n64, data, size);
}

// IDO fills bitfields from the top bit and PC compilers from the bottom.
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

// Steel Lungs follows suBaddieActorArray to the CC key. This stand-in array, at unused addresses, holds only the key,
// in slot 0 after the 8-byte header. The other slots fail to read, which rc_client takes as 0.
constexpr uint32_t kActorArray = 0x80700000;
constexpr uint32_t kKeySlot = kActorArray + 8;
constexpr uint32_t kKeyInfo = 0x80710000;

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

// musicplayer.c's comusicTracks, a heap array. The Gruntch, New Snow Glow Village and Bubbling Bog Redone sets read its
// address, and Snow Glow reads track ids at fixed addresses in it. On hardware those hacks hold it at 0x800AD440 from
// boot, and at 0x800AD410 after rebooting to start a file. Lighthouse doesn't reboot, so OnGameStart stands in for it.
constexpr uint32_t kBootTracks = 0x800AD440;
constexpr uint32_t kGameTracks = 0x800AD410;

// Every field but the unk18 freelist pointer, at the N64's offsets, since a set loaded at file select checks addresses
// against the boot layout.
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
    COND_VB_SHOULD(VB_AMBIENCE_MAP_UPDATE, EVENT_PRIORITY_LOW, true, { sPlayerPosition = va_arg(args, s32*); });
    COND_HOOK(OnLoadFileSelect, EVENT_PRIORITY_NORMAL, true, [](IEvent*) { sFileTextGame = gameNumber; });
    COND_HOOK(OnGameStart, EVENT_PRIORITY_NORMAL, true, [](IEvent*) { sGameStarted = true; });
}

} // namespace

void RetroAchievements::Port::UpdateMemory() {
    // Addresses are US 1.0's, from the decomp's symbol map.

    // libultra's TLB miss vector, lui k0, %hi(__osException). Jiggies of Time's set names a byte of it as an operand
    // rcheevos drops, but rc_client still checks the address.
    PutWord(0x80000000, 0x3C1A8027);

    {
        const uint32_t tracks = comusicTracks == nullptr ? 0 : sGameStarted ? kGameTracks : kBootTracks;
        PutWord(0x80276E30, tracks);
        for (s32 i = 0; tracks != 0 && i < NUM_MUSIC_SLOTS; i++) {
            PutCoMusic(tracks + i * 0x54, comusicTracks[i]);
        }
    }

    PutWord(0x80283400, StopNSwopWord());
    PutWord(0x802806F8, sPlayerPosition[0]);
    PutWord(0x802806FC, sPlayerPosition[1]);
    PutWord(0x80280700, sPlayerPosition[2]);

    PutHalf(0x8028189A, musicSlot_getTrack(0));

    PutWord(0x8037DF68, chBottlesBonus_getPuzzleIndex());
    PutWord(0x8037C2D0, func_80294A4C());

    for (s32 i = 0; i < BUTTON_max; i++) {
        PutWord(0x8037C310 + i * 4, bakey_heldCount(i));
    }

    {
        s32 size = 0;
        u8* data = nullptr;
        ability_getSizeAndPtr(&size, &data);
        u32 abilities[2];
        std::memcpy(abilities, data, sizeof(abilities));
        PutWord(0x8037C3A0, abilities[0]);
        PutWord(0x8037C3A4, abilities[1]);
    }

    f32 position[3];
    player_getPosition(position);
    PutFloat(0x8037C5A0, position[0]);
    PutFloat(0x8037C5A4, position[1]);
    PutFloat(0x8037C5A8, position[2]);
    PutFloat(0x8037D180, bsStoredState.longleg_timer);
    PutFloat(0x8037D184, bsStoredState.turbo_timer);
    PutByte(0x8037D188, bsStoredState.transformation);
    PutByte(0x8037D237, hideTurboTrainersModel);
    PutWord(0x8037D8C0, ncCameraType);
    PutByte(0x8037DD4D, sFileTextGame < 0 ? 0 : "132"[sFileTextGame]);
    PutWord(0x8037E8E0, sGameState.unk0);
    PutWord(0x8037E8E4, sGameState.game_mode);
    PutFloat(0x8037E8E8, sGameState.unk8);
    PutWord(0x8037E8EC, sGameState.unkC);
    PutFloat(0x8037E8F0, sGameState.unk10);
    PutBytes(0x8037E8F4, sGameState.bytes, sizeof(sGameState.bytes));
    PutSaveBytes(0x803831A8, fileProgressFlag_getSizeAndPtr);
    PutSaveBytes(0x803831D8, volatileFlag_getSizeAndPtr);
    PutByte(0x80383158, s_dialogBin.unk0);
    PutWord(0x80383160, s_dialogBin.index);
    PutSaveBytes(0x803832C0, jiggyscore_getSizeAndPtr);
    PutBytes(0x803832CD, jiggyscore.D_803832CD, sizeof(jiggyscore.D_803832CD));
    PutSaveBytes(0x803832E0, honeycombscore_getSizeAndPtr);
    PutSaveBytes(0x803832F0, mumboscore_getSizeAndPtr);
    PutByte(0x80383300, sLevelState.entered_from_lair);
    PutByte(0x80383301, sLevelState.level);
    PutHalf(0x80383302, 0);
    PutWord(0x80383304, 0);

    const Actor* key = FindClankerKey();
    PutWord(0x8036E560, kActorArray);
    PutWord(kKeySlot + 0x12C, key != nullptr ? kKeyInfo : 0);
    PutHalf(kKeyInfo + 2, ACTOR_3C_CC_KEY);
    PutByte(kKeySlot + 0x7F, key != nullptr ? ((const u8*)&key->local)[3] : 0);
    PutHalf(0x80383340, core2_9B650_getCurrentMusicTrack());
    PutHalf(0x80383342, core2_9B650_getCurrentSecondaryMusicTrack());
    PutHalf(0x80383344, core2_9B650_getCurrentMusicFlags());

    for (s32 i = 0; i < 0x2C; i++) {
        PutWord(0x80385F30 + i * 4, D_80385F30[i]);
    }
    s32 size = 0;
    u8* noteScores = nullptr;
    itemscore_noteScores_getSizeAndPtr(&size, &noteScores);
    PutBytes(0x80385FF0, noteScores, 0xB); // the N64's array; the port's is 0xE

    const char* hack = RomhackConfig_GetIdentifier();
    if (hack != nullptr && std::strcmp(hack, "SnowGlowVillage") == 0) {
        const StopNSwop_Bitfield& sns = gSaveData.sns;
        PutHalf(0x80796C64, (sns.cEggPink & 1) << 5 | (sns.cEggCyan & 1) << 3 | (sns.cIceKey & 1) << 2);
    }
}

static RegisterShipInitFunc initFunc(RegisterHooks);

#endif
