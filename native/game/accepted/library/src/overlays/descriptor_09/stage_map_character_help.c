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
#include "game/scenario_loader_draw.h"

typedef struct {
    s16 x, y;
    u8 right, left, down, up;
    u16 flags;
} Marker;

typedef struct {
    Marker *markers;
    u8 current, field05;
    u8 pad06[2];
    u32 key;
} MarkerList;

extern void *D_80213EE8;
extern u8 D_801F36A0;
extern s32 D_801F401C;
extern u8 D_80213EA4[];
extern MarkerList D_80213EA0[];
extern u8 D_80213EEC;
extern u8 D_801939D4;
extern u8 D_801939D3;
extern u16 *D_801F0CA0;
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
extern u8 data_00165060[];
extern u8 D_8018F481_check1;
extern u8 D_80193BC0_copy[][0x38];
extern u8 D_80195560_copy[][0x34];
extern u16 D_801F36BC;
extern u8 D_801F401F;

void *D_8009DD38(unsigned int id);
void *func_000016C4(void *p);
void func_0015DF10(u32 sound);
unsigned char D_8016DEC4(int, int);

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
        D_80213EE8 = D_8009DD38(0x1DC326E);
    }
    flags = D_801F36A0;
    if ((flags & 1) && !(flags & 4) && D_801F401C < 100) {
        s32 offset;
        /*
         * D_80213EA4 addresses the first current byte. The 0x0C stride selects list 4 or list
         * 2.
         */
        if (!(flags & 2)) {
            offset = 0x30;
        } else {
            offset = 0x18;
        }
        D_80213EA4[offset] = 1;
    }
}

/* Release the loaded texture if present and reset the pointer for the next opening. */
void stage_map_free_character_help_texture(void) {
    if (D_80213EE8 != 0) {
        func_000016C4(D_80213EE8);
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
            if (D_801F36A0 & 4) D_80213EA0[0].current = D_80213EA4[0] & 127;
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
    COMBAT_DRAW_PAIR(0xDE000000, (u32)data_00165060);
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
    enum {
        PRIMARY_CLASS_OFFSET = (u32)&((CharacterRecord *)0)->primary_class_id,
        SECONDARY_CLASS_OFFSET = (u32)&((CharacterRecord *)0)->secondary_class_id
    };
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
                class_id = D_80195560_copy[D_801F401F][SECONDARY_CLASS_OFFSET];
            } else {
                class_id = D_80193BC0_copy[D_801F401F][SECONDARY_CLASS_OFFSET];
            }
            /*
             * Stage 4 substitutes 0xE0 for 0x62 in the help key only. The class fields stay
             * intact.
             */
            if (D_8018F481_check1 == 4 && class_id == 0x62) {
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
                class_id = D_80195560_copy[D_801F401F][PRIMARY_CLASS_OFFSET];
                secondary_class_id = D_80195560_copy[D_801F401F][SECONDARY_CLASS_OFFSET];
            } else {
                class_id = D_80193BC0_copy[D_801F401F][PRIMARY_CLASS_OFFSET];
                secondary_class_id = D_80193BC0_copy[D_801F401F][SECONDARY_CLASS_OFFSET];
            }
            return D_8016DEC4(class_id, secondary_class_id) == 2 ? 0x4005 : 0x4004;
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
