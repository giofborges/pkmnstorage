#include "platform/sources.hpp"

#include <cstdio>

#include "platform/fsutil.hpp"
#include "platform/paths.hpp"

namespace platform {
namespace {

bool matchTitle(u64 id, const Config& cfg, TitleInfo& out) {
    out.titleId = id;
    if (const core::TitleEntry* e = core::findTitle(id)) {
        out.game = e->id;
        out.name = e->name;
        out.extdataId = e->extdataId;
        return true;
    }
    for (const auto& t : cfg.extraTitles) {
        if (t.first != id) continue;
        out.game = t.second == 1 ? core::GameId::Gen1VC : core::GameId::Gen2VC;
        out.name = core::gameInfo(out.game).name;
        return true;
    }
    return false;
}

void scanCartridge(const Config& cfg, std::vector<TitleInfo>& out) {
    bool inserted = false;
    if (R_FAILED(FSUSER_CardSlotIsInserted(&inserted)) || !inserted) return;
    FS_CardType type = CARD_CTR;
    if (R_FAILED(FSUSER_GetCardType(&type))) return;
    if (type == CARD_CTR) {
        u64 id = 0;
        u32 read = 0;
        TitleInfo t;
        t.media = MEDIATYPE_GAME_CARD;
        if (R_SUCCEEDED(AM_GetTitleList(&read, MEDIATYPE_GAME_CARD, 1, &id)) && read == 1 && matchTitle(id, cfg, t))
            out.push_back(t);
        return;
    }
    u8 header[0x3B4] = {};
    if (R_FAILED(FSUSER_GetLegacyRomHeader(MEDIATYPE_GAME_CARD, 0, header))) return;
    const core::GameId game = core::gameFromDsCode(reinterpret_cast<const char*>(header + 12));
    if (game == core::GameId::Unknown) return;
    TitleInfo t;
    t.media = MEDIATYPE_GAME_CARD;
    t.game = game;
    t.name = core::gameInfo(game).name;
    t.dsCard = true;
    out.push_back(t);
}

// Checkpoint names title folders "0x<unique id, 5 hex> <name>".
std::string checkpointFolder(u64 titleId) {
    char prefix[16];
    std::snprintf(prefix, sizeof prefix, "0x%05X",
                  static_cast<unsigned>((static_cast<u32>(titleId) >> 8)));
    for (const auto& e : fsutil::list(paths::kCheckpoint))
        if (e.isDir && e.name.rfind(prefix, 0) == 0) return std::string(paths::kCheckpoint) + "/" + e.name;
    return "";
}

void addBackups(const std::string& titleDir, const std::string& title, core::GameId hint,
                std::vector<SaveSource>& out) {
    const char* file = core::gameInfo(hint).saveFile;
    for (const auto& e : fsutil::list(titleDir)) {
        if (!e.isDir) continue;
        const std::string base = titleDir + "/" + e.name + "/";
        std::string path = base + file;
        if (hint == core::GameId::Unknown && !fsutil::exists(path)) path = base + "sav.dat";
        if (!fsutil::exists(path)) continue;
        SaveSource s;
        s.origin = Origin::Checkpoint;
        s.hint = hint;
        s.title = title;
        s.label = e.name;
        s.path = path;
        out.push_back(s);
    }
}

SaveSource looseFile(const std::string& path) {
    SaveSource s;
    s.origin = Origin::File;
    s.path = path;
    const std::size_t slash = path.find_last_of('/');
    s.title = slash == std::string::npos ? path : path.substr(slash + 1);
    s.label = "File";
    return s;
}

}  // namespace

const char* originBadge(Origin o) {
    switch (o) {
        case Origin::Cartridge: return "CARD";
        case Origin::SdTitle: return "SD";
        case Origin::Checkpoint: return "BACKUP";
        case Origin::File: return "FILE";
    }
    return "";
}

std::vector<TitleInfo> scanTitles(const Config& cfg, std::string& warning) {
    std::vector<TitleInfo> out;
    scanCartridge(cfg, out);
    u32 count = 0;
    if (R_FAILED(AM_GetTitleCount(MEDIATYPE_SD, &count))) {
        warning = "Installed titles could not be listed. Press Y for backups and files.";
        return out;
    }
    std::vector<u64> ids(count);
    u32 read = 0;
    if (count && R_FAILED(AM_GetTitleList(&read, MEDIATYPE_SD, count, ids.data()))) {
        warning = "Installed titles could not be read.";
        return out;
    }
    for (u32 i = 0; i < read; ++i) {
        TitleInfo t;
        t.media = MEDIATYPE_SD;
        if (matchTitle(ids[i], cfg, t)) out.push_back(t);
    }
    return out;
}

std::vector<SaveSource> sourcesFor(const TitleInfo& t) {
    std::vector<SaveSource> out;
    SaveSource active;
    active.origin = t.media == MEDIATYPE_GAME_CARD ? Origin::Cartridge : Origin::SdTitle;
    active.hint = t.game;
    active.title = t.name;
    active.label = "Active save";
    active.info = t;
    out.push_back(active);
    if (t.dsCard) return out;
    const std::string dir = checkpointFolder(t.titleId);
    if (!dir.empty()) addBackups(dir, t.name, t.game, out);
    return out;
}

std::vector<SaveSource> discoverExtraSaves(const Config& cfg) {
    std::vector<SaveSource> out;
    for (const auto& p : cfg.extraSaves)
        if (fsutil::exists(p)) out.push_back(looseFile(p));
    for (const auto& e : fsutil::list(paths::kExtra))
        if (!e.isDir) out.push_back(looseFile(std::string(paths::kExtra) + "/" + e.name));
    for (const auto& e : fsutil::list(paths::kCheckpoint)) {
        if (!e.isDir) continue;
        core::GameId hint = core::GameId::Unknown;
        unsigned unique = 0;
        if (std::sscanf(e.name.c_str(), "0x%x", &unique) == 1) {
            const u64 id = 0x0004000000000000ULL | (static_cast<u64>(unique) << 8);
            if (const core::TitleEntry* t = core::findTitle(id)) hint = t->id;
        }
        // Only Pokemon folders are interesting here.
        if (hint == core::GameId::Unknown && e.name.find("Pok") == std::string::npos) continue;
        addBackups(std::string(paths::kCheckpoint) + "/" + e.name, e.name, hint, out);
    }
    return out;
}

}  // namespace platform
