#include "game/cutscene_path_points.h"

void func_0028B8D8(u8 direction, u8 flags, u8 point, u8 cell, CutscenePathPoints *path) {
    CutscenePointOffsets offsets = D_8023E178;
    s32 index = flags & 7;

    path->points[point].x = path->columns[cell] * 60;
    path->points[point].y = path->rows[cell] * 72;
    if (flags & 8) {
        switch (direction) {
        case 0xA0: path->points[point].y += 18; break;
        case 0xB0: path->points[point].x += 18; break;
        case 0xC0: path->points[point].x -= 18; break;
        case 0xD0: path->points[point].y -= 18; break;
        }
    }
    switch (direction) {
    case 0xA0:
        path->points[point].x += *(u8 *)((u32)index + (u32)offsets.offsets);
        break;
    case 0xB0:
        path->points[point].y += 8 + *(u8 *)((u32)index + (u32)offsets.offsets);
        break;
    case 0xC0:
        path->points[point].x += 60;
        path->points[point].y += 8 + *(u8 *)((u32)index + (u32)offsets.offsets);
        break;
    case 0xD0:
        path->points[point].x += *(u8 *)((u32)index + (u32)offsets.offsets);
        path->points[point].y += 72;
        break;
    }
}
