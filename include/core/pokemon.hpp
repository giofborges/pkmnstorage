// Decrypted PK6 / PK7 entity (identical size and, for the fields used here,
// identical offsets). Offsets follow community documentation (PKHeX,
// Project Pokemon).
#pragma once
#include <array>
#include <string>

#include "core/bytes.hpp"

namespace core {

// Storage format tag. The numeric values are persisted in bank files.
enum class PkFormat : u8 { None = 0, PK1 = 1, PK2 = 2, PK3 = 3, PK4 = 4, PK5 = 5, PK6 = 6, PK7 = 7, PK8 = 8 };
const char* formatName(PkFormat f);

constexpr std::size_t kStored = 232;
constexpr std::size_t kParty = 260;

// Stat order as stored in the entity.
enum Stat { HP = 0, Atk, Def, Spe, SpA, SpD, StatCount };

class Pokemon {
public:
    Pokemon() = default;

    // len is 232 (box) or 260 (party).
    static Pokemon fromEncrypted(PkFormat f, const u8* data, std::size_t len);
    static Pokemon fromDecrypted(PkFormat f, const u8* data, std::size_t len);
    // Recomputes the checksum, then writes `len` encrypted bytes.
    void toEncrypted(u8* out, std::size_t len) const;
    void toDecrypted(u8* out, std::size_t len) const;

    PkFormat format() const { return format_; }
    bool empty() const { return format_ == PkFormat::None || species() == 0; }
    bool hasPartyData() const { return party_; }
    bool checksumValid() const;
    void refreshChecksum();

    u32 encryptionConstant() const { return rd32(&d_[0x00]); }
    u16 species() const { return rd16(&d_[0x08]); }
    u16 heldItem() const { return rd16(&d_[0x0A]); }
    u16 tid() const { return rd16(&d_[0x0C]); }
    u16 sid() const { return rd16(&d_[0x0E]); }
    u32 exp() const { return rd32(&d_[0x10]); }
    u8 ability() const { return d_[0x14]; }
    u32 pid() const { return rd32(&d_[0x18]); }
    u8 nature() const { return d_[0x1C]; }
    bool fatefulEncounter() const { return d_[0x1D] & 1; }
    u8 gender() const { return (d_[0x1D] >> 1) & 3; }
    u8 form() const { return d_[0x1D] >> 3; }
    u8 ev(int s) const { return d_[0x1E + s]; }
    int evTotal() const;
    u8 pokerus() const { return d_[0x2B]; }
    std::string nickname() const { return utf16ToUtf8(&d_[0x40], 13); }
    u16 move(int i) const { return rd16(&d_[0x5A + 2 * i]); }
    u8 pp(int i) const { return d_[0x62 + i]; }
    u8 ppUps(int i) const { return d_[0x66 + i]; }
    u16 relearnMove(int i) const { return rd16(&d_[0x6A + 2 * i]); }
    u8 iv(int s) const { return (rd32(&d_[0x74]) >> (5 * s)) & 31; }
    bool isEgg() const { return (rd32(&d_[0x74]) >> 30) & 1; }
    bool isNicknamed() const { return (rd32(&d_[0x74]) >> 31) & 1; }
    std::string otName() const { return utf16ToUtf8(&d_[0xB0], 13); }
    u8 metYear() const { return d_[0xD4]; }  // years since 2000
    u8 metMonth() const { return d_[0xD5]; }
    u8 metDay() const { return d_[0xD6]; }
    u16 eggLocation() const { return rd16(&d_[0xD8]); }
    u16 metLocation() const { return rd16(&d_[0xDA]); }
    u8 ball() const { return d_[0xDC]; }
    u8 metLevel() const { return d_[0xDD] & 0x7F; }
    u8 originGame() const { return d_[0xDF]; }
    u8 partyLevel() const { return d_[0xEC]; }
    u16 partyStat(int s) const { return rd16(&d_[0xF2 + 2 * s]); }

    bool shiny() const;
    // Rewrites the PID's upper half. Nature is stored separately in Gen 6/7.
    void setShiny(bool on);

    void setHeldItem(u16 v) { wr16(&d_[0x0A], v); }
    void setExp(u32 v) { wr32(&d_[0x10], v); }
    void setNature(u8 v) { d_[0x1C] = static_cast<u8>(v % 25); }
    void setEv(int s, int v);  // clamps to 252 and a 510 total
    void setIv(int s, int v);  // clamps to 0..31
    void setPokerus(u8 v) { d_[0x2B] = v; }
    void setMove(int i, u16 id);  // resets PP ups for that slot
    void setPp(int i, u8 v) { d_[0x62 + i] = v; }
    void setPpUps(int i, u8 v) { d_[0x66 + i] = v > 3 ? 3 : v; }
    void setMetLocation(u16 v) { wr16(&d_[0xDA], v); }
    void setMetLevel(int v);
    void setBall(u8 v) { d_[0xDC] = v; }
    void setMetDate(u8 y, u8 m, u8 day) { d_[0xD4] = y; d_[0xD5] = m; d_[0xD6] = day; }
    void setPartyLevel(u8 v) { d_[0xEC] = v; }
    void setPartyStats(const u16 stats[StatCount]);  // [HP] is max HP

private:
    PkFormat format_ = PkFormat::None;
    bool party_ = false;
    std::array<u8, kParty> d_{};
};

const char* natureName(u8 nature);
const char* statName(int s);

}  // namespace core
