#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/nc/camera.h"
#include "core2/timedfunc.h"

extern f32 D_8037C5B0[3]; // the player's position

void func_8025A55C(s32 volume, s32 rate, s32 track); // fades a music slot
void func_8029CBC4(void);                            // brings the level's music back
}

namespace {

constexpr s32 kStingerMap = MAP_6E_GL_GV_LOBBY;
constexpr s32 kStingerNode = 0xD;
constexpr f32 kStingerSpot[3] = { 2.0f, 0.0f, -4048.0f };
constexpr f32 kStingerRadius = 600.0f;
constexpr s32 kStingerTrack = 0x19;

// sStinger's bits
constexpr u8 kMusicDucked = 0x08; // the map's music waits for the player to leave
constexpr u8 kSpotPlaying = 0x10; // the spot's stinger runs
constexpr u8 kSpotPlayed = 0x20;  // until the player leaves the spot
constexpr u8 kNodePlayed = 0x40;  // the node's stinger has played on this visit
constexpr u8 kKeptOnNewMap = kMusicDucked | kNodePlayed;

s32 sStaticNode = -1; // the static camera's node since the map loaded
u8 sStinger = 0;
s32 sStingerLastMap = -1;

void Stinger_Play() {
    func_8025A55C(0, 4000, 0xC);
    timedFunc_set_0(0.2f, [] { coMusicPlayer_playMusic((enum comusic_e)kStingerTrack, -1); });
}

// Static camera node 0xD, or walking near one spot, plays track 0x19 over the map's music
void Stinger_Tick() {
    const s32 map = gsworld_getMap() & 0xFF;
    if (map != sStingerLastMap) {
        sStingerLastMap = map;
        sStinger &= kKeptOnNewMap;
    }
    if (map != kStingerMap) {
        sStinger &= ~kNodePlayed;
        if (sStinger & kMusicDucked) {
            func_8029CBC4();
            sStinger &= ~kMusicDucked;
        }
        return;
    }
    if (!(sStinger & kNodePlayed) && sStaticNode == kStingerNode) {
        sStinger |= kNodePlayed;
        Stinger_Play();
        sStinger |= kMusicDucked;
    }
    f32 spot[3] = { kStingerSpot[0], kStingerSpot[1], kStingerSpot[2] };
    if (ml_vec3f_distance(spot, D_8037C5B0) < kStingerRadius) {
        if (!(sStinger & kSpotPlayed)) {
            sStinger |= kSpotPlayed | kSpotPlaying;
            Stinger_Play();
            timedFunc_set_0(3.7f, [] {
                func_8029CBC4();
                sStinger &= ~kSpotPlaying;
            });
        }
    } else if (!(sStinger & kSpotPlaying)) {
        sStinger &= ~kSpotPlayed;
    }
}

} // namespace

void CorruptedJiggies_EnableStinger() {
    REGISTER_LISTENER(CameraRotationAuthored, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (CameraRotationAuthored*)event;
        if (ev->source == CAMERA_TYPE_3_STATIC) {
            sStaticNode = ev->id;
        }
    });
    REGISTER_LISTENER(OnMapLoadStub, EVENT_PRIORITY_NORMAL, [](IEvent*) { sStaticNode = -1; });
    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_NORMAL, [](IEvent*) { Stinger_Tick(); });
}
