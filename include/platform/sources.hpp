// Where saves come from: installed titles, game cards, Checkpoint backups and
// loose files.
#pragma once
#include <3ds.h>

#include <string>
#include <vector>

#include "core/games.hpp"
#include "platform/config.hpp"

namespace platform {

enum class Origin { Cartridge, SdTitle, Checkpoint, File };

struct TitleInfo {
    u64 titleId = 0;
    FS_MediaType media = MEDIATYPE_SD;
    core::GameId game = core::GameId::Unknown;
    std::string name;
    u32 extdataId = 0;
    bool dsCard = false;
};

struct SaveSource {
    Origin origin = Origin::File;
    core::GameId hint = core::GameId::Unknown;
    std::string label;  // shown in the header, e.g. "Active save"
    std::string title;  // game name
    std::string path;   // SD path for Checkpoint / File
    TitleInfo info;     // valid for Cartridge / SdTitle
    bool isTitleSave() const { return origin == Origin::Cartridge || origin == Origin::SdTitle; }
};

const char* originBadge(Origin o);

// Cartridge first, then installed SD titles. Requires amInit().
std::vector<TitleInfo> scanTitles(const Config& cfg, std::string& warning);

// The active save followed by this title's Checkpoint backups.
std::vector<SaveSource> sourcesFor(const TitleInfo& t);
// Configured paths, the extra/ folder, and every Checkpoint backup (including
// anything received over the network by Checkpoint tools).
std::vector<SaveSource> discoverExtraSaves(const Config& cfg);

}  // namespace platform
