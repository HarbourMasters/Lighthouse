#ifndef RANDO_H
#define RANDO_H

#include <libultraship/libultra/gbi.h>
#include "port/Romhack/RomhackConfig.h"
#include "port/Save/SaveManager.h"
#include "save.h"

extern "C" {
extern SaveData gameFile_saveData[4];
}

#define IS_RANDO                          \
    (!RomhackConfig_IsActive() &&         \
     (selectedFileNum == DEFAULT_FILE_NUM \
          ? false                         \
          : gameFile_saveData[selectedFileNum].shipSaveData.fileType == FILE_TYPE_SAVE_RANDO))

// Loaded rando file's seed id, or 0 if none.
#define RANDO_SEED \
    (selectedFileNum == DEFAULT_FILE_NUM ? 0 : gameFile_saveData[selectedFileNum].shipSaveData.randoSaveData.seedId)

namespace Rando {

void Init();

} // namespace Rando

#endif // RANDO_H
