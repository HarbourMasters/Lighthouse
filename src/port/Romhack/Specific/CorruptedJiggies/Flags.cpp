#include <libultraship/bridge.h>
#include <algorithm>
#include <bitset>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

#include "save.h"

extern "C" {
#include "functions.h"

extern s32 gameNumber;
extern s32 D_80367684; // the map a switch's reveal shows
extern SaveData gameFile_saveData[4];
extern s8 gameFile_GameIdToFileIdMap[4];
}

static_assert(sizeof(CorruptedJiggiesFileData) <= ROMHACK_SAVE_DATA_SIZE);

namespace {

constexpr s32 kGameCount = 3;
constexpr s32 kBankFlagCount = 0x800;
constexpr s32 kPlayStartMap = 0x3F;

std::bitset<kBankFlagCount> sMapFlags;
std::bitset<kBankFlagCount> sLevelFlags;
std::bitset<kBankFlagCount> sPlayFlags;
std::bitset<kBankFlagCount> sSessionFlags;
s32 sFlagsMap = -1; // the map the map flags belong to

// Read from a file's save once, since quitting without saving keeps them
struct FileFlags {
    bool loaded;
    u8 bits[sizeof(CorruptedJiggiesFileData::flags)];
};
FileFlags sFileFlags[kGameCount];

bool Flags_InRange(s32 flag, s32 count) {
    return flag >= 0 && flag < count;
}

s32 Flags_Game() {
    return Flags_InRange(gameNumber, kGameCount) ? gameNumber : 0;
}

s32 Flags_FileSlot(s32 game) {
    const s32 slot = gameFile_GameIdToFileIdMap[game];
    return Flags_InRange(slot, kSlotCount) ? slot : game;
}

u8* Flags_FileBits(s32 game) {
    FileFlags& file = sFileFlags[game];
    return file.loaded ? file.bits : CorruptedJiggies_FileData(Flags_FileSlot(game)).flags;
}

} // namespace

CorruptedJiggiesFileData& CorruptedJiggies_FileData(s32 slot) {
    return *(CorruptedJiggiesFileData*)gameFile_saveData[slot].shipSaveData.romhack.data;
}

bool CorruptedJiggies_GetFileFlag(s32 flag) {
    if (!Flags_InRange(flag, kFileFlagCount)) {
        return false;
    }
    return (Flags_FileBits(Flags_Game())[flag >> 3] >> (flag & 7)) & 1;
}

void CorruptedJiggies_SetFileFlag(s32 flag, bool set) {
    if (!Flags_InRange(flag, kFileFlagCount)) {
        return;
    }
    u8& bits = Flags_FileBits(Flags_Game())[flag >> 3];
    bits = set ? (bits | (1 << (flag & 7))) : (bits & ~(1 << (flag & 7)));
}

void CorruptedJiggies_LoadFileFlags(const CorruptedJiggiesFileData& data) {
    FileFlags& file = sFileFlags[Flags_Game()];
    if (!file.loaded) {
        file.loaded = true;
        std::copy_n(data.flags, sizeof(file.bits), file.bits);
    }
}

void CorruptedJiggies_SaveFileFlags(CorruptedJiggiesFileData& data) {
    std::copy_n(Flags_FileBits(Flags_Game()), sizeof(data.flags), data.flags);
}

void CorruptedJiggies_GetGlobalFlags(u8* globalBlock) {
    std::fill_n(globalBlock, kGlobalFlagsSize, 0);
    for (s32 game = 0; game < kGameCount; game++) {
        CorruptedJiggies_PackFileFlags(Flags_FileBits(game), game, globalBlock);
    }
}

bool CorruptedJiggies_GetMapFlag(s32 flag) {
    return Flags_InRange(flag, kBankFlagCount) && sMapFlags[flag];
}

void CorruptedJiggies_SetMapFlag(s32 flag, bool set) {
    if (Flags_InRange(flag, kBankFlagCount)) {
        sMapFlags[flag] = set;
    }
}

bool CorruptedJiggies_GetLevelFlag(s32 flag) {
    return Flags_InRange(flag, kBankFlagCount) && sLevelFlags[flag];
}

void CorruptedJiggies_SetLevelFlag(s32 flag, bool set) {
    if (Flags_InRange(flag, kBankFlagCount)) {
        sLevelFlags[flag] = set;
    }
}

bool CorruptedJiggies_GetPlayFlag(s32 flag) {
    return Flags_InRange(flag, kBankFlagCount) && sPlayFlags[flag];
}

void CorruptedJiggies_SetPlayFlag(s32 flag, bool set) {
    if (Flags_InRange(flag, kBankFlagCount)) {
        sPlayFlags[flag] = set;
    }
}

bool CorruptedJiggies_GetSessionFlag(s32 flag) {
    return Flags_InRange(flag, kBankFlagCount) && sSessionFlags[flag];
}

void CorruptedJiggies_SetSessionFlag(s32 flag, bool set) {
    if (Flags_InRange(flag, kBankFlagCount)) {
        sSessionFlags[flag] = set;
    }
}

void CorruptedJiggies_EnableFlags() {
    REGISTER_LISTENER(OnMapLoadStub, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        const s32 map = gsworld_getMap();
        if (map == sFlagsMap && map != MAP_2E_MMM_HONEYCOMB_ROOM) {
            return;
        }
        if (sFlagsMap == kPlayStartMap) {
            sPlayFlags.reset();
        }
        if (map == D_80367684) {
            return;
        }
        sFlagsMap = map;
        sMapFlags.reset();
    });

    REGISTER_LISTENER(OnGameErase, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        const s32 game = ((OnGameErase*)event)->gameNum;
        if (Flags_InRange(game, kGameCount)) {
            sFileFlags[game] = {};
        }
    });

    // Even when the level keeps its state
    REGISTER_LISTENER(OnLevelLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) { sLevelFlags.reset(); });
}
