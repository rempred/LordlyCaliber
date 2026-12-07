#include "game/cold_boot_loader_79730.h"

extern u16 D_801A70B0[][14];
extern u8 D_80196A81[];

void func_0008240c(s32 x, s32 y)
{
    s32 pair, i, end;
    s32 start;
    u16 *points;
    func_0007e4f0(D_80197AF8->buffer04 + 0xA0, D_80197AF8->buffer04 + 0x4C0, 16, 6, 0);
    for (pair = 0; pair < 40; pair++) {
        Loader79730Path *path;
        points = D_801A70B0[pair];
        if (D_80197AF8->path.active && D_80197AF8->path.pair - 1 == pair) {
            path = &D_80197AF8->path;
            if (path->reverse) {
                while (!points[path->step * 2]) path->step--;
                if (path->visible) { start = path->step; end = 6; }
                else { start = 0; end = path->step; }
            } else {
                while (!points[path->step * 2] && path->step != 6) path->step++;
                if (path->visible) { start = 0; end = path->step; }
                else { start = path->step + 1; end = 6; }
            }
            i = start;
            points += i * 2;
            for (; i <= end; i++) {
                s16 dx = *points++;
                s16 dy = *points++;
                if (!dx) break;
                func_0007e7ac(dx + x, dy + y, 5);
            }
        } else if ((D_80196A81[pair / 8] >> (pair & 7)) & 1) {
            for (i = 0; i < 7; i++) {
                s16 dx = *points++;
                s16 dy = *points++;
                if (!dx) break;
                func_0007e7ac(dx + x, dy + y, 5);
            }
        }
    }
}
