#include "core/bytes.hpp"

namespace core {

u16 crc16Ccitt(const u8* data, std::size_t len) {
    u16 crc = 0xFFFF;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= static_cast<u16>(data[i] << 8);
        for (int b = 0; b < 8; ++b)
            crc = static_cast<u16>((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1);
    }
    return crc;
}

u16 crc16Invert(const u8* data, std::size_t len) {
    u16 crc = 0xFFFF;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = static_cast<u16>((crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1);
    }
    return static_cast<u16>(~crc);
}

std::string utf16ToUtf8(const u8* data, std::size_t maxUnits) {
    std::string out;
    for (std::size_t i = 0; i < maxUnits; ++i) {
        const u16 c = rd16(data + i * 2);
        if (c == 0) break;
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else if (c >= 0xD800 && c <= 0xDFFF) {
            out += '?';  // surrogates do not occur in Pokemon names
        } else {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}

void utf8ToUtf16(const std::string& s, u8* out, std::size_t maxUnits) {
    std::size_t n = 0;
    for (std::size_t i = 0; i < s.size() && n + 1 < maxUnits;) {
        const u8 c = static_cast<u8>(s[i]);
        u32 cp = '?';
        std::size_t len = 1;
        if (c < 0x80) {
            cp = c;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
            cp = ((c & 0x1F) << 6) | (s[i + 1] & 0x3F);
            len = 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
            cp = ((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F);
            len = 3;
        }
        wr16(out + n * 2, static_cast<u16>(cp));
        ++n;
        i += len;
    }
    for (; n < maxUnits; ++n) wr16(out + n * 2, 0);
}

}  // namespace core
