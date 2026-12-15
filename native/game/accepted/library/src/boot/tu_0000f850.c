#include "game/boot_archive_stream.h"
#include "game/ovl04_window_records.h"

ArcFile D_800AF340;

extern ArcFile D_800AF358;
extern s32 D_800E79A0;

s32 func_0000735C(u16 flags, void *callback, s16 x, s16 y, s16 x2, s16 y2, u16 layer);

u8 *strcpy(u8 *destination, const u8 *source) {
    u8 *cursor = destination;
    while (*source != 0) {
        *cursor++ = *source++;
    }
    *cursor = 0;
    return destination;
}

s32 strcmp(const u8 *left, const u8 *right) {
    u8 left_byte = *left++;
    u8 right_byte = *right++;
    if (left_byte != right_byte) {
        return left_byte - right_byte;
    }
    if (left_byte == 0) {
        return 0;
    }
    return strcmp(left, right);
}

void *memset(void *destination, s32 value, u32 count) {
    u8 *cursor = destination;
    while (count-- != 0) {
        *cursor++ = value;
    }
    return destination;
}

ArcFile *boot_io_open_stream(void *name, const u8 *mode, u8 *buf, s32 size) {
    if (mode[0] == 'r') {
        if (D_800AF340.open) {
            return 0;
        }
        D_800AF340.name = name;
        D_800AF340.extent.buf = buf;
        D_800AF340.extent.size = size;
        D_800AF340.pos = 0;
        return &D_800AF340;
    }
    if (D_800AF358.open) {
        return 0;
    }
    D_800AF358.name = name;
    D_800AF358.extent.buf = buf;
    D_800AF358.extent.size = size;
    D_800AF358.pos = 0;
    return &D_800AF358;
}

s32 boot_io_fread(u8 *destination, s32 size, s32 count, ArcFile *stream) {
    s32 item, byte;
    for (item = 0; item < count; item++) {
        for (byte = 0; byte < size; byte++) {
            if (stream->pos >= stream->extent.size) {
                return item;
            }
            *destination++ = stream->extent.buf[stream->pos++];
        }
    }
    return item;
}

s32 boot_io_fwrite(const u8 *source, s32 size, s32 count, ArcFile *stream) {
    /* KMC needs a mutable cursor type for the retail load and store order. */
    u8 *cursor = (u8 *)source;
    s32 item, byte;
    for (item = 0; item < count; item++) {
        for (byte = 0; byte < size; byte++) {
            if (stream->pos >= stream->extent.size) {
                return item;
            }
            stream->extent.buf[stream->pos++] = *cursor++;
        }
    }
    return item;
}

static void func_0000FA40(void) {
}

s32 ui_set_scroll_window(s32 callback, s16 x, s16 y, s16 height, u16 flags)
{
    s32 slot = func_0000735C(0xC800, (void *)callback, x, y, x, y, 0xF000);

    g_state_slot_records[slot].x2 = g_state_slot_records[slot].x + D_800E79A0 - 1;
    if (g_state_slot_records[slot].x2 >= 320) {
        g_state_slot_records[slot].x2 = 319;
        g_state_slot_records[slot].x = 320 - D_800E79A0;
    }
    if (g_state_slot_records[slot].x < 0) {
        g_state_slot_records[slot].x = 0;
    }
    g_state_slot_records[slot].y2 = g_state_slot_records[slot].y + D_800E79A0 - 1;
    if (g_state_slot_records[slot].y2 >= 240) {
        g_state_slot_records[slot].y2 = 239;
        g_state_slot_records[slot].y = 240 - D_800E79A0;
    }
    if (g_state_slot_records[slot].y < 0) {
        g_state_slot_records[slot].y = 0;
    }
    if (g_state_slot_records[slot].y >= 128) {
        g_state_slot_records[slot].flags2 |= 0x10;
        g_state_slot_records[slot].y -= 28;
        g_state_slot_records[slot].y2 -= 28;
    }
    g_state_slot_records[slot].unk28 = height;
    g_state_slot_records[slot].unk2A = flags;
    return slot;
}

static s32 func_0000FC44(const u8 *text)
{
    s32 count = 0;
    u8 code;

    while ((code = *text++) != 0) {
        text += code >> 7;
        count++;
    }
    return count;
}
