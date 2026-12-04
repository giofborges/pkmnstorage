// Catalogue of supported titles, Generations 1-8.
#pragma once
#include "core/bytes.hpp"
#include "core/pokemon.hpp"

namespace core {

enum class GameId : u8 {
    Unknown, Gen1VC, Gen2VC, Gen3, Gen4DS, Gen5DS,
    X, Y, OmegaRuby, AlphaSapphire,
    Sun, Moon, UltraSun, UltraMoon,
    SwordShield
};

struct GameInfo {
    GameId id;
    const char* name;
    u8 generation;
    PkFormat format;
    const char* saveFile;  // path inside the save archive
};

struct TitleEntry {
    u64 titleId;
    GameId id;
    const char* name;  // regional / version name shown in the picker
    u32 extdataId;     // 0 when the title has none
};

const GameInfo& gameInfo(GameId id);
const TitleEntry* findTitle(u64 titleId);
// Nintendo DS cartridges are identified by the 3 letter game code prefix.
GameId gameFromDsCode(const char* code);

}  // namespace core
