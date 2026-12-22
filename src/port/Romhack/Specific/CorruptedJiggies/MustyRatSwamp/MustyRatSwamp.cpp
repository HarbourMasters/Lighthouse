#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"

extern ActorInfo D_8038E3BC; // cutscene Klungo
}

namespace {

constexpr s32 kKlungoMap = MAP_34_RBB_ENGINE_ROOM;
constexpr s32 kInnardsMap = MAP_3A_RBB_BOSS_BOOM_BOX;
constexpr f32 kKlungoMouth[3] = { -6053.0f, 901.0f, -3224.0f };
constexpr f32 kKlungoMouthRadius = 150.0f;

ActorAnimationInfo sKlungoAnims[] = { { 0, 0.0f }, { ASSET_2B7_ANIM_unk, 1.0f } };

s32 sKlungoMap = -1;
bool sKlungoEntered = false;

void MustyRatSwamp_KlungoUpdate(Actor* self) {
    CorruptedJiggies_SetSolid(self, true);
}

void MustyRatSwamp_CheckKlungo() {
    if (getGameMode() != GAME_MODE_3_NORMAL) {
        return;
    }
    const s32 map = gsworld_getMap();
    if (map != sKlungoMap) {
        sKlungoEntered = false;
    }
    sKlungoMap = map;
    if (map != kKlungoMap || player_getTransformation() < TRANSFORM_2_TERMITE || sKlungoEntered) {
        return;
    }
    f32 player[3];
    f32 mouth[3] = { kKlungoMouth[0], kKlungoMouth[1], kKlungoMouth[2] };
    player_getPosition(player);
    if (ml_vec3f_distance(mouth, player) < kKlungoMouthRadius) {
        transitionToMap((enum map_e)kInnardsMap, 1, 1);
        sKlungoEntered = true;
    }
}

} // namespace

void CorruptedJiggies_EnableMustyRatSwamp() {
    D_8038E3BC.update_func = MustyRatSwamp_KlungoUpdate;
    D_8038E3BC.draw_func = actor_draw;
    D_8038E3BC.animations = sKlungoAnims;
    D_8038E3BC.startAnimation = 1;
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { MustyRatSwamp_CheckKlungo(); });
}
