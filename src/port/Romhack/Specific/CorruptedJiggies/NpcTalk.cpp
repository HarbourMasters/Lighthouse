#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/timedfunc.h"

extern f32 D_8037C5B0[3]; // the player's position

void player_walkToPosition(f32 position[3], f32 duration, void (*callback)(ActorMarker*), ActorMarker* marker);
}

namespace {

constexpr f32 kFacingWithin = 35.0f;
constexpr f32 kAskRadius = 300.0f;
constexpr f32 kCameraDelay = 0.5f;
constexpr f32 kWalkDuration = 1.0f;
constexpr f32 kDialogPoll = 0.5f;
// ShowDialog flags; a first meeting can't be skipped
constexpr s32 kFirstFlags = 0xF;
constexpr s32 kAgainFlags = 0xD;

// Asked with B within radius of spot
struct Talk {
    s32 map;
    f32 spot[3];
    f32 radius;
    s32 text;
    f32 lookAt[3]; // where the NPC stands
    s32 camera;
};

constexpr Talk kTalks[] = {
    { MAP_D_BGS_BUBBLEGLOOP_SWAMP, { 2578, 90, -5211 }, 150, 0xDFD, { 2095, 340, -5171 }, 5 },
    { MAP_27_FP_FREEZEEZY_PEAK, { 1663, -1564, 5098 }, 80, 0xA23, { 1658, -1466, 5238 }, 0xC },
    { MAP_64_CCW_WINTER_NABNUTS_WATER_SUPPLY, { -383, 63, -165 }, 100, 0xE03, { -343, 229, -358 }, 7 },
};

struct FormLine {
    s32 text;
    enum file_progress_e metFlag;
};

struct FormTalk {
    s32 map;
    f32 spot[3];
    f32 radius;
    f32 lookAt[3];
    f32 walkTo[3];
    s32 camera;
    FormLine banjo;
    FormLine croc;
};

constexpr FormTalk kFormTalks[] = {
    { MAP_34_RBB_ENGINE_ROOM,
      { -6081, 899, -3332 },
      400,
      { -6061, 901, -3194 },
      { -5910, 896, -3704 },
      0,
      { 0xA79, FILEPROG_4B_GREEN_CAULDRON_1_ACTIVE },
      { 0xA7A, FILEPROG_4C_GREEN_CAULDRON_2_ACTIVE } },
    { MAP_3A_RBB_BOSS_BOOM_BOX,
      { -1894, 404, 1808 },
      300,
      { -1880, 405, 1922 },
      { -2005, 402, 1774 },
      6,
      { 0xA7E, FILEPROG_4D_RED_CAULDRON_1_ACTIVE },
      { 0xA7E, FILEPROG_4D_RED_CAULDRON_1_ACTIVE } },
};

struct MeetTalk {
    s32 map;
    f32 lookAt[3];
    s32 metFlag;
    f32 meetSpot[3];
    f32 meetRadius;
    s32 meetText;
    s32 text;
    s32 state;
    s32 camera;
    bool walks;
    f32 walkTo[3];
};

constexpr MeetTalk kMeetTalks[] = {
    { MAP_3C_RBB_KITCHEN,
      { -2587, 609, 3503 },
      0,
      { -2367, 686, 3751 },
      300,
      0xE3C,
      0xE3D,
      BS_73_UNKNOWN,
      5,
      true,
      { -2410, 546, 3708 } },
    { MAP_44_CCW_SUMMER, { -5010, 19, -2741 }, 1, { -4785, 23, -2966 }, 400, 0x1139, 0xFA6, 0, 0x10, false, {} },
};

struct SpotLine {
    s32 map;
    f32 spot[3];
    f32 radius;
    s32 text;
    s32 flags;
};

constexpr SpotLine kSaveSpot = { MAP_B_CC_CLANKERS_CAVERN, { -2509, 240, -3528 }, 350, 0xD2B, 0xF };
constexpr s32 kSaveSpotFlag = 3; // file flag
constexpr SpotLine kVisitSpot = { MAP_2A_MMM_FEATHER_ROOM, { 2200, -2, -69 }, 260, 0xC16, 0xE };

struct Line {
    s32 text;
    s32 state;
    const f32* lookAt;
    bool first;
};

Line sLine = {};
bool sTalking = false;
bool sVisitSpotSaid = false;

bool NpcTalk_Near(const f32 point[3], f32 radius) {
    return CorruptedJiggies_Distance(point, D_8037C5B0) < radius;
}

void NpcTalk_WaitDialog() {
    if (gcdialog_hasCurrentTextId()) {
        timedFunc_set_0(kDialogPoll, NpcTalk_WaitDialog);
        return;
    }
    ncStaticCamera_exit();
    sTalking = false;
}

void NpcTalk_Say() {
    if (sLine.state != 0) {
        bs_setState((enum bs_e)sLine.state);
    }
    f32 lookAt[3] = { sLine.lookAt[0], sLine.lookAt[1], sLine.lookAt[2] };
    CorruptedJiggies_ShowDialog(sLine.text, sLine.first ? kFirstFlags : kAgainFlags, lookAt);
    NpcTalk_WaitDialog();
}

// The line follows at once, or once the player has walked to walkTo
void NpcTalk_Start(const Line& line, s32 camera, f32 cameraDelay, const f32* walkTo) {
    sLine = line;
    sTalking = true;
    timed_setStaticCameraToNode(cameraDelay, camera);
    if (walkTo == nullptr) {
        timedFunc_set_0(0.0f, NpcTalk_Say);
        return;
    }
    f32 to[3] = { walkTo[0], walkTo[1], walkTo[2] };
    player_walkToPosition(
        to, kWalkDuration, [](ActorMarker*) { NpcTalk_Say(); }, nullptr);
}

void NpcTalk_Ask(const Talk& talk) {
    if (NpcTalk_Near(talk.spot, talk.radius) && CorruptedJiggies_PlayerAsks()) {
        NpcTalk_Start({ talk.text, BS_73_UNKNOWN, talk.lookAt, false }, talk.camera, 0.0f, nullptr);
    }
}

void NpcTalk_AskForm(const FormTalk& talk) {
    const enum transformation_e form = bsStoredState_getTransformation();
    if ((form != TRANSFORM_1_BANJO && form != TRANSFORM_5_CROC) || !NpcTalk_Near(talk.spot, talk.radius)) {
        return;
    }
    const bool croc = form == TRANSFORM_5_CROC;
    const FormLine& said = croc ? talk.croc : talk.banjo;
    const bool first = !fileProgressFlag_get(said.metFlag);
    if (first) {
        fileProgressFlag_set(said.metFlag, true);
    } else if (!CorruptedJiggies_PlayerAsks() || !CorruptedJiggies_PlayerFacing(talk.lookAt, kFacingWithin)) {
        return;
    }
    NpcTalk_Start({ said.text, croc ? BS_8D_CROC_LOCKED : BS_73_UNKNOWN, talk.lookAt, first }, talk.camera,
                  kCameraDelay, talk.walkTo);
}

void NpcTalk_Meet(const MeetTalk& talk) {
    const bool first = !CorruptedJiggies_GetFileFlag(talk.metFlag) && NpcTalk_Near(talk.meetSpot, talk.meetRadius);
    if (first) {
        CorruptedJiggies_SetFileFlag(talk.metFlag, true);
    } else if (!CorruptedJiggies_PlayerAsks() || !NpcTalk_Near(talk.lookAt, kAskRadius) ||
               !CorruptedJiggies_PlayerFacing(talk.lookAt, kFacingWithin)) {
        return;
    }
    NpcTalk_Start({ first ? talk.meetText : talk.text, talk.state, talk.lookAt, first }, talk.camera, kCameraDelay,
                  talk.walks ? talk.walkTo : nullptr);
}

bool NpcTalk_Reached(const SpotLine& line, s32 map) {
    return map == line.map && NpcTalk_Near(line.spot, line.radius);
}

void NpcTalk_Tick() {
    if (!CorruptedJiggies_InPlay()) {
        return;
    }
    // The podiums' remove-all and place-all tutorials count as seen
    if (!fileProgressFlag_get(FILEPROG_DF_CAN_REMOVE_ALL_PUZZLE_PIECES)) {
        fileProgressFlag_set(FILEPROG_DF_CAN_REMOVE_ALL_PUZZLE_PIECES, true);
    }
    if (!fileProgressFlag_get(FILEPROG_E0_CAN_PLACE_ALL_PUZZLE_PIECES)) {
        fileProgressFlag_set(FILEPROG_E0_CAN_PLACE_ALL_PUZZLE_PIECES, true);
    }
    if (gcdialog_hasCurrentTextId() || sTalking) {
        return;
    }
    const s32 map = gsworld_getMap();
    for (const Talk& talk : kTalks) {
        if (talk.map == map) {
            NpcTalk_Ask(talk);
        }
    }
    for (const FormTalk& talk : kFormTalks) {
        if (talk.map == map) {
            NpcTalk_AskForm(talk);
        }
    }
    for (const MeetTalk& talk : kMeetTalks) {
        if (talk.map == map) {
            NpcTalk_Meet(talk);
        }
    }
    if (!CorruptedJiggies_GetFileFlag(kSaveSpotFlag) && NpcTalk_Reached(kSaveSpot, map)) {
        CorruptedJiggies_SetFileFlag(kSaveSpotFlag, true);
        CorruptedJiggies_ShowDialog(kSaveSpot.text, kSaveSpot.flags);
    }
    if (!sVisitSpotSaid && NpcTalk_Reached(kVisitSpot, map)) {
        sVisitSpotSaid = true;
        CorruptedJiggies_ShowDialog(kVisitSpot.text, kVisitSpot.flags);
    }
}

} // namespace

void CorruptedJiggies_EnableNpcTalk() {
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { NpcTalk_Tick(); });
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        sVisitSpotSaid = false;
        sTalking = false;
    });
}
