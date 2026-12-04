// Scrollable selection list shared by pickers: D-pad / Circle Pad + touch.
#pragma once
#include <algorithm>
#include <functional>

#include "ui/gfx.hpp"

namespace ui {

struct List {
    int selected = 0;
    int first = 0;

    // Returns true when A activates the selection.
    bool update(const Input& in, int count, int visible) {
        if (count <= 0) {
            selected = first = 0;
            return false;
        }
        if (in.repeat & KEY_DOWN) selected = (selected + 1) % count;
        if (in.repeat & KEY_UP) selected = (selected + count - 1) % count;
        clamp(count, visible);
        return in.down & KEY_A;
    }

    void clamp(int count, int visible) {
        selected = std::max(0, std::min(selected, count - 1));
        if (selected < first) first = selected;
        if (selected >= first + visible) first = selected - visible + 1;
        first = std::max(0, std::min(first, std::max(0, count - visible)));
    }

    // Rows: first tap selects, tapping the selected row activates (returns true).
    bool draw(Gfx& g, const Input& in, const Rect& area, float rowH, int count,
              const std::function<void(int index, const Rect& row, bool selected)>& row) {
        const int visible = static_cast<int>(area.h / rowH);
        clamp(count, visible);
        bool activated = false;
        for (int i = first; i < count && i < first + visible; ++i) {
            const Rect r{area.x, area.y + (i - first) * rowH, area.w - 6, rowH - 2};
            const bool sel = i == selected;
            g.round(r, metric::kRadius, sel ? g.theme().fill : g.theme().surface);
            if (sel) g.round({r.x + 2, r.y + 5, 4, r.h - 10}, 2, g.theme().accent);
            row(i, r, sel);
            if (in.tapped(r)) {
                activated = sel;
                selected = i;
            }
        }
        if (count > visible) {
            const float h = area.h * visible / count;
            g.round({area.x + area.w - 3, area.y + (area.h - h) * first / (count - visible), 3, h}, 1.5f,
                    g.theme().separator);
        }
        return activated;
    }
};

}  // namespace ui
