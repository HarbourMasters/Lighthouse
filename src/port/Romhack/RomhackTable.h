#pragma once

#include <cstring>

namespace Lighthouse {

struct RomhackTableEntry {
    const char* sha1;
    const char* identifier;
    bool isPorted;
};

/*
    This romhack table contains the sha1 hashes for detected code changes
    injected into romhacks. Torch inserts these hashes into aGameConfig
    per romhack generated into an o2r. Having a table of such hashes allows
    Lighthouse to eventually port the code modifications that allow these
    romhacks to function properly, and gate such changes behind matching
    hashes per o2r.

    Known romhacks hashed against the latest at patch.wedarobi.com
    as of July 2026.
*/
static constexpr RomhackTableEntry kRomhackTable[] = {
    // These hacks ship a separate code blob; the hash covers its decompressed
    // payload.

    // Cut-Throat Coast
    { "13f4fa8a180fe5775a606486effbafeb58862d26", "CutThroatCoast", true },

    // The Gruntch, Santa's Village
    { "bed22dd8ef931228fbc94f006dfc718a4d4f6f8c", "Gruntch", true },

    // Snow Glow Village
    { "23596c2858283b847e9e0ff44785e35110002fc7", "SnowGlowVillage", true },

    // The Corrupted Jiggies
    { "9e20be78496d66f2e5f7930022a0fee769753488", "CorruptedJiggies", false },

    // Bubbling Bog Brewery Redone
    { "af7c71b034b2d7af867cd0aec8751c49aca1f0bc", "BubblingBog", true },

    // Cheatos Challenges
    { "017bf33d80b22d7926a9839f09fd1c52f83d3b97", "CheatosChallenges", true },

    // These hacks ship no blob of their own; they edit the globalized overlay
    // in place, which aGameConfig has no schema for. Mostly actor table
    // rebinds, though Nostalgia 64 also fills spare overlay space with its own
    // functions and repoints update funcs at them.

    // Banjo-Dreamie
    { "3972b2a3aca230dde1cbf66ffa6f052327b7d3fa", "Dreamie", true },

    // Jiggies of Time
    { "ad7ef5ba9051c6a360c1d60546d5ca8cf61f0d92", "JiggiesOfTime", true },

    // New Horizons
    { "663dd77a9e3a1ed1f25399380665511a04b91a54", "NewHorizons", true },

    // Nostalgia 64
    { "7a7a07c26d77530dc45caf8ab96e9056ea2877e1", "Nostalgia64", true },

    // Legend of the Crystal Jiggy
    { "d39888448ada3331c580ed0c077285790cf941f1", "LegendOfTheCrystalJiggy", true },

    // Fort Fun
    { "bd37a03ed8b1a4cc5a5b4edd9e432376ad7e8c3d", "FortFun", false },

    // Blue Moon Forest
    { "e336da538de17ee3e5882460872792cb650f8e20", "BlueMoonForest", true },

    { nullptr, nullptr, false }, // terminator
};

inline const RomhackTableEntry* LookupRomhackEntry(const char* sha1Hex) {
    if (sha1Hex == nullptr || sha1Hex[0] == '\0') {
        return nullptr;
    }
    for (const auto* entry = kRomhackTable; entry->sha1 != nullptr; entry++) {
        if (std::strcmp(entry->sha1, sha1Hex) == 0) {
            return entry;
        }
    }
    return nullptr;
}

inline const char* LookupRomhackIdentifier(const char* sha1Hex) {
    const RomhackTableEntry* entry = LookupRomhackEntry(sha1Hex);
    return entry ? entry->identifier : nullptr;
}

// The RetroAchievements hash of each romhack version a set links, for the set browser. To add one, patch US 1.0 and
// find the patched ROM's MD5 in RetroAchievements' hash library.
inline constexpr const char* kRomhackSetHashes[] = {
    // Banjo-Dreamie v1.0
    "7694a5de6abb4604c28c22f20a07184d",
    // Banjo-Threeie v1.2
    "8d44b0f10378678665d184e1b1debb61",
    // The Bear Waker Deluxe v1.1
    "139323805da1aab77537adcaa985f62a",
    // Blue Moon Forest
    "9b6cf80980ae3a0e29edbfa5b4c2059a",
    // Bubbling Bog Brewery Redone v1.2
    "7097af235680f8558b3491f0fbcecfe1",
    // The Cave of Dreams v1.2
    "df570d85f649f05afc41ecbd01820d38",
    // Cheato's Challenges v1.0
    "42f8e2099041ce38942b887ce39b7478",
    // The Corrupted Jiggies v2.0
    "5c8d245bcce0ad7afca94dd1c828d2a8",
    // Cut-Throat Coast v1.4
    "da4658583ad0e27b6f4c55665883a087",
    // Fort Fun v5.0
    "5cec2ea484464baf61aed4db439557a9",
    // Ft. Minecraft v1.0
    "78f04cc7d040f1d256d5072da63faa9a",
    // How the Gruntch Stole Christmas v1.2
    "7a688e9898b6ee98dcf3904cf1094d04",
    // Gruntilda's Mask v1.2
    "ab0ac7b192c12e9e56876dd362088fe9",
    // Grunty's Mansion v2.0
    "a7b16d92339115f4cc1399c4f4708cc1",
    // Gruntylvania v0.4
    "b5c48dfa34ddf8323a3f9a3219fea41c",
    // The Hidden Lair, demo 1
    "d57485da1d410834005ffefee5bfd014",
    // The Jiggies of Time v1.2
    "a748177d26841d450469cf9a27b01532",
    // The Jiggies of Time v1.3
    "df983e90c7ee479d7f341500ac2b9d2b",
    // Jungle Hijinx
    "69fad6a6dcc5cad8f51a68fb22e99ce7",
    // The Lair Witch Project v2.1
    "4f1698ced7ad211a7a848bfbbe3b0e16",
    // Legend of the Crystal Jiggy v0.1.0
    "49d7e05b4b35d19616659945a76346f8",
    // New Horizons v1.0
    "d6bfe8baf97dc7663158e4c2daec78ed",
    // New Snow Glow Village v1.2.2
    "b79594de34304e41ad53968c078fc7b5",
    // NightBear Before Christmas
    "a49ecbe187d499b5788f5116628db02b",
    // Nostalgia 64 v1.1
    "08b9e2157f23375e4263df6eeda25b13",
    // Rare Relay: Riverside Ruins
    "3ffb2901e2d69f93d35d18465f7072db",
    // Santa's Village v1.1
    "57a0fc74c9a052415d9e44740b3923dc",
    // Smash Bros Temple
    "d8e6809c841cc4b6e0ff8beebc122a14",
    // Snacker's Coral Bay (Kurkoin Quest v0.1)
    "ca02ddc8c6ec656b70e1d3cbb50fcb22",
    // Worlds Collide v2.0
    "9fe12665e596d76e1694d49353ea7ea5",
};

} // namespace Lighthouse
