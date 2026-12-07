#include "game/ovl03_map_callbacks.h"
#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/ovl04_window_records.h"

typedef struct { u32 words[22]; } CameraBlock;
typedef struct { s16 slot; u8 pad02[6]; float x, y; u8 pad10[4]; float scale; } MapControl;
typedef struct { u8 code; s8 images[2]; u8 pad03; s8 overlay, resource; u8 pad06[3]; } MapResource;

extern Scene D_800E7A30;
extern u8 D_800E91D0[];
extern MapControl *D_801AB850;
extern CameraBlock D_801AB7F0, *D_8018F58C;
extern s32 D_801AB84C, D_8018F590, D_8018F560, D_8018F568;
extern u8 D_801AB848, D_8018F53C, D_8018F53D, D_8018F53E;
extern u8 D_8018F564, D_8018F565, D_8018F56C, D_8018F56D, D_801936E0;
extern u32 D_8018F530, D_8018F534, D_8018F538;
extern MapResource D_8018F5A3[];
extern float D_8018F814[][3], D_8018F578, D_8018F57C, D_8018F580;
extern void bzero(void *dst, s32 length);
extern void *resource_alloc(u32 size);
extern s32 func_000077D4(void);
extern s32 func_0000785C(void);
extern s32 func_0000745C(s32 flags, void *setup, s32 x, s32 y, s32 right, s32 bottom, s32 depth);
extern void func_00101DDC(void), func_001496F0(void), func_000ecdf8(void);
extern void func_001BAE48(void), func_001C3E0C(void);
extern s32 func_000f7d80(s32 slot, u8 mode);

void func_000ebbb0(int slot)
{
    u8 *pixels;
    s32 i;
    s32 image;
    D_800E7A30.update = func_000ec33c;
    D_800E7A30.draw = func_000ec598;
    D_800E7A30.exit = func_000ec6d4;
    D_800E7A30.size = 0x28;
    D_800E7A30.data = 0;
    D_800E7A30.flags2 |= 8;
    D_800E7A30.flags3 |= 0xD;
    D_800E7A30.flags |= 0x200;
    D_800E7A30.unk0E += 10;
    bzero(D_800E91D0, 0x28);
    D_801AB84C = 0;
    D_801AB848 = 0;
    D_8018F590 = 0;
    D_8018F53C = 0;
    D_8018F53D = 0;
    D_8018F53E = 0;
    D_8018F530 = 0x10000;
    D_8018F534 = 0x10000;
    D_8018F538 = 0x10000;
    D_8018F560 = 0;
    D_8018F564 = 0;
    D_8018F565 = 0;
    D_8018F568 = 0;
    D_8018F56C = 0;
    D_8018F56D = 0;
    D_801AB850->slot = slot;
    D_801AB850->x = 160.0f;
    D_801AB850->y = 120.0f;
    D_801AB850->scale = 256.0f;
    D_8018F58C = resource_alloc(sizeof(CameraBlock));
    D_800E7A30.unk89 = func_000077D4();
    D_800E7A30.slotsA[D_800E7A30.unk89] = D_8018F58C;
    *D_8018F58C = D_801AB7F0;
    D_800E7A30.unk89 = func_0000745C(0xC000, func_000ED530, D_800E7A30.x, D_800E7A30.y,
        D_800E7A30.x2, D_800E7A30.y2, (u16)(D_800E7A30.unk0E - 3));
    g_state_slot_records[D_800E7A30.unk89].unk88 = D_8018F5A3[D_800E7A30.unk88].code;
    g_state_slot_records[D_800E7A30.unk89].unk8A = slot;
    g_state_slot_records[D_800E7A30.unk89].unk8B = 0;
    D_8018F578 = D_8018F814[g_state_slot_records[D_800E7A30.unk89].unk88][0] * 78.20006f;
    D_8018F57C = D_8018F814[g_state_slot_records[D_800E7A30.unk89].unk88][0] * 92.0f;
    D_8018F580 = D_8018F57C / D_8018F578;
    D_800E7A30.unk90[1] = func_0000785C();
    image = D_8018F5A3[D_800E7A30.unk88].images[0];
    if (image >= 0) D_800E7A30.slotsB[D_800E7A30.unk90[1]] = boot_command_stream_dispatch(0x02091E8C, -4, image);
    else D_800E7A30.slotsB[D_800E7A30.unk90[1]] = 0;
    image = D_8018F5A3[D_800E7A30.unk88].images[1];
    if (image >= 0) {
        D_800E7A30.unk90[2] = func_0000785C();
        D_800E7A30.slotsB[D_800E7A30.unk90[2]] = boot_command_stream_dispatch(0x020712EA, image, -3, 0);
        D_800E7A30.unk90[3] = func_0000785C();
        D_800E7A30.slotsB[D_800E7A30.unk90[3]] = boot_command_stream_dispatch(0x020712EA, image, -4, 1);
    } else {
        D_800E7A30.unk90[2] = func_0000785C();
        {
            s32 storageSlot = func_000077D4();
            pixels = resource_alloc(0x10000);
            D_800E7A30.slotsB[D_800E7A30.unk90[2]] = pixels;
            D_800E7A30.slotsA[storageSlot] = pixels;
        }
        for (i = 0; i < 0x10000; i++) *pixels++ = 4;
        D_800E7A30.unk90[3] = func_0000785C();
        {
            s32 storageSlot = func_000077D4();
            pixels = resource_alloc(0x1000);
            D_800E7A30.slotsB[D_800E7A30.unk90[3]] = pixels;
            D_800E7A30.slotsA[storageSlot] = pixels;
        }
        for (i = 0; i < 0x1000; i++) *pixels++ = 4;
    }
    D_800E7A30.unk95 = func_0000785C();
    image = D_8018F5A3[D_800E7A30.unk88].overlay;
    if (image >= 0) D_800E7A30.slotsB[D_800E7A30.unk95] = boot_command_stream_dispatch(0x02092506, -4, image);
    else D_800E7A30.slotsB[D_800E7A30.unk95] = 0;
    D_800E7A30.unk96 = func_0000785C();
    image = D_8018F5A3[D_800E7A30.unk88].resource;
    if (image >= 0) D_800E7A30.slotsB[D_800E7A30.unk96] = boot_command_stream_dispatch(0x021B35B2, 0, -4, image);
    else D_800E7A30.slotsB[D_800E7A30.unk96] = 0;
    func_00101DDC();
    func_001496F0();
    func_000ecdf8();
    boot_command_stream_dispatch(0x0218E9B4, 0, -6);
    boot_command_stream_dispatch(0x0218E9B4, 1, -6);
    boot_command_stream_dispatch(0x0218E9B4, 2, -6);
    boot_command_stream_dispatch(0x0218E9B4, 3, -6);
    boot_command_stream_dispatch(0x0218E9B4, 4, -6);
    boot_command_stream_dispatch(0x0218E9B4, 5, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x14, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x15, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x16, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x17, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x19, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x1A, -6);
    if (D_801936E0) {
        func_001BAE48();
        func_001C3E0C();
    }
    func_000f7d80(slot, 6);
}
