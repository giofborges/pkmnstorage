// Events: browse the user's own .wc6 files and place them in the game's Wonder
// Card album, so the game itself delivers the gift.
#include "app/workspace.hpp"
#include "core/events.hpp"
#include "platform/fsutil.hpp"
#include "platform/paths.hpp"

namespace app {
namespace {

using namespace ui;

constexpr Rect kArea{8, 34, 304, 160};
constexpr float kRow = 32;

class EventsTab final : public Tab {
public:
    bool update(Workspace& w, const Input& in) override {
        if (!scanned_) scan(w);
        if (list_.update(in, static_cast<int>(cards_.size()), 5)) ask(w);
        if (in.down & KEY_X) scanned_ = false;
        return false;
    }

    void drawTop(Workspace& w, Gfx& g) override {
        const Theme& t = g.theme();
        const auto& save = w.session().save();
        if (!save.wonderCardSlots()) {
            g.paragraph(32, 90, 336, "Event injection is not implemented for this game yet.", type::kBody, t.secondary);
            return;
        }
        int used = 0;
        for (int i = 0; i < save.wonderCardSlots(); ++i) used += save.wonderCardId(i) != 0;
        g.text(8, 40, "Wonder Card album: " + std::to_string(used) + " of " + std::to_string(save.wonderCardSlots()),
               type::kCaption, t.secondary);
        if (cards_.empty()) {
            g.paragraph(32, 90, 336,
                        "No cards found. Copy your .wc6 files to sdmc:/3ds/PKSM/lite/events/gen6/ and press X.",
                        type::kBody, t.secondary);
            return;
        }
        const core::WonderCard& c = cards_[list_.selected];
        g.round({16, 62, 368, 128}, 12, t.surface);
        g.text(28, 72, c.title, type::kHeadline, t.text, Align::Left, 344);
        g.text(28, 96, "Card id " + std::to_string(c.id), type::kCaption, t.secondary);
        g.text(28, 116,
               c.type == 0 ? w.app().data.speciesName(c.species) : w.app().data.itemName(c.item), type::kBody, t.text);
        g.paragraph(28, 142, 344,
                    "Check the card's game and region yourself: compatibility is not verified here.", type::kCaption,
                    t.warning, 2);
    }

    void drawBottom(Workspace& w, Gfx& g, const Input& in) override {
        if (list_.draw(g, in, kArea, kRow, static_cast<int>(cards_.size()), [&](int i, const Rect& r, bool) {
                g.text(r.x + 14, r.y + 8, cards_[i].title, type::kCaption, g.theme().text, Align::Left, r.w - 70);
                g.pill(r.x + r.w - 6, r.y + 7, cards_[i].type == 0 ? "PKMN" : "ITEM", g.theme().accent);
            }))
            ask(w);
        if (g.button(in, Workspace::footer(0), "Rescan (X)")) scanned_ = false;
        if (g.button(in, {93, metric::kFooterY, 175, metric::kFooterH}, "Add to save (A)", ButtonStyle::Primary,
                     !cards_.empty()))
            ask(w);
    }

private:
    void scan(Workspace& w) {
        scanned_ = true;
        cards_.clear();
        if (!w.session().save().wonderCardSlots()) return;
        const std::string dir = std::string(paths::kEvents) + "/gen6";
        for (const auto& e : fsutil::list(dir)) {
            core::Bytes raw;
            core::WonderCard card;
            if (!e.isDir && fsutil::readFile(dir + "/" + e.name, raw, 4096) && core::parseWonderCard6(raw, card)) {
                if (card.title.empty()) card.title = e.name;
                cards_.push_back(std::move(card));
            }
        }
    }

    void ask(Workspace& w) {
        if (list_.selected >= static_cast<int>(cards_.size())) return;
        const core::WonderCard card = cards_[list_.selected];
        w.app().defer([&w, card] {
            w.app().confirm({"Add this event?",
                             card.title + ". It goes into the Wonder Card album; after saving, collect it from the "
                                          "delivery person in a Pokemon Center.",
                             "Add", false, [&w, card] {
                                 if (w.report(w.session().injectWonderCard(card.raw)))
                                     w.app().toast("Card added. Save to keep it.", Tone::Success);
                             }});
        });
    }

    std::vector<core::WonderCard> cards_;
    List list_;
    bool scanned_ = false;
};

}  // namespace

std::unique_ptr<Tab> makeEventsTab() { return std::make_unique<EventsTab>(); }

}  // namespace app
