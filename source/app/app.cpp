#include "app/app.hpp"

#include <3ds.h>
#include <sys/statvfs.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "app/screens.hpp"

namespace app {

using namespace ui;

int App::run() {
    hidSetRepeatParameters(20, 5);
    push(makeBootScreen());
    applyNavigation();
    Input in;
    while (running_ && aptMainLoop() && !stack_.empty()) {
        in.poll();
        Screen& screen = *stack_.back();
        // While the sheet is up it owns all input.
        const Input blocked;
        const Input& forScreen = sheet_ ? blocked : in;
        screen.update(*this, forScreen);
        if (statusAge_-- <= 0) refreshStatus();

        gfx.beginFrame();
        gfx.top();
        screen.drawTop(*this, gfx);
        gfx.bottom();
        screen.drawBottom(*this, gfx, forScreen);
        drawOverlays(in);
        gfx.endFrame();

        std::vector<std::function<void()>> work;
        work.swap(deferred_);
        for (auto& fn : work) fn();
        applyNavigation();
    }
    stack_.clear();
    return 0;
}

void App::push(std::unique_ptr<Screen> s) { pendingPush_ = std::move(s); }
void App::replace(std::unique_ptr<Screen> s) {
    pendingPop_ = true;
    pendingPush_ = std::move(s);
}
void App::pop() { pendingPop_ = true; }

void App::applyNavigation() {
    if (pendingPop_ && !stack_.empty()) stack_.pop_back();
    pendingPop_ = false;
    if (pendingPush_) stack_.push_back(std::move(pendingPush_));
}

void App::confirm(Confirm c) {
    sheet_ = std::make_unique<Confirm>(std::move(c));
    sheetAnim_ = 0;
}

void App::toast(const std::string& message, Tone tone) {
    toast_ = message;
    toastTone_ = tone;
    toastFrames_ = tone == Tone::Danger ? 360 : 180;
}

void App::drawOverlays(const Input& in) {
    const Theme& t = gfx.theme();
    if (toastFrames_ > 0) {
        --toastFrames_;
        const u32 dot = toastTone_ == Tone::Success ? t.success
                        : toastTone_ == Tone::Warning ? t.warning
                        : toastTone_ == Tone::Danger ? t.danger : t.accent;
        // Sits above the footer so the save button stays reachable.
        gfx.round({8, 152, 304, 44}, metric::kRadius, t.surface);
        gfx.circle(20, 174, 4, dot);
        gfx.paragraph(32, 158, 272, toast_, type::kCaption, t.text, 3);
    }
    if (!sheet_) return;
    sheetAnim_ += (1.0f - sheetAnim_) * 0.35f;
    gfx.rect({0, 0, metric::kBottomW, metric::kScreenH}, t.scrim);
    const float y = 240 - 168 * sheetAnim_;
    gfx.round({4, y, 312, 176}, 14, t.surface);
    gfx.text(160, y + 10, sheet_->title, type::kHeadline, t.text, Align::Center, 290);
    gfx.paragraph(18, y + 36, 284, sheet_->body, type::kCaption, t.secondary, 5);
    const Rect cancel{14, y + 116, 142, 40}, ok{164, y + 116, 142, 40};
    const bool tapCancel = gfx.button(in, cancel, "Cancel  (B)");
    const bool tapOk = gfx.button(in, ok, sheet_->action + "  (A)",
                                  sheet_->destructive ? ButtonStyle::Destructive : ButtonStyle::Primary);
    // Ignore input on the opening frames so one press cannot confirm by accident.
    if (sheetAnim_ < 0.9f) return;
    if (tapCancel || (in.down & KEY_B)) {
        defer([this] { sheet_.reset(); });
    } else if (tapOk || (in.down & KEY_A)) {
        defer([this] {
            if (!sheet_) return;
            auto fn = sheet_->onConfirm;
            sheet_.reset();
            if (fn) fn();
        });
    }
}

void App::progress(const char* title, const char* step, float fraction) {
    const Theme& t = gfx.theme();
    gfx.beginFrame();
    gfx.top();
    gfx.text(200, 88, title, type::kTitle, t.text, Align::Center);
    gfx.text(200, 118, step, type::kBody, t.secondary, Align::Center);
    gfx.progressBar({100, 148, 200, 8}, fraction);
    gfx.bottom();
    gfx.text(160, 104, "Please do not power off.", type::kBody, t.secondary, Align::Center);
    gfx.endFrame();
}

platform::Progress App::progressFor(const char* title) {
    return [this, title](const char* step, float f) { progress(title, step, f); };
}

bool App::askText(const char* hint, std::string& value, int maxLen) {
    SwkbdState kb;
    char buf[256] = {};
    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, std::min(maxLen, 255));
    swkbdSetHintText(&kb, hint);
    swkbdSetInitialText(&kb, value.c_str());
    if (swkbdInputText(&kb, buf, sizeof buf) != SWKBD_BUTTON_CONFIRM) return false;
    value = buf;
    return true;
}

bool App::askNumber(const char* hint, long& value, long min, long max) {
    SwkbdState kb;
    char buf[16] = {};
    swkbdInit(&kb, SWKBD_TYPE_NUMPAD, 2, 10);
    swkbdSetHintText(&kb, hint);
    if (swkbdInputText(&kb, buf, sizeof buf) != SWKBD_BUTTON_CONFIRM || !buf[0]) return false;
    value = std::min(max, std::max(min, std::strtol(buf, nullptr, 10)));
    return true;
}

void App::header(const std::string& title, const std::string& subtitle) {
    const Theme& t = gfx.theme();
    gfx.rect({0, 0, metric::kTopW, 34}, t.surface);
    gfx.text(metric::kMargin, 2, title, type::kHeadline, t.text, Align::Left, 270);
    gfx.text(metric::kMargin, 19, subtitle, type::kCaption, t.secondary, Align::Left, 270);
    gfx.rect({0, 34, metric::kTopW, 1}, t.separator);
}

void App::refreshStatus() {
    statusAge_ = 120;
    struct statvfs s = {};
    if (statvfs("sdmc:/", &s) != 0) {
        status_ = "SD unavailable";
        return;
    }
    const unsigned long long mb =
        static_cast<unsigned long long>(s.f_bfree) * s.f_frsize / (1024 * 1024);
    char buf[40];
    std::snprintf(buf, sizeof buf, "SD %llu MB free", mb);
    status_ = buf;
}

void App::statusBar(const std::string& left) {
    const Theme& t = gfx.theme();
    gfx.text(metric::kMargin, 224, left, type::kCaption, t.secondary, Align::Left, 260);
    gfx.text(metric::kTopW - metric::kMargin, 224, status_, type::kCaption, t.secondary, Align::Right);
}

}  // namespace app
