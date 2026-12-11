#include "game/scenario_loader_165fc0.h"
#include "game/dialogue_text.h"
#include "game/ovl16_list.h"
#include "game/rect_0015f964.h"
#include "game/scenario_loader_draw.h"
#include "game/loader_2447a0_texture.h"

typedef struct {
    void *words[4];
} Lookup4;

typedef struct {
    void *words[9];
} Lookup9;

typedef struct {
    Lookup4 labels;
    Lookup4 options;
    Lookup9 descriptions;
    u32 pad44;
    u8 *buffers[2];
} LookupSet;

extern Lookup4 D_80220D74, D_80220D84;
extern Lookup9 D_80220D94;

extern u8 D_80213648[];
extern s32 D_80214F4C;
extern u8 D_8021EEB8[];
extern u8 D_8021EED8[];
extern u8 *D_8021EEF4;
extern u8 D_80220DB8[];
extern u8 D_80220DC0[];
extern u8 D_80220DC8[];
extern u8 D_80220F00;
extern u8 D_80220F01;
extern u8 D_80220F02;


void func_0016C98C(Panel *panel, s32 slot) {
    u8 *context;
    s32 texture_s;
    u32 right_bits, bottom_bits;
    CombatDrawCommand *command;
    PanelList *list;
    void *image, *palette;
    LookupSet tables;
    void *buffer_text;
    s32 right_edge;
    s32 texture_left;
    s32 buffer_y;
    s32 bottom_edge;
    s32 texture_top;
    s32 left;
    s32 category_offset;
    s32 texture_right;
    s32 texture_bottom;
    s32 highlight_left;
    void *first_group_text;
    void *group_text;
    s32 column_base;
    s32 second_base;
    s32 column_right;
    s32 highlight_right;
    s32 highlight_top;
    s32 highlight_bottom;
    s32 entry;
    u16 tick;
    s32 cursor_phase;
    s32 option_y;
    s32 category_x;
    s32 first_group_x;
    s32 group_x;
    s32 buffer_offset;
    s32 top;
    s32 cursor_x;
    s32 cursor_y;
    s8 layout;
    s8 text_layout;
    u8 group_column;
    u8 second_column;
    s32 highlight_alpha;
    s32 row_y;

    tables.labels = D_80220D74;
    tables.options = D_80220D84;
    tables.descriptions = D_80220D94;
    tables.buffers[0] = D_8021EEB8;
    tables.buffers[1] = D_8021EED8;
    if (PANEL_ALPHA(panel, slot) != 0) {
        top = panel->field30;
        left = panel->field2C;
        context = D_8021EEF4;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        cursor_x = 0;
        if (context[0x74] == (s8)panel->field23) {
            s32 phase = D_80214F4C;
            cursor_x = phase < 4 ? phase : 7 - phase;
        }
        layout = (s8)panel->field23;
        cursor_y = 0;
        switch (layout) {
        case 0:
            break;
        case 1:
            cursor_x -= 16;
            cursor_y = D_8021EEF4[0x5F] * 16 + 6;
            row_y = D_8021EEF4[0x61] * 16;
            row_y += 3;
            func_0015F964(left, left + 66, top + row_y, (top + row_y) + 16, D_8021EEF4[0x79]);
            break;
        case 2:
            top += 3;
            category_offset = D_8021EEF4[0x62] * 0x21;
            cursor_x = (cursor_x + (((D_8021EEF4[0x60] % 3) & 0xFF) * 0x21)) - 0x10;
            cursor_y = (((D_8021EEF4[0x60] / 3) & 0xFF) * 0x1E) + 6;
            column_right = (s16)(category_offset + 30);
            highlight_left = left + category_offset;
            func_0015F964(highlight_left, left + column_right, top + 3, top + 19, D_8021EEF4[0x79]);
            second_column = D_8021EEF4[0x63];
            second_base = second_column << 5;
            category_offset = second_base + second_column;
            if (second_column == 2) {
                column_right = category_offset + 40;
            } else {
                column_right = category_offset + 0x1E;
            }
            top += 0x1E;
            goto draw_bounds;
        case 3:
            group_column = D_8021EEF4[0x63];
            column_base = group_column << 5;
            category_offset = column_base + group_column;
            cursor_x = (cursor_x + (((D_8021EEF4[0x60] % 3) & 0xFF) * 0x21)) - 0x10;
            if (group_column == 2) {
                column_right = category_offset + 40;
            } else {
                column_right = category_offset + 0x1E;
            }
            top += 3;
            cursor_y = 6;
draw_bounds:
            highlight_left = left + category_offset;
            highlight_right = left + column_right;
            highlight_alpha = D_8021EEF4[0x79];
            highlight_top = top + 3;
            highlight_bottom = top + 0x13;
            func_0015F964(highlight_left, highlight_right, highlight_top, highlight_bottom, (s32) highlight_alpha);
            break;
        }
        func_000523b4(PANEL_ALPHA(panel, slot));
        text_layout = (s8)panel->field23;
        switch (text_layout) {
        case 0:
            if (D_80220F02 == 0) {
                func_0004ef34(tables.labels.words[0], left + 4, top + 5);
                return;
            }
            func_0004ef34(tables.labels.words[1], left + 4, top + 5);
            func_0004ef34(tables.labels.words[2], left + 4, top + 0x13);
            return;
        case 1:
            entry = 0;
            option_y = 5;
            do {
                if (entry == D_8021EEF4[0x61]) {
                    func_0004fe04(D_80220DB8);
                }
                func_0004ef34(tables.options.words[entry], left + 0xA, top + option_y);
                option_y += 0x10;
                if (entry == D_8021EEF4[0x61]) {
                    func_0004fe04(D_80220DC0);
                }
                entry += 1;
            } while (entry < 4);
            goto draw_cursor;
        case 2:
            entry = 0;
            category_x = 4;
            top = panel->field30 + 3;
            do {
                if (entry == D_8021EEF4[0x62]) {
                    func_0004fe04(D_80220DB8);
                } else if (entry == D_80220F00) {
                    func_0004fe04(D_80220DC8);
                }
                func_0004ef34(tables.descriptions.words[entry], left + category_x, top + 4);
                if (entry == D_8021EEF4[0x62] || entry == D_80220F00) {
                    func_0004fe04(D_80220DC0);
                }
                category_x += 0x21;
                entry += 1;
            } while (entry < 3);
            entry = 0;
            first_group_x = 4;
            do {
                if (entry == D_8021EEF4[0x63]) {
                    func_0004fe04(D_80220DB8);
                } else if (entry == D_80220F01) {
                    func_0004fe04(D_80220DC8);
                }
                if (D_8021EEF4[0x76] != 0) {
                    first_group_text = (&tables.descriptions.words[6])[entry];
                } else {
                    first_group_text = (&tables.descriptions.words[3])[entry];
                }
                func_0004ef34(first_group_text, left + first_group_x, top + 0x22);
                if (entry == D_8021EEF4[0x63] || entry == D_80220F01) {
                    func_0004fe04(D_80220DC0);
                }
                first_group_x += 0x21;
                entry += 1;
            } while (entry < 3);
            goto draw_cursor;
        case 3:
            entry = 0;
            group_x = 4;
            do {
                if (entry == D_8021EEF4[0x63]) {
                    func_0004fe04(D_80220DB8);
                }
                if (D_8021EEF4[0x76] != 0) {
                    group_text = (&tables.descriptions.words[6])[entry];
                } else {
                    group_text = (&tables.descriptions.words[3])[entry];
                }
                func_0004ef34(group_text, left + group_x, top + 4);
                group_x += 0x21;
                if (entry == D_8021EEF4[0x63]) {
                    func_0004fe04(D_80220DC0);
                }
                entry += 1;
            } while (entry < 3);
            goto draw_cursor;
        case 4:
            entry = 0;
            buffer_offset = 5;
            do {
                buffer_text = tables.buffers[entry];
                buffer_y = top + buffer_offset;
                func_0004ef34(buffer_text, left + 6, buffer_y);
                buffer_offset += 16;
                entry += 1;
            } while (entry < 2);
            list = g_panel_list;
            tick = list->fieldD0;
            command = g_display_list_cursor;
            command->first = 0xDE000000;
            command->second = (u32)D_80213648;
            palette = *(u8 **)((u8 *)g_panel_list + 0xCC);
            image = *(u8 **)((u8 *)g_panel_list + 0xC8);
            command++;
            g_display_list_cursor = command;
            cursor_phase = (tick >> 2) & 3;
            func_001520E0((u8 *)palette + 0xA0, (u8 *)image + 0xB20, 64, 16, 2);
            texture_s = cursor_phase;
            texture_s = texture_s << 9;
            right_edge = left + (panel->field34 - panel->field2C);
            bottom_edge = top + (panel->field38 - panel->field30);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            texture_left = right_edge - 20;
            texture_top = bottom_edge - 20;
            texture_right = right_edge - 5;
            right_bits = QUARTER_COORD(texture_right * 4) << 12;
            texture_bottom = bottom_edge - 5;
            bottom_bits = QUARTER_COORD(texture_bottom * 4);
            bottom_bits = (u16)bottom_bits | 0xE4000000;
            COMBAT_DRAW_PAIR(right_bits | bottom_bits,
                (QUARTER_COORD(texture_left * 4) << 12) | QUARTER_COORD(texture_top * 4));
            {
                CombatDrawCommand *origin = g_display_list_cursor++;
                origin->first = 0xE1000000;
                texture_s = (u32)(texture_s - ((s16)(texture_left * 4) < 0 ? NONPOS((s16)(texture_left * 4) * 8) : 0)) << 16;
                origin->second = texture_s;
                if (texture_top * 4 < 0) {
                    origin->second = texture_s | (u16)(-NONPOS((s16)(texture_top * 4) * 8));
                }
            }
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            goto draw_cursor;
        default:
            break;
        }
draw_cursor:
        func_0016D22C(panel, (u8) (s8)panel->field23);
        if (D_8021EEF4[0x5C] != 2 &&
            D_8021EEF4[0x74] == (s8)panel->field23 &&
            func_0005526c(0x1100U) == 0) {
            func_001524F4(0, PANEL_RECT(panel, 1), 0x140, PANEL_RECT(panel, 3));
            func_000577a0(left + cursor_x, top + cursor_y);
        }
    }
}
