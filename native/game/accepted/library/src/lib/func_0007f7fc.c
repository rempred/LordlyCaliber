#include "game/cutscene_panels.h"

extern u8 D_801A7814[];
void func_000523b4(s32 value);
s32 event_flag_test(s16 flag);
char *attack_get_name(s32 classId);
void func_0004ef34(void *text, s32 x, s32 y);

void func_0007f7fc(Panel *panel, s32 index)
{
    s32 x, y;
    s32 offsetY;
    s32 classIndex;
    s32 flagHigh;
    s32 endHigh;
    s16 value = ((s16 *)((u8 *)panel + 0x18))[index];

    if (value != 0) {
        x = panel->field2C;
        y = panel->field30;
        func_000523b4(value);
        /* The explicit back edge keeps KMC from hoisting the high-halfword increment. */
        flagHigh = 5 << 16;
        classIndex = 5;
        endHigh = 21 << 16;
        offsetY = 6;
next_flag:
        if (event_flag_test(flagHigh >> 16)) {
            func_0004ef34(attack_get_name(D_801A7814[classIndex - 5]), x + 32, y + offsetY);
            offsetY += 16;
        }
        classIndex++;
        flagHigh += 1 << 16;
        if (flagHigh < endHigh) {
            goto next_flag;
        }
    }
}
