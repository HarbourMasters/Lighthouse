#include <libultraship/bridge.h>
#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>

#include "port/Enhancements/Cutscenes/CutsceneSkips.h"
#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Romhack/Shared/HackShared.h"
#include "port/Romhack/Specific/CorruptedJiggies/CorruptedJiggies.h"

extern "C" {
#include "enums.h"
#include "functions.h"
#include "rand.h"
#include "core1/main.h"
#include "core2/gc/zoombox.h"
#include "core2/timedfunc.h"

extern f32 D_8037DE04; // the taunt timer
extern f32 D_80367680; // the time between taunts
}

namespace {

// Whole words, in one text or in every text (0), applied in order: spelling, then grammar
struct Correction {
    s32 textId;
    const char* from;
    const char* to;
};

constexpr Correction kCorrections[] = {
    { 0, "COULDNT", "COULDN'T" },
    { 0, "DIDNT", "DIDN'T" },
    { 0, "DOESNT", "DOESN'T" },
    { 0, "DONT", "DON'T" },
    { 0, "GRUNTYS", "GRUNTY'S" },
    { 0, "ILL", "I'LL" },
    { 0, "IM", "I'M" },
    { 0, "ISNT", "ISN'T" },
    { 0, "ITS", "IT'S" },
    { 0, "IVE", "I'VE" },
    { 0, "LETS", "LET'S" },
    { 0, "THATS", "THAT'S" },
    { 0, "THERES", "THERE'S" },
    { 0, "WHATS", "WHAT'S" },
    { 0, "WHERES", "WHERE'S" },
    { 0, "WHOS", "WHO'S" },
    { 0, "YOULL", "YOU'LL" },
    { 0, "YOURE", "YOU'RE" },
    { 0, "CONGAS'S", "CONGA'S" },
    { 0, "CORRUPDET", "CORRUPTED" },
    { 0, "DISAPEAR", "DISAPPEAR" },
    { 0, "EVERTHING", "EVERYTHING" },
    { 0, "EXACLTY", "EXACTLY" },
    { 0, "EXTREM", "EXTREMELY" },
    { 0, "FORGETT", "FORGET" },
    { 0, "GRAVEYARDKEEPER", "GRAVEYARD KEEPER" },
    { 0, "HONEYCOMP", "HONEYCOMB" },
    { 0, "HUBBSVILLAGE", "HUBBS VILLAGE" },
    { 0, "IAM", "I AM" },
    { 0, "JUMP.REMEMBER", "JUMP. REMEMBER" },
    { 0, "KAZOOIEI", "KAZOOIE, I" },
    { 0, "LEAVE&", "LEAVE." },
    { 0, "PUZZEL", "PUZZLE" },
    { 0, "RARLEY", "RARELY" },
    { 0, "ROMHACKCREATER", "ROMHACK CREATOR" },
    { 0, "SCAVANGED", "SCAVENGED" },
    { 0, "SPIRALMOUNTAIN", "SPIRAL MOUNTAIN" },
    { 0, "SPIRALMOUNTAN", "SPIRAL MOUNTAIN" },
    { 0xA71, "THAN", "THEN" },
    { 0xB9B, "WERE", "WE'RE" },
    { 0xC15, "WITCHES NAME", "WITCH'S NAME" },
    { 0xCCC, "ARE BE", "ARE" },
    { 0xD92, "THOUGH", "THROUGH" },
    { 0xD93, "USE YOU", "US YOU" },
    { 0xD94, "BREATH", "BREATHE" },
    { 0xDAD, "THOUGH", "THROUGH" },
    { 0xDB5, "TO UNREALISTIC", "TOO UNREALISTIC" },
    { 0xDF5, "GRAND", "GRANT" },
    { 0xF8D, "THAN", "THEN" },
    { 0, "MATE ?", "MATE?" },
    { 0, "TOOIE ?", "TOOIE?" },
    { 0x1139, "IN WORLD 6.", "IN WORLD 6?" },
    { 0xA0B, "COMING HERE AND DROP ALL", "COMING HERE AND DROPPING ALL" },
    { 0xA0B, "WORKED AND AT THAT POINT IT DIDN'T FIT THE WORLD ANYMORE, THAT'S WHY",
      "WORKED, AND BY THEN IT DIDN'T FIT THE WORLD ANYMORE. THAT'S WHY" },
    { 0xA0B, "SHALL WE STOP THEM AND WE GET", "SHOULD WE STOP THEM AND GET" },
    { 0xA0E, "INVINCIBLE CRUSTACEAN BRAIN!.", "INVINCIBLE, CRUSTACEAN BRAIN!" },
    { 0, "WITH THAT YOU CAN SHOOT IT OUT", "YOU CAN SHOOT THEM OUT" },
    { 0xA12, "GOOD THAT YOU ARE HERE", "GOOD THING YOU ARE HERE" },
    { 0, "EASY EARNED", "EASILY EARNED" },
    { 0, "INFORMATION HOW TO", "INFORMATION ON HOW TO" },
    { 0, "MOSQUITOES WILL EAT", "MOSQUITOES EAT" },
    { 0xA16, "CAN NOT MORE CRY?", "CAN NO MORE CRY?" },
    { 0, "IF IT IS NOT MY", "IF IT ISN'T MY" },
    { 0xA17, "A ONE TIME PAY FOR AN ABSURDLY", "A ONE-TIME PAYMENT AT AN ABSURDLY" },
    { 0xA23, "WHILE I WAS ENJOY MY", "WHILE I WAS ENJOYING MY" },
    { 0xA23, "HANDS....", "HANDS..." },
    { 0xA23, "REALLY YOU SABREMAN?", "REALLY YOU, SABREMAN?" },
    { 0xA6F, "LIKE THE ONE IN HABU FOREST", "LIKE THE ONE IN HABU FOREST." },
    { 0xA71, "WHAT DO YOU MEAN YOU RED FLAMINGO?", "WHAT DO YOU MEAN, YOU RED FLAMINGO?" },
    { 0xA71, "MAYBE THEN I DO NOT THINK I CAN HELP YOU", "THEN I DON'T THINK I CAN HELP YOU" },
    { 0xA71, "WAIT I REMEMBER.", "WAIT, I REMEMBER." },
    { 0xA71, "BUT WELL.", "OH WELL." },
    { 0xA78, "THIS DOOR I GUARD GRUNTY'S SEAL THAT BLOCKS", "BEHIND THIS DOOR I GUARD GRUNTY'S SEAL, WHICH BLOCKS" },
    { 0xA79, "COULDN'T HAVE JUST BROUGHT US", "COULDN'T YOU HAVE JUST BROUGHT US" },
    { 0xA7C, "WHAT I MEAN WITH THAT?", "WHAT I MEAN BY THAT?" },
    { 0xA7E, "BETTER DON'T THINK ABOUT IT", "BETTER NOT THINK ABOUT IT" },
    { 0xA7F, "GUARDIANS RINGS OH EXAMINER", "GUARDIANS' RINGS, OH EXAMINER" },
    { 0xA80, "ONLY JOKING MORTAL!", "ONLY JOKING, MORTAL!" },
    { 0xA80, "THIS PIECE OF JUNK WE FOUND", "THIS PIECE OF JUNK WE FOUND." },
    { 0xA80, "WHAT REALLY?", "WHAT, REALLY?" },
    { 0xAD4, "LIKE IT NORMALLY DO", "LIKE THEY NORMALLY DO" },
    { 0xADA, "CREDITS, BUT DIDN'T THE UGLY SCARECROW PROMISED SOMETHING THAT SOMETHING HAPPENS",
      "CREDITS... DIDN'T THE UGLY SCARECROW PROMISE THAT SOMETHING HAPPENS" },
    { 0xADA, "LIKE FOR A SECRET NEW AREA", "LIKE A SECRET NEW AREA" },
    { 0xADA, "AND WATCHED THE CREDITS", "AND WATCH THE CREDITS" },
    { 0xADA, "THAT MEAN WHEN", "THAT MEANS WHEN" },
    { 0xADD, "LOOK TO THE OTHER WAY", "LOOK THE OTHER WAY" },
    { 0xB3F, "PITCH FORK", "PITCHFORK" },
    { 0xB40, "BACK TO WORK, NOW I CAN EVEN", "BACK TO WORK. NOW I CAN EVEN" },
    { 0xB44, "MY FACTORY YOU LITTLE SHIT?", "MY FACTORY, YOU LITTLE SHIT?" },
    { 0, "START TO MOCKING ME", "START MOCKING ME" },
    { 0, "MUCH BETTER AS THOSE", "MUCH BETTER THAN THOSE" },
    { 0, "SO IN ALL BETTER THAN", "ALL IN ALL, BETTER THAN" },
    { 0, "FULL WITH", "FULL OF" },
    { 0xB45, "HONEY.. WHAT", "HONEY... WHAT" },
    { 0xB4B, "OPTIONAL AND WITH ME, THE GREAT MONEYBAG, WAS A CREATIVE",
      "OPTIONAL, AND USING ME, THE GREAT MONEYBAG, IS A CREATIVE" },
    { 0xB4B, "BOOST MOTIVATION AND GETTING BETTER TOOLS", "BOOST MOTIVATION AND GET BETTER TOOLS" },
    { 0xB4B, "WHO SUPPORTS I GUESS?.", "WHO SUPPORTS HIM, I GUESS?" },
    { 0xB51, "CONGRATULATIONS YOU", "CONGRATULATIONS, YOU" },
    { 0xB51, "CAPABLE OF..", "CAPABLE OF..." },
    { 0xC11, "DANGEROUS CREATURES LIVE IN IT", "DANGEROUS CREATURES LIVE IN IT." },
    { 0xC12, "SENSED THE BIG BUSINESS", "SENSED BIG BUSINESS" },
    { 0xC12, "NOTES ARE VALUABLE YOU KNOW.", "NOTES ARE VALUABLE, YOU KNOW." },
    { 0xC12, "ABOUT THIS BANJO?!", "ABOUT THIS, BANJO?!" },
    { 0xC13, ", ELSE YOU'RE", ", OR ELSE YOU'RE" },
    { 0xC15, "EXPENSIVE IN PRODUCTION", "EXPENSIVE TO PRODUCE" },
    { 0xC15, "WINKYBUNION THAT'S", "WINKYBUNION, THAT'S" },
    { 0xC15, "WHY ARE VILLAINS EVEN BUILD", "WHY DO VILLAINS EVEN BUILD" },
    { 0xC15, "THEREBY GRUNTY WAS AS ALWAYS NOT A CHALLENGE FOR US.", "AS ALWAYS, GRUNTY WASN'T A CHALLENGE FOR US." },
    { 0xC16, "IN SPIRAL MOUNTAIN.", "IN SPIRAL MOUNTAIN?" },
    { 0xC16, "NEXT ADVENTURE FROM HIM", "NEXT ADVENTURE BY HIM" },
    { 0xC16, "NEXT GAME BANJO-GRUNTZOOIE", "NEXT GAME, BANJO-GRUNTZOOIE" },
    { 0xC16, "WITH ME IN IT BY THE WAY", "WITH ME IN IT, BY THE WAY" },
    { 0xC16, "(WHOEVER WOULD BELIEVE THAT HAHAHA)", "(WHO WOULD BELIEVE THAT? HAHAHA)" },
    { 0xC1F, "LIKE SHIT IS EVERYTHING", "LIKE SHIT. IS EVERYTHING" },
    { 0xC6A, "HI COLLEAGUE!", "HI, COLLEAGUE!" },
    { 0xCCA, "HELL AND FREEZING.", "HELL FREEZING OVER." },
    { 0xCCA, "HELP ME GETTING THEM BACK YOU CAN", "HELP ME GET THEM BACK, YOU CAN" },
    { 0xCCA, "GOING TO FREEZING BEFORE", "GOING TO FREEZE OVER BEFORE" },
    { 0xCCC, "IF YOU DIDN'T CATCH THEM ALL", "IF YOU HADN'T CAUGHT THEM ALL" },
    { 0xCCC, "FROM THIS HACK CREATOR", "FROM THIS HACK CREATOR." },
    { 0, "STOP YOU TWO,", "STOP, YOU TWO!" },
    { 0xCCE, "SHE HAD LEARNED", "SHE HAS LEARNED" },
    { 0xE08, "SHE HAD LEARNED", "SHE HAS LEARNED" },
    { 0xDF3, "GETTING ME SOME INFORMATION", "GETTING ME SOME INFORMATION." },
    { 0xE08, "GETTING ME SOME INFORMATION", "GETTING ME SOME INFORMATION." },
    { 0, "THOSE TIMES KAZOOIE", "THOSE TIMES, KAZOOIE" },
    { 0, "LET'S GO KAZOOIE", "LET'S GO, KAZOOIE" },
    { 0xD8F, "LONG TIME NO SEE", "LONG TIME NO SEE!" },
    { 0xD8F, "I TRY MYSELF ON SOME ALCHEMY", "I'M TRYING MY HAND AT SOME ALCHEMY" },
    { 0xD8F, "FIND FOR ME A MUMBO TOKEN", "FIND ME A MUMBO TOKEN" },
    { 0xD91, "LISTEN WORKER 1998.", "LISTEN, WORKER 1998." },
    { 0xD91, "YOU ARE RIGHT WORKER 29,", "YOU ARE RIGHT, WORKER 29." },
    { 0, "WITH THAT THIS GAME WILL BE NO PROBLEM ANYMORE", "WITH THAT, THIS GAME WON'T BE A PROBLEM ANYMORE" },
    { 0xDAD, "MOVE THROUGH WALLS", "MOVE THROUGH WALLS." },
    { 0xD93, "MY VISION GETTING BLURRY AND I START TO FEEL", "MY VISION IS GETTING BLURRY AND I'M STARTING TO FEEL" },
    { 0xD93, "TO US YOU WITCH?", "TO US, YOU WITCH?" },
    { 0xD93, "TURN US BACK AS WELL", "TURN US BACK AS WELL." },
    { 0xD93, "SEE IT FROM THE POSITIVE SIDE", "LOOK ON THE BRIGHT SIDE" },
    { 0xD93, "AS LONG THE REAL BOTTLES", "AS LONG AS THE REAL BOTTLES" },
    { 0xD9C, "YOU COLLECTED ME IN AT LEAST", "YOU'VE COLLECTED ME IN AT LEAST" },
    { 0xD9F, "GOOD A RED FEATHER. WE MUST COLLECT MORE OF IT BECAUSE WHEN I FLY I LOSE SO MUCH OF IT.",
      "GOOD, A RED FEATHER. WE MUST COLLECT MORE OF THEM BECAUSE WHEN I FLY I LOSE SO MANY OF THEM." },
    { 0xDA0, "YOU ARE INVULNERABILITY", "YOU ARE INVULNERABLE" },
    { 0xDA1, "A HONEYCOMB AND IT'S", "A HONEYCOMB, AND IT'S" },
    { 0xDA1, "WHAT A DELICIOUS LUCK", "WHAT DELICIOUS LUCK" },
    { 0xDA1, "THIS LET ME FEEL", "THIS MAKES ME FEEL" },
    { 0xDA2, "SAD FOR YOU I AM", "SADLY FOR YOU, I AM" },
    { 0xDA7, "IT MUST BE BECAUSE IT GIVES ME PLEASURE", "ALSO BECAUSE IT GIVES ME PLEASURE" },
    { 0xDA8, "AND HOW WE'RE GOING TO DO THAT.", "AND HERE'S HOW WE'RE GOING TO DO IT." },
    { 0xDAB, "HAHA WHAT A LOSER.", "HAHA, WHAT A LOSER." },
    { 0xDB0, "FINE. FINE. I GO.", "FINE. FINE. I'LL GO." },
    { 0xDB0, "AND WE WILL SEE US TO YOUR DAY OF DOOM!", "AND WE WILL MEET AGAIN ON YOUR DAY OF DOOM!" },
    { 0xDB4, "NEVERTHELESS WE NEED", "NEVERTHELESS, WE NEED" },
    { 0xDB5, "A OFFICIAL", "AN OFFICIAL" },
    { 0xDB5, "TOO UNREALISTIC YOU KNOW?", "TOO UNREALISTIC, YOU KNOW?" },
    { 0xDB5, "LET'S BETTER HOPE FOR", "LET'S HOPE FOR" },
    { 0xDB5, "I HAVE ALREADY A SCRIPT", "I ALREADY HAVE A SCRIPT" },
    { 0xDB5, "IT LOOKS LIKE THAT THIS IS HIS PLAN FOR \"GRUNTZOOIE\" HIS NEXT GAME.",
      "IT LOOKS LIKE THIS IS HIS PLAN FOR \"GRUNTZOOIE\", HIS NEXT GAME." },
    { 0xDB5, "NOW AFTER THE GAME ENDS WHAT HAPPEN NOW?", "NOW THAT THE GAME IS OVER, WHAT HAPPENS?" },
    { 0xDB5, "EXPLORE THIS SECRET AREA AND COLLECT ALL THINGS OF THE GAME",
      "EXPLORING THIS SECRET AREA AND COLLECTING EVERYTHING IN THE GAME" },
    { 0xDB5, "YEA THAT'S TRUE.", "YEAH, THAT'S TRUE." },
    { 0xDB5, "AND WORKED ALREADY ON THE NEXT GAME. WHAT IS ALSO A LOT BETTER.",
      "AND IS ALREADY WORKING ON THE NEXT GAME, WHICH IS ALSO A LOT BETTER." },
    { 0xDB5, "LIKE ME, WANTS", "LIKE ME WANTS" },
    { 0xDB5, "GRUNTY A SIDEKICK", "GRUNTY, A SIDEKICK" },
    { 0xDB5, "WE WAIT THAT THE END APPEAR,", "WE WAIT FOR THE END TO APPEAR," },
    { 0xDB5, "WE ARE AGAIN IN THE START MENU. NORMAL GAME ENDING STUFF AND I FEEL IT COMES NOW.",
      "WE'RE BACK IN THE START MENU. NORMAL GAME ENDING STUFF, AND I FEEL IT COMING NOW." },
    { 0, "WELCOME BEAR AND BIRD TO", "WELCOME, BEAR AND BIRD, TO" },
    { 0, "WASHES ME DOWN", "WASHED ME DOWN" },
    { 0, "BANJO IS THAT A BIG", "BANJO, IS THAT A BIG" },
    { 0xDFD, "HAVE TO....", "HAVE TO..." },
    { 0xDFE, "WE ARE FAMILY FRIENDLY", "WE ARE FAMILY FRIENDLY." },
    { 0xE03, "SOME GREEN CLOTHES KID SHOWED UP ALL THE TIME THERE, EVEN GAVE",
      "SOME KID IN GREEN SHOWED UP THERE ALL THE TIME AND EVEN GAVE" },
    { 0xE39, "HOW THIS IS GOING TO END", "HOW THIS IS GOING TO END." },
    { 0xE3A, "SCAMMED US?", "SCAM US?" },
    { 0, "APPEARS ON THE TOP OF WHICH", "APPEARS, ON TOP OF WHICH" },
    { 0, "THIS LOOKS NOT LIKE AVALON", "THIS DOESN'T LOOK LIKE AVALON" },
    { 0, "AN CUSTOM", "A CUSTOM" },
    { 0, "SHE'S GOT YOU WITH THAT KAZOOIE", "SHE GOT YOU WITH THAT, KAZOOIE" },
    { 0xE3D, "WELL YOU TWO?", "WELL, YOU TWO?" },
    { 0xE3D, "AND DON'T FORGET WHEN RARELY A FREEZE OR CRASH HAPPEN. SORRY FOR THAT.",
      "AND IF A FREEZE OR CRASH SHOULD HAPPEN, SORRY FOR THAT." },
    { 0xE3D, "COLLECT THE THINGS NEW", "COLLECT THE THINGS AGAIN" },
    { 0xE3D, "DOESN'T COST MUCH TIME", "DOESN'T TAKE MUCH TIME" },
    { 0xE89, "SORRY, YOU BOTH,", "SORRY, YOU TWO," },
    { 0xE89, "CROSSES THESE DOOR", "CROSSES THIS DOOR" },
    { 0xE89, "IS A HARD WORD", "IS A STRONG WORD" },
    { 0xE8B, "WHEN YOU COLLECT ALL THINGS IN THE GAME", "WHEN YOU COLLECT EVERYTHING IN THE GAME" },
    { 0xF57, "SMELLING JUNK.", "SMELLING JUNK?" },
    { 0xF58, "SHOWN ON THE PICTURE", "SHOWN IN THE PICTURE" },
    { 0xF58, "WITH ONE OF HER GRIGGYS", "WITH ONE OF HER GRIGGYS." },
    { 0xF59, "THIS WORLD YOU FIRST HAVE TO", "THIS WORLD, YOU FIRST HAVE TO" },
    { 0xF59, "THE RIGHT AMOUNT OF GRIGGYS WHO ARE", "THE RIGHT NUMBER OF GRIGGYS, WHICH ARE" },
    { 0, "TO BREAK THE SEAL PRESS A.", "TO BREAK THE SEAL, PRESS A." },
    { 0, "ANY GRIGGYS PRESS B TO LEAVE.", "ANY GRIGGYS, PRESS B TO LEAVE." },
    { 0, "HEY A LITTLE MORE RESPECT.", "HEY, A LITTLE MORE RESPECT." },
    { 0xF59, "ACTUALLY FOR NOTHING.", "ACTUALLY, FOR NOTHING." },
    { 0, "EVERY TIME SO MUCH EFFORT", "EVERY TIME, WHEN SO MUCH EFFORT" },
    { 0xF66, "I FOUND THERE THIS GOLD MINE.", "THERE I FOUND THIS GOLD MINE." },
    { 0xF66, "CREATOR CHANGED AND HIS FIRST LANGUAGE ISN'T ENGLISH.",
      "CREATOR CHANGED, AND THAT HIS FIRST LANGUAGE ISN'T ENGLISH?" },
    { 0xF66, "RHYME OLD WITH.", "RHYME, OLD WITCH." },
    { 0xF66, "MAKE SENSE. HE HAS REALLY WRITTEN A LOT NEW", "MAKES SENSE. HE HAS REALLY WRITTEN A LOT OF NEW" },
    { 0xF67, "SMELLS BAD DON'T", "SMELLS BAD, DON'T" },
    { 0xF75, "CALCULATOR BIRDBRAIN?", "CALCULATOR, BIRDBRAIN?" },
    { 0xF78, "SOMEWHERE CLOSE TO PICK THEM FROM YOUR POCKET", "SOMEWHERE CLOSE BY TO PICK THEM FROM YOUR POCKET." },
    { 0xF7E, "LYING UNDER 6 FEET", "LYING SIX FEET UNDER" },
    { 0xF87, "HE REALLY THINK HE", "HE REALLY THINKS HE" },
    { 0xF89, "TO SEE YOU LOSE I ALWAYS CAN GRIN.", "SEEING YOU LOSE ALWAYS MAKES ME GRIN." },
    { 0xF8C, "THIS ROMHACK DON'T", "THIS ROMHACK, DON'T" },
    { 0xF91, "KLUNGO SHOULD RUN LIKE THIS FILTHY TRAITOR,", "KLUNGO HAD BETTER RUN, THAT FILTHY TRAITOR," },
    { 0xF93, "I'LL KEEP IT LATER FOR YOUR TREAT!", "I'LL SAVE IT FOR LATER AS YOUR TREAT!" },
    { 0xF95, "I'M GRUNTY PERFECT", "I'M GRUNTY, PERFECT" },
    { 0xF97, "PERFECT CAN'T YOU SEE?", "PERFECT, CAN'T YOU SEE?" },
    { 0xF97, "THEY'RE LOOK SO TOXIC", "THEY LOOK SO TOXIC" },
    { 0xF99, "KLUNGO A SERVANT THAT JUST", "KLUNGO, A SERVANT WHO JUST" },
    { 0xF99, "BEAT HIM UP ON EVERY DAY", "BEAT HIM UP EVERY DAY" },
    { 0xF99, "SUFFER AND DON'T", "SUFFER, AND DON'T" },
    { 0xF9D, "TOILET THAT'S WHY", "TOILET, THAT'S WHY" },
    { 0xF9D, "WHEN SHE OPEN THE DOOR", "WHEN SHE OPENS THE DOOR" },
    { 0xFA2, "BY THE BIG WITCH SABBATH WHEN", "AT THE BIG WITCHES' SABBATH, WHEN" },
    { 0xFA3, "THIS IS REALLY WELL THOUGHT OUT GAME", "THIS IS A REALLY WELL THOUGHT OUT GAME" },
    { 0, "HERE THIS GARBAGE YOU CAN ALSO STILL HAVE.", "HERE, YOU CAN HAVE THIS GARBAGE TOO." },
    { 0, "MY GRIGGYS IS REALLY FUNNY", "MY GRIGGYS IS REALLY FUNNY," },
    { 0, "FIGHT ME THE ALMIGHTY GRUNTY", "FIGHT ME, THE ALMIGHTY GRUNTY!" },
};

// The hack's text tool kept the low byte of its curly quotes, and some apostrophes are acute accents
constexpr char kQuoteBytes[][2] = { { '\x19', '\'' }, { '\x1C', '"' }, { '\x1D', '"' }, { '\xB4', '\'' } };

std::unordered_map<s32, std::string> sFixedTexts; // empty for a text that needs nothing

bool Dialogs_IsLetter(char c) {
    return (c >= 'A' && c <= 'Z') || c == '\'';
}

std::string Dialogs_Correct(s32 textId, std::string text) {
    for (const auto& [from, to] : kQuoteBytes) {
        std::replace(text.begin(), text.end(), from, to);
    }
    for (size_t at = text.find("  "); at != std::string::npos; at = text.find("  ", at)) {
        text.erase(at, 1);
    }
    for (const Correction& fix : kCorrections) {
        if (fix.textId != 0 && fix.textId != textId) {
            continue;
        }
        const size_t length = std::strlen(fix.from);
        size_t at = text.find(fix.from);
        while (at != std::string::npos) {
            const size_t end = at + length;
            if ((at == 0 || !Dialogs_IsLetter(text[at - 1])) && (end == text.size() || !Dialogs_IsLetter(text[end]))) {
                text.replace(at, length, fix.to);
                at = text.find(fix.from, at + std::strlen(fix.to));
            } else {
                at = text.find(fix.from, end);
            }
        }
    }
    return text;
}

// A text is two runs of strings: a count, then each string's command, length and characters
// Returns null when nothing changes
const char* Dialogs_Fix(s32 textId, const char* text) {
    auto [entry, added] = sFixedTexts.try_emplace(textId);
    std::string& out = entry->second;
    if (added) {
        bool changed = false;
        const char* in = text;
        for (s32 run = 0; run < 2; run++) {
            const u8 count = (u8)*in++;
            out.push_back((char)count);
            for (s32 i = 0; i < count; i++) {
                const char* start = in;
                const u8 length = (u8)in[1];
                in += 2 + length;
                const std::string original(start + 2, strnlen(start + 2, length));
                const std::string fixed = Dialogs_Correct(textId, original);
                // The length is a byte
                if (fixed == original || fixed.size() >= 0xFF) {
                    out.append(start, in);
                    continue;
                }
                changed = true;
                out.push_back(start[0]);
                out.push_back((char)(fixed.size() + 1));
                out.append(fixed);
                out.push_back('\0');
            }
        }
        if (!changed) {
            out.clear();
        }
    }
    return out.empty() ? nullptr : out.data();
}

// Mumbo short of tokens, the beehive, and the note and note-door texts
constexpr int kSuppressedDialogs[] = { 0xDAC, ASSET_D96_DIALOG_BEEHIVE_MEET, 0xF74, 0xF75, 0xF76, 0xF77 };

// Grunty's taunts, in the order she says them
struct Taunt {
    s32 textId;
    bool laugh;
};

constexpr Taunt kTaunts[] = {
    { 0xF96, false }, { 0xF99, false }, { 0xFA1, true },  { 0xF87, false }, { 0xF90, true },  { 0xFA2, false },
    { 0xFA4, false }, { 0xF97, true },  { 0xF94, true },  { 0xF9E, false }, { 0xF95, false }, { 0xFA3, false },
    { 0xF93, false }, { 0xF8F, false }, { 0xF88, true },  { 0xF8D, false }, { 0xF8A, true },  { 0xF8C, false },
    { 0xF8B, true },  { 0xF8E, true },  { 0xF86, false }, { 0xF89, false }, { 0xF9D, false }, { 0xF91, true },
};
constexpr s32 kTauntCount = (s32)std::size(kTaunts);
constexpr s32 kTauntFrame = 0x1642;
constexpr enum asset_e kDialogFrame = ASSET_89D_ZOOMBOX_SPRITE;
constexpr s32 kEscapeText = 0xF82;
constexpr f32 kTauntPeriod = 300.0f;

constexpr s32 kQuietMaps[] = { MAP_2A_MMM_FEATHER_ROOM, MAP_2E_MMM_HONEYCOMB_ROOM, MAP_3C_RBB_KITCHEN,
                               MAP_3D_RBB_NAVIGATION_ROOM, MAP_3F_RBB_CAPTAINS_CABIN };

s32 sTaunt = 0; // 1 to kTauntCount; 0 until the first is picked
bool sLaughing = false;

bool Dialogs_IsTaunt(s32 textId) {
    for (const Taunt& taunt : kTaunts) {
        if (taunt.textId == textId) {
            return true;
        }
    }
    return false;
}

void Dialogs_Laugh() {
    if (gcdialog_hasCurrentTextId()) {
        timedFunc_set_0(0.2f, Dialogs_Laugh);
        return;
    }
    gcsfx_play(SFX_EA_GRUNTY_LAUGH_1);
    sLaughing = false;
}

// A taunt every five minutes of play, held off while a dialog is up
// In the lair, the escaped baddies' taunt comes first
void Dialogs_TauntTick() {
    if (!CorruptedJiggies_InPlay()) {
        return;
    }
    const s32 map = gsworld_getMap();
    for (const s32 quiet : kQuietMaps) {
        if (map == quiet) {
            return;
        }
    }
    D_8037DE04 += time_getDelta();
    if (gcdialog_hasCurrentTextId() && D_80367680 - D_8037DE04 < 30.0f) {
        D_8037DE04 = D_80367680 - 45.0f;
    }
    if (sTaunt == 0) {
        sTaunt = randi2(1, kTauntCount + 1);
        D_80367680 = kTauntPeriod;
    }
    if (D_8037DE04 <= D_80367680 || volatileFlag_get(VOLATILE_FLAG_16)) {
        return;
    }
    if (level_get() == LEVEL_6_LAIR && volatileFlag_get(VOLATILE_FLAG_22)) {
        if (CorruptedJiggies_ShowDialog(kEscapeText, 4)) {
            fileProgressFlag_set(FILEPROG_C1_BADDIES_ESCAPE_TEXT, true);
            volatileFlag_set(VOLATILE_FLAG_22, false);
        }
    } else {
        const Taunt& taunt = kTaunts[sTaunt - 1];
        if (CorruptedJiggies_ShowDialog(taunt.textId, 0)) {
            if (taunt.laugh && !sLaughing) {
                sLaughing = true;
                Dialogs_Laugh();
            }
            sTaunt = (sTaunt < kTauntCount) ? sTaunt + 1 : 1;
        }
    }
    D_8037DE04 = 0.0f;
    D_80367680 = kTauntPeriod;
}

s32 sCoverFrame = -1;
bool sCovered = false;

// The note counter's corner, top left, under a dialog box this frame
void Dialogs_CheckCover(GcZoombox* zoombox) {
    const s32 frame = globalTimer_getTime();
    if (frame != sCoverFrame) {
        sCoverFrame = frame;
        sCovered = false;
    }
    if (zoombox != NULL && zoombox->unk172 < 80 && zoombox->unk170 < 288) {
        sCovered = true;
    }
    CorruptedJiggies_SetNoteCounterCovered(sCovered);
}

} // namespace

void CorruptedJiggies_EnableDialogs() {
    HackShared_EnableDialogSuppression(kSuppressedDialogs);
    CluckerCutscene_ForceSkip();

    REGISTER_LISTENER(OnDialogLoaded, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnDialogLoaded*)event;
        if (const char* fixed = Dialogs_Fix(ev->textId, ev->text)) {
            ev->result = (char*)fixed;
            event->Cancelled = true;
        }
    });

    // NPC and story texts keep the player still and skip by A
    REGISTER_LISTENER(OnShowDialogFlags, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnShowDialogFlags*)event;
        switch (ev->textId) {
            case 0xB45:
            case 0xF57:
            case 0xF58:
            case 0xF59:
                *ev->flags |= 0x82;
                break;
            case 0xD91:
            case 0xD92:
            case 0xD93:
            case 0xD94:
            case 0xDAD:
            case 0xDB3:
            case 0xDB4:
            case 0xDB5:
                *ev->flags |= 0x8A;
                break;
            default:
                break;
        }
    });

    REGISTER_LISTENER(OnDialogBoxCreated, EVENT_PRIORITY_NORMAL, [](IEvent* event) {
        auto* ev = (OnDialogBoxCreated*)event;
        auto* zoombox = (GcZoombox*)ev->zoombox;
        if (zoombox != NULL) {
            const enum asset_e frame = Dialogs_IsTaunt(ev->textId) ? CorruptedJiggies_Asset(kTauntFrame) : kDialogFrame;
            zoombox->model = (BKModelBin*)assetcache_get(frame);
        }
    });

    // In place of vanilla's lair taunts
    REGISTER_VB_SHOULD(VB_LAIR_GRUNTY_TAUNTS, EVENT_PRIORITY_NORMAL, {
        Dialogs_TauntTick();
        *should = false;
    });

    REGISTER_LISTENER(OnDialogBoxDraw, EVENT_PRIORITY_NORMAL,
                      [](IEvent* event) { Dialogs_CheckCover((GcZoombox*)((OnDialogBoxDraw*)event)->zoombox); });

    REGISTER_VB_SHOULD(VB_PRINT_FONT_WHITE, EVENT_PRIORITY_NORMAL, { *should = false; });
}
