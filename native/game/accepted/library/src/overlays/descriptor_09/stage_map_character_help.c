/*
 * Character help on the stage map member panel.
 * D_80213EA0 holds a separate MarkerList for each context. A Marker stores coordinates, four
 * neighbor indices and flags used for the text key and pointer image. The member panel sets
 * D_801F36A0 with the pool in bit 0, a display selector in bit 1 and leadership presence in
 * bit 2.
 *
 * When moving a hotspot, check incoming and outgoing links as well as its coordinates. Tagged
 * destinations have special fallbacks when the leadership icon is absent.
 */
#include "game/character_record.h"
#include "game/cold_boot_loader_panels.h"
#include "game/ovl09_draw.h"
#include "game/ovl09_help_markers.h"
#include "game/scenario_loader_draw.h"

/* Coordinates for the four squad slots, then the sound IDs checked by func_0015DF10. */
s32 D_80213BCC[4][2] = { { 4, 30 }, { 42, 18 }, { 24, 50 }, { 62, 38 } };
static u32 D_80213BEC = 0;
u16 g_func_0015DF10_table[16] = {
    0x0010, 0x0001, 0x0006, 0x0002, 0x0005, 0x001B, 0x0013, 0x0015,
    0x0014, 0x02CF, 0x02D0, 0x02D1, 0x02D2, 0x02D3, 0x02D4, 0x0000,
};

/* Each marker records x, y, right, left, down, up and text flags. */
static Marker D_80213C10[22] = {
    { 54, 19, 1, 0, 132, 0, 0x8000 },
    { 80, 19, 2, 0, 7, 1, 0x0001 },
    { 113, 19, 21, 1, 7, 2, 0x0002 },
    { 185, 19, 3, 21, 8, 3, 0x0003 },
    { 36, 35, 5, 4, 9, 0, 0xC004 },
    { 40, 35, 6, 132, 9, 0, 0x0006 },
    { 56, 35, 7, 5, 9, 0, 0x0007 },
    { 78, 35, 8, 6, 9, 1, 0x002B },
    { 170, 35, 16, 7, 16, 3, 0x4000 },
    { 71, 45, 15, 6, 10, 7, 0x0009 },
    { 71, 53, 15, 6, 11, 9, 0x000A },
    { 71, 61, 15, 6, 12, 10, 0x000B },
    { 71, 69, 17, 6, 13, 11, 0x000C },
    { 71, 77, 17, 6, 14, 12, 0x000D },
    { 71, 85, 17, 6, 14, 13, 0x000E },
    { 122, 51, 16, 9, 17, 8, 0x400F },
    { 233, 51, 16, 15, 19, 8, 0x4012 },
    { 126, 81, 18, 14, 17, 15, 0x0015 },
    { 163, 81, 20, 17, 18, 15, 0x0016 },
    { 229, 80, 16, 20, 19, 16, 0x0008 },
    { 213, 80, 19, 18, 20, 16, 0x002D },
    { 153, 19, 3, 2, 8, 21, 0x0022 },
};
static Marker D_80213CEC[15] = {
    { 76, 35, 1, 0, 3, 14, 0x002B },
    { 170, 35, 10, 0, 10, 2, 0x4000 },
    { 185, 19, 2, 14, 1, 2, 0x0025 },
    { 71, 45, 9, 3, 4, 0, 0x0009 },
    { 71, 53, 9, 4, 5, 3, 0x000A },
    { 71, 61, 9, 5, 6, 4, 0x000B },
    { 71, 69, 11, 6, 7, 5, 0x000C },
    { 71, 77, 11, 7, 8, 6, 0x000D },
    { 71, 85, 11, 8, 8, 7, 0x000E },
    { 122, 51, 10, 3, 11, 1, 0x400F },
    { 233, 51, 10, 9, 13, 1, 0x4012 },
    { 126, 81, 12, 8, 11, 9, 0x0015 },
    { 163, 81, 13, 11, 12, 9, 0x0016 },
    { 229, 80, 10, 12, 13, 10, 0x0008 },
    { 153, 19, 2, 0, 0, 14, 0x0022 },
};
static u16 D_80213D82 = 0;
static Marker D_80213D84[12] = {
    { 60, 25, 1, 0, 6, 0, 0xC004 },
    { 64, 25, 2, 128, 6, 1, 0x0006 },
    { 78, 25, 3, 1, 6, 2, 0x0007 },
    { 108, 25, 4, 2, 6, 3, 0x002D },
    { 124, 19, 5, 3, 6, 4, 0x0001 },
    { 166, 19, 9, 4, 9, 5, 0x0003 },
    { 97, 43, 9, 2, 7, 2, 0x002B },
    { 97, 59, 10, 2, 8, 6, 0x4000 },
    { 97, 75, 11, 2, 8, 7, 0x400F },
    { 204, 37, 9, 6, 10, 5, 0x0015 },
    { 204, 56, 10, 7, 11, 9, 0x0016 },
    { 210, 75, 11, 8, 11, 9, 0x4012 },
};
static Marker D_80213DFC[7] = {
    { 97, 43, 4, 0, 1, 3, 0x002B },
    { 97, 59, 5, 1, 2, 0, 0x4000 },
    { 97, 75, 6, 2, 2, 1, 0x400F },
    { 166, 19, 4, 0, 4, 3, 0x0025 },
    { 204, 37, 4, 0, 5, 3, 0x0015 },
    { 204, 56, 5, 1, 6, 4, 0x0016 },
    { 210, 75, 6, 2, 6, 5, 0x4012 },
};
static u16 D_80213E42 = 0;
static Marker D_80213E44[7] = {
    { 60, 25, 1, 0, 5, 0, 0xC004 },
    { 64, 25, 2, 128, 5, 1, 0x0006 },
    { 78, 25, 3, 1, 5, 2, 0x0007 },
    { 106, 25, 4, 2, 5, 3, 0x002D },
    { 124, 19, 4, 3, 5, 4, 0x0001 },
    { 97, 43, 3, 2, 6, 2, 0x002B },
    { 97, 59, 3, 2, 6, 5, 0x4000 },
};
static u16 D_80213E8A = 0;
static Marker D_80213E8C[2] = {
    { 97, 43, 0, 0, 1, 0, 0x002B },
    { 97, 59, 1, 1, 1, 0, 0x4000 },
};
MarkerList D_80213EA0[6] = {
    { D_80213C10, 0, 0, { 0, 0 }, 0x4000 },
    { D_80213CEC, 0, 0, { 0, 0 }, 0x4000 },
    { D_80213D84, 0, 0, { 0, 0 }, 0x4000 },
    { D_80213DFC, 0, 0, { 0, 0 }, 0x4000 },
    { D_80213E44, 0, 0, { 0, 0 }, 0x4000 },
    { D_80213E8C, 0, 0, { 0, 0 }, 0x4000 },
};
static void *D_80213EE8 = 0;
static u8 D_80213EEC = 0;
static u8 D_80213EED = 0;
static u16 D_80213EEE = 0;
static CombatDrawCommand D_80213EF0[8] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3001001, 0x00008000 },
    { 0xE200001C, 0x0F0A7008 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xFA000000, 0xFFFFFFFF },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
    { 0x00000000, 0x00000000 },
};

extern u8 D_801F36A0;
extern s32 D_801F401C;
extern u8 D_801939D4;
extern u8 D_801939D3;
extern u16 *D_801F0CA0;
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
extern u8 D_8018F481;
extern u16 D_801F36BC;
extern u8 D_801F401F;

void *resource_load_decompressed(unsigned int id);
void *resource_free(void *p);
void func_0015DF10(u32 sound);
unsigned char class_get_leadership(int, int);

static s32 func_0015E498(u8 kind);

/* === Cursor lifetime === */
/*
 * Clear the texture pointer only. The release path is stage_map_free_character_help_texture.
 */
void func_0015DF70(void)
{
    D_80213EE8 = 0;
}

/*
 * Load the cursor texture on demand. For scenario members below 100 without the leadership
 * bit, start the corresponding list at marker 1.
 */
void stage_map_init_character_help_cursor(void) {
    u8 flags;
    if (D_80213EE8 == 0) {
        D_80213EE8 = resource_load_decompressed(0x1DC326E);
    }
    flags = D_801F36A0;
    if ((flags & 1) && !(flags & 4) && D_801F401C < 100) {
        s32 offset;
        /*
         * The stride selects the current byte of list 4 or list 2.
         */
        if (!(flags & 2)) {
            offset = 4 * sizeof(MarkerList);
        } else {
            offset = 2 * sizeof(MarkerList);
        }
        ((MarkerList *)((u8 *)D_80213EA0 + offset))->current = 1;
    }
}

/* Release the loaded texture if present and reset the pointer for the next opening. */
void stage_map_free_character_help_texture(void) {
    if (D_80213EE8 != 0) {
        resource_free(D_80213EE8);
    }
    D_80213EE8 = 0;
}

/* === Help panel and directional navigation === */
/*
 * Update the selected list and its animation counter. The configured action opens the current
 * explanation. While panel 0x300 exists it takes priority over cursor movement.
 */
void stage_map_update_character_help_cursor(u8 selector)
{
    u8 current, before, selection;
    s32 index, offset;
    Marker *markers;
    Panel *panel;
    D_80213EEC++;
    markers = D_80213EA0[selector].markers;
    current = D_80213EA0[selector].current;
    if ((*D_800C4BDC & *D_801F0CA0) && !func_0005526c(0x300)) {
        u16 flags = markers[current].flags;
        /*
         * Bit 0x4000 requests a computed key. Otherwise combine the list key with the low
         * byte.
         */
        s32 key = flags & 0x4000 ? func_0015E498((u8)flags) : D_80213EA0[selector].key | (u8)flags;
        /* Copy the pool bit and member byte for the text panel before opening it. */
        D_801939D3 = D_801F36A0 & 1;
        D_801939D4 = D_801F401C;
        func_00054e24(key | 0x30000, 0x200, 152, 142, 168, 158, 24, 130, 296, 170);
        panel = func_0005526c(0x300);
        panel->content->field5F4 = 2;
        panel->content->field5F0 = 255;
        func_0015DF10(16);
        return;
    }
    panel = func_0005526c(0x300);
    if (panel) {
        /* The opening path writes 255. Clear it on the next update that sees the panel. */
        if (panel->content->field5F0 == 255) panel->content->field5F0 = 0;
        return;
    }
    before = D_80213EA0[selector].current;
    /*
     * Cancel resets the index and active byte. Repeats follow left, right, up, down in order.
     */
    if (*D_800C4BDC & 0x4000) {
        D_80213EA0[selector].current = D_80213EA0[selector].field05 = 0;
    } else if (*D_800C4C4C & 0x200) {
        D_80213EA0[selector].current = markers[current].left;
    } else if (*D_800C4C4C & 0x100) {
        D_80213EA0[selector].current = markers[current].right;
    } else if (*D_800C4C4C & 0x800) {
        D_80213EA0[selector].current = markers[current].up;
    } else if (*D_800C4C4C & 0x400) {
        D_80213EA0[selector].current = markers[current].down;
    }
    index = selector;
    offset = index * sizeof(MarkerList);
    /* The movement sound compares the raw destination before stripping a link tag. */
    if (before != ((MarkerList *)((u8 *)D_80213EA0 + offset))->current) {
        func_0015DF10(2);
    }
    selection = ((MarkerList *)((u8 *)D_80213EA0 + offset))->current;
    /*
     * With bit 7 set, missing leadership redirects list 0 to 5 and lists 2 and 4 to 1. All
     * other tagged links keep the low seven bits.
     */
    if (selection & 128) {
        if (index == 0) {
            /* Use the pointer form for the store so KMC keeps the two direct accesses. */
            if (D_801F36A0 & 4) D_80213EA0->current = D_80213EA0[0].current & 127;
            else D_80213EA0[0].current = 5;
        } else {
            u8 target;
            if ((index == 2) | (index == 4)) target = (D_801F36A0 & 4) ? selection & 127 : 1;
            else target = selection & 127;
            ((MarkerList *)((u8 *)D_80213EA0 + offset))->current = target;
        }
    }
}

/* === Pointer image === */
/* Flag 0x8000 places icon 55 on the right. The other variant draws icon 56 at x. */
static inline void draw_image_at(s32 y, s32 right, u16 flags, s32 x) {
    if (flags & 0x8000)
        stage_map_draw_icon(right, y, 55);
    else
        stage_map_draw_icon(x, y, 56);
}

/* Alternate the two palettes every four updates, using the image at texture offset 0x40. */
static inline void draw_marker(Marker *marker, s16 x, u32 width, u32 height, u8 *texture) {
    s32 y;
    s32 left;
    u32 frame;
    u8 *image, *palette;

    left = x;
    frame = D_80213EEC;
    image = texture + 64;
    palette = texture + ((frame << 3) & 32);
    y = marker->y;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213EF0);
    stage_map_load_icon_texture(palette, image, width, height, 1);

    /* KMC needs the halfword round trip to keep the palette and cursor loads in order. */
    x = left;
    left = x;
    draw_image_at(y, x + 16, marker->flags, left);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw the current marker of the requested list with the shared 32 by 16 texture. */
void stage_map_draw_character_help_cursor(u8 selector) {
    Marker *marker;
    marker = (Marker *)(D_80213EA0[selector].current * sizeof(Marker) +
                       (u32)D_80213EA0[selector].markers);

    draw_marker(marker, marker->x, 32, 16, D_80213EE8);
}

/* === Context dependent help keys === */
/*
 * Resolve the low byte of a dynamic marker. The caller adds the panel bits to this key,
 * including the 0x40000 fallback for unhandled kinds.
 */
static s32 func_0015E498(u8 kind) {
    u8 class_id;
    u8 secondary_class_id;
    switch (kind) {
        /*
         * Kind zero uses the secondary class, with class 1 for member zero or a soldier ID.
         */
        case 0:
            if (D_801F401F >= PLAYER_CHARACTER_TABLE_COUNT || D_801F401F == 0) {
                class_id = 1;
            } else if (D_801F36A0 & 1) {
                class_id = g_scenario_character_records[D_801F401F].secondary_class_id;
            } else {
                class_id = g_player_character_records[D_801F401F].record.secondary_class_id;
            }
            /*
             * Stage 4 substitutes 0xE0 for 0x62 in the help key only. The class fields stay
             * intact.
             */
            if (D_8018F481 == 4 && class_id == 0x62) {
                class_id = 0xE0;
            }
            return class_id | 0x5000;
        case 4:
            /*
             * Kind 4 queries both class IDs. An out of range or empty member supplies two
             * zeros.
             */
            secondary_class_id = 0;
            if (D_801F401F >= PLAYER_CHARACTER_TABLE_COUNT || D_801F401F == 0) {
                class_id = 0;
            } else if (D_801F36A0 & 1) {
                class_id = g_scenario_character_records[D_801F401F].primary_class_id;
                secondary_class_id = g_scenario_character_records[D_801F401F].secondary_class_id;
            } else {
                class_id = g_player_character_records[D_801F401F].record.primary_class_id;
                secondary_class_id = g_player_character_records[D_801F401F].record.secondary_class_id;
            }
            return class_get_leadership(class_id, secondary_class_id) == 2 ? 0x4005 : 0x4004;
        /*
         * Use the position kind in the upper byte of D_801F36BC. The action ID occupies the
         * low byte.
         */
        case 15:
            return ((D_801F36BC >> 8) + 15) | 0x4000;
        case 18:
            return ((D_801F36BC >> 8) + 18) | 0x4000;
        default:
            return 0x40000;
    }
}
