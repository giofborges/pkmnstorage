#include "core/gamedata.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace core {

void GameData::loadPersonal(const Bytes& raw) {
    personal_.clear();
    for (std::size_t o = 0; o + 8 <= raw.size(); o += 8) {
        Species s{};
        std::memcpy(s.base, &raw[o], StatCount);
        s.growth = raw[o + 6];
        personal_.push_back(s);
    }
}

std::vector<std::string> GameData::splitLines(const Bytes& raw) {
    std::vector<std::string> out;
    std::string cur;
    for (u8 c : raw) {
        if (c == '\n') {
            out.push_back(cur);
            cur.clear();
        } else if (c != '\r') {
            cur += static_cast<char>(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

const Species* GameData::species(u16 id) const {
    if (id == 0 || id >= personal_.size() || personal_[id].growth == 0) return nullptr;
    return &personal_[id];
}

static std::string named(const std::vector<std::string>& v, u16 id, const char* kind) {
    if (id < v.size() && !v[id].empty()) return v[id];
    char buf[24];
    std::snprintf(buf, sizeof buf, "%s #%u", kind, static_cast<unsigned>(id));
    return buf;
}

std::string GameData::speciesName(u16 id) const { return named(speciesNames, id, "Species"); }
std::string GameData::moveName(u16 id) const { return id ? named(moveNames, id, "Move") : "-"; }
std::string GameData::itemName(u16 id) const { return id ? named(itemNames, id, "Item") : "None"; }

u32 experienceAt(u8 growth, int level) {
    if (level <= 1) return 0;
    const long long n = std::min(level, 100);
    const long long c = n * n * n;
    long long e = c;
    switch (growth) {
        case 1: e = 5 * c / 4; break;
        case 2: e = c; break;
        case 3: e = 4 * c / 5; break;
        case 4: e = 6 * c / 5 - 15 * n * n + 100 * n - 140; break;
        case 5:
            if (n < 50) e = c * (100 - n) / 50;
            else if (n < 68) e = c * (150 - n) / 100;
            else if (n < 98) e = c * ((1911 - 10 * n) / 3) / 500;
            else e = c * (160 - n) / 100;
            break;
        case 6:
            if (n < 15) e = c * ((n + 1) / 3 + 24) / 50;
            else if (n < 36) e = c * (n + 14) / 50;
            else e = c * (n / 2 + 32) / 50;
            break;
        default: break;
    }
    return static_cast<u32>(std::max(e, 0LL));
}

int GameData::levelFor(u16 id, u32 exp) const {
    const Species* s = species(id);
    if (!s) return 0;
    int level = 1;
    while (level < 100 && experienceAt(s->growth, level + 1) <= exp) ++level;
    return level;
}

bool GameData::expForLevel(u16 id, int level, u32& out) const {
    const Species* s = species(id);
    if (!s) return false;
    out = experienceAt(s->growth, level);
    return true;
}

bool GameData::computeStats(const Pokemon& p, int level, u16 out[StatCount]) const {
    // TODO(data): personal.bin has base form stats only; add per-form entries.
    const Species* s = species(p.species());
    if (!s || level < 1 || p.form() != 0) return false;
    for (int i = 0; i < StatCount; ++i) {
        const int core = (2 * s->base[i] + p.iv(i) + p.ev(i) / 4) * level / 100;
        if (i == HP) {
            out[i] = static_cast<u16>(s->base[HP] == 1 ? 1 : core + level + 10);
            continue;
        }
        int v = core + 5;
        // Nature index: boosted = n / 5, lowered = n % 5, over Atk Def Spe SpA SpD.
        const int up = p.nature() / 5 + 1, down = p.nature() % 5 + 1;
        if (up != down) {
            if (i == up) v = v * 110 / 100;
            if (i == down) v = v * 90 / 100;
        }
        out[i] = static_cast<u16>(v);
    }
    return true;
}

}  // namespace core
