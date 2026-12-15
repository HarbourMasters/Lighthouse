#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Shared/HackShared.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core1/midichannel.h"
#include "core1/music.h"
}

namespace {

struct AmbienceMask {
    s32 map;
    u16 surface;
    u16 underwater;
};

constexpr AmbienceMask kAmbienceMasks[] = {
    { MAP_1_SM_SPIRAL_MOUNTAIN, 0xFFFF, 0x9000 },
    { MAP_2_MM_MUMBOS_MOUNTAIN, 0x103F, 0x0200 },
    { MAP_25_MMM_WELL, 0xCFFF, 0x1000 },
    { MAP_34_RBB_ENGINE_ROOM, 0x43FE, 0x0800 },
    { MAP_36_RBB_BOATHOUSE, 0x00FE, 0x0800 },
    { MAP_69_GL_MM_LOBBY, 0x41FF, 0xFFFF },
    { MAP_6A_GL_TTC_AND_CC_PUZZLE, 0x81FF, 0xFFFF },
    { MAP_6B_GL_180_NOTE_DOOR, 0x81BF, 0x8800 },
    { MAP_6E_GL_GV_LOBBY, 0x81FF, 0xFFFF },
    { MAP_6F_GL_FP_LOBBY, 0x81BF, 0xFFFF },
    { MAP_75_GL_MMM_LOBBY, 0xD800, 0xFFFF },
    { MAP_76_GL_640_NOTE_DOOR, 0x81BF, 0x8200 },
};
constexpr u16 kAllChannels = 0xFFFF;
constexpr f32 kMaskSpeed = 3.0f;
constexpr f32 kFileSelectMaskSpeed = 0.5f;

constexpr MusicZone kMusicZones[] = {
    { MAP_2_MM_MUMBOS_MOUNTAIN, { -454.0f, -8.0f, 2597.0f }, 800.0f, 600.0f, 0x98 },
};

constexpr s32 kMusicGroups[][2] = {
    { MAP_79_GL_CCW_LOBBY, MAP_44_CCW_SUMMER },
    { MAP_15_GV_WATER_PYRAMID, MAP_8D_MMM_INSIDE_LOGGO },
    { MAP_31_RBB_RUSTY_BUCKET_BAY, MAP_34_RBB_ENGINE_ROOM },
    { MAP_1B_MMM_MAD_MONSTER_MANSION, MAP_1D_MMM_CELLAR },
    { MAP_B_CC_CLANKERS_CAVERN, MAP_46_CCW_WINTER },
};
constexpr WarpMusicGroup kWarpMusicGroups[] = {
    { kMusicGroups[0], 2 }, { kMusicGroups[1], 2 }, { kMusicGroups[2], 2 },
    { kMusicGroups[3], 2 }, { kMusicGroups[4], 2 },
};

s32* sTrackVolumes = nullptr; // [main track, second track, main volume, second volume]

bool Music_SameGroup(s32 a, s32 b) {
    for (const auto& group : kMusicGroups) {
        if ((group[0] == a || group[1] == a) && (group[0] == b || group[1] == b)) {
            return true;
        }
    }
    return false;
}

void Music_SetMask() {
    const s32 map = gsworld_getMap();
    if (map == MAP_91_FILE_SELECT) {
        musicSlot_stepToChannelMask(0, kAllChannels, kFileSelectMaskSpeed);
        return;
    }
    const bool underwater = player_getWaterState() == BSWATERGROUP_2_UNDERWATER;
    for (const AmbienceMask& mask : kAmbienceMasks) {
        if (mask.map == map) {
            musicSlot_stepToChannelMask(0, underwater ? mask.underwater : mask.surface, kMaskSpeed);
            return;
        }
    }
    musicSlot_stepToChannelMask(0, kAllChannels, kMaskSpeed);
}

} // namespace

// A note jingle leaves the music at the jingle's volume until the next map
void CorruptedJiggies_LowerMusic() {
    if (sTrackVolumes == nullptr) {
        return;
    }
    const s32 volume = gcMusic_getDefaultVolumeForTrack(COMUSIC_9_NOTE_COLLECTED);
    sTrackVolumes[2] = volume;
    if (sTrackVolumes[1] >= 0) {
        sTrackVolumes[3] = volume;
    }
    midichannel_func_8024A9EC(0);
}

void CorruptedJiggies_EnableMusic() {
    // In place of vanilla's per-map ambience on every map
    REGISTER_VB_SHOULD(VB_AMBIENCE_MAP_UPDATE, EVENT_PRIORITY_NORMAL, {
        s32* playerPos = va_arg(args, s32*);
        s32* trackId = va_arg(args, s32*);
        sTrackVolumes = trackId;
        Music_SetMask();
        HackShared_UpdateMusicZones(kMusicZones, playerPos, trackId);
        *should = false;
    });
    // The mask is set on the frames vanilla skips its update too
    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_NORMAL, [](IEvent*) { Music_SetMask(); });

    HackShared_EnableWarpMusicGroups(kWarpMusicGroups);
    // A level unloading between a group's maps keeps its music too
    REGISTER_VB_SHOULD(VB_LEVEL_UNLOAD_STOP_MUSIC, EVENT_PRIORITY_NORMAL, {
        if (Music_SameGroup(gsworld_getMap(), GetCurrentMap())) {
            *should = false;
        }
    });
}
