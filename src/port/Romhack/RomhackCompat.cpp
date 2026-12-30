#include "RomhackCompat.h"

#include "port/Romhack/RomhackConfig.h"
#include "port/Romhack/RomhackTable.h"

namespace Lighthouse {

static constexpr const char* kVanillaLabel = "Vanilla";

std::string CurrentRomhackLabel() {
    if (!RomhackConfig_IsActive()) {
        return kVanillaLabel;
    }
    if (const char* id = RomhackConfig_GetIdentifier()) {
        return id;
    }
    return RomhackConfig_GetName();
}

std::string CurrentRomhackName() {
    if (const RomhackTableEntry* entry = LookupRomhackEntryBySetHash(RomhackConfig_GetRaHash())) {
        return entry->name;
    }
    const char* id = RomhackConfig_GetIdentifier();
    if (id == nullptr) {
        return "";
    }
    for (const RomhackTableEntry& entry : kRomhackTable) {
        if (entry.identifier != nullptr && std::strcmp(entry.identifier, id) == 0) {
            return entry.name;
        }
    }
    return "";
}

std::string DescribeRomhackMismatch(bool localIsRomhack, const std::string& localLabel, bool remoteIsRomhack,
                                    const std::string& remoteLabel) {
    if (localLabel == remoteLabel) {
        return "";
    }
    if (localIsRomhack && !remoteIsRomhack) {
        return " - You have a romhack enabled, but the server is vanilla.";
    }
    if (!localIsRomhack && remoteIsRomhack) {
        return " - The server has a romhack enabled, but your game is vanilla.";
    }
    return " - You have the \"" + localLabel + "\" hack enabled,\n    but the server is using \"" + remoteLabel + "\"";
}

} // namespace Lighthouse
