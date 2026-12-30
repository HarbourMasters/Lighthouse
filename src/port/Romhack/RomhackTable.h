#pragma once

#include <cstring>

namespace Lighthouse {

struct RomhackTableEntry {
    const char* sha1;
    const char* identifier;
    bool isPorted;
    const char* setHashes[2];
    const char* name;
};

/*
    One row per romhack: { sha1, identifier, isPorted, { setHashes }, name }

    sha1        SHA-1 of the hack's code changes. Torch writes it into aGameConfig when it generates the hack's o2r.
                nullptr for a hack that is only here for its set or its name.
    identifier  Lighthouse's name for the hack. Its ported code is gated on this.
    isPorted    Whether that code is ported. When it isn't, the extractor and the log warn that the hack's scripted
                behavior will be missing.
    setHashes   Up to two RetroAchievements hashes: the MD5s of the hack's versions, patched onto US 1.0. The set
                browser lists the ones RetroAchievements links to a set.
    name        The hack's name, for showing to players: its RetroAchievements title when it has one, without the
                tags and the "Banjo-Kazooie:" before it. An o2r's raHash picks the row first, then its SHA-1s.

    Known romhacks hashed against the latest at patch.wedarobi.com as of July 2026.
*/
static constexpr RomhackTableEntry kRomhackTable[] = {
    // These hacks ship a separate code blob; the hash covers its decompressed
    // payload.

    // Set: v1.4
    { "13f4fa8a180fe5775a606486effbafeb58862d26",
      "CutThroatCoast",
      true,
      { "da4658583ad0e27b6f4c55665883a087" },
      "Cut-Throat Coast" },

    // Set: v1.2
    { "bed22dd8ef931228fbc94f006dfc718a4d4f6f8c",
      "Gruntch",
      true,
      { "7a688e9898b6ee98dcf3904cf1094d04" },
      "How the Gruntch Stole Christmas" },

    // Set: v1.1. Its code is the Gruntch's.
    { nullptr, nullptr, false, { "57a0fc74c9a052415d9e44740b3923dc" }, "Santa's Village" },

    // Set: New Snow Glow Village v1.2.2
    { "23596c2858283b847e9e0ff44785e35110002fc7",
      "SnowGlowVillage",
      true,
      { "b79594de34304e41ad53968c078fc7b5" },
      "New Snow Glow Village" },

    // Set: v2.0
    { "1dd52c18d7e482e95e803d1aa2a9be9cd7fd8a9f",
      "CorruptedJiggies",
      true,
      { "5c8d245bcce0ad7afca94dd1c828d2a8" },
      "The Corrupted Jiggies" },

    // Set: v1.2
    { "af7c71b034b2d7af867cd0aec8751c49aca1f0bc",
      "BubblingBog",
      true,
      { "7097af235680f8558b3491f0fbcecfe1" },
      "Bubbling Bog Brewery Redone" },

    // Set: v1.0
    { "017bf33d80b22d7926a9839f09fd1c52f83d3b97",
      "CheatosChallenges",
      true,
      { "42f8e2099041ce38942b887ce39b7478" },
      "Cheato's Challenges" },

    // Set: v0.4
    { "35efc05db059d5a9a1962afcc0ccbca58157816d",
      "Gruntylvania",
      true,
      { "b5c48dfa34ddf8323a3f9a3219fea41c" },
      "Gruntylvania" },

    { "ee332f0494467c22de39e53006abb62b776bc0c1", "Quest4Kurkoins", false, {}, "Quest for Kurkoins" },

    // Set: Kurkoin Quest v0.1
    { "b38d2dbfd483e2e6c4ec0bd2bf0604a84ee9291c",
      "SnackersCoralBay",
      true,
      { "ca02ddc8c6ec656b70e1d3cbb50fcb22" },
      "Snacker's Coral Bay" },

    { "fc057a75d4814595b8cf23d787f2447cc080e0d9", "TootysAdventure", true, {}, "Tooty's Adventure" },

    // These hacks ship no blob of their own; they edit the globalized overlay
    // in place, which aGameConfig has no schema for. Mostly actor table
    // rebinds, though Nostalgia 64 also fills spare overlay space with its own
    // functions and repoints update funcs at them.

    // Set: v1.0
    { "3972b2a3aca230dde1cbf66ffa6f052327b7d3fa",
      "Dreamie",
      true,
      { "7694a5de6abb4604c28c22f20a07184d" },
      "Banjo-Dreamie" },

    // Sets: v1.2, v1.3
    { "ad7ef5ba9051c6a360c1d60546d5ca8cf61f0d92",
      "JiggiesOfTime",
      true,
      { "a748177d26841d450469cf9a27b01532", "df983e90c7ee479d7f341500ac2b9d2b" },
      "The Jiggies of Time" },

    // Set: v1.0
    { "663dd77a9e3a1ed1f25399380665511a04b91a54",
      "NewHorizons",
      true,
      { "d6bfe8baf97dc7663158e4c2daec78ed" },
      "New Horizons" },

    // Set: v1.1
    { "7a7a07c26d77530dc45caf8ab96e9056ea2877e1",
      "Nostalgia64",
      true,
      { "08b9e2157f23375e4263df6eeda25b13" },
      "Nostalgia 64" },

    // Set: v0.1.0
    { "d39888448ada3331c580ed0c077285790cf941f1",
      "LegendOfTheCrystalJiggy",
      true,
      { "49d7e05b4b35d19616659945a76346f8" },
      "Legend of the Crystal Jiggy" },

    // Set: v5.0
    { "bd37a03ed8b1a4cc5a5b4edd9e432376ad7e8c3d", "FortFun", true, { "5cec2ea484464baf61aed4db439557a9" }, "Fort Fun" },

    { "e336da538de17ee3e5882460872792cb650f8e20",
      "BlueMoonForest",
      true,
      { "9b6cf80980ae3a0e29edbfa5b4c2059a" },
      "Blue Moon Forest" },

    // Set: Rare Relay: Riverside Ruins
    { "3cfeab10810820a343bc29e0d8e6b9fb8181e8fa",
      "RiversideRuins",
      true,
      { "3ffb2901e2d69f93d35d18465f7072db" },
      "Rare Relay" },

    // Set: v1.2
    { nullptr, nullptr, false, { "8d44b0f10378678665d184e1b1debb61" }, "Banjo-Threeie" },

    // Set: v1.1
    { nullptr, nullptr, false, { "139323805da1aab77537adcaa985f62a" }, "The Bear Waker Deluxe" },

    // Set: v1.2
    { nullptr, nullptr, false, { "df570d85f649f05afc41ecbd01820d38" }, "The Cave of Dreams" },

    { nullptr, nullptr, false, { "dcb14616a6214abd33a29a261cb4d54d" }, "Eagle Dungeon" },

    // Set: v1.0
    { nullptr, nullptr, false, { "78f04cc7d040f1d256d5072da63faa9a" }, "Ft. Minecraft" },

    // Set: v1.2
    { nullptr, nullptr, false, { "ab0ac7b192c12e9e56876dd362088fe9" }, "Gruntilda's Mask" },

    // Set: v2.0
    { nullptr, nullptr, false, { "a7b16d92339115f4cc1399c4f4708cc1" }, "Grunty's Mansion" },

    // Set: demo 1
    { nullptr, nullptr, false, { "d57485da1d410834005ffefee5bfd014" }, "The Hidden Lair" },

    { nullptr, nullptr, false, { "69fad6a6dcc5cad8f51a68fb22e99ce7" }, "Jungle Hijinx" },

    // Set: v2.1
    { nullptr, nullptr, false, { "4f1698ced7ad211a7a848bfbbe3b0e16" }, "The Lair Witch Project" },

    { nullptr, nullptr, false, { "a49ecbe187d499b5788f5116628db02b" }, "NightBear Before Christmas" },

    { nullptr, nullptr, false, { "fc81de1383aede3ab164eadf93510e29" }, "Quest for Cake" },

    { nullptr, nullptr, false, { "d8e6809c841cc4b6e0ff8beebc122a14" }, "Smash Bros Temple" },

    { nullptr, nullptr, false, { "3b1098b28098aa69c5a770f5395519ae" }, "Winter's Call" },

    // Set: v2.0
    { nullptr, nullptr, false, { "9fe12665e596d76e1694d49353ea7ea5" }, "Worlds Collide" },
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

inline const RomhackTableEntry* LookupRomhackEntryBySetHash(const char* md5Hex) {
    if (md5Hex == nullptr || md5Hex[0] == '\0') {
        return nullptr;
    }
    for (const RomhackTableEntry& entry : kRomhackTable) {
        for (const char* hash : entry.setHashes) {
            if (hash != nullptr && std::strcmp(hash, md5Hex) == 0) {
                return &entry;
            }
        }
    }
    return nullptr;
}

inline const char* LookupRomhackIdentifier(const char* sha1Hex) {
    const RomhackTableEntry* entry = LookupRomhackEntry(sha1Hex);
    return entry ? entry->identifier : nullptr;
}

} // namespace Lighthouse
