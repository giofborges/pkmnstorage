// Bag: pockets, quantities with fast increments, and adding items.
#include <algorithm>

#include "app/workspace.hpp"

namespace app {
namespace {

using namespace ui;

constexpr Rect kArea{8, 58, 304, 136};
constexpr float kRow = 34;

class BagTab final : public Tab {
public:
    bool update(Workspace& w, const Input& in) override {
        if (!available(w)) return false;
        collect(w);
        if (list_.update(in, static_cast<int>(rows_.size()), 4)) w.app().defer([this, &w] { typeCount(w); });
        if (in.repeat & KEY_LEFT) change(w, -1);
        if (in.repeat & KEY_RIGHT) change(w, +1);
        if (in.repeat & KEY_L) change(w, -10);
        if (in.repeat & KEY_R) change(w, +10);
        if (in.down & KEY_X) switchPouch(w, +1);
        if (in.down & KEY_Y) w.app().defer([this, &w] { add(w); });
        return false;
    }

    void drawTop(Workspace& w, Gfx& g) override {
        const Theme& t = g.theme();
        if (!available(w)) {
            g.paragraph(32, 90, 336, "The Bag editor is not implemented for this game yet.", type::kBody, t.secondary);
            return;
        }
        collect(w);
        const auto& p = w.session().save().pouches()[pouch_];
        g.text(200, 46, p.name, type::kTitle, t.text, Align::Center);
        g.text(200, 74, std::to_string(rows_.size()) + " of " + std::to_string(p.capacity) + " slots used",
               type::kCaption, t.secondary, Align::Center);
        if (!rows_.empty()) {
            const auto item = w.session().save().item(pouch_, rows_[std::min<int>(list_.selected, rows_.size() - 1)]);
            g.round({40, 96, 320, 70}, 12, t.surface);
            g.text(200, 104, w.app().data.itemName(item.id), type::kHeadline, t.text, Align::Center, 300);
            g.text(200, 128, "x " + std::to_string(item.count), type::kTitle, t.accent, Align::Center);
        }
        g.text(200, 178, "Left/Right 1   L/R 10   A Type   X Pocket   Y Add", type::kCaption, t.secondary,
               Align::Center);
    }

    void drawBottom(Workspace& w, Gfx& g, const Input& in) override {
        if (!available(w)) return;
        const Theme& t = g.theme();
        const auto& pouches = w.session().save().pouches();
        if (g.button(in, {8, 32, 56, 22}, "<")) switchPouch(w, -1);
        if (g.button(in, {256, 32, 56, 22}, ">")) switchPouch(w, +1);
        collect(w);
        g.text(160, 36, pouches[pouch_].name, type::kBody, t.text, Align::Center, 180);
        if (rows_.empty()) g.text(160, 110, "This pocket is empty.", type::kBody, t.secondary, Align::Center);

        const int count = static_cast<int>(rows_.size());
        const int visible = static_cast<int>(kArea.h / kRow);
        list_.clamp(count, visible);
        for (int i = list_.first; i < count && i < list_.first + visible; ++i) {
            const float y = kArea.y + (i - list_.first) * kRow;
            const Rect row{kArea.x, y, kArea.w, kRow - 3};
            const bool sel = i == list_.selected;
            const auto item = w.session().save().item(pouch_, rows_[i]);
            g.round(row, 8, sel ? t.fill : t.surface);
            if (sel) g.round({row.x + 2, y + 6, 4, row.h - 12}, 2, t.accent);
            g.text(row.x + 12, y + 8, w.app().data.itemName(item.id), type::kCaption, t.text, Align::Left, 140);
            if (in.tapped({row.x, y, 160, row.h})) list_.selected = i;
            if (g.stepper(in, {170, y, 40, kRow - 3}, "-")) { list_.selected = i; change(w, -1); }
            g.text(236, y + 8, std::to_string(item.count), type::kBody, t.text, Align::Center);
            if (in.tapped({212, y, 48, row.h})) {
                list_.selected = i;
                w.app().defer([this, &w] { typeCount(w); });
            }
            if (g.stepper(in, {262, y, 40, kRow - 3}, "+")) { list_.selected = i; change(w, +1); }
        }
        const Rect minus = Workspace::footer(0), plus = Workspace::footer(1);
        if (g.stepper(in, minus, "-10")) change(w, -10);
        if (g.stepper(in, plus, "+10")) change(w, +10);
        if (g.button(in, Workspace::footer(2), "Add (Y)", ButtonStyle::Primary, pouches[pouch_].canAdd))
            w.app().defer([this, &w] { add(w); });
    }

private:
    bool available(Workspace& w) const { return !w.session().save().pouches().empty(); }

    void collect(Workspace& w) {
        rows_.clear();
        const auto& save = w.session().save();
        for (int i = 0; i < save.pouches()[pouch_].capacity; ++i)
            if (save.item(pouch_, i).id != 0) rows_.push_back(i);
    }

    void switchPouch(Workspace& w, int dir) {
        const int n = static_cast<int>(w.session().save().pouches().size());
        pouch_ = (pouch_ + dir + n) % n;
        list_ = {};
        collect(w);
    }

    // Steppers never drop below 1: removal is explicit (type 0) and confirmed.
    void change(Workspace& w, int delta) {
        if (list_.selected >= static_cast<int>(rows_.size())) return;
        const int index = rows_[list_.selected];
        const int have = w.session().save().item(pouch_, index).count;
        const int max = w.session().save().pouches()[pouch_].maxCount;
        const int next = std::max(1, std::min(max, have + delta));
        if (next != have) w.report(w.session().setItemCount(pouch_, index, next));
    }

    void typeCount(Workspace& w) {
        if (list_.selected >= static_cast<int>(rows_.size())) return;
        const int index = rows_[list_.selected];
        const auto item = w.session().save().item(pouch_, index);
        long v = item.count;
        if (!w.app().askNumber("Quantity (0 removes)", v, 0, w.session().save().pouches()[pouch_].maxCount)) return;
        if (v > 0) {
            w.report(w.session().setItemCount(pouch_, index, static_cast<int>(v)));
            return;
        }
        const int pouch = pouch_;
        w.app().confirm({"Remove item?", w.app().data.itemName(item.id) + " is removed from this pocket.", "Remove",
                         true, [&w, pouch, index] { w.report(w.session().setItemCount(pouch, index, 0)); }});
    }

    void add(Workspace& w) {
        const auto& p = w.session().save().pouches()[pouch_];
        if (!p.canAdd) {
            w.app().toast("Adding to this pocket is blocked to protect story progress.", Tone::Warning);
            return;
        }
        long id = 1, qty = 1;
        if (!w.app().askNumber("Item id", id, 1, w.session().save().limits().item)) return;
        if (!w.app().askNumber("Quantity", qty, 1, p.maxCount)) return;
        const int pouch = pouch_;
        // TODO(data): a pocket membership table would let this be enforced.
        w.app().confirm({"Add to " + std::string(p.name) + "?",
                         w.app().data.itemName(static_cast<u16>(id)) + " x " + std::to_string(qty) +
                             ". Make sure it belongs in this pocket; a wrong pocket can cause problems in-game.",
                         "Add", false, [&w, pouch, id, qty] {
                             w.report(w.session().addItem(pouch, static_cast<u16>(id), static_cast<int>(qty)));
                         }});
    }

    int pouch_ = 0;
    std::vector<int> rows_;
    List list_;
};

}  // namespace

std::unique_ptr<Tab> makeBagTab() { return std::make_unique<BagTab>(); }

}  // namespace app
