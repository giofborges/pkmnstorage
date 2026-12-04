// Save abstraction. SaveFile is the seam for per-generation adapters;
// Save3ds (Gen 6/7) is the one implemented here.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/games.hpp"
#include "core/pokemon.hpp"

namespace core {

constexpr int kBoxSlots = 30;
constexpr int kPartyBox = -1;
constexpr std::size_t kWonderCard6Size = 264;

enum class SaveState {
    Ready,           // parsed; see writable()
    NoStarter,       // parsed, but the party is empty: view only
    Blank,           // never initialised (empty, all 00 or all FF)
    Corrupt,         // looks like a supported save but fails validation
    NotImplemented,  // recognised, no adapter yet
    Unrecognized
};

struct ItemSlot {
    u16 id;
    u16 count;
};

struct Pouch {
    const char* name;
    std::size_t offset;
    int capacity;
    int maxCount;
    bool canAdd;  // false where a wrong id is likely to damage progress
};

struct Limits {
    u16 species, move, item;
    u8 ability, ball;
};

class SaveFile {
public:
    virtual ~SaveFile() = default;

    virtual GameId game() const = 0;
    virtual SaveState state() const = 0;
    virtual bool writable() const = 0;
    virtual std::string readOnlyReason() const = 0;
    virtual Limits limits() const = 0;

    virtual std::string trainerName() const = 0;
    virtual u16 trainerId() const = 0;

    virtual int boxCount() const = 0;
    virtual std::string boxName(int box) const = 0;
    virtual int partyCount() const = 0;
    virtual Pokemon get(int box, int slot) const = 0;  // box == kPartyBox: party
    virtual bool set(int box, int slot, const Pokemon& p) = 0;

    virtual const std::vector<Pouch>& pouches() const = 0;
    virtual ItemSlot item(int pouch, int index) const = 0;
    virtual bool setItemCount(int pouch, int index, int count) = 0;  // 0 removes
    virtual bool addItem(int pouch, u16 id, int count) = 0;

    virtual int wonderCardSlots() const = 0;
    virtual u16 wonderCardId(int slot) const = 0;  // 0 == empty
    // Returns the slot used, or -1 (album full, duplicate id, unsupported).
    virtual int injectWonderCard(const u8* card, std::size_t len) = 0;

    // Complete save image with checksums recomputed.
    virtual Bytes serialize() const = 0;
};

struct LoadResult {
    SaveState state = SaveState::Unrecognized;
    GameId game = GameId::Unknown;
    std::string message;  // user facing guidance
    std::unique_ptr<SaveFile> save;  // set for Ready and NoStarter
};

// `hint` is the game of the title the bytes came from, or Unknown for loose files.
LoadResult loadSave(Bytes data, GameId hint = GameId::Unknown);

}  // namespace core
