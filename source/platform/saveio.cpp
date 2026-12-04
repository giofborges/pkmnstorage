#include "platform/saveio.hpp"

#include <cstdio>

#include "platform/archive.hpp"
#include "platform/fsutil.hpp"
#include "platform/paths.hpp"

namespace platform {
namespace {

std::string savePath(const SaveSource& src) {
    return std::string("/") + core::gameInfo(src.hint).saveFile;
}

std::string safeName(const std::string& s) {
    std::string out;
    for (char c : s) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
        out += ok ? c : '_';
    }
    return out.substr(0, 48);
}

std::string newBackupDir(const SaveSource& src) {
    const std::string base = std::string(paths::kBackups) + "/" + safeName(src.title) + "/" + fsutil::timestamp();
    std::string dir = base;
    for (int i = 2; fsutil::exists(dir) && i < 100; ++i) dir = base + "-" + std::to_string(i);
    return dir;
}

IoStatus writeTitleSave(const SaveSource& src, const core::Bytes& next, const core::Bytes& previous) {
    Archive a;
    if (R_FAILED(a.openSave(src.info.media, src.info.titleId))) return {false, "Could not open the save archive."};
    const std::string path = savePath(src);
    core::Bytes now;
    if (!a.read(path.c_str(), now)) return {false, "Could not re-read the save."};
    if (now != previous) return {false, "The save changed since it was opened. Reload it before saving."};
    core::Bytes back;
    if (!a.writeExisting(path.c_str(), next) || !a.read(path.c_str(), back) || back != next) {
        const bool restored = a.writeExisting(path.c_str(), previous);
        return {false, restored ? "Write failed. The previous save was restored."
                                : "Write failed and restore failed. Restore the backup with Checkpoint."};
    }
    a.close();
    if (src.info.media == MEDIATYPE_SD && R_FAILED(deleteSecureValue(src.info.titleId)))
        return {true, "Saved. The secure value could not be cleared; if the game rejects the save, restore a backup."};
    return {true, "Saved and verified."};
}

IoStatus writeFileSave(const SaveSource& src, const core::Bytes& next, const core::Bytes& previous) {
    core::Bytes now;
    if (!fsutil::readFile(src.path, now) || now != previous)
        return {false, "The file changed since it was opened. Reload it before saving."};
    if (!fsutil::writeAtomic(src.path, next)) return {false, "Could not write the file. The original is unchanged."};
    return {true, "Saved and verified."};
}

}  // namespace

IoStatus readSource(const SaveSource& src, core::Bytes& out) {
    if (!src.isTitleSave()) {
        if (!fsutil::readFile(src.path, out)) return {false, "Could not read that file."};
        return {true, ""};
    }
    if (src.info.dsCard)
        // TODO(ds): read the cartridge SPI chip (see Checkpoint's spi.cpp).
        return {false, "Reading DS cartridge saves is not implemented. Dump it with Checkpoint, then pick the backup (Y)."};
    Archive a;
    if (R_FAILED(a.openSave(src.info.media, src.info.titleId)))
        return {false, "No save data yet. Start the game once, receive your first Pokemon, and save."};
    if (!a.read(savePath(src).c_str(), out))
        return {false, "The game has not written a save file yet. Save in-game, then try again."};
    return {true, ""};
}

IoStatus backupBeforeEdit(const SaveSource& src, const core::Bytes& raw, OpenedSave& out, const Progress& progress) {
    const std::string dir = newBackupDir(src);
    progress("Backing up save", 0.2f);
    if (!fsutil::makeDirs(dir) || !fsutil::writeVerified(dir + "/" + core::gameInfo(src.hint).saveFile, raw))
        return {false, "Backup failed. Check free space on the SD card. Nothing was changed."};
    out.original = raw;
    out.backupDir = dir;
    out.extDataNote = "No ExtData for this source.";
    if (src.isTitleSave() && src.info.extdataId) {
        progress("Backing up ExtData", 0.6f);
        Archive ext;
        const ::Result res = ext.openExtData(src.info.extdataId);
        if (R_SUCCEEDED(res)) {
            if (!ext.exportTo(dir + "/extdata"))
                return {false, "ExtData backup failed, so editing is blocked. Check the SD card."};
            out.extDataNote = "ExtData backed up.";
        } else if (R_SUMMARY(res) == RS_NOTFOUND) {
            out.extDataNote = "This game has not created ExtData yet.";
        } else {
            return {false, "ExtData exists but could not be opened, so editing is blocked."};
        }
    }
    progress("Backup complete", 1.0f);
    return {true, ""};
}

IoStatus commitSession(const SaveSource& src, core::EditSession& session, OpenedSave& opened, const Progress& progress) {
    const std::string staged = std::string(paths::kBankFile) + ".new";
    if (session.bankDirty()) {
        progress("Staging Bank", 0.15f);
        if (!fsutil::makeDirs(paths::kBankDir) || !fsutil::writeVerified(staged, session.bank().serialize()))
            return {false, "Could not stage the Bank. Nothing was changed."};
    }

    IoStatus status{true, "Saved and verified."};
    if (session.saveDirty()) {
        progress("Backing up", 0.3f);
        OpenedSave fresh;
        const IoStatus b = backupBeforeEdit(src, opened.original, fresh, progress);
        if (!b.ok) {
            std::remove(staged.c_str());
            return b;
        }
        progress("Verifying", 0.6f);
        const core::Bytes next = session.save().serialize();
        // The image must load cleanly again before it may touch the game.
        if (next.size() != opened.original.size() || !core::loadSave(next, src.hint).save) {
            std::remove(staged.c_str());
            return {false, "The new save failed verification. Nothing was written."};
        }
        progress("Writing save", 0.8f);
        status = src.isTitleSave() ? writeTitleSave(src, next, opened.original)
                                   : writeFileSave(src, next, opened.original);
        if (!status.ok) {
            std::remove(staged.c_str());
            return status;
        }
        opened.original = next;
        opened.backupDir = fresh.backupDir;
    }

    if (session.bankDirty()) {
        progress("Writing Bank", 0.95f);
        // Keep the previous bank next to the backups before replacing it.
        core::Bytes old;
        if (fsutil::readFile(paths::kBankFile, old))
            fsutil::writeVerified(std::string(paths::kBankDir) + "/bank.prev", old);
        if (!fsutil::replaceFile(staged, paths::kBankFile))
            return {false, "Game save written, but the Bank was not. It is kept as bank.bin.new."};
    }
    session.markSaved();
    progress("Done", 1.0f);
    return status;
}

bool loadBank(core::Bank& bank, std::string& message) {
    const std::string staged = std::string(paths::kBankFile) + ".new";
    core::Bytes raw;
    if (fsutil::exists(staged))
        // Left over from an interrupted save: never delete it silently.
        fsutil::replaceFile(staged, std::string(paths::kBankDir) + "/bank-recovered-" + fsutil::timestamp() + ".bin");
    if (!fsutil::exists(paths::kBankFile)) return true;
    if (fsutil::readFile(paths::kBankFile, raw) && bank.deserialize(raw)) return true;
    message = "The Bank file is damaged. It was left untouched; restore bank.prev.";
    return false;
}

}  // namespace platform
