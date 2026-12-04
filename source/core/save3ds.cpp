#include "core/save3ds.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace core {
namespace {

constexpr u32 kBeef = 0x42454546;

// game, size, party, box, boxNames, status, trainerName, wonderCards, boxes,
// {species, move, item, ability, ball}
const Layout3ds kLayouts[] = {
    {GameId::X, 0x65600, 0x14200, 0x22600, 0x4400, 0x14000, 0x14048, 0x1BD00, 31, {721, 617, 717, 188, 25}},
    {GameId::OmegaRuby, 0x76000, 0x14200, 0x33000, 0x4400, 0x14000, 0x14048, 0x1CD00, 31, {721, 621, 775, 191, 25}},
    // TODO(offsets): Gen 7 wonder card region and bag pouches.
    {GameId::Sun, 0x6BE00, 0x1400, 0x4E00, 0x4800, 0x1200, 0x1238, 0, 32, {802, 719, 920, 232, 26}},
    {GameId::UltraSun, 0x6CC00, 0x1600, 0x5200, 0x4C00, 0x1400, 0x1438, 0, 32, {807, 728, 959, 233, 26}},
};

std::vector<Pouch> pouchesFor(const Layout3ds& l) {
    if (l.game != GameId::X && l.game != GameId::OmegaRuby) return {};
    const bool oras = l.game == GameId::OmegaRuby;
    return {
        {"Items", 0x400, 400, 999, true},
        {"Medicine", oras ? 0xD70u : 0xD68u, 64, 999, true},
        {"Berries", oras ? 0xE70u : 0xE68u, 64, 999, true},
        {"TMs & HMs", 0xBC0, 106, 1, false},
        {"Key Items", 0xA40, 96, 1, false},
    };
}

}  // namespace

const Layout3ds* layoutForSize(std::size_t size) {
    for (const auto& l : kLayouts)
        if (l.size == size) return &l;
    return nullptr;
}

std::vector<BlockInfo> readBlockTable(const Bytes& data) {
    std::vector<BlockInfo> out;
    if (data.size() < 0x400) return out;
    const std::size_t footer = data.size() - 0x200;
    if (rd32(&data[footer + 0x10]) != kBeef) return out;
    std::size_t offset = 0;
    for (std::size_t e = footer + 0x14; e + 8 <= data.size(); e += 8) {
        const u32 len = rd32(&data[e]);
        if (len == 0 || len == 0xFFFFFFFFu) break;
        if (len > footer || offset + len > footer) return {};
        out.push_back({offset, len, e + 6});
        offset += (static_cast<std::size_t>(len) + 0x1FF) & ~static_cast<std::size_t>(0x1FF);
    }
    return out;
}

static u16 blockChecksum(const Bytes& d, const BlockInfo& b, int generation) {
    return generation == 6 ? crc16Ccitt(&d[b.offset], b.length) : crc16Invert(&d[b.offset], b.length);
}

int countBadBlocks(const Bytes& data, const std::vector<BlockInfo>& blocks, int generation) {
    int bad = 0;
    for (const auto& b : blocks)
        if (blockChecksum(data, b, generation) != rd16(&data[b.checksumAt])) ++bad;
    return bad;
}

Save3ds::Save3ds(Bytes data, const Layout3ds& layout, GameId game, std::vector<BlockInfo> blocks)
    : data_(std::move(data)), layout_(layout), game_(game), blocks_(std::move(blocks)),
      pouches_(pouchesFor(layout)) {}

SaveState Save3ds::state() const {
    return partyCount() == 0 ? SaveState::NoStarter : SaveState::Ready;
}

std::string Save3ds::readOnlyReason() const {
    if (writable()) return "";
    // TODO(crypto): Gen 7 saves carry a MemeCrypto signature that must be
    // regenerated after any edit. Until then, writing would corrupt the save.
    return "Read-only: Gen 7 save signing is not implemented. You can copy Pokemon to the Bank.";
}

std::string Save3ds::trainerName() const { return utf16ToUtf8(&data_[layout_.trainerName], 13); }
u16 Save3ds::trainerId() const { return rd16(&data_[layout_.status]); }

std::string Save3ds::boxName(int box) const {
    if (box == kPartyBox) return "Party";
    if (box < 0 || box >= layout_.boxes) return "";
    std::string n = utf16ToUtf8(&data_[layout_.boxNames + box * 0x22], 17);
    if (n.empty()) {
        char buf[16];
        std::snprintf(buf, sizeof buf, "Box %d", box + 1);
        n = buf;
    }
    return n;
}

int Save3ds::partyCount() const {
    const int n = data_[layout_.party + 6 * kParty];
    return n > 6 ? 0 : n;
}

std::size_t Save3ds::slotOffset(int box, int slot, std::size_t& len) const {
    if (box == kPartyBox) {
        len = kParty;
        return (slot >= 0 && slot < 6) ? layout_.party + slot * kParty : 0;
    }
    len = kStored;
    if (box < 0 || box >= layout_.boxes || slot < 0 || slot >= kBoxSlots) return 0;
    return layout_.box + (static_cast<std::size_t>(box) * kBoxSlots + slot) * kStored;
}

Pokemon Save3ds::get(int box, int slot) const {
    std::size_t len = 0;
    const std::size_t off = slotOffset(box, slot, len);
    if (!off || (box == kPartyBox && slot >= partyCount())) return Pokemon();
    return Pokemon::fromEncrypted(gameInfo(game_).format, &data_[off], len);
}

bool Save3ds::set(int box, int slot, const Pokemon& p) {
    std::size_t len = 0;
    const std::size_t off = slotOffset(box, slot, len);
    const PkFormat fmt = gameInfo(game_).format;
    if (!off) return false;
    if (box == kPartyBox) {
        // Editing in place only. TODO: party add/remove with count and compaction.
        if (slot >= partyCount() || p.empty() || !p.hasPartyData()) return false;
    }
    if (p.empty()) {
        // Empty slots hold an encrypted blank entity, not raw zeros.
        const u8 zero[kStored] = {};
        Pokemon::fromDecrypted(fmt, zero, kStored).toEncrypted(&data_[off], kStored);
        return true;
    }
    if (p.format() != fmt || p.species() > layout_.limits.species) return false;
    p.toEncrypted(&data_[off], len);
    return true;
}

bool Save3ds::validPouchIndex(int pouch, int index) const {
    return pouch >= 0 && pouch < static_cast<int>(pouches_.size()) && index >= 0 &&
           index < pouches_[pouch].capacity;
}

ItemSlot Save3ds::item(int pouch, int index) const {
    if (!validPouchIndex(pouch, index)) return {0, 0};
    const std::size_t o = pouches_[pouch].offset + index * 4;
    return {rd16(&data_[o]), rd16(&data_[o + 2])};
}

bool Save3ds::setItemCount(int pouch, int index, int count) {
    if (!validPouchIndex(pouch, index) || item(pouch, index).id == 0) return false;
    const Pouch& p = pouches_[pouch];
    const std::size_t o = p.offset + index * 4;
    if (count <= 0) {
        if (!p.canAdd) return false;  // never delete key items or TMs
        // The game expects a contiguous list: shift the tail up.
        const std::size_t end = p.offset + p.capacity * 4;
        std::memmove(&data_[o], &data_[o + 4], end - o - 4);
        std::memset(&data_[end - 4], 0, 4);
        return true;
    }
    wr16(&data_[o + 2], static_cast<u16>(std::min(count, p.maxCount)));
    return true;
}

bool Save3ds::addItem(int pouch, u16 id, int count) {
    if (!validPouchIndex(pouch, 0) || !pouches_[pouch].canAdd) return false;
    if (id == 0 || id > layout_.limits.item || count <= 0) return false;
    const Pouch& p = pouches_[pouch];
    for (int i = 0; i < p.capacity; ++i) {
        const ItemSlot s = item(pouch, i);
        if (s.id == id) return setItemCount(pouch, i, s.count + count);
        if (s.id == 0) {
            wr16(&data_[p.offset + i * 4], id);
            wr16(&data_[p.offset + i * 4 + 2], static_cast<u16>(std::min(count, p.maxCount)));
            return true;
        }
    }
    return false;
}

u16 Save3ds::wonderCardId(int slot) const {
    if (slot < 0 || slot >= wonderCardSlots()) return 0;
    return rd16(&data_[layout_.wonderCards + slot * kWonderCard6Size]);
}

int Save3ds::injectWonderCard(const u8* card, std::size_t len) {
    if (!writable() || len != kWonderCard6Size || rd16(card) == 0) return -1;
    int target = -1;
    for (int i = 0; i < wonderCardSlots(); ++i) {
        const u16 id = wonderCardId(i);
        if (id == rd16(card)) return -1;
        if (id == 0 && target < 0) target = i;
    }
    if (target >= 0)
        std::memcpy(&data_[layout_.wonderCards + target * kWonderCard6Size], card, kWonderCard6Size);
    return target;
}

Bytes Save3ds::serialize() const {
    Bytes out = data_;
    const int gen = gameInfo(game_).generation;
    for (const auto& b : blocks_) wr16(&out[b.checksumAt], blockChecksum(out, b, gen));
    return out;
}

}  // namespace core
