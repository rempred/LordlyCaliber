#include "game/map_unit.h"

void *func_000016C4(void *pointer);
extern void *D_80214E80;
extern u8 D_8021962B;
extern u8 D_8021962C;
extern s32 D_801F3658;
extern u8 D_801971F2[];
extern u8 D_80193BD8[];
extern u8 D_80193BF3[];
extern s32 D_80219658;
void D_801B2D2C(void *u);
void func_001A7C2C(void) {
    func_000016C4(D_80214E80);
    if (D_8021962B != 0 || D_8021962C != 0) {
        u8 m = D_801971F2[D_801F3658 * 25];
        if ((D_8021962B != 0 && *(u16 *)(D_80193BD8 + m * 56) != 0) ||
            (D_8021962C != 0 && !(D_80193BF3[m * 56] & 4))) {
            MapUnit *u = g_map_unit_ptrs[D_801F3658];
            D_801B2D2C(u);
            u->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
            u->bytes_90[2] = 0;
            u->bytes_90[1] = 0;
            u->bytes_b8[0] = 0;
            u->words_7c[2] = -1;
            u->words_7c[1] = -1;
            u->dest_pos[0] = u->pos[0];
            u->dest_pos[1] = u->pos[1];
            u->dest_pos[2] = u->pos[2];
            u->home_tile = u->map_cell;
            u->flags &= ~0x2000000;
        }
    }
    D_80219658 = 0;
}
