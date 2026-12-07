#include "game/cold_boot_071280.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

typedef struct {
    s16 x[7];
} ColumnPositions;
typedef struct {
    u8 v[29];
} Cycle712;
typedef struct {
    u16 *text;
    s32 last_row;
} TextPage;
extern const ColumnPositions D_801A2528;
extern Cycle712 D_801A2468;
extern TextPage D_801A2C50[];
typedef struct {
    s16 phase;
    u8 timer, flags, frame, pad05[0x1F];
    u8 *texture;
    u8 pad28[0x48];
    u8 page, pad71[3], tab, pad75[7];
    s32 first_row, saved_row, saved_column, alpha;
    s8 step;
    u8 pad8D[3];
    s32 row, visible_rows, last_row, column, last_column;
} NameMenu;
#define MENU ((NameMenu *)D_801951AC)

extern u8 *D_801951AC;
extern void func_000523b4(int);
extern void func_0004ef34(void *, s32, s32);
extern void func_00075300(s32, s32, s32);
extern void func_00057404(s32, s32, s32);
extern void func_000577a0(s32, s32);

#define MENU_FLAGS (*(u32 *)D_801951AC)

static inline void draw_animated_cursor(s32 x, s32 y, u8 active)
{
    Cycle712 frames = D_801A2468;
    s32 frame_offset = 0;
    if (active) {
        frame_offset = frames.v[MENU->frame++];
        if (frame_offset == 99) {
            MENU->frame = 0;
            frame_offset = 0;
        }
    }
    func_000577a0(x + frame_offset, y);
}

void func_000762d8(Panel *panel, s32 slot)
{
    u16 glyphs[11][2];
    ColumnPositions columns = D_801A2528;
    s32 row, column;
    s32 x, y;
    u8 page;
    s16 value;
    for (row = 10; row >= 0; row--) {
        glyphs[row][1] = 0;
    }
    value = ((s16 *)((u32)panel + (u32)slot * sizeof(s16)))[12];
    if (value == 0) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    func_000523b4(value);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)MENU->texture);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)MENU->texture + 0xA0);
    COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x711F156);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400C00, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x17C02C);
    func_00075300(x + 36, y + 8, 2);
    func_00075300(x + 70, y + 8, 3);
    func_00075300(x + 104, y + 10, 4);
    func_00075300(x + 138, y + 10, 5);
    func_00075300(x + 172, y + 10, 6);
    func_00075300(x + 206, y + 10, 7);
    if (MENU->tab == 2) {
        page = 6;
    } else {
        page = MENU->page;
    }
    for (row = 0; row < MENU->visible_rows; row++) {
        s32 index = MENU->first_row + row;
        if (index <= MENU->last_row) {
            s32 row_y;
            u16 *cells = D_801A2C50[page].text + index * 10;
            for (column = 0, row_y = row * 20 + 38; column < 10; column++) {
                glyphs[column][0] = *cells++;
                glyphs[column][1] = 0;
                func_0004ef34(glyphs[column], x + column * 23 + 20, y + row_y);
            }
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00057404(x - 3, y + 24, panel->field34 + 2);
    if (MENU->tab == 2 && MENU->phase == 2) {
        COMBAT_DRAW_PAIR(0xFD100000, (u32)MENU->texture + 0x20);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x7000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)MENU->texture + 0x2E0);
        COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x705F2AB);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5400600, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0xBC01C);
        func_00075300(x + 24, y - 7, 8);
        func_00075300(panel->field34 - 46, y - 7, 9);
    }
    if (MENU->row >= 0) {
        draw_animated_cursor(MENU->column * 23 + x, (MENU->row - MENU->first_row) * 20 + y + 38,
                             (MENU_FLAGS & 0xFFFF0001) == 0x20001);
    } else {
        draw_animated_cursor(
            x + *(const s16 *)((const u8 *)&columns + (u32)MENU->column * sizeof(s16)) - 4, y + 10,
            (MENU_FLAGS & 0xFFFF00FF) == 0x20001);
    }
    if (MENU->last_row >= 5) {
        s32 right = panel->field34 - 4;
        s32 top = panel->field30 + 30;
        s32 bottom = panel->field38 - 12;
        func_000535d0(panel, MENU->first_row, MENU->visible_rows, MENU->last_row, right, top,
                      bottom);
    }
}
