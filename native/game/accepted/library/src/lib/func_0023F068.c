#include "common/types.h"

typedef struct {
    u8 buffer[0x100];
    u8 *source;
    u8 *start;
    u8 *cursor;
    s32 used, ticks;
    u32 size;
    s32 line;
} BootMessage;

typedef struct {
    u8 reserved[0x24C];
    BootMessage message;
    u8 reserved_368[0x650 - 0x368];
    u16 flags;
} BootContext;

extern BootContext *D_801EFE48;

void func_0023F068(void)
{
    BootMessage *message;
    if (D_801EFE48->flags & 0x20)
        return;
    message = &D_801EFE48->message;
    message->ticks += 256;
    while (message->ticks > 256) {
        u8 *cursor = message->cursor;
        s16 character = *cursor;
        s16 lead = character & 0xFF;
        if (character == 0) {
            message->ticks = 256;
            D_801EFE48->flags |= 0x20;
        } else {
            u32 first = lead & 0xFFFF;
            if (first <= 0x80 || (((u32)(lead - 0xA0) < 0x40) | (first >= 0xFD))) {
                if (character == '@') {
                    message->cursor = cursor + 2;
                    switch (cursor[1]) {
                    case 'c':
                        message->used = 0;
                        break;
                    case 's':
                        message->ticks = -0x800;
                        break;
                    case 'w':
                        message->ticks = -0x2000;
                        break;
                    case 'n':
                        message->buffer[message->used++] = '\n';
                        if (++message->line < 3)
                            message->ticks += 256;
                        break;
                    }
                } else {
                    message->buffer[message->used++] = *message->cursor++;
                }
            } else {
                message->buffer[message->used++] = *message->cursor++;
                message->buffer[message->used++] = *message->cursor++;
            }
        }
        message->ticks -= 256;
    }
    message->buffer[message->used] = 0;
}
