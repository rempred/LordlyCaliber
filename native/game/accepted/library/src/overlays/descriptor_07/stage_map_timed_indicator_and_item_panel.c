/*
 * Stage map countdown indicator and item notification panels.
 *
 * D_801F105A is shared with the map clock and fatigue loop. While it is
 * nonzero, func_00105A6C halves the clock iterations and only the first
 * map substep calls stage_update_units_fatigue_and_recovery. Selection
 * 21 in func_001B1070 adds 60 to this byte, capped at 255. To change
 * duration, adjust that grant or the 30 call divider below.
 *
 * The item panel keeps its selector in D_801F0B50. For a map pickup,
 * camera action 0x2D calls func_00130E60 to credit inventory separately
 * from opening the panel. Changing the icon or label here only changes
 * the notice.
 */
#include "common/bcopy.h"
#include "game/boot_command_stream.h"
#include "game/chapter_card.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/equipment_data.h"
#include "game/panel_constructor.h"
#include "game/scenario_loader_draw.h"
#include "game/stage_map_draw.h"

extern u8 D_801EB2D4;
extern u8 D_801EB2D5;
extern u8 D_801F105A;
extern u8 D_801EB2D6;
extern u8 D_801EB2C4[];
extern u8 D_801F365D;
typedef struct { s32 value; } ScreenCoordinate;
extern struct { ScreenCoordinate x, y; } gStageMapClockOrigin;
extern s32 D_801F360C;
extern s32 D_801EB2D8;
extern s32 D_801F0DE0;

u8 *D_801F3670;

extern struct Panel *D_801EB280;
extern struct Panel *D_801EB284;
extern void *D_801F3614;
extern s16 D_801F0B50;
extern s8 *D_80214AF8[];


extern void func_00019e10(void);
extern void func_0015DF10(u32 value);
extern void func_00052284(struct Panel *);
extern void *resource_load_decompressed(u32 handle);
extern void *resource_alloc(unsigned int);
extern void *resource_free(void *ptr);


/* === Timed indicator === */
/* Release a cached image and reset its indices, leaving the duration and dividers alone. */
void stage_map_release_timed_indicator(void) {
    if (D_801F3670 != 0) {
        boot_command_stream_resource_node_dispatch(0x218E9B4, D_801EB2D4, -0x11);
        D_801F3670 = 0;
        D_801EB2D4 = 0xFF;
        D_801EB2D5 = 0;
    }
}

#define EMIT(slot, hi, lo) { \
    gTitleCardDisplayListCursor = packet + (slot) + 1; \
    packet[slot].first = (hi); \
    packet[slot].second = (lo); \
}
/* Pack screen coordinates in quarter pixels in a 12 bit field. */
#define COORD(n) (((u32)(n) * 4) & 0xFFF)
/* Each 64-by-16 strip consumes thirteen commands and advances the drawing position. */
#define STRIP(slot, offset) { \
    EMIT((slot) + 0, 0xFD180000, (u32)(D_801F3670 + (offset))) \
    EMIT((slot) + 1, 0xF5180000, 0x07014160) \
    EMIT((slot) + 2, 0xE6000000, 0) \
    EMIT((slot) + 3, 0xF3000000, 0x073FF040) \
    EMIT((slot) + 4, 0xE7000000, 0) \
    EMIT((slot) + 5, 0xF5182000, 0x00014160) \
    EMIT((slot) + 6, 0xF2000000, 0x000FC03C) \
    EMIT((slot) + 7, 0xE7000000, 0) \
    EMIT((slot) + 8, 0xE4000000 | (COORD(x + 64) << 12) | COORD(y + 16), (COORD(x) << 12) | COORD(y)) \
    EMIT((slot) + 9, 0xE1000000, 0) \
    EMIT((slot) + 10, 0xF1000000, 0x04000400) \
    EMIT((slot) + 11, 0xE7000000, 0) \
    EMIT((slot) + 12, 0xE7000000, 0) \
    y += 16; \
}

/*
 * Draw the current indicator and advance its 16 step animation.
 * The image changes on a separate schedule from the duration byte.
 * At zero, release any image and reset both timing counters.
 */
void stage_map_update_and_draw_timed_indicator(void)
{
    s32 x, y;
    CombatDrawCommand *packet;
    if (D_801F105A == 0) {
        if (D_801F3670 != 0) {
            boot_command_stream_resource_node_dispatch(0x0218E9B4, D_801EB2D4, -17);
            D_801F3670 = 0;
            D_801EB2D4 = 255;
            D_801EB2D5 = 0;
        }
        D_801EB2D6 = 30;
        D_801EB2D8 = 0;
        return;
    }
    x = gStageMapClockOrigin.x.value;
    y = D_801F360C - 16;
    /*
     * Compare the cached resource index to the raw animation step.
     * On a miss, fetch and remember the index from the step table.
     */
    if (D_801EB2D4 != D_801EB2D5) {
        if (D_801F3670 != 0) {
            func_00019e10();
            boot_command_stream_resource_node_dispatch(0x0218E9B4, D_801EB2D4, -17);
        }
        D_801F3670 = boot_command_stream_dispatch(0x0218E9B4, D_801EB2C4[D_801EB2D5], -10);
        D_801EB2D4 = D_801EB2C4[D_801EB2D5];
    }

    packet = gTitleCardDisplayListCursor;
    EMIT(0, 0xE7000000, 0)
    EMIT(1, 0xE200001C, 0x5041C8)
    EMIT(2, 0xFCFF9BFF, 0xFF34FE7F)
    EMIT(3, 0xE3001201, 0x2000)
    EMIT(4, 0xE3001001, 0)
    /* Steps 0 through 13 draw four stacked strips. The last two omit them. */
    if (D_801EB2D5 < 14) {
        EMIT(5, 0xFB000000, 0xFF)
        STRIP(6, 0)
        STRIP(19, 0x1000)
        STRIP(32, 0x2000)
        STRIP(45, 0x3000)
    }
    /* Advance after two active draws, even when the duration is paused. */
    if (++D_801EB2D8 >= 2) {
        D_801EB2D8 = 0;
        if (++D_801EB2D5 >= 16) D_801EB2D5 = 0;
        /* Issue 0x2D4 on entry to step 8 except in states 99, 27 and 28. */
        if (D_801EB2D5 == 8 && ((D_801F0DE0 != 99) & (D_801F0DE0 != 27)) && D_801F0DE0 != 28)
            func_0015DF10(0x2D4);
    }
    /*
     * Only state zero with mask 2 clear counts down. Starting at 30,
     * a duration of 60 lasts 1800 eligible calls.
     */
    if (D_801F0DE0 == 0 && !(D_801F365D & 2) && --D_801EB2D6 == 0) {
        D_801EB2D6 = 30;
        --D_801F105A;
    }
}

/* === Item notice and resource lifetime === */
/*
 * Close the optional panel first, then the main panel. Map state 0x1E
 * waits for input at count 0x0F and releases the images separately
 * at 0x23 via func_00132CBC.
 */
void stage_map_close_item_panels(void) {
    struct Panel **panel = &D_801EB280;
    if (*panel != 0) {
        func_00052284(*panel);
        *panel = 0;
    }
    func_00052284(D_801EB284);
    D_801EB284 = 0;
}

/* Draw a 16 pixel square using the icon and palette loaded for this notice. */
#define PAIR COMBAT_DRAW_PAIR
#define RECT(x, y) { \
    PAIR(0xE4000000 | (COORD((x) + 16) << 12) | COORD((y) + 16), (COORD(x) << 12) | COORD(y)); \
    PAIR(0xE1000000, 0); \
    PAIR(0xF1000000, 0x04000400); \
}
#define LOAD_ICON(tex, pal) { \
    PAIR(0xFD500000, (u32)(tex)); \
    PAIR(0xF5500000, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF3000000, 0x0707F400); \
    PAIR(0xE7000000, 0); \
    PAIR(0xF5480400, 0); \
    PAIR(0xF2000000, 0x0003C03C); \
    PAIR(0xFD100000, (u32)(pal)); \
    PAIR(0xE8000000, 0); \
    PAIR(0xF5000100, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF0000000, 0x073FC000); \
    PAIR(0xE7000000, 0); \
}

/*
 * Draw the frame, icon and text at the current panel origin using the
 * alpha for slot. A zero selector still draws an icon but uses a single
 * alternate label instead of a name and the second text string.
 */
void stage_map_draw_item_panel(Panel *panel, s32 slot) {
    u8 buffer[128];
    s32 x, y, panel_x, panel_y;
    u16 selector;
    u16 label_id;

    if (!PANEL_ALPHA(panel, slot))
        return;
    panel_x = panel->field2C;
    panel_y = panel->field30;
    g_display_list_cursor->first = 0xE7000000;
    g_display_list_cursor->second = 0;
    g_display_list_cursor++;
    func_000523b4(PANEL_ALPHA(panel, slot));
    x = panel_x + 6;
    y = panel_y + 11;
    PAIR(0xE3001001, 0);
    PAIR(0xFD180000, (u32)((PanelImages *)&D_801EB288)->frame);
    PAIR(0xF5180000, 0x07094150);
    PAIR(0xE6000000, 0);
    PAIR(0xF3000000, 0x070FF100);
    PAIR(0xE7000000, 0);
    PAIR(0xF5180800, 0x00094150);
    PAIR(0xF2000000, 0x0003C03C);
    PAIR(0xE7000000, 0);
    RECT(x, y);
    PAIR(0xE7000000, 0);

    /* Raise the icon four pixels relative to its frame. */
    y = panel_y + 7;
    PAIR(0xE7000000, 0);
    PAIR(0xE3001001, 0x8000);
    selector = D_801F0B50;
    /*
     * Equipment uses the private copy. Ordinary icons share D_801F3614
     * and start at byte 0x100 + 0x100 * selector.
     */
    if (selector & 0x8000) {
        LOAD_ICON((u8 *)((PaletteSlot *)&D_801EB28C)->palette + 0x200, ((PanelImages *)&D_801EB288)->palette);
    } else {
        LOAD_ICON((u8 *)D_801F3614 + ((selector << 8) + 0x100), D_801F3614);
    }
    PAIR(0xE7000000, 0);
    RECT(x, y);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    bzero(buffer, 0x20);
    label_id = D_801F0B50;
    if (label_id) {
        void *text = label_id & 0x8000 ? equipment_get_name(label_id & 0x7FFF) : item_get_name(label_id);
        func_0004ef34(text, x + 24, y - 5);
        func_0004ef34(D_80214AF8[26], x + 46, y + 10);
    } else {
        func_0004ef34(D_80214AF8[20], x + 5, y + 2);
    }
}

/*
 * Open the main notice with stage_map_draw_item_panel as its callback.
 * Selector bit 0x8000 selects equipment. The low 15 bits then index
 * both the icon and equipment name. Keep the selector for later draws.
 */
void stage_map_open_item_panel(s32 selector) {
    s16 saved_selector = selector;
    void **frame = &D_801EB288;
    *frame = 0;
    D_801EB28C = 0;
    if (selector & 0x8000) {
        u8 *resource = resource_load_decompressed(0x01DEE82C);
        u8 *palette = resource_alloc(0x300);
        /*
         * Retain 0x200 palette bytes followed by one 0x100 byte icon.
         * The source uses the same 0x100 stride as the ordinary icon bank.
         */
        bcopy(resource, palette, 0x200);
        bcopy(resource + (((selector & 0x7FFF) << 8) + 0x100), palette + 0x200, 0x100);
        resource_free(resource);
        D_801EB28C = palette;
    }
    /* Frame 6 in group 0x15 is shared by both kinds of notice. */
    *frame = boot_command_stream_dispatch(0x0218E9B4, 0x15, -3, 6);
    D_801EB284 = func_00051eb0(0, 0, stage_map_draw_item_panel, 0x9E, 0xA4, 0xA2, 0xA8, 0x5A, 0x95, 0xE6, 0xB7);
    func_0015DF10(0x2D3);
    D_801F0B50 = saved_selector;
}

/* Release the frame and any equipment buffer after the panels close. */
void func_00132CBC(void)
{
    void **resource = &D_801EB288;

    if (*resource) {
        boot_command_stream_resource_node_dispatch(0x0218E9B4, 0x15, -0x14, 6);
        *resource = 0;
    }
    if (D_801EB28C) {
        resource_free(D_801EB28C);
        D_801EB28C = 0;
    }
}
