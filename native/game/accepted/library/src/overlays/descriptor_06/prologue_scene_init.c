/*
 * Install the prologue update, draw and exit callbacks in D_800E7A30.
 * Clear the card scene, start the fade and load the effect images.
 */
#include "game/boot_state_slot_callbacks.h"

typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef struct {
    s16 h0;
    u8 unk02[2];
    s32 w4;
    u8 unk08[4];
    s32 wC;
    u8 unk10[0x74];
    s32 x84;
    u8 x88;
    u8 x89;
    u8 x8A;
    u8 x8B;
} Widget3390;
extern Widget3390 *D_801B3390;
typedef struct {
    u16 flags;
    u8 flags2;
    u8 flags3;
    u8 unk04[2];
    s16 x;
    s16 y;
    s16 x2;
    s16 y2;
    u16 hE;
    u8 unk10[4];
    BootStateSlotCallback update;
    BootStateSlotCallback draw;
    BootStateSlotCallback exit;
    u16 size;
    u8 unk22[2];
    s32 w24;
} CurSceneFA;
typedef struct {
    u8 unk00[0x88];
    u8 b88;
    u8 b89;
    u8 unk8A[0x1E];
} SceneFA;
extern CurSceneFA D_800E7A30;
extern SceneFA g_state_slot_records[];
extern u8 D_800E91D0[];
void func_000ED530(int slot);
extern u8 D_8018F564;
extern u8 D_8018F565;
extern u8 D_8018F56C;
extern u8 D_8018F56D;
void bzero(void *p, s32 n);
s32 func_0000745C(u16 flags, void *fn, s16 x, s16 y, s16 x2, s16 y2, u16 z);
s32 func_000f7d80(s32 source_slot, u8 red);
void *boot_command_stream_dispatch(u32 handle, ...);
void func_000fa788(int slot);
void func_000fafac(int slot);
void func_000fb0d0(int slot);
void func_000fbc80(Widget3390 *p);
void func_000fa5e0(s32 id) {
    D_800E7A30.update = func_000fa788;
    D_800E7A30.draw = func_000fafac;
    D_800E7A30.exit = func_000fb0d0;
    D_800E7A30.size = 0x53C;
    D_800E7A30.w24 = 0;
    D_800E7A30.flags |= 0x200;
    D_800E7A30.flags2 |= 9;
    D_800E7A30.flags3 |= 0xC;
    bzero(D_800E91D0, 0x53C);
    D_801B3390->h0 = id;
    D_801B3390->w4 = 0;
    D_800E7A30.y2 = 0xF0;
    D_800E7A30.x2 = 0x140;
    D_800E7A30.x = 0;
    D_800E7A30.y = 0;
    g_state_slot_records[func_0000745C(0xC000, func_000ED530, 0, 0, 0x140, D_800E7A30.y2, (u16)(D_800E7A30.hE - 3))].b88 = 3;
    g_state_slot_records[D_801B3390->wC = func_000f7d80(id, 0x28)].b89 = 9;
    D_8018F565 = 1;
    D_8018F564 = 0;
    D_8018F56D = 1;
    D_8018F56C = 1;
    boot_command_stream_dispatch(0x209A7B4, 0, -6);
    func_000fbc80(D_801B3390);
}
void func_000fb0d0(int slot);
void func_000fbc80(Widget3390 *o);
