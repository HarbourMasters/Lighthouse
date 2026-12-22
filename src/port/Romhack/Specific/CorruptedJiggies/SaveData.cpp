#include <libultraship/bridge.h>
#include <algorithm>
#include <cstring>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"
#include "port/Save/Types.h"

#include "save.h"

extern "C" {
#include "functions.h"

extern SaveData gameFile_saveData[4];
extern u8 sItemscoreNoteScores[0xE];
}

namespace {

constexpr s32 kLairNoteScoreFlag = 0x27; // four file flags, low bit first
constexpr s32 kLairNoteScoreFlagCount = 4;

// The N64 save times a twelfth level, so everything past the times sits 2 bytes later in a slot
constexpr s32 kSlotHeader = 2; // magic, slot index
constexpr s32 kTwelfthTime = TIME_OFFSET + TIME_SIZE;
constexpr s32 kPastTimesSize = sizeof(SaveData::data) - kTwelfthTime;

f32 sAvalarTime = 0.0f;

void SaveData_Load(CorruptedJiggiesFileData& data) {
    CorruptedJiggies_LoadFileFlags(data);
    u8 score = 0;
    for (s32 i = 0; i < kLairNoteScoreFlagCount; i++) {
        score |= CorruptedJiggies_GetFileFlag(kLairNoteScoreFlag + i) << i;
    }
    sItemscoreNoteScores[LEVEL_6_LAIR] = score;
    sAvalarTime = data.time;
}

void SaveData_Save(CorruptedJiggiesFileData& data) {
    for (s32 i = 0; i < kLairNoteScoreFlagCount; i++) {
        CorruptedJiggies_SetFileFlag(kLairNoteScoreFlag + i, (sItemscoreNoteScores[LEVEL_6_LAIR] >> i) & 1);
    }
    CorruptedJiggies_SaveFileFlags(data);
    data.time = (u16)sAvalarTime;
}

} // namespace

// The global block holds each game's file flags back to back, low bit first
void CorruptedJiggies_ImportSave(SaveData& save, const u8* slot, const u8* globalBlock, s32 game) {
    auto& file = *(CorruptedJiggiesFileData*)save.shipSaveData.romhack.data;
    const u8* data = slot + kSlotHeader;
    file.time = (u16)((data[kTwelfthTime] << 8) | data[kTwelfthTime + 1]);
    std::memcpy(&save.data[kTwelfthTime], &data[kTwelfthTime + 2], kPastTimesSize);
    for (s32 i = 0; i < kFileFlagCount; i++) {
        const s32 bit = game * kFileFlagCount + i;
        file.flags[i >> 3] |= ((globalBlock[bit >> 3] >> (bit & 7)) & 1) << (i & 7);
    }
}

void CorruptedJiggies_PackFileFlags(const u8* flags, s32 game, u8* globalBlock) {
    for (s32 i = 0; i < kFileFlagCount; i++) {
        const s32 bit = game * kFileFlagCount + i;
        const bool set = (flags[i >> 3] >> (i & 7)) & 1;
        u8& bits = globalBlock[bit >> 3];
        bits = set ? (bits | (1 << (bit & 7))) : (bits & ~(1 << (bit & 7)));
    }
}

void CorruptedJiggies_ExportSave(const SaveData& save, u8* slot, u8* globalBlock, s32 game) {
    const auto& file = *(const CorruptedJiggiesFileData*)save.shipSaveData.romhack.data;
    u8* data = slot + kSlotHeader;
    std::memmove(&data[kTwelfthTime + 2], &data[kTwelfthTime], kPastTimesSize);
    data[kTwelfthTime] = (u8)(file.time >> 8);
    data[kTwelfthTime + 1] = (u8)file.time;
    CorruptedJiggies_PackFileFlags(file.flags, game, globalBlock);
}

void CorruptedJiggies_EnableSaveData() {
    REGISTER_LISTENER(OnSaveLoad, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        const s32 slot = (s32)((SaveData*)((OnSaveLoad*)event)->saveData - gameFile_saveData);
        if (slot >= 0 && slot < kSlotCount) {
            SaveData_Load(CorruptedJiggies_FileData(slot));
        }
    });

    REGISTER_LISTENER(OnGameSave, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        const s32 slot = ((OnGameSave*)event)->fileNum;
        if (slot >= 0 && slot < kSlotCount) {
            SaveData_Save(CorruptedJiggies_FileData(slot));
        }
    });

    REGISTER_LISTENER(OnTimeScoreGet, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnTimeScoreGet*)event;
        if (ev->level == kAvalarLevel) {
            ev->result = (u16)sAvalarTime;
            event->Cancelled = true;
        }
    });

    REGISTER_LISTENER(OnTimeScoreTotal, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        s32* total = ((OnTimeScoreTotal*)event)->total;
        *total = (s32)((f32)*total + sAvalarTime);
    });

    // Vanilla only times levels below 0xC
    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        if (level_get() == kAvalarLevel && CorruptedJiggies_InPlay()) {
            sAvalarTime = std::clamp(sAvalarTime + time_getDelta(), 1.0f, 65535.0f);
        }
    });
}
