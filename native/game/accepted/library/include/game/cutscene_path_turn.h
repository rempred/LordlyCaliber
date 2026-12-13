#ifndef OB64_GAME_CUTSCENE_PATH_TURN_H
#define OB64_GAME_CUTSCENE_PATH_TURN_H

#include "game/cutscene_path_points.h"

void cutscene_panel_set_path_endpoint(u8 direction, u8 flags, u8 point, u8 cell, CutscenePathPoints *path);

static inline void add_turn_point(u8 first, u8 second, u8 point, u8 cell, CutscenePathPoints *path) {
    CutscenePointOffsets offsets = D_8023E178;
    s32 column_offset = 0;
    s32 row_offset = 0;

    switch (first & 0xF0) {
    case 0xA0:
    case 0xD0:
        column_offset = first & 7;
        row_offset = second & 7;
        break;
    case 0xB0:
    case 0xC0:
        column_offset = second & 7;
        row_offset = first & 7;
        break;
    }
    path->points[point].x = path->columns[cell] * 60;
    path->points[point].y = path->rows[cell] * 72;
    path->points[point].x += *(u8 *)((u32)column_offset + (u32)offsets.offsets);
    path->points[point].y += 8 + *(u8 *)((u32)row_offset + (u32)offsets.offsets);
}

#endif
