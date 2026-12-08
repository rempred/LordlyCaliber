#include "game/stage_map_camera.h"
#include "game/map_unit.h"
extern s32 D_801F0E00;
extern s32 D_801F3658;
extern u8 D_801969BA[];
extern s32 D_801F0E04;
s32 func_0012E968(void *);
extern s32 D_801F0DFC;
extern void *D_8018F58C;
extern u8 D_801E900C;
extern char D_801EE1C0[];
extern char D_801EE1E4[];
void func_00118644(u8 a, s32 loc);
s32 D_8017223C(s32 k);
void D_80186190(s32 a, s32 b);
void func_00023940(const char *, ...);
void func_0010B330(void) {
    MapUnit *v;
    MapUnit *u = g_map_unit_ptrs[D_801F3658];
    if (!(*(u32 *)u & 0x40)) {
        v = u;
    } else {
        v = g_map_unit_ptrs[D_801969BA[func_0012E968(u) * 11]];
    }
    func_00118644(u->squad_index, ((u32 *)v)[0x74 / 4]);
    if (D_8017223C(4) != 0) {
        D_801F0DFC = 1;
        D_801F0E00 = D_801F3658;
        D_801F0E04 = *(s32 *)((u8 *)v + 0x74);
        func_0010D484(*(float *)((u8 *)u + 8), *(float *)((u8 *)u + 0xC), *(float *)((u8 *)u + 0x10), D_8018F58C, 0x23);
        D_80186190(0x1D, 1);
    } else if (D_801E900C == 0) {
        D_801E900C = 1;
        func_00023940(D_801EE1C0);
    } else {
        D_801E900C = 0;
        func_00023940(D_801EE1E4);
    }
}
