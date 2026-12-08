#include "game/loader_scene.h"
#include "common/types.h"
extern u8 D_8019EE40[], D_80196A58[];
typedef struct { u8 value, padding[0xA7]; } Cell;
extern Cell D_800E8352[], D_800E8354[], D_800E8355[], D_800E835A[], D_800E835B[], D_800E835C[], D_800E835D[];
extern u8 D_8018FC19, *g_cutscene_scene_manager;
extern void *D_8018F500, *D_8018F504, *D_8018F508, *D_8018F50C;
void func_0004e434(void);
void bzero(void *buffer, s32 count);
void *func_00283808(s32 id);
s8 *func_00283B6C(s32 slot);
s8 *func_00283C8C(void);
s32 func_000f9ff8(u8 id, u16 value96, u16 value88, u8 value8B, u8 flag);
void *resource_free(void *pointer);
void *resource_alloc(u32 size);
void func_002A0390(void);

void func_002A0088(s32 id, s32 value, s32 x, s32 y, s32 flag, s32 slot, u8 bits,
                   s32 value96, s32 mode, s32 packed)
{
    s32 cell;
    void **primary = &D_8018F500;
    s16 index;
    s16 *entry;
    cell = 0;
    func_0004e434();
    bzero(D_8019EE40, 8);
    *primary = func_00283808(0x51);
    if (!*primary) {
        *primary = func_00283808(0x52);
        if (!*primary) *primary = func_00283808(0x53);
    }
    if (D_8018FC19 == 2) {
        void *object = func_00283B6C(slot);
        void **secondary = &D_8018F504;
        *secondary = object;
        if (!*secondary) *secondary = D_8018F500;
    }
    D_8018F508 = D_80196A58;
    D_8018F50C = func_00283C8C();
    if (mode == 0) {
        cell = (u8)(y * 16 + x);
    }
    index = func_000f9ff8(id, value96, value, cell, flag);
    if (bits & 1) D_800E8352[index].value |= 0x20;
    if (bits & 2) D_800E8352[index].value |= 0x08;
    if (mode == 1) {
        D_800E8354[index].value = (u8)x >> 8;
        D_800E8355[index].value = (u8)x;
        D_800E835C[index].value = y >> 8;
        D_800E835D[index].value = y;
        D_800E8352[index].value |= 0x40;
    }
    D_800E835A[index].value = packed >> 8;
    D_800E835B[index].value = packed;
    resource_free(((void **)(g_cutscene_scene_manager + 0x1D8))[slot]);
    entry = resource_alloc(6);
    ((s16 **)(g_cutscene_scene_manager + 0x1D8))[slot] = entry;
    entry[0] = index;
    entry[1] = id;
    entry[2] = mode != 1 ? y : 0;
    func_002A0390();
}
