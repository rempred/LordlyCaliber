#include "game/ovl08_sprite.h"

extern u8 D_801FD9E0[], D_801FD9E4[], D_801FD9E8[], D_801FD9EC[], D_801FD9F0[];

#define FIELD COMBAT_DRAW_FIELD
#define EMIT(word0, word1) \
    { \
        CombatDrawCommand *command = cursor++; \
        command->first = (word0); \
        command->second = (word1); \
    }
#define LOAD_FLAGS \
    ((7u << 24) | FIELD(texture->wrap_t, 18, 2) | FIELD(texture->mask_t, 14, 4) | \
     FIELD(texture->shift_t, 10, 4) | FIELD(texture->wrap_s, 8, 2) | FIELD(texture->mask_s, 4, 4) | \
     FIELD(texture->shift_s, 0, 4))
#define DRAW_FLAGS \
    (FIELD(texture->palette, 20, 4) | FIELD(texture->wrap_t, 18, 2) | FIELD(texture->mask_t, 14, 4) | \
     FIELD(texture->shift_t, 10, 4) | FIELD(texture->wrap_s, 8, 2) | FIELD(texture->mask_s, 4, 4) | \
     FIELD(texture->shift_s, 0, 4))
#define AT_LEAST_ONE(value) ((value) <= 0 ? 1 : (value))
#define ROW_WORDS(tex) ((tex)->width * D_801FD9EC[(tex)->size] / 8)

void func_0014AB50(Ovl08Texture *texture)
{
    CombatDrawCommand *cursor = *texture->cursor;
    if (texture->size == 0) {
        EMIT(FIELD(texture->format, 21, 3) | 0xFD100000, (u32)texture->image);
        EMIT(FIELD(texture->format, 21, 3) | 0xF5100000, LOAD_FLAGS);
        EMIT(0xE6000000, 0);
        {
            CombatDrawCommand *cmd = cursor++;
            s32 numerator, last;
            u32 payload;
            cmd->first = 0xF3000000;
            numerator = 2047 + AT_LEAST_ONE(texture->width >> 4);
            last = (((texture->width * texture->height + 3) >> 2) - 1);
            if (last > 2047)
                last = 2047;
            payload = (FIELD(last, 12, 12) | 0x07000000);
            cmd->second = payload | FIELD(numerator / AT_LEAST_ONE(texture->width >> 4), 0, 12);
        }
        EMIT(0xE7000000, 0);
        EMIT(0xF5000000 | FIELD(texture->format, 21, 3) | FIELD(((texture->width >> 1) + 7) >> 3, 9, 9),
             DRAW_FLAGS);
        EMIT(0xF2000000, FIELD((texture->width - 1) * 4, 12, 12) | FIELD((texture->height - 1) * 4, 0, 12));
    } else {
        CombatDrawCommand *image_command;
        CombatDrawCommand *tile_command;
        CombatDrawCommand *sync_command;
        CombatDrawCommand *load_command;
        image_command = cursor++;
        tile_command = cursor++;
        sync_command = cursor++;
        load_command = cursor++;
        image_command->first =
            0xFD000000 | FIELD(texture->format, 21, 3) | FIELD(D_801FD9E0[texture->size], 19, 2);
        image_command->second = (u32)texture->image;
        tile_command->first =
            0xF5000000 | FIELD(texture->format, 21, 3) | FIELD(D_801FD9E0[texture->size], 19, 2);
        tile_command->second = LOAD_FLAGS;
        sync_command->first = 0xE6000000;
        sync_command->second = 0;
        {
            s32 numerator, last;
            u32 payload;
            load_command->first = 0xF3000000;
            numerator = (2047 + AT_LEAST_ONE(ROW_WORDS(texture)));
            last = (((texture->width * texture->height + D_801FD9E4[texture->size]) >>
                     D_801FD9E8[texture->size]) -
                    1);
            if (last > 2047)
                last = 2047;
            payload = (FIELD(last, 12, 12) | 0x07000000);
            load_command->second = payload | FIELD(numerator / AT_LEAST_ONE(ROW_WORDS(texture)), 0, 12);
        }
        EMIT(0xE7000000, 0);
        EMIT(0xF5000000 | FIELD(texture->format, 21, 3) | FIELD(texture->size, 19, 2) |
                 FIELD((texture->width * D_801FD9F0[texture->size] + 7) >> 3, 9, 9),
             DRAW_FLAGS);
        EMIT(0xF2000000, FIELD((texture->width - 1) * 4, 12, 12) | FIELD((texture->height - 1) * 4, 0, 12));
    }
    *texture->cursor = cursor;
}
