// Gen 6 / Gen 7 save images ("main"). Block checksums are described by a table
// in the footer, so no per-block offsets are hardcoded. Section offsets below
// come from community documentation (PKHeX / PKSM) and must be confirmed on
// real saves: see docs/BUILD_AND_TEST.md.
#pragma once
#include "core/save.hpp"

namespace core {

struct Layout3ds {
    GameId game;  // representative id; paired versions share a layout
    std::size_t size;
    std::size_t party, box, boxNames, status, trainerName;
    std::size_t wonderCards;  // first card; 0 if not implemented
    int boxes;
    Limits limits;
};

const Layout3ds* layoutForSize(std::size_t size);

struct BlockInfo {
    std::size_t offset, length, checksumAt;
};
// Empty when the footer table is missing or inconsistent.
std::vector<BlockInfo> readBlockTable(const Bytes& data);

class Save3ds final : public SaveFile {
public:
    Save3ds(Bytes data, const Layout3ds& layout, GameId game, std::vector<BlockInfo> blocks);

    GameId game() const override { return game_; }
    SaveState state() const override;
    bool writable() const override { return gameInfo(game_).generation == 6; }
    std::string readOnlyReason() const override;
    Limits limits() const override { return layout_.limits; }
    std::string trainerName() const override;
    u16 trainerId() const override;
    int boxCount() const override { return layout_.boxes; }
    std::string boxName(int box) const override;
    int partyCount() const override;
    Pokemon get(int box, int slot) const override;
    bool set(int box, int slot, const Pokemon& p) override;
    const std::vector<Pouch>& pouches() const override { return pouches_; }
    ItemSlot item(int pouch, int index) const override;
    bool setItemCount(int pouch, int index, int count) override;
    bool addItem(int pouch, u16 id, int count) override;
    int wonderCardSlots() const override { return layout_.wonderCards ? 24 : 0; }
    u16 wonderCardId(int slot) const override;
    int injectWonderCard(const u8* card, std::size_t len) override;
    Bytes serialize() const override;

private:
    std::size_t slotOffset(int box, int slot, std::size_t& len) const;
    bool validPouchIndex(int pouch, int index) const;

    Bytes data_;
    const Layout3ds& layout_;
    GameId game_;
    std::vector<BlockInfo> blocks_;
    std::vector<Pouch> pouches_;
};

// Number of blocks whose stored checksum disagrees with the data.
int countBadBlocks(const Bytes& data, const std::vector<BlockInfo>& blocks, int generation);

}  // namespace core
