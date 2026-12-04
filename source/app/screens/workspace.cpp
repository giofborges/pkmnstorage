#include "app/workspace.hpp"

#include <3ds.h>

namespace app {

using namespace ui;

Workspace::Workspace(App& a, platform::SaveSource source, std::unique_ptr<core::SaveFile> save,
                     platform::OpenedSave opened)
    : app_(a), source_(std::move(source)), save_(std::move(save)), opened_(std::move(opened)),
      session_(*save_, bank_) {
    std::string problem;
    if (!platform::loadBank(bank_, problem)) {
        bankAvailable_ = false;
        app_.toast(problem, Tone::Danger);
    }
    tabs_[kStorage] = makeStorageTab();
    tabs_[kEditor] = makeEditorTab();
    tabs_[kEvents] = makeEventsTab();
    tabs_[kBag] = makeBagTab();
}

void Workspace::update(App& a, const Input& in) {
    if (in.down & KEY_START) {
        requestSave();
        return;
    }
    if (in.down & KEY_SELECT) tab_ = (tab_ + 1) % kTabCount;
    const bool consumed = tabs_[tab_]->update(*this, in);
    if (!consumed && (in.down & KEY_B)) a.defer([this] { requestExit(); });
}

void Workspace::drawTop(App& a, Gfx& g) {
    const Theme& t = g.theme();
    a.header(source_.title, std::string(platform::originBadge(source_.origin)) + "  " + source_.label + "  |  " +
                                save_->trainerName());
    if (session_.dirty())
        g.pill(392, 9, "Unsaved", t.warning);
    else
        g.pill(392, 9, "No changes", t.success);
    tabs_[tab_]->drawTop(*this, g);
    if (const char* lock = session_.gameLockReason()) {
        g.round({8, 202, 384, 18}, 9, t.surface);
        g.circle(18, 211, 4, t.warning);
        g.text(28, 204, lock, type::kCaption, t.text, Align::Left, 356);
    }
    a.statusBar("START Save   SELECT Next tab   B Back");
}

void Workspace::drawBottom(App& a, Gfx& g, const Input& in) {
    const int picked = g.segmented(in, {4, metric::kTabY, 312, metric::kTabH}, {"Storage", "Editor", "Events", "Bag"}, tab_);
    tabs_[tab_]->drawBottom(*this, g, in);
    if (picked >= 0) a.defer([this, picked] { tab_ = picked; });
    if (g.saveButton(in, session_.dirty(), true)) a.defer([this] { requestSave(); });
}

void Workspace::openEditor(const core::SlotRef& r, bool showLegality) {
    target_ = r;
    hasTarget_ = true;
    legalityRequest_ = showLegality;
    tab_ = kEditor;
}

bool Workspace::takeLegalityRequest() {
    const bool r = legalityRequest_;
    legalityRequest_ = false;
    return r;
}

bool Workspace::report(const core::Result& r) {
    if (!r.ok()) app_.toast(r.why, Tone::Warning);
    return r.ok();
}

void Workspace::requestSave() {
    if (!session_.dirty()) {
        app_.toast("There are no changes to save.");
        return;
    }
    std::string body = session_.saveDirty() ? "Writes to \"" + source_.label + "\" of " + source_.title +
                                                  ". A fresh backup is made first."
                                            : "Writes the Bank. The game save is not touched.";
    if (session_.saveDirty() && session_.bankDirty()) body += " The Bank is saved too.";
    app_.confirm({"Save changes?", body, "Save", false, [this] {
                      aptSetHomeAllowed(false);
                      aptSetSleepAllowed(false);
                      const auto status = platform::commitSession(source_, session_, opened_, app_.progressFor("Saving"));
                      aptSetSleepAllowed(true);
                      aptSetHomeAllowed(true);
                      app_.toast(status.message, status.ok ? Tone::Success : Tone::Danger);
                  }});
}

void Workspace::requestExit() {
    if (!session_.dirty()) {
        app_.pop();
        return;
    }
    app_.confirm({"Discard changes?", "Unsaved edits to this save and the Bank will be lost.", "Discard", true,
                  [this] { app_.pop(); }});
}

std::unique_ptr<Screen> makeWorkspaceScreen(App& a, platform::SaveSource source,
                                            std::unique_ptr<core::SaveFile> save, platform::OpenedSave opened) {
    return std::make_unique<Workspace>(a, std::move(source), std::move(save), std::move(opened));
}

void legalityPill(Workspace& w, Gfx& g, const core::Pokemon& p, float right, float y) {
    const auto report = core::checkLegality(p, w.session().save().limits(), w.app().data);
    const Theme& t = g.theme();
    if (report.illegal())
        g.pill(right, y, "X  Illegal", t.danger);
    else if (report.warned())
        g.pill(right, y, "!  Check", t.warning);
    else
        g.pill(right, y, "OK  Basic checks", t.success);
}

}  // namespace app
