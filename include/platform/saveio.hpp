// The save pipeline: load, back up (save + ExtData), write, verify, roll back.
#pragma once
#include <functional>
#include <string>

#include "core/bank.hpp"
#include "core/session.hpp"
#include "platform/sources.hpp"

namespace platform {

using Progress = std::function<void(const char* step, float fraction)>;

struct IoStatus {
    bool ok = false;
    std::string message;
};

struct OpenedSave {
    core::Bytes original;  // exact bytes as read
    std::string backupDir;
    std::string extDataNote;
};

// Reads the bytes behind a source. Never writes to the source.
IoStatus readSource(const SaveSource& src, core::Bytes& out);

// Copies the raw save and, for titles that have it, ExtData to the SD card.
// If ExtData exists but cannot be copied, this fails and editing must not start.
IoStatus backupBeforeEdit(const SaveSource& src, const core::Bytes& raw, OpenedSave& out, const Progress& progress);

// Writes bank and save as one operation. On success opened.original is updated.
IoStatus commitSession(const SaveSource& src, core::EditSession& session, OpenedSave& opened, const Progress& progress);

// False only when a bank file exists but is damaged (it is then left alone).
bool loadBank(core::Bank& bank, std::string& message);

}  // namespace platform
