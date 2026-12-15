/*
 * Campaign music menu. ListState at D_801BA550 tracks a window of eight rows, the
 * cursor and the last playback request. CursorTrack controls the two animated markers
 * independently of the sound channel.
 *
 * Change the track order in D_801B863C. Keep the allocation and ID filter in
 * campaign_music_menu_init consistent with the label gap in
 * campaign_music_menu_draw_list. The list stores sound IDs while the cursor and playing
 * marker store positions in that list.
 */

#include "common/bcopy.h"
#include "common/types.h"
#include "game/army_org_list_cursor.h"
#include "game/boot_mode_message_fields.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/panel_constructor.h"
#include "game/scenario_loader_draw.h"
#include "game/sound_channel_services.h"

typedef struct {
    u8 pad00[0xC8];
    u8 *image;
    u8 *palette;
} PanelTextures;

typedef struct {
    /*
     * playing holds a list index or a negative value while stopped. Only -1 permits a
     * start.
     */
    s32 playing, active, selected, top, count, visible, shade;
} ListState;

typedef struct {
    u8 active;
    u8 pad01[3];
    s32 frame;
} CursorTrack;

static ListState *D_801BA550;
static u8 *D_801BA554;
/* Drawing advances D_801BA558. D_801BA55C stays at the start of the copied ID list. */
static s32 *D_801BA558;
static s32 *D_801BA55C;

extern u8 D_80187030;
extern SoundChannel D_800EB240;
extern SoundChannel D_800EB290;
extern SoundChannel g_bgm_sound_channel;
extern s32 D_801BA6EC;
extern s32 D_801BA6F0;
extern u8 D_801BA6E1;

static const u8 s_music_title[32] = "Ogre Battle 64 BGM Selection";

static char D_801B8630[12] = "\202a\202f\202l%02d";
static s32 D_801B863C[] = {
    0, 2, 3, 4, 6, 7, 8, 9,
    10, 11, 12, 13, 14, 16, 17, 18,
    19, 20, 21, 22, 23, 24, 25, 26,
    27, 28, 29, 30, 31, 32, 33, 34,
    35, 36, 37, 38, 39, 40, 41, 42,
    43, 44, 45, 46, 47, 48, 49, 50,
    53, 54, 55, 56, 57, 58, 59, 60,
    61, 62, 63, 64, 65,
};
static const u8 *D_801B8730 = s_music_title;
static u8 D_801B8734[12] = "\202a\202f\202l00";
static u16 D_801B8740[] = {
    0x0000, 0x7BDF, 0x6319, 0x2109, 0x0000, 0x0000, 0x0000, 0xFFFF,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
};
static u16 D_801B8760[] = {
    0x0000, 0x7BF1, 0x631F, 0x4219, 0x0000, 0x0000, 0x0000, 0xFFFF,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
};
static u16 D_801B8780[] = {
    0x0000, 0x6319, 0x7BDF, 0xCE73, 0x0000, 0x0000, 0x0000, 0xFFFF,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
};
static u16 D_801B87A0[] = {
    0x0000, 0x6311, 0x7BD9, 0xA51B, 0x0000, 0x0000, 0x0000, 0xFFFF,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
};
static s8 D_801B87C0[] = {
    0, 0, 1, 1, 2, 2, 3, 3,
    3, 3, 3, 3, 2, 2, 1, 1,
    -1, 0, 0, 0,
};
static s8 D_801B87D4[] = {
    0, 0, 1, 1, 2, 2, 3, 3,
    3, 3, 3, 3, 2, 2, 1, 1,
    -1, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0,
};

u8 func_00042c30(void);
s32 sprintf(char *destination, const char *format, ...);
void panel_draw_selection_cursor(s32 x, s32 y);
u16 func_0004f3c8(s8 *text);
void func_0004f2ac(u8 *text, s32 x, s32 y);
void func_00050604(void);
void func_00050614(void);
void func_0003fd74(SoundChannel *channel, s32 duration);
void campaign_reset_scene_resource_arena(void);
void campaign_init_double_framebuffers(void);
void func_0004ef60(void);
void func_00051cc0(void);
void *resource_alloc(u32 bytes);
void campaign_emit_framebuffer_clears(void);
void func_001CFA18(void);

/* === List panel and cursor drawing === */

#define CURSOR_TRACK ((CursorTrack *)D_801BA554)
#define TEXTURES ((PanelTextures *)g_panel_list)
#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define SCALED(pixel) ((s32)((u32)(pixel) << coord_shift))
#define NONNEGATIVE(value) ((value) > 0 ? (value) : 0)
#define NONPOSITIVE(value) ((value) < 0 ? (value) : 0)
#define CLIPPED(pixel) ((u32)NONNEGATIVE((s16)SCALED(pixel)) & 0xFFF)
#define DELTA (1 << step_shift)

/* Clipping advances the texture origin in units of 1/32 texel. */
#define ADJUST(pixel, delta) (((s16)SCALED(pixel) * (s16)(delta)) >> 7)
#define CORRECTION(pixel, delta) ((s16)(delta) < 0 ? NONNEGATIVE(ADJUST(pixel, delta)) : NONPOSITIVE(ADJUST(pixel, delta)))

/* The texture S test uses a signed halfword. The T test uses the full shifted coordinate. */
#define DRAW_RECT(left, top, right, bottom, texture_s) { \
    SYNC(); \
    EMIT(0xE4000000 | (CLIPPED(right) << 12) | CLIPPED(bottom), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    EMIT(0xE1000000, \
         ((u32)((texture_s) - ((s16)SCALED(left) < 0 ? CORRECTION(left, -DELTA) : 0)) << 16) | \
         (u16)(SCALED(top) < 0 ? -CORRECTION(top, DELTA) : 0)); \
    EMIT(0xF1000000, (0xFFFF0000u << step_shift) | (u16)DELTA); \
    SYNC(); \
}

/* Draw the right cursor from image offset 0xAC0 with the palette at offset 0x80. */
static void func_001DAAB0(s32 x, s32 y)
{
    s32 coord_shift = func_00042c30() ? 3 : 2;
    s32 step_shift = func_00042c30() ? 9 : 10;
    SYNC();
    EMIT(0xFD100000, (u32)(TEXTURES->palette + 0x80));
    EMIT(0xE8000000, 0);
    EMIT(0xF5000100, 0x07000000);
    EMIT(0xE6000000, 0);
    EMIT(0xF0000000, 0x0703C000);
    SYNC();
    EMIT(0xE3001001, 0x8000);
    EMIT(0xD7000002, 0x80008000);
    EMIT(0xFD500000, (u32)(TEXTURES->image + 0xAC0));
    EMIT(0xF5500000, 0x07000140);
    EMIT(0xE6000000, 0);
    EMIT(0xF3000000, 0x0702F800);
    SYNC();
    EMIT(0xF5400200, 0x00000140);
    EMIT(0xF2000000, 0x0003C02C);
    DRAW_RECT(x + 3, y, x + 19, y + 12, 0);
}

#define ROW_PALETTE(colors) { \
    { \
        CombatDrawCommand *image = g_display_list_cursor++; \
        image->second = (u32)(colors); \
        image->first = 0xFD100000; \
    } \
    { \
        CombatDrawCommand *sync = g_display_list_cursor++; \
        sync->second = 0; \
        sync->first = 0xE8000000; \
    } \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    SYNC(); \
    SYNC(); \
}
#define DRAW_ROW(colors, inset, panel_ptr, row_y) { \
    ROW_PALETTE(colors); \
    { \
        s32 x = (panel_ptr)->field2C, top_y = (panel_ptr)->field30; \
        func_0004f2ac(D_801B8734, x + (inset), top_y + (row_y)); \
    } \
}

/* Dim the panel, extending the rectangle four pixels past each side. */
static inline void shade_rect(Panel *panel)
{
    SYNC();
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFA000000, 128);
    SYNC();
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD((panel->field34 + 4) * 8, 12, 12)) |
                         COMBAT_DRAW_FIELD(panel->field38 * 8, 0, 12),
                     XY_WORD((panel->field2C - 4) * 8, panel->field30 * 8));
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    SYNC();
    SYNC();
}

/*
 * Draw the visible rows and both cursor markers using the panel bounds and alpha at
 * index. The playing row keeps its palette even when the cursor rests on it.
 */
void campaign_music_menu_draw_list(Panel *panel, s32 index)
{
    s32 row, y;
    s32 top;

    {
        s32 base_y = panel->field30;
        s32 left = panel->field2C;
        s32 selected = D_801BA550->selected;
        s32 first = D_801BA550->top;
        s32 right = panel->field34;
        /*
         * The first row starts six pixels below the panel edge. Each highlight spans 16
         * pixels.
         */
        top = base_y + 6 + (selected - first) * 16;
        SYNC();
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        COMBAT_DRAW_PAIR(0xFA000000, 0x1236FF90);
        SYNC();
        {
            CombatDrawCommand *rect;
            u32 right_bits = COMBAT_DRAW_FIELD(right * 8, 12, 12);
            u32 bottom_bits = (u32)((top * 4 + 64) * 2) & 0xFFF;
            rect = g_display_list_cursor++;
            rect->first = (0xE4000000 | right_bits) | bottom_bits;
            rect->second = XY_WORD(left * 8, top * 8);
        }
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        SYNC();
        SYNC();
    }
    func_000523b4(PANEL_ALPHA(panel, index));
    {
        CursorTrack *track = CURSOR_TRACK;
        s32 delta;
        s32 x = panel->field2C + 3, y = top + 2;
        /*
         * Both markers share a frame. A stopped track or a table entry of -1 restarts
         * it.
         */
        if (!track->active || (delta = D_801B87C0[track->frame]) == -1) {
            delta = 0;
            track->frame = 0;
        }
        panel_draw_selection_cursor(x + delta, y);
    }
    {
        CursorTrack *track = CURSOR_TRACK;
        s32 delta;
        s32 x = panel->field34 - 25, y = top + 2;
        /* Only the right marker advances the shared frame when active. */
        if (!track->active || (delta = D_801B87D4[track->frame++]) == -1) {
            delta = 0;
            track->frame = 0;
        }
        func_001DAAB0(x - delta, y);
    }
    func_00050604();
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    for (row = 0; row < D_801BA550->visible; row++) {
        s32 item = D_801BA550->top + row;
        s32 inset, other_inset;

        y = 6 + row * 16;
        /*
         * In the shorter list, label 10 is followed by 13. This adjustment only affects
         * the number passed to the format string.
         */
        if (!D_80187030) {
            if (item >= 11) item += 2;
        }
        sprintf((char *)D_801B8734, D_801B8630, item);
        inset = (256 - func_0004f3c8((s8 *)D_801B8734)) / 2;
        /* KMC carries the center offset separately on the other two palette paths. */
        other_inset = inset;
        /* Compare list positions here, independent of the gap in the labels. */
        if (D_801BA550->playing == D_801BA550->top + row) {
            DRAW_ROW(D_801B8760, inset, panel, y);
        } else if (D_801BA550->selected == D_801BA550->top + row) {
            DRAW_ROW(D_801B8780, other_inset, panel, y);
        } else {
            DRAW_ROW(D_801B87A0, other_inset, panel, y);
        }
        D_801BA558++;
    }
    func_00050614();
    SYNC();
    COMBAT_DRAW_PAIR(0xED000000, 0xA00780);
    SYNC();
    func_000535d0(panel, D_801BA550->top, D_801BA550->visible, D_801BA550->count - 1,
                  panel->field34 - 3, panel->field30 + 4, panel->field38 - 12);
    /* Shading also stops cursor animation until input processing enables it again. */
    if (D_801BA550->shade) {
        CURSOR_TRACK->active = 0;
        shade_rect(panel);
    }
}

/* Center the heading in 256 pixels using the alpha for this panel index. */
void campaign_music_menu_draw_heading(Panel *panel, s32 index)
{
    s32 width;

    func_000523b4(PANEL_ALPHA(panel, index));
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801B8740);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00050604();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    width = func_0004f3c8((s8 *)D_801B8730);
    func_0004f2ac((u8 *)D_801B8730, panel->field2C + (256 - width) / 2, panel->field30 + 6);
    func_00050614();
}

/* === Navigation and playback === */

/* Pause cursor motion for a move. Suppress the navigation sound during playback. */
static inline void mark_changed(void)
{
    CURSOR_TRACK->active = 0;
    if (!D_801BA550->active) func_0003fb94(&D_800EB290, 2);
}

/*
 * Apply the first matching repeat input, then handle a new playback press. Movement
 * stops at the list ends. Scrolling can change the window without changing the
 * selection until the final clamp. Always return zero.
 */
static s32 func_001DB800(void)
{
    CURSOR_TRACK->active = 1;
    /* After a stop at -6, the fifth subsequent call reaches -1 before testing play. */
    if (D_801BA550->playing < -1) D_801BA550->playing++;

    /*
     * The first two masks move one row and scroll only when the cursor leaves the
     * window.
     */
    if (D_800E8700 & 0x400) {
        if (D_801BA550->selected + 1 < D_801BA550->count) {
            D_801BA550->selected++;
            mark_changed();
            if (D_801BA550->selected >= D_801BA550->top + D_801BA550->visible) D_801BA550->top++;
        }
    } else if (D_800E8700 & 0x800) {
        if (D_801BA550->selected != 0) {
            D_801BA550->selected--;
            mark_changed();
            if (D_801BA550->selected < D_801BA550->top) D_801BA550->top = D_801BA550->selected;
        }
    } else if (D_800E8700 & 4) {
        /* Masks 4 and 8 scroll the window one row in opposite directions. */
        if (D_801BA550->visible < D_801BA550->count - D_801BA550->top) {
            D_801BA550->top++;
            mark_changed();
        }
    } else if (D_800E8700 & 1) {
        if (D_801BA550->top + D_801BA550->visible < D_801BA550->count) {
            /* Bring the selection to the top. If already there, advance a page first. */
            if (D_801BA550->top == D_801BA550->selected) D_801BA550->selected = D_801BA550->top + D_801BA550->visible;
            D_801BA550->top = D_801BA550->selected;
            mark_changed();
            /* Keep a full page visible at the end and select its first item. */
            if (D_801BA550->selected >= D_801BA550->count - D_801BA550->visible) {
                D_801BA550->selected = D_801BA550->count - D_801BA550->visible;
                D_801BA550->top = D_801BA550->selected;
            }
        }
    } else if (D_800E8700 & 2) {
        if (D_801BA550->top != 0) {
            /* Align to the bottom instead. Page back only from the bottom row. */
            if (D_801BA550->top + D_801BA550->visible == D_801BA550->selected + 1) D_801BA550->selected -= D_801BA550->visible;
            D_801BA550->top = D_801BA550->selected - D_801BA550->visible + 1;
            mark_changed();
            if (D_801BA550->selected < D_801BA550->visible) {
                /* The final clamp changes this temporary index to visible minus one. */
                D_801BA550->selected = D_801BA550->visible;
                D_801BA550->top = 0;
            }
        }
    } else if (D_800E8700 & 8) {
        if (D_801BA550->top != 0) {
            D_801BA550->top--;
            mark_changed();
        }
    }

    /*
     * Playback uses the selected index before the final clamp. A simultaneous scroll
     * can therefore start a track outside the new window. Moving during playback leaves
     * playing at the original index.
     */
    if (!D_801BA550->active) {
        if (D_801BA550->playing == -1 && (D_800E8100 & 0x8000)) {
            func_0003fb94(&D_800EB240, 0);
            func_0003fb94(&g_bgm_sound_channel, D_801BA55C[D_801BA550->selected]);
            D_801BA550->active = 1;
            D_801BA550->playing = D_801BA550->selected;
        }
    } else if (D_800E8100 & 0xC000) {
        /* Either bit in 0xC000 requests a stop over five frames. */
        func_0003fb94(&D_800EB240, 1);
        func_0003fd74(&g_bgm_sound_channel, 5);
        D_801BA550->active = 0;
        D_801BA550->playing = -6;
    }
    if (D_801BA550->top >= D_801BA550->count) {
        D_801BA550->top = D_801BA550->count ? D_801BA550->count - 1 : 0;
    }
    {
        s32 top = D_801BA550->top;
        if (D_801BA550->selected < top) {
            D_801BA550->selected = top;
        } else if (D_801BA550->selected >= top + D_801BA550->visible) {
            D_801BA550->selected = top + D_801BA550->visible - 1;
        }
    }
    return 0;
}

/* === Scene setup and panel callbacks === */

/*
 * Start at row zero with playback idle. A nonzero D_80187030 exposes all 61 source
 * entries. Otherwise reserve 59 slots for the filtered list.
 */
void campaign_music_menu_init(void)
{
    ListState *state;
    u32 limit;
    u8 full_list;
    s32 copied;
    u32 index;
    s32 *entry;
    u32 byte_offset;

    campaign_reset_scene_resource_arena();
    campaign_init_double_framebuffers();
    func_0004ef60();
    func_00051cc0();
    func_00050604();
    D_801BA550 = resource_alloc(sizeof(ListState));
    bzero(D_801BA550, sizeof(ListState));
    D_801BA558 = 0;
    D_801BA554 = resource_alloc(sizeof(CursorTrack));
    bzero(D_801BA554, sizeof(CursorTrack));

    state = D_801BA550;
    full_list = D_80187030;
    state->playing = -1;
    state->top = 0;
    state->count = 61;
    limit = 61;
    if (full_list == 0) {
        limit = 59;
    }
    state->count = limit;
    /* Match the visible count to the panel height and the 16 pixel row pitch. */
    state->visible = 8;
    D_801BA55C = resource_alloc(state->count * sizeof(s32));

    copied = 0;
    index = 0;
    entry = D_801B863C;
    byte_offset = 0;
    for (; index < 61; entry++, index++, byte_offset += sizeof(*entry)) {
        s32 *destination;

        /*
         * Filter by ID, regardless of position. The shorter allocation assumes exactly
         * two entries are skipped across the entire table.
         */
        if (!D_80187030) {
            s32 id = *(s32 *)((u8 *)D_801B863C + byte_offset);
            if (id == 13 || id == 14) {
                continue;
            }
        }
        destination = D_801BA55C + copied;
        /*
         * bcopy takes the source first. Keep the surviving IDs in table
         * order.
         */
        bcopy(entry, destination, sizeof(*entry));
        copied++;
    }

    D_801BA6EC = 0;
    D_801BA6F0 = 0;
    D_801BA6E1 = 0;
    func_00003564(0, 1, 1, 0x20, 1, 0x40, 0x1000);
}

/* This local entry has no side effects. */
void func_001DBE0C(void)
{
}

/*
 * Enable drawing, install the two panels on the next update, then poll the list. Return
 * zero in every phase, including after stopping a track.
 */
s32 campaign_music_menu_update(void) {
    switch (D_801BA6EC) {
        case 0:
            D_801BA6E1 = 1;
            D_801BA6EC = 1;
            break;
        case 1:
            panel_create(0, 0, campaign_music_menu_draw_heading, 0x20, 0x20, 0x120, 0x3A);
            panel_create(0x400, 0, campaign_music_menu_draw_list, 0x20, 0x44, 0x120, 0xD0);
            CURSOR_TRACK->active = 1;
            D_801BA6EC++;
            break;
        case 2:
            func_001DB800();
            break;
    }
    /* Reset the drawing pointer to the first visible ID on every update. */
    D_801BA558 = D_801BA55C + D_801BA550->top;
    return 0;
}

/* Clear the frame and run the shared setup when drawing is enabled. */
void campaign_music_menu_prepare_frame(void) {
    campaign_emit_framebuffer_clears();
    if (D_801BA6E1) {
        func_001CFA18();
    }
}
