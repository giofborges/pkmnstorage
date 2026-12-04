// Little-endian accessors and checksums. core/ is portable: no <3ds.h>, so it
// builds with a desktop compiler for the host tests.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace core {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using Bytes = std::vector<u8>;

inline u16 rd16(const u8* p) { return static_cast<u16>(p[0] | (p[1] << 8)); }
inline u32 rd32(const u8* p) {
    return static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8) |
           (static_cast<u32>(p[2]) << 16) | (static_cast<u32>(p[3]) << 24);
}
inline void wr16(u8* p, u16 v) {
    p[0] = static_cast<u8>(v);
    p[1] = static_cast<u8>(v >> 8);
}
inline void wr32(u8* p, u32 v) {
    wr16(p, static_cast<u16>(v));
    wr16(p + 2, static_cast<u16>(v >> 16));
}

// CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF): Gen 6 save blocks.
u16 crc16Ccitt(const u8* data, std::size_t len);
// CRC-16/USB (reflected poly 0xA001, init 0xFFFF, final invert): Gen 7 blocks.
u16 crc16Invert(const u8* data, std::size_t len);

// UTF-16LE, NUL terminated, at most maxUnits code units.
std::string utf16ToUtf8(const u8* data, std::size_t maxUnits);
// Writes at most maxUnits-1 characters (BMP only) and zero-fills the rest.
void utf8ToUtf16(const std::string& s, u8* out, std::size_t maxUnits);

}  // namespace core
