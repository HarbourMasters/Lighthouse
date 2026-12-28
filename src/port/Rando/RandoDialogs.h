#ifndef RANDO_DIALOGS_H
#define RANDO_DIALOGS_H

#include <string>

#include "port/Enhancements/Events/Hooks/Events.h"
#include "port/Rando/Types.h"

namespace Rando {
namespace Dialogs {
constexpr char kBottlesSpeaks = (char)0x83;
constexpr char kCheatoSpeaks = (char)0xCF;
constexpr char kMumboSpeaks = (char)0x84;

void UseDialog(OnDialogLoaded* event, const std::string& dialog);
std::string ReplaceLines(const char* dialog, int32_t asset, RandoCheckId randoCheckId);
std::string GetSharedLine(const char* key, RandoItemId randoItemId);
std::string GetSharedLineForCheck(const char* key, RandoCheckId randoCheckId);
std::string MakeSpokenDialog(char speaker, const std::string& line);
} // namespace Dialogs
} // namespace Rando

#endif // RANDO_DIALOGS_H
