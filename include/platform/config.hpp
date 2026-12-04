#pragma once
#include <string>
#include <utility>
#include <vector>

#include "core/games.hpp"

namespace platform {

struct Config {
    bool darkTheme = false;
    std::string updateUrl;  // empty: no network access at all
    std::vector<std::string> extraSaves;               // save=sdmc:/path
    std::vector<std::pair<core::u64, int>> extraTitles;  // vc=<titleid hex>,<generation 1|2>

    void load();
    bool store() const;
};

}  // namespace platform
