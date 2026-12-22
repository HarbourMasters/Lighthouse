#pragma once

#include <cstring>

namespace Lighthouse {

struct RomhackTableEntry {
    const char* sha1;
    const char* identifier;
    bool isPorted;
    const char* setHashes[2];
};

/*
    One row per romhack: { sha1, identifier, isPorted, { setHashes } }

    sha1        SHA-1 of the hack's code changes. Torch writes it into aGameConfig when it generates the hack's o2r.
                nullptr for a hack that is only here for its set.
    identifier  Lighthouse's name for the hack. Its ported code is gated on this.
    isPorted    Whether that code is ported. When it isn't, the extractor and the log warn that the hack's scripted
                behavior will be missing.
    setHashes   Up to two RetroAchievements hashes, one per version a set links, for the set browser. To add one,
                patch US 1.0 and find the patched ROM's MD5 in RetroAchievements' hash library.

    Known romhacks hashed against the latest at patch.wedarobi.com as of July 2026.
*/
static constexpr RomhackTableEntry kRomhackTable[] = {
    // These hacks ship a separate code blob; the hash covers its decompressed
    // payload.

    // Cut-Throat Coast. Set: v1.4
    { "13f4fa8a180fe5775a606486effbafeb58862d26", "CutThroatCoast", true, { "da4658583ad0e27b6f4c55665883a087" } },

    // The Gruntch, Santa's Village. Sets: How the Gruntch Stole Christmas v1.2, Santa's Village v1.1
    { "bed22dd8ef931228fbc94f006dfc718a4d4f6f8c",
      "Gruntch",
      true,
      { "7a688e9898b6ee98dcf3904cf1094d04", "57a0fc74c9a052415d9e44740b3923dc" } },

    // Snow Glow Village. Set: New Snow Glow Village v1.2.2
    { "23596c2858283b847e9e0ff44785e35110002fc7", "SnowGlowVillage", true, { "b79594de34304e41ad53968c078fc7b5" } },

    // The Corrupted Jiggies. Set: v2.0
    { "1dd52c18d7e482e95e803d1aa2a9be9cd7fd8a9f", "CorruptedJiggies", true, { "5c8d245bcce0ad7afca94dd1c828d2a8" } },

    // Bubbling Bog Brewery Redone. Set: v1.2
    { "af7c71b034b2d7af867cd0aec8751c49aca1f0bc", "BubblingBog", true, { "7097af235680f8558b3491f0fbcecfe1" } },

    // Cheatos Challenges. Set: v1.0
    { "017bf33d80b22d7926a9839f09fd1c52f83d3b97", "CheatosChallenges", true, { "42f8e2099041ce38942b887ce39b7478" } },

    // Gruntylvania. Set: v0.4
    { "35efc05db059d5a9a1962afcc0ccbca58157816d", "Gruntylvania", true, { "b5c48dfa34ddf8323a3f9a3219fea41c" } },

    // Snacker's Coral Bay. Set: Kurkoin Quest v0.1
    { "b38d2dbfd483e2e6c4ec0bd2bf0604a84ee9291c", "SnackersCoralBay", true, { "ca02ddc8c6ec656b70e1d3cbb50fcb22" } },

    // Tooty's Adventure
    { "fc057a75d4814595b8cf23d787f2447cc080e0d9", "TootysAdventure", true, {} },

    // These hacks ship no blob of their own; they edit the globalized overlay
    // in place, which aGameConfig has no schema for. Mostly actor table
    // rebinds, though Nostalgia 64 also fills spare overlay space with its own
    // functions and repoints update funcs at them.

    // Banjo-Dreamie. Set: v1.0
    { "3972b2a3aca230dde1cbf66ffa6f052327b7d3fa", "Dreamie", true, { "7694a5de6abb4604c28c22f20a07184d" } },

    // Jiggies of Time. Sets: v1.2, v1.3
    { "ad7ef5ba9051c6a360c1d60546d5ca8cf61f0d92",
      "JiggiesOfTime",
      true,
      { "a748177d26841d450469cf9a27b01532", "df983e90c7ee479d7f341500ac2b9d2b" } },

    // New Horizons. Set: v1.0
    { "663dd77a9e3a1ed1f25399380665511a04b91a54", "NewHorizons", true, { "d6bfe8baf97dc7663158e4c2daec78ed" } },

    // Nostalgia 64. Set: v1.1
    { "7a7a07c26d77530dc45caf8ab96e9056ea2877e1", "Nostalgia64", true, { "08b9e2157f23375e4263df6eeda25b13" } },

    // Legend of the Crystal Jiggy. Set: v0.1.0
    { "d39888448ada3331c580ed0c077285790cf941f1",
      "LegendOfTheCrystalJiggy",
      true,
      { "49d7e05b4b35d19616659945a76346f8" } },

    // Fort Fun. Set: v5.0
    { "bd37a03ed8b1a4cc5a5b4edd9e432376ad7e8c3d", "FortFun", true, { "5cec2ea484464baf61aed4db439557a9" } },

    // Blue Moon Forest
    { "e336da538de17ee3e5882460872792cb650f8e20", "BlueMoonForest", true, { "9b6cf80980ae3a0e29edbfa5b4c2059a" } },

    // Riverside Ruins. Set: Rare Relay: Riverside Ruins
    { "3cfeab10810820a343bc29e0d8e6b9fb8181e8fa", "RiversideRuins", true, { "3ffb2901e2d69f93d35d18465f7072db" } },

    // These hacks are only here for their RetroAchievements set.

    // Banjo-Threeie v1.2
    { nullptr, nullptr, false, { "8d44b0f10378678665d184e1b1debb61" } },

    // The Bear Waker Deluxe v1.1
    { nullptr, nullptr, false, { "139323805da1aab77537adcaa985f62a" } },

    // The Cave of Dreams v1.2
    { nullptr, nullptr, false, { "df570d85f649f05afc41ecbd01820d38" } },

    // Ft. Minecraft v1.0
    { nullptr, nullptr, false, { "78f04cc7d040f1d256d5072da63faa9a" } },

    // Gruntilda's Mask v1.2
    { nullptr, nullptr, false, { "ab0ac7b192c12e9e56876dd362088fe9" } },

    // Grunty's Mansion v2.0
    { nullptr, nullptr, false, { "a7b16d92339115f4cc1399c4f4708cc1" } },

    // The Hidden Lair, demo 1
    { nullptr, nullptr, false, { "d57485da1d410834005ffefee5bfd014" } },

    // Jungle Hijinx
    { nullptr, nullptr, false, { "69fad6a6dcc5cad8f51a68fb22e99ce7" } },

    // The Lair Witch Project v2.1
    { nullptr, nullptr, false, { "4f1698ced7ad211a7a848bfbbe3b0e16" } },

    // NightBear Before Christmas
    { nullptr, nullptr, false, { "a49ecbe187d499b5788f5116628db02b" } },

    // Smash Bros Temple
    { nullptr, nullptr, false, { "d8e6809c841cc4b6e0ff8beebc122a14" } },

    // Worlds Collide v2.0
    { nullptr, nullptr, false, { "9fe12665e596d76e1694d49353ea7ea5" } },
};

inline const RomhackTableEntry* LookupRomhackEntry(const char* sha1Hex) {
    if (sha1Hex == nullptr || sha1Hex[0] == '\0') {
        return nullptr;
    }
    for (const RomhackTableEntry& entry : kRomhackTable) {
        if (entry.sha1 != nullptr && std::strcmp(entry.sha1, sha1Hex) == 0) {
            return &entry;
        }
    }
    return nullptr;
}

inline const char* LookupRomhackIdentifier(const char* sha1Hex) {
    const RomhackTableEntry* entry = LookupRomhackEntry(sha1Hex);
    return entry ? entry->identifier : nullptr;
}

} // namespace Lighthouse
