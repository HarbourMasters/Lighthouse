/*
 *  In rando, paying Mumbo is a check and a transformation is an item. The
 *  check is the paid flag Mumbo sets on the first cast. Once paid, he only
 *  casts a transformation the player owns, and names the one that's missing.
 *
 *  The reward drop is copied from Romhack/Shared/MumboReward.cpp. Its delays
 *  scale with the cast, which Fast Transformation shortens.
 *
 *  The lair crypt's Mumbo turns Banjo away until Mad Monster Mansion's skull
 *  is paid. His free pumpkin cast would collect that payment.
 *
 *  Turned away before a skull is paid, Banjo is told the world it's in. Short
 *  of tokens at a skull, he's told the running total.
 *
 *  Mumbo's T. rex talk and his mistake are off. The mistake's second cast
 *  could leave Banjo a washing machine.
 *
 *  With world entrances shuffled, a transformation can't go through a world's
 *  door. Skull pads in the lair's lobbies cast them instead. func_8028EFC8
 *  stops the B press from also attacking.
 *
 *  A preset reruns the init below. A reward that hasn't fallen yet goes
 *  through the item queue.
 */

#include "Spots.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/ItemQueue/ItemQueue.h"
#include "port/Rando/Logic/Logic.h"
#include "port/Rando/Rando.h"
#include "port/Rando/RandoDialogs.h"
#include "port/Rando/StaticData/StaticData.h"
#include "port/ShipInit.hpp"

extern "C" {
extern f32 cameraPosition[3];
extern f32 cameraRotation[3];
extern f32 D_8037D948[3];
extern f32 D_8037D9C8[3];
extern f32 D_8037D9E0[3];
extern f32 D_8037D9D4, D_8037D9D8, D_8037D9EC, D_8037D9F0;
extern u8 D_8037DDF0;

bool chMumbo_withinHorzDistToPlayer(s32 x, s32 z, s32 dist);
}

namespace Rando {
constexpr f32 kCastSeconds = 7.5f;
constexpr f32 kRewardDelay = 4.15f;
constexpr f32 kCameraDelay = 3.85f;
constexpr f32 kCameraSeconds = 1.1f;
constexpr f32 kCameraReleaseDelay = 0.5f;
constexpr s32 kCameraMotor = 1;
constexpr f32 kCameraPosition[3] = { -250.0f, 194.0f, 147.0f };
constexpr f32 kCameraRotation[3] = { 35.0f, 315.0f, 0.0f };
constexpr f32 kPadReach = 60.0f;
constexpr f32 kPadScale = 1.15f;

struct LairPad {
    enum map_e mapId;
    enum transformation_e transId;
    f32 position[3];
    s32 yaw;
};

static const LairPad kLairPads[] = {
    { MAP_69_GL_MM_LOBBY, TRANSFORM_2_TERMITE, { 3767.0f, 0.0f, -1490.0f }, 315 },
    { MAP_72_GL_BGS_LOBBY, TRANSFORM_5_CROC, { 1106.0f, 0.0f, -30.0f }, 270 },
    { MAP_6F_GL_FP_LOBBY, TRANSFORM_4_WALRUS, { 3850.0f, 0.0f, 6500.0f }, 252 },
    { MAP_75_GL_MMM_LOBBY, TRANSFORM_3_PUMPKIN, { 150.0f, 229.0f, 240.0f }, 0 },
    { MAP_79_GL_CCW_LOBBY, TRANSFORM_6_BEE, { 280.0f, 1000.0f, -3120.0f }, 0 },
};

static f32 sRewardPosition[3] = { 0.0f, 500.0f, -95.0f };
static RandoCheckId sReward;
static RandoCheckId sUnpaid;
static RandoItemId sMissing;
static s32 sCast;
static f32 sCameraLeft;
static bool sIsCameraSaved;
static f32 sSavedPosition[3];
static f32 sSavedRotation[3];

static RandoCheckId GetPaymentCheck(s32 transformation) {
    return StaticData::GetCheckByFlag(RCTYPE_MUMBO_PAYMENT,
                                      FILEPROG_90_PAID_TERMITE_COST + transformation - TRANSFORM_2_TERMITE);
}

static void StartCamera() {
    sCameraLeft = kCameraSeconds;
}

static void HoldCamera() {
    if (sCameraLeft <= 0.0f) {
        return;
    }
    if (!sIsCameraSaved) {
        sIsCameraSaved = true;
        for (int i = 0; i < 3; i++) {
            sSavedPosition[i] = cameraPosition[i];
            sSavedRotation[i] = cameraRotation[i];
        }
    }
    for (int i = 0; i < 3; i++) {
        cameraPosition[i] = kCameraPosition[i];
        cameraRotation[i] = kCameraRotation[i];
        D_8037D948[i] = kCameraPosition[i];
        D_8037D9C8[i] = 0.0f;
        D_8037D9E0[i] = 0.0f;
    }
    D_8037D9D4 = 0.0f;
    D_8037D9D8 = 0.0f;
    D_8037D9EC = 0.0f;
    D_8037D9F0 = 0.0f;

    sCameraLeft -= time_getDelta();
    if (sCameraLeft <= 0.0f) {
        sIsCameraSaved = false;
        for (int i = 0; i < 3; i++) {
            cameraPosition[i] = sSavedPosition[i];
            cameraRotation[i] = sSavedRotation[i];
        }
    }
}

static void DropReward() {
    if (sReward == RC_UNKNOWN) {
        return;
    }
    if (SpawnFallingSpot(sReward, sRewardPosition) == nullptr) {
        ItemQueue::AddCheck(sReward);
        sReward = RC_UNKNOWN;
        return;
    }
    func_802BB3DC(kCameraMotor, 3.0f, 1.0f);
    timedFunc_set_1(kCameraReleaseDelay, (GenFunction_1)func_802BB41C, kCameraMotor);
}

static void CancelDrop() {
    if (IS_RANDO && sReward != RC_UNKNOWN) {
        ItemQueue::AddCheck(sReward);
    }
    sReward = RC_UNKNOWN;
    sCameraLeft = 0.0f;
    sIsCameraSaved = false;
}

static bool OwnsTransformation(s32 transformation) {
    const RandoCheckId check = GetPaymentCheck(transformation);
    return ItemQueue::IsEligible(check) &&
           (!IsPlaced(check) || ItemQueue::GetReceivedCount(StaticData::Checks[check].randoItemId) > 0);
}

static const LairPad* GetLairPad(s32 map) {
    const auto pad =
        std::find_if(std::begin(kLairPads), std::end(kLairPads), [map](const LairPad& p) { return p.mapId == map; });
    return pad != std::end(kLairPads) ? pad : nullptr;
}

static void SpawnPad(s32 map) {
    const LairPad* pad = GetLairPad(map);
    if (pad == nullptr || actorArray_findActorFromActorId(ACTOR_23D_MUMBO_SWITCH) != nullptr) {
        return;
    }
    f32 position[3] = { pad->position[0], pad->position[1], pad->position[2] };
    Actor* actor = actor_spawnWithYaw_f32(ACTOR_23D_MUMBO_SWITCH, position, pad->yaw);
    if (actor != nullptr) {
        actor->scale = kPadScale;
    }
}

static bool IsOnPad(const LairPad& pad) {
    f32 player[3];
    player_getPosition(player);
    return chMumbo_withinHorzDistToPlayer((s32)pad.position[0], (s32)pad.position[2], (s32)kPadReach) &&
           std::abs(player[1] - pad.position[1]) < kPadReach && player_isStableWithExtraSteps();
}

static bool CanCast() {
    return getGameMode() == GAME_MODE_3_NORMAL && func_8028F070() && !gctransition_8030BDC0() &&
           gcpausemenu_80314B00() && !player_isDead() && !gcdialog_hasCurrentTextId() && !ItemQueue::IsGiving() &&
           player_movementGroup() == BSGROUP_0_NONE;
}

static void TurnAway(RandoCheckId payment) {
    if (ItemQueue::IsEligible(payment)) {
        sMissing = StaticData::Checks[payment].randoItemId;
    } else {
        sUnpaid = payment;
    }
    gcdialog_showDialog(ASSET_DAC_DIALOG_MUMBO_FAIL_TO_BUY, 0, nullptr, nullptr, nullptr, nullptr);
    sMissing = RI_UNKNOWN;
    sUnpaid = RC_UNKNOWN;
    coMusicPlayer_playMusic(COMUSIC_2C_BUZZER, 22000);
}

static void UsePad() {
    const LairPad* pad = GetLairPad(gsworld_getMap());
    if (pad == nullptr || !IsOnPad(*pad)) {
        sCast = 0;
        return;
    }
    if (!CanCast()) {
        return;
    }
    if (sCast != 0) {
        if (player_transform((enum transformation_e)sCast)) {
            sCast = 0;
        }
        return;
    }
    s32 buttons[6];
    func_8028EFC8();
    controller_copyFaceButtons(0, buttons);
    if (buttons[FACE_BUTTON(BUTTON_B)] != 1) {
        return;
    }
    if (player_getTransformation() != TRANSFORM_1_BANJO) {
        sCast = TRANSFORM_1_BANJO;
    } else if (OwnsTransformation(pad->transId)) {
        sCast = pad->transId;
    } else {
        TurnAway(GetPaymentCheck(pad->transId));
        return;
    }
    coMusicPlayer_playMusic(COMUSIC_1D_MUMBO_TRANSFORMATION, 0x7FFF);
}

static void EnterMap(s32 prevMap, s32 nextMap) {
    const bool isAtWorldDoor = map_getLevel((enum map_e)prevMap) != map_getLevel((enum map_e)nextMap);
    if (isAtWorldDoor && player_getTransformation() != TRANSFORM_1_BANJO) {
        player_setTransformation(TRANSFORM_1_BANJO);
    }
    sCast = 0;
}

static void RegisterMumbo_Init() {
    const bool hasEntrances = IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_WORLD_ENTRANCES];
    CancelDrop();
    sCast = 0;

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) { HoldCamera(); });
    COND_HOOK(OnGameFlagSet, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnGameFlagSet*)event;
        if (ev->flagSpace != ANCHOR_FLAGSPACE_FILE_PROGRESS || ev->length != 1 || !ev->value) {
            return;
        }
        const RandoCheckId check = StaticData::GetCheckByFlag(RCTYPE_MUMBO_PAYMENT, ev->index);
        if (check != sReward) {
            ItemQueue::AddCheck(check);
        }
    });

    COND_HOOK(OnActorArrayFree, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) { CancelDrop(); });

    COND_VB_SHOULD(VB_MUMBO_HUT_INTERACT, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const RandoCheckId check = GetPaymentCheck(D_8037DDF0);
        if (player_getTransformation() != TRANSFORM_1_BANJO || !IsPlaced(check)) {
            return;
        }
        const RandoItemId own = StaticData::Checks[check].randoItemId;
        const bool isPaid = ItemQueue::IsEligible(check);
        if (isPaid ? ItemQueue::GetReceivedCount(own) > 0 : gsworld_getMap() != MAP_7A_GL_CRYPT) {
            return;
        }
        TurnAway(check);
        *should = false;
    });

    COND_HOOK(OnDialogLoaded, EVENT_PRIORITY_NORMAL, IS_RANDO, [](IEvent* event) {
        auto* ev = (OnDialogLoaded*)event;
        std::string line;
        if (ev->textId == ASSET_DAC_DIALOG_MUMBO_FAIL_TO_BUY && sUnpaid != RC_UNKNOWN) {
            const std::string world = Dialogs::GetWorldName(StaticData::Checks[sUnpaid].levelId);
            line = Dialogs::GetSharedLine("mumbo_unseen", RI_UNKNOWN, { { "{world}", world } });
        } else if (ev->textId == ASSET_DAC_DIALOG_MUMBO_FAIL_TO_BUY && sMissing != RI_UNKNOWN) {
            line = Dialogs::GetSharedLine("mumbo_unowned", sMissing);
        } else if (ev->textId == ASSET_DAC_DIALOG_MUMBO_FAIL_TO_BUY ||
                   ev->textId == ASSET_DAB_DIALOG_MUMBO_NOT_ENOUGH_TOKENS) {
            const std::string price = std::to_string(Logic::GetTransformationCost((transformation_e)D_8037DDF0));
            const std::string have = std::to_string(item_getCount(ITEM_1C_MUMBO_TOKEN));
            line = Dialogs::GetSharedLine("mumbo_price", RI_UNKNOWN, { { "{count}", price }, { "{have}", have } });
        }
        if (!line.empty()) {
            Dialogs::UseDialog(ev, Dialogs::MakeSpokenDialog(Dialogs::kMumboSpeaks, line));
        }
    });

    COND_VB_SHOULD(VB_MUMBO_RANDOM_EVENT, EVENT_PRIORITY_NORMAL, IS_RANDO, { *should = false; });

    COND_VB_SHOULD(VB_MUMBO_CAST, EVENT_PRIORITY_NORMAL, IS_RANDO, {
        const RandoCheckId check = GetPaymentCheck(va_arg(args, s32));
        Actor* mumbo = va_arg(args, Actor*);
        if (!IsPlaced(check)) {
            return;
        }
        const RandoItemId own = StaticData::Checks[check].randoItemId;
        const bool isPaying = !ItemQueue::IsEligible(check);
        const bool isPayingForIt = isPaying && GetHeldItem(check) == own;
        if (isPaying && !isPayingForIt) {
            sReward = check;
            const f32 scale = anctrl_getDuration(mumbo->anctrl) / kCastSeconds;
            timedFunc_set_0(kCameraDelay * scale, StartCamera);
            timedFunc_set_0(kRewardDelay * scale, DropReward);
        }
        if (ItemQueue::GetReceivedCount(own) == 0 && !isPayingForIt) {
            *should = false;
        }
    });

    COND_HOOK(OnMapLoad, EVENT_PRIORITY_NORMAL, hasEntrances, [](IEvent* event) {
        auto* ev = (OnMapLoad*)event;
        EnterMap(ev->prevMap, ev->nextMap);
    });

    COND_HOOK(OnMapLoaded, EVENT_PRIORITY_NORMAL, hasEntrances,
              [](IEvent* event) { SpawnPad(((OnMapLoaded*)event)->nextMap); });

    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, hasEntrances, [](IEvent* event) { UsePad(); });

    COND_VB_SHOULD(VB_AFFORD_MUMBO_PAD, EVENT_PRIORITY_LOW, hasEntrances, {
        const LairPad* pad = GetLairPad(gsworld_getMap());
        if (pad != nullptr) {
            *should = OwnsTransformation(pad->transId);
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterMumbo_Init, { "IS_RANDO" });

} // namespace Rando
