#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "actor.h"

extern ActorInfo chSnowman;
extern ActorInfo sumusicNote;
extern u8 D_803858B0;    // skips sprites' size culling
extern s16 D_80364FE4[]; // static camera script 0x27
extern s32 D_80367684;   // the map a switch's reveal shows
}

namespace {

// Hubbs Village's notes go once its 50-note door is open, and draw at any distance
constexpr s32 kNoteMap = MAP_70_GL_CC_LOBBY;

void (*sNoteUpdate)(Actor*) = nullptr;
MarkerDrawFunc sNoteDraw = nullptr;

void HubbLands_NoteUpdate(Actor* self) {
    sNoteUpdate(self);
    if (gsworld_getMap() == kNoteMap && fileProgressFlag_get(FILEPROG_3A_NOTE_DOOR_50_OPEN)) {
        marker_despawn(self->marker);
    }
}

Actor* HubbLands_NoteDraw(ActorMarker* marker, Gfx** gfx, Mtx** mtx, Vtx** vtx) {
    if (gsworld_getMap() != kNoteMap) {
        return sNoteDraw(marker, gfx, mtx, vtx);
    }
    const u8 culling = D_803858B0;
    D_803858B0 = true;
    Actor* actor = sNoteDraw(marker, gfx, mtx, vtx);
    D_803858B0 = culling;
    return actor;
}

} // namespace

void CorruptedJiggies_EnableHubbLands() {
    REGISTER_LISTENER(OnSpawnableActorsReset, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        if (level_get() == LEVEL_6_LAIR && !func_802D6A38(MAP_27_FP_FREEZEEZY_PEAK)) {
            spawnableActorList_add(&chSnowman, actor_new,
                                   ACTOR_FLAG_UNKNOWN_5 | ACTOR_FLAG_UNKNOWN_6 | ACTOR_FLAG_UNKNOWN_10 |
                                       ACTOR_FLAG_UNKNOWN_25);
        }
    });

    sNoteUpdate = sumusicNote.update_func;
    sumusicNote.update_func = HubbLands_NoteUpdate;
    sNoteDraw = sumusicNote.draw_func;
    sumusicNote.draw_func = HubbLands_NoteDraw;

    REGISTER_VB_SHOULD(VB_MAP_MODEL_XLU_DRAW, EVENT_PRIORITY_NORMAL,
                       { *should = gsworld_getMap() != MAP_6E_GL_GV_LOBBY; });

    REGISTER_LISTENER(OnMapLoadStub, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        const s32 map = gsworld_getMap();
        D_80364FE4[3] = (map == MAP_75_GL_MMM_LOBBY && D_80367684 == MAP_75_GL_MMM_LOBBY) ? 9 : 0;
    });

    REGISTER_LISTENER(OnWitchSwitchJiggyMap, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnWitchSwitchJiggyMap*)event;
        if (ev->jiggyId == JIGGY_39_LAIR_MMM_WITCH_SWITCH) {
            *ev->map = MAP_75_GL_MMM_LOBBY;
        }
    });
}
