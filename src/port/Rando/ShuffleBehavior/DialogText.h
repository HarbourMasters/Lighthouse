#ifndef RANDO_DIALOG_TEXT_H
#define RANDO_DIALOG_TEXT_H

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "port/Enhancements/Events/Hooks/Events.h"

namespace Rando {
constexpr char kBottlesSpeaks = (char)0x83;
constexpr char kCheatoSpeaks = (char)0xCF;
constexpr char kMumboSpeaks = (char)0x84;
constexpr char kCodeWord = 0x08;

struct DialogLine {
    char command;
    std::string text;
};

inline bool IsSpoken(const DialogLine& line) {
    return (uint8_t)line.command >= 0x20;
}

using DialogLines = std::array<std::vector<DialogLine>, 2>;
DialogLines ParseDialog(const char* dialog);
std::string MakeDialog(const DialogLines& lines);
std::string MakeSpokenDialog(char speaker, const std::string& line);
void UseDialog(OnDialogLoaded* event, const std::string& dialog);
} // namespace Rando

#endif // RANDO_DIALOG_TEXT_H
