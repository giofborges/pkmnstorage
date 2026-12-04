// Application shell: screen stack, confirmation sheet, toast, progress frames.
//
// Frame order: poll input -> screen update -> draw (widgets report taps) ->
// run deferred work -> apply navigation. Anything slow, anything that opens the
// software keyboard and anything that navigates goes through defer().
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/gamedata.hpp"
#include "platform/config.hpp"
#include "platform/saveio.hpp"
#include "ui/gfx.hpp"

namespace app {

constexpr const char* kVersion = "0.1.0";

class App;

class Screen {
public:
    virtual ~Screen() = default;
    virtual void update(App& a, const ui::Input& in) = 0;
    virtual void drawTop(App& a, ui::Gfx& g) = 0;
    virtual void drawBottom(App& a, ui::Gfx& g, const ui::Input& in) = 0;
};

enum class Tone { Neutral, Success, Warning, Danger };

struct Confirm {
    std::string title, body, action;
    bool destructive = false;
    std::function<void()> onConfirm;
};

class App {
public:
    ui::Gfx gfx;
    platform::Config config;
    core::GameData data;

    int run();
    void quit() { running_ = false; }

    void push(std::unique_ptr<Screen> s);
    void replace(std::unique_ptr<Screen> s);
    void pop();
    void defer(std::function<void()> fn) { deferred_.push_back(std::move(fn)); }

    void confirm(Confirm c);
    void toast(const std::string& message, Tone tone = Tone::Neutral);
    // Draws a complete progress frame immediately. Call only from deferred work
    // or update().
    void progress(const char* title, const char* step, float fraction);
    platform::Progress progressFor(const char* title);

    // Returns false when the user cancels.
    bool askText(const char* hint, std::string& value, int maxLen);
    bool askNumber(const char* hint, long& value, long min, long max);

    // Shared chrome for the top screen.
    void header(const std::string& title, const std::string& subtitle);
    void statusBar(const std::string& left);

private:
    void drawOverlays(const ui::Input& in);
    void applyNavigation();
    void refreshStatus();

    std::vector<std::unique_ptr<Screen>> stack_;
    std::vector<std::function<void()>> deferred_;
    std::unique_ptr<Screen> pendingPush_;
    bool pendingPop_ = false;
    std::unique_ptr<Confirm> sheet_;
    float sheetAnim_ = 0;
    std::string toast_;
    Tone toastTone_ = Tone::Neutral;
    int toastFrames_ = 0;
    std::string status_;
    int statusAge_ = 0;
    bool running_ = true;
};

}  // namespace app
