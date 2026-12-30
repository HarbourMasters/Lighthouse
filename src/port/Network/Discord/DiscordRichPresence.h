#pragma once

#include "port/UI/cvar_prefixes.h"

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#define CVAR_DISCORD_PRESENCE CVAR_REMOTE_DISCORD("Enabled")
#define CVAR_DISCORD_SHOW_LOCATION CVAR_REMOTE_DISCORD("ShowLocation")
#define CVAR_DISCORD_SHOW_AREA CVAR_REMOTE_DISCORD("ShowArea")
#define CVAR_DISCORD_SHOW_COLLECTIBLES CVAR_REMOTE_DISCORD("ShowCollectibles")
#define CVAR_DISCORD_SHOW_ANCHOR_PLAYERS CVAR_REMOTE_DISCORD("ShowAnchorPlayers")
#define CVAR_DISCORD_SHOW_ELAPSED_TIME CVAR_REMOTE_DISCORD("ShowElapsedTime")

#if defined(USE_DISCORD_RPC) && \
    (defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX))
#define DISCORD_PRESENCE_SUPPORTED
#endif

namespace DiscordRichPresence {
void Update();
} // namespace DiscordRichPresence
