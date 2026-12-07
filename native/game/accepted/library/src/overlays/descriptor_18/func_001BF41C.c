#include "overlays/descriptor_18_panels.h"

Panel *func_001BF41C(u8 id, s16 x, s16 y, u8 mode) {
    s16 x0 = x, y0 = y, x1 = x - 4, y1 = y + 4;
    s16 x2 = x - 60, y2 = y, x3 = x, y3 = y + 40;
    PanelCallback callback;
    u8 flags;
    if (mode) {
        callback = func_001C2CA8;
        flags = 3;
    } else {
        flags = 0;
        callback = func_001BF2E0;
    }
    return func_00051eb0(id | 0x5300, flags, callback, x0, y0, x1, y1, x2, y2, x3, y3);
}
