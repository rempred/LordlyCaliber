#include "common/types.h"

extern u8 D_801976DC[];
extern u8 D_801969B8[];

u8 *func_002247CC(s32 side)
{
    u8 *descriptor = D_801976DC + 12;
    s32 legion_index;
    u8 *first_squad;
    u8 *legion, *base;
    s32 offset;
    if (!side)
        descriptor -= 12;

    legion_index = 0;
    base = D_801969B8 + 2;
    legion = base - 2;
    first_squad = base;
    offset = 0;
    for (; legion_index < 10; legion_index++) {
        if (((u8 *)0x801969B9)[offset] & 1) {
            int group_index = descriptor[0];
            u8 *result = legion;
            u8 *slot = first_squad;
            do {
                if (*slot == group_index)
                    return result;
            } while (++slot < first_squad + 5);
        }
        legion += 11;
        first_squad += 11;
        offset += 11;
    }
    return 0;
}
