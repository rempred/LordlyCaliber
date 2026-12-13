#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/combat_draw_commands.h"

extern CombatDrawCommand *gTitleCardDisplayListCursor;
extern u8 D_801AC940[];
extern u8 D_801ACA00[];
extern u8 D_801ACD10[];
extern u8 D_801AD030[];

#define EMIT(first_word, second_word) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (first_word); \
    command->second = (second_word); \
}

#define DRAW_TEXTURE(image_index, tile_flags, width, height, display_list) { \
    void *image = func_0000978C(0x02093576, 4, -3, image_index); \
    u32 line_words = (width) / 4; \
    EMIT(0xE7000000, 0); \
    EMIT(0xFD100000, (u32)image); \
    EMIT(0xF5100000, 0x07000000 | (tile_flags)); \
    EMIT(0xE6000000, 0); \
    EMIT(0xF3000000, 0x077FF000 | (2048 / line_words)); \
    EMIT(0xE7000000, 0); \
    EMIT(0xF5100000 | (line_words << 9), tile_flags); \
    EMIT(0xF2000000, (((width) - 1) << 14) | (((height) - 1) << 2)); \
    EMIT(0xDE000000, (u32)display_list); \
}

void func_000f6340(void)
{
    DRAW_TEXTURE(0, 0x0001B85D, 32, 64, D_801AC940);
}

void func_000f6474(void)
{
    DRAW_TEXTURE(0, 0x0001B85D, 32, 64, D_801ACA00);
}

void func_000f65a8(void)
{
    DRAW_TEXTURE(4, 0x00094260, 64, 32, D_801ACD10);
}

void func_000f66dc(void)
{
    DRAW_TEXTURE(3, 0x00098250, 32, 64, D_801AD030);
}
