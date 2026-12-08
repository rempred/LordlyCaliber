#include "common/types.h"
#include "game/map_unit.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_site.h"

extern u8 D_80213780, D_80213781, D_80213782, D_801F365D, D_801969BA[];
extern s32 D_801F0DE0, D_801F0DE8;
extern volatile s32 D_801F0E00;
extern s32 D_801F3658;
extern void *D_8018F58C;
extern s32 func_0012E950(s32);

void func_00120408(void)
{
    float point[3];
    volatile MapUnit *unit;
    s32 index;

    if (D_80213780) {
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        switch (D_80213781) {
        case 0:
            index = D_80213782;
            goto select_unit;
        case 1:
            func_0012EA80(D_80213782, point);
            D_801F0E00 = D_80213782;
            func_0010D484(point[0], point[1], point[2], D_8018F58C, 0x16);
            break;
        case 2:
            index = D_801969BA[(D_80213782 & 0x7F) * 11];
        select_unit:
            index = func_0012E950(index);
            D_801F0E00 = index;
            unit = g_map_unit_ptrs[index];
            D_801F3658 = index;
            func_0010D484(unit->pos[0], unit->pos[1], unit->pos[2], D_8018F58C, 0x17);
            break;
        default:
            D_801F365D &= ~1;
        }
    }
}
