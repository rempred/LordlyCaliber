#include "game/army_records.h"
extern void bzero(void *destination, s32 length);

u8 func_00041ec0(void)
{
    u8 used[30];
    s32 index;
    SquadRecord *row;

    bzero(used, sizeof(used));
    for (index = 0; index < 30; index++) {
        row = &g_squad_records[index];
        if (row->flags & 1)
            used[row->number - 1] = 1;
    }
    for (index = 0; index < 30; index++) {
        if (!used[index])
            break;
    }
    return index + 1;
}
