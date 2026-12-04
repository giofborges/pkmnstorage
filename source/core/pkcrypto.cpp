#include "core/pkcrypto.hpp"

#include <cstring>

namespace core {
namespace {

const u8 kBlockOrder[24][4] = {
    {0, 1, 2, 3}, {0, 1, 3, 2}, {0, 2, 1, 3}, {0, 3, 1, 2}, {0, 2, 3, 1}, {0, 3, 2, 1},
    {1, 0, 2, 3}, {1, 0, 3, 2}, {2, 0, 1, 3}, {3, 0, 1, 2}, {2, 0, 3, 1}, {3, 0, 2, 1},
    {1, 2, 0, 3}, {1, 3, 0, 2}, {2, 1, 0, 3}, {3, 1, 0, 2}, {2, 3, 0, 1}, {3, 2, 0, 1},
    {1, 2, 3, 0}, {1, 3, 2, 0}, {2, 1, 3, 0}, {3, 1, 2, 0}, {2, 3, 1, 0}, {3, 2, 1, 0}};

const u8 kInverse[24] = {0, 1, 2, 4,  3,  5,  6, 7, 12, 18, 13, 19,
                         8, 10, 14, 20, 16, 22, 9, 11, 15, 21, 17, 23};

void keystream(u8* p, std::size_t len, u32 seed) {
    for (std::size_t i = 0; i + 1 < len; i += 2) {
        seed = seed * 0x41C64E6Du + 0x6073u;
        wr16(p + i, static_cast<u16>(rd16(p + i) ^ (seed >> 16)));
    }
}

void shuffle(u8* blocks, std::size_t blockSize, unsigned sv) {
    u8 copy[4 * 80];
    std::memcpy(copy, blocks, 4 * blockSize);
    for (unsigned i = 0; i < 4; ++i)
        std::memcpy(blocks + i * blockSize, copy + kBlockOrder[sv][i] * blockSize, blockSize);
}

unsigned shuffleValue(const u8* d) { return ((rd32(d) >> 13) & 31u) % 24u; }

// XOR is symmetric, so both directions use the same keystream pass.
void crypt(u8* data, std::size_t size, const EntityLayout& l) {
    const u32 blockSeed = l.gen45 ? rd16(data + 6) : rd32(data);
    keystream(data + 8, 4 * l.blockSize, blockSeed);
    if (size > l.storedSize) keystream(data + l.storedSize, size - l.storedSize, rd32(data));
}

}  // namespace

const u8* blockOrder(unsigned sv) { return kBlockOrder[sv % 24]; }
unsigned inverseShuffle(unsigned sv) { return kInverse[sv % 24]; }

void decryptEntity(u8* data, std::size_t size, const EntityLayout& l) {
    const unsigned sv = shuffleValue(data);
    crypt(data, size, l);
    shuffle(data + 8, l.blockSize, sv);
}

void encryptEntity(u8* data, std::size_t size, const EntityLayout& l) {
    shuffle(data + 8, l.blockSize, kInverse[shuffleValue(data)]);
    crypt(data, size, l);
}

u16 entityChecksum(const u8* d, const EntityLayout& l) {
    u16 sum = 0;
    for (std::size_t i = 8; i < l.storedSize; i += 2) sum = static_cast<u16>(sum + rd16(d + i));
    return sum;
}

}  // namespace core
