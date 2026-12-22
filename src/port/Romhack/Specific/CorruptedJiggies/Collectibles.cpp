#include <libultraship/bridge.h>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/abilityprogress.h"

extern s32 D_80385F30[0x2C];      // item counts
extern f32 itemPrintValues[0x2C]; // the counts the HUD shows

int __baMarker_8028BC60(void);  // the player is pecking
void __baMarker_8028B7F4(void); // the player stops and turns for the jiggy dance
}

namespace {

constexpr s32 kLobbyMap = MAP_70_GL_CC_LOBBY;
constexpr s32 kCoinSprite = 0x15;
constexpr s32 kLastPopUpCoin = 7;
constexpr s32 kLoadFrames = 3; // the lobby's note count comes back over these

s32 sCoins = 0;      // numbered coins touched since the level loaded
s32 sLobbyNotes = 0; // the lobby's note count, kept across loads

bool Collectibles_ShowsSpendableNotes() {
    const s32 map = gsworld_getMap();
    const s32 level = level_get();
    return map == kAvalarMap || (level == LEVEL_6_LAIR && map != kLobbyMap) || level == LEVEL_B_SPIRAL_MOUNTAIN ||
           level == LEVEL_C_BOSS || level == kAvalarLevel;
}

void Collectibles_TouchCoin(Prop* prop) {
    prop->spriteProp.isNotFeatherEggOrNote = false;
    sCoins++;
    if (sCoins <= kLastPopUpCoin) {
        const f32 position[3] = { (f32)prop->spriteProp.position_x, (f32)prop->spriteProp.position_y,
                                  (f32)prop->spriteProp.position_z };
        CorruptedJiggies_SpawnPopUp(position);
    }
    gcsfx_play((enum sfx_e)1);
}

// Runs while paused too
void Collectibles_Tick() {
    const s32 map = gsworld_getMap();
    if (map != kFileSelectRoom) {
        ability_setAllUsed(0xFFFFFFFF);
        player_unlockAbility(ABILITY_13_1ST_NOTEDOOR);
    }
    if (map != kLobbyMap) {
        return;
    }
    if (CorruptedJiggies_FramesSinceMapLoad() < kLoadFrames) {
        D_80385F30[ITEM_C_NOTE] = sLobbyNotes;
        itemPrintValues[ITEM_C_NOTE] = (f32)sLobbyNotes;
    } else {
        sLobbyNotes = D_80385F30[ITEM_C_NOTE];
    }
}

} // namespace

void CorruptedJiggies_EnableCollectibles() {
    // Levels 5 to 7 hold 9 jiggies
    REGISTER_LISTENER(OnLastJiggyCount, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        const s32 level = level_get();
        if (level >= LEVEL_5_FREEZEEZY_PEAK && level <= LEVEL_7_GOBIS_VALLEY) {
            *((OnLastJiggyCount*)event)->count = 8;
        }
    });

    REGISTER_VB_SHOULD(VB_NOTE_COUNTER_SHOWS_TOTAL, EVENT_PRIORITY_NORMAL, {
        s32* value = va_arg(args, s32*);
        if (Collectibles_ShowsSpendableNotes()) {
            *value = CorruptedJiggies_GetNoteCounter();
        }
        *should = false;
    });

    // The note bag splats as it lands
    REGISTER_VB_SHOULD(VB_COLLECTIBLE_LANDING_SFX, EVENT_PRIORITY_NORMAL, {
        Actor* collectible = va_arg(args, Actor*);
        if (collectible->modelCacheIndex == kNoteBag) {
            gcsfx_play(SFX_2F_ORANGE_SPLAT);
            *should = false;
        }
    });

    REGISTER_LISTENER(OnActorCollision, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        Prop* prop = ((OnActorCollision*)event)->propId;
        if (prop == nullptr || prop->isActorProp || prop->isModelProp || prop->spriteProp.spriteId != kCoinSprite ||
            __baMarker_8028BC60()) {
            return;
        }
        Collectibles_TouchCoin(prop);
        event->Cancelled = true;
    });
    REGISTER_LISTENER(OnLevelLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) { sCoins = 0; });
    REGISTER_LISTENER(OnGameStart, EVENT_PRIORITY_NORMAL, [](IEvent*) { sLobbyNotes = 0; });

    // The second unused cauldron never counts as touched, so the first never warps
    REGISTER_VB_SHOULD(VB_WARP_CAULDRON_PARTNER_ACTIVE, EVENT_PRIORITY_NORMAL, {
        if (va_arg(args, s32) == FILEPROG_50_UNUSED_CAULDRON_2_ACTIVE) {
            *should = false;
        }
    });

    // Only the first jiggy has a tutorial, and only in the CC lobby
    REGISTER_VB_SHOULD(VB_JIGGY_COLLECT_TUTORIAL, EVENT_PRIORITY_NORMAL, { *should = jiggyscore_total() < 2; });
    REGISTER_VB_SHOULD(VB_JIGGY_TUTORIAL_DIALOG, EVENT_PRIORITY_NORMAL, {
        *should = false;
        if (gsworld_getMap() != kLobbyMap) {
            return;
        }
        if (player_getTransformation() == TRANSFORM_1_BANJO) {
            __baMarker_8028B7F4();
        }
        gcdialog_showDialog(ASSET_F57_DIALOG_FIRST_JIGGY, 0x2A, NULL, NULL, NULL, NULL);
    });

    REGISTER_VB_SHOULD(VB_HONEYCOMB_PUMPKIN_REQUIREMENT_MET, EVENT_PRIORITY_NORMAL, { *should = true; });

    // A Gruntycoin's burst is two rounds, the second gray
    REGISTER_LISTENER(OnSnsEggBurst, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnSnsEggBurst*)event;
        *ev->passes = 2;
        *ev->flash = 0xCC;
    });

    REGISTER_LISTENER(OnHudDraw, EVENT_PRIORITY_NORMAL, [](IEvent*) { Collectibles_Tick(); });
}
