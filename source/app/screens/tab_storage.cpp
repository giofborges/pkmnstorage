// Storage: the game's party and boxes plus the offline Bank. One cursor moves
// across both screens; the Bank starts on top, the game on the touch screen.
#include <cstdio>

#include "app/workspace.hpp"
#include "platform/fsutil.hpp"
#include "platform/paths.hpp"

namespace app {
namespace {

using namespace ui;
using core::Area;
using core::SlotRef;

constexpr int kCols = 6;

struct Grid {
    float x, y, w, h;
    Rect cell(int i) const { return {x + (i % kCols) * w, y + (i / kCols) * h, w - 3, h - 3}; }
};
constexpr Grid kTopGrid{8, 58, 41, 28};
constexpr Grid kBottomGrid{7, 56, 51, 28};

class StorageTab final : public Tab {
public:
    bool update(Workspace& w, const Input& in) override {
        if (menu_) {
            if (in.down & (KEY_B | KEY_X)) menu_ = false;
            return true;
        }
        const u32 k = in.repeat;
        if (k & KEY_LEFT) cursor_ = row() * kCols + (cursor_ + kCols - 1) % kCols;
        if (k & KEY_RIGHT) cursor_ = row() * kCols + (cursor_ + 1) % kCols;
        if (k & KEY_UP) vertical(w, -1);
        if (k & KEY_DOWN) vertical(w, +1);
        if (k & KEY_L) page(w, -1);
        if (k & KEY_R) page(w, +1);
        if (in.down & KEY_A) activate(w);
        if ((in.down & KEY_X) && w.session().occupied(here())) menu_ = true;
        if ((in.down & KEY_Y) && !w.session().get(here()).empty()) w.openEditor(here(), true);
        if ((in.down & KEY_B) && holding_) {
            holding_ = false;
            return true;
        }
        return false;
    }

    void drawTop(Workspace& w, Gfx& g) override {
        const Area area = topArea();
        const Theme& t = g.theme();
        g.text(8, 39, boxTitle(w, area), type::kBody, t.text, Align::Left, 246);
        if (area == Area::Bank && !w.bankAvailable())
            g.paragraph(8, 70, 236, "The Bank is unavailable.", type::kBody, t.danger);
        else
            drawGrid(w, g, area, kTopGrid);
        drawSummary(w, g);
    }

    void drawBottom(Workspace& w, Gfx& g, const Input& in) override {
        if (menu_) {
            drawMenu(w, g, in);
            return;
        }
        const Area area = bottomArea();
        if (g.button(in, {7, 32, 40, 22}, "<")) { focus_ = area; page(w, -1); }
        if (g.button(in, {168, 32, 40, 22}, ">")) { focus_ = area; page(w, +1); }
        g.text(108, 36, boxTitle(w, area), type::kCaption, g.theme().text, Align::Center, 116);
        if (g.button(in, {214, 32, 99, 22}, area == Area::Game ? "Show Bank" : "Show game", ButtonStyle::Plain,
                     w.bankAvailable())) {
            flipped_ = !flipped_;
            focus_ = bottomArea();
            clampCursor(w);
        }
        if (area != Area::Bank || w.bankAvailable()) {
            drawGrid(w, g, area, kBottomGrid);
            for (int i = 0; i < slots(w, area); ++i) {
                if (!in.tapped(kBottomGrid.cell(i))) continue;
                const bool again = focus_ == area && cursor_ == i;
                focus_ = area;
                cursor_ = i;
                // Tap selects; a second tap picks up; while holding, tap drops.
                if (holding_ || again) activate(w);
            }
        }
        const bool occupied = w.session().occupied(here());
        if (g.button(in, Workspace::footer(0), holding_ ? "Cancel (B)" : "Exit (B)")) {
            if (holding_) holding_ = false;
            else w.app().defer([&w] { w.requestExit(); });
        }
        if (g.button(in, Workspace::footer(1), "Actions (X)", ButtonStyle::Plain, occupied)) menu_ = true;
        if (g.button(in, Workspace::footer(2), "Edit", ButtonStyle::Primary, !w.session().get(here()).empty()))
            w.openEditor(here(), false);
    }

private:
    Area bottomArea() const { return flipped_ ? Area::Bank : Area::Game; }
    Area topArea() const { return flipped_ ? Area::Game : Area::Bank; }
    int row() const { return cursor_ / kCols; }
    int boxOf(Area a) const { return a == Area::Game ? gameBox_ : bankBox_; }
    SlotRef here() const { return {focus_, boxOf(focus_), cursor_}; }
    int slots(Workspace&, Area a) const {
        return (a == Area::Game && gameBox_ == core::kPartyBox) ? 6 : core::kBoxSlots;
    }
    void clampCursor(Workspace& w) {
        if (cursor_ >= slots(w, focus_)) cursor_ %= kCols;
    }

    // Leaving the top or bottom edge carries the cursor to the other screen.
    void vertical(Workspace& w, int dir) {
        const int col = cursor_ % kCols;
        int r = row() + dir;
        if (r < 0 || r >= slots(w, focus_) / kCols) {
            if (w.bankAvailable()) focus_ = focus_ == Area::Game ? Area::Bank : Area::Game;
            r = dir > 0 ? 0 : slots(w, focus_) / kCols - 1;
        }
        cursor_ = r * kCols + col;
    }

    void page(Workspace& w, int dir) {
        if (focus_ == Area::Game) {
            const int n = w.session().save().boxCount() + 1;  // + party
            gameBox_ = (gameBox_ + 1 + dir + n) % n - 1;
        } else {
            const int n = w.session().bank().boxCount();
            bankBox_ = (bankBox_ + dir + n) % n;
        }
        clampCursor(w);
    }

    void activate(Workspace& w) {
        if (holding_) {
            if (w.report(w.session().swap(held_, here()))) holding_ = false;
        } else if (w.session().occupied(here())) {
            held_ = here();
            holding_ = true;
        }
    }

    std::string boxTitle(Workspace& w, Area a) {
        if (a == Area::Bank) return "Bank " + std::to_string(bankBox_ + 1);
        return w.session().save().boxName(gameBox_);
    }

    void drawGrid(Workspace& w, Gfx& g, Area area, const Grid& grid) {
        const Theme& t = g.theme();
        for (int i = 0; i < slots(w, area); ++i) {
            const SlotRef r{area, boxOf(area), i};
            const Rect c = grid.cell(i);
            const bool cur = r == here(), held = holding_ && r == held_;
            if (cur || held)
                g.round({c.x - 2, c.y - 2, c.w + 4, c.h + 4}, 7, held ? t.warning : t.accent);
            const core::Pokemon p = w.session().get(r);
            const bool full = w.session().occupied(r);
            g.round(c, 6, full ? t.surface : t.fill);
            if (!full) continue;
            // No sprites ship with the project; short names keep boxes readable.
            std::string label = p.empty() ? "?" : (p.isEgg() ? "Egg" : w.app().data.speciesName(p.species()));
            if (p.species() >= w.app().data.speciesNames.size() && !p.empty()) label = "#" + std::to_string(p.species());
            g.text(c.x + c.w / 2, c.y + c.h / 2 - 6, label, type::kCaption, t.text, Align::Center, c.w - 4);
            if (!p.empty() && p.shiny()) g.text(c.x + c.w - 8, c.y - 2, "*", type::kBody, t.accent);
            if (held) g.circle(c.x + 5, c.y + 5, 3, t.warning);
        }
    }

    void drawSummary(Workspace& w, Gfx& g) {
        const Theme& t = g.theme();
        const Rect panel{258, 40, 134, 158};
        g.round(panel, 10, t.surface);
        const float x = panel.x + 8, wdt = panel.w - 16;
        g.text(x, 44, focus_ == Area::Game ? "GAME" : "BANK", type::kCaption, t.accent);
        if (holding_) g.text(panel.x + panel.w - 8, 44, "Holding", type::kCaption, t.warning, Align::Right);
        const core::Pokemon p = w.session().get(here());
        if (p.empty()) {
            g.paragraph(x, 64, wdt, w.session().occupied(here()) ? "Unsupported format. Left untouched."
                                                                  : "Empty slot",
                        type::kCaption, t.secondary);
        } else {
            const auto& d = w.app().data;
            g.text(x, 60, p.nickname().empty() ? d.speciesName(p.species()) : p.nickname(), type::kHeadline, t.text,
                   Align::Left, wdt);
            g.text(x, 80, d.speciesName(p.species()), type::kCaption, t.secondary, Align::Left, wdt);
            const int level = p.hasPartyData() ? p.partyLevel() : d.levelFor(p.species(), p.exp());
            g.text(x, 96, level ? "Lv. " + std::to_string(level) : "Lv. unknown", type::kBody, t.text);
            g.text(x, 114, core::natureName(p.nature()), type::kCaption, t.text);
            g.text(x, 128, p.shiny() ? "* Shiny" : "Not shiny", type::kCaption, t.secondary);
            g.text(x, 142, std::string(core::formatName(p.format())) + "  OT " + p.otName(), type::kCaption,
                   t.secondary, Align::Left, wdt);
            legalityPill(w, g, p, panel.x + panel.w - 6, 164);
        }
        g.text(panel.x, 186, "A Pick/drop  Y Check", type::kCaption, t.secondary, Align::Left, panel.w);
    }

    void drawMenu(Workspace& w, Gfx& g, const Input& in) {
        auto& s = w.session();
        const SlotRef r = here();
        const bool known = !s.get(r).empty();
        const Area other = r.area == Area::Game ? Area::Bank : Area::Game;
        const bool canCross = known && w.bankAvailable();
        const char* where = other == Area::Bank ? "Bank" : "game";
        auto cell = [](int i) { return Rect{8.0f + (i % 2) * 154, 34.0f + (i / 2) * 41, 150, 37}; };

        if (g.button(in, cell(0), "Edit", ButtonStyle::Plain, known)) { menu_ = false; w.openEditor(r, false); }
        if (g.button(in, cell(1), "Check legality", ButtonStyle::Plain, known)) { menu_ = false; w.openEditor(r, true); }
        if (g.button(in, cell(2), std::string("Copy to ") + where, ButtonStyle::Plain, canCross)) transfer(w, other, true);
        if (g.button(in, cell(3), std::string("Move to ") + where, ButtonStyle::Plain, canCross)) transfer(w, other, false);
        if (g.button(in, cell(4), "Clone", ButtonStyle::Plain, known)) transfer(w, r.area, true);
        if (g.button(in, cell(5), "Dump to SD", ButtonStyle::Plain, known)) w.app().defer([this, &w] { dump(w); });
        if (g.button(in, cell(6), "Release...", ButtonStyle::Destructive, known)) {
            menu_ = false;
            w.app().confirm({"Release this Pokemon?", "It is removed from this slot when you save.", "Release", true,
                             [&w, r] { w.report(w.session().release(r)); }});
        }
        if (g.button(in, cell(7), "Close (B)")) menu_ = false;
    }

    void transfer(Workspace& w, Area to, bool copy) {
        menu_ = false;
        SlotRef dst;
        if (to == Area::Game && w.session().gameLockReason()) {
            w.app().toast(w.session().gameLockReason(), Tone::Warning);
            return;
        }
        if (!w.session().findFree(to, boxOf(to), dst)) {
            w.app().toast("No free slot.", Tone::Warning);
            return;
        }
        if (w.report(copy ? w.session().clone(here(), dst) : w.session().swap(here(), dst)))
            w.app().toast(std::string(copy ? "Copied to " : "Moved to ") + (to == Area::Bank ? "Bank " : "box ") +
                              std::to_string(dst.box + 1) + ", slot " + std::to_string(dst.slot + 1) + ".",
                          Tone::Success);
    }

    void dump(Workspace& w) {
        menu_ = false;
        const core::Pokemon p = w.session().get(here());
        if (p.empty()) return;
        core::Bytes raw(core::kStored);
        p.toDecrypted(raw.data(), raw.size());
        char name[96];
        std::snprintf(name, sizeof name, "%s/%03u-%08lX-%s.%s", paths::kDumps, p.species(),
                      static_cast<unsigned long>(p.encryptionConstant()), fsutil::timestamp().c_str(),
                      p.format() == core::PkFormat::PK7 ? "pk7" : "pk6");
        const bool ok = fsutil::writeVerified(name, raw);
        w.app().toast(ok ? "Dumped to 3ds/PKSM/lite/dumps." : "Dump failed.", ok ? Tone::Success : Tone::Danger);
    }

    Area focus_ = Area::Game;
    int gameBox_ = 0, bankBox_ = 0, cursor_ = 0;
    SlotRef held_;
    bool holding_ = false, menu_ = false, flipped_ = false;
};

}  // namespace

std::unique_ptr<Tab> makeStorageTab() { return std::make_unique<StorageTab>(); }

}  // namespace app
