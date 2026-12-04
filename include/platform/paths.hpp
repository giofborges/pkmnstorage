// SD layout. Everything lives under sdmc:/3ds/PKSM/lite/ so that data from the
// original PKSM (which also uses sdmc:/3ds/PKSM/) is never touched.
#pragma once

namespace paths {
constexpr const char* kRoot = "sdmc:/3ds/PKSM/lite";
constexpr const char* kBackups = "sdmc:/3ds/PKSM/lite/backups";
constexpr const char* kBankDir = "sdmc:/3ds/PKSM/lite/bank";
constexpr const char* kBankFile = "sdmc:/3ds/PKSM/lite/bank/bank.bin";
constexpr const char* kDumps = "sdmc:/3ds/PKSM/lite/dumps";
constexpr const char* kEvents = "sdmc:/3ds/PKSM/lite/events";
constexpr const char* kExtra = "sdmc:/3ds/PKSM/lite/extra";
constexpr const char* kData = "sdmc:/3ds/PKSM/lite/data";
constexpr const char* kConfig = "sdmc:/3ds/PKSM/lite/config.ini";
constexpr const char* kCheckpoint = "sdmc:/3ds/Checkpoint/saves";
}  // namespace paths
