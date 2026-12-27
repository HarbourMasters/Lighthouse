#ifndef RANDO_DIALOG_TEXT_H
#define RANDO_DIALOG_TEXT_H

#include <string>

#include "port/Enhancements/Events/Hooks/Events.h"

namespace Rando {
constexpr char kBottlesSpeaks = (char)0x83;
constexpr char kMumboSpeaks = (char)0x84;
std::string MakeSpokenDialog(char speaker, const std::string& line);
void UseDialog(OnDialogLoaded* event, const std::string& dialog);
} // namespace Rando

#endif // RANDO_DIALOG_TEXT_H
