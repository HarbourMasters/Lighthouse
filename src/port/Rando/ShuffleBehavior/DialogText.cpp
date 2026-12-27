#include "DialogText.h"

#include <algorithm>
#include <unordered_set>

namespace Rando {
constexpr char kCloseBox = 0x04;
constexpr size_t kLongestLine = 254;

DialogLines ParseDialog(const char* dialog) {
    DialogLines lines;
    const uint8_t* at = (const uint8_t*)dialog;
    for (std::vector<DialogLine>& box : lines) {
        for (int32_t left = *at++; left > 0; left--) {
            const uint8_t length = at[1];
            box.push_back({ (char)at[0], std::string((const char*)at + 2, length > 0 ? length - 1 : 0) });
            at += 2 + length;
        }
    }
    return lines;
}

std::string MakeDialog(const DialogLines& lines) {
    std::string dialog;
    for (const std::vector<DialogLine>& box : lines) {
        dialog += (char)box.size();
        for (const DialogLine& line : box) {
            const size_t length = std::min(line.text.size(), kLongestLine);
            dialog += { line.command, (char)(length + 1) };
            dialog.append(line.text, 0, length);
            dialog += '\0';
        }
    }
    return dialog;
}

std::string MakeSpokenDialog(char speaker, const std::string& line) {
    return MakeDialog(DialogLines{ { { { speaker, line }, { kCloseBox, "" } }, { { kCloseBox, "" } } } });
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
