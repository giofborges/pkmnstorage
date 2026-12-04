// Mystery gift cards. No event data ships with the project; users provide
// their own .wc6 dumps on the SD card.
#pragma once
#include <string>

#include "core/save.hpp"

namespace core {

struct WonderCard {
    u16 id = 0;
    std::string title;
    u8 type = 0;      // 0 Pokemon, 1 item
    u16 species = 0;  // when type == 0
    u16 item = 0;     // when type == 1
    Bytes raw;
};

// False when the bytes are not a plausible card.
bool parseWonderCard6(const Bytes& raw, WonderCard& out);

// TODO(gen7/gen8): .wc7 (same size, different field map) and .wc8 parsers.

}  // namespace core
