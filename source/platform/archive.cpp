#include "platform/archive.hpp"

#include <vector>

#include "platform/fsutil.hpp"

namespace platform {
namespace {

constexpr u64 kMaxFile = 8 * 1024 * 1024;

bool readHandle(Handle h, core::Bytes& out) {
    u64 size = 0;
    if (R_FAILED(FSFILE_GetSize(h, &size)) || size > kMaxFile) return false;
    out.resize(static_cast<std::size_t>(size));
    u32 got = 0;
    if (size == 0) return true;
    return R_SUCCEEDED(FSFILE_Read(h, &got, 0, out.data(), static_cast<u32>(size))) && got == size;
}

std::string toUtf8(const u16* s) {
    uint8_t buf[0x106 * 3 + 1] = {};
    const ssize_t n = utf16_to_utf8(buf, s, sizeof(buf) - 1);
    return n > 0 ? std::string(reinterpret_cast<char*>(buf), static_cast<std::size_t>(n)) : std::string();
}

}  // namespace

Result Archive::openSave(FS_MediaType media, u64 titleId) {
    close();
    const u32 path[3] = {static_cast<u32>(media), static_cast<u32>(titleId), static_cast<u32>(titleId >> 32)};
    const FS_Path binary = {PATH_BINARY, sizeof(path), path};
    const Result res = FSUSER_OpenArchive(&archive_, ARCHIVE_USER_SAVEDATA, binary);
    open_ = R_SUCCEEDED(res);
    return res;
}

Result Archive::openExtData(u32 extdataId) {
    close();
    const u32 path[3] = {static_cast<u32>(MEDIATYPE_SD), extdataId, 0};
    const FS_Path binary = {PATH_BINARY, sizeof(path), path};
    const Result res = FSUSER_OpenArchive(&archive_, ARCHIVE_EXTDATA, binary);
    open_ = R_SUCCEEDED(res);
    return res;
}

void Archive::close() {
    if (open_) FSUSER_CloseArchive(archive_);
    open_ = false;
}

bool Archive::read(const char* path, core::Bytes& out) const {
    if (!open_) return false;
    Handle h = 0;
    if (R_FAILED(FSUSER_OpenFile(&h, archive_, fsMakePath(PATH_ASCII, path), FS_OPEN_READ, 0))) return false;
    const bool ok = readHandle(h, out);
    FSFILE_Close(h);
    return ok;
}

bool Archive::writeExisting(const char* path, const core::Bytes& data) const {
    if (!open_ || data.empty()) return false;
    Handle h = 0;
    if (R_FAILED(FSUSER_OpenFile(&h, archive_, fsMakePath(PATH_ASCII, path), FS_OPEN_WRITE, 0))) return false;
    u64 size = 0;
    u32 wrote = 0;
    // Never resize or recreate a save file: the size is part of its format.
    bool ok = R_SUCCEEDED(FSFILE_GetSize(h, &size)) && size == data.size() &&
              R_SUCCEEDED(FSFILE_Write(h, &wrote, 0, data.data(), static_cast<u32>(data.size()), FS_WRITE_FLUSH)) &&
              wrote == data.size();
    ok = R_SUCCEEDED(FSFILE_Close(h)) && ok;
    return ok && commit();
}

bool Archive::commit() const {
    return open_ && R_SUCCEEDED(FSUSER_ControlArchive(archive_, ARCHIVE_ACTION_COMMIT_SAVE_DATA, nullptr, 0, nullptr, 0));
}

bool Archive::exportTo(const std::string& sdDir) const {
    return open_ && exportDir(u"/", sdDir, 0);
}

bool Archive::exportDir(const std::u16string& dir, const std::string& sdDir, int depth) const {
    if (depth > 8 || !fsutil::makeDirs(sdDir)) return false;
    Handle d = 0;
    if (R_FAILED(FSUSER_OpenDirectory(&d, archive_, fsMakePath(PATH_UTF16, dir.c_str())))) return false;
    bool ok = true;
    while (ok) {
        FS_DirectoryEntry e;
        u32 count = 0;
        if (R_FAILED(FSDIR_Read(d, &count, 1, &e))) {
            ok = false;
            break;
        }
        if (count == 0) break;
        const std::u16string src = dir + reinterpret_cast<const char16_t*>(e.name);
        const std::string dst = sdDir + "/" + toUtf8(e.name);
        if (e.attributes & FS_ATTRIBUTE_DIRECTORY) {
            ok = exportDir(src + u"/", dst, depth + 1);
        } else {
            Handle f = 0;
            core::Bytes data;
            ok = R_SUCCEEDED(FSUSER_OpenFile(&f, archive_, fsMakePath(PATH_UTF16, src.c_str()), FS_OPEN_READ, 0));
            if (ok) {
                ok = readHandle(f, data) && fsutil::writeVerified(dst, data);
                FSFILE_Close(f);
            }
        }
    }
    FSDIR_Close(d);
    return ok;
}

Result deleteSecureValue(u64 titleId) {
    const u32 uniqueId = (static_cast<u32>(titleId) >> 8);
    u64 in = (static_cast<u64>(SECUREVALUE_SLOT_SD) << 32) | (uniqueId << 8);
    u8 out = 0;
    return FSUSER_ControlSecureSave(SECURESAVE_ACTION_DELETE, &in, sizeof(in), &out, sizeof(out));
}

}  // namespace platform
