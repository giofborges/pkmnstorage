#include "ui/gfx.hpp"

#include <algorithm>

namespace ui {

bool Gfx::init() {
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)) return false;
    if (!C2D_Init(C2D_DEFAULT_MAX_OBJECTS)) return false;
    C2D_Prepare();
    top_ = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    bottom_ = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    buf_ = C2D_TextBufNew(8192);
    measure_ = C2D_TextBufNew(512);
    return top_ && bottom_ && buf_ && measure_;
}

void Gfx::exit() {
    if (buf_) C2D_TextBufDelete(buf_);
    if (measure_) C2D_TextBufDelete(measure_);
    C2D_Fini();
    C3D_Fini();
}

void Gfx::beginFrame() {
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TextBufClear(buf_);
}

void Gfx::top() {
    C2D_TargetClear(top_, theme_->background);
    C2D_SceneBegin(top_);
}

void Gfx::bottom() {
    C2D_TargetClear(bottom_, theme_->background);
    C2D_SceneBegin(bottom_);
}

void Gfx::endFrame() { C3D_FrameEnd(0); }

void Gfx::rect(const Rect& r, u32 color) { C2D_DrawRectSolid(r.x, r.y, 0, r.w, r.h, color); }

void Gfx::circle(float x, float y, float radius, u32 color) { C2D_DrawCircleSolid(x, y, 0, radius, color); }

void Gfx::line(float x0, float y0, float x1, float y1, float width, u32 color) {
    C2D_DrawLine(x0, y0, color, x1, y1, color, width, 0);
}

// Colours passed here must be opaque: the pieces overlap.
void Gfx::round(const Rect& r, float radius, u32 color) {
    const float k = std::min(radius, std::min(r.w, r.h) / 2);
    rect({r.x + k, r.y, r.w - 2 * k, r.h}, color);
    rect({r.x, r.y + k, r.w, r.h - 2 * k}, color);
    circle(r.x + k, r.y + k, k, color);
    circle(r.x + r.w - k, r.y + k, k, color);
    circle(r.x + k, r.y + r.h - k, k, color);
    circle(r.x + r.w - k, r.y + r.h - k, k, color);
}

float Gfx::textWidth(const std::string& s, float scale) {
    C2D_Text t;
    float w = 0, h = 0;
    C2D_TextBufClear(measure_);
    C2D_TextParse(&t, measure_, s.c_str());
    C2D_TextGetDimensions(&t, scale, scale, &w, &h);
    return w;
}

void Gfx::text(float x, float y, const std::string& s, float scale, u32 color, Align a, float maxWidth) {
    std::string shown = s;
    if (maxWidth > 0 && textWidth(shown, scale) > maxWidth) {
        while (!shown.empty() && textWidth(shown + "...", scale) > maxWidth) {
            // Drop one whole UTF-8 character.
            while (!shown.empty() && (static_cast<unsigned char>(shown.back()) & 0xC0) == 0x80) shown.pop_back();
            if (!shown.empty()) shown.pop_back();
        }
        shown += "...";
    }
    C2D_Text t;
    C2D_TextParse(&t, buf_, shown.c_str());
    C2D_TextOptimize(&t);
    float w = 0, h = 0;
    C2D_TextGetDimensions(&t, scale, scale, &w, &h);
    if (a == Align::Center) x -= w / 2;
    if (a == Align::Right) x -= w;
    C2D_DrawText(&t, C2D_WithColor, x, y, 0, scale, scale, color);
}

float Gfx::paragraph(float x, float y, float width, const std::string& s, float scale, u32 color, int maxLines) {
    std::string line;
    std::size_t pos = 0;
    int lines = 0;
    const float step = 30 * scale + 1;
    while (pos <= s.size() && lines < maxLines) {
        std::size_t end = s.find(' ', pos);
        if (end == std::string::npos) end = s.size();
        const std::string word = s.substr(pos, end - pos);
        const std::string next = line.empty() ? word : line + " " + word;
        if (!line.empty() && textWidth(next, scale) > width) {
            text(x, y, line, scale, color, Align::Left, width);
            y += step;
            ++lines;
            line = word;
        } else {
            line = next;
        }
        pos = end + 1;
    }
    if (!line.empty() && lines < maxLines) {
        text(x, y, line, scale, color, Align::Left, width);
        y += step;
    }
    return y;
}

bool Gfx::button(const Input& in, const Rect& r, const std::string& label, ButtonStyle style, bool enabled) {
    const Theme& t = theme();
    u32 back = t.fill, front = t.accent;
    if (style == ButtonStyle::Primary) { back = t.accent; front = t.onAccent; }
    if (style == ButtonStyle::Destructive) front = t.danger;
    if (!enabled) { back = t.fill; front = t.secondary; }
    const bool down = enabled && in.pressing(r);
    // Tactile feedback: the control sinks slightly under the stylus.
    const Rect d = down ? Rect{r.x + 1, r.y + 1, r.w - 2, r.h - 2} : r;
    if (down && style != ButtonStyle::Primary) back = t.separator;
    round(d, metric::kRadius, back);
    text(d.x + d.w / 2, d.y + d.h / 2 - 15 * type::kBody, label, type::kBody, front, Align::Center, d.w - 6);
    return enabled && in.tapped(r);
}

bool Gfx::stepper(const Input& in, const Rect& r, const char* glyph) {
    round(r, metric::kRadius, in.pressing(r) ? theme().separator : theme().fill);
    text(r.x + r.w / 2, r.y + r.h / 2 - 15 * type::kHeadline, glyph, type::kHeadline, theme().accent, Align::Center);
    return in.autoRepeat(r);
}

int Gfx::segmented(const Input& in, const Rect& r, const std::vector<std::string>& labels, int selected) {
    const Theme& t = theme();
    round(r, r.h / 2, t.fill);
    int hit = -1;
    const float w = r.w / labels.size();
    for (std::size_t i = 0; i < labels.size(); ++i) {
        const Rect s{r.x + i * w, r.y, w, r.h};
        const bool on = static_cast<int>(i) == selected;
        if (on) round({s.x + 2, s.y + 2, s.w - 4, s.h - 4}, (s.h - 4) / 2, t.surface);
        text(s.x + s.w / 2, s.y + s.h / 2 - 15 * type::kCaption, labels[i], type::kCaption, on ? t.text : t.secondary,
             Align::Center, s.w - 4);
        if (in.tapped(s)) hit = static_cast<int>(i);
    }
    return hit;
}

void Gfx::pill(float right, float y, const std::string& label, u32 color) {
    const float w = textWidth(label, type::kCaption) + 16;
    round({right - w, y, w, 16}, 8, theme().fill);
    circle(right - w + 7, y + 8, 3, color);
    text(right - w + 13, y + 2, label, type::kCaption, theme().text);
}

bool Gfx::saveButton(const Input& in, bool dirty, bool enabled) {
    using namespace metric;
    const Theme& t = theme();
    const Rect r{kSaveX - kSaveR - 2, kSaveY - kSaveR - 2, 2 * kSaveR + 4, 2 * kSaveR + 4};
    const bool active = enabled && dirty;
    const float radius = in.pressing(r) ? kSaveR - 2 : kSaveR;
    circle(kSaveX, kSaveY, radius, active ? t.accent : t.fill);
    const u32 ink = active ? t.onAccent : t.secondary;
    // Tray with a downward arrow: readable without colour.
    line(kSaveX, kSaveY - 10, kSaveX, kSaveY + 2, 2.5f, ink);
    line(kSaveX - 5, kSaveY - 3, kSaveX, kSaveY + 3, 2.5f, ink);
    line(kSaveX + 5, kSaveY - 3, kSaveX, kSaveY + 3, 2.5f, ink);
    line(kSaveX - 8, kSaveY + 8, kSaveX + 8, kSaveY + 8, 2.5f, ink);
    if (dirty) {
        circle(kSaveX + 14, kSaveY - 14, 5, t.background);
        circle(kSaveX + 14, kSaveY - 14, 4, t.warning);
    }
    return enabled && in.tapped(r);
}

void Gfx::progressBar(const Rect& r, float fraction) {
    round(r, r.h / 2, theme().fill);
    const float w = std::max(r.h, r.w * std::min(1.0f, std::max(0.0f, fraction)));
    round({r.x, r.y, w, r.h}, r.h / 2, theme().accent);
}

}  // namespace ui
