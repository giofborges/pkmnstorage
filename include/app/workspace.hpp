// The editing workspace: four tabs over one EditSession.
#pragma once
#include <memory>

#include "app/app.hpp"
#include "core/legality.hpp"
#include "core/session.hpp"
#include "ui/list.hpp"

namespace app {

class Workspace;

class Tab {
public:
    virtual ~Tab() = default;
    // Returns true when it consumed B.
    virtual bool update(Workspace& w, const ui::Input& in) = 0;
    virtual void drawTop(Workspace& w, ui::Gfx& g) = 0;
    virtual void drawBottom(Workspace& w, ui::Gfx& g, const ui::Input& in) = 0;
};

enum TabId { kStorage = 0, kEditor, kEvents, kBag, kTabCount };

class Workspace final : public Screen {
public:
    Workspace(App& a, platform::SaveSource source, std::unique_ptr<core::SaveFile> save,
              platform::OpenedSave opened);

    void update(App& a, const ui::Input& in) override;
    void drawTop(App& a, ui::Gfx& g) override;
    void drawBottom(App& a, ui::Gfx& g, const ui::Input& in) override;

    App& app() { return app_; }
    core::EditSession& session() { return session_; }
    bool bankAvailable() const { return bankAvailable_; }

    // Slot shown in the editor.
    const core::SlotRef& target() const { return target_; }
    bool hasTarget() const { return hasTarget_; }
    void openEditor(const core::SlotRef& r, bool showLegality);
    bool takeLegalityRequest();
    void showTab(int tab) { tab_ = tab; }
    void requestExit();  // confirms first when there are unsaved changes

    // Toasts the reason when a mutation was refused.
    bool report(const core::Result& r);
    // Footer slots 0..2, left of the save button.
    static ui::Rect footer(int i) { return {4.0f + i * 89, ui::metric::kFooterY, 86, ui::metric::kFooterH}; }

private:
    void requestSave();

    App& app_;
    platform::SaveSource source_;
    std::unique_ptr<core::SaveFile> save_;
    platform::OpenedSave opened_;
    core::Bank bank_;
    bool bankAvailable_ = true;
    core::EditSession session_;
    std::unique_ptr<Tab> tabs_[kTabCount];
    int tab_ = kStorage;
    core::SlotRef target_{core::Area::Game, core::kPartyBox, 0};
    bool hasTarget_ = false;
    bool legalityRequest_ = false;
};

std::unique_ptr<Screen> makeWorkspaceScreen(App& a, platform::SaveSource source,
                                            std::unique_ptr<core::SaveFile> save, platform::OpenedSave opened);
std::unique_ptr<Tab> makeStorageTab();
std::unique_ptr<Tab> makeEditorTab();
std::unique_ptr<Tab> makeEventsTab();
std::unique_ptr<Tab> makeBagTab();

// Shared legality badge: icon shape and words, not colour alone.
void legalityPill(Workspace& w, ui::Gfx& g, const core::Pokemon& p, float right, float y);

}  // namespace app
