// Launch: folders, settings, data, optional update check, title discovery.
#include <3ds.h>

#include "app/screens.hpp"
#include "platform/fsutil.hpp"
#include "platform/paths.hpp"
#include "platform/update.hpp"

namespace app {
namespace {

// SD data overrides romfs so users can add tables without rebuilding.
core::Bytes dataFile(const char* name) {
    core::Bytes b;
    if (!fsutil::readFile(std::string(paths::kData) + "/" + name, b))
        fsutil::readFile(std::string("romfs:/data/") + name, b);
    return b;
}

class BootScreen final : public Screen {
public:
    // One step per frame so the progress bar is always up to date.
    void update(App& a, const ui::Input&) override {
        if (waited_++ < 2) return;
        waited_ = 0;
        switch (step_++) {
            case 0:
                for (const char* d : {paths::kBackups, paths::kBankDir, paths::kDumps, paths::kExtra, paths::kData})
                    if (!fsutil::makeDirs(d)) note_ = "The SD card is not writable.";
                fsutil::makeDirs(std::string(paths::kEvents) + "/gen6");
                a.config.load();
                a.gfx.setDark(a.config.darkTheme);
                label_ = "Loading game data";
                break;
            case 1:
                a.data.loadPersonal(dataFile("personal.bin"));
                a.data.speciesNames = core::GameData::splitLines(dataFile("species.txt"));
                a.data.moveNames = core::GameData::splitLines(dataFile("moves.txt"));
                a.data.itemNames = core::GameData::splitLines(dataFile("items.txt"));
                label_ = a.config.updateUrl.empty() ? "Looking for games" : "Checking for updates";
                break;
            case 2:
                if (!a.config.updateUrl.empty()) {
                    a.defer([this, &a] {
                        const auto r = platform::checkForUpdate(a.config.updateUrl, kVersion, a.progressFor("Update check"), [] {
                            hidScanInput();
                            return (hidKeysHeld() & KEY_B) != 0;
                        });
                        a.toast(r.message, r.available ? Tone::Warning : Tone::Neutral);
                    });
                }
                label_ = "Looking for games";
                break;
            default: {
                std::string warning = note_;
                auto titles = platform::scanTitles(a.config, warning);
                a.replace(makeTitlesScreen(std::move(titles), warning));
                break;
            }
        }
    }

    void drawTop(App& a, ui::Gfx& g) override {
        const auto& t = g.theme();
        g.text(200, 76, "PKSM Lite", ui::type::kTitle, t.text, ui::Align::Center);
        g.text(200, 104, label_, ui::type::kBody, t.secondary, ui::Align::Center);
        g.progressBar({100, 136, 200, 8}, step_ / 4.0f);
        a.statusBar(std::string("Version ") + kVersion);
    }

    void drawBottom(App&, ui::Gfx& g, const ui::Input&) override {
        g.text(160, 104, "Your saves are backed up before any edit.", ui::type::kCaption, g.theme().secondary,
               ui::Align::Center);
    }

private:
    int step_ = 0, waited_ = 0;
    const char* label_ = "Preparing the SD card";
    std::string note_;
};

}  // namespace

std::unique_ptr<Screen> makeBootScreen() { return std::make_unique<BootScreen>(); }

}  // namespace app
