#include "game/cold_boot_task.h"
#include "game/class_sprite.h"

typedef struct {
    u8 buffer[0x100];
    u8 *source;
    u8 *start;
    u8 *cursor;
    s32 length;
    s32 ticks;
    u32 size;
    s32 line;
    s16 x, y;
} BootMessage;

typedef struct {
    u8 reserved[0x240];
    u8 class_id;
    void *resource;
    u16 *pixels;
    BootMessage message;
} BootContext;

extern BootContext *D_801EFE48;
extern u8 D_801F04D0[];

static inline u8 *find_message(u8 *text, u32 size, u8 id)
{
    u32 offset = 0;
    u8 *cursor = text;

    if (offset < size) {
        int marker = '$';
        s32 key = id;
        u32 limit = size;

        do {
            if (*cursor++ == marker) {
                s32 number = (cursor[0] - '0') * 100 + (cursor[1] - '0') * 10
                           + (cursor[2] - '0');
                cursor += 3;
                offset += 3;
                if (key == number)
                    return cursor;
            }
        } while (++offset < limit);
    }
    return D_801F04D0;
}

void func_0023F638(u8 class_id)
{
    BootContext *context = D_801EFE48;
    BootMessage *message;
    void *resource = class_load_sprite(class_id, 0, &context->pixels);

    context->class_id = class_id;
    context->resource = resource;
    message = &D_801EFE48->message;
    message->cursor = message->start = find_message(message->source, message->size, class_id);
    message->length = 0;
    message->ticks = 256;
    message->line = 0;
    message->x = 50;
    message->y = 8;
}
