/*
 * Apply scripted route and idle modes to a MapUnit.
 * Skip legion followers, clear the old path and preserve the current
 * cell as a destination when the site and mode allow it.
 */
#include "game/map_unit.h"
#include "game/stage_site.h"
typedef float f32;
void func_0010746C(void *u);
void func_00131A14(MapUnit *u, s32 a, s32 b) {
    if (u->flags & 0x40) {
        return;
    }
    func_0010746C(u);
    u->bytes_90[2] = 0;
    u->bytes_90[1] = 0;
    u->words_7c[2] = -1;
    u->words_7c[1] = -1;
    u->flags &= ~0x2000;
    u->flags &= ~0x800000;
    if (b == 0 && u->location != -1 && (g_stage_site_records[u->location].flags & 2)) {
        u->flags |= 0x800000;
        u->dest_pos[0] = u->pos[0];
        u->dest_pos[1] = u->pos[1];
        u->dest_pos[2] = u->pos[2];
        u->home_tile = u->map_cell;
    } else {
        u->bytes_90[2] = b;
    }
    u->bytes_90[1] = a;
    if (a == 1 && b == 1) {
        u->bytes_90[0] = 1;
    } else if (a == 2 && b == 2) {
        u->bytes_90[0] = 2;
    } else if (a == 0 && b == 0) {
        u->bytes_90[0] = 0;
    } else {
        u->bytes_90[0] = 3;
    }
}
