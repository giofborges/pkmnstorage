// Thin citro2d painter: rounded shapes, text and the few shared widgets.
#pragma once
#include <string>
#include <vector>

#include "ui/input.hpp"
#include "ui/theme.hpp"

namespace ui {

enum class Align { Left, Center, Right };
enum class ButtonStyle { Plain, Primary, Destructive };

class Gfx {
public:
    bool init();
    void exit();
    void beginFrame();
    void top();
    void bottom();
    void endFrame();

    const Theme& theme() const { return *theme_; }
    void setDark(bool dark) { theme_ = dark ? &kDark : &kLight; }

    void rect(const Rect& r, u32 color);
    void round(const Rect& r, float radius, u32 color);
    void circle(float x, float y, float radius, u32 color);
    void line(float x0, float y0, float x1, float y1, float width, u32 color);

    float textWidth(const std::string& s, float scale);
    // Truncates with "..." when wider than maxWidth.
    void text(float x, float y, const std::string& s, float scale, u32 color, Align a = Align::Left,
              float maxWidth = 0);
    // Word wrapped; returns the y below the last line.
    float paragraph(float x, float y, float width, const std::string& s, float scale, u32 color, int maxLines = 8);

    // Immediate mode widgets: draw, and report interaction for this frame.
    bool button(const Input& in, const Rect& r, const std::string& label, ButtonStyle style = ButtonStyle::Plain,
                bool enabled = true);
    bool stepper(const Input& in, const Rect& r, const char* glyph);
    // Returns the newly tapped index, or -1.
    int segmented(const Input& in, const Rect& r, const std::vector<std::string>& labels, int selected);
    void pill(float right, float y, const std::string& label, u32 color);
    // The prominent circular save control. Returns true when tapped.
    bool saveButton(const Input& in, bool dirty, bool enabled);
    void progressBar(const Rect& r, float fraction);

private:
    C3D_RenderTarget* top_ = nullptr;
    C3D_RenderTarget* bottom_ = nullptr;
    C2D_TextBuf buf_ = nullptr;
    C2D_TextBuf measure_ = nullptr;  // scratch, so measuring never fills buf_
    const Theme* theme_ = &kLight;
};

}  // namespace ui
