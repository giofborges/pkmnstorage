#include "core/session.hpp"

namespace core {

const char* EditSession::gameLockReason() const {
    if (save_.state() == SaveState::NoStarter) return "Receive your starter in-game first.";
    if (!save_.writable()) return "This game is read-only for now.";
    return nullptr;
}

Pokemon EditSession::get(const SlotRef& r) const {
    return r.area == Area::Game ? save_.get(r.box, r.slot) : bank_.get(r.box, r.slot);
}

bool EditSession::occupied(const SlotRef& r) const {
    return r.area == Area::Game ? !save_.get(r.box, r.slot).empty() : bank_.occupied(r.box, r.slot);
}

const char* EditSession::canWrite(const SlotRef& r) const {
    const int boxes = r.area == Area::Game ? save_.boxCount() : bank_.boxCount();
    const bool party = r.area == Area::Game && r.box == kPartyBox;
    if (!party && (r.box < 0 || r.box >= boxes)) return "That box does not exist.";
    if (r.slot < 0 || r.slot >= (party ? 6 : kBoxSlots)) return "That slot does not exist.";
    if (r.area == Area::Game) return gameLockReason();
    // An occupant we cannot decode must never be overwritten.
    if (bank_.occupied(r.box, r.slot) && bank_.get(r.box, r.slot).empty())
        return "This Bank slot holds an unsupported format.";
    return nullptr;
}

const char* EditSession::canHold(const SlotRef& r, const Pokemon& p) const {
    if (p.empty() || r.area == Area::Bank) return nullptr;
    // TODO(convert): cross-generation conversion (PK6 -> PK7 and beyond).
    if (p.format() != gameInfo(save_.game()).format) return "Different generation: conversion is not implemented.";
    if (p.species() > save_.limits().species) return "That species does not exist in this game.";
    return nullptr;
}

void EditSession::write(const SlotRef& r, const Pokemon& p) {
    if (r.area == Area::Game) {
        if (save_.set(r.box, r.slot, p)) saveDirty_ = true;
    } else if (bank_.set(r.box, r.slot, p)) {
        bankDirty_ = true;
    }
}

Result EditSession::swap(const SlotRef& from, const SlotRef& to) {
    if (from == to) return {};
    if (const char* w = canWrite(from)) return {w};
    if (const char* w = canWrite(to)) return {w};
    const Pokemon a = get(from), b = get(to);
    if (a.empty()) return {"Nothing to move."};
    const bool fromParty = from.area == Area::Game && from.box == kPartyBox;
    const bool toParty = to.area == Area::Game && to.box == kPartyBox;
    if ((fromParty || toParty) && !(fromParty && toParty && !b.empty()))
        return {"Party members can be edited or cloned, not moved."};
    if (const char* w = canHold(to, a)) return {w};
    if (const char* w = canHold(from, b)) return {w};
    write(to, a);
    write(from, b);
    return {};
}

Result EditSession::clone(const SlotRef& from, const SlotRef& to) {
    if (const char* w = canWrite(to)) return {w};
    if (to.area == Area::Game && to.box == kPartyBox) return {"Clone into a box, not the party."};
    const Pokemon p = get(from);
    if (p.empty()) return {"Nothing to clone."};
    if (occupied(to)) return {"The target slot is not empty."};
    if (const char* w = canHold(to, p)) return {w};
    write(to, p);
    return {};
}

Result EditSession::release(const SlotRef& r) {
    if (const char* w = canWrite(r)) return {w};
    if (r.area == Area::Game && r.box == kPartyBox) return {"Party members cannot be released here."};
    if (!occupied(r)) return {"Nothing to release."};
    write(r, Pokemon());
    return {};
}

Result EditSession::put(const SlotRef& r, const Pokemon& p) {
    if (const char* w = canWrite(r)) return {w};
    if (const char* w = canHold(r, p)) return {w};
    if (p.empty()) return {"Use release to empty a slot."};
    write(r, p);
    return {};
}

Result EditSession::setItemCount(int pouch, int index, int count) {
    if (const char* w = gameLockReason()) return {w};
    if (!save_.setItemCount(pouch, index, count)) return {"That item cannot be changed."};
    saveDirty_ = true;
    return {};
}

Result EditSession::addItem(int pouch, u16 id, int count) {
    if (const char* w = gameLockReason()) return {w};
    if (!save_.addItem(pouch, id, count)) return {"Could not add: invalid id, full or protected pocket."};
    saveDirty_ = true;
    return {};
}

Result EditSession::injectWonderCard(const Bytes& card) {
    if (const char* w = gameLockReason()) return {w};
    if (save_.injectWonderCard(card.data(), card.size()) < 0)
        return {"Not added: wrong size, already present, or the album is full."};
    saveDirty_ = true;
    return {};
}

bool EditSession::findFree(Area area, int box, SlotRef& out) const {
    const int boxes = area == Area::Game ? save_.boxCount() : bank_.boxCount();
    if (boxes <= 0) return false;
    if (box < 0) box = 0;
    for (int i = 0; i < boxes; ++i) {
        for (int s = 0; s < kBoxSlots; ++s) {
            const SlotRef r{area, (box + i) % boxes, s};
            if (!occupied(r)) {
                out = r;
                return true;
            }
        }
    }
    return false;
}

}  // namespace core
