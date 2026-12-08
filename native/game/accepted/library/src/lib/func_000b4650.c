#include "game/army_org.h"

typedef struct {
    s32 n;
    s32 unk4;
    s32 x;
    s32 y;
} Bob87;
typedef struct {
    u8 unk0000[0x10A4];
    Bob87 bob[8];
} Menu87;
extern s16 D_801EF1BC[];

void func_000b4650(s32 x, s32 y, s32 i) {
    Bob87 *b = &((Menu87 *)g_army_org_workspace)->bob[i];
    s32 k = b->n++;
    s32 v = D_801EF1BC[k];
    if (v == 99) {
        b->n = 2;
        v = D_801EF1BC[1];
    }
    b->x = x;
    b->y = y + v;
}
