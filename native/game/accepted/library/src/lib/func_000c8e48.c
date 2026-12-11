#include "game/army_org_list_cursor.h"

s32 func_000c8e48(ArmyOrgListCursor *c) {
    u16 b = D_800E8700;
    u16 old = c->position;
    if (b & 8) {
        s16 v;
        if (old != 0) {
            v = old - 1;
        } else {
            v = 0;
        }
        c->position = v;
    } else if (b & 4) {
        s16 t = (s16)old < c->last_index;
        c->position = t + old;
    }
    if (c->position < c->first_visible && c->position >= 0) {
        c->first_visible = c->position;
    } else if (c->position >= c->first_visible + c->visible_count) {
        c->first_visible++;
    }
    if (c->position != (s16)old) {
        army_org_play_sound_effect(2);
    }
    return 0;
}
