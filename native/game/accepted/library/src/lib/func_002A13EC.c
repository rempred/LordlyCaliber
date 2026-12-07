#include "common/types.h"

extern s16 *D_8022A97C;

int func_002A13EC(int source, int animation, int facing, int suppress_match)
{
    s16 *base;
    s16 *table;
    int index;
    int next;
    int end_marker;
    s16 slot;
    int state_key;

    source = (int)((u32)source - 1);
    base = D_8022A97C;
    table = base + base[(s16)((u32)source * 2)];
    index = 0;
    if (*table == -1) {
        goto fail;
    }

    state_key = (u32)animation * 10 + (u32)facing;
    end_marker = -1;
loop:
    slot = (s16)index;
    if (state_key != table[slot]) {
        goto advance;
    }
    if (suppress_match != 0) {
        goto fail;
    }
    return slot;

advance:
    next = (u32)index + 1;
    index = next;
    if (table[(s16)next] != end_marker) {
        goto loop;
    }

fail:
    return -1;
}
