/*
 * Stage map site panel
 *
 * stage_site_dispatch_with_owner_faction supplies the site, strip, faction and side.
 * SitePanelState keeps the two Panel handles and their art together while D_80214E84
 * tells the map and overview when the slot is busy.
 *
 * Edit the image callback for icon priority or number formatting. For the underlying
 * values, stage_site_load_records_or_refresh_occupants reads the base and rate from
 * offsets +0x16 and +0x18 of each 0x1C byte resource row.
 */

#include "game/boot_command_stream.h"
#include "game/boot_state_slot_callbacks.h"
#include "game/cutscene_panels.h"
#include "game/icon_coordinate.h"
#include "game/map_unit.h"
#include "game/panel_constructor.h"
#include "game/scenario_loader_171ea0.h"
#include "game/scenario_loader_draw.h"
#include "game/stage_site.h"
#include "game/texture_load_calls.h"

/* Use the six-argument drawing macro for the rectangles below. */
#undef PANEL_RECT
#include "game/scenario_panel_rect.h"

/* === Panel state and site data === */

typedef struct {
    u8 unk00[0x5C];
    s16 site_index;
    u8 site_mode, unk5F;
    void *label;
    u8 phase, timer, unk66[2];
    Panel *label_panel, *image_panel;
    u8 *strips70, *image74, *strips78, *image7C;
} SitePanelState;

typedef struct {
    u16 flags;
    u8 flags2;
    u8 flags3;
    u8 unk04[0x10];
    BootStateSlotCallback update;
    BootStateSlotCallback draw;
    BootStateSlotCallback exit;
    u16 size;
    u8 unk22[2];
    s32 field_24;
} SceneSlot;

/*
 * The full row starts with the label. The StageSiteRecord view starts at +0x1C, where
 * flags, field_1E and value correspond to flags, rate and base.
 */
typedef struct {
    u8 prefix[0x1c];
    u16 flags;
    u8 field_1E, pad1F;
    u16 value, pad22;
} SiteRecord;

extern s16 D_8021AFB0;
u8 D_8021AFB2;
s8 D_8021AFB3;
u8 D_8021AFB4;
extern u8 D_80214E84;
extern u8 D_800E91D0[];
static SitePanelState *D_8021AA70 = (SitePanelState *)D_800E91D0;
static u8 dataPadding[12] = { 0 };
extern SceneSlot D_800E7A30;
extern u8 D_800E7A33;
extern u16 *D_800C4BDC;
extern s32 D_801F1070;
extern SiteRecord D_801951B0[];
extern s32 D_801F0DE0;
extern u8 D_80219010[];
extern u8 D_80219690[];
extern u8 D_80219890[];
extern u8 D_80219F10[];
extern u8 D_8021A590[];
extern u8 D_8021A730[];
extern u8 D_801F365D;
extern s32 D_801F0DE8;
extern s32 D_801F3658;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
extern u8 D_80210219;

int func_0000735C(unsigned short, void *, short, short, unsigned short, unsigned short, unsigned short);
void D_8017C384(struct Panel *);
void D_8020CDA0(s32 se);
s32 func_0005148c(void *record);
s32 func_801DD244(void);
void D_80179018(void);
u8 D_801DADF0(void *unit);
s32 D_801DD244(void);
s32 D_80186210(s32 a);

void stage_site_init_panel_slot(int slot);
void stage_site_update_panel(int slot);
static void func_00172298(void);
static void func_00172364(void);
void stage_site_panel_draw_callback(int slot);

/* === Opening and dismissal === */

/*
 * Queue the slot for site_index and set the active byte. strip_index selects the site
 * art, image_index is saved as a signed faction byte and image74_index selects the
 * side image.
 */
void stage_site_open_panel(s16 site_index, u8 strip_index, u8 image_index, u8 image74_index) {
    D_8021AFB0 = site_index;
    D_8021AFB2 = strip_index;
    D_8021AFB3 = image_index;
    D_8021AFB4 = image74_index;
    func_0000735C(0xC000, stage_site_init_panel_slot, 0x66, 0x41, 0x70, 0x4B, 0xC8);
    D_80214E84 = 1;
}

/* Return the active byte, which stays set while both panels close. */
unsigned char stage_site_get_panel_active(void)
{
    return *(unsigned char *)0x80214E84;
}

/*
 * Install the callbacks on the shared slot and set its size to 0x80. The slot argument
 * is unused. Load the art before creating the panels.
 */
void stage_site_init_panel_slot(int slot) {
    D_800E7A30.flags2 |= 8;
    D_800E7A33 |= 1;
    D_800E7A30.flags2 |= 1;
    D_800E7A30.flags |= 0x200;
    D_800E7A30.update = stage_site_update_panel;
    D_800E7A30.draw = stage_site_panel_draw_callback;
    D_800E7A30.size = 0x80;
    D_800E7A30.field_24 = 0;
    D_8021AA70->site_index = D_8021AFB0;
    D_8021AA70->site_mode = 0;
    D_8021AA70->label = 0;
    D_8021AA70->phase = 0;
    D_8021AA70->timer = 0;
    D_8021AA70->label_panel = 0;
    D_8021AA70->image_panel = 0;
    D_8021AA70->strips70 = 0;
    D_8021AA70->image74 = 0;
    D_8021AA70->strips78 = 0;
    D_8021AA70->image7C = 0;
    func_00172298();
}

/*
 * Refresh the label and owner mode, then advance one phase of the panel lifetime. The
 * callback uses shared state regardless of slot. Only phase 1 accepts input.
 */
void stage_site_update_panel(int slot) {
    /*
     * An invalid index requests slot removal and leaves the label on row zero. The
     * image callback still uses the original index.
     */
    SiteRecord *site = &D_801951B0[0];
    if ((u16)D_8021AA70->site_index < D_801F1070) {
        site = &D_801951B0[(u16)D_8021AA70->site_index];
    } else {
        D_800E7A30.flags2 |= 2;
    }
    /* Ownership bit 0x02 takes priority over 0x04 when both are set. */
    if (!(site->flags & 6)) {
        D_8021AA70->site_mode = 0;
    } else if (site->flags & 2) {
        D_8021AA70->site_mode = 1;
    } else {
        D_8021AA70->site_mode = 2;
    }
    D_8021AA70->label = site;
    switch (D_8021AA70->phase) {
        case 0:
            if (D_8021AA70->label_panel == 0) {
                Panel *label_panel;
                Panel *image_panel;
                label_panel = D_8017BFB0(0, 0, stage_site_draw_panel_label, 100, 110, 220, 210, 80, 90, 240, 230);
                D_8021AA70->label_panel = label_panel;
                label_panel->flags |= 3;
                image_panel = D_8017BFB0(0, 0, stage_site_draw_panel_image, 80, 40, 240, 190, 60, 20, 260, 210);
                D_8021AA70->image_panel = image_panel;
                image_panel->flags |= 3;
            }
            /* Test before incrementing. Starting at zero, call 10 enables phase 1. */
            if (D_8021AA70->timer >= 9) {
                D_8021AA70->phase = 1;
                D_8021AA70->timer = 0;
            } else {
                D_8021AA70->timer++;
            }
            break;
        case 1:
            /* Either bit in this fixed mask starts dismissal and plays sound 1. */
            if (*D_800C4BDC & 0xC000) {
                D_8021AA70->phase = 2;
                D_8020CDA0(1);
            }
            break;
        case 2:
            if (D_8021AA70->label_panel != 0) {
                D_8017C384(D_8021AA70->label_panel);
                D_8017C384(D_8021AA70->image_panel);
                D_8021AA70->label_panel = 0;
                D_8021AA70->image_panel = 0;
            }
            /* Call 18 of phase 2 schedules release on the following update. */
            if (D_8021AA70->timer >= 17) {
                D_8021AA70->phase = 3;
                D_8021AA70->timer = 0;
            } else {
                D_8021AA70->timer++;
            }
            break;
        case 3:
            func_00172364();
            D_80214E84 = 0;
            D_800E7A30.flags2 |= 2;
            break;
    }
}

/* === Shared artwork === */

/* Use strips70 as the load guard for all four selectors in group 0x16. */
static void func_00172298(void) {
    if (D_8021AA70->strips70 == 0) {
        D_8021AA70->strips70 = func_0000978C(0x218E9B4, 0x16, -3, 0);
        D_8021AA70->image74 = func_0000978C(0x218E9B4, 0x16, -3, D_8021AFB4 + 0x14);
        D_8021AA70->strips78 = func_0000978C(0x218E9B4, 0x16, -3, D_8021AFB2 + 1);
        /* A faction of -1 still loads selector 11. Only its draw is skipped. */
        D_8021AA70->image7C = func_0000978C(0x218E9B4, 0x16, -3, D_8021AFB3 + 0xC);
    }
}

/* Release the group once and clear all four cached pointers together. */
static void func_00172364(void) {
    if (D_8021AA70->strips70 != 0) {
        D_80079618(0x218E9B4, 0x16, -0x11);
        D_8021AA70->strips70 = 0;
        D_8021AA70->image74 = 0;
        D_8021AA70->strips78 = 0;
        D_8021AA70->image7C = 0;
    }
}

/* === Label and image callbacks === */

/* Compare the low byte to the minimum span. The caller also narrows the width. */
static inline u32 label_width(u32 measured, u8 minimum)
{
    if ((u8)measured < minimum) {
        return minimum;
    }
    return measured;
}

/* Center the label at x = 160 with a minimum frame span of 77 for this panel page. */
void stage_site_draw_panel_label(Panel *panel, s32 index)
{
    s32 left, y;
    u32 width;
    u32 text_width;

    if (PANEL_ALPHA(panel, index)) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000523b4(PANEL_ALPHA(panel, index));
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
        COMBAT_DRAW_PAIR(0xFA000000, 0xffffff00 | (u8)PANEL_ALPHA(panel, index));
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        text_width = func_0005148c(D_8021AA70->label);
        width = label_width((u8)text_width, 77);
        left = 144 - (width >> 1);
        y = 146;
        stage_map_load_icon_texture(D_801F36C0 + 0x520, D_801F0B90 + 0x3e28, 32, 45, 10);
        stage_map_draw_icon(left, y, 118);
        PANEL_RECT(left + 16, y + 3, left + ((u16)width + 16), y + 24, 0, 24);
        {
            s32 span = (u16)width + 16;
            stage_map_draw_icon(left + span, y, 119);
        }
        if ((u8)text_width < 77) {
            left = 160 - ((u8)text_width >> 1);
        } else {
            left += 16;
        }
        func_0004ef34(D_8021AA70->label, left, y + 6);
    }
}

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define LOAD_IMAGE(image, format, tile_flags, block, tile, wrap, size) { \
    EMIT(format, (u32)(image)); \
    EMIT((format) == 0xfd100000 ? 0xf5100000 : 0xf5500000, tile_flags); \
    EMIT(0xe6000000, 0); \
    EMIT(0xf3000000, block); \
    SYNC(); \
    EMIT(tile, wrap); \
    EMIT(0xf2000000, size); \
}
#define RECT(x0,y0,x1,y1,s) PANEL_RECT(x0,y0,x1,y1,s,0)

/* Draw the site art at the page alpha, then conditionally add the icon and values. */
void stage_site_draw_panel_image(Panel *panel, s32 index)
{
    SiteRecord *site = D_801951B0;
    s32 field_index;
    s32 strip, x, y;
    u8 *image;
    if (!PANEL_ALPHA(panel, index)) {
        return;
    }
    x = 114;
    y = 72;
    site += (u16)D_8021AA70->site_index;
    SYNC();
    func_000523b4(PANEL_ALPHA(panel, index));
    SYNC();
    EMIT(0xe200001c, 0x00504240);
    EMIT(0xfcff9bff, 0xff34fe7f);
    EMIT(0xe3001201, 0x2000);
    EMIT(0xe3001001, 0);
    EMIT(0xfb000000, (u8)PANEL_ALPHA(panel, index));
    /* The common layer advances four pixels per 0x2E0 bytes. */
    image = D_8021AA70->strips70;
    for (strip = 0; strip < 19; ++strip) {
        LOAD_IMAGE(image + strip * 0x2e0, 0xfd100000, 0x07014070, 0x0716f05a, 0xf5102e00, 0x14070, 0x16c00c);
        stage_map_draw_icon(x, y + strip * 4, 114);
        SYNC();
    }
    /* Two full strips and a shorter third strip share the 0xFC0 byte stride. */
    image = D_8021AA70->strips78;
    for (strip = 0; strip < 2; ++strip) {
        LOAD_IMAGE(image + strip * 0xfc0, 0xfd100000, 0x07014070, 0x077df062, 0xf5102a00, 0x14070, 0x14c05c);
        stage_map_draw_icon(x, y + strip * 24, 115);
        SYNC();
    }
    LOAD_IMAGE(image + strip * 0xfc0, 0xfd100000, 0x07014070, 0x0763b062, 0xf5102a00, 0x14070, 0x14c048);
    stage_map_draw_icon(x, y + strip * 24, 116);
    SYNC();
    if (D_8021AFB3 >= 0) {
        LOAD_IMAGE(D_8021AA70->image7C, 0xfd100000, 0x07000000, 0x0718f19a, 0xf5100a00, 0, 0x4c04c);
        stage_map_draw_icon(x + 68, y, 117);
        SYNC();
    }
    /*
     * Omit the icon and both numeric rows during overview state 0x1A or on the six
     * stages selected by func_801DD244 (0x27, 0x2F, 0x30, 0x33, 0x3C and 0x3D).
     */
    if (D_801F0DE0 != 26 && !func_801DD244()) {
        if (site->flags & 0x300) {
            /* Bit 0x100 wins over 0x200 when both icon bits are set. */
            func_000E4FE4(0x0218e9b4, 1, 2, site->flags & 0x100 ? 20 : 21, 16);
            RECT(x + 5, y + 54, x + 21, y + 70, 0);
            SYNC();
            LOAD_IMAGE(D_80219010, 0xfd100000, 0x07000000, 0x0733f100, 0xf5101000, 0, 0x7c064);
            RECT(x, y + 50, x + 32, y + 76, 0);
            SYNC();
        }
        {
            u8 saved_mode;

            SYNC();
            saved_mode = D_8018F480;
            D_8018F480 = 2;
            EMIT(0xed000000, 0x4fc3bc);
            SYNC();
            EMIT(0xe3001001, 0x8000);
            EMIT(0xfd100000, (u32)D_80219690);
            EMIT(0xe8000000, 0);
            EMIT(0xf5000100, 0x07000000);
            EMIT(0xe6000000, 0);
            EMIT(0xf0000000, 0x073fc000);
            SYNC();
            LOAD_IMAGE(D_80219890, 0xfd500000, 0x07000070, 0x0733f09e, 0xf5481a00, 0x70, 0x19c03c);
            RECT(x - 20, y + 105, x + 84, y + 121, 0);
            SYNC();
            LOAD_IMAGE(D_80219F10, 0xfd500000, 0x07000070, 0x0733f09e, 0xf5481a00, 0x70, 0x19c03c);
            RECT(x - 20, y + 121, x + 84, y + 137, 0);
            SYNC();
            LOAD_IMAGE(D_8021A590, 0xfd500000, 0x07000060, 0x070cf09e, 0xf5481a00, 0x60, 0x19c00c);
            RECT(x + 84, y + 119, x + 119, y + 123, 0);
            RECT(x + 84, y + 133, x + 119, y + 137, 0);
            SYNC();
            /*
             * Row zero uses the unsigned base. Row one shows the low seven rate bits,
             * with 0xFF mapped to 50 before masking.
             */
            for (field_index = 0; field_index < 2; ++field_index) {
                u32 row = field_index == 0 ? 5 : 19;
                u8 value = site->field_1E;
                u32 hundreds, tens, ones;
                /*
                 * Rates 0x32, 0xB2 and 0xFF all display 50. For player capture scoring
                 * in func_0012FBB8, 0xB2 adds 40 and 0xFF skips the Chaos Frame
                 * update. Keep the raw byte intact.
                 */
                value = (u8)value != 255 ? ((value & 128) ? (value & 127) : value) : 50;
                LOAD_IMAGE(D_8021A730, 0xfd500000, 0x07000070, 0x0719f09e, 0xf5481a00, 0x70, 0x19c01c);
                /*
                 * Each digit spans eight texels. There is no thousands slot or cap on
                 * the hundreds index.
                 */
                hundreds = field_index == 0 ? (u16)(site->value / 100) : (u8)((u8)value / 100);
                if (hundreds) {
                    RECT(x + 84, (s16)(y + (row + 105)), x + 92, (s16)(y + (row + 105)) + 8, hundreds * 8);
                }
                tens = field_index == 0 ? (u16)(site->value % 100) / 10 : (u8)((u8)value % 100) / 10;
                /* Keep a zero tens digit after a nonzero hundreds digit. */
                if ((hundreds != 0) | (tens != 0)) {
                    RECT(x + 92, (s16)(y + (row + 105)), x + 100, (s16)(y + (row + 105)) + 8, tens * 8);
                }
                ones = field_index == 0 ? site->value % 10 : (u8)value % 10;
                RECT(x + 100, (s16)(y + (row + 105)), x + 108, (s16)(y + (row + 105)) + 8, ones * 8);
                SYNC();
            }
            D_8018F480 = saved_mode;
        }
    }
}

#undef EMIT
#undef SYNC
#undef LOAD_IMAGE
#undef RECT

/* Run the shared draw hook and reset D_8018F480 for the next pass. */
void stage_site_panel_draw_callback(int slot) {
    D_80179018();
    D_8018F480 = 0;
}

/* === Map and command menu return === */

/* Wait for resource release, then clear both map states and unlock the cursor. */
void stage_site_return_to_map_after_panel(void) {
    if (D_80214E84 == 0) {
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        D_801F365D &= 0xFE;
    }
}

/*
 * After dismissal, restore unit menu state 4 and its mode for the selected unit. The
 * default group and position are (5, 1). The location test reads this unit directly,
 * even if the opening command used a legion anchor.
 */
void stage_site_return_to_unit_menu_after_panel(void) {
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    /* KMC reserves these bytes in the original stack frame. */
    u8 frame_storage[16];
    if (D_80214E84 != 0) {
        return;
    }
    D_801F0DE0 = 4;
    D_801F0FE1 = D_801DADF0(unit);
    D_801F0FDF = 5;
    D_801F0FE0 = 1;
    /*
     * Stage bit 0x1E selects (0, 2) on any stage. On the six stages above, an unowned
     * site also selects (0, 2). An owned site with the bit clear uses (5, 0).
     */
    if ((D_801DD244() && !(g_stage_site_records[unit->location].flags & 6)) || D_80186210(30)) {
        D_801F0FDF = 0;
        D_801F0FE0 = 2;
    } else if (D_801DD244()) {
        D_801F0FE0 = 0;
    }
    D_80210219 = 0x11;
}
