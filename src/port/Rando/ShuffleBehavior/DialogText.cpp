#include "DialogText.h"

#include <unordered_set>

namespace Rando {
constexpr char kCloseBox = 0x04;

std::string MakeSpokenDialog(char speaker, const std::string& line) {
    std::string dialog;
    dialog += { 2, speaker, (char)(line.size() + 1) };
    dialog += line;
    dialog += { '\0', kCloseBox, 1, '\0' };
    dialog += { 1, kCloseBox, 1, '\0' };
    return dialog;
}

static std::unordered_set<std::string> sDialogs;

void UseDialog(OnDialogLoaded* event, const std::string& dialog) {
    if (dialog.empty()) {
        return;
    }
    event->result = (char*)sDialogs.insert(dialog).first->data();
    event->Event.Cancelled = true;
}

} // namespace Rando
