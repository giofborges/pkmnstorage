#include "core/bank.hpp"

#include <algorithm>
#include <cstring>

namespace core {
namespace {
constexpr u32 kMagic = 0x4B424B50;  // "PKBK"
constexpr u16 kVersion = 1;
constexpr std::size_t kHeader = 8;
constexpr std::size_t kRecord = 4 + Bank::kSlotData;
}  // namespace

const Bank::Slot* Bank::at(int box, int slot) const {
    if (box < 0 || box >= boxCount() || slot < 0 || slot >= kBoxSlots) return nullptr;
    return &slots_[static_cast<std::size_t>(box) * kBoxSlots + slot];
}

bool Bank::occupied(int box, int slot) const {
    const Slot* s = at(box, slot);
    return s && s->format != PkFormat::None;
}

PkFormat Bank::format(int box, int slot) const {
    const Slot* s = at(box, slot);
    return s ? s->format : PkFormat::None;
}

Pokemon Bank::get(int box, int slot) const {
    const Slot* s = at(box, slot);
    if (!s || (s->format != PkFormat::PK6 && s->format != PkFormat::PK7)) return Pokemon();
    return Pokemon::fromEncrypted(s->format, s->data.data(), s->length);
}

bool Bank::set(int box, int slot, const Pokemon& p) {
    if (!at(box, slot)) return false;
    Slot& s = slots_[static_cast<std::size_t>(box) * kBoxSlots + slot];
    Slot next;
    if (!p.empty()) {
        next.format = p.format();
        next.length = static_cast<u16>(kStored);
        p.toEncrypted(next.data.data(), kStored);
    }
    s = next;
    return true;
}

Bytes Bank::serialize() const {
    Bytes out(kHeader + slots_.size() * kRecord + 2, 0);
    wr32(&out[0], kMagic);
    wr16(&out[4], kVersion);
    wr16(&out[6], static_cast<u16>(boxCount()));
    std::size_t o = kHeader;
    for (const Slot& s : slots_) {
        out[o] = static_cast<u8>(s.format);
        wr16(&out[o + 2], s.length);
        std::memcpy(&out[o + 4], s.data.data(), kSlotData);
        o += kRecord;
    }
    wr16(&out[o], crc16Ccitt(out.data(), o));
    return out;
}

bool Bank::deserialize(const Bytes& raw) {
    if (raw.size() < kHeader + 2 || rd32(&raw[0]) != kMagic || rd16(&raw[4]) != kVersion) return false;
    const std::size_t boxes = rd16(&raw[6]);
    if (boxes == 0 || boxes > 100) return false;
    const std::size_t body = kHeader + boxes * kBoxSlots * kRecord;
    if (raw.size() != body + 2 || rd16(&raw[body]) != crc16Ccitt(raw.data(), body)) return false;
    std::vector<Slot> next(boxes * kBoxSlots);
    std::size_t o = kHeader;
    for (Slot& s : next) {
        if (raw[o] > static_cast<u8>(PkFormat::PK8)) return false;
        s.format = static_cast<PkFormat>(raw[o]);
        s.length = std::min<u16>(rd16(&raw[o + 2]), kSlotData);
        std::memcpy(s.data.data(), &raw[o + 4], kSlotData);
        o += kRecord;
    }
    slots_ = std::move(next);
    return true;
}

}  // namespace core
