#include "platform/fsutil.hpp"

#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <ctime>

namespace fsutil {

bool exists(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0;
}

bool makeDirs(const std::string& path) {
    // Skip the "sdmc:/" device prefix, then create one level at a time.
    std::size_t pos = path.find(":/");
    pos = pos == std::string::npos ? 0 : pos + 2;
    while (true) {
        pos = path.find('/', pos + 1);
        const std::string part = path.substr(0, pos);
        if (mkdir(part.c_str(), 0777) != 0 && errno != EEXIST) return false;
        if (pos == std::string::npos) return true;
    }
}

bool readFile(const std::string& path, core::Bytes& out, std::size_t maxSize) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    bool ok = size >= 0 && static_cast<std::size_t>(size) <= maxSize;
    if (ok) {
        out.resize(static_cast<std::size_t>(size));
        ok = size == 0 || std::fread(out.data(), 1, out.size(), f) == out.size();
    }
    std::fclose(f);
    return ok;
}

bool writeVerified(const std::string& path, const core::Bytes& data) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = data.empty() || std::fwrite(data.data(), 1, data.size(), f) == data.size();
    ok = (std::fclose(f) == 0) && ok;
    core::Bytes back;
    return ok && readFile(path, back, data.size()) && back == data;
}

bool replaceFile(const std::string& from, const std::string& to) {
    // FAT rename does not overwrite, so park the old file first.
    const std::string old = to + ".old";
    std::remove(old.c_str());
    const bool had = exists(to);
    if (had && std::rename(to.c_str(), old.c_str()) != 0) return false;
    if (std::rename(from.c_str(), to.c_str()) != 0) {
        if (had) std::rename(old.c_str(), to.c_str());
        return false;
    }
    if (had) std::remove(old.c_str());
    return true;
}

bool writeAtomic(const std::string& path, const core::Bytes& data) {
    const std::string tmp = path + ".tmp";
    if (!writeVerified(tmp, data)) {
        std::remove(tmp.c_str());
        return false;
    }
    return replaceFile(tmp, path);
}

std::vector<Entry> list(const std::string& dir) {
    std::vector<Entry> out;
    DIR* d = opendir(dir.c_str());
    if (!d) return out;
    while (dirent* e = readdir(d)) {
        const std::string n = e->d_name;
        if (n == "." || n == "..") continue;
        struct stat st;
        const bool isDir = stat((dir + "/" + n).c_str(), &st) == 0 && S_ISDIR(st.st_mode);
        out.push_back({n, isDir});
    }
    closedir(d);
    std::sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return a.name < b.name; });
    return out;
}

std::string timestamp() {
    const std::time_t now = std::time(nullptr);
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y%m%d-%H%M%S", std::localtime(&now));
    return buf;
}

}  // namespace fsutil
