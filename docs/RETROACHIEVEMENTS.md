# RetroAchievements

Lighthouse plays RetroAchievements sets in casual mode: the Banjo-Kazooie set, and the sets for the romhacks it runs. This page explains how it works, for RetroAchievements staff reviewing the code and for developers bringing it to another HarbourMasters port. The code is in [`src/port/RetroAchievements/`](../src/port/RetroAchievements/).

---

## RetroAchievements' rules

- **Casual only.** Hardcore is switched off when the client starts (`rc_client_set_hardcore_enabled(client, 0)`), and nothing switches it back on.
- **Sets are used as-is.** Lighthouse loads each set through rcheevos' `rc_client` and never changes its logic. It names the game by a ROM hash RetroAchievements already links, and leaves set IDs to RetroAchievements' hash library. The base game always counts as the US 1.0 ROM (see [How the memory works](#how-the-memory-works)). A romhack's archive carries its patched ROM's hash, which the extractor computes with rcheevos (`rc_hash_generate_from_buffer`) and writes as `raHash`.
- **A unique User-Agent.** Requests send `HarbourMasters-Lighthouse/<version>-g<commit> (<OS>) rcheevos/<version>`. The client name is the repository's owner and name joined by a hyphen, since RetroAchievements reads the name up to the first slash. A fork's builds go by the fork's name. The version comes from CMake's `project()`, and the commit and repository from git on every build. The commit tells builds of the same version apart, and gains `-dirty` when the build has uncommitted changes.
- **Reports come to Lighthouse.** Each set's page links [Lighthouse's issue tracker](https://github.com/HarbourMasters/Lighthouse/issues). RetroAchievements' tickets go to the set's authors, who test on the original game.
- **No stored password.** The password goes to RetroAchievements once, to log in. Lighthouse keeps the username and the token it gets back in `retroachievements/login.bin`, outside the settings file players share. Log Out deletes them.
- **No achievement data in the repo.** It holds no trigger logic and no code notes, only the addresses Lighthouse fills (see [How the memory works](#how-the-memory-works)).

Until RetroAchievements recognizes Lighthouse as a client, its server sends a warning pseudo-achievement. Lighthouse leaves it out of the list and the toasts, and says so on the Achievements page.

## What counts

RetroAchievements Mode, under **RetroAchievements > Config**, decides which files play for achievements.

- New files made while the mode is on become RetroAchievements files, and only those files work with RetroAchievements. They keep working with the mode off. Starting one needs a logged-in account.
- While the mode is on or one of those files is loaded, every setting that could affect an achievement is held at its vanilla value and locked: cheats, developer tools, the randomizer and most gameplay enhancements. The player's values stay saved, and come back once the mode is off and no such file is loaded. Graphics, audio, camera and control settings stay usable. Anchor has to be disconnected before the mode can start.
- About once a second, Lighthouse checks the locked settings again. If one changed while a RetroAchievements file was in play, that file stops counting for good.
- Each file records the account that started it, and only that account plays it for achievements. Saved profiles let several accounts share one machine.
- The save carries a SHA1 of its contents, owner included. A file edited outside the game stops counting.
- Mods and romhacks stay allowed. A romhack plays the set RetroAchievements has for it.
- Lighthouse has no save states, rewind or slow motion.

These checks stop ordinary tampering. Lighthouse is open source, so a modified build can remove them.

## How the memory works

RetroAchievements sets read the N64's memory (RDRAM) at fixed addresses. Lighthouse runs the decompiled game natively, so it has no RDRAM: its variables sit wherever the PC compiler put them.

Lighthouse keeps a stand-in instead, the shadow RDRAM ([`ShadowRdram.cpp`](../src/port/RetroAchievements/ShadowRdram.cpp)). It's an 8 MiB image, and every byte starts out unreadable. Each game tick, before `rc_client` checks the set, Lighthouse copies each value the set reads into the image, at the address the N64 game keeps it ([`Lighthouse/Memory.cpp`](../src/port/RetroAchievements/Lighthouse/Memory.cpp)). `rc_client` reads the image in place of emulated memory.

- **Only what the set reads is filled.** If an achievement needs an address Lighthouse doesn't fill, `rc_client` marks it Unsupported instead of running it on zeros. The Achievements page shows how many are unsupported.
- **The same value, in the N64's form.** Each value goes in the N64's byte order. Where Lighthouse stores something differently, the copy rebuilds the N64's form: the Stop 'n' Swop flags, for example, are repacked in the N64's bit order.
- **Pointers.** One Banjo-Kazooie achievement, Steel Lungs, follows a pointer into the actor array. Lighthouse points it at a small stand-in array holding only the actor it looks for.
- **Timing.** The copy is taken once per game tick. `rc_client` then runs once for each N64 video frame in that tick, so frame counts in the set match the N64's.

The addresses are US 1.0's. Lighthouse runs US 1.0 game logic whatever ROM or language pack its assets came from, so the set works with every region. Romhacks are built on US 1.0 too.

The addresses were found by matching RetroAchievements' code notes for the set to the symbols of a US 1.0 build of the decomp. Nothing reads a symbol file at build or run time.

## Checking it

- **Test mode**, under **RetroAchievements > Config**, replays the achievements you've unlocked without sending anything to RetroAchievements. It turns off when Lighthouse closes. Play through an achievement with it on to see that it triggers at the right moment.
- **The log** is for support. It says who logged in, which set loaded and which of its achievements are unsupported, each unlock, whether each RetroAchievements file plays for achievements when it loads and why not, and every revocation and its cause. `rc_client` adds only its errors.
- **Test Unlock** and **Test Mastery** show the toasts and play the unlock sound.

## Bringing it to another port

Everything in `src/port/RetroAchievements/` except `Lighthouse/` is game-agnostic: it includes nothing else from Lighthouse. `Lighthouse/` is Lighthouse's side, and the example to follow.

1. **Build rcheevos.** Copy the RetroAchievements block from Lighthouse's `CMakeLists.txt`. It fetches rcheevos, builds it as a static library, and links WinHTTP on Windows or libcurl elsewhere. Unlock sounds also need dr_libs for WAV and libvorbis for OGG. The lock needs libultraship's CVar overrides (`ConsoleVariable::SetOverrideInteger`, `SetOverrideFloat` and `ClearOverride`), and `CVAR_RA` builds on the port's `CVAR_PREFIX_REMOTE`.
2. **Call the core.** Call `RetroAchievements::Init()` once at startup, `OnGameFrame()` on the game thread every tick, and `OnFileLoaded()` when a save loads. Call `Badges::AddUploadWindow()` once the GUI exists. Call `Sounds::Mix()` on the audio output before the master volume.
3. **Implement `Port`**, declared in `RetroAchievements.h`:

| Function | What it gives the core |
|---|---|
| `Product()` | The client name and version in the User-Agent, with no slash in the name |
| `GameHash()` | The ROM hash RetroAchievements links the set to, or why there's none |
| `ConsoleId()` | The `rc_consoles.h` console the sets are filed under |
| `LibraryGames()` | The hash of every ROM the port supports, and whether each is installed. `Library` finds their sets in the hash library. Called off the main thread |
| `UpdateMemory()` | Fills the shadow RDRAM. Game thread, every tick |
| `FramesPerTick()` | N64 video frames in one game tick |
| `SampleRate()` | The audio output rate |
| `ModeBlocker()` | Why the mode can't start right now, or nothing |
| `LockSettings()` | Holds every setting that could affect an achievement at its vanilla value through `LockInt()` and `LockFloat()`, and names the ones it changed |
| `ReloadSetting()` | Re-runs whatever reads a setting once, after its value changed |
| `IsFileRevoked()`, `RevokeFile()`, `FileOwner()` | A save's revoked flag and owner |
| `Notify()`, `Toast()` | A status message, and an achievement toast with a badge. Lighthouse draws the toast with `Notification::Options::stacked` |

4. **Map the memory.** Fill the shadow RDRAM in `UpdateMemory()`. [Mapping the memory](#mapping-the-memory) walks through it.
5. **Lock the menu.** Lighthouse tags the menu widgets that can't affect an achievement with `.RASafe()`. RetroAchievements Mode disables every other widget, and `LockSettings()` resets them.
6. **Mark the saves.** A RetroAchievements file is a vanilla file that carries its owner, a revoked flag, and a digest of the rest of the save. The owner marks it.
7. **Add the menu.** [`Lighthouse/Menu.cpp`](../src/port/RetroAchievements/Lighthouse/Menu.cpp) has three pages: Account (login and saved profiles), Config (the mode, progress notifications, unlock sound, badges and test mode) and Achievements, which lists `Library::GetGames()` and opens any set without loading it through `Library::GetSet()`. Config's Download All Badges button calls `Library::PreloadBadges()`. `Menu.cpp` also draws `GetChallengeBadges()`, `GetProgressIndicator()` and `Badges::Downloads()` over the game.

Unlock sounds come from `sounds/retroachievements/` in the port's archives, RetroArch's unlock sound when RetroArch is installed, and a folder the player picks. Badges are cached on disk, and a player can point Lighthouse at RetroArch's badge folder to share it.

## Mapping the memory

This is how [`Lighthouse/Memory.cpp`](../src/port/RetroAchievements/Lighthouse/Memory.cpp) was built. Work from the ROM version the set links, and build your decomp for that version.

### 1. List what the set reads

- **Code notes** are public. RetroAchievements' Connect API returns them without a login: `r=codenotes2&g=<game id>` posted to `https://retroachievements.org/dorequest.php`. Each note gives an address, its size, and what the set's authors found there.
- **The set's logic** needs your login. It's the response to `rc_api_init_fetch_game_sets_request`, the same request `rc_client` makes when a game loads. It belongs to RetroAchievements, so keep it on your machine and out of the repo.
- Go through every condition in the achievements, leaderboards and rich presence, and list each address it reads. Mark the ones under an `AddAddress` (`I:`) condition. Those follow a pointer (see [step 4](#4-follow-the-pointers)).

### 2. Find each address in the decomp

RetroAchievements numbers N64 memory as offsets into RDRAM, with the bytes of each 32-bit word reversed. For an address `A` in the set:

| Size | N64 address |
|---|---|
| 8-bit, bit, nibble | `0x80000000 \| (A ^ 3)` |
| 16-bit | `0x80000000 \| (A ^ 2)` |
| 32-bit, float | `0x80000000 \| A` |

Look the N64 address up in your decomp build's symbol map. A hit inside a struct or array gives the symbol and an offset, and the decomp's headers give the field. An address with no symbol is on the heap.

### 3. Copy each value in

Write each value in `Port::UpdateMemory()` with `ShadowRdram::PutByte`, `PutHalf`, `PutWord`, `PutFloat` or `PutBytes`. They take the N64 address and store big-endian.

- **Only byte arrays copy straight.** Anything wider goes in a field at a time, since the PC is little-endian.
- **Structs change layout on PC.** Pointers are 8 bytes, padding moves, and ports add fields. Put each field the set reads at its N64 offset.
- **Bitfields flip.** IDO fills a bitfield from the top bit and PC compilers from the bottom.
- **Anonymous structs** can't be named from C++. Declare a struct with the same fields and `extern` the symbol as that type. `Memory.cpp` does this for `sGameState` and a few others.
- **A value the port doesn't keep** gets rebuilt from a hook. The file select's text digit comes from `OnLoadFileSelect`.
- **Fill every address a condition names**, including padding a read spans and an operand rcheevos ignores. `rc_client` checks them all when the set loads.

Romhacks built on the same ROM share its addresses. An address only one hack uses goes behind a check for that hack. `Memory.cpp` puts Snow Glow Village's only when `RomhackConfig_GetIdentifier()` names it.

### 4. Follow the pointers

A set that follows a pointer reads the pointer, then fields at offsets from where it points. Write the pointer at its N64 address, aimed at addresses the set never reads, and put only the fields it reads there. Anything left unfilled there reads as 0. Steel Lungs points `suBaddieActorArray` at `0x80700000`, an array holding only the Clanker key.

Heap values have no symbol, and a set can compare the heap address itself. Run the ROM in an emulator with a memory viewer, such as RetroArch with the `mupen64plus-next` core, and see where the game keeps the value and when it moves. Lighthouse's `comusicTracks` stand-in sits at `0x800AD440` from boot and `0x800AD410` once a file starts. Those are the addresses it has on hardware in the romhacks whose sets read it.

### 5. Check it

- **Unsupported achievements.** The log names them and the Achievements page counts them. Get it to zero.
- **Test mode.** See [Checking it](#checking-it).
- **Side by side.** When a value looks wrong, watch the same address in the emulator and in the port at the same point in the game.
