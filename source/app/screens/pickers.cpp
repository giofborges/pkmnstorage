// Game picker, save picker, and the "Saves & transfers" view (Y).
#include "app/screens.hpp"
#include "app/workspace.hpp"
#include "platform/paths.hpp"
#include "ui/list.hpp"

namespace app {
namespace {

using namespace ui;

constexpr Rect kListArea{8, 6, 304, 186};
constexpr float kRow = 37;

void drawRow(Gfx& g, const Rect& r, const std::string& title, const std::string& detail, const char* badge) {
    g.text(r.x + 14, r.y + 3, title, type::kBody, g.theme().text, Align::Left, r.w - 90);
    g.text(r.x + 14, r.y + 19, detail, type::kCaption, g.theme().secondary, Align::Left, r.w - 90);
    g.pill(r.x + r.w - 6, r.y + 9, badge, g.theme().accent);
}

class TitlesScreen final : public Screen {
public:
    TitlesScreen(std::vector<platform::TitleInfo> t, std::string w) : titles_(std::move(t)), warning_(std::move(w)) {}

    void update(App& a, const Input& in) override {
        if (list_.update(in, static_cast<int>(titles_.size()), 5)) open(a);
        if (in.down & KEY_Y) a.push(makeExtrasScreen());
        if (in.down & KEY_X) a.defer([this, &a] { rescan(a); });
        if (in.down & KEY_START) a.quit();
    }

    void drawTop(App& a, Gfx& g) override {
        a.header("Choose a game", "Cartridge and SD titles");
        const auto& t = g.theme();
        if (titles_.empty()) {
            g.text(200, 84, "No supported games found", type::kHeadline, t.text, Align::Center);
            g.paragraph(40, 112, 320,
                        "Insert a game card or install a title, then press X. Press Y to open backups and save files.",
                        type::kBody, t.secondary);
        } else {
            const auto& s = titles_[list_.selected];
            const auto& info = core::gameInfo(s.game);
            g.round({24, 52, 352, 112}, 12, t.surface);
            g.text(200, 70, s.name, type::kTitle, t.text, Align::Center, 330);
            g.text(200, 100, "Generation " + std::to_string(info.generation), type::kBody, t.secondary, Align::Center);
            g.text(200, 126, s.media == MEDIATYPE_GAME_CARD ? "Game card" : "Installed on SD card", type::kCaption,
                   t.secondary, Align::Center);
        }
        if (!warning_.empty()) g.paragraph(24, 178, 352, warning_, type::kCaption, t.warning, 3);
        a.statusBar("A Open   X Rescan   Y Saves & transfers   START Exit");
    }

    void drawBottom(App& a, Gfx& g, const Input& in) override {
        if (list_.draw(g, in, kListArea, kRow, static_cast<int>(titles_.size()), [&](int i, const Rect& r, bool) {
                const auto& s = titles_[i];
                drawRow(g, r, s.name, core::gameInfo(s.game).name,
                        s.media == MEDIATYPE_GAME_CARD ? "CARD" : "SD");
            }))
            a.defer([this, &a] { open(a); });
        if (g.button(in, {8, metric::kFooterY, 150, metric::kFooterH}, "Rescan  (X)"))
            a.defer([this, &a] { rescan(a); });
        if (g.button(in, {162, metric::kFooterY, 150, metric::kFooterH}, "Saves & transfers  (Y)"))
            a.defer([&a] { a.push(makeExtrasScreen()); });
    }

private:
    void open(App& a) {
        if (!titles_.empty()) a.push(makeSourcesScreen(titles_[list_.selected]));
    }
    void rescan(App& a) {
        a.progress("Scanning", "Game card and SD titles", 0.5f);
        warning_.clear();
        titles_ = platform::scanTitles(a.config, warning_);
    }

    std::vector<platform::TitleInfo> titles_;
    std::string warning_;
    List list_;
};

class SourcesScreen : public Screen {
public:
    SourcesScreen(std::string heading, std::vector<platform::SaveSource> s)
        : heading_(std::move(heading)), sources_(std::move(s)) {}

    void update(App& a, const Input& in) override {
        if (list_.update(in, static_cast<int>(sources_.size()), 5)) a.defer([this, &a] { open(a); });
        if (in.down & KEY_B) a.pop();
    }

    void drawTop(App& a, Gfx& g) override {
        a.header(heading_, "Choose the active save or a backup");
        const auto& t = g.theme();
        if (!sources_.empty()) {
            const auto& s = sources_[list_.selected];
            g.round({16, 46, 368, 96}, 12, t.surface);
            g.text(28, 54, s.title, type::kHeadline, t.text, Align::Left, 344);
            g.text(28, 76, s.label, type::kBody, t.secondary, Align::Left, 344);
            g.paragraph(28, 96, 344, s.isTitleSave() ? "This edits the game's real save." : s.path, type::kCaption,
                        t.secondary, 3);
        }
        const std::string& note = message_.empty() ? idleNote_ : message_;
        g.paragraph(24, 150, 352, note, type::kCaption, message_.empty() ? t.secondary : t.warning, 5);
        a.statusBar("A Open   B Back");
    }

    void drawBottom(App& a, Gfx& g, const Input& in) override {
        if (sources_.empty())
            g.paragraph(24, 60, 272, "Nothing found yet.", type::kBody, g.theme().secondary);
        if (list_.draw(g, in, kListArea, kRow, static_cast<int>(sources_.size()), [&](int i, const Rect& r, bool) {
                const auto& s = sources_[i];
                drawRow(g, r, s.origin == platform::Origin::File ? s.title : s.label, s.title,
                        platform::originBadge(s.origin));
            }))
            a.defer([this, &a] { open(a); });
        drawFooter(a, g, in);
    }

protected:
    virtual void drawFooter(App& a, Gfx& g, const Input& in) {
        if (g.button(in, {8, metric::kFooterY, 150, metric::kFooterH}, "Back  (B)")) a.defer([&a] { a.pop(); });
    }
    void open(App& a) {
        message_.clear();
        if (!sources_.empty()) openSource(a, sources_[list_.selected], message_);
    }

    std::string heading_, message_, idleNote_ = "A backup is made automatically before editing starts.";
    std::vector<platform::SaveSource> sources_;
    List list_;
};

class ExtrasScreen final : public SourcesScreen {
public:
    ExtrasScreen() : SourcesScreen("Saves & transfers", {}) {
        idleNote_ =
            "Virtual Console, ROM and extra saves: copy them to 3ds/PKSM/lite/extra/ or add a path. "
            "Wireless: send a backup to Checkpoint on this console, then press Rescan.";
    }

    void update(App& a, const Input& in) override {
        if (!scanned_) {
            scanned_ = true;
            sources_ = platform::discoverExtraSaves(a.config);
        }
        SourcesScreen::update(a, in);
        if (in.down & KEY_X) scanned_ = false;
    }

private:
    void drawFooter(App& a, Gfx& g, const Input& in) override {
        const float y = metric::kFooterY, h = metric::kFooterH;
        if (g.button(in, {4, y, 76, h}, "Back (B)")) a.defer([&a] { a.pop(); });
        if (g.button(in, {82, y, 76, h}, "Rescan (X)")) scanned_ = false;
        if (g.button(in, {160, y, 76, h}, "Add path")) a.defer([this, &a] { addPath(a); });
        if (g.button(in, {238, y, 78, h}, a.config.darkTheme ? "Light" : "Dark"))
            a.defer([&a] {
                a.config.darkTheme = !a.config.darkTheme;
                a.gfx.setDark(a.config.darkTheme);
                if (!a.config.store()) a.toast("Could not store settings.", Tone::Warning);
            });
    }
    void addPath(App& a) {
        std::string path = "sdmc:/";
        if (!a.askText("Full path of a save file", path, 200)) return;
        a.config.extraSaves.push_back(path);
        if (!a.config.store()) a.toast("Could not store settings.", Tone::Warning);
        scanned_ = false;
    }
    bool scanned_ = false;
};

}  // namespace

void openSource(App& a, platform::SaveSource source, std::string& message) {
    a.progress("Opening save", "Reading", 0.1f);
    core::Bytes raw;
    const platform::IoStatus read = platform::readSource(source, raw);
    if (!read.ok) {
        message = read.message;
        return;
    }
    core::LoadResult loaded = core::loadSave(raw, source.hint);
    if (!loaded.save) {
        message = loaded.message;
        return;
    }
    source.hint = loaded.game;
    if (source.title.empty() || source.origin == platform::Origin::File)
        source.title = core::gameInfo(loaded.game).name;
    platform::OpenedSave opened;
    const platform::IoStatus backup = platform::backupBeforeEdit(source, raw, opened, a.progressFor("Backing up"));
    if (!backup.ok) {
        message = backup.message;
        return;
    }
    a.toast(loaded.message.empty() ? "Backup made. " + opened.extDataNote : loaded.message,
            loaded.message.empty() ? Tone::Success : Tone::Warning);
    a.push(makeWorkspaceScreen(a, std::move(source), std::move(loaded.save), std::move(opened)));
}

std::unique_ptr<Screen> makeTitlesScreen(std::vector<platform::TitleInfo> titles, std::string warning) {
    return std::make_unique<TitlesScreen>(std::move(titles), std::move(warning));
}

std::unique_ptr<Screen> makeSourcesScreen(platform::TitleInfo title) {
    return std::make_unique<SourcesScreen>(title.name, platform::sourcesFor(title));
}

std::unique_ptr<Screen> makeExtrasScreen() { return std::make_unique<ExtrasScreen>(); }

}  // namespace app
