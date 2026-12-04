// FSUSER archive access: title save data and ExtData.
#pragma once
#include <3ds.h>

#include <string>

#include "core/bytes.hpp"

namespace platform {

class Archive {
public:
    Archive() = default;
    ~Archive() { close(); }
    Archive(const Archive&) = delete;
    Archive& operator=(const Archive&) = delete;

    Result openSave(FS_MediaType media, u64 titleId);
    Result openExtData(u32 extdataId);
    void close();
    bool isOpen() const { return open_; }

    bool read(const char* path, core::Bytes& out) const;
    // Overwrites an existing file of the same size, then commits.
    bool writeExisting(const char* path, const core::Bytes& data) const;
    bool commit() const;
    // Recursively copies the archive to an SD directory. False on any failure.
    bool exportTo(const std::string& sdDir) const;

private:
    bool exportDir(const std::u16string& dir, const std::string& sdDir, int depth) const;
    FS_Archive archive_ = 0;
    bool open_ = false;
};

// Clears the anti-rollback "secure value" of a digital title after a save
// write; without this some games reject the modified save.
Result deleteSecureValue(u64 titleId);

}  // namespace platform
