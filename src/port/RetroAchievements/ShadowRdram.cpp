#ifdef USE_RETROACHIEVEMENTS

#include "ShadowRdram.h"

#include <cstring>
#include <vector>

namespace RetroAchievements::ShadowRdram {

namespace {

constexpr uint32_t kRamSize = 0x800000; // 8 MiB, with the Expansion Pak

std::vector<uint8_t> sRam(kRamSize);       // by RA address
std::vector<uint8_t> sValid(kRamSize / 8); // a bit per byte, set once something puts it

} // namespace

// RA lays RDRAM out as little-endian 32-bit words, so the byte at N64 address X sits at RA address X ^ 3. The mask
// turns a 0x80xxxxxx address into an RDRAM offset.
void PutByte(uint32_t n64, uint8_t value) {
    const uint32_t index = (n64 & (kRamSize - 1)) ^ 3;
    sRam[index] = value;
    sValid[index >> 3] |= 1 << (index & 7);
}

void PutBytes(uint32_t n64, const uint8_t* data, size_t count) {
    for (size_t i = 0; i < count; i++) {
        PutByte(n64 + (uint32_t)i, data[i]);
    }
}

void PutHalf(uint32_t n64, uint16_t value) {
    PutByte(n64, value >> 8);
    PutByte(n64 + 1, (uint8_t)value);
}

void PutWord(uint32_t n64, uint32_t value) {
    PutByte(n64, value >> 24);
    PutByte(n64 + 1, value >> 16);
    PutByte(n64 + 2, value >> 8);
    PutByte(n64 + 3, value);
}

void PutFloat(uint32_t n64, float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    PutWord(n64, bits);
}

// A byte nothing put fails to read, so rc_client marks the achievements that need it Unsupported instead of running
// them on zeros.
uint32_t Read(uint32_t address, uint8_t* buffer, uint32_t numBytes) {
    for (uint32_t i = 0; i < numBytes; i++) {
        const uint32_t index = address + i;
        if (index >= kRamSize || !(sValid[index >> 3] & (1 << (index & 7)))) {
            return i;
        }
        buffer[i] = sRam[index];
    }
    return numBytes;
}

} // namespace RetroAchievements::ShadowRdram

#endif
