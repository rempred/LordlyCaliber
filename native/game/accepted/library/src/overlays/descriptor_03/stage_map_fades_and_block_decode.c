/*
 * Run color fades over the bounds of a map scene slot.
 * func_000f84ac also copies raw data blocks or expands byte runs.
 */
#include "common/bcopy.h"
#include "game/boot_state_slot_callbacks.h"
#include "game/ovl03_block.h"
#include "game/ovl04_window_records.h"
#include "game/rdp_setup_displaylist.h"

typedef struct {
    u16 flags;
    u8 flags2;
    u8 flags3;
    u8 unk04[0x10];
    BootStateSlotCallback update;
    BootStateSlotCallback draw;
    BootStateSlotCallback exit;
    u16 size;
    u8 unk22[2];
    s32 w24;
} CurScene;

typedef struct {
    s32 unknown00;
    Fade channel;
    u8 progress;
    u8 finished;
} MapFade;

typedef struct {
    u8 slot;
    u8 flags;
} MapFadeControl;

extern u8 *D_801AD100;
extern CurScene D_800E7A30;
extern u8 D_800E91D0[];
extern MapFadeControl D_800E7AB8;
extern u8 D_800E7A32;
extern u8 D_800E7AC7;
extern u8 D_800E7ABA;
extern u8 D_800E7ABB;
extern u8 D_800E7ABC;
extern u8 D_800E7ABD;
extern u8 D_800E7ABE;
extern u8 D_800E7ABF;
extern struct { u16 left, top, right, bottom; } D_800E7A36;
extern u16 D_800E7A3E;
extern s16 D_800E7A38;
extern s16 D_800E7A3A;
extern s16 D_800E7A3C;
extern void *gTitleCardDisplayListCursor;

s32 func_0000745C(u16 flags, void *fn, s16 x, s16 y, s16 x2, s16 y2, u16 z);
void bzero(void *p, s32 n);
extern void fade_channel_init_3ch(Fade *channel, s32 r, s32 g, s32 b,
                                  u32 start, u32 end, u32 duration);
extern s32 fade_channel_step_clamp(Fade *channel);
void func_00008A74(s16 a, s16 b, s16 c, s16 d);

void func_000f8004(int id);
void func_000f809c(int slot);
void func_000f82bc(int slot);

s32 func_000f7d80(s32 source_slot, u8 red)
{
    s32 slot = func_0000745C(0xC000, func_000f8004, 0, 0, 0, 0, 0xF000);
    g_state_slot_records[slot].unk89 = 11;
    g_state_slot_records[slot].unk88 = source_slot;
    g_state_slot_records[slot].unk8A = red;
    g_state_slot_records[slot].unk8B = 0;
    g_state_slot_records[slot].unk8C = 0;
    g_state_slot_records[slot].unk8D = 0;
    g_state_slot_records[slot].unk8E = 0xFF;
    g_state_slot_records[slot].unk8F = 0;
    g_state_slot_records[slot].unk97 = 0;
    return slot;
}

s32 func_000f7e5c(s32 source_slot, u8 red)
{
    s32 slot = func_0000745C(0xC000, func_000f8004, 0, 0, 0, 0, 0xF000);
    g_state_slot_records[slot].unk89 = 15;
    g_state_slot_records[slot].unk88 = source_slot;
    g_state_slot_records[slot].unk8A = red;
    g_state_slot_records[slot].unk8B = 0;
    g_state_slot_records[slot].unk8C = 0;
    g_state_slot_records[slot].unk8D = 0;
    g_state_slot_records[slot].unk8E = 0;
    g_state_slot_records[slot].unk8F = 0xFF;
    g_state_slot_records[slot].unk97 = 0;
    return slot;
}

void func_000f7f38(void)
{
    func_0000745C(0xC000, func_000f8004, 0, 0, 0, 0, 0xF000);
}

void func_000F7F74(u8 slot, s16 source_slot, u8 flags, u8 red, u8 green, u8 blue, u8 start, u8 end, u8 duration)
{
    g_state_slot_records[slot].unk88 = source_slot;
    g_state_slot_records[slot].unk89 = flags;
    g_state_slot_records[slot].unk8A = red;
    g_state_slot_records[slot].unk8B = green;
    g_state_slot_records[slot].unk8C = blue;
    g_state_slot_records[slot].unk8D = start;
    g_state_slot_records[slot].unk8E = end;
    g_state_slot_records[slot].unk8F = duration;
}

void func_000f8004(int id)
{
    D_800E7A30.update = func_000f809c;
    D_800E7A30.draw = func_000f82bc;
    D_800E7A30.size = 0x28;
    D_800E7A30.w24 = 0;
    D_800E7A30.flags |= 0x200;
    D_800E7A30.flags2 |= 9;
    D_800E7A30.flags3 |= 0xC;
    bzero(D_800E91D0, 0x28);
    *(s16 *)D_801AD100 = id;
}

void func_000f809c(int slot)
{
    MapFade *fade = (MapFade *)D_801AD100;
    if (fade->finished) {
        u8 *dirty = &D_800E7A32;
        *dirty |= 2;
        return;
    }
    if (D_800E7AB8.flags & 1) {
        if (!(g_state_slot_records[D_800E7AB8.slot].flags & 0x8000)) {
            u8 *dirty = &D_800E7A32;
            *dirty |= 2;
            return;
        }
        if (D_800E7AB8.flags & 8) {
            fade_channel_init_3ch(&fade->channel, D_800E7ABA, D_800E7ABB, D_800E7ABC,
                                  D_800E7ABD, D_800E7ABE, D_800E7ABF);
            D_800E7A3E = 0xF100;
            D_800E7AB8.flags &= ~8;
            D_800E7AC7 &= ~1;
        } else if (fade->progress == 255) {
            D_800E7AC7 |= 1;
            if (D_800E7AB8.flags & 2) fade->finished = 1;
            if (D_800E7AB8.flags & 4) g_state_slot_records[D_800E7AB8.slot].flags2 |= 2;
        } else {
            D_800E7AC7 &= ~1;
        }
        D_800E7A36.left = g_state_slot_records[D_800E7AB8.slot].x;
        D_800E7A36.top = g_state_slot_records[D_800E7AB8.slot].y;
        D_800E7A36.right = g_state_slot_records[D_800E7AB8.slot].x2;
        D_800E7A36.bottom = g_state_slot_records[D_800E7AB8.slot].y2;
        ((MapFade *)D_801AD100)->progress = fade_channel_step_clamp(&((MapFade *)D_801AD100)->channel);
    }
}

void func_000f82bc(int slot)
{
    func_00008A74(D_800E7A36.left, D_800E7A38, D_800E7A3A, D_800E7A3C);
    emit_rdp_setup_displaylist((Gfx **)&gTitleCardDisplayListCursor, &((MapFade *)D_801AD100)->channel);
}

static u32 func_000F8310(u8 *src, u32 size, void *dst)
{
    u32 in = 0;
    u8 fill = 0xFF;
    u32 out = 0;
    u8 control;
    u8 count;
    u8 i;
    while (in < size) {
        count = src[in++];
        control = count;
        if (control < 0x80) {
            count = control + 1;
            for (i = 0; i < count; i++) {
                ((u8 *)dst)[out++] = src[in++];
            }
        } else if (!(control & 0x40)) {
            count = (control & 0x3F) + 2;
            for (i = 0; i < count; i++) {
                ((u8 *)dst)[out++] = 0;
            }
        } else if (!(control & 0x20)) {
            count = (control & 0x1F) + 2;
            for (i = 0; i < count; i++) {
                ((u8 *)dst)[out++] = fill;
            }
        } else {
            fill = src[in++];
            count = (control & 0x1F) + 3;
            for (i = 0; i < count; i++) {
                ((u8 *)dst)[out++] = fill;
            }
        }
    }
    return out;
}

static inline u32 read_size(const u8 *bytes)
{
    return ((u32)bytes[0] << 24) | (bytes[1] << 16) | (bytes[2] << 8) | bytes[3];
}

int func_000F8480(void *source)
{
    return read_size(source);
}

u32 func_000f84ac(void *destination, void *source)
{
    u8 *block = source;
    u32 size = read_size(block + 4);
    u32 result;

    if (size == 0) {
        size = read_size(block);
        bcopy(block + 8, destination, size);
        result = size;
    } else {
        result = func_000F8310((u8 *)source + 8, size, destination);
    }
    return result;
}
