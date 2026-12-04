// All storage mutations go through EditSession so the safety rules and the
// unsaved-changes flags live in one testable place.
#pragma once
#include "core/bank.hpp"
#include "core/save.hpp"

namespace core {

enum class Area { Game, Bank };

struct SlotRef {
    Area area = Area::Game;
    int box = 0;
    int slot = 0;
    bool operator==(const SlotRef& o) const { return area == o.area && box == o.box && slot == o.slot; }
};

// ok() when why is null; otherwise a user facing reason.
struct Result {
    const char* why = nullptr;
    bool ok() const { return why == nullptr; }
};

class EditSession {
public:
    EditSession(SaveFile& save, Bank& bank) : save_(save), bank_(bank) {}

    SaveFile& save() { return save_; }
    Bank& bank() { return bank_; }

    bool gameEditable() const { return save_.writable() && save_.state() == SaveState::Ready; }
    const char* gameLockReason() const;

    Pokemon get(const SlotRef& r) const;
    bool occupied(const SlotRef& r) const;

    Result swap(const SlotRef& from, const SlotRef& to);   // move or exchange
    Result clone(const SlotRef& from, const SlotRef& to);  // target must be free
    Result release(const SlotRef& r);
    Result put(const SlotRef& r, const Pokemon& p);        // editor write-back

    Result setItemCount(int pouch, int index, int count);
    Result addItem(int pouch, u16 id, int count);
    Result injectWonderCard(const Bytes& card);

    // First free slot in an area, searching from `box`.
    bool findFree(Area area, int box, SlotRef& out) const;

    bool saveDirty() const { return saveDirty_; }
    bool bankDirty() const { return bankDirty_; }
    bool dirty() const { return saveDirty_ || bankDirty_; }
    void markSaved() { saveDirty_ = bankDirty_ = false; }

private:
    const char* canWrite(const SlotRef& r) const;
    const char* canHold(const SlotRef& r, const Pokemon& p) const;
    void write(const SlotRef& r, const Pokemon& p);

    SaveFile& save_;
    Bank& bank_;
    bool saveDirty_ = false;
    bool bankDirty_ = false;
};

}  // namespace core
