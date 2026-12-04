#pragma once
#include <3ds.h>

namespace ui {

struct Rect {
    float x, y, w, h;
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct Input {
    u32 down = 0, repeat = 0, held = 0;
    bool touching = false;  // stylus is on the screen
    bool pressed = false;   // touched this frame
    bool released = false;  // lifted this frame
    int startX = 0, startY = 0, x = 0, y = 0, frames = 0;

    void poll() {
        hidScanInput();
        down = hidKeysDown();
        repeat = hidKeysDownRepeat();
        held = hidKeysHeld();
        const bool now = held & KEY_TOUCH;
        pressed = now && !touching;
        released = !now && touching;
        touching = now;
        if (now) {
            touchPosition t;
            hidTouchRead(&t);
            x = t.px;
            y = t.py;
            if (pressed) {
                startX = x;
                startY = y;
                frames = 0;
            }
            ++frames;
        }
    }

    // A tap starts and ends inside the same target.
    bool tapped(const Rect& r) const { return released && r.contains(startX, startY) && r.contains(x, y); }
    bool pressing(const Rect& r) const { return touching && r.contains(startX, startY) && r.contains(x, y); }
    // Fires on contact, then repeats while held: for steppers.
    bool autoRepeat(const Rect& r) const {
        if (!pressing(r)) return false;
        return pressed || (frames > 24 && frames % (frames > 120 ? 2 : 6) == 0);
    }
};

}  // namespace ui
