#include <libultraship/bridge.h>
#include <algorithm>
#include <cmath>
#include <iterator>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Interpolation/FrameInterpolation.h"
#include "port/Romhack/Shared/HackShared.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "bk_string.h"
#include "core1/mlmtx.h"
#include "core1/viewport.h"
#include "core2/modelRender.h"
#include "core2/print.h"

extern struct1Cs_1 D_8036C58C[0xD]; // the totals pages
}

namespace {

constexpr s32 kAvalarPage = 12;
constexpr s32 kSpiralPage = 1;

// Pause states, gcpausemenu_state_e
constexpr s32 kTotalsOpening = 8;
constexpr s32 kTotalsClosing = 0xA;
constexpr s32 kPageClosing = 0xC;
constexpr s32 kPageOpening = 0xD;

struct Page {
    s16 level;
    s16 x;
    const char* name; // nullptr keeps the config's
};

constexpr Page kPages[] = {
    { 0, 76, nullptr },
    { LEVEL_B_SPIRAL_MOUNTAIN, 56, nullptr },
    { LEVEL_6_LAIR, 83, nullptr },
    { LEVEL_1_MUMBOS_MOUNTAIN, 76, nullptr },
    { LEVEL_2_TREASURE_TROVE_COVE, 80, nullptr },
    { LEVEL_3_CLANKERS_CAVERN, 82, nullptr },
    { LEVEL_4_BUBBLEGLOOP_SWAMP, 50, nullptr },
    { LEVEL_5_FREEZEEZY_PEAK, 50, "GOLDMINE CANYON" },
    { LEVEL_7_GOBIS_VALLEY, 57, "HIGH MOUNTAINS" },
    { LEVEL_A_MAD_MONSTER_MANSION, 57, nullptr },
    { LEVEL_9_RUSTY_BUCKET_BAY, 42, nullptr },
    { LEVEL_8_CLICK_CLOCK_WOOD, 50, nullptr },
    { kAvalarLevel, 82, "POST-CREDITS" },
};
static_assert(std::size(kPages) == 0xD);

// File flags
constexpr s32 kFirstCoinFlag = 0xE; // a level's Gruntycoin
constexpr s32 kCoinCount = 10;
constexpr s32 kLairCoinFlag = 0x17;

void PauseTotals_RebuildPages() {
    for (s32 page = 0; page < (s32)std::size(kPages); page++) {
        D_8036C58C[page].level_id = kPages[page].level;
        D_8036C58C[page].x = kPages[page].x;
        if (kPages[page].name != nullptr) {
            D_8036C58C[page].string = (u8*)kPages[page].name;
        }
    }
}

// Rows: 0 notes, 1 jiggies, 2 honeycombs, 3 time
bool PauseTotals_RowVisible(s32 level, s32 row) {
    switch (level) {
        case LEVEL_B_SPIRAL_MOUNTAIN:
            return row == 2 || row == 3;
        case kAvalarLevel:
            return row == 3;
        case LEVEL_6_LAIR:
            return row != 2;
        default:
            return true;
    }
}

// ---------------------------------------------------- Models beside the rows

enum ModelKind {
    kCoin,
    kOrb,
    kSwitch,
    kKey,
};

struct ModelPlace {
    s16 offsetY;      // on pages 0 and 12
    s16 levelOffsetY; // on level pages, and for the switch and key
    s16 countY;
};

struct PageModels {
    ModelKind kinds[2];
    const ModelPlace* places;
    s32 count;
};

constexpr ModelPlace kOnePlace[] = { { 0, 40, 125 } };
constexpr ModelPlace kTwoPlaces[] = { { -96, -56, 94 }, { 80, 120, 162 } };
constexpr ModelPlace kOrbAndKeyPlaces[] = { { -76, -36, 94 }, { 80, 432, 162 } };

// A level's lair witch switch: pressed, or its jiggy taken
struct WitchSwitch {
    s32 level;
    s32 pressedFlag;
    s32 jiggy;
};

constexpr WitchSwitch kWitchSwitches[] = {
    { LEVEL_5_FREEZEEZY_PEAK, 0x18, 0x34 },      { LEVEL_3_CLANKERS_CAVERN, 0x1A, 0x35 },
    { LEVEL_7_GOBIS_VALLEY, 0x9F, 0x37 },        { LEVEL_1_MUMBOS_MOUNTAIN, 0x47, 0x38 },
    { LEVEL_2_TREASURE_TROVE_COVE, 0x19, 0x3A }, { LEVEL_9_RUSTY_BUCKET_BAY, 0x1C, 0x3B },
    { LEVEL_8_CLICK_CLOCK_WOOD, 0x46, 0x3C },
};

const WitchSwitch* PauseTotals_FindSwitch(s32 level) {
    for (const WitchSwitch& witchSwitch : kWitchSwitches) {
        if (witchSwitch.level == level) {
            return &witchSwitch;
        }
    }
    return nullptr;
}

// What a page shows; count 0 for none
PageModels PauseTotals_PageModels(s32 page) {
    if (page == 0) {
        if (CorruptedJiggies_GetFileFlag(kEggRoomFlag) && CorruptedJiggies_GetFileFlag(kAvalarFlag)) {
            return { { kCoin, kOrb }, kTwoPlaces, 2 };
        }
        return { { kCoin, kCoin }, kOnePlace, 1 };
    }
    if (page == kAvalarPage) {
        if (CorruptedJiggies_GetFileFlag(kKeyFlag)) {
            return { { kOrb, kKey }, kOrbAndKeyPlaces, 2 };
        }
        return { { kOrb, kOrb }, kOnePlace, 1 };
    }
    if (page == kSpiralPage || page < 0 || page >= (s32)std::size(kPages)) {
        return { { kCoin, kCoin }, kOnePlace, 0 };
    }
    if (PauseTotals_FindSwitch(kPages[page].level) != nullptr) {
        return { { kCoin, kSwitch }, kTwoPlaces, 2 };
    }
    return { { kCoin, kCoin }, kOnePlace, 1 };
}

struct ModelSlot {
    f32 cameraX;
    f32 countX;
    f32 spin;  // the model's yaw once complete
    f32 phase; // of its sway while incomplete
    char count[12];
};

ModelSlot sSlots[2];
bool sPitchRollYaw = false; // models draw pitched, rolled, then turned

constexpr f32 kCameraHidden = -700.0f;
constexpr f32 kCameraShown = -340.0f;
constexpr f32 kCountHidden = 370.0f;
constexpr f32 kCountShown = 248.0f;
constexpr f32 kCountShownWide = 238.0f; // two digits
constexpr f32 kCountVisibleX = 320.0f;
constexpr f32 kDimAlpha = 0.45f;

bool PauseTotals_Showing(s32 state) {
    return state >= kTotalsOpening && state <= kPageOpening;
}

void PauseTotals_DrawModel(Gfx** gfx, Mtx** mtx, BKModelBin* model, f32 cameraX, f32 offsetY, f32 rotation[3],
                           f32 scale, f32 alpha) {
    viewport_backupState();
    f32 camera[3] = { cameraX, 0.0f, 1000.0f };
    f32 cameraRotation[3] = { 0.0f, 0.0f, 0.0f };
    viewport_setPosition_vec3f(camera);
    viewport_setRotation_vec3f(cameraRotation);
    viewport_update();
    viewport_setRenderViewportAndPerspectiveMatrix(gfx, mtx);
    f32 position[3] = { 0.0f, 0.0f, 0.0f };
    f32 offset[3] = { 0.0f, offsetY, 0.0f };
    modelRender_setDepthMode(MODEL_RENDER_DEPTH_NONE);
    modelRender_setAlpha((s32)(std::clamp(alpha, 0.0f, 1.0f) * 255.0f));
    sPitchRollYaw = true;
    modelRender_draw(gfx, mtx, position, rotation, scale, offset, model);
    sPitchRollYaw = false;
    viewport_restoreState();
    viewport_setRenderViewportAndPerspectiveMatrix(gfx, mtx);
}

void PauseTotals_DrawSlot(Gfx** gfx, Mtx** mtx, s32 index, ModelKind kind, const ModelPlace& place, s32 page,
                          s32 state) {
    ModelSlot& slot = sSlots[index];
    const bool levelPage = page >= 2 && page <= 11;
    const bool fixture = kind == kSwitch || kind == kKey; // turns slowly, shows no count
    const f32 dt = time_getDelta();
    if (state == kTotalsOpening || state == kPageOpening) {
        slot.cameraX = kCameraHidden;
        slot.countX = kCountHidden;
        if (kind == kKey) {
            slot.spin = -25.0f;
        }
    }
    slot.spin += dt * 180.0f * (fixture ? 0.25f : 1.0f);
    slot.phase += dt * 3.0f;
    const f32 sway = sinf(slot.phase) * 22.0f - 11.0f;

    s32 count = 1;
    bool complete = true;
    enum asset_e model = ASSET_50D_MODEL_SNS_EGG;
    f32 pitch = 0.0f;
    f32 roll = 0.0f;
    f32 scale = 1.5f;
    switch (kind) {
        case kCoin:
            if (levelPage) {
                count = 0;
                complete = CorruptedJiggies_GetFileFlag((page == 2) ? kLairCoinFlag : kFirstCoinFlag + page - 3);
            } else {
                count = CorruptedJiggies_CountGruntycoins();
                complete = count == kCoinCount;
                scale = 1.2f;
            }
            break;
        case kOrb:
            model = CorruptedJiggies_Asset(0x1608);
            count = CorruptedJiggies_CountAvalarOrbs();
            complete = count == 8;
            break;
        case kSwitch: {
            const WitchSwitch* witchSwitch = PauseTotals_FindSwitch(kPages[page].level);
            model = ASSET_4DC_MODEL_WITCH_SWITCH;
            complete = fileProgressFlag_get((enum file_progress_e)witchSwitch->pressedFlag) ||
                       jiggyscore_isCollected((enum jiggy_e)witchSwitch->jiggy);
            pitch = 40.0f;
            roll = 10.0f;
            scale = 0.7f;
            break;
        }
        case kKey:
            model = ASSET_50C_MODEL_ICE_KEY;
            pitch = 15.0f;
            scale = 0.45f;
            break;
    }
    slot.count[0] = '\0';
    bk_strIToA(slot.count, count);

    const bool closing = state == kTotalsClosing || state == kPageClosing;
    slot.cameraX = CorruptedJiggies_Approach(slot.cameraX, closing ? kCameraHidden : kCameraShown, 0.35f);
    const f32 countX = closing ? kCountHidden : ((count < 10) ? kCountShown : kCountShownWide);
    slot.countX = CorruptedJiggies_Approach(slot.countX, countX, 0.4025f);
    const bool counted = (page == 0 || page == kAvalarPage) && !fixture;
    if (counted && slot.countX < kCountVisibleX) {
        print_bold_spaced((s32)slot.countX, place.countY, (u8*)slot.count);
    }

    BKModelBin* bin = (BKModelBin*)assetcache_get(model);
    if (bin == nullptr) {
        return;
    }
    f32 rotation[3] = { pitch, mlNormalizeAngle(complete ? slot.spin : sway), roll };
    const f32 offsetY = (levelPage || fixture) ? place.levelOffsetY : place.offsetY;
    FrameInterpolation_RecordOpenChild("tcj_pause_model", (uintptr_t)index);
    PauseTotals_DrawModel(gfx, mtx, bin, slot.cameraX, offsetY, rotation, scale, complete ? 1.0f : kDimAlpha);
    FrameInterpolation_RecordCloseChild();
}

void PauseTotals_DrawModels(Gfx** gfx, Mtx** mtx) {
    const s32 page = D_80383010.selection;
    const s32 state = D_80383010.state;
    const PageModels models = PauseTotals_PageModels(page);
    for (s32 i = 0; i < models.count; i++) {
        if (!PauseTotals_Showing(state)) {
            sSlots[i].cameraX = kCameraHidden;
            sSlots[i].countX = kCountHidden;
            continue;
        }
        PauseTotals_DrawSlot(gfx, mtx, i, models.kinds[i], models.places[i], page, state);
    }
}

} // namespace

void CorruptedJiggies_EnablePauseTotals() {
    PauseTotals_RebuildPages();

    // After the config's names, which recenter x
    REGISTER_LISTENER(OnPauseLevelName, EVENT_PRIORITY_HIGH, [](IEvent* event) {
        auto* ev = (OnPauseLevelName*)event;
        if (ev->page < 0 || ev->page >= (s32)std::size(kPages)) {
            return;
        }
        *ev->x = kPages[ev->page].x;
        if (kPages[ev->page].name != nullptr) {
            *ev->name = (u8*)kPages[ev->page].name;
        }
    });

    REGISTER_LISTENER(OnPauseLevelToPage, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnPauseLevelToPage*)event;
        if (ev->level == kAvalarLevel) {
            ev->result = kAvalarPage;
            event->Cancelled = true;
        }
    });

    // The note maximum only for the totals, since gameplay reads it too
    REGISTER_LISTENER(OnLevelItemMax, EVENT_PRIORITY_HIGH, [](IEvent* event) {
        auto* ev = (OnLevelItemMax*)event;
        if (ev->item == ITEM_E_JIGGY) {
            *ev->max = (ev->level >= LEVEL_5_FREEZEEZY_PEAK && ev->level <= LEVEL_7_GOBIS_VALLEY) ? 9 : 10;
        } else if (ev->item == ITEM_C_NOTE && getGameMode() == GAME_MODE_4_PAUSED) {
            *ev->max = (ev->level == LEVEL_6_LAIR) ? 10 : 100;
        }
    });

    // Over the config's hidden rows
    REGISTER_VB_SHOULD(VB_PAUSEMENU_ROW_VISIBLE, EVENT_PRIORITY_HIGH, {
        const s32 level = va_arg(args, s32);
        const s32 row = va_arg(args, s32);
        *should = PauseTotals_RowVisible(level, row);
    });

    // Page 12 opens once Avalar has been seen
    REGISTER_LISTENER(OnPauseSnsItems, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        *((OnPauseSnsItems*)event)->items = CorruptedJiggies_GetFileFlag(kAvalarFlag);
    });
    REGISTER_VB_SHOULD(VB_PAUSEMENU_SNS_PAGE, EVENT_PRIORITY_NORMAL, { *should = false; });

    // The rows move left to make room for the models
    REGISTER_LISTENER(OnPauseTotalsBoxX, EVENT_PRIORITY_NORMAL,
                      [](IEvent* event) { *((OnPauseTotalsBoxX*)event)->x = 0x30; });

    REGISTER_VB_SHOULD(VB_PAUSEMENU_SNS_DRAW, EVENT_PRIORITY_NORMAL, {
        Gfx** gfx = va_arg(args, Gfx**);
        Mtx** mtx = va_arg(args, Mtx**);
        PauseTotals_DrawModels(gfx, mtx);
        *should = false;
    });

    REGISTER_VB_SHOULD(VB_MODEL_MATRIX_ROTATE, EVENT_PRIORITY_NORMAL, {
        if (!sPitchRollYaw || !*should) {
            return;
        }
        f32* rotation = va_arg(args, f32*);
        mlMtxRotPitch(rotation[0]);
        mlMtxRotRoll(rotation[2]);
        mlMtxRotYaw(rotation[1]);
        *should = false;
    });
}
