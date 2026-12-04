// Offline storage ("Bank"). Entities are kept byte-for-byte in their native
// encrypted box form with a format tag, so moving in and out never converts.
#pragma once
#include <array>

#include "core/pokemon.hpp"
#include "core/save.hpp"

namespace core {

class Bank {
public:
    static constexpr int kDefaultBoxes = 8;
    static constexpr std::size_t kSlotData = 344;  // largest entity (PK8 party)

    explicit Bank(int boxes = kDefaultBoxes) : slots_(static_cast<std::size_t>(boxes) * kBoxSlots) {}

    int boxCount() const { return static_cast<int>(slots_.size()) / kBoxSlots; }
    bool occupied(int box, int slot) const;
    PkFormat format(int box, int slot) const;
    // Empty Pokemon for free slots and for formats without a codec.
    Pokemon get(int box, int slot) const;
    bool set(int box, int slot, const Pokemon& p);

    Bytes serialize() const;
    // False (bank untouched) when the data is damaged or from a newer version.
    bool deserialize(const Bytes& raw);

private:
    struct Slot {
        PkFormat format = PkFormat::None;
        u16 length = 0;
        std::array<u8, kSlotData> data{};
    };
    const Slot* at(int box, int slot) const;
    std::vector<Slot> slots_;
};

}  // namespace core
