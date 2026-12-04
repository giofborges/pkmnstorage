// Entity editor with a legality sheet. Edits apply to the in-memory save or
// Bank immediately; nothing reaches storage until Save.
#include <algorithm>
#include <cstdio>
#include <functional>

#include "app/workspace.hpp"

namespace app {
namespace {

using namespace ui;
using core::Pokemon;

struct Field {
    std::string label, value;
    long current = 0, min = 0, max = 0;
    long coarse = 10;     // L / R step
    bool wrap = false;    // cyclic choices
    bool typable = true;  // A opens the number pad
    std::function<void(Pokemon&, long)> set;  // empty: read only
};

const char* const kPages[] = {"Main", "IVs", "EVs", "Moves", "Met"};
constexpr int kStatOrder[] = {core::HP, core::Atk, core::Def, core::SpA, core::SpD, core::Spe};
constexpr Rect kRows{8, 60, 304, 135};
constexpr float kRowH = 27;

void refreshPartyStats(const core::GameData& d, Pokemon& p) {
    if (!p.hasPartyData()) return;
    const int level = d.levelFor(p.species(), p.exp());
    u16 stats[core::StatCount];
    if (!level || !d.computeStats(p, level, stats)) return;  // the game recalculates later
    p.setPartyLevel(static_cast<u8>(level));
    p.setPartyStats(stats);
}

std::vector<Field> buildFields(int page, const Pokemon& p, const core::Limits& lim, const core::GameData& d) {
    std::vector<Field> out;
    auto add = [&out](std::string label, std::string value, long cur, long min, long max,
                      std::function<void(Pokemon&, long)> set) -> Field& {
        Field f;
        f.label = std::move(label);
        f.value = std::move(value);
        f.current = cur;
        f.min = min;
        f.max = max;
        f.set = std::move(set);
        out.push_back(std::move(f));
        return out.back();
    };
    auto num = [](long v) { return std::to_string(v); };

    if (page == 0) {
        const int level = d.levelFor(p.species(), p.exp());
        if (level)
            add("Level", num(level), level, 1, 100, [&d](Pokemon& m, long v) {
                u32 exp = 0;
                if (d.expForLevel(m.species(), static_cast<int>(v), exp)) m.setExp(exp);
            });
        else
            add("Level", "needs species data", 0, 0, 0, {});
        add("Experience", num(p.exp()), p.exp(), 0, 1640000, [](Pokemon& m, long v) { m.setExp(static_cast<u32>(v)); })
            .coarse = 1000;
        Field& n = add("Nature", core::natureName(p.nature()), p.nature(), 0, 24,
                       [](Pokemon& m, long v) { m.setNature(static_cast<u8>(v)); });
        n.wrap = true;
        n.coarse = 5;
        n.typable = false;
        Field& s = add("Shiny", p.shiny() ? "Yes *" : "No", p.shiny(), 0, 1,
                       [](Pokemon& m, long v) { m.setShiny(v != 0); });
        s.wrap = true;
        s.coarse = 1;
        s.typable = false;
        const u8 pk = p.pokerus();
        const int state = pk == 0 ? 0 : ((pk & 0xF) ? 1 : 2);
        static const char* const names[] = {"Never", "Infected", "Cured"};
        Field& r = add("Pokerus", names[state], state, 0, 2, [](Pokemon& m, long v) {
            const int strain = (m.pokerus() >> 4) ? (m.pokerus() >> 4) : 1;
            if (v == 0) m.setPokerus(0);
            else if (v == 1) m.setPokerus(static_cast<u8>((strain << 4) | ((strain % 4) + 1)));
            else m.setPokerus(static_cast<u8>(strain << 4));
        });
        r.wrap = true;
        r.coarse = 1;
        r.typable = false;
        add("Held item", d.itemName(p.heldItem()), p.heldItem(), 0, lim.item,
            [](Pokemon& m, long v) { m.setHeldItem(static_cast<u16>(v)); });
    } else if (page == 1 || page == 2) {
        const bool ev = page == 2;
        for (int s : kStatOrder) {
            const int v = ev ? p.ev(s) : p.iv(s);
            add(core::statName(s), num(v), v, 0, ev ? 252 : 31, [s, ev](Pokemon& m, long x) {
                if (ev) m.setEv(s, static_cast<int>(x));
                else m.setIv(s, static_cast<int>(x));
            }).coarse = ev ? 52 : 10;
        }
    } else if (page == 3) {
        for (int i = 0; i < 4; ++i) {
            const std::string n = "Move " + num(i + 1);
            add(n, d.moveName(p.move(i)), p.move(i), 0, lim.move,
                [i](Pokemon& m, long v) { m.setMove(i, static_cast<u16>(v)); });
            add(n + " PP Ups", num(p.ppUps(i)), p.ppUps(i), 0, 3,
                [i](Pokemon& m, long v) { m.setPpUps(i, static_cast<u8>(v)); })
                .coarse = 1;
        }
    } else {
        add("Met level", num(p.metLevel()), p.metLevel(), 0, 100,
            [](Pokemon& m, long v) { m.setMetLevel(static_cast<int>(v)); });
        add("Location id", num(p.metLocation()), p.metLocation(), 0, 65535,
            [](Pokemon& m, long v) { m.setMetLocation(static_cast<u16>(v)); });
        add("Ball id", num(p.ball()), p.ball(), 1, lim.ball, [](Pokemon& m, long v) { m.setBall(static_cast<u8>(v)); });
        add("Year", num(2000 + p.metYear()), p.metYear(), 0, 99,
            [](Pokemon& m, long v) { m.setMetDate(static_cast<u8>(v), m.metMonth(), m.metDay()); })
            .typable = false;
        add("Month", num(p.metMonth()), p.metMonth(), 1, 12,
            [](Pokemon& m, long v) { m.setMetDate(m.metYear(), static_cast<u8>(v), m.metDay()); });
        add("Day", num(p.metDay()), p.metDay(), 1, 31,
            [](Pokemon& m, long v) { m.setMetDate(m.metYear(), m.metMonth(), static_cast<u8>(v)); });
    }
    return out;
}

class EditorTab final : public Tab {
public:
    bool update(Workspace& w, const Input& in) override {
        sync(w);
        if (w.takeLegalityRequest()) legal_ = true;
        const Pokemon p = current(w);
        if (p.empty()) return false;
        if (in.down & KEY_Y) {
            legal_ = !legal_;
            issueList_ = {};
        }
        if (legal_) {
            issueList_.update(in, static_cast<int>(report(w, p).issues.size()), 4);
            if (in.down & KEY_B) {
                legal_ = false;
                return true;
            }
            return false;
        }
        const auto fields = buildFields(page_, p, w.session().save().limits(), w.app().data);
        const int count = static_cast<int>(fields.size());
        if (list_.update(in, count, 5)) w.app().defer([this, &w] { typeValue(w); });
        if (list_.selected < count) {
            const Field& f = fields[list_.selected];
            if (in.repeat & KEY_LEFT) step(w, f, -1);
            if (in.repeat & KEY_RIGHT) step(w, f, +1);
            if (in.repeat & KEY_L) step(w, f, -f.coarse);
            if (in.repeat & KEY_R) step(w, f, +f.coarse);
        }
        if (in.down & KEY_X) {
            page_ = (page_ + 1) % 5;
            list_ = {};
        }
        if (in.down & KEY_B) {
            w.showTab(kStorage);
            return true;
        }
        return false;
    }

    void drawTop(Workspace& w, Gfx& g) override {
        const Theme& t = g.theme();
        const Pokemon p = current(w);
        if (p.empty()) {
            g.text(200, 104, "Pick a Pokemon in Storage", type::kHeadline, t.secondary, Align::Center);
            return;
        }
        const auto& d = w.app().data;
        g.round({8, 40, 188, 158}, 10, t.surface);
        g.text(18, 44, p.nickname().empty() ? d.speciesName(p.species()) : p.nickname(), type::kHeadline, t.text,
               Align::Left, 168);
        g.text(18, 64, d.speciesName(p.species()), type::kCaption, t.secondary, Align::Left, 168);
        const int level = p.hasPartyData() ? p.partyLevel() : d.levelFor(p.species(), p.exp());
        g.text(18, 80, (level ? "Lv. " + std::to_string(level) : std::string("Lv. ?")) + "   " + core::natureName(p.nature()),
               type::kBody, t.text);
        g.text(18, 100, std::string(p.shiny() ? "* Shiny" : "Not shiny") + (p.isEgg() ? "   Egg" : ""), type::kCaption,
               t.secondary);
        for (int i = 0; i < 4; ++i)
            g.text(18, 116 + i * 14, d.moveName(p.move(i)), type::kCaption, t.text, Align::Left, 168);
        g.text(18, 178, "OT " + p.otName() + "  " + std::to_string(p.tid()), type::kCaption, t.secondary, Align::Left, 168);

        g.round({204, 40, 188, 158}, 10, t.surface);
        g.text(214, 44, "Stat", type::kCaption, t.secondary);
        g.text(336, 44, "IV", type::kCaption, t.secondary, Align::Right);
        g.text(382, 44, "EV", type::kCaption, t.secondary, Align::Right);
        int row = 0;
        for (int s : kStatOrder) {
            const float y = 62 + row++ * 17;
            g.text(214, y, core::statName(s), type::kCaption, t.text);
            g.text(336, y, std::to_string(p.iv(s)), type::kCaption, t.text, Align::Right);
            g.text(382, y, std::to_string(p.ev(s)), type::kCaption, t.text, Align::Right);
        }
        g.progressBar({214, 170, 120, 6}, p.evTotal() / 510.0f);
        g.text(382, 166, std::to_string(p.evTotal()) + "/510", type::kCaption, t.secondary, Align::Right);
        legalityPill(w, g, p, 382, 180);
    }

    void drawBottom(Workspace& w, Gfx& g, const Input& in) override {
        const Theme& t = g.theme();
        const Pokemon p = current(w);
        if (p.empty()) {
            g.paragraph(24, 80, 272, "Choose a slot in Storage, then tap Edit.", type::kBody, t.secondary);
            if (g.button(in, Workspace::footer(0), "Storage (B)")) w.showTab(kStorage);
            return;
        }
        if (legal_) {
            drawLegality(w, g, in, p);
            return;
        }
        const int picked = g.segmented(in, {8, 33, 304, 23},
                                       {kPages[0], kPages[1], kPages[2], kPages[3], kPages[4]}, page_);
        if (picked >= 0) {
            page_ = picked;
            list_ = {};
        }
        const auto fields = buildFields(page_, p, w.session().save().limits(), w.app().data);
        const int count = static_cast<int>(fields.size());
        const int visible = static_cast<int>(kRows.h / kRowH);
        list_.clamp(count, visible);
        for (int i = list_.first; i < count && i < list_.first + visible; ++i) {
            const Field& f = fields[i];
            const float y = kRows.y + (i - list_.first) * kRowH;
            const Rect row{kRows.x, y, kRows.w, kRowH - 2};
            const bool sel = i == list_.selected;
            g.round(row, 7, sel ? t.fill : t.surface);
            if (sel) g.round({row.x + 2, y + 5, 4, row.h - 10}, 2, t.accent);
            g.text(row.x + 12, y + 5, f.label, type::kCaption, t.text, Align::Left, 124);
            const Rect value{184, y, 88, kRowH - 2};
            if (in.tapped({row.x, y, 142, row.h})) list_.selected = i;
            if (!f.set) {
                g.text(row.x + row.w - 8, y + 5, f.value, type::kCaption, t.secondary, Align::Right, 160);
                continue;
            }
            g.text(value.x + value.w / 2, y + 5, f.value, type::kCaption, t.text, Align::Center, value.w - 4);
            if (g.stepper(in, {150, y, 34, kRowH - 2}, "-")) { list_.selected = i; step(w, f, -1); }
            if (g.stepper(in, {272, y, 34, kRowH - 2}, "+")) { list_.selected = i; step(w, f, +1); }
            if (in.tapped(value)) {
                list_.selected = i;
                w.app().defer([this, &w] { typeValue(w); });
            }
        }
        if (g.button(in, Workspace::footer(0), "Storage (B)")) w.showTab(kStorage);
        if (g.button(in, Workspace::footer(1), "Revert", ButtonStyle::Plain, changed_))
            w.app().defer([this, &w] {
                w.app().confirm({"Revert this Pokemon?", "Restores it to how it was when you opened it here.", "Revert",
                                 true, [this, &w] {
                                     if (w.report(w.session().put(shown_, original_))) changed_ = false;
                                 }});
            });
        if (g.button(in, Workspace::footer(2), "Legality (Y)", ButtonStyle::Primary)) {
            legal_ = true;
            issueList_ = {};
        }
    }

private:
    // Tracks which slot is open so Revert always refers to the right original.
    void sync(Workspace& w) {
        if (!w.hasTarget()) return;
        const Pokemon p = w.session().get(w.target());
        if (!(shown_ == w.target()) || !loaded_ || (!p.empty() && p.encryptionConstant() != original_.encryptionConstant())) {
            shown_ = w.target();
            original_ = p;
            loaded_ = true;
            changed_ = false;
            legal_ = false;
            list_ = {};
        }
    }

    Pokemon current(Workspace& w) const {
        return w.hasTarget() ? w.session().get(w.target()) : Pokemon();
    }

    core::LegalityReport report(Workspace& w, const Pokemon& p) {
        return core::checkLegality(p, w.session().save().limits(), w.app().data);
    }

    void apply(Workspace& w, const Field& f, long value) {
        if (!f.set) return;
        Pokemon p = current(w);
        if (p.empty()) return;
        f.set(p, value);
        refreshPartyStats(w.app().data, p);
        if (w.report(w.session().put(w.target(), p))) changed_ = true;
    }

    void step(Workspace& w, const Field& f, long delta) {
        long v = f.current + delta;
        if (f.wrap) {
            const long span = f.max - f.min + 1;
            v = f.min + (((v - f.min) % span) + span) % span;
        } else {
            v = std::max(f.min, std::min(f.max, v));
        }
        if (v != f.current) apply(w, f, v);
    }

    void typeValue(Workspace& w) {
        const Pokemon p = current(w);
        if (p.empty()) return;
        const auto fields = buildFields(page_, p, w.session().save().limits(), w.app().data);
        if (list_.selected >= static_cast<int>(fields.size())) return;
        const Field& f = fields[list_.selected];
        if (!f.set || !f.typable) return;
        long v = f.current;
        if (w.app().askNumber(f.label.c_str(), v, f.min, f.max)) apply(w, f, v);
    }

    void drawLegality(Workspace& w, Gfx& g, const Input& in, const Pokemon& p) {
        const Theme& t = g.theme();
        const auto r = report(w, p);
        g.text(10, 36, r.illegal() ? "Illegal parameters found" : r.warned() ? "Worth checking" : "No problems found",
               type::kBody, r.illegal() ? t.danger : r.warned() ? t.warning : t.success);
        if (r.issues.empty())
            g.paragraph(10, 70, 300,
                        "These are basic structural checks. They do not verify encounters, learnsets or events, so "
                        "this is not proof of legality.",
                        type::kCaption, t.secondary);
        issueList_.draw(g, in, {8, 58, 304, 136}, 34, static_cast<int>(r.issues.size()),
                        [&](int i, const Rect& row, bool) {
                            const auto& is = r.issues[i];
                            const bool bad = is.severity == core::Severity::Illegal;
                            g.text(row.x + 12, row.y + 2, std::string(bad ? "X " : "! ") + is.field, type::kCaption,
                                   bad ? t.danger : t.warning);
                            g.text(row.x + 12, row.y + 16, is.text, type::kCaption, t.text, Align::Left, row.w - 18);
                        });
        if (g.button(in, Workspace::footer(0), "Close (B)")) legal_ = false;
    }

    core::SlotRef shown_;
    Pokemon original_;
    bool loaded_ = false, changed_ = false, legal_ = false;
    int page_ = 0;
    List list_, issueList_;
};

}  // namespace

std::unique_ptr<Tab> makeEditorTab() { return std::make_unique<EditorTab>(); }

}  // namespace app
