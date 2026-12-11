#include "game/ovl08_marker.h"

void func_00149A10(Ovl08Marker *m) {
    s32 r;
    if (m->step == 0) {
        r = 0;
        if (m->unit->unit_kind == 1) {
            u32 t = m->unit->flags & 0x40;
            r = t == 0;
        }
        m->animation.header.fields.mode = r;
        m->animation.header.fields.class_id = func_001460B8(m->unit, r);
        m->state = 0;
        m->flags &= 0xFBFF;
    }
}
