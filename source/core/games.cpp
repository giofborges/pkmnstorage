#include "core/games.hpp"

#include <cstring>

namespace core {
namespace {

const GameInfo kGames[] = {
    {GameId::Unknown, "Unknown", 0, PkFormat::None, "main"},
    {GameId::Gen1VC, "Red / Blue / Yellow", 1, PkFormat::PK1, "sav.dat"},
    {GameId::Gen2VC, "Gold / Silver / Crystal", 2, PkFormat::PK2, "sav.dat"},
    {GameId::Gen3, "Ruby / Sapphire / Emerald / FRLG", 3, PkFormat::PK3, "save.sav"},
    {GameId::Gen4DS, "Diamond / Pearl / Platinum / HGSS", 4, PkFormat::PK4, "save.sav"},
    {GameId::Gen5DS, "Black / White / B2W2", 5, PkFormat::PK5, "save.sav"},
    {GameId::X, "Pokemon X", 6, PkFormat::PK6, "main"},
    {GameId::Y, "Pokemon Y", 6, PkFormat::PK6, "main"},
    {GameId::OmegaRuby, "Omega Ruby", 6, PkFormat::PK6, "main"},
    {GameId::AlphaSapphire, "Alpha Sapphire", 6, PkFormat::PK6, "main"},
    {GameId::Sun, "Pokemon Sun", 7, PkFormat::PK7, "main"},
    {GameId::Moon, "Pokemon Moon", 7, PkFormat::PK7, "main"},
    {GameId::UltraSun, "Ultra Sun", 7, PkFormat::PK7, "main"},
    {GameId::UltraMoon, "Ultra Moon", 7, PkFormat::PK7, "main"},
    {GameId::SwordShield, "Sword / Shield", 8, PkFormat::PK8, "main"},
};

// TODO(verify): Virtual Console ids differ per region and language. Only the
// English releases are listed; add others in config.ini (vc= lines).
const TitleEntry kTitles[] = {
    {0x0004000000055D00ULL, GameId::X, "Pokemon X", 0x055D},
    {0x0004000000055E00ULL, GameId::Y, "Pokemon Y", 0x055D},
    {0x000400000011C400ULL, GameId::OmegaRuby, "Omega Ruby", 0x11C5},
    {0x000400000011C500ULL, GameId::AlphaSapphire, "Alpha Sapphire", 0x11C5},
    {0x0004000000164800ULL, GameId::Sun, "Pokemon Sun", 0x1648},
    {0x0004000000175E00ULL, GameId::Moon, "Pokemon Moon", 0x1648},
    {0x00040000001B5000ULL, GameId::UltraSun, "Ultra Sun", 0x1B50},
    {0x00040000001B5100ULL, GameId::UltraMoon, "Ultra Moon", 0x1B50},
    {0x0004000000171000ULL, GameId::Gen1VC, "Red (VC)", 0},
    {0x0004000000171100ULL, GameId::Gen1VC, "Blue (VC)", 0},
    {0x0004000000171200ULL, GameId::Gen1VC, "Yellow (VC)", 0},
    {0x0004000000172600ULL, GameId::Gen2VC, "Gold (VC)", 0},
    {0x0004000000172700ULL, GameId::Gen2VC, "Silver (VC)", 0},
    {0x0004000000172800ULL, GameId::Gen2VC, "Crystal (VC)", 0},
};

}  // namespace

const GameInfo& gameInfo(GameId id) {
    for (const auto& g : kGames)
        if (g.id == id) return g;
    return kGames[0];
}

const TitleEntry* findTitle(u64 titleId) {
    for (const auto& t : kTitles)
        if (t.titleId == titleId) return &t;
    return nullptr;
}

GameId gameFromDsCode(const char* c) {
    static const char* gen4[] = {"ADA", "APA", "CPU", "IPK", "IPG"};
    static const char* gen5[] = {"IRB", "IRA", "IRE", "IRD"};
    for (const char* k : gen4)
        if (!std::strncmp(c, k, 3)) return GameId::Gen4DS;
    for (const char* k : gen5)
        if (!std::strncmp(c, k, 3)) return GameId::Gen5DS;
    return GameId::Unknown;
}

}  // namespace core
