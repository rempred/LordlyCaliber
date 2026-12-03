#include "game/character_display_records.h"

typedef struct BattleSideSource {
    u8 group_index;
    u8 unknown01[7];
    float value_08;
} BattleSideSource;

typedef struct SoldierPool {
    u16 unknown00;
    u16 max_hp;
    u16 hp[120];
    u8 flags[120];
} SoldierPool;

extern u8 D_801976DC[], D_801976E8[];
extern u8 D_80190F80[], D_801953F0[];
extern const double D_801F6CD0;
extern u8 *func_00224790(int side);
extern int func_0020D444(int hp, int max_hp);

int func_002335E0(int side)
{
    BattleSideSource *source;
    SoldierPool *pool;
    u8 *support;
    u8 *member;
    u8 *end;
    int total;

    if (side == 0) {
        source = (BattleSideSource *)D_801976DC;
        pool = (SoldierPool *)D_80190F80;
    } else {
        source = (BattleSideSource *)D_801976E8;
        pool = (SoldierPool *)D_801953F0;
    }

    support = func_00224790(side);
    if (support && support[2] != source->group_index &&
        __builtin_fabs((double)source->value_08) < D_801F6CD0) {
        total = 0;
        member = D_801971F2[support[2]].members;
        end = member + 5;
        do {
            int index = *member;
            /* Zero is an empty slot. Soldier IDs begin at 100. */
            if (index == 0) {
                continue;
            }
            if (index < 100) {
                continue;
            }
            index -= 100;
            if (pool->hp[index] && !(pool->flags[index] & 4)) {
                total += func_0020D444(pool->hp[index], pool->max_hp);
            }
        } while (++member < end);
        return total;
    }
    return 0;
}
