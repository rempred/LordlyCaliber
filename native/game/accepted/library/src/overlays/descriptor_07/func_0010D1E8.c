#include "common/types.h"
#include "game/runtime_unit_source.h"

extern s32 D_801F367C;
extern RuntimeUnitSource *D_801F0CB0[];
struct RuntimeUnit;
void func_801F69FC(struct RuntimeUnit *unit);
s32 func_801DD244(void);

static __inline__ s16 unit_limit(void)
{
    /* Both paths return ten. The short return preserves KMC's result copy. */
    if (func_801DD244()) {
        return 10;
    }
    return 10;
}

s32 func_0010D1E8(void)
{
    s32 index;
    s32 count = 0;
    s32 limit;
    /* The retail frame reserves 16 additional bytes without reading them. */
    u8 frame_padding[16];

    for (index = 0; index < D_801F367C; index++) {
        RuntimeUnitSource *unit = D_801F0CB0[index];
        if ((unit->flags & 1) && unit->source_index < 30) {
            if ((unit->flags & 0x30) == 0x30) {
                count++;
            }
        }
        if (!(unit->flags & 0x11)) {
            func_801F69FC((struct RuntimeUnit *)unit);
        }
    }
    limit = unit_limit();
    if (count >= limit) {
        return 0;
    }
    return limit - count;
}
