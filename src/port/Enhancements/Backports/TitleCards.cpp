#include <libultraship/bridge.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "port/Enhancements/Backports/TitleCards.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/GameStatus.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/ShipInit.hpp"
#include "port/UI/DeveloperTools/MapNames.h"
#include "port/UI/cvar_prefixes.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core1/core1.h"
#include "core2/anctrl.h"
#include "core2/gc/transition.h"
#include "core2/print.h"

extern s32 print_sCurrentFont;
extern s32 print_sMonospacedModeEnabled;
extern char print_sPreviousBoldLetter;
f32 print_calculateLetterXPos(u8 letter, f32* xPtr, f32* yPtr, f32 arg3);
void text_setNormalTextAlpha(s32 alpha);

struct TitleCardsTransition {
    s32 unk0;
    void* info;
    u8 state;
    void* model;
    f32 rotation;
    f32 timer;
    AnimCtrl* anctrl;
    s32 substate;
};
extern TitleCardsTransition s_current_transition;
}

#define CVAR_TITLE_CARDS CVAR_ENHANCEMENT("Backports.TitleCards")
#define CVAR_TITLE_CARD_STYLE CVAR_ENHANCEMENT("Backports.TitleCardStyle")

namespace {

enum Style { STYLE_TOOIE, STYLE_CORRUPTED_JIGGIES };
enum Areas { AREAS_EVERY_AREA, AREAS_NEW_WORLDS };
enum State { STATE_NONE, STATE_ARRIVING, STATE_WAITING, STATE_FADING_IN, STATE_HOLDING, STATE_FADING_OUT };

// Banjo-Tooie faithful
constexpr f32 kTooieFadeInSeconds = 0.4f;
constexpr f32 kTooieHoldSeconds = 2.4f;
constexpr f32 kTooieFadeOutSeconds = 0.6f;
constexpr f32 kTooieLineHeight = 25.0f;
constexpr f32 kTooieBelowMiddle = 62.5f;
constexpr f32 kTooieSmallScale = 0.75f;
constexpr f32 kTooieMaxWidth = 270.0f;
constexpr size_t kTooieMaxLetters = 31; // printbuffer_draw's letter_x_coords holds 32

// The Corrupted Jiggies style
constexpr u8 kTransitionFadingIn = 4;
constexpr s32 kBannerX = 0x24;
constexpr f32 kBannerHiddenY = 250.0f;
constexpr f32 kBannerShownY = 200.0f;
constexpr f32 kBannerAboveDialogY = 160.0f;
constexpr f32 kBannerHoldSeconds = 5.0f;
constexpr f32 kBannerScale = 0.5f;

struct Line {
    std::string text;
    f32 scale;
    s32 x;
    s32 y;
};

std::string sName;
std::vector<Line> sLines;
State sState = STATE_NONE;
f32 sTimer = 0.0f;
u8 sAlpha = 0;
s32 sMap = -1;
s32 sLevel = -1;
f32 sBannerY = kBannerHiddenY;
f32 sBannerDelay = 0.0f;
bool sBannerHidden = false;
bool sForced = false;

// A romhack's banner keeps its style until the option is turned on
Style TitleCards_Style() {
    if (!CVarGetInteger(CVAR_TITLE_CARDS, 0)) {
        return STYLE_CORRUPTED_JIGGIES;
    }
    return (Style)CVarGetInteger(CVAR_TITLE_CARD_STYLE, STYLE_TOOIE);
}

const char* TitleCards_AreaName(s32 map) {
    if (map <= 0 || map >= MAP_NUM_MAPS) {
        return "";
    }
    const MapNameEntry& entry = mapNames[map];
    if (std::strncmp(entry.displayName, "CS ", 3) == 0 || std::strcmp(entry.shortName, "Unused") == 0) {
        return "";
    }
    return entry.shortName;
}

// Hacks leave a note to the player on the pause pages they don't use
constexpr const char* kPlaceholderWords[] = { "IGNORE", "UNUSED", "<" };

bool TitleCards_IsPlaceholder(std::string name) {
    std::transform(name.begin(), name.end(), name.begin(), [](u8 c) { return (char)std::toupper(c); });
    return std::none_of(name.begin(), name.end(), [](u8 c) { return std::isalnum(c) != 0; }) ||
           std::any_of(std::begin(kPlaceholderWords), std::end(kPlaceholderWords),
                       [&](const char* word) { return name.find(word) != std::string::npos; });
}

const char* TitleCards_Name(s32 map) {
    // File select is in Spiral Mountain's level
    if (map == MAP_91_FILE_SELECT) {
        sLevel = -1;
        return "";
    }
    const s32 level = map_getLevel((enum map_e)map);
    const bool newLevel = level != sLevel;
    sLevel = level;
    if (RomhackConfig_IsActive()) {
        const char* name = newLevel ? GameStatus_GetRomhackLevelName((enum level_e)level) : nullptr;
        return name != nullptr && !TitleCards_IsPlaceholder(name) ? name : "";
    }
    if (CVarGetInteger(CVAR_ENHANCEMENT("Backports.TitleCardAreas"), AREAS_EVERY_AREA) == AREAS_NEW_WORLDS) {
        if (!newLevel) {
            return "";
        }
        if (level < LEVEL_C_BOSS) {
            return GameStatus_GetLevelName((enum level_e)level);
        }
    }
    return TitleCards_AreaName(map);
}

f32 TitleCards_Width(const std::string& text, f32 scale) {
    const s32 savedFont = print_sCurrentFont;
    const s32 savedMonospaced = print_sMonospacedModeEnabled;
    const char savedPrevious = print_sPreviousBoldLetter;
    print_sCurrentFont = 1;
    print_sMonospacedModeEnabled = 0;
    print_sPreviousBoldLetter = 0;
    f32 x = 0.0f;
    f32 y = 0.0f;
    for (const char letter : text) {
        print_calculateLetterXPos((u8)letter, &x, &y, scale);
    }
    print_sCurrentFont = savedFont;
    print_sMonospacedModeEnabled = savedMonospaced;
    print_sPreviousBoldLetter = savedPrevious;
    return x + 4.0f * scale;
}

void TitleCards_AddLines(const std::string& text, f32 scale) {
    std::istringstream words(text);
    std::string line;
    for (std::string word; words >> word;) {
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && (longer.size() > kTooieMaxLetters || TitleCards_Width(longer, scale) > kTooieMaxWidth)) {
            sLines.push_back({ line, scale });
            line = word;
        } else {
            line = longer;
        }
    }
    if (!line.empty()) {
        sLines.push_back({ line.substr(0, kTooieMaxLetters), scale });
    }
}

void TitleCards_Layout() {
    sLines.clear();
    const size_t colon = sName.find(": ");
    TitleCards_AddLines(sName.substr(0, colon), 1.0f);
    if (colon != std::string::npos) {
        TitleCards_AddLines(sName.substr(colon + 2), kTooieSmallScale);
    }
    f32 y = (gFramebufferHeight - sLines.size() * kTooieLineHeight) * 0.5f + kTooieBelowMiddle;
    for (Line& line : sLines) {
        const f32 width = TitleCards_Width(line.text, line.scale);
        const f32 lastLetterWidth = TitleCards_Width(line.text.substr(line.text.size() - 1), 1.0f);
        line.x = (s32)((gFramebufferWidth - width + lastLetterWidth) * 0.5f);
        line.y = (s32)y;
        y += kTooieLineHeight;
    }
}

u8 TitleCards_Ease(f32 progress) {
    return (u8)((1.0f - cosf(std::clamp(progress, 0.0f, 1.0f) * (f32)M_PI)) * 0.5f * 255.0f);
}

void TitleCards_SetState(State state) {
    sState = state;
    sTimer = 0.0f;
}

void TitleCards_UpdateTooie() {
    if (getGameMode() != GAME_MODE_3_NORMAL) {
        return;
    }
    sTimer += time_getDelta();
    switch (sState) {
        case STATE_WAITING:
            if (gctransition_done()) {
                TitleCards_Layout();
                sAlpha = 0;
                TitleCards_SetState(STATE_FADING_IN);
            }
            break;
        case STATE_FADING_IN:
            sAlpha = TitleCards_Ease(sTimer / kTooieFadeInSeconds);
            if (sTimer >= kTooieFadeInSeconds) {
                TitleCards_SetState(STATE_HOLDING);
            }
            break;
        case STATE_HOLDING:
            if (sTimer >= kTooieHoldSeconds) {
                TitleCards_SetState(STATE_FADING_OUT);
            }
            break;
        case STATE_FADING_OUT:
            sAlpha = 255 - TitleCards_Ease(sTimer / kTooieFadeOutSeconds);
            if (sTimer >= kTooieFadeOutSeconds) {
                TitleCards_SetState(STATE_NONE);
            }
            break;
        default:
            break;
    }
}

f32 TitleCards_FrameScale() {
    return std::max(time_getDelta() * 30.0f, 1.0f);
}

void TitleCards_UpdateBanner() {
    if (sState == STATE_WAITING) {
        const AnimCtrl* anim = s_current_transition.anctrl;
        const bool fallingJiggies = anim != NULL && anim->index == ASSET_1F5_ANIM_TRANSITION_FALLING_JIGGIES;
        sBannerHidden = s_current_transition.state != kTransitionFadingIn;
        sBannerDelay = fallingJiggies ? 4.4f : 2.4f;
        sBannerY = kBannerHiddenY;
        sAlpha = 0xFF;
        TitleCards_SetState(STATE_HOLDING);
    }
    sTimer += time_getDelta();
    if (getGameMode() != GAME_MODE_3_NORMAL) {
        sBannerHidden = true;
    }
    if (sTimer < sBannerDelay) {
        return;
    }
    const f32 target =
        sBannerHidden ? kBannerHiddenY : (gcdialog_hasCurrentTextId() ? kBannerAboveDialogY : kBannerShownY);
    const f32 difference = target - sBannerY;
    sBannerY = fabsf(difference) < 1.0f ? target : sBannerY + difference * TitleCards_FrameScale() * 0.25f;
    if (sTimer > sBannerDelay + kBannerHoldSeconds) {
        sAlpha = (u8)std::max((s32)(sAlpha - TitleCards_FrameScale() * 8.0f), 0);
        if (sAlpha == 0) {
            TitleCards_SetState(STATE_NONE);
        }
    }
}

void TitleCards_Draw() {
    if (sState < STATE_FADING_IN) {
        return;
    }
    text_setNormalTextAlpha(sAlpha);
    if (TitleCards_Style() == STYLE_CORRUPTED_JIGGIES) {
        print_bold_overlapping(kBannerX, (s32)sBannerY, kBannerScale, (u8*)sName.data());
    } else if (getGameMode() == GAME_MODE_3_NORMAL) {
        for (Line& line : sLines) {
            print_bold_overlapping(line.x, line.y, -line.scale, (u8*)line.text.data());
        }
    }
    text_setNormalTextAlpha(0xFF);
}

void RegisterTitleCards_Init() {
    const bool enabled = CVarGetInteger(CVAR_TITLE_CARDS, 0) || sForced;
    sState = STATE_NONE;
    sMap = -1;
    sLevel = -1;

    COND_HOOK(OnMapLoad, EVENT_PRIORITY_NORMAL, enabled, [](IEvent* event) {
        const s32 map = ((OnMapLoad*)event)->nextMap;
        if (map == sMap && TitleCards_Style() == STYLE_CORRUPTED_JIGGIES) {
            return;
        }
        sMap = map;
        const char* name = TitleCards_Name(map);
        CALL_EVENT(OnTitleCard, map, &name);
        sName = name;
        std::transform(sName.begin(), sName.end(), sName.begin(), [](u8 c) { return (char)std::toupper(c); });
        sName.erase(0, sName.find_first_not_of(' '));
        sName.erase(sName.find_last_not_of(' ') + 1);
        TitleCards_SetState(sName.empty() ? STATE_NONE : STATE_ARRIVING);
    });
    COND_HOOK(GameFrameUpdate, EVENT_PRIORITY_NORMAL, enabled, [](IEvent*) {
        if (sState == STATE_ARRIVING) {
            // Scenes that swap maps have no transition
            TitleCards_SetState(gctransition_done() ? STATE_NONE : STATE_WAITING);
        }
        if (sState == STATE_NONE) {
            return;
        }
        if (TitleCards_Style() == STYLE_CORRUPTED_JIGGIES) {
            TitleCards_UpdateBanner();
        } else {
            TitleCards_UpdateTooie();
        }
    });
    COND_HOOK(OnHudDraw, EVENT_PRIORITY_NORMAL, enabled, [](IEvent*) { TitleCards_Draw(); });
    COND_VB_SHOULD(VB_PRINT_FONT_WHITE, EVENT_PRIORITY_NORMAL, enabled, {
        const char* string = va_arg(args, const char*);
        if (string == sName.data()) {
            *should = false;
        }
        for (const Line& line : sLines) {
            if (string == line.text.data()) {
                *should = false;
            }
        }
    });
}

} // namespace

void TitleCards_ForceEnable() {
    sForced = true;
    RegisterTitleCards_Init();
}

static RegisterShipInitFunc initTitleCards(RegisterTitleCards_Init, { CVAR_TITLE_CARDS, CVAR_TITLE_CARD_STYLE });
