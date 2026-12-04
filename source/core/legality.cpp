#include "core/legality.hpp"

#include <algorithm>

namespace core {
namespace {

using Out = std::vector<Issue>;
void bad(Out& o, const char* f, const std::string& t) { o.push_back({Severity::Illegal, f, t}); }
void warn(Out& o, const char* f, const std::string& t) { o.push_back({Severity::Warning, f, t}); }

void ruleIdentity(const Pokemon& p, const Limits& l, const GameData&, Out& o) {
    if (!p.checksumValid()) bad(o, "Data", "Entity checksum is wrong.");
    if (p.species() > l.species) bad(o, "Species", "Species does not exist in this game.");
    if (p.nature() > 24) bad(o, "Nature", "Nature value is out of range.");
    if (p.ability() == 0 || p.ability() > l.ability) bad(o, "Ability", "Ability is out of range.");
    if (p.heldItem() > l.item) bad(o, "Item", "Held item does not exist in this game.");
    if (p.ball() == 0 || p.ball() > l.ball) bad(o, "Ball", "Ball is not valid.");
    if (p.otName().empty()) bad(o, "Trainer", "Original Trainer name is empty.");
}

void ruleStats(const Pokemon& p, const Limits&, const GameData& d, Out& o) {
    for (int s = 0; s < StatCount; ++s)
        if (p.ev(s) > 252) bad(o, "EVs", std::string(statName(s)) + " EV is above 252.");
    if (p.evTotal() > 510) bad(o, "EVs", "EV total is above 510.");
    int perfect = 0;
    for (int s = 0; s < StatCount; ++s) perfect += p.iv(s) == 31;
    if (perfect == StatCount) warn(o, "IVs", "All six IVs are 31: possible, but rare.");
    const int level = d.levelFor(p.species(), p.exp());
    if (!level) {
        warn(o, "Level", "Level not checked: species data is not installed.");
    } else {
        if (p.metLevel() > level) bad(o, "Met", "Met level is higher than current level.");
        if (p.hasPartyData() && p.partyLevel() != level) warn(o, "Level", "Party level disagrees with EXP.");
    }
    if (p.metLevel() > 100) bad(o, "Met", "Met level is above 100.");
}

void ruleMoves(const Pokemon& p, const Limits& l, const GameData&, Out& o) {
    if (p.move(0) == 0) bad(o, "Moves", "The first move slot is empty.");
    bool gap = false;
    for (int i = 0; i < 4; ++i) {
        const u16 m = p.move(i);
        if (!m) {
            gap = true;
            continue;
        }
        if (gap) bad(o, "Moves", "There is an empty slot before a move.");
        if (m > l.move) bad(o, "Moves", "A move does not exist in this game.");
        if (p.ppUps(i) > 3) bad(o, "Moves", "A move has more than 3 PP Ups.");
        for (int j = 0; j < i; ++j)
            if (p.move(j) == m) bad(o, "Moves", "The same move appears twice.");
    }
    // TODO(tables): learnset validation per species, form and origin game.
}

void ruleOrigin(const Pokemon& p, const Limits&, const GameData&, Out& o) {
    const u8 s = static_cast<u8>(p.pokerus() >> 4), days = p.pokerus() & 0xF;
    if (s == 0 && days != 0) bad(o, "Pokerus", "Pokerus has days but no strain.");
    if (days > (s % 4) + 1) bad(o, "Pokerus", "Pokerus days exceed the strain's maximum.");
    if (p.isEgg() && p.eggLocation() == 0) bad(o, "Egg", "Egg has no egg location.");
    if (!p.isEgg()) {
        if (p.metMonth() < 1 || p.metMonth() > 12 || p.metDay() < 1 || p.metDay() > 31)
            warn(o, "Met", "Met date is not a calendar date.");
        if (p.metLocation() == 0) warn(o, "Met", "Met location is empty.");
    }
    if (p.fatefulEncounter())
        // TODO(tables): match against the event database, including shiny locks.
        warn(o, "Event", "Event Pokemon: not compared with an event database.");
}

const LegalityRule kRules[] = {ruleIdentity, ruleStats, ruleMoves, ruleOrigin};

}  // namespace

bool LegalityReport::illegal() const {
    return std::any_of(issues.begin(), issues.end(), [](const Issue& i) { return i.severity == Severity::Illegal; });
}
bool LegalityReport::warned() const { return !issues.empty(); }

LegalityReport checkLegality(const Pokemon& p, const Limits& limits, const GameData& data) {
    LegalityReport r;
    if (p.empty()) return r;
    for (LegalityRule rule : kRules) rule(p, limits, data, r.issues);
    std::stable_sort(r.issues.begin(), r.issues.end(),
                     [](const Issue& a, const Issue& b) { return a.severity > b.severity; });
    return r;
}

}  // namespace core
