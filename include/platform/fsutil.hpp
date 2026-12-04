// SD card helpers on top of stdio/dirent.
#pragma once
#include <string>
#include <vector>

#include "core/bytes.hpp"

namespace fsutil {

struct Entry {
    std::string name;
    bool isDir;
};

bool exists(const std::string& path);
bool makeDirs(const std::string& path);
bool readFile(const std::string& path, core::Bytes& out, std::size_t maxSize = 4 * 1024 * 1024);
// Plain write followed by a read-back comparison.
bool writeVerified(const std::string& path, const core::Bytes& data);
// Writes path.tmp, verifies it, keeps path.old until the rename succeeds.
bool writeAtomic(const std::string& path, const core::Bytes& data);
bool replaceFile(const std::string& from, const std::string& to);
std::vector<Entry> list(const std::string& dir);  // sorted, empty if missing
std::string timestamp();                          // 20261204-153000

}  // namespace fsutil
