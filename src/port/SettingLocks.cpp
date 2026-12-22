/*
 * Lets a mode force settings to a value while it runs, and give them back after.
 *
 * A lock changes what the setting reads as and leaves the player's saved value alone. Each lock has an owner, so one
 * mode ending doesn't release another's. A setting has one lock at a time: the latest owner takes it over.
 *
 * Locking and unlocking reload the setting's hooks on the game thread between frames. ReloadNow does it at once.
 */

#include "SettingLocks.h"

#include <map>
#include <mutex>
#include <string>
#include <vector>

#include <libultraship/libultraship.h>

#include "port/FrameHost.h"
#include "port/ShipInit.hpp"

namespace SettingLocks {

namespace {

std::mutex sMutex;
std::map<std::string, std::string> sOwners;
std::vector<std::string> sReloads;

void Reload(const char* cvar) {
    bool first;
    {
        std::lock_guard lock(sMutex);
        first = sReloads.empty();
        sReloads.push_back(cvar);
    }
    if (first) {
        Lighthouse::RunOnGameThread(ReloadNow);
    }
}

void Hold(const char* owner, const char* cvar) {
    {
        std::lock_guard lock(sMutex);
        sOwners[cvar] = owner;
    }
    Reload(cvar);
}

} // namespace

void LockInt(const char* owner, const char* cvar, int32_t value) {
    Ship::Context::GetRawInstance()->GetConsoleVariables()->SetOverrideInteger(cvar, value);
    Hold(owner, cvar);
}

void LockFloat(const char* owner, const char* cvar, float value) {
    Ship::Context::GetRawInstance()->GetConsoleVariables()->SetOverrideFloat(cvar, value);
    Hold(owner, cvar);
}

size_t Unlock(const char* owner) {
    std::vector<std::string> cvars;
    {
        std::lock_guard lock(sMutex);
        std::erase_if(sOwners, [&](const auto& held) {
            if (held.second != owner) {
                return false;
            }
            cvars.push_back(held.first);
            return true;
        });
    }
    auto variables = Ship::Context::GetRawInstance()->GetConsoleVariables();
    for (const std::string& cvar : cvars) {
        variables->ClearOverride(cvar.c_str());
        Reload(cvar.c_str());
    }
    return cvars.size();
}

void ReloadNow() {
    std::vector<std::string> reloads;
    {
        std::lock_guard lock(sMutex);
        reloads.swap(sReloads);
    }
    for (const std::string& cvar : reloads) {
        ShipInit::Init(cvar);
    }
}

} // namespace SettingLocks
