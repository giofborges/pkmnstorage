// Design tokens. Contrast figures are checked by tools/contrast.mjs; rerun it
// after changing a colour.
#pragma once
#include <citro2d.h>

namespace ui {

struct Theme {
    u32 background, surface, fill, separator;
    u32 text, secondary;
    u32 accent, onAccent;
    u32 success, warning, danger;
    u32 scrim;
};

constexpr u32 rgb(u32 hex, u32 a = 0xFF) {
    return ((hex >> 16) & 0xFF) | (hex & 0xFF00) | ((hex & 0xFF) << 16) | (a << 24);
}

constexpr Theme kLight{rgb(0xF2F2F7), rgb(0xFFFFFF), rgb(0xE5E5EA), rgb(0xC6C6C8),
                       rgb(0x1C1C1E), rgb(0x55555B),
                       rgb(0x0060C7), rgb(0xFFFFFF),
                       rgb(0x1B6E34), rgb(0x855000), rgb(0xB3261E),
                       rgb(0x000000, 0x70)};

constexpr Theme kDark{rgb(0x000000), rgb(0x1C1C1E), rgb(0x2C2C2E), rgb(0x48484A),
                      rgb(0xF2F2F7), rgb(0xAEAEB2),
                      rgb(0x4DA3FF), rgb(0x001B33),
                      rgb(0x4CD97B), rgb(0xFFB340), rgb(0xFF7A70),
                      rgb(0x000000, 0xA0)};

namespace type {  // citro2d system font scales (1.0 is about 30 px line height)
constexpr float kCaption = 0.40f;
constexpr float kBody = 0.47f;
constexpr float kHeadline = 0.56f;
constexpr float kTitle = 0.72f;
}  // namespace type

namespace metric {
constexpr float kTopW = 400, kBottomW = 320, kScreenH = 240;
constexpr float kMargin = 8, kRadius = 8, kHit = 28;
// Bottom screen bands.
constexpr float kTabY = 2, kTabH = 28;
constexpr float kContentY = 32, kContentBottom = 196;
constexpr float kFooterY = 202, kFooterH = 34;
constexpr float kSaveX = 296, kSaveY = 218, kSaveR = 20;
}  // namespace metric

}  // namespace ui
