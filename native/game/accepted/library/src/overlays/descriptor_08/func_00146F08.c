#include "game/ovl08_effect_keys.h"
s32 func_00146F08(u8 *o, Key145 *k, u8 n, u8 end) {
    u8 t = ++o[6];
    s32 lo = 0;
    s32 hi = n - 1;
    s32 done = t >= end;
    while (lo < hi) {
        s32 mid = (lo + hi) / 2;
        s32 m1 = mid + 1;
        if (t < k[m1].t) {
            hi = mid;
        } else {
            lo = m1;
        }
    }
    hi = lo + 1;
    if (lo == n - 1) {
        (*(float *)((u8 *)(o) + (0x20))) = k[lo].x;
        (*(float *)((u8 *)(o) + (0x24))) = k[lo].y;
    } else {
        (*(float *)((u8 *)(o) + (0x20))) = k[lo].x + (k[hi].x - k[lo].x) * (float)(o[6] - k[lo].t) / (float)(k[hi].t - k[lo].t);
        (*(float *)((u8 *)(o) + (0x24))) = k[lo].y + (k[hi].y - k[lo].y) * (float)(o[6] - k[lo].t) / (float)(k[hi].t - k[lo].t);
    }
    return done;
}
