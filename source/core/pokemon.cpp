#include "core/pokemon.hpp"

#include <algorithm>
#include <cstring>

#include "core/pkcrypto.hpp"

namespace core {

const char* formatName(PkFormat f) {
    static const char* names[] = {"-", "PK1", "PK2", "PK3", "PK4", "PK5", "PK6", "PK7", "PK8"};
    const unsigned i = static_cast<unsigned>(f);
    return i < 9 ? names[i] : "?";
}

Pokemon Pokemon::fromDecrypted(PkFormat f, const u8* data, std::size_t len) {
    Pokemon p;
    p.format_ = f;
    p.party_ = len >= kParty;
    std::memcpy(p.d_.data(), data, std::min(len, kParty));
    return p;
}

Pokemon Pokemon::fromEncrypted(PkFormat f, const u8* data, std::size_t len) {
    u8 buf[kParty] = {};
    const std::size_t n = len >= kParty ? kParty : kStored;
    std::memcpy(buf, data, n);
    // A slot that was never written is all zero: leave it zero.
    if (std::all_of(buf, buf + n, [](u8 b) { return b == 0; })) return fromDecrypted(f, buf, n);
    decryptEntity(buf, n, kLayoutPk6);
    return fromDecrypted(f, buf, n);
}

void Pokemon::toDecrypted(u8* out, std::size_t len) const {
    std::memset(out, 0, len);
    std::memcpy(out, d_.data(), std::min(len, party_ ? kParty : kStored));
}

void Pokemon::toEncrypted(u8* out, std::size_t len) const {
    Pokemon copy = *this;
    copy.refreshChecksum();
    u8 buf[kParty] = {};
    std::memcpy(buf, copy.d_.data(), kParty);
    const std::size_t n = len >= kParty ? kParty : kStored;
    encryptEntity(buf, n, kLayoutPk6);
    std::memcpy(out, buf, n);
}

bool Pokemon::checksumValid() const {
    return rd16(&d_[6]) == entityChecksum(d_.data(), kLayoutPk6);
}

void Pokemon::refreshChecksum() { wr16(&d_[6], entityChecksum(d_.data(), kLayoutPk6)); }

int Pokemon::evTotal() const {
    int t = 0;
    for (int s = 0; s < StatCount; ++s) t += ev(s);
    return t;
}

bool Pokemon::shiny() const {
    const u32 p = pid();
    return static_cast<u16>(tid() ^ sid() ^ (p >> 16) ^ p) < 16;
}

void Pokemon::setShiny(bool on) {
    if (on == shiny()) return;
    const u16 low = static_cast<u16>(pid());
    u16 high = static_cast<u16>(tid() ^ sid() ^ low);  // xor == 0: shiny
    if (!on) high = static_cast<u16>(high ^ 0x1000);   // xor == 0x1000: not shiny
    wr32(&d_[0x18], (static_cast<u32>(high) << 16) | low);
}

void Pokemon::setEv(int s, int v) {
    const int others = evTotal() - ev(s);
    d_[0x1E + s] = static_cast<u8>(std::clamp(v, 0, std::max(0, std::min(252, 510 - others))));
}

void Pokemon::setIv(int s, int v) {
    const u32 mask = 31u << (5 * s);
    const u32 bits = static_cast<u32>(std::clamp(v, 0, 31)) << (5 * s);
    wr32(&d_[0x74], (rd32(&d_[0x74]) & ~mask) | bits);
}

void Pokemon::setMove(int i, u16 id) {
    wr16(&d_[0x5A + 2 * i], id);
    d_[0x66 + i] = 0;
    // TODO(data): look up the move's base PP; 5 is a safe floor until then.
    d_[0x62 + i] = id ? 5 : 0;
}

void Pokemon::setMetLevel(int v) {
    d_[0xDD] = static_cast<u8>((d_[0xDD] & 0x80) | std::clamp(v, 0, 100));
}

void Pokemon::setPartyStats(const u16 stats[StatCount]) {
    if (!party_) return;
    const u16 curr = rd16(&d_[0xF0]);
    wr16(&d_[0xF0], std::min(curr, stats[HP]));
    for (int s = 0; s < StatCount; ++s) wr16(&d_[0xF2 + 2 * s], stats[s]);
}

const char* natureName(u8 n) {
    static const char* names[25] = {
        "Hardy", "Lonely", "Brave", "Adamant", "Naughty", "Bold",   "Docile",  "Relaxed", "Impish",
        "Lax",   "Timid",  "Hasty", "Serious", "Jolly",   "Naive",  "Modest",  "Mild",    "Quiet",
        "Bashful", "Rash", "Calm",  "Gentle",  "Sassy",   "Careful", "Quirky"};
    return n < 25 ? names[n] : "Invalid";
}

const char* statName(int s) {
    static const char* names[StatCount] = {"HP", "Attack", "Defense", "Speed", "Sp. Atk", "Sp. Def"};
    return (s >= 0 && s < StatCount) ? names[s] : "?";
}

}  // namespace core
