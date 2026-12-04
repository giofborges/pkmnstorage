#include "platform/update.hpp"

#include <3ds.h>

#include <cstdio>

namespace platform {
namespace {

constexpr u64 kTimeoutNs = 5000000000ULL;

bool parseVersion(const std::string& s, int v[3]) {
    return std::sscanf(s.c_str(), "%d.%d.%d", &v[0], &v[1], &v[2]) == 3;
}

bool newer(const std::string& remote, const std::string& current) {
    int a[3], b[3];
    if (!parseVersion(remote, a) || !parseVersion(current, b)) return false;
    for (int i = 0; i < 3; ++i)
        if (a[i] != b[i]) return a[i] > b[i];
    return false;
}

}  // namespace

UpdateResult checkForUpdate(const std::string& url, const std::string& current, const Progress& progress,
                            const std::function<bool()>& cancelled) {
    if (url.empty()) return {false, false, "Update check is off."};
    // Note: the system SSL module supports old TLS versions only, so many
    // modern hosts will refuse. Certificate verification stays enabled.
    if (R_FAILED(httpcInit(0))) return {false, false, "Network unavailable."};
    UpdateResult out{false, false, "Could not check for updates."};
    httpcContext ctx;
    if (R_SUCCEEDED(httpcOpenContext(&ctx, HTTPC_METHOD_GET, url.c_str(), 1))) {
        progress("Contacting server (B to skip)", 0.3f);
        u32 status = 0;
        if (!cancelled() && R_SUCCEEDED(httpcAddRequestHeaderField(&ctx, "User-Agent", "homebrew-client")) &&
            R_SUCCEEDED(httpcBeginRequest(&ctx)) &&
            R_SUCCEEDED(httpcGetResponseStatusCodeTimeout(&ctx, &status, kTimeoutNs)) && status == 200) {
            progress("Reading version", 0.7f);
            char buf[33] = {};
            if (R_SUCCEEDED(httpcReceiveDataTimeout(&ctx, reinterpret_cast<u8*>(buf), 32, kTimeoutNs))) {
                std::string v(buf);
                v = v.substr(0, v.find_first_of("\r\n "));
                out.checked = true;
                out.available = newer(v, current);
                out.message = out.available ? "Version " + v + " is available. Install it with Universal Updater or FBI."
                                            : "You are up to date.";
            }
        }
        if (!out.checked) httpcCancelConnection(&ctx);
        httpcCloseContext(&ctx);
    }
    httpcExit();
    progress("Update check finished", 1.0f);
    return out;
}

}  // namespace platform
