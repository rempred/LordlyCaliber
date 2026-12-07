#include "common/types.h"

extern u8 *D_80196AF8;

typedef struct {
    u8 prefix[0x10D4];
    u8 legions[10][14];
    u8 gap[0x117C - 0x1160];
    u8 squads[30][54];
} Organization;
#define ORGANIZATION ((Organization *)D_80196AF8)
static inline u8 find_legion(u8 squad)
{
    int index, slot;
    for (index = 0; index < 10; index++) {
        u8 *row = D_80196AF8 + (0x10D4 + index * 14);
        if (row[8] != 0) {
            for (slot = 0; slot < 5; slot++) {
                if ((row + slot)[2] == squad) {
                    return index;
                }
            }
        }
    }
    return 0xFF;
}

s32 func_000be898(u8 squad)
{
    int result = 0;
    if (squad < 0x80 && (ORGANIZATION->squads[squad][1] & 8)) {
        int legion = find_legion(squad);
        if (ORGANIZATION->legions[legion][2] == squad) {
            result = 1;
        }
    }
    return result;
}

