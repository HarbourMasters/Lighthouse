#include <libultraship/bridge.h>
#include <spdlog/spdlog.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "port/Enhancements/Cutscenes/CutsceneSkips.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Patches/Patches.h"
#include "port/ResourceHelpers.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/Romhack/Shared/HackShared.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core2/model.h"

extern struct1Cs_1 D_8036C58C[0xD];
void print_setBoldFontTexture(s32 textureId);
extern OSContPad sInputs[MAXCONTROLLERS];
extern struct3s* D_80381034; // the rain

// Acorn replaced with collectible doubloon
extern ActorInfo chCarriedAcorn;
void chCarriedAcorn_update(Actor* thisx);

typedef struct {
    u8 map_id;
    u8 rgb[3];
    u8 alpha;
} CameraFogEntry;
extern CameraFogEntry sCore2_37E50UnderwaterTints[];
}

namespace {

constexpr int kCutThroatSuppressedDialogs[] = {
    ASSET_D96_DIALOG_BEEHIVE_MEET,
    ASSET_D97_DIALOG_JINJO_MEET_YELLOW,
    ASSET_D98_DIALOG_JINJO_MEET_BLUE,
    ASSET_D99_DIALOG_JINJO_MEET_GREEN,
    ASSET_D9A_DIALOG_JINJO_MEET_PINK,
    ASSET_D9B_DIALOG_JINJO_MEET_ORANGE,
    0xF75,
    0xF76,
    0xF77,
};

constexpr TransitionPair kCutThroatTransitions[] = {
    { MAP_31_RBB_RUSTY_BUCKET_BAY, MAP_2_MM_MUMBOS_MOUNTAIN, 0xD, 0xE },
    { MAP_2_MM_MUMBOS_MOUNTAIN, MAP_31_RBB_RUSTY_BUCKET_BAY, 0xD, 0xE },
};

struct PauseRemap {
    int src;
    s16 level_id;
    s16 x;
};
constexpr PauseRemap kRemap[0xD] = {
    { 0, 0, 80 }, { 1, 0, 64 },   { 3, 0, 37 },  { 4, 0, 27 },  { 5, 0, 52 }, { 6, 0, 35 },  { 7, 0, 72 },
    { 8, 0, 78 }, { 9, 0xA, 43 }, { 10, 0, 50 }, { 11, 0, 48 }, { 2, 0, 60 }, { 12, 0, 72 },
};

void RebuildPauseMenuTable() {
    u8* names[0xD];
    for (int i = 0; i < 0xD; i++) {
        names[i] = D_8036C58C[i].string;
    }
    for (int page = 0; page < 0xD; page++) {
        D_8036C58C[page].string = names[kRemap[page].src];
        D_8036C58C[page].level_id = kRemap[page].level_id;
        D_8036C58C[page].x = kRemap[page].x;
    }
    D_8036C58C[8].string = (u8*)"CUT-THROAT COAST";
}

void ApplyDataPatches() {
    sCore2_37E50UnderwaterTints[3] = { 0, { 0x34, 0x6E, 0xEF }, 0x5A };
}

// Lighthouse beam sweep
constexpr s32 kBeamFirstVtx = 423;
constexpr s32 kBeamLastVtx = 446;
constexpr f32 kBeamDegPerTick = 2.0f;
constexpr u8 kBeamColor[4] = { 0xFF, 0xFF, 0xC8, 0x00 };

// Holding these turns the beam into a disco light until the next map load
constexpr u16 kDiscoButtons =
    A_BUTTON | B_BUTTON | Z_TRIG | U_JPAD | R_JPAD | L_TRIG | R_TRIG | D_CBUTTONS | L_CBUTTONS;
constexpr f32 kDiscoDegPerTick = 10.0f;
constexpr u8 kDiscoColorStep = 0x10;
constexpr u8 kDiscoColorMax = 0xF0;

struct BeamVert {
    Vtx* v;
    f32 dx, dz;
};
BKModelBin* sBeamModelBin = nullptr;
std::vector<BeamVert> sBeamVerts;
f32 sBeamAngle = 0.0f;
f32 sBeamPivotX, sBeamPivotZ;
bool sDisco = false;
u8 sDiscoColor[4] = { 0, 0, 0, 0xFF };
s32 sDiscoStep = 0;

void PaintLighthouseBeam(const u8 color[4]) {
    for (auto& bv : sBeamVerts) {
        std::copy_n(color, 4, bv.v->v.cn);
    }
}

void StepDiscoColor() {
    u8& level = sDiscoColor[sDiscoStep / 2];
    const bool rising = sDiscoStep % 2 == 0;
    if (level == (rising ? kDiscoColorMax : 0)) {
        sDiscoStep = (sDiscoStep + 1) % 6;
    } else {
        level += rising ? kDiscoColorStep : -kDiscoColorStep;
    }
    PaintLighthouseBeam(sDiscoColor);
}

void UpdateLighthouseBeam() {
    if (gsworld_getMap() != MAP_1B_MMM_MAD_MONSTER_MANSION) {
        return;
    }
    BKModelBin* bin = mapModel_getModelBin(1);
    if (bin == nullptr) {
        sBeamModelBin = nullptr;
        return;
    }
    if (bin != sBeamModelBin) {
        sBeamModelBin = bin;
        sBeamVerts.clear();
        BKVertexList* vl = modelbin_getVtxList(bin);
        if (vl == nullptr) {
            sBeamModelBin = nullptr;
            return;
        }
        s32 cnt = vtxList_getVtxCount(vl);
        if (cnt <= kBeamLastVtx) {
            return;
        }
        sBeamPivotX = 3563.0f;
        sBeamPivotZ = 8751.0f;
        for (s32 i = kBeamFirstVtx; i <= kBeamLastVtx; i++) {
            Vtx* vertex = &vl->vertices[i];
            const f32 dx = vertex->v.ob[0] - sBeamPivotX;
            const f32 dz = vertex->v.ob[2] - sBeamPivotZ;
            if (dx != 0.0f || dz != 0.0f) {
                sBeamVerts.push_back({ vertex, dx, dz });
            }
        }
        PaintLighthouseBeam(kBeamColor);
    }
    if (sInputs[0].button == kDiscoButtons) {
        sDisco = true;
    }
    if (sDisco) {
        StepDiscoColor();
    }
    sBeamAngle = mlNormalizeAngle(sBeamAngle + (sDisco ? kDiscoDegPerTick : kBeamDegPerTick));
    f32 rad = sBeamAngle * (f32)(BAD_PI / 180.0);
    f32 c = cosf(rad), s = sinf(rad);
    for (auto& bv : sBeamVerts) {
        bv.v->v.ob[0] = (s16)(sBeamPivotX + bv.dx * c - bv.dz * s);
        bv.v->v.ob[2] = (s16)(sBeamPivotZ + bv.dx * s + bv.dz * c);
    }
}

// The gravestone's edges show texture 1, and its lettered quad (vertices 352-355) keeps texture 0.
// Both of its geo's selector branches carry the same commands, 206 apart.
constexpr u32 kGraveCommandCount = 468;
constexpr s32 kGraveBranches[] = { 0, 206 };
constexpr s32 kGraveSetup = 228; // texture 0's setup
constexpr s32 kGraveSetupLength = 13;
constexpr s32 kGraveRetargets[][2] = { { 229, 251 }, { 233, 253 } }; // texture 0's palette and pixel loads, then 1's
constexpr s32 kGraveQuad = 248;                                      // gsSP2Triangles(14, 15, 16, 14, 17, 15)
constexpr s32 kGraveQuadVertices = 447;                              // vertices 338-358 into slots 0-20
Gfx sGraveQuad[kGraveSetupLength + 3];

void CutThroatCoast_PatchGravestone(BKModelBin* bin) {
    BKGfxList* gfxList = modelbin_getGfxList(bin);
    Gfx* list = gfxList->list;
    if (gfxList->size != kGraveCommandCount) {
        return;
    }
    for (s32 branch : kGraveBranches) {
        if (list[branch + kGraveQuad].words.w0 != 0xB11C1E20) {
            return;
        }
    }
    std::copy_n(&list[kGraveSetup], kGraveSetupLength, sGraveQuad);
    sGraveQuad[kGraveSetupLength] = list[kGraveQuadVertices];
    sGraveQuad[kGraveSetupLength + 1] = list[kGraveQuad];
    gSPEndDisplayList(&sGraveQuad[kGraveSetupLength + 2]);
    for (s32 branch : kGraveBranches) {
        for (const auto& retarget : kGraveRetargets) {
            list[branch + retarget[0]].words.w1 = list[branch + retarget[1]].words.w1;
        }
        gSPDisplayList(&list[branch + kGraveQuad], sGraveQuad);
    }
}

} // namespace

extern "C" void CutThroatCoast_DoubloonUpdate(Actor* thisx) {
    thisx->yaw = mlNormalizeAngle(thisx->yaw + 12.0f);
    chCarriedAcorn_update(thisx);
}

void RegisterCutThroatCoastPatches() {
    RebuildPauseMenuTable();
    ApplyDataPatches();
    chCarriedAcorn.update_func = CutThroatCoast_DoubloonUpdate;

    // Sweep the lighthouse beam
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        (void)event;
        UpdateLighthouseBeam();
    });
    REGISTER_LISTENER(OnMapLoad, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        sBeamModelBin = nullptr;
        sDisco = false;
        sDiscoColor[0] = sDiscoColor[1] = sDiscoColor[2] = 0;
        sDiscoStep = 0;
    });

    // The rain never lets up in this hack
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        if (D_80381034 != NULL && D_80381034->unk0 == 1) {
            D_80381034->unk38 = 0.0f;
        }
    });

    HackShared_EnableTransitionPairs(kCutThroatTransitions);
    HackShared_EnableFileSelectGameOver();
    HackShared_EnableDialogSuppression(kCutThroatSuppressedDialogs);
    HackShared_EnableForceAbilitiesUsed(kAllUsedAbilities);
    CluckerCutscene_ForceSkip();

    // The hack drops the first-time explainer and hazard dialogs
    REGISTER_VB_SHOULD(VB_PROGRESS_FLAG_DIALOG, EVENT_PRIORITY_NORMAL, { *should = false; });

    // Only the walk into the coast plays the level entrance
    REGISTER_VB_SHOULD(VB_LEVEL_ENTERED_FROM_LAIR, EVENT_PRIORITY_NORMAL, {
        const s32 prevLevel = va_arg(args, s32);
        const s32 level = va_arg(args, s32);
        *should = prevLevel == LEVEL_B_SPIRAL_MOUNTAIN && level == LEVEL_A_MAD_MONSTER_MANSION;
    });

    // Pause menu pins below
    REGISTER_LISTENER(OnJiggyScoreLevelTotal, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnJiggyScoreLevelTotal*)event;
        s32 cnt = 0;
        if (ev->level == 0xA) {
            for (s32 i = 1; i < 0x65; i++) {
                if (jiggyscore_isCollected((enum jiggy_e)i)) {
                    cnt++;
                }
            }
            if (cnt > 0xA) {
                cnt = 0xA;
            }
        }
        ev->result = cnt;
        event->Cancelled = true;
    });

    // Every level's totals are on page 8, with no paging.
    REGISTER_LISTENER(OnPauseLevelToPage, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        ((OnPauseLevelToPage*)event)->result = 8;
        event->Cancelled = true;
    });

    REGISTER_VB_SHOULD(VB_PAUSEMENU_SET_NEXT_PAGE, EVENT_PRIORITY_NORMAL, { *should = false; });

    REGISTER_VB_SHOULD(VB_PAUSEMENU_DRAW_JOYSTICKS, EVENT_PRIORITY_NORMAL, {
        (void)args;
        *should = false;
    });

    REGISTER_VB_SHOULD(VB_PAUSEMENU_BOLD_FONT_TEXTURE, EVENT_PRIORITY_NORMAL, {
        print_setBoldFontTexture(SPRITE_BOLD_FONT_YELLOW_GREEN_SPHERE_TEXTURE);
        *should = false;
    });

    REGISTER_LISTENER(OnModelBinBuilt, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = reinterpret_cast<OnModelBinBuilt*>(event);
        std::string path = ResourceHelpers_GetActiveAssetPath(ASSET_3C9_MODEL_GRAVESTONE);
        std::replace(path.begin(), path.end(), '\\', '/');
        if (path == ev->path) {
            CutThroatCoast_PatchGravestone((BKModelBin*)ev->bin);
        }
    });
    NoteDoorNumbers_EnableComposer();

    // Exiting via the exit pad should go back to the CTC lobby map
    REGISTER_LISTENER(OnMapChangeRequest, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnMapChangeRequest*)event;
        if (*ev->map == MAP_75_GL_MMM_LOBBY) {
            *ev->map = MAP_1_SM_SPIRAL_MOUNTAIN;
            *ev->exit = 2;
        }
    });

    HackShared_EnableVoidOutKeepsLevel();

    // The spring door is a rock
    REGISTER_VB_SHOULD(VB_CCW_SEASON_DOOR_RAISED_INIT, EVENT_PRIORITY_NORMAL, {
        Actor* door = va_arg(args, Actor*);
        door->position[1] = -420.0f;
        subaddie_set_state(door, 4);
        *should = false;
    });

    // Suppress the jiggy tutorial dialog
    REGISTER_VB_SHOULD(VB_JIGGY_COLLECT_TUTORIAL, EVENT_PRIORITY_NORMAL, {
        (void)args;
        *should = false;
    });

    // This MMM empty honeycomb doesn't require the pumpkin
    REGISTER_VB_SHOULD(VB_HONEYCOMB_PUMPKIN_REQUIREMENT_MET, EVENT_PRIORITY_NORMAL, {
        (void)args;
        *should = true;
    });

    // The sky timer never advances, so skybox layers hold their initial rotation
    REGISTER_VB_SHOULD(VB_SKY_UPDATE, EVENT_PRIORITY_NORMAL, {
        (void)args;
        *should = false;
    });

    // No fullscreen clear behind the skybox when sky models are present
    REGISTER_VB_SHOULD(VB_SKY_DRAW_BACKDROP_RECT, EVENT_PRIORITY_NORMAL, {
        (void)args;
        *should = false;
    });

    // Suppress Brentilda's heal dialog
    REGISTER_VB_SHOULD(VB_BRENTILDA_HEAL_DIALOG, EVENT_PRIORITY_NORMAL, {
        (void)args;
        *should = false;
    });
}
