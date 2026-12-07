#include "common/types.h"

extern u8 *D_80196AF8;

static inline u8 find_squad(u8 character)
{
    int index, slot;
    for (index = 0; index < 30; index++) {
        u8 *row = D_80196AF8 + (0x117C + index * 54);
        if (row[3] != 0xFF) {
            for (slot = 0; slot < 9; slot++) {
                if ((row + slot)[4] == character) {
                    return index;
                }
            }
        }
    }
    return 0xFF;
}

s32 func_000be964(u8 character)
{
    int result = 0;
    if ((D_80196AF8 + character * 2)[0x1872] & 8) {
        u8 squad = find_squad(character);
        u8 *row = D_80196AF8 + (0x117C + squad * 54);
        if ((row + row[3])[4] == character) {
            result = 1;
        }
    }
    return result;
}
