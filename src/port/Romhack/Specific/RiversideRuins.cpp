#include <libultraship/bridge.h>
#include <cstdio>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Patches/Patches.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Romhack/Shared/HackShared.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "macros.h"
#include "actor.h"
#include "core1/midichannel.h"
#include "core2/abilityprogress.h"
#include "core2/timedfunc.h"
#include "core2/gc/pauseMenu.h"
#include "core2/gc/zoombox.h"

typedef struct {
    s16 mapID;
    s16 assetId;
} MapToBoldFontTextureMap;
extern MapToBoldFontTextureMap mapToBoldFontTextureMap[];

extern ActorInfo gChLargeCrocodile;
extern struct1As D_8036C520[4];
extern struct1Cs_1 D_8036C58C[0xD];
extern u16 D_80371FA0[10]; // FILEPROG_3_MUSIC_NOTE_TEXT to FILEPROG_C_EXTRA_LIFE_TEXT
extern s32 gFramebufferWidth;
void gWorldExitPad_update(Actor* actor);
Actor* gWorldExitPad_draw(ActorMarker* marker, Gfx** gfx, Mtx** mtx, Vtx** vtx);
void gcpausemenu_drawSprite(Gfx** gdl, Mtx** mptr, Vtx** vptr, BKSprite* sprite, s32 frame, f32 x, f32 y, s32 mirror,
                            u8 a);
void print_setBoldFontTexture(s32 textureId);
void func_802D4830(Actor* actor, s32 sfx, f32 pitch);
s32 mumboscore_get_total(void);
}

namespace {

// --------------------------------------------------------------- File select

void RiversideRuins_StartInLobby() {
    timedFunc_set_3(0.0f, (GenFunction_3)transitionToMap, MAP_72_GL_BGS_LOBBY, 0, 1);
}

void RiversideRuins_EnableFileSelect() {
    REGISTER_VB_SHOULD(VB_GAMESELECT_NEW_GAME_INTRO, EVENT_PRIORITY_NORMAL, {
        RiversideRuins_StartInLobby();
        *should = false;
    });
    REGISTER_VB_SHOULD(VB_GAMESELECT_RESUME_WARP, EVENT_PRIORITY_NORMAL, {
        RiversideRuins_StartInLobby();
        *should = false;
    });

    // func_8034B834 without the items
    REGISTER_LISTENER(OnGameStart, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        ability_setAllLearned(0xFFFFFFFF);
        ability_setAllUsed(0xFFFFFFFF);
        for (u16 flag : D_80371FA0) {
            fileProgressFlag_set((enum file_progress_e)flag, true);
        }
    });
}

// ------------------------------------------------------------------ Ambience

void RiversideRuins_BeginAmbience(s32* playerPos) {
    player_getPosition_s32(playerPos);
    midichannel_func_8024AAB0();
}

// midichannel_func_8024AF48's cases for these maps
void RiversideRuins_EnableAmbience() {
    REGISTER_VB_SHOULD(VB_AMBIENCE_MAP_UPDATE, EVENT_PRIORITY_NORMAL, {
        s32* playerPos = va_arg(args, s32*);
        switch (gsworld_getMap()) {
            case MAP_D_BGS_BUBBLEGLOOP_SWAMP:
                RiversideRuins_BeginAmbience(playerPos);
                midichannel_func_8024A9EC(0);
                midichannel_setChanMaskFromWaterState(0xC000, 0x2FFF);
                break;
            case MAP_11_BGS_TIPTUP:
            case MAP_28_MMM_EGG_ROOM:
                RiversideRuins_BeginAmbience(playerPos);
                midichannel_func_8024A9EC(0);
                midichannel_setChanMaskFromWaterState(0xC000, 0x3FFF);
                break;
            case MAP_29_MMM_NOTE_ROOM:
            case MAP_2E_MMM_HONEYCOMB_ROOM:
                RiversideRuins_BeginAmbience(playerPos);
                midichannel_setChanMask(0x7FF);
                break;
            default:
                return;
        }
        *should = false;
    });
}

// ----------------------------------------------------------------- Bold font

constexpr MapToBoldFontTextureMap kBoldFontRows[] = {
    { MAP_D_BGS_BUBBLEGLOOP_SWAMP, SPRITE_BOLD_FONT_ORANGE_SPHERE_TEXTURE },
    { MAP_11_BGS_TIPTUP, SPRITE_BOLD_FONT_BLUE_SPHERE_TEXTURE },
    { MAP_28_MMM_EGG_ROOM, SPRITE_BOLD_FONT_BLUE_SPHERE_TEXTURE },
};

void RiversideRuins_EnableBoldFontRows() {
    for (MapToBoldFontTextureMap* row = mapToBoldFontTextureMap; row->mapID != 0; row++) {
        for (const MapToBoldFontTextureMap& edit : kBoldFontRows) {
            if (row->mapID == edit.mapID) {
                row->assetId = edit.assetId;
            }
        }
    }
}

// ---------------------------------------------------------------- Pause menu

constexpr s16 kMainRowY[] = { 45, 75, 105, 135 };
constexpr f32 kMainRowDelay[] = { 0.0f, 0.1f, 0.2f, 0.3f };

// Exit to Witch's Lair is always offered
void RiversideRuins_EnableReturnToLair() {
    // After ReturnToLair's listener, which keeps romhacks on the vanilla layout
    REGISTER_VB_SHOULD(VB_INIT_RETURN_TO_LAIR, EVENT_PRIORITY_HIGH, {
        auto* menu = va_arg(args, struct1As*);
        for (s32 i = 0; i < ARRAY_COUNT(kMainRowY); i++) {
            menu[i].y = kMainRowY[i];
            menu[i].delay = kMainRowDelay[i];
        }
        menu[1].portrait = ZOOMBOX_SPRITE_5_GRUNTILDA_PAUSE;
        *should = false;
    });
}

constexpr s32 kLairJiggies = 2;

void RiversideRuins_EnablePauseTotals() {
    REGISTER_LISTENER(OnLevelItemMax, EVENT_PRIORITY_HIGH, [](IEvent* event) {
        auto* ev = (OnLevelItemMax*)event;
        if (ev->item == ITEM_E_JIGGY && ev->level == LEVEL_6_LAIR) {
            *ev->max = kLairJiggies;
        }
    });

    REGISTER_VB_SHOULD(VB_PAUSEMENU_BOLD_FONT_TEXTURE, EVENT_PRIORITY_NORMAL, {
        if (level_get() == LEVEL_4_BUBBLEGLOOP_SWAMP) {
            print_setBoldFontTexture(SPRITE_BOLD_FONT_YELLOW_GREEN_SPHERE_TEXTURE);
            *should = false;
        }
    });

    // BGS's title sits right of center
    REGISTER_LISTENER(OnPauseLevelName, EVENT_PRIORITY_HIGH, [](IEvent* event) {
        auto* ev = (OnPauseLevelName*)event;
        if (D_8036C58C[ev->page].level_id == LEVEL_4_BUBBLEGLOOP_SWAMP) {
            *ev->x = 66;
        }
    });

    // Out of the way of the clock's new row
    REGISTER_VB_SHOULD(VB_PAUSEMENU_DRAW_B_BUTTON, EVENT_PRIORITY_NORMAL, {
        Gfx** gfx = va_arg(args, Gfx**);
        Mtx** mtx = va_arg(args, Mtx**);
        Vtx** vtx = va_arg(args, Vtx**);
        BKSprite* sprite = va_arg(args, BKSprite*);
        const s32 frame = va_arg(args, s32);
        const s32 alpha = va_arg(args, s32);
        gcpausemenu_drawSprite(gfx, mtx, vtx, sprite, frame, (f32)(gFramebufferWidth * 0.9), 160.0f, 0, (u8)alpha);
        *should = false;
    });
}

// -------------------------------------------------------- Mumbo-token totals

// The token row sits between the honeycombs and the clock, which moves down a row
constexpr s16 kClockRowY = 174;
constexpr f32 kClockRowDelay = 0.4f;
constexpr s32 kLevelTokenMax = 5;

// gcpausemenu_state_e
constexpr s32 kPauseState3ReturningToGame = 0x3;
constexpr s32 kPauseState7TotalsInit = 0x7;
constexpr s32 kPauseState8TotalsOpening = 0x8;
constexpr s32 kPauseStateATotalsClosing = 0xA;
constexpr s32 kPauseStateBTotalsDispose = 0xB;
constexpr s32 kPauseStateCPageClosing = 0xC;
constexpr s32 kPauseStateDPageOpening = 0xD;

u8 sTokenText[32];
struct1As sTokenRow = { 0.3f, 0.0f, sTokenText, 138, ZOOMBOX_SPRITE_26_MUMBO_TOKEN, 0 };
GcZoombox* sTokenBox = nullptr;

void RiversideRuins_FreeTokenBox() {
    gczoombox_free(sTokenBox);
    sTokenBox = nullptr;
}

// gcpausemenu_zoomboxes_initTotalsMenu's setup for one box
void RiversideRuins_NewTokenBox() {
    RiversideRuins_FreeTokenBox();
    sTokenBox = gczoombox_new(sTokenRow.y, (GcZoomboxSprite)sTokenRow.portrait, 2, 0, nullptr);
    gczoombox_func_803184C8(sTokenBox, 40.0f, 5, 2, 0.3f, false, false);
    func_80318640(sTokenBox, 0x46, 0.9f, 0.7f, 1);
    func_80318760(sTokenBox, 8000);
}

// Every level's page counts the same ten tokens, BGS's, out of 5
s32 RiversideRuins_LevelTokens() {
    s32 count = 0;
    for (s32 token = MUMBOTOKEN_15_BGS_UNDER_HUT_1; token <= MUMBOTOKEN_1E_BGS_INSIDE_MUMBOS_SKULL; token++) {
        count += mumboscore_get((enum mumbotoken_e)token);
    }
    return count;
}

void RiversideRuins_PrintTokenRow(s32 page) {
    if (page == 0) {
        std::snprintf((char*)sTokenText, sizeof(sTokenText), "%d", (int)mumboscore_get_total());
    } else {
        std::snprintf((char*)sTokenText, sizeof(sTokenText), "%d/%d", (int)RiversideRuins_LevelTokens(),
                      (int)kLevelTokenMax);
    }
    gczoombox_highlight(sTokenBox, D_8036C58C[page].level_id != LEVEL_6_LAIR);
}

void RiversideRuins_TokenRowSetState(IEvent* event) {
    auto* ev = (OnPauseMenuSetState*)event;
    if (ev->state == kPauseState3ReturningToGame) {
        D_80383010.closingCount = 4; // vanilla doesn't wait for the selected row
        return;
    }
    if (ev->state == kPauseState7TotalsInit) {
        RiversideRuins_NewTokenBox();
        RiversideRuins_PrintTokenRow(ev->selection);
        return;
    }
    if (sTokenBox == nullptr) {
        return;
    }
    switch (ev->state) {
        case kPauseState8TotalsOpening:
        case kPauseStateATotalsClosing:
            sTokenRow.unkF = 0;
            break;
        case kPauseStateBTotalsDispose:
            RiversideRuins_FreeTokenBox();
            break;
        case kPauseStateCPageClosing:
            func_803188B4(sTokenBox);
            break;
        case kPauseStateDPageOpening:
            RiversideRuins_PrintTokenRow(ev->selection);
            if (gczoombox_is_highlighted(sTokenBox)) {
                gczoombox_maximize(sTokenBox);
                func_803183A4(sTokenBox, (char*)sTokenRow.str);
            }
            break;
        default:
            break;
    }
}

// gcpausemenu_80312D78 and gcpausemenu_80312E80 for the row
void RiversideRuins_TokenRowUpdate(IEvent* event) {
    auto* ev = (OnPauseMenuUpdate*)event;
    if (sTokenBox == nullptr) {
        return;
    }
    gczoombox_update(sTokenBox);
    if (sTokenRow.unkF) {
        return;
    }
    if (ev->state == kPauseState8TotalsOpening && sTokenRow.delay <= ev->timer) {
        sTokenRow.unkF = func_803183A4(sTokenBox, (char*)sTokenRow.str) ? 1 : 0;
        if (sTokenRow.unkF) {
            gczoombox_open(sTokenBox);
            gczoombox_maximize(sTokenBox);
        }
        if (!gczoombox_is_highlighted(sTokenBox)) {
            func_80318498(sTokenBox);
            func_8031843C(sTokenBox);
        }
    } else if (ev->state == kPauseStateATotalsClosing && sTokenRow.unk4 <= ev->timer) {
        // The other rows close together once all are minimized; this one closes once it is
        func_80318498(sTokenBox);
        func_803188B4(sTokenBox);
        gczoombox_close(sTokenBox);
        sTokenRow.unkF = 1;
    }
}

void RiversideRuins_EnableTokenRow() {
    D_8036C520[3].y = kClockRowY;
    D_8036C520[3].delay = kClockRowDelay;

    REGISTER_LISTENER(OnPauseMenuSetState, EVENT_PRIORITY_NORMAL, RiversideRuins_TokenRowSetState);
    REGISTER_LISTENER(OnPauseMenuUpdate, EVENT_PRIORITY_NORMAL, RiversideRuins_TokenRowUpdate);
    REGISTER_LISTENER(OnPauseMenuDraw, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnPauseMenuDraw*)event;
        if (sTokenBox != nullptr) {
            gczoombox_draw(sTokenBox, ev->gfx, ev->mtx, ev->vtx);
        }
    });
    REGISTER_LISTENER(OnPauseMenuFree, EVENT_PRIORITY_NORMAL, [](IEvent*) { RiversideRuins_FreeTokenBox(); });
    REGISTER_LISTENER(OnMumboTokenLevelTotal, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnMumboTokenLevelTotal*)event;
        *ev->count = RiversideRuins_LevelTokens();
        *ev->max = kLevelTokenMax;
    });
}

// -------------------------------------------------------------------- Actors

// gWorldExitPad's spawn flags
constexpr SpawnRewrite kSpawnRewrites[] = {
    { ACTOR_F6_BIG_ALLIGATOR, ACTOR_FLAG_UNKNOWN_7 | ACTOR_FLAG_UNKNOWN_8 | ACTOR_FLAG_UNKNOWN_10,
      ACTOR_FLAG_UNKNOWN_9 | ACTOR_FLAG_UNKNOWN_10 | ACTOR_FLAG_UNKNOWN_15, 0 },
};

constexpr f32 kGrateGrindPitch = 0.001f;

void RiversideRuins_EnableActorChanges() {
    // Every alligator is a world exit pad
    gChLargeCrocodile.markerId = MARKER_265_WORLD_EXIT_PAD;
    gChLargeCrocodile.update_func = gWorldExitPad_update;
    gChLargeCrocodile.update2_func = nullptr;
    gChLargeCrocodile.draw_func = gWorldExitPad_draw;
    HackShared_EnableSpawnRewrites(kSpawnRewrites);

    // Nabnut gives Tanktup's jiggy, and leaves once it's out
    REGISTER_VB_SHOULD(VB_SPAWN_PUZZLE_JIGGY, EVENT_PRIORITY_HIGH, {
        Actor* actor = va_arg(args, Actor*);
        if (*should && actor != NULL && actor->modelCacheIndex == ACTOR_2A8_NABNUT) {
            jiggy_spawn(JIGGY_26_BGS_TANKTUP, actor->position);
            *should = false;
        }
    });
    COND_ID_HOOK(ShouldActorUpdate, ACTOR_2A8_NABNUT, EVENT_PRIORITY_NORMAL, true, [](IEvent* event) {
        auto* ev = (ShouldActorUpdate*)event;
        if (!ev->actor->volatile_initialized && jiggyscore_isSpawned(JIGGY_26_BGS_TANKTUP)) {
            marker_despawn(ev->actor->marker);
            *ev->should = false;
        }
    });

    REGISTER_VB_SHOULD(VB_CARRIED_ACORN_SFX, EVENT_PRIORITY_NORMAL, {
        s32* sfx = va_arg(args, s32*);
        *sfx = *sfx == SFX_3F2_BOING ? SFX_407_MUMBO_TALKING_1 : SFX_408_MUMBO_TALKING_2;
    });

    // The FP advent hatch door
    REGISTER_VB_SHOULD(VB_JIGGY_SPAWN_JINGLE, EVENT_PRIORITY_NORMAL, {
        const s32 jiggy = va_arg(args, s32);
        s32* track = va_arg(args, s32*);
        if (jiggy == JIGGY_38_LAIR_FP_WITCH_SWITCH) {
            *track = COMUSIC_2D_PUZZLE_SOLVED_FANFARE;
        }
    });

    // The BGS puzzle grate's grind, which starts before it rises
    REGISTER_VB_SHOULD(VB_PLAY_PUZZLE_JINGLE, EVENT_PRIORITY_HIGH, {
        Actor* actor = va_arg(args, Actor*);
        if (*should && actor != NULL && actor->modelCacheIndex == ACTOR_213_GL_BGS_PUZZLE_GRATE &&
            actor->position[1] == actor->unk1C[1]) {
            func_802D4830(actor, SFX_9A_MECHANICAL_CLOSING, kGrateGrindPitch);
            *should = false;
        }
    });

    // The Quarries' honeycomb check finds no partner and never passes
    REGISTER_VB_SHOULD(VB_SPAWN_EMPTY_HONEYCOMB, EVENT_PRIORITY_NORMAL, {
        if (va_arg(args, s32) == HONEYCOMB_18_SM_QUARRIES) {
            *should = false;
        }
    });
}

} // namespace

// -------------------------------------------------------- Patch registration

void RegisterRiversideRuinsPatches() {
    RiversideRuins_EnableFileSelect();
    RiversideRuins_EnableAmbience();
    RiversideRuins_EnableBoldFontRows();
    // Not VB_LAIR_GRUNTY_TAUNTS, which also drops the 0xF82 escape text
    REGISTER_VB_SHOULD(VB_LAIR_GRUNTY_TAUNT_DIALOG, EVENT_PRIORITY_NORMAL, { *should = false; });
    RiversideRuins_EnableReturnToLair();
    RiversideRuins_EnablePauseTotals();
    RiversideRuins_EnableTokenRow();
    RiversideRuins_EnableActorChanges();
    NoteDoorNumbers_EnableComposer();
}
