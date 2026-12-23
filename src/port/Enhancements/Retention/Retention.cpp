// Helpers shared by the note, jinjo and consumable retention systems.
//
// libultraship must precede the decomp headers: core2/timedfunc.h (via functions.h) defines a
// C-compat `reinterpret_cast` macro that breaks the MSVC C++ standard library.
#include <libultraship/libultraship.h>
#include "port/Enhancements/Retention/Retention.h"
#include "port/Rando/Rando.h" // gameFile_saveData, FILE_TYPE_SAVE_RANDO
#include "port/Save/SaveManager.h"

#include "functions.h"
extern "C" {
#include "enums.h"
}

namespace retention {

bool systemActive() {
    int32_t slot = SaveManager_GetActiveSlot();
    if (slot < 0 || gameFile_saveData[slot].shipSaveData.fileType == FILE_TYPE_SAVE_RANDO) {
        return false;
    }
    return !func_802E4A08();
}

} // namespace retention
