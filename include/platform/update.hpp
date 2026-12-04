// Notify-only update check. It never downloads or installs a build.
#pragma once
#include <string>

#include "platform/saveio.hpp"

namespace platform {

struct UpdateResult {
    bool checked = false;
    bool available = false;
    std::string message;
};

// `url` serves a plain text version such as "0.2.0". `cancelled` is polled.
UpdateResult checkForUpdate(const std::string& url, const std::string& current, const Progress& progress,
                            const std::function<bool()>& cancelled);

}  // namespace platform
