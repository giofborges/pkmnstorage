// Structural rule checks. This is NOT a full legality analysis (encounter
// tables, learnsets, PID/IV correlation, HOME rules). A clean report means
// "no problems found by these checks", and the UI words it that way.
#pragma once
#include <string>
#include <vector>

#include "core/gamedata.hpp"
#include "core/save.hpp"

namespace core {

enum class Severity { Warning, Illegal };

struct Issue {
    Severity severity;
    const char* field;
    std::string text;
};

struct LegalityReport {
    std::vector<Issue> issues;
    bool illegal() const;
    bool warned() const;
};

// Extension point for game specific rules (learnsets, encounters, shiny locks).
using LegalityRule = void (*)(const Pokemon&, const Limits&, const GameData&, std::vector<Issue>&);

LegalityReport checkLegality(const Pokemon& p, const Limits& limits, const GameData& data);

}  // namespace core
