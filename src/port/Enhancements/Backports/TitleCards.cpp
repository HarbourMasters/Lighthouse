#include <libultraship/bridge.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "factories/bk64/MapFactory.h"

#include "port/Enhancements/Backports/TitleCards.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/GameStatus.h"
#include "port/Localization/Language.h"
#include "port/ResourceHelpers.h"
#include "port/Romhack/RomhackConfig.h"
#include "port/ShipInit.hpp"
#include "port/UI/cvar_prefixes.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "core1/core1.h"
#include "core1/sprite.h"
#include "core2/anctrl.h"
#include "core2/gc/transition.h"
#include "core2/print.h"

extern s32 print_sCurrentFont;
extern s32 print_sMonospacedModeEnabled;
extern char print_sPreviousBoldLetter;
f32 print_calculateLetterXPos(u8 letter, f32* xPtr, f32* yPtr, f32 arg3);
void print_applyTextureToBoldFontLetter(BKSpriteTextureBlock* alphaMask, BKSpriteTextureBlock* texture);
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
    bool sub;
    f32 scale;
    s32 x;
    s32 y;
};

std::string sName;
std::vector<Line> sLines;
std::vector<BKSpriteTextureBlock*> sSubGlyphs[2];
bool sSubGlyphsStale = true;
std::mutex sHackTitleMapsMutex;
std::set<s32> sHackTitleMaps;

constexpr s32 kSetupAssetBase = 0x71C; // file_openMap
constexpr s32 kCategoryActor = 6;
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

// Hacks leave a note to the player on the pause pages they don't use
constexpr const char* kPlaceholderWords[] = { "IGNORE", "UNUSED", "<" };

bool TitleCards_IsPlaceholder(std::string name) {
    std::transform(name.begin(), name.end(), name.begin(), [](u8 c) { return (char)std::toupper(c); });
    return std::none_of(name.begin(), name.end(), [](u8 c) { return std::isalnum(c) != 0; }) ||
           std::any_of(std::begin(kPlaceholderWords), std::end(kPlaceholderWords),
                       [&](const char* word) { return name.find(word) != std::string::npos; });
}

void TitleCards_RecordSetup(const char* path, const BK64::MapData& data) {
    uint32_t asset = 0;
    if (!Lighthouse::AssetHexFromPath(path, asset)) {
        return;
    }
    static const std::set<s32> sEntryActors = [] {
        std::set<s32> actors;
        for (s32 exit = 1; exit < 0x80; exit++) {
            if (const s32 actor = nodeprop_getExitActorId(exit); actor != 0) {
                actors.insert(actor);
            }
        }
        return actors;
    }();
    size_t entries = 0;
    size_t others = 0;
    for (const BK64::CubeData& cube : data.mCubes) {
        others += cube.props.size();
        for (const BK64::NodeProp& node : cube.nodeProps) {
            if (node.bit6 == kCategoryActor && !node.bit0 && sEntryActors.contains(node.unk8)) {
                entries++;
            } else {
                others++;
            }
        }
    }
    const s32 map = (s32)asset - kSetupAssetBase;
    std::lock_guard<std::mutex> lock(sHackTitleMapsMutex);
    if (entries > 0 && others == 0) {
        sHackTitleMaps.insert(map);
    } else {
        sHackTitleMaps.erase(map);
    }
}

bool TitleCards_IsHackTitleMap(s32 map) {
    const std::string path = ResourceHelpers_GetActiveAssetPath(map + kSetupAssetBase);
    if (!path.empty()) {
        GetResourceByName(path.c_str());
    }
    std::lock_guard<std::mutex> lock(sHackTitleMapsMutex);
    return sHackTitleMaps.contains(map);
}

std::string TitleCards_Name(s32 map) {
    if (map == MAP_91_FILE_SELECT) {
        sLevel = -1;
        return "";
    }
    if (RomhackConfig_IsActive() && TitleCards_IsHackTitleMap(map)) {
        return "";
    }
    const s32 level = GameStatus_GetDisplayLevel(map);
    const bool newLevel = level != sLevel;
    sLevel = level;
    if (RomhackConfig_IsActive()) {
        const char* name = newLevel ? GameStatus_GetRomhackLevelName((enum level_e)level) : nullptr;
        return name != nullptr && !TitleCards_IsPlaceholder(name) ? name : "";
    }
    const char* areaName = GameStatus_GetAreaName(map);
    if (areaName[0] == '\0') {
        return "";
    }
    if (!newLevel &&
        CVarGetInteger(CVAR_ENHANCEMENT("Backports.TitleCardAreas"), AREAS_EVERY_AREA) == AREAS_NEW_WORLDS) {
        return "";
    }
    if (TitleCards_Style() == STYLE_CORRUPTED_JIGGIES) {
        return areaName;
    }
    const GameStatusLocation location = GameStatus_GetLocation(map);
    return location.area.empty() ? location.level : location.level + ": " + location.area;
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

void TitleCards_AddLines(const std::string& text, bool sub) {
    const f32 scale = sub ? kTooieSmallScale : 1.0f;
    std::istringstream words(text);
    std::string line;
    for (std::string word; words >> word;) {
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && (longer.size() > kTooieMaxLetters || TitleCards_Width(longer, scale) > kTooieMaxWidth)) {
            sLines.push_back({ line, sub, scale });
            line = word;
        } else {
            line = longer;
        }
    }
    if (!line.empty()) {
        sLines.push_back({ line.substr(0, kTooieMaxLetters), sub, scale });
    }
}

void TitleCards_Layout() {
    sLines.clear();
    const size_t colon = sName.find(": ");
    TitleCards_AddLines(sName.substr(0, colon), false);
    if (colon != std::string::npos) {
        TitleCards_AddLines("(" + sName.substr(colon + 2) + ")", true);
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

void TitleCards_LoadSubGlyphs() {
    BKSprite* pattern = (BKSprite*)assetcache_get(SPRITE_BOLD_FONT_PINK_SPHERE_TEXTURE);
    BKSpriteTextureBlock* fill = (BKSpriteTextureBlock*)(sprite_getFramePtr(pattern, 0) + 1);
    const enum asset_e masks[] = { SPRITE_BOLD_FONT_NUMBERS_ALPHAMASK, SPRITE_BOLD_FONT_LETTERS_ALPHAMASK };
    for (size_t set = 0; set < 2; set++) {
        BKSprite* mask = (BKSprite*)assetcache_get(masks[set]);
        if (mask->type == SPRITE_TYPE_RGBA32) {
            BKSpriteFrame* frame = sprite_getFramePtr(mask, 0);
            BKSpriteTextureBlock* chunk = (BKSpriteTextureBlock*)(frame + 1);
            for (size_t i = 0; i < (size_t)frame->chunkCnt; i++) {
                const size_t pixelBytes = (size_t)chunk->w * chunk->h * 4;
                if (i == sSubGlyphs[set].size()) {
                    const size_t size = sizeof(BKSpriteTextureBlock) + pixelBytes;
                    BKSpriteTextureBlock* glyph = (BKSpriteTextureBlock*)bk_malloc(size);
                    std::memcpy(glyph, chunk, size);
                    print_applyTextureToBoldFontLetter(glyph, fill);
                    sSubGlyphs[set].push_back(glyph);
                }
                CALL_EVENT(OnBoldFontLetterBuilt, sSubGlyphs[set][i], chunk, fill);
                u8* next = (u8*)(chunk + 1);
                while ((uintptr_t)next % 8) {
                    next++;
                }
                chunk = (BKSpriteTextureBlock*)(next + pixelBytes);
            }
        }
        assetcache_release(mask);
    }
    assetcache_release(pattern);
    sSubGlyphsStale = false;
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
            if (line.sub && sSubGlyphsStale) {
                TitleCards_LoadSubGlyphs();
            }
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
        const std::string cardName = TitleCards_Name(map);
        const char* name = cardName.c_str();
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
    COND_HOOK(OnBoldFontReset, EVENT_PRIORITY_NORMAL, enabled, [](IEvent*) { sSubGlyphsStale = true; });
    COND_HOOK(ResolveBoldFontLetter, EVENT_PRIORITY_NORMAL, enabled, [](IEvent* event) {
        ResolveBoldFontLetter* ev = (ResolveBoldFontLetter*)event;
        if (print_sCurrentFont != 1) {
            return;
        }
        for (const Line& line : sLines) {
            if (line.sub && ev->string == line.text.data()) {
                const std::vector<BKSpriteTextureBlock*>& glyphs = sSubGlyphs[ev->letterId < 10 ? 0 : 1];
                const size_t index = ev->letterId < 10 ? ev->letterId : ev->letterId - 10;
                if (index < glyphs.size()) {
                    *ev->sprite = glyphs[index];
                }
                return;
            }
        }
    });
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

static void RegisterTitleCardsSetups_Init() {
    COND_HOOK(OnMapSetupRead, EVENT_PRIORITY_NORMAL, RomhackConfig_IsActive(), [](IEvent* event) {
        OnMapSetupRead* ev = (OnMapSetupRead*)event;
        TitleCards_RecordSetup(ev->path, *(const BK64::MapData*)ev->map);
    });
}

static RegisterShipInitFunc initTitleCardsSetups(RegisterTitleCardsSetups_Init, { "BOOT" });
