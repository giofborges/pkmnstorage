// Entity encryption shared by Gen 4-8: LCRNG keystream + four shuffled blocks.
#pragma once
#include "core/bytes.hpp"

namespace core {

struct EntityLayout {
    std::size_t blockSize;   // one of the four blocks A-D
    std::size_t storedSize;  // 8 byte header + 4 blocks (box format)
    std::size_t partySize;   // stored + battle stats
    bool gen45;              // Gen 4/5 seed and shuffle rules
};

constexpr EntityLayout kLayoutPk4{32, 136, 236, true};
constexpr EntityLayout kLayoutPk5{32, 136, 220, true};
constexpr EntityLayout kLayoutPk6{56, 232, 260, false};  // also PK7
constexpr EntityLayout kLayoutPk8{80, 328, 344, false};  // SwSh, all revisions

// `data` must hold at least `size` bytes; size is storedSize or partySize.
void decryptEntity(u8* data, std::size_t size, const EntityLayout& layout);
void encryptEntity(u8* data, std::size_t size, const EntityLayout& layout);

// Sum of the u16 words in the four blocks; stored at offset 0x06.
u16 entityChecksum(const u8* decrypted, const EntityLayout& layout);

// Exposed for tests: output block i comes from input block order(sv)[i].
const u8* blockOrder(unsigned sv);
unsigned inverseShuffle(unsigned sv);

}  // namespace core
