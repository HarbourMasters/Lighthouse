#ifndef RANDO_DIALOGS_H
#define RANDO_DIALOGS_H

#include <string>
#include <utility>
#include <vector>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Types.h"

namespace Rando {
namespace Dialogs {
constexpr char kBottlesSpeaks = (char)0x83;
constexpr char kCheatoSpeaks = (char)0xCF;
constexpr char kMumboSpeaks = (char)0x84;

using LineParts = std::vector<std::pair<const char*, std::string>>;

void UseDialog(OnDialogLoaded* event, const std::string& dialog);
std::string ReplaceLines(const char* dialog, int32_t asset, RandoCheckId randoCheckId);
std::string GetSharedLine(const char* key, RandoItemId randoItemId, const LineParts& parts = {});
std::string GetSharedLineForCheck(const char* key, RandoCheckId randoCheckId);
std::string GetWorldName(level_e levelId);
std::string MakeSpokenDialog(char speaker, const std::string& line);
} // namespace Dialogs
} // namespace Rando

#endif // RANDO_DIALOGS_H
