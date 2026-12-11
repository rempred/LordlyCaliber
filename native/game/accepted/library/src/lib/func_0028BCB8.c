#include "game/cutscene_path_turn.h"
#include "game/cutscene_panels.h"

extern void *func_0002CD70(void *dst, int value, unsigned int size);

static inline u8 is_turn(u8 first, u8 second) {
    switch (second & 0xF0) {
    case 0xA0:
        if ((first & 0xF0) == 0xD0) {
            return 0;
        }
        return 1;
    case 0xB0:
        if ((first & 0xF0) == 0xC0) {
            return 0;
        }
        return 1;
    case 0xC0:
        if ((first & 0xF0) == 0xB0) {
            return 0;
        }
        return 1;
    case 0xD0:
        if ((first & 0xF0) == 0xA0) {
            return 0;
        }
        return 1;
    default:
        return 1;
    }
}

void func_0028BCB8(u8 first, u8 second) {
    u16 slot;

    for (slot = 0; slot < 40; slot++) {
        CutscenePathPoints *path = (CutscenePathPoints *)g_cutscene_panel_position_state->subjects[slot + 50];
        u16 cell;
        u8 point;
        u8 from, to;

        if (!path) {
            continue;
        }
        func_0002CD70(path, 0xFF, 0x40);
        from = path->first_directions[0];
        if ((from & 0xF) == 0xF) {
            path->points[0].x = path->columns[0] * 60 + 12;
            path->points[0].y = path->rows[0] * 72 + 10;
            if ((from & 0xF0) == 0xA0) {
                path->points[1].x = path->columns[0] * 60 + 48;
                path->points[1].y = path->rows[0] * 72 + 58;
            } else {
                path->points[1].x = path->columns[0] * 60 + 44;
                path->points[1].y = path->rows[0] * 72 + 62;
            }
            continue;
        }
        func_0028B8D8(from & 0xF0, from & 0xF, 0, 0, path);
        point = 1;
        for (cell = 0; cell < 16; cell++) {
            from = path->first_directions[cell];
            to = path->second_directions[cell];
            if (is_turn(from, to) == 1) {
                add_turn_point(from, to, point, cell, path);
                point++;
            }
            if (*(u8 *)((u32)path + (u32)cell + 0x41) == 0) {
                break;
            }
        }
        func_0028B8D8(to & 0xF0, to & 0xF, point, cell, path);
    }
}
