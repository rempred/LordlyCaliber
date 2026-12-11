#include "game/ovl04_window_records.h"
#include "common/syncprintf.h"

extern const char D_800ADF88[];
extern Scene D_800E7A30;
extern u8 D_800C4C10[];
extern u8 **D_800C4BE0;
extern u16 *D_800E8108;
extern u16 *D_800C4BDC;
extern u16 *D_800C4804;
extern u16 *D_800C4C0C;
extern u16 *D_800C4BE8;
extern u16 *D_800C4AD4;
extern u16 *D_800E9BC0;
extern u16 *D_800E7A08;
extern u16 *D_800C4BAC;
extern u16 *D_800C4B24;
extern u16 *D_800E7D6C;
extern u16 *D_800C4C4C;
extern u8 *D_800C47F0[];
extern u16 D_800E79B0;
extern u16 D_800E8100;
extern u16 D_800C4BD0;
extern u16 D_800E79BC;
extern u16 D_800C49D2;
extern u16 D_800E7A24;
extern u16 D_800E797C;
extern u16 D_800C480A;
extern u16 D_800E9BE4;
extern u16 D_800C4B28;
extern u16 D_800C4BB0;
extern u16 D_800E8700;
extern u8 *D_800AF090[];
extern u16 D_800AF0A6[];

s32 func_00007768(s32 slot)
{
    s32 index;
    void **entries = g_state_slot_records[slot].slotsA;

    for (index = 0; index < 10; index++) {
        if (entries[index] == 0) {
            return index;
        }
    }
    func_00023940(D_800ADF88, index);
    for (;;) {
    }
}

static s32 func_000077D4(void)
{
    s32 index;
    void **entries = D_800E7A30.slotsA;

    for (index = 0; index < 10; index++) {
        if (entries[index] == 0) {
            return index;
        }
    }
    return -1;
}

static s32 func_0000780C(s32 slot)
{
    s32 index;
    void **entries = g_state_slot_records[slot].slotsB;

    for (index = 0; index < 10; index++) {
        if (entries[index] == 0) {
            return index;
        }
    }
    return -1;
}

static s32 func_0000785C(void)
{
    s32 index;
    void **entries = D_800E7A30.slotsB;

    for (index = 0; index < 10; index++) {
        if (entries[index] == 0) {
            return index;
        }
    }
    return -1;
}

static void func_00007894(s32 slot)
{
    if (slot == *(u16 *)D_800C4C10) {
        D_800C4BE0 = D_800C47F0;
        D_800E8108 = &D_800E79B0;
        D_800C4BDC = &D_800E8100;
        D_800C4804 = &D_800C4BD0;
        D_800C4C0C = &D_800E79BC;
        D_800C4BE8 = &D_800C49D2;
        D_800C4AD4 = &D_800E7A24;
        D_800E9BC0 = &D_800E797C;
        D_800E7A08 = &D_800C480A;
        D_800C4BAC = &D_800E9BE4;
        D_800C4B24 = &D_800C4B28;
        D_800E7D6C = &D_800C4BB0;
        D_800C4C4C = &D_800E8700;
    } else {
        D_800C4BE0 = D_800AF090;
        D_800E8108 = D_800AF0A6;
        D_800C4BDC = D_800AF0A6;
        D_800C4804 = D_800AF0A6;
        D_800C4C0C = D_800AF0A6;
        D_800C4BE8 = D_800AF0A6;
        D_800C4AD4 = D_800AF0A6;
        D_800E9BC0 = D_800AF0A6;
        D_800E7A08 = D_800AF0A6;
        D_800C4BAC = D_800AF0A6;
        D_800C4B24 = D_800AF0A6;
        D_800E7D6C = D_800AF0A6;
        D_800C4C4C = D_800AF0A6;
    }
}
