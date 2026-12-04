#include "platform/config.hpp"

#include <cstdio>
#include <cstdlib>

#include "core/gamedata.hpp"
#include "platform/fsutil.hpp"
#include "platform/paths.hpp"

namespace platform {

void Config::load() {
    core::Bytes raw;
    if (!fsutil::readFile(paths::kConfig, raw, 64 * 1024)) return;
    for (const std::string& line : core::GameData::splitLines(raw)) {
        const std::size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == "theme") {
            darkTheme = value == "dark";
        } else if (key == "update_url") {
            updateUrl = value;
        } else if (key == "save" && !value.empty()) {
            extraSaves.push_back(value);
        } else if (key == "vc") {
            const std::size_t comma = value.find(',');
            if (comma == std::string::npos) continue;
            const core::u64 id = std::strtoull(value.c_str(), nullptr, 16);
            const int gen = std::atoi(value.c_str() + comma + 1);
            if (id && (gen == 1 || gen == 2)) extraTitles.emplace_back(id, gen);
        }
    }
}

bool Config::store() const {
    std::string s = "# PKSM-inspired settings\n";
    s += std::string("theme=") + (darkTheme ? "dark" : "light") + "\n";
    s += "update_url=" + updateUrl + "\n";
    for (const auto& p : extraSaves) s += "save=" + p + "\n";
    for (const auto& t : extraTitles) {
        char buf[48];
        std::snprintf(buf, sizeof buf, "vc=%016llX,%d\n", static_cast<unsigned long long>(t.first), t.second);
        s += buf;
    }
    return fsutil::writeAtomic(paths::kConfig, core::Bytes(s.begin(), s.end()));
}

}  // namespace platform
