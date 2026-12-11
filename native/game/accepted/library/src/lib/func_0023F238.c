#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 text[0x118];
    s32 lines;
    s16 x, y;
} Message;
typedef struct {
    u32 image;
    s16 x, y;
} Window;
typedef struct {
    u8 reserved[0x24C];
    Message message;
    Window window;
    u8 reserved_374[0x650 - 0x374];
    u16 flags;
} BootContext;
extern BootContext *D_801EFE48;
extern u16 D_801EFE50[];
void func_0004ef18(void);
void func_00050604(void);
void func_0004ef34(void *, s32, s32);

#define COMMAND(first_word, second_word) { \
    CombatDrawCommand *command = g_display_list_cursor++; \
    command->first = (first_word); \
    command->second = (second_word); \
}
#define COORD(value) ((u32)(s32)((value) * 4.0f) & 0xfff)
#define PIPE_SYNC() COMMAND(0xE7000000, 0)
#define MAX_ZERO(n) ((n) < 0 ? 0 : (n))
#define MIN_HEIGHT(n) ((n) <= 240 ? (n) : 240)

void func_0023F238(void)
{
    BootContext *context = D_801EFE48;
    Message *message = &context->message;
    if (context->flags & 0x10) {
        Window *window = &context->window;
        PIPE_SYNC();
        PIPE_SYNC();
        COMMAND(0xED000000 | COORD(MAX_ZERO(window->x + 48)) << 12 | COORD(MAX_ZERO(window->y + 8)),
                COORD(window->x + 274 == 320 ? 319 : window->x + 274) << 12 |
                COORD(MIN_HEIGHT(window->y + 53) == 240 ? 239 : MIN_HEIGHT(window->y + 53)));
        PIPE_SYNC();
        func_0004ef18();
        func_00050604();
        PIPE_SYNC();
        COMMAND(0xF9000000, 0xFFFFFF01);
        COMMAND(0xE2001E01, 1);
        COMMAND(0xE3001001, 0x8000);
        COMMAND(0xFD100000, (u32)D_801EFE50);
        COMMAND(0xE8000000, 0);
        COMMAND(0xF5000100, 0x07000000);
        COMMAND(0xE6000000, 0);
        COMMAND(0xF0000000, 0x0703C000);
        PIPE_SYNC();
        func_0004ef34(message->text, window->x + message->x, window->y + message->y);
        if (message->lines >= 3) {
            message->y -= 14;
            message->lines--;
        }
        PIPE_SYNC();
        COMMAND(0xE2001E01, 0);
        PIPE_SYNC();
        COMMAND(0xED000000, 0x004FC3BC);
        PIPE_SYNC();
    }
}
