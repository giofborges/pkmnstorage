#include "core/events.hpp"

namespace core {

bool parseWonderCard6(const Bytes& raw, WonderCard& out) {
    if (raw.size() != kWonderCard6Size || rd16(&raw[0]) == 0) return false;
    const u8 type = raw[0x51];
    if (type > 1) return false;
    out.id = rd16(&raw[0]);
    out.title = utf16ToUtf8(&raw[0x02], 36);
    out.type = type;
    // TODO(verify): payload offsets against a card you own.
    out.species = type == 0 ? rd16(&raw[0x82]) : 0;
    out.item = type == 1 ? rd16(&raw[0x68]) : 0;
    out.raw = raw;
    return true;
}

}  // namespace core
