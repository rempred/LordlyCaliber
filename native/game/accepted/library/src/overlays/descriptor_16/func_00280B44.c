#include "game/ovl16_task.h"

extern s16 D_8022CB90[];
extern float D_801D0774;
extern float D_801D0778;

s32 func_00280B44(u16 message, Task27 *task)
{
    Ovl16Scroll *scroll = (Ovl16Scroll *)((u8 *)task + 0x18);
    s16 next;
    switch (message) {
    case 0x11:
        func_0027CF50(task);
        break;
    case 0x10:
        *(s16 **)task->unk00 = D_8022CB90;
        (*(s16 *)((u8 *)scroll + 0)) = D_801D0774;
        (*(s16 *)((u8 *)scroll + 2)) = D_801D0778;
        D_801D0774 = 25.0f;
        (*(s16 *)((u8 *)scroll + 4)) = 25;
        D_801D0778 = -90.0f;
        (*(s16 *)((u8 *)scroll + 6)) = -90;
        (*(s16 *)((u8 *)scroll + 8)) = 0;
        (*(s16 *)((u8 *)scroll + 10)) = 0;
        (*(s32 *)((u8 *)scroll + 12)) = 0;
        next = 0x103;
        goto set_state;
    case 0x100:
        if ((s16)func_8022BD50(scroll) == 2) {
            task->hE = 9;
            task->hC = 0x105;
            task->state = 0;
        }
        break;
    case 0x101:
        (*(s16 *)((u8 *)scroll + 10)) = 1;
        (*(s16 *)((u8 *)scroll + 4)) = (*(s16 *)((u8 *)scroll + 4));
        (*(s16 *)((u8 *)scroll + 6)) = -90;
        task->state = 0x100;
        break;
    case 0x102:
        (*(s16 *)((u8 *)scroll + 10)) = 0;
        (*(s16 *)((u8 *)scroll + 4)) = 25;
        (*(s16 *)((u8 *)scroll + 6)) = -50;
        task->state = 0x100;
        break;
    case 0x103:
        (*(s16 *)((u8 *)scroll + 10)) = 1;
        (*(s16 *)((u8 *)scroll + 4)) = 25;
        (*(s16 *)((u8 *)scroll + 6)) = -50;
        task->state = 0x100;
        break;
    case 0x104:
        (*(s16 *)((u8 *)scroll + 10)) = 0;
        (*(s16 *)((u8 *)scroll + 4)) = -15;
        (*(s16 *)((u8 *)scroll + 6)) = -10;
        task->state = 0x100;
        break;
    case 0x105:
        break;
    case 0x106:
        task->state = 0x11;
        break;
    }
    return 0;
set_state:
    task->state = next;
    return 0;
}
