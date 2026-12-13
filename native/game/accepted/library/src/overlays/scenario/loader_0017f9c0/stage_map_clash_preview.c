/*
 * Stage map clash preview
 *
 * Each BattleSideSource selects a squad. Its first member supplies the name and class
 * pair for that side. D_80214EA4 and D_80214EA8 hold the name panels, while D_8021E121
 * and D_8021E122 hold the mapped directions for the icons and portraits.
 *
 * For identity changes, check the stage 0x26 name test separately from the class
 * selection in stage_map_load_clash_leader_portraits. For larger art, keep the buffer
 * sizes and strip layout in func_0017FF4C together.
 */

#include "game/battle_clash.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/display_list_cursor.h"
#include "game/ovl08_marker.h"
#include "game/panel_constructor.h"
#include "game/scenario_17f9c0.h"
#include "game/scenario_loader_draw.h"
#include "game/texture_load_calls.h"

/* === Preview state and artwork === */

extern u8 D_80214A68;
extern u8 D_8021E120;
extern Panel *D_80214EA4;
extern Panel *D_80214EA8;
extern u8 D_8018F481;
extern u8 D_801E8564[];
extern void *D_801F3654;
u8 D_8021E121;
u8 D_8021E122;
extern u8 D_8021AB98;
extern u8 D_80213648[];
static u8 D_802179B0[] = {
    0x7B, 0xDF, 0x94, 0xA5, 0x03, 0x42, 0x00, 0x01, 0x08, 0x41, 0x10, 0x83,
    0x42, 0x0F, 0x19, 0x47, 0x21, 0x89, 0x29, 0xCB, 0x32, 0x0D, 0x42, 0x91,
    0x4A, 0xD3, 0x53, 0x15, 0x21, 0x07, 0x29, 0x49, 0x31, 0x8B, 0x39, 0xCD,
    0x42, 0x0F, 0x4A, 0x51, 0x52, 0x93, 0x5A, 0xD5, 0x63, 0x17, 0x6B, 0x59,
    0x73, 0x9B, 0x08, 0x01, 0x10, 0x43, 0x18, 0x85, 0x20, 0xC7, 0x29, 0x09,
    0x31, 0x4B, 0x39, 0x8D, 0x41, 0xCF, 0x4A, 0x11, 0x52, 0x53, 0x5A, 0x95,
    0x62, 0xD7, 0x6B, 0x19, 0x73, 0x5B, 0x7B, 0x9D, 0x8C, 0x21, 0x83, 0xDF,
    0x94, 0x63, 0x52, 0x95, 0x29, 0x01, 0x29, 0x07, 0x31, 0x49, 0x39, 0x8B,
    0x41, 0xCD, 0x4A, 0x0F, 0x52, 0x51, 0x5A, 0x93, 0x6B, 0x17, 0x31, 0x45,
    0x41, 0xCD, 0x10, 0x43, 0x18, 0x85, 0x20, 0xC7, 0x29, 0x09, 0x31, 0x4B,
    0x39, 0x8D, 0x41, 0xCF, 0x4A, 0x11, 0x52, 0x53, 0x5A, 0x95, 0x62, 0xD7,
    0x6B, 0x19, 0x73, 0x5B, 0x7B, 0x9D, 0x83, 0xDF, 0x4A, 0x0D, 0x52, 0x4F,
    0x5A, 0x91, 0x6B, 0x15, 0x20, 0xC5, 0x29, 0x07, 0x31, 0x49, 0x39, 0x8B,
    0x41, 0xCD, 0x4A, 0x0F, 0x52, 0x51, 0x5A, 0x93, 0x62, 0xD5, 0x00, 0x01,
    0x08, 0x43, 0x10, 0x85, 0x18, 0xC7, 0x21, 0x09, 0x29, 0x4B, 0x31, 0x8D,
    0x39, 0xCF, 0x42, 0x11, 0x4A, 0x53, 0x52, 0x95, 0x5A, 0xD7, 0x63, 0x19,
    0x6B, 0x5B, 0x73, 0x9D, 0x7B, 0xDF, 0x84, 0x21, 0x8C, 0x63, 0xBD, 0xEF,
    0xB5, 0xAD, 0xAD, 0x6B, 0xA5, 0x29, 0x8C, 0x63, 0x84, 0x21, 0x73, 0x9D,
    0x63, 0x19, 0x5A, 0xD7, 0x52, 0x95, 0x52, 0x95, 0x4A, 0x53, 0x42, 0x11,
    0x39, 0xCF, 0x31, 0x8D, 0x29, 0x4B, 0x21, 0x09, 0x18, 0xC7, 0x10, 0x85,
    0x08, 0x43, 0x00, 0x01,
};
extern u8 D_80217BB0[];
extern u8 D_8021A3B0[];
extern u8 D_802178B0[];
extern u8 D_8021A730[];
extern u8 *D_80214F54[];
extern u16 *D_80214E88[];
extern float D_801976E0;
extern float D_801976EC;
extern u8 D_80187C59[][0x48];
extern u8 D_8021AB9C[];
extern u8 D_8021ABA0[];
extern const double D_8021E0D0;
extern const double D_8021E0D8;
extern const double D_8021E0E0;
extern const double D_8021E0E8;
extern const double D_8021E0F0;
extern const double D_8021E0F8;

/* === Panel setup and leader names === */

/*
 * Create the preview and reset its fade only while D_80214A68 is clear. Repeated calls
 * with the gate set leave the panels and alpha alone.
 */
void stage_map_init_clash_preview_once(void)
{
    if (D_80214A68 == 0) {
        stage_map_create_clash_preview_panels();
        D_8021E120 = 0;
        D_80214A68++;
    }
}

/*
 * Load both portraits before creating the right and left name panels. Both panels
 * share a callback that distinguishes them by pointer.
 */
void stage_map_create_clash_preview_panels(void)
{
    stage_map_load_clash_leader_portraits();
    D_80214EA4 = func_00051eb0(0, 0, stage_map_draw_clash_leader_name, 288, 208, 296, 216, 186, 208, 296, 226);
    D_80214EA8 = func_00051eb0(0, 0, stage_map_draw_clash_leader_name, 24, 208, 32, 216, 24, 208, 134, 226);
}

#define EMIT_PAIR(a, b) { g_display_list_cursor->first = (a); g_display_list_cursor->second = (b); g_display_list_cursor++; }
#define FIXED_COORD(v) (((u32)(v) * 4) & 0xFFF)
#define RECTANGLE(x, y, right, s) { \
    COMBAT_DRAW_PAIR(0xE4000000 | (FIXED_COORD(right) << 12) | FIXED_COORD((y) + 1), \
                     (FIXED_COORD((x) + 10) << 12) | FIXED_COORD((y) - 7)); \
    COMBAT_DRAW_PAIR(0xE1000000, s); \
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400); \
}

/*
 * Draw member zero for the requested panel page. The right panel reads the player pool
 * and the left reads the scenario pool. Only the left label has a substitution.
 */
void stage_map_draw_clash_leader_name(Panel *panel, s32 index)
{
    s32 x, y;
    s32 unit_slot;

    if (PANEL_ALPHA(panel, index) != 0) {
        x = panel->field2C;
        y = panel->field30;
        EMIT_PAIR(0xE7000000, 0);
        func_000523b4(PANEL_ALPHA(panel, index));
        stage_map_set_scissor(panel->field2C, panel->field30 - 8, panel->field34, panel->field38);
        {
            CombatDrawCommand *sync = g_display_list_cursor;
            /* KMC barrier: prevents D_80214EA4 load hoisting ahead of sync store. */
            do {
                sync->first = 0xE7000000;
            } while (0);
            sync->second = 0;
            g_display_list_cursor = sync + 1;
        }
        if (panel == D_80214EA4) {
            func_000E4BE0(0x02093576, 2, 2);
            {
                CombatDrawCommand *packet = g_display_list_cursor;
                packet[0].first = 0xE7000000;
                packet[0].second = 0;
                packet[1].first = 0xE4000000 | (FIXED_COORD(x + 58) << 12) | FIXED_COORD(y + 1);
                packet[1].second = (FIXED_COORD(x + 10) << 12) | FIXED_COORD(y - 7);
                packet[2].first = 0xE1000000;
                packet[2].second = 0x500;
                packet[3].first = 0xF1000000;
                packet[3].second = 0x04000400;
                packet[4].first = 0xE7000000;
                packet[4].second = 0;
                unit_slot = g_battle_side0_source.squad_index;
                gTitleCardDisplayListCursor = packet + 1;
                gTitleCardDisplayListCursor = packet + 2;
                gTitleCardDisplayListCursor = packet + 3;
                gTitleCardDisplayListCursor = packet + 4;
                gTitleCardDisplayListCursor = packet + 5;
            }
            func_0004ef34(g_player_character_records[D_801971F2[unit_slot].members[0]].record.name, x + 10, y + 1);
        } else {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3001001, 0);
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F3654);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0753F062);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5102A00, 0x00080200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0014C03C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            RECTANGLE(x, y, x + 42, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            /*
             * Stage 0x26, squad 30 uses D_801E8564 while unit 30 lacks the clash mark.
             * This test reads neither class byte and leaves the portrait intact.
             */
            if (D_8018F481 == 0x26 && g_battle_side1_source.squad_index == 30 && !(g_map_unit_ptrs[30]->flags & 0x01000000)) {
                func_0004ef34(D_801E8564, x + 10, y + 1);
            } else {
                func_0004ef34(g_scenario_character_records[D_801971F2[g_battle_side1_source.squad_index].members[0]].name, x + 10, y + 1);
            }
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

#undef EMIT_PAIR
#undef FIXED_COORD
#undef RECTANGLE

/* === Clash artwork === */

/* Use quarter pixels for screen edges and compensate S and T at clipped origins. */
#define QUARTER_PIXEL(value) ((s32)((u32)(value) << 2))
#define CLIPPED_PIXEL(value) ((s16)QUARTER_PIXEL(value) > 0 ? (s16)QUARTER_PIXEL(value) : 0)
#define TEXTURE_STEP(value) (((s16)QUARTER_PIXEL(value) * 1024) >> 7)
#define CLIPPED_STEP(value) (TEXTURE_STEP(value) < 0 ? TEXTURE_STEP(value) : 0)
#define TEXTURE_S(left, start) ((start) - ((s16)QUARTER_PIXEL(left) < 0 ? CLIPPED_STEP(left) : 0))
#define TEXTURE_T(top) (0 - (QUARTER_PIXEL(top) < 0 ? CLIPPED_STEP(top) : 0))
#define DRAW_TEXTURE_RECT(left, top, right, bottom, start_s) { \
    CombatDrawCommand *rectangle = g_display_list_cursor++; \
    rectangle->first = COMBAT_DRAW_FIELD(CLIPPED_PIXEL(right), 12, 12) | \
        ((COMBAT_DRAW_FIELD(CLIPPED_PIXEL(bottom), 0, 12) | 0xE4000000) & 0xFF000FFF); \
    rectangle->second = COMBAT_DRAW_FIELD(CLIPPED_PIXEL(left), 12, 12) | \
                        COMBAT_DRAW_FIELD(CLIPPED_PIXEL(top), 0, 12); \
    { \
        CombatDrawCommand *origin = rectangle + 1; \
        g_display_list_cursor = rectangle + 2; \
        origin->first = 0xE1000000; \
        origin->second = COMBAT_DRAW_FIELD(TEXTURE_S(left, start_s), 16, 16) | \
                         COMBAT_DRAW_FIELD(TEXTURE_T(top), 0, 16); \
    } \
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Fade in the background, direction icons and portraits by 16 per draw up to 255. */
void func_0017FF4C(void)
{
    s32 portrait_strip;
    s32 index, x, y, texture_column, tile_words;
    u8 icon_height, icon_index;
    s32 base_x = 97, base_y = 119;
    s32 alpha = D_8021E120 + 16;

    if (alpha > 255) {
        alpha = 255;
    }
    D_8021E120 = alpha;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_802179B0);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    /* Draw the background in eight full strips and a seven-pixel final strip. */
    for (index = 0; index < 8; index++) {
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_80217BB0 + index * 0x500));
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x0727F080);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5482000, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0x1FC024);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_TEXTURE_RECT(base_x, base_y + index * 10, base_x + 128, base_y + (index * 10 + 10), 0);
    }
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8021A3B0);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x071BF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5482000, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x1FC018);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    DRAW_TEXTURE_RECT(base_x, base_y + (index * 10), base_x + 128, base_y + 87, 0);

    for (index = 0; index < 2; index++) {
        x = base_x + 25;
        y = base_y + 8;
        if (index == 0) {
            icon_index = D_8021E121;
        } else {
            icon_index = D_8021E122;
        }
        /* Directions 0, 1, 2 and 3 use icon indices 0, 3, 2 and 1 respectively. */
        switch (icon_index) {
        case 0:
            icon_index = 0;
            x += 8;
            break;
        case 1:
            icon_index = 3;
            y += 13;
            break;
        case 2:
            icon_index = 2;
            x += 21;
            y += 18;
            break;
        case 3:
            icon_index = 1;
            x += 28;
            y += 6;
            break;
        }
        if (index == 0) {
            x += 30;
            y += 32;
        }
        icon_height = 12;
        if (icon_index == 3) {
            icon_height = 11;
        }
        /*
         * Each side has four 32 byte palettes. Two consecutive steps share a palette.
         */
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_802178B0 + (((D_8021AB98 & 15) >> 1) + index * 4) * 32));
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8021A730 + icon_index * 0x120));
        COMBAT_DRAW_PAIR(0xF5500000, 0x07040100);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        {
            CombatDrawCommand *block;
            tile_words = ((icon_height * 24 + 1) >> 1) - 1;
            block = g_display_list_cursor;
            g_display_list_cursor = block + 1;
            block->first = 0xF3000000;
            if (tile_words >= 0x800) {
                tile_words = 0x7FF;
            }
            block->second = 0x070002AB | ((tile_words & 0xFFF) << 12);
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5480600, 0x40100);
        COMBAT_DRAW_PAIR(0xF2000000, 0x5C000 | (((icon_height - 1) * 4) & 0xFFF));
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_TEXTURE_RECT(x, y, x + 24, y + icon_height, 0);
    }
    /* Bit 7 reverses the cycle. Step up through 7, then down from 0x87 to 0x80. */
    if (D_8021AB98 & 0x80) {
        if (!(D_8021AB98 & 15)) {
            D_8021AB98 = 0;
        } else {
            D_8021AB98--;
        }
    } else {
        D_8021AB98++;
        if (D_8021AB98 >= 8) {
            D_8021AB98 = 0x87;
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0x100000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFC11A7FF, 0xFFFFFE38);
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | D_8021E120);
    COMBAT_DRAW_PAIR(0xE7000000, 0);

    base_x = 161;
    base_y = 146;

    for (index = 0; index < 2; index++) {
        u8 large_portrait = 0;
        /* Directions below 2 start the ordinary portrait at S = 32. */
        if (index == 0) {
            texture_column = (D_8021E121 < 2) << 5;
        } else {
            texture_column = (D_8021E122 < 2) << 5;
            if (g_scenario_character_records[D_801971F2[g_battle_side1_source.squad_index].members[0]].primary_class_id == 0x87) {
                large_portrait = 1;
            }
        }
        portrait_strip = 0;
        if (!large_portrait) {
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80214E88[index]);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07054150);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073FF100);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5101000, 0x54150);
            COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
            COMBAT_DRAW_PAIR(0xFD900000, (u32)D_80214F54[index]);
            COMBAT_DRAW_PAIR(0xF5900100, 0x07054150);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x070FF400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5800500, 0x01054150);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0107C07C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            DRAW_TEXTURE_RECT(base_x, base_y, base_x + 32, base_y + 32, texture_column << 5);
        } else {
            u8 *palette_data, *image_data;
            s32 palette_offset;
            image_data = D_80214F54[index];
            palette_data = (u8 *)D_80214E88[index];

            base_x = 120;
            base_y = 111;
            /*
             * The 48 by 40 image uses two strips of 0x780 color bytes and 0x1E0 packed
             * bytes each.
             */
            for (; portrait_strip < 2; portrait_strip++, base_y = 111 + portrait_strip * 20) {
                palette_offset = portrait_strip * 0x780;
                COMBAT_DRAW_PAIR(0xFD100000, (u32)(palette_data + palette_offset));
                COMBAT_DRAW_PAIR(0xF5100000, 0x07040100);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x073BF0AB);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5101800, 0x40100);
                COMBAT_DRAW_PAIR(0xF2000000, 0xBC04C);
                COMBAT_DRAW_PAIR(0xFD900000, (u32)(image_data + portrait_strip * 0x1E0));
                COMBAT_DRAW_PAIR(0xF5900100, 0x07040100);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x070EF2AB);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5800700, 0x01040100);
                COMBAT_DRAW_PAIR(0xF2000000, 0x010BC04C);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                DRAW_TEXTURE_RECT(base_x, base_y, base_x + 48, base_y + 20, 0);

            }
        }
        base_x = 130;
        base_y = 115;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
}

#undef QUARTER_PIXEL
#undef CLIPPED_PIXEL
#undef TEXTURE_STEP
#undef CLIPPED_STEP
#undef TEXTURE_S
#undef TEXTURE_T
#undef DRAW_TEXTURE_RECT

/* === Portrait selection and direction mapping === */

/*
 * Load the first member of each side from its own character pool. Resolve both angles
 * on the first pass, then use the mapped direction and class pair to select each
 * frame. Keep the copied buffers after releasing the two source resources.
 */
void stage_map_load_clash_leader_portraits(void)
{
    s32 side;
    s32 image_size = 0x400;
    for (side = 0; side < 2; side++) {
        MapUnit *unit;
        u8 primary, fallback, alternate;
        s32 mode, offset, selected, index;
        s32 palette_variant;
        u16 image_index;
        u8 *source, *image;
        s16 direction_index;
        if (side == 0) {
            u8 member;
            unit = g_map_unit_ptrs[g_battle_side0_source.squad_index];
            member = D_801971F2[g_battle_side0_source.squad_index].members[0];
            primary = g_player_character_records[member].record.primary_class_id;
            fallback = g_player_character_records[member].record.secondary_class_id;
            /* Mode 1 selects the five entry class search in func_00145210. */
            mode = unit->unit_kind == 1 && !(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER);
            palette_variant = 0;
            {
                s16 direction;
                /*
                 * These floats are the angle fields at +4 in the two side descriptors.
                 * Each side has its own direction table.
                 */
                u8 first = func_00181454(D_801976E0);
                u8 second = func_00181454(D_801976EC);
                /* KMC barrier: preserves saved-register allocation for image_size and direction. */
                do { direction = D_8021AB9C[first]; } while (0);
                direction_index = (s8)(direction - 1);
                D_8021E121 = (u8)(direction_index + 1);
                D_8021E122 = D_8021ABA0[second];
            }
            /* After subtracting one, indices 0 and 1 represent directions 1 and 2. */
            offset = (u8)direction_index == 0 || (u8)direction_index == 1 ? 4 : 10;
        } else {
            u8 member;
            unit = g_map_unit_ptrs[g_battle_side1_source.squad_index];
            member = D_801971F2[g_battle_side1_source.squad_index].members[0];
            primary = g_scenario_character_records[member].primary_class_id;
            fallback = g_scenario_character_records[member].secondary_class_id;
            mode = unit->unit_kind == 1 && !(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER);
            palette_variant = 1;
            offset = D_8021E122 == 1 || D_8021E122 == 2 ? 4 : 10;
            /*
             * Only side 1 primary class 0x87 forces 48 by 40 pixels, variant zero,
             * frame offset 1 and direction 2.
             */
            if (primary == 0x87) {
                /* KMC barrier: preserves saved-register allocation for image_size. */
                do { image_size = 0x780; } while (0);
                palette_variant = 0;
                offset = 1;
                D_8021E122 = 2;
            }
        }
        /*
         * Use the secondary ID when the related byte is zero. A nonzero byte must
         * equal the secondary ID to retain the primary.
         */
        alternate = D_80187C59[primary][0];
        if (alternate == 0) {
            selected = primary;
            if (selected != fallback) selected = fallback;
        } else {
            selected = primary;
            if (alternate != fallback) selected = fallback;
        }
        /* The 0xAA check substitutes the secondary once, without testing it again. */
        if (selected >= 0xAA) selected = fallback;
        /* Allocate half a byte of packed data and one 16 bit color per pixel. */
        D_80214F54[side] = resource_alloc(image_size / 2);
        D_80214E88[side] = resource_alloc(image_size * 2);
        index = func_00145210(selected, mode);
        /* Retry with the secondary class once. The next lookup assumes success. */
        if (index == -1) index = func_00145210(fallback, mode);
        image_index = index;
        source = func_00145914(offset + index);
        image = func_0014595C(image_index);
        func_00145C14(source, D_80214F54[side], image_size);
        /*
         * A nonzero variant uses the palette at +0x208 only when image[0] is at least
         * 2. Otherwise colors come from +8.
         */
        func_00145C4C(source, image, palette_variant, D_80214E88[side], image_size);
        func_00145290(source);
        func_00145290(image);
    }
}

/*
 * Classify an angle into direction table index 1, 2 or 3, returning 0 if none match.
 * Lower bounds are inclusive and upper bounds exclusive. A failed lower test selects a
 * separate bound for the next comparison.
 */
s32 func_00181454(float value)
{
    double lower = D_8021E0D0;
    if (lower <= value) {
        lower = D_8021E0D8;
        if (value < lower) {
            return 1;
        }
    } else {
        lower = D_8021E0E0;
    }
    if (lower <= value) {
        lower = D_8021E0E8;
        if (value < lower) {
            return 2;
        }
    } else {
        lower = D_8021E0F0;
    }
    if (lower <= value && value < D_8021E0F8) {
        return 3;
    }
    return 0;
}
