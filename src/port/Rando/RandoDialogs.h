#ifndef RANDO_DIALOGS_H
#define RANDO_DIALOGS_H

#include <string>

#include "port/Rando/Types.h"

namespace Rando {
namespace Dialogs {
std::string GetSharedLine(const char* key, RandoItemId randoItemId);
} // namespace Dialogs
} // namespace Rando

#endif // RANDO_DIALOGS_H
