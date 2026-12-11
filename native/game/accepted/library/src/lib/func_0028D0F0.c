#include "game/cutscene_sprite_subject.h"
#include "game/cutscene_sprite_rect.h"

extern u8 D_8023DF48[];
extern s32 D_8023DE40;
extern s32 D_8023DE44;
extern void bzero(void *destination, s32 size);
extern void func_00293ABC(s32 left, s32 top, s32 right, s32 bottom);

#define PAIR COMBAT_DRAW_PAIR
#define SYNC() PAIR(pipe_sync, 0)

static inline u32 subject_color(const PanelSpriteSubject *subject) {
    u32 shade = (u8)(subject->subject.pad00[1] * 200 / 255);
    return (shade << 24) | (shade << 16) | (shade << 8) | 255;
}

#define DRAW_STRIP_RECT(x0, y0, x1, y1, step) { \
    SYNC(); \
    PAIR((CUTSCENE_RECT_FIELD(x1, 12) | 0xE4000000) | CUTSCENE_RECT_FIELD(y1, 0), \
         CUTSCENE_RECT_FIELD(x0, 12) | CUTSCENE_RECT_FIELD(y0, 0)); \
    PAIR(0xE1000000, COMBAT_DRAW_FIELD(-CUTSCENE_RECT_ORIGIN(x0, (s16)(x0), step), 16, 16) | \
                 COMBAT_DRAW_FIELD(-CUTSCENE_RECT_ORIGIN(y0, y0, step), 0, 16)); \
    PAIR(0xF1000000, COMBAT_DRAW_FIELD(step, 16, 16) | COMBAT_DRAW_FIELD(step, 0, 16)); \
    SYNC(); \
}

#define TILE_PACKET(high, low) { \
    u32 first = (high); \
    u32 second = (low); \
    CombatDrawCommand *packet = g_display_list_cursor++; \
    packet->first = first; \
    packet->second = second; \
}

#define LOAD_STRIP(address, format, block) { \
    PAIR(image_format, (u32)(address)); \
    TILE_PACKET(format, load_tile); \
    PAIR(tile_sync, 0); \
    TILE_PACKET(block, block_extent); \
    SYNC(); \
    PAIR(tile_word, 0); \
    PAIR(0xF2000000, 0x0009C03C); \
}

void func_0028D0F0(void) {
    s32 left[50], top[50], right[50], bottom[50];
    s32 i;
    PanelSpriteSubject *subject;
    s16 scale;
    PanelPositionState *state;
    u32 pipe_sync, load_tile;
    u32 block_extent;
    u32 tile_sync, image_format, tile_word, load_format, load_block;

    scale = 0x2AA;
    bzero(left, sizeof(left));
    bzero(top, sizeof(top));
    bzero(right, sizeof(right));
    bzero(bottom, sizeof(bottom));
    PAIR(0xDE000000, (u32)D_8023DF48);
    PAIR(0xE200001C, 0x0F0A4000);
    PAIR(0xE7000000, 0);
    state = g_cutscene_panel_position_state;
    if (((u8 *)state)[0x238] == 0) {
        pipe_sync = 0xE7000000;
        load_tile = 0x07000000;
        tile_sync = 0xE6000000;
        image_format = 0xFD500000;
        block_extent = 0x0713F19A;
        tile_word = 0xF5480A00;
        load_format = 0xF5500000;
        load_block = 0xF3000000;

        for (i = 0; i < 50; i++) {
            s32 x, y;
            s32 dx, dy;
            s32 height;
            s32 cell_x, cell_y, origin_x, origin_y;
            s32 first_bottom, second_bottom;
            PanelPositionState *position = g_cutscene_panel_position_state;

            subject = (PanelSpriteSubject *)position->subjects[i];
            if (!subject) {
                continue;
            }

            cell_y = subject->subject.pad00[5];
            cell_x = subject->subject.pad00[4];
            origin_x = ((u8 *)position)[0x244];
            origin_y = ((u8 *)position)[0x245];
            dx = cell_x - origin_x;
            x = D_8023DE40 + dx * 60;
            right[i] = x + 60;
            dy = cell_y - origin_y;
            if (right[i] < -60) {
                goto clear_bounds;
            }
            y = D_8023DE44 + dy * 72;
            bottom[i] = y + 72;
            if (bottom[i] < -72) {
                goto clear_bounds;
            }
            if ((left[i] = x) > 700 || (top[i] = y) > 552) {
clear_bounds:
                left[i] = top[i] = right[i] = bottom[i] = 0;
                continue;
            }

            {
                u32 color = subject_color(subject);
                PAIR(0xFA000000, color);
            }
            SYNC();
            PAIR(0xFD100000, (u32)subject->pixels);
            PAIR(0xE8000000, 0);
            PAIR(0xF5000100, load_tile);
            PAIR(tile_sync, 0);
            PAIR(0xF0000000, 0x073FC000);
            SYNC();

            height = (bottom[i] - top[i]) / 3;
            first_bottom = top[i] + height;
            second_bottom = first_bottom + height;
            LOAD_STRIP(subject->sprite, load_format, load_block);
            DRAW_STRIP_RECT(left[i] * 4, top[i] * 4, right[i] * 4, first_bottom * 4,
                            scale);
            LOAD_STRIP((u8 *)subject->sprite + 0x280, 0xF5500000, 0xF3000000);
            DRAW_STRIP_RECT(left[i] * 4, first_bottom * 4, right[i] * 4, second_bottom * 4,
                            scale);
            LOAD_STRIP((u8 *)subject->sprite + 0x500, 0xF5500000, 0xF3000000);
            DRAW_STRIP_RECT(left[i] * 4, second_bottom * 4, right[i] * 4, bottom[i] * 4,
                            scale);
            SYNC();
        }
    }
    PAIR(0xE7000000, 0);
    PAIR(0xE200001C, 0x0F0A7008);

    for (i = 0; i < 50; i++) {
        subject = (PanelSpriteSubject *)g_cutscene_panel_position_state->subjects[i];
        if (!subject) {
            continue;
        }
        switch ((u16)subject->subject.field2C) {
        case 0x4D:
        case 0x64:
            continue;
        }
        if (left[i] || top[i] || right[i] || bottom[i]) {
            {
                u32 color = subject_color(subject);
                PAIR(0xFA000000, color);
            }
            func_00293ABC(left[i], top[i], right[i], bottom[i]);
        }
    }
}
