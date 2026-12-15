/*
 * Army organization window indicators, message parsing and icon pages. PageWorkspace
 * shares the roster's point list at +0x610, three menu pages at +0x1AB8 and the active
 * resource buffer byte at +0x1BD8. The roster list page at +0x134 and the menu page index
 * at +0x1BD0 serve different controls.
 *
 * For new menu entries, keep the usable entries together at the start of each layout. The
 * controller reads the signed x and y fields as action and submenu. Check the icon strip
 * and the label resource for the same image index.
 *
 * Dialog text lives in each window's data allocation. Its first 0x500 bytes hold the text
 * itself, followed by up to 48 row pointers and the paging and choice state used by
 * army_org_update_menu.
 */

#include "common/bcopy.h"
#include "common/types.h"
#include "game/army_org.h"
#include "game/army_org_class_panel_draw.h"
#include "game/army_org_draw_calls.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_squad_panel.h"
#include "game/army_org_window.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/scenario_panel_rect.h"

typedef struct {
    s16 x;
    s16 y;
    u16 flags;
} CursorEntry;

typedef struct {
    u8 text[0x500];
    u8 *rows[48];
    u8 field_5C0, first_row, field_5C2, visible_rows;
    u8 row_count, row_height, end_mode;
} ArmyOrgWindowText;

typedef struct {
    u8 reserved_00[4];
    s16 x;
    s16 y;
    u8 image_index;
    u8 reserved_09;
} ListElement;

typedef struct {
    ListElement elements[8];
    s32 selected;
    s32 count;
    s32 resource_index;
} ListPage;

typedef struct {
    s8 resource_index;
    u8 elements[8][3];
} PageData;

typedef struct {
    ArmyOrgPanelAssets atlas;
    u8 reserved_00C[0x30 - 0xC];
    u8 *first_palette;
    u8 *first[2];
    u8 *second_palette;
    u8 *second[2];
    u8 reserved_048[8];
    void *first_copy;
    void *second_copy;
    u8 reserved_058[4];
    u8 *cursor_texture;
    u8 *backdrop;
    u8 reserved_064[0x78 - 0x64];
    s32 saved_selection;
    u8 reserved_07C[0x9A - 0x7C];
    u8 field_09A;
    u8 reserved_09B[7];
    u8 field_0A2, reserved_0A3;
    u16 flags;
    u8 reserved_0A6[0x12C - 0xA6];
    u16 frame;
    u8 reserved_12E[0x19E - 0x12E];
    u16 field_19E;
    u8 reserved_1A0[0x610 - 0x1A0];
    CursorEntry *entries;
    s16 base_x, base_y;
    u8 reserved_618[0x64C - 0x618];
    s32 cursor_index;
    u8 reserved_650[0x10B8 - 0x650];
    u8 field_10B8;
    u8 reserved_10B9[0x10C6 - 0x10B9];
    u16 field_10C6;
    u8 reserved_10C8[0x1AB8 - 0x10C8];
    ListPage pages[3];
    s16 field_1BCC;
    u8 reserved_1BCE[2];
    s32 page_index;
    u8 reserved_1BD4[4];
    u8 active;
} PageWorkspace;

/* The two resource keys select tables of keys for individually loaded entries. */
enum { FIRST_TABLE_KEY = 0x01DEA00A, SECOND_TABLE_KEY = 0x01DEC07C };

CombatDrawCommand data_000db980[] = {
    { 0xE200001C, 0x005041C8 },
    { 0xFC323864, 0xFF73FFFF },
    { 0xE3000C00, 0x00080000 },
    { 0xE3001001, 0x00000000 },
    { 0xE3001201, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
s32 D_801EEF50[] = { 10, -8, -4, -8, 10, -8, -4, -8 };
CombatDrawVertex D_801EEF70[] = {
    { -30, -16, 0, 0, 4032, 4032, { 0, 0, 0, 255 } },
    { 10, 24, 0, 0, 4032, 0, { 0, 0, 0, 255 } },
    { 82, 0, 0, 0, 0, 0, { 0, 0, 0, 255 } },
    { 42, -40, 0, 0, 0, 4032, { 0, 0, 0, 255 } },
};
CombatDrawCommand D_801EEFB0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3001001, 0x00008000 },
    { 0xD7000002, 0x80008000 },
    { 0xFA000000, 0xFFFFFFFF },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand s_page_commands[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3001001, 0x00008000 },
    { 0xE200001C, 0x0F0A7008 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xFA000000, 0xFFFFFFFF },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};
static PageData D_801EF018[] = {
    { 1, { { 0, 4, 0 }, { 2, 2, 1 }, { 30, 7, 3 }, { 5, 5, 4 }, { 7, 0xFF, 5 }, { 8, 0xFF, 6 }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF } } },
    { 1, { { 0, 4, 0 }, { 2, 2, 1 }, { 4, 3, 2 }, { 30, 7, 3 }, { 5, 5, 4 }, { 7, 0xFF, 5 }, { 8, 0xFF, 6 }, { 0xFF, 0xFF, 0xFF } } },
    { 3, { { 1, 0xFF, 0 }, { 9, 0xFF, 1 }, { 10, 0xFF, 2 }, { 11, 0xFF, 3 }, { 32, 0xFF, 4 }, { 12, 0xFF, 5 }, { 13, 0xFF, 6 }, { 14, 0xFF, 7 } } },
    { 4, { { 3, 0xFF, 0 }, { 15, 0xFF, 1 }, { 16, 0xFF, 2 }, { 17, 0xFF, 3 }, { 18, 0xFF, 4 }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF } } },
    { 2, { { 19, 0xFF, 0 }, { 22, 0xFF, 1 }, { 20, 0xFF, 2 }, { 21, 0xFF, 3 }, { 23, 0xFF, 4 }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF } } },
    { 6, { { 24, 0xFF, 0 }, { 25, 0xFF, 1 }, { 27, 0xFF, 2 }, { 28, 0xFF, 3 }, { 29, 0xFF, 4 }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF } } },
    { 7, { { 18, 0xFF, 0 }, { 18, 0xFF, 1 }, { 18, 0xFF, 2 }, { 18, 0xFF, 3 }, { 18, 0xFF, 4 }, { 18, 0xFF, 5 }, { 18, 0xFF, 6 }, { 18, 0xFF, 7 } } },
    { 5, { { 31, 0xFF, 0 }, { 26, 0xFF, 1 }, { 6, 0xFF, 2 }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF } } },
    { 8, { { 0xFF, 0xFF, 0 }, { 0xFF, 0xFF, 1 }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF } } },
    { 5, { { 31, 0xFF, 0 }, { 6, 0xFF, 2 }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF } } },
};
static u8 s_page_padding[4] = { 0 };
static CombatDrawVertex D_801EF118[] = {
    { 0, 0, 0, 0, 0, 4032, { 0, 0, 0, 255 } },
    { 0, 0, 0, 0, 0, 0, { 0, 0, 0, 255 } },
    { 0, 0, 0, 0, 4032, 0, { 0, 0, 0, 255 } },
    { 0, 0, 0, 0, 4032, 4032, { 0, 0, 0, 255 } },
};
static u8 s_page_vertex_padding[8] = { 0 };
s32 D_801EF160[] = { 4, 4, 2, 4, 1, 1, 1, 1, 1, 1 };

extern CombatDrawCommand D_06005CD8[];
extern CombatDrawCommand D_06003818[];
extern u8 D_060036F0[];
extern CombatDrawCommand D_06003960[];
extern u8 D_06003878[];
extern CombatDrawCommand D_06003690[];
extern u8 D_060034C0[];
extern const char D_801EFA24[];
extern const u8 *const D_8019A380;
extern s32 D_801939DC[];
extern u8 D_800E9C0E;
extern u8 D_06006420[];
extern u8 D_06005B38[];
extern u8 D_06005B78[];

u8 *army_org_find_window(s32 id);
u8 func_000c1578(u16 squad, u16 slot);
extern void *resource_alloc(u32 bytes);
extern void panel_load_text_bank_entry(u8 *destination, s32 bank, s32 entry);
extern int sprintf(char *destination, const char *format, ...);
void *resource_free(void *pointer);
u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *destination, u32 key);
void *resource_load_decompressed(u32 key);

#define PAGE_WORKSPACE ((PageWorkspace *)g_army_org_workspace)
#define SELECTION (((ArmyOrgListWorkspace *)g_army_org_workspace)->selection)
#define SHOW_SINGLE() { draw_x[0] = 155; draw_y[0] = 36; }
#define SHOW_BOTH() { draw_x[0] = 155; draw_y[0] = 26; draw_x[1] = 155; draw_y[1] = 45; }

/* === Selection and point indicators === */

/*
 * Draw up to two indicators for window 2 when it exists, has type zero and +0xA2 is
 * clear. A single marker is centered at y 36. A pair splits across y 26 and 45. A
 * negative x leaves that marker hidden.
 */
void army_org_draw_selection_panel_indicators(void)
{
    s32 draw_x[2], draw_y[2];
    u8 *window;
    CombatDrawCommand *command;
    u16 page, flags;

    draw_x[0] = draw_x[1] = -1;
    window = army_org_find_window(2);
    if (!window || ((ArmyOrgWindow *)window)->type || PAGE_WORKSPACE->field_0A2) {
        return;
    }
    command = g_display_list_cursor;
    command->first = 0xDE000000;
    command->second = (u32)D_06005CD8;
    page = SELECTION.lists[0].page;
    flags = PAGE_WORKSPACE->flags;
    g_display_list_cursor = command + 1;
    /* Override only the local page. Bit 0x1000 wins when both flags are set. */
    if (flags & 0x200) {
        page = 0;
    }
    if (flags & 0x1000) {
        page = 1;
    }
    /*
     * Pages 0 through 2 suppress both markers when +0x10C6 equals 1 and +0x10B8 is
     * nonzero.
     */
    switch (page) {
    case 1:
        if (PAGE_WORKSPACE->field_09A && (PAGE_WORKSPACE->field_10C6 != 1 || !PAGE_WORKSPACE->field_10B8)) {
            /*
             * Page 1 needs an active selection and can look up a transfer slot as well as
             * a formation cell.
             */
            if (func_000c1578(SELECTION.squad, SELECTION.formation_slot) == ARMY_ORG_EMPTY_SLOT) {
                SHOW_SINGLE();
            } else {
                SHOW_BOTH();
            }
        }
        break;
    case 0:
        if (PAGE_WORKSPACE->field_10C6 != 1 || !PAGE_WORKSPACE->field_10B8) {
            SHOW_SINGLE();
        }
        break;
    case 2:
        if (PAGE_WORKSPACE->field_10C6 != 1 || !PAGE_WORKSPACE->field_10B8) {
            SHOW_SINGLE();
            /*
             * Page 2 adds the second marker only for an occupied cell within the nine
             * positions.
             */
            if (SELECTION.formation_slot < ARMY_ORG_SQUAD_FORMATION_SLOTS &&
                ARMY_ORG_WORKSPACE->squads[SELECTION.squad].members[SELECTION.formation_slot] != ARMY_ORG_EMPTY_SLOT) {
                draw_y[0] = 26;
                draw_x[1] = 155;
                draw_y[1] = 45;
            }
        }
        break;
    case 3:
        draw_x[0] = draw_x[1] = 155;
        draw_y[0] = 26;
        draw_y[1] = 45;
        break;
    case 4:
        /*
         * Action 18 requires state 1 and a different legion slot from +0x19E. Other
         * actions use only the presence of a squad in the selected slot.
         */
        if (*(s32 *)(g_army_org_workspace + 0x1BD4) == 18) {
            if (PAGE_WORKSPACE->field_09A == 1 && PAGE_WORKSPACE->field_19E != SELECTION.legion_slot) {
                if (ARMY_ORG_WORKSPACE->legions[SELECTION.legion].squads[SELECTION.legion_slot] == ARMY_ORG_EMPTY_SLOT) {
                    SHOW_SINGLE();
                } else {
                    SHOW_BOTH();
                }
            }
        } else if (ARMY_ORG_WORKSPACE->legions[SELECTION.legion].squads[SELECTION.legion_slot] == ARMY_ORG_EMPTY_SLOT) {
            SHOW_SINGLE();
        } else {
            SHOW_BOTH();
        }
        break;
    }
    if (draw_x[0] >= 0) {
        army_org_draw_panel_icon(draw_x[0], draw_y[0], 0x26);
    }
    if (draw_x[1] >= 0) {
        army_org_draw_panel_icon(draw_x[1], draw_y[1], 0x25);
    }
}

/*
 * Draw the selected point relative to the list origin, four pixels above its y
 * coordinate.
 */
void army_org_draw_point_list_cursor(void)
{
    PageWorkspace *workspace = PAGE_WORKSPACE;
    CursorEntry *entries = workspace->entries;
    CursorEntry *entry = &entries[workspace->cursor_index];
    s32 x, y;
    u8 *texture;
    u16 frame;
    CombatDrawCommand *command;
    s32 base_x, base_y, offset_x, offset_y;

    base_x = workspace->base_x;
    base_y = workspace->base_y;
    offset_x = entry->x;
    offset_y = entry->y;
    x = base_x + offset_x;
    y = base_y + offset_y - 4;
    command = g_display_list_cursor;
    command->first = 0xDE000000;
    command->second = (u32)s_page_commands;
    frame = workspace->frame;
    texture = workspace->cursor_texture;
    g_display_list_cursor = command + 1;
    /*
     * Frame mask 0x04 switches palettes every four frames. Flag 0x8000 shifts the other
     * icon right by 16 pixels.
     */
    army_org_load_4bit_panel_texture(texture + ((frame << 3) & 0x20), texture + 0x40, 32, 16, 1);
    if (entry->flags & 0x8000) {
        x += 16;
        army_org_draw_panel_icon(x, y, 0x3D);
    } else {
        army_org_draw_panel_icon(x, y, 0x3E);
    }
}

/* === Window border tiles === */

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)

#define LOAD_TILE(address, flags) { \
    EMIT(0xFD500000, (u32)(address)); \
    EMIT(0xF5500000, 0x07000000 | (flags)); \
    EMIT(0xE6000000, 0); \
    EMIT(0xF3000000, 0x0701F800); \
    SYNC(); \
    EMIT(0xF5400200, (flags)); \
    EMIT(0xF2000000, 0x0003C01C); \
}

/* Screen coordinates use quarter pixels. The texture origin uses five fractional bits. */
#define QUARTER(pixel) ((s32)((u32)(pixel) * 4u))

/* Form the hardware field with the sign mask of the narrowed coordinate. */
#define CLIPPED(pixel) (((u32)QUARTER(pixel) & (u32)(~(s32)(s16)QUARTER(pixel) >> 31)) & 0xFFC)
#define NEGATIVE_TEX_OFFSET(pixel) ((s16)QUARTER(pixel) * 8 < 0 ? (s16)QUARTER(pixel) * 8 : 0)

/* Keep the opcode with the bottom edge when packing the lower-right corner. */
#define DRAW_RECT(left, top, right, bottom, start_s, start_t) { \
    SYNC(); \
    EMIT((CLIPPED(right) << 12) | ((0xE4000000 | CLIPPED(bottom)) & 0xFF000FFFu), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, \
         ((u32)((start_s) - ((s16)QUARTER(left) < 0 ? NEGATIVE_TEX_OFFSET(left) : 0)) << 16) | \
         (u16)((start_t) - (QUARTER(top) < 0 ? NEGATIVE_TEX_OFFSET(top) : 0))); \
    EMIT(0xF1000000, 0x04000400); \
    SYNC(); \
}

/* Draw the border around the supplied bounds using the window ID and edge bits. */
void army_org_draw_window_border(u16 id, u8 edges, s32 x0, s32 y0, s32 x1, s32 y1)
{
    u8 *texture;
    s32 style;
    /* A nonzero high byte identifies the border family regardless of the low byte. */
    if (id & 0xFF00) {
        id &= 0xFF00;
    }
    switch (id) {
    case 4:
    case 5:
    case 0x100:
    case 0x200:
        EMIT(0xDE000000, (u32)D_06003818);
        texture = D_060036F0;
        style = 1;
        break;
    case 0x400:
    case 0x800:
        EMIT(0xDE000000, (u32)D_06003960);
        texture = D_06003878;
        style = 2;
        break;
    default:
        EMIT(0xDE000000, (u32)D_06003690);
        texture = D_060034C0;
        style = 1;
        break;
    }

    switch (style) {
    case 1:
        /*
         * Masks 0x01, 0x02 and 0x04 vary the top and left, right and bottom strips
         * respectively. Mask 0x08 adds the bottom right corner. Style 2 draws all pieces
         * unconditionally.
         */
        LOAD_TILE(texture, 0x8C240);
        if (edges & 1) {
            DRAW_RECT(x0 - 4u, y0 - 4u, x1, y0 + 4u, 256, 0);
            DRAW_RECT(x0 - 4u, y0 - 4u, x0 + 4u, y1, 256, 0);
        } else {
            DRAW_RECT(x0 - 4u, y0 - 4u, x1, y0 + 4u, 480, 0);
            DRAW_RECT(x0 - 4u, y0, x0 + 4u, y1, 256, 224);
        }
        LOAD_TILE(texture + 0x40, 0x8C240);
        if (edges & 2) {
            DRAW_RECT(x1 - 4u, y0 - 4u, x1 + 4u, y1 + 1u, 256, 0);
        } else {
            DRAW_RECT(x1 - 4u, y0 - 4u, x1 + 4u, y1 + 1u, 256, 224);
        }
        LOAD_TILE(texture + 0xC0, 0x8C240);
        if (edges & 4) {
            DRAW_RECT(x0 - 4u, y1 - 4u, x1, y1 + 4u, 256, 0);
        } else {
            DRAW_RECT(x0 - 4u, y1 - 4u, x1, y1 + 4u, 480, 0);
        }
        LOAD_TILE(texture + 0x80, 0x8C240);
        if (edges & 8) {
            DRAW_RECT(x1 - 4u, y1 - 4u, x1 + 4u, y1 + 4u, 256, 0);
        }
        break;
    case 2:
        LOAD_TILE(texture, 0xC000);
        DRAW_RECT(x0 - 4u, y0, x0 + 4u, y1, 0, 0);
        DRAW_RECT(x1 - 4u, y0, x1 + 4u, y1, 256, 0);
        LOAD_TILE(texture + 0x40, 0x240);
        DRAW_RECT(x0 - 4u, y1 - 4u, x1, y1 + 4u, 256, 0);
        DRAW_RECT(x1 - 4u, y1 - 4u, x1 + 4u, y1 + 4u, 0, 0);
        LOAD_TILE(texture + 0x80, 0x240);
        DRAW_RECT(x0 - 4u, y0 - 4u, x1, y0 + 4u, 256, 0);
        DRAW_RECT(x1 - 4u, y0 - 4u, x1 + 4u, y0 + 4u, 0, 0);
        break;
    }
}

/* === Message keys and dialog rows === */

/*
 * Allocate text for window array index and split the key into a high word selector and a
 * low word entry. Copy the message into the window, replace control markers in place and
 * set the row pointers, page size and final choice mode. The caller supplies a valid
 * window slot.
 */
void army_org_prepare_window_text(s32 index, s32 key)
{
    u8 buffer[0x500];
    u32 kind = key >> 16;
    s32 entry = key & 0xffff;
    ArmyOrgWindowText *content;
    u8 *cursor;
    s32 rows;
    s32 consumed;
    s32 *window_words;

    ARMY_ORG_WINDOWS->windows[index].data = resource_alloc(sizeof(ArmyOrgWindowText));
    bzero(buffer, sizeof(buffer));
    /* Advance by one word per parameter to fill window offsets +0xF8, +0xFC and +0x100. */
    window_words = (s32 *)(g_army_org_workspace + index * sizeof(ArmyOrgWindow));
    for (rows = 0; rows < 3; rows++) {
        *(s32 *)((ArmyOrgWindowList *)window_words)->windows[0].reserved_F8 = D_801939DC[rows];
        window_words++;
    }
    /*
     * Inventory help uses 0x13 for equipment and 0x14 for items. Selector 3 formats the
     * supplied text instead of reading a bank.
     */
    switch (kind << 16) {
    case 0x30000:
        sprintf((char *)buffer, D_801EFA24, D_8019A380);
        break;
    case 0x150000:
        panel_load_text_bank_entry(buffer, 4, entry);
        break;
    case 0x100000:
    case 0x130000:
        panel_load_text_bank_entry(buffer, 0, entry);
        break;
    case 0x140000:
    case 0x1b0000:
        panel_load_text_bank_entry(buffer, 3, entry);
        break;
    case 0x110000:
        panel_load_text_bank_entry(buffer, 1, entry);
        break;
    /* Bank 2 has several entry bases. Selector 0x12 adds 7 and 0x18 adds 15. */
    case 0x120000:
        panel_load_text_bank_entry(buffer, 2, entry + 7);
        break;
    case 0x160000:
        panel_load_text_bank_entry(buffer, 5, entry);
        break;
    case 0x170000:
        panel_load_text_bank_entry(buffer, 2, entry);
        break;
    case 0x180000:
        panel_load_text_bank_entry(buffer, 2, entry + 15);
        break;
    case 0x60000:
        panel_load_text_bank_entry(buffer, 6, entry);
        break;
    /* Selectors 4 and 6 share bank 6. Only 4 plays sound 9 here. */
    case 0x40000:
        army_org_play_sound_effect(9);
        panel_load_text_bank_entry(buffer, 6, entry);
        break;
    case 0x190000:
        panel_load_text_bank_entry(buffer, 2, entry);
        break;
    case 0x50000:
        panel_load_text_bank_entry(buffer, 7, entry);
        break;
    case 0x1c0000:
        panel_load_text_bank_entry(buffer, 10, entry);
        break;
    case 0x1d0000:
        panel_load_text_bank_entry(buffer, 13, entry);
        break;
    case 0x1e0000:
        panel_load_text_bank_entry(buffer, 14, entry);
        break;
    default:
        bcopy(D_8019A380, buffer, sizeof(buffer));
        break;
    }

    content = ARMY_ORG_WINDOWS->windows[index].data;
    /*
     * bcopy takes its source first. Keep row pointers in the window
     * allocation.
     */
    bcopy(buffer, content, sizeof(buffer));
    cursor = content->text;
    rows = 1;
    consumed = 0;
    content->rows[0] = cursor;
    content->end_mode = 0;
    /*
     * Scan the fixed buffer even across zero bytes. A row break that creates row 48 also
     * ends the scan.
     */
    while (consumed < 0x500) {
        s32 second = cursor[1];
        s32 lead = cursor[0];
        u32 first = (u16)lead;

        /* Lead bytes 0x81 through 0x9F and 0xE0 through 0xFC take the two byte path. */
        if (first <= 0x80 || (((u32)(lead - 0xa0) < 0x40) | (first >= 0xfd))) {
            /* @n ends a row in place. The next row starts just past the two byte marker. */
            if ((first == '@') & ((u16)second == 'n')) {
                *cursor = 0;
                cursor += 2;
                content->rows[rows] = cursor;
                rows++;
                consumed += 2;
                if (rows >= 48) {
                    consumed = sizeof(buffer);
                }
            /*
             * @| selects three choices. An at sign followed by 0x5C selects two. Each
             * clears the choice index at window offset +0xE7 without starting another
             * row.
             */
            } else if ((first == '@') & ((u16)second == '|')) {
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->end_mode = 2;
                ARMY_ORG_WINDOWS->windows[index].field_E7 = 0;
            } else if ((first == '@') & ((u16)second == 0x5c)) {
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->end_mode = 1;
                ARMY_ORG_WINDOWS->windows[index].field_E7 = 0;
            } else {
                cursor++;
                consumed++;
            }
        } else {
            /*
             * The two byte equivalents are 0x8197 for a new row, 0x8162 for three choices
             * and 0x818F for two.
             */
            switch (second | (lead << 8)) {
            case 0x8197:
                *cursor = 0;
                cursor += 2;
                content->rows[rows] = cursor;
                rows++;
                consumed += 2;
                if (rows >= 48) {
                    consumed = sizeof(buffer);
                }
                break;
            case 0x8162:
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->end_mode = 2;
                ARMY_ORG_WINDOWS->windows[index].field_E7 = 0;
                break;
            /* This case advances twice because it also executes the default branch. */
            case 0x818f:
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->end_mode = 1;
                ARMY_ORG_WINDOWS->windows[index].field_E7 = 0;
                /* fall through */
            default:
                cursor += 2;
                consumed += 2;
                break;
            }
        }
    }
    content->field_5C0 = 0;
    content->row_count = rows;
    content->first_row = 0;
    content->field_5C2 = 0;
    /*
     * Mode 11 advances by this many rows. Selectors 0x1C through 0x1E show three rows,
     * all others two.
     */
    content->visible_rows = (((kind << 16) == 0x1c0000) | ((kind << 16) == 0x1d0000)) ||
                            (kind << 16) == 0x1e0000 ? 3 : 2;
    content->row_height = 15;
}

/* === Menu layouts and resource buffers === */

/*
 * Hide the menu and reset all three selections and counts. Resource pointers stay intact.
 */
void army_org_reset_menu_pages(void) {
    PageWorkspace *workspace = PAGE_WORKSPACE;
    s32 i;

    workspace->field_1BCC = 0;
    workspace->page_index = -1;
    for (i = 0; i < 3; i++) {
        workspace->pages[i].selected = -1;
        workspace->pages[i].count = 0;
    }
}

#define CLEAR_RESOURCE(pointer) { \
    if (pointer) { \
        resource_free(pointer); \
        pointer = 0; \
    } \
}

/*
 * Populate page from one layout in D_801EF018. Load its icon strip and labels into the
 * inactive buffer and switch buffers after both loads. A nonzero both also replaces the
 * separate copies. This leaves the page's selected index unchanged.
 */
void army_org_load_menu_page(s32 page, s32 layout, u8 both)
{
    u32 *addresses;
    PageData *row;
    s32 element_index;
    s32 buffer;

    PAGE_WORKSPACE->pages[page].count = 0;
    PAGE_WORKSPACE->pages[page].resource_index = D_801EF018[layout].resource_index;
    row = &D_801EF018[layout];
    for (element_index = 0; element_index < 8; element_index++) {
        ListElement *element = &PAGE_WORKSPACE->pages[page].elements[element_index];
        /*
         * The controller uses these two sign extended bytes as action and submenu. A
         * positive submenu opens another page.
         */
        element->x = (s8)row->elements[element_index][0];
        element->y = (s8)row->elements[element_index][1];
        element->image_index = row->elements[element_index][2];
        /*
         * Counting valid entries does not compact the array. Drawing visits the first
         * count entries, so a negative x belongs after all usable entries.
         */
        if (element->x >= 0) {
            PAGE_WORKSPACE->pages[page].count++;
        }
    }

    /* The two table keys yield arrays of resource keys indexed by the same layout field. */
    buffer = !PAGE_WORKSPACE->active;
    CLEAR_RESOURCE(PAGE_WORKSPACE->first[buffer]);
    addresses = resource_alloc(resource_read_header_size(FIRST_TABLE_KEY));
    resource_dma_read(addresses, FIRST_TABLE_KEY);
    CLEAR_RESOURCE(PAGE_WORKSPACE->first[buffer]);
    PAGE_WORKSPACE->first[buffer] = resource_load_decompressed(
        addresses[PAGE_WORKSPACE->pages[page].resource_index]);
    if (both) {
        CLEAR_RESOURCE(PAGE_WORKSPACE->first_copy);
        PAGE_WORKSPACE->first_copy = resource_load_decompressed(
            addresses[PAGE_WORKSPACE->pages[page].resource_index]);
    }
    resource_free(addresses);

    addresses = resource_alloc(resource_read_header_size(SECOND_TABLE_KEY));
    resource_dma_read(addresses, SECOND_TABLE_KEY);
    CLEAR_RESOURCE(PAGE_WORKSPACE->second[buffer]);
    PAGE_WORKSPACE->second[buffer] = resource_load_decompressed(
        addresses[PAGE_WORKSPACE->pages[page].resource_index]);
    if (both) {
        if (PAGE_WORKSPACE->second_copy) {
            resource_free(PAGE_WORKSPACE->second_copy);
        }
        PAGE_WORKSPACE->second_copy = resource_load_decompressed(
            addresses[PAGE_WORKSPACE->pages[page].resource_index]);
    }

    PAGE_WORKSPACE->active = buffer;
    resource_free(addresses);
}

/* Save the requested page's prior selection at +0x78 and refresh both resource copies. */
void army_org_save_selection_and_load_menu_page(s32 page, s32 layout) {
    PageWorkspace *workspace = PAGE_WORKSPACE;

    workspace->saved_selection = workspace->pages[page].selected;
    army_org_load_menu_page(page, layout, 1);
}

/* === Menu page drawing === */

#define PAGE_COMMAND(base, index, opcode, argument) \
    { \
        g_display_list_cursor = (base) + (index) + 1; \
        (base)[index].first = (opcode); \
        (base)[index].second = (argument); \
    }

/* Tint inactive entries gray and mark those with a nonnegative submenu field. */
static inline void draw_page_row(ListElement *item, s32 x, s32 y, s32 active)
{
    if (active) {
        COMBAT_DRAW_PAIR(0xFA000000, -1);
    } else {
        COMBAT_DRAW_PAIR(0xFA000000, 0x606060FF);
    }
    army_org_draw_panel_icon(x, y, 0x59);
    if (item->y >= 0) {
        army_org_draw_panel_icon(x, y - 2, 0x7A);
    }
}

/* Place the 64 by 32 backdrop quad relative to the selected entry. */
static inline void place_page_vertices(CombatDrawVertex *quad, s32 delta)
{
    quad[0].x = delta + 23;
    quad[1].x = delta + 23;
    quad[0].y = 0;
    quad[1].y = -32;
    quad[2].x = delta - 41;
    quad[2].y = -32;
    quad[3].x = delta - 41;
    quad[3].y = 0;
}

/*
 * Draw the current page in two passes for frames and icons. Mode 1 writes the backdrop
 * vertices at vertex_buffer + 0x480. The caller must select a valid page and, for the
 * label draw, a valid entry.
 */
void army_org_draw_menu_page(u8 *vertex_buffer, u16 mode)
{
    PageWorkspace *menu;
    PageWorkspace *initial_menu;
    ListPage *list;
    s32 y = 120, selected_x, start_x;
    s32 row, x;
    ListElement *item;

    initial_menu = PAGE_WORKSPACE;
    list = &initial_menu->pages[initial_menu->page_index];
    if (mode == 1) {
        s32 delta;
        CombatDrawVertex *quad;
        u8 *vertices;

        quad = D_801EF118;
        vertices = vertex_buffer + 0x480;
        /*
         * Each cell spans 18 pixels. Center the strip about x 160 and move it up by 16
         * times D_800E9C0E. Other modes center at x 100 with y 120.
         */
        start_x = 160 - list->count * 9;
        {
            s32 top = 120;
            y = (s16)(top - D_800E9C0E * 16);
        }
        delta = 160 - start_x - list->selected * 18;
        COMBAT_DRAW_PAIR(0xE7000000, 0);

        place_page_vertices(quad, delta);
        bcopy(quad, vertices, 4 * sizeof(CombatDrawVertex));
        {
            CombatDrawCommand *base = g_display_list_cursor;
            PageWorkspace *text_menu = PAGE_WORKSPACE;
            base[0].first = 0xDE000000;
            base[0].second = (u32)D_06006420;
            g_display_list_cursor = base + 1;
            base[1].first = 0xFD180000;
            g_display_list_cursor = base + 2;
            base[1].second = (u32)text_menu->backdrop;
            COMBAT_DRAW_PAIR(0xF5180000, 0x07054150);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5181000, 0x54150);
            COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
            COMBAT_DRAW_PAIR(0x01004008, (u32)vertices);
            COMBAT_DRAW_PAIR(0x06000204, 0x406);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    } else {
        start_x = 100 - list->count * 9;
    }
    selected_x = start_x + list->selected * 18;
    {
        CombatDrawCommand *cursor = g_display_list_cursor;
        ArmyOrgPanelAssets *atlas = ARMY_ORG_PANEL_ASSETS;
        PAGE_COMMAND(cursor, 0, 0xDE000000, (u32)D_06005B38);
        PAGE_COMMAND(cursor, 1, 0xFD100000, (u32)(atlas->palette + 0x500));
        PAGE_COMMAND(cursor, 2, 0xE8000000, 0);
        PAGE_COMMAND(cursor, 3, 0xF5000100, 0x07000000);
        PAGE_COMMAND(cursor, 4, 0xE6000000, 0);
        PAGE_COMMAND(cursor, 5, 0xF0000000, 0x0703C000);
        PAGE_COMMAND(cursor, 6, 0xE7000000, 0);
        PAGE_COMMAND(cursor, 7, 0xFD500000, (u32)(atlas->image + 0x3CC8));
        PAGE_COMMAND(cursor, 8, 0xF5500000, 0x07000000);
        PAGE_COMMAND(cursor, 9, 0xE6000000, 0);
        PAGE_COMMAND(cursor, 10, 0xF3000000, 0x070AF400);
        PAGE_COMMAND(cursor, 11, 0xE7000000, 0);
        PAGE_COMMAND(cursor, 12, 0xF5400400, 0);
        PAGE_COMMAND(cursor, 13, 0xF2000000, 0x7C054);
        PAGE_COMMAND(cursor, 14, 0xE3000C00, 0);
    }
    for (row = 0; row < list->count; ++row) {
        x = start_x + row * 18;
        item = &list->elements[row];
        draw_page_row(item, x, y, row == list->selected);
    }

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    menu = PAGE_WORKSPACE;
    /* The first resource holds eight 16 pixel icons in a vertical strip. */
    army_org_load_8bit_panel_texture(menu->first_palette, menu->first[menu->active], 16, 128);
    for (row = 0; row < list->count; row++) {
        s32 icon = list->elements[row].image_index;
        s32 digit_x = start_x + row * 18 + 1;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        if (list->selected == row) {
            COMBAT_DRAW_PAIR(0xFA000000, -1);
        } else {
            COMBAT_DRAW_PAIR(0xFA000000, 0x606060FF);
        }
        PANEL_RECT(digit_x, y + 2, digit_x + 16, y + 18, 0, icon * 16);
    }

    /*
     * The selected label uses the same image index at a stride of 0x1A0 bytes for each 64
     * by 13 image.
     */
    if (D_800E9C0E) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06005B78);
        menu = PAGE_WORKSPACE;
        army_org_load_4bit_panel_texture(menu->second_palette,
                      menu->second[menu->active] + list->elements[list->selected].image_index * 0x1A0, 64, 13,
                      2);
        army_org_draw_panel_icon(selected_x - 24, y + 24, 0x58);
    }
}
