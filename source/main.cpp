#include <3ds.h>

#include "app/app.hpp"

int main() {
    gfxInitDefault();
    cfguInit();  // system font region
    romfsInit();
    const bool am = R_SUCCEEDED(amInit());  // title listing; absence is reported in the picker
    osSetSpeedupEnable(true);               // New 3DS clock

    {
        app::App application;
        if (application.gfx.init()) application.run();
        application.gfx.exit();
    }

    if (am) amExit();
    romfsExit();
    cfguExit();
    gfxExit();
    return 0;
}
