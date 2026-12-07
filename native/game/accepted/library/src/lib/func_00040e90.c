#include "game/character_record.h"
#include "common/bcopy.h"

extern u8 D_80196A28[];
extern u8 D_801936AA, D_801936AB;
extern void *D_80186FC4[];
extern u8 func_00041e80(void);
extern s32 func_00045df4(s16 index);

void func_00040e90(u8 *destination)
{
    s16 index = 1;
    u8 count;

    D_80193BC0[func_00041e80()].record.name[16] = 0;
    bcopy(D_80193BC0[func_00041e80()].record.name, destination + 8, 17);
    bcopy(D_80196A28, destination + 4, 4);
    destination[2] = D_801936AA;
    destination[1] = D_801936AB;
    count = 0;
    for (; index < 5; index++) {
        if (!func_00045df4(index))
            break;
        count++;
    }
    destination[0] = count;
}

static void *func_00040F70(u8 index)
{
    return D_80186FC4[index];
}
