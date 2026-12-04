// Optional species/name data loaded at runtime from romfs/data (or the SD card).
// Nothing copyrighted ships with the source; tools/gen_data.mjs builds these
// files from CSVs you supply. Every consumer must cope with "not loaded".
#pragma once
#include <string>
#include <vector>

#include "core/bytes.hpp"
#include "core/pokemon.hpp"

namespace core {

struct Species {
    u8 base[StatCount];
    u8 growth;  // 1 slow, 2 medium, 3 fast, 4 medium-slow, 5 erratic, 6 fluctuating
};

class GameData {
public:
    // personal.bin: 8 bytes per species id (6 base stats, growth, reserved).
    void loadPersonal(const Bytes& raw);
    // Newline separated, line N is id N.
    static std::vector<std::string> splitLines(const Bytes& raw);

    std::vector<std::string> speciesNames, moveNames, itemNames;

    const Species* species(u16 id) const;
    std::string speciesName(u16 id) const;
    std::string moveName(u16 id) const;
    std::string itemName(u16 id) const;

    // 0 when growth data is unavailable.
    int levelFor(u16 species, u32 exp) const;
    bool expForLevel(u16 species, int level, u32& out) const;
    // False when base stats are unavailable.
    bool computeStats(const Pokemon& p, int level, u16 out[StatCount]) const;

private:
    std::vector<Species> personal_;
};

u32 experienceAt(u8 growth, int level);

}  // namespace core
