/*
 * Site command for editing a legion on the stage map
 *
 * The grid shows five squad IDs from one LegionRecord. Slot zero is the anchor. Slots
 * 1 and 2 support slots 3 and 4 respectively. D_8021B598 mirrors the live squad bytes
 * at D_801969BA. A vacancy is 0xFF, so squad zero remains selectable.
 *
 * To change which squads appear, update both scans in
 * stage_map_cmd_open_site_legion_editor. To change which slots can be edited, start in
 * stage_map_update_site_legion_editor. Only stage_map_apply_legion_slot_edit exchanges
 * whole squads between the list and legion. The soldier count limits additions without
 * consuming soldiers.
 */

#include "game/army_records.h"
#include "game/boot_command_stream.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/cold_boot_loader_panels.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/dialog134.h"
#include "game/icon_coordinate.h"
#include "game/panel_constructor.h"
#include "game/rdp_setup_displaylist.h"
#include "game/rect_0015f964.h"
#include "game/runtime_unit_source.h"
#include "game/scenario_188b60.h"
#include "game/scenario_loader_draw.h"
#include "game/stage_map_command_data.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

/* Keep the alternate header declarations separate. The code uses the shared character records. */
#define g_player_character_records ovl14_character_names
#include "game/ovl14_names.h"
#undef g_player_character_records

/* === Editor state === */

struct ShopCategoryRow;

typedef struct {
    u8 *first;
    u8 pad04[4];
    u8 *second;
    u8 pad0C[0x88];
    u8 *slot_texture;
} SlotTextures;

extern s32 D_801F3658;
/* Each 11 byte row starts here at the first squad ID, +2 in LegionRecord. */
extern u8 D_801969BA[][11];

static Panel *D_8021B590;
static void *D_8021B594;
/* Five cached slots, editor phase and grid cursor. */
static u8 D_8021B598[5];
static u8 D_8021B59D;
static u8 D_8021B59E;
/*
 * Request, comparison panel marker, open edit slot, current squad, candidate squad and
 * legion row. An edit slot of -1 leaves the grid active.
 */
static s32 D_8021B5A0;
static s32 D_8021B5A4;
static s32 D_8021B5A8;
static s32 D_8021B5AC;
static s32 D_8021B5B0;
static s32 D_8021B5B4;
static u8 D_8021B5B8;
static u8 D_8021B5B9;
static u8 *D_8021B5BC;
static u8 D_8021B5C0;
static u8 pad_8021B5C1[7];
/*
 * Candidate bytes followed by four cursor halfwords in the order expected by
 * stage_map_update_list_cursor. The last index includes the removal row.
 */
static u8 D_8021B5C8[30];
static s16 D_8021B5E6;
static s16 D_8021B5E8;
static s16 D_8021B5EA[1];
static s16 D_8021B5EC;

u8 D_8021B580;

extern Panel *D_8021B588[2];
extern Panel *D_8021B58C;
extern s32 D_801F0B94;
extern s32 D_801ED5B0;
extern s32 D_801F0B98;
extern s32 D_801F3618;
extern u8 D_80210219;
/* Panel delay and pending commit. Cancel clears the commit byte. */
extern u8 D_8021B4E0;
extern u8 D_8021B4E1;
extern SlotTextures *D_801ED5C0;
extern Gfx *gTitleCardDisplayListCursor;
extern Gfx D_801EB1D0[];
extern u8 D_80193BC0_copy[][0x38];
extern u8 D_8018ECE4[][6];
extern u8 D_80187C59[][0x48];
extern s32 D_8021B4B8[][2];
extern u8 D_80213648[];
extern u8 D_80212768[];
extern u8 D_801F39B0[];
extern u8 D_80212518[];
extern u8 D_80212410[];
extern u8 D_8021B4E2;
extern u8 D_8021B4E3;
extern s32 D_80214F4C;
extern u8 D_8021B4B0[];
extern u8 D_80211530[];
extern u8 D_80212920[];
extern u8 D_80212898[];
extern void *D_801ED3F4;
extern void *D_801ED3F8;
extern void *D_801ED3FC;
extern void *D_801ED400;
extern s32 D_801F0DE0;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
extern u16 *D_800C4C4C;
extern u16 *D_800C4BDC;
extern u16 *D_801F0CA0;

void func_00052284(Panel *panel);
void func_0015DF10(u32 value);
u8 stage_legion_get_movement_type(u8 *record);
void D_8017C4B4(int);
void D_802027DC(void);
void D_80200DD0(s32 x, s32 y, s32 icon);
void D_802001A8(s32 x, s32 y, s32 n, s32 digits);
void D_80200A38(s32 x, s32 y);
void D_8020078C(u8 n, s32 x, s32 y);
void D_80200F70(void *pal, void *img, u16 w, u16 h, u16 mode);
void D_801D66D0(u8 *dst, u8 *legion, u8 formation);
void *D_8016B070(u8 strategy);
void D_80179034(void *s, s32 x, s32 y);
void D_802012D8(void *pal);
void D_80201384(s32 a, s32 b, s32 c, s32 d);
s32 class_get_icon_index(s32 primary, s32 secondary);
void stage_map_load_palette_256(u32 palette);

void stage_map_set_draw_alpha(s32 fade);
void func_00050604(void);
void func_00050614(void);
void panel_draw_selection_cursor(s32 x, s32 y);
void stage_map_update_list_cursor(struct ShopCategoryRow *row);

static void func_0018D06C(void);
static void func_0018D0E0(void);
void stage_map_draw_legion_squad_comparison(Panel *w, s32 page);
static void func_0018DB64(void);

/* === Entry and request handling === */

/*
 * Copy the caller's list of squad IDs up to the first negative word, cache the
 * selected unit's legion and start the fade with the anchor highlighted. The caller
 * can free its list immediately after this call.
 */
void stage_map_init_site_legion_editor(s32 *list)
{
    u8 frame_padding[16];
    u8 leader;
    s32 index = 0;

    /*
     * The caller scans map slots 0 through 29 and excludes the selected squad index.
     * Candidates need flags 0x01 and 0x10, bits 0x02 and 0x40 clear, and their own
     * location equal to the selected unit's effective location.
     */
    while (*list >= 0) {
        D_8021B5C8[index] = *list;
        list++;
        index++;
    }
    /*
     * Pad with 0xFF. The list scan and removal path both need a free byte after the
     * last candidate.
     */
    while (index < 30) {
        D_8021B5C8[index] = 255;
        index++;
    }
    D_8021B5EC = -1;
    D_8021B5E8 = 0;
    D_8021B5E6 = 0;
    /*
     * func_0012E968 must find an enabled row on the matching side. The slot copy uses
     * the result directly, without handling a miss of -1.
     */
    D_8021B5B4 = func_0012E968(*(MapUnit **)((u32)g_map_unit_ptrs + D_801F3658 * sizeof(MapUnit *)));
    memset_00023780(D_8021B598, 5);
    for (index = 0; index < 5; index++) {
        D_8021B598[index] = D_801969BA[D_8021B5B4][index];
    }
    /* KMC barrier: prevents D_8021B5B4 load and call args hoisting ahead of store. */
    do {
        D_8021B59E = 0;
    } while (0);
    D_8021B5A4 = -1;
    D_8021B5A8 = -1;
    D_8021B5B0 = -1;
    D_8021B5AC = -1;
    D_8021B588[0] = 0;
    D_8021B58C = 0;
    D_8021B590 = 0;
    D_8021B594 = 0;
    D_8021B5A0 = 0;
    D_8021B59D = 1;
    D_8021B5B8 = 0;
    D_8021B5B9 = 0;
    D_8021B5C0 = 0;
    /* Show the anchor at the formation display origin with no position selected. */
    leader = D_801969BA[D_8021B5B4][0];
    D_801ED5B0 = -1;
    D_801F0B94 = 178;
    D_801F0B98 = 122;
    D_801F3618 = leader;
    D_8021B5BC = boot_command_stream_dispatch(0x0218E9B4, 4, -3, 2);
    D_80210219 = 0x22;
}

/* Queue message by ID and play sound 9. The pending flag blocks cursor changes. */
static __inline__ void show_slot_message(u8 message)
{
    D_8021B580 = message;
    D_8021B5B9 = 1;
    func_0015DF10(9);
}

/* Open the candidate list for the selected grid slot and start the input delay. */
static __inline__ void open_slot_panel(void)
{
    func_0018DB64();
    D_8021B4E0 = 1;
    D_8021B5A0 = 0;
    D_8021B5A8 = D_8021B59E;
    func_0015DF10(6);
}

/*
 * Update the fade and comparison panels, then consume the request from the input
 * handler. A positive request opens or confirms a slot. A negative one backs out of
 * the list or closes the editor. Apply a confirmed edit only after the list closes and
 * the panel delay expires.
 */
void stage_map_update_site_legion_editor(void)
{
    /* Unreferenced local space below the saved registers in the retail frame. */
    u8 frame_padding[16];
    MapUnit *unit;
    s32 index, previous;
    s8 remaining;
    LegionRecord *record;
    if (!D_8021B59D || !D_801ED5C0) return;
    switch (D_8021B59D) {
    case 1:
        /*
         * Starting at zero, the 26th addition of 10 saturates at 255 and enables
         * input.
         */
        if (D_8021B5B8 + 10 >= 256) {
            D_8021B5B8 = 255;
            D_8021B59D = 2;
        } else {
            D_8021B5B8 += 10;
        }
        break;
    case 2:
        break;
    case 3:
        /*
         * Release the background when another step would go below zero. Request -100
         * tells the input handler to rebuild the unit menu on its next call.
         */
        if (D_8021B5B8 - 24 < 0) {
            D_8021B5B8 = 0;
            D_8021B59D = 0;
            D_8021B5A0 = -100;
            boot_command_stream_resource_node_dispatch(0x0218E9B4, 4, -20, 2);
        } else {
            D_8021B5B8 -= 24;
        }
        return;
    }
    unit = *(MapUnit **)((u32)g_map_unit_ptrs + D_801F3658 * sizeof(MapUnit *));
    D_8021B5B4 = func_0012E968(unit);
    /*
     * Keep the current squad fixed while the list scrolls. Its final entry previews
     * 0xFF for removal.
     */
    if (D_8021B5A8 == -1) D_8021B5AC = D_8021B598[D_8021B59E];
    func_0018D06C();
    if (D_8021B5A8 != -1) {
        D_8021B5B0 = D_8021B5C8[D_8021B5E6];
        func_0018D0E0();
    } else if (D_8021B5A4 != -1) {
        func_00052284(D_8021B58C);
        D_8021B5A4 = -1;
    }
    /*
     * The delay starts at 1. Eight increments bring it to 9, then the next update
     * checks the list pointer. Discard ordinary requests throughout.
     */
    if (D_8021B4E0) {
        if (D_8021B4E0 >= 9) {
            if (!D_8021B590) {
                /*
                 * Only confirmation sets this byte. Preserve the selected row and edit
                 * slot until the live write has consumed both.
                 */
                if (D_8021B4E1 == 1) {
                    stage_map_apply_legion_slot_edit();
                    record = &g_legion_records[func_0012E968(unit)];
                    /*
                     * Refresh movement a second time using the row found after the
                     * edit.
                     */
                    record->move_type = stage_legion_get_movement_type((u8 *)record);
                    D_8021B5A8 = -1;
                    D_8021B4E1 = 0;
                }
                D_8021B5EC = -1;
                D_8021B5E8 = 0; D_8021B5E6 = 0;
            }
            D_8021B4E0 = 0;
        } else {
            D_8021B4E0++;
        }
        D_8021B5A0 = 0;
        return;
    }
    if (!D_8021B5A0) return;
    /* Keep polling the message while the dialog returns 2. */
    if (D_8021B5B9) {
        if (stage_map_update_message_dialog(D_8021B580, 0, 0, 0, 1, 120) != 2) {
            D_8021B5B9 = 0;
            D_8021B5A0 = 0;
        }
        return;
    }
    /* === Slot permissions === */

    if (D_8021B5A0 > 0) {
        /* The anchor can be inspected but never replaced or removed here. */
        if (D_8021B59E == 0) {
            show_slot_message(0x44);
            return;
        }
        if (D_8021B5A8 == -1) {
            /*
             * Capacity and availability apply only when opening a vacancy. An occupied
             * slot can still be replaced or removed with no free capacity.
             */
            if (D_8021B5AC == 255) {
                remaining = 0;
                /*
                 * Count every anchor member ID of 100 or more, including slot zero,
                 * without checking HP. map_unit_trim_legion_to_soldier_capacity
                 * separately counts member slots 1 through 4.
                 */
                for (index = 0; index < 5; index++) {
                    if (D_801971F2[D_801969BA[D_8021B5B4][0]].members[index] >= 100) remaining++;
                }
                {
                    u8 *members = D_801969BA[D_8021B5B4];
                    /*
                     * Subtract one per occupied follower. With two soldier IDs and two
                     * followers, the next vacancy fails with 0x43.
                     */
                    for (index = 1; index < 5; index++) {
                        if (members[index] != 255) remaining--;
                    }
                }
                if (remaining <= 0) {
                    show_slot_message(0x43);
                    return;
                }
                /* Only after capacity passes does an empty candidate list give 0x47. */
                if (D_8021B5AC == 255 && D_8021B5C8[0] == 255) {
                    show_slot_message(0x47);
                    return;
                }
            }
            /*
             * Opening slot 3 requires slot 1 and opening slot 4 requires slot 2. This
             * test also applies to an occupied dependent slot.
             */
            if (D_8021B59E >= 3) {
                if (D_8021B598[D_8021B59E - 2] != 255) {
                    open_slot_panel();
                    return;
                } else {
                    show_slot_message(0x45);
                    return;
                }
            } else {
                open_slot_panel();
                return;
            }
        } else if (D_8021B5AC == 255 && D_8021B5E6 == D_8021B5EC) {
            /* The last row means remove. An empty slot has nothing to detach. */
            D_8021B5A0 = 0;
            func_0015DF10(9);
            return;
        } else if (D_8021B5AC != 255 && D_8021B5E6 == D_8021B5EC && D_8021B59E < 3 &&
                   D_8021B598[D_8021B59E + 2] != 255) {
            /*
             * Slot 1 cannot be removed while 3 is occupied, nor slot 2 while 4 is
             * occupied. A replacement keeps the supporting slot filled.
             */
            show_slot_message(0x46);
            return;
        } else {
            {
                Panel **open_panel = &D_8021B590;
                func_00052284(*open_panel);
                *open_panel = 0;
            }
            /*
             * Close first, then schedule the write. The cached slot still holds the
             * old squad during the delay.
             */
            D_8021B4E0 = 1;
            D_8021B4E1 = 1;
            func_0015DF10(0);
            return;
        }
    } else {
        /*
         * Cancel within the list discards the edit. Grid cancel starts the fade
         * immediately with the first 24 point drop.
         */
        if (D_8021B5A8 != -1) {
            {
                Panel **open_panel = &D_8021B590;
                func_00052284(*open_panel);
                *open_panel = 0;
            }
            D_8021B4E0 = 1;
            D_8021B4E1 = 0;
            D_8021B5A8 = -1;
            D_8021B5A0 = 0;
        } else {
            if (D_8021B588[0]) func_00052284(D_8021B588[0]);
            if (D_8021B5A4 != -1) func_00052284(D_8021B58C);
            D_80210219 = 0x11;
            D_8021B5A0 = 0;
            D_801F3618 = -1;
            D_8021B59D = 3;
            D_8021B5B8 -= 24;
        }
        func_0015DF10(1);
        return;
    }
}

/* === Live legion changes === */

/*
 * Clear the unit's previous path state and anchor bit. A nonzero set_group_flag joins
 * it as a follower (0x40), while zero detaches it. Both paths clear the destination
 * bit and masks 0x4000, 0x8000 and 0x10000.
 */
static __inline__ void reset_unit(MapUnit *unit, int set_group_flag)
{
    func_0010746C(unit);
    /* Reset bytes +0x92 and +0x91 to zero and words +0x84 and +0x80 to -1. */
    unit->bytes_90[2] = 0;
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->flags &= ~0x80;
    if (set_group_flag) {
        unit->flags |= 0x40;
    } else {
        unit->flags &= ~0x40;
    }
    unit->flags &= ~0x4000;
    unit->flags &= ~0x8000;
    unit->flags &= ~0x10000;
    unit->flags &= ~0x800000;
}

/*
 * Commit the saved list selection to the open edit slot. Keep the live row and
 * D_8021B598 synchronized. The last list row requests removal, and every earlier row
 * supplies a squad ID. The caller has already checked the slot dependencies.
 */
void stage_map_apply_legion_slot_edit(void)
{
    MapUnit *unit;
    s16 selection = D_8021B5E6;
    s32 slot = D_8021B5A8;
    u8 member;
    u8 replacement;
    s32 index;
    if (selection != D_8021B5EC) {
        member = D_801969BA[D_8021B5B4][slot];
        if (member != 0xFF) {
            /*
             * Replace an occupied slot. The outgoing squad takes the incoming squad's
             * place in the list, so the candidate count stays the same.
             */
            unit = g_map_unit_ptrs[member];
            reset_unit(unit, 0);
            unit = g_map_unit_ptrs[D_8021B5C8[selection]];
            reset_unit(unit, 1);
            member = D_801969BA[D_8021B5B4][slot];
            D_801969BA[D_8021B5B4][slot] = D_8021B5C8[selection];
            replacement = D_801969BA[D_8021B5B4][slot];
            D_8021B5C8[selection] = member;
            D_8021B598[slot] = replacement;
        } else {
            /*
             * Fill a vacancy and close the gap in the list by shifting the remaining
             * IDs and the first 0xFF one place to the left.
             */
            unit = g_map_unit_ptrs[D_8021B5C8[selection]];
            reset_unit(unit, 1);
            D_801969BA[D_8021B5B4][slot] = D_8021B5C8[selection];
            D_8021B598[slot] = D_801969BA[D_8021B5B4][slot];
            for (index = selection; D_8021B5C8[index] != 0xFF; index++) {
                D_8021B5C8[index] = D_8021B5C8[index + 1];
            }
        }
    } else {
        /*
         * Remove the follower, append its ID at the first free list byte and vacate
         * both views of the legion slot.
         */
        s32 group_offset = D_8021B5B4 * sizeof(D_801969BA[0]);
        u8 *group = (u8 *)D_801969BA + group_offset;
        u8 chosen = group[slot];

        unit = g_map_unit_ptrs[chosen];
        reset_unit(unit, 0);
        index = 0;
        while (D_8021B5C8[index] != 0xFF) index++;
        D_8021B5C8[index] = D_801969BA[D_8021B5B4][slot];
        D_801969BA[D_8021B5B4][slot] = 0xFF;
        D_8021B598[slot] = D_801969BA[D_8021B5B4][slot];
    }
    /* Movement is resolved from the updated squads. Empty slots contribute zero. */
    g_legion_records[D_8021B5B4].move_type = stage_legion_get_movement_type((u8 *)&g_legion_records[D_8021B5B4]);
    /*
     * Count the anchor too. One to five squads give field_0A values from 10 down to 6.
     * save_encode_player_roster subtracts 5 for packing and restores it afterward.
     * Legion travel computes 10 / (11 - count) from the live count.
     */
    g_legion_records[D_8021B5B4].field_0A = 11 - map_unit_count_legion_squads(g_map_unit_ptrs[D_801969BA[D_8021B5B4][0]]);
}

/* === Squad comparison panels === */

/* Create the current squad panel on first use. */
static void func_0018D06C(void) {
    Panel **p = &D_8021B588[0];
    if (*p == ((void *)0)) {
        *p = D_8017BFB0(0, 0, stage_map_draw_legion_squad_comparison, 0x18, 0x18, 0x1C, 0x1C, 0x18, 0x18, 0x91, 0x4A);
    }
}

/* Use -1 as the creation guard so even the 0xFF removal row gets a panel. */
static void func_0018D0E0(void) {
    if (D_8021B5A4 == -1) {
        D_8021B5A4 = D_8021B5B0;
        D_8021B58C = D_8017BFB0(0, 0, stage_map_draw_legion_squad_comparison, 0x124, 0x18, 0x128, 0x1C, 0xAF, 0x18, 0x128, 0x4A);
    }
}

#define PANEL_STEP(pixel) (((s16)((pixel) << 2) * 0x300) >> 7)
#define PANEL_ORIGIN(pixel, test) (0 - ((test) < 0 ? (PANEL_STEP(pixel) < 0 ? PANEL_STEP(pixel) : 0) : 0))
#define TITLE_PAIR(a, b) { \
    Gfx *command = gTitleCardDisplayListCursor++; \
    command->w0 = (a); \
    command->w1 = (b); \
}

/*
 * Draw the current or candidate squad at the given page alpha. The current side shows
 * legion movement and formation. The other side uses the candidate squad's field_18.
 * Both show the first member's name and the string selected by field_17.
 */
void stage_map_draw_legion_squad_comparison(Panel *panel, s32 page) {
    s32 x;
    s32 y;
    s32 squad;
    s32 i;
    u8 slots[5];
    s32 packed_position;
    s32 column;
    s32 row;
    if (PANEL_ALPHA(panel, page) == 0) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    TITLE_PAIR(0xE7000000U, 0U);
    D_8017C4B4(PANEL_ALPHA(panel, page));
    if (panel == D_8021B588[0]) {
        squad = D_8021B5AC;
    } else {
        squad = D_8021B5B0;
    }
    D_802027DC();
    if (squad != 0xFF) {
        D_80200DD0(x + 4, y + 4, 4);
        D_80200DD0(x + 0x17, y + 4, 0);
        D_802001A8(x + 0x28, y + 4, g_squad_records[squad].number, 2);
        D_80200A38(x + 6, y + 0x20);
        /* Only the current panel can show the slot zero marker. */
        if (D_8021B59E == 0 && panel == D_8021B588[0]) {
            D_8018F480 = 1;
            TITLE_PAIR(0xE3001001U, 0U);
            {
                TITLE_PAIR(0xFD100000, (u32)D_801F0BCC);
                TITLE_PAIR(0xF5100000U, 0x07080200U);
                TITLE_PAIR(0xE6000000U, 0U);
                TITLE_PAIR(0xF3000000U, 0x070D7156U);
                TITLE_PAIR(0xE7000000U, 0U);
                TITLE_PAIR(0xF5100C00U, 0x00080200U);
                TITLE_PAIR(0xF2000000U, 0x5C020U);
            }
            TITLE_PAIR(0xE7000000U, 0U);
            TITLE_PAIR((0xE4000000 | COMBAT_DRAW_FIELD((x + 19) << 2, 12, 12)) |
                       COMBAT_DRAW_FIELD((y + 28) << 2, 0, 12),
                       XY_WORD((x + 9) << 2, (y + 19) << 2));
            TITLE_PAIR(0xE1000000U, 0x01000000U);
            TITLE_PAIR(0xF1000000U, 0x04000400U);
            TITLE_PAIR(0xE7000000U, 0U);
            TITLE_PAIR(0xE7000000U, 0U);
            D_8018F480 = 2;
            TITLE_PAIR(0xE3001001U, 0x8000U);
        }
        if (panel == D_8021B588[0]) {
            D_8020078C(g_legion_records[D_8021B5B4].move_type - 1, x + 0x58, y + 4);
            /* Each formation image occupies 0x80 bytes from the base at +0x11C8. */
            D_80200F70(D_801F36C0 + 0x360, D_801F0B90 + ((g_legion_records[D_8021B5B4].formation << 7) + 0x11C8), 16, 16, 2);
            D_80200DD0(x + 0x44, y + 2, 0x21);
            D_80200F70(D_801F36C0 + 0x1A0, D_801F0B90 + 0x1648, 16, 4, 2);
            /*
             * Find this squad in formation order before indexing the five marker
             * positions. The lookup assumes a match.
             */
            D_801D66D0(slots, (u8 *)&g_legion_records[D_8021B5B4], g_legion_records[D_8021B5B4].formation);
            for (i = 0; i < 5; i++) {
                if (slots[i] == squad) {
                    break;
                }
            }
            /*
             * The high nibble counts three pixel steps in X. The low nibble adds
             * directly to Y.
             */
            packed_position = D_80210217[g_legion_records[D_8021B5B4].formation][i];
            column = (packed_position >> 4) * 3 + 0x44;
            row = (packed_position & 0xF) + 2;
            D_80200DD0(x + column, y + row, 0x36);
        } else {
            D_8020078C(g_squad_records[squad].field_18 - 1, x + 0x58, y + 4);
        }
        D_80179034(D_8016B070(g_squad_records[squad].field_17), x + 0x1C, y + 0x20);
        D_80179034(D_80193BC0_copy[g_squad_records[squad].members[0]], x + 0x1C, y + 0x10);
    } else {
        /* Use a placeholder capped at alpha 80 for a vacancy or removal. */
        TITLE_PAIR(0xE3001001U, 0x8000U);
        TITLE_PAIR(0xE3001201U, 0x2000U);
        TITLE_PAIR(0xD7000002U, 0x80008000U);
        TITLE_PAIR(0xFA000000, 0xFFFFFF00 | ((PANEL_ALPHA(panel, page) > 80 ? 80 : PANEL_ALPHA(panel, page)) & 255));
        TITLE_PAIR(0xE200001CU, 0x00504240U);
        TITLE_PAIR(0xFC119623U, 0xFF2FFFFFU);
        D_802012D8(D_801F36C0 + 0x2C0);
        TITLE_PAIR(0xE7000000U, 0U);
        {
            TITLE_PAIR(0xFD500000, (u32)(D_801F0B90 + 0x20E8));
            TITLE_PAIR(0xF5500000U, 0x07040100U);
            TITLE_PAIR(0xE6000000U, 0U);
            TITLE_PAIR(0xF3000000U, 0x0735F156U);
            TITLE_PAIR(0xE7000000U, 0U);
            TITLE_PAIR(0xF5400C00U, 0x00040100U);
            TITLE_PAIR(0xF2000000U, 0x0017C08CU);
        }
        TITLE_PAIR(0xE7000000U, 0U);
        TITLE_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL(x + 144), 12, 12)) |
                   COMBAT_DRAW_FIELD(CLIP_PIXEL(y + 54), 0, 12),
                   XY_WORD(CLIP_PIXEL(x), CLIP_PIXEL(y)));
        TITLE_PAIR(0xE1000000, COMBAT_DRAW_FIELD(PANEL_ORIGIN(x, (s16)(x << 2)), 16, 16) |
                   COMBAT_DRAW_FIELD(PANEL_ORIGIN(y, y << 2), 0, 16));
        TITLE_PAIR(0xF1000000U, 0x03000300U);
        TITLE_PAIR(0xE7000000U, 0U);
        TITLE_PAIR(0xE7000000U, 0U);
    }
    gTitleCardDisplayListCursor->w0 = 0xDE000000;
    gTitleCardDisplayListCursor->w1 = (u32)D_801EB1D0;
    gTitleCardDisplayListCursor++;
    /*
     * The comparison panel shows icon 0x25 for removal, 0x24 for addition and both for
     * a replacement.
     */
    if (panel == D_8021B588[1] && D_8021B5A8 != -1 && D_8021B59E != 0) {
        if (D_8021B5E6 == D_8021B5EC) {
            D_80201384(PANEL_RECT(panel, 0) - 0x20, PANEL_RECT(panel, 1), PANEL_RECT(panel, 2), PANEL_RECT(panel, 3));
            D_80200DD0(x - 0x15, y + 0x10, 0x25);
        } else if (D_8021B5AC == 0xFF) {
            D_80201384(PANEL_RECT(panel, 0) - 0x20, PANEL_RECT(panel, 1), PANEL_RECT(panel, 2), PANEL_RECT(panel, 3));
            D_80200DD0(x - 0x15, y + 0x10, 0x24);
        } else {
            D_80201384(PANEL_RECT(panel, 0) - 0x20, PANEL_RECT(panel, 1), PANEL_RECT(panel, 2), PANEL_RECT(panel, 3));
            D_80200DD0(x - 0x15, y + 0x19, 0x24);
            D_80200DD0(x - 0x15, y + 7, 0x25);
        }
    }
}

#undef TITLE_PAIR
#undef PANEL_STEP
#undef PANEL_ORIGIN

/* === Grid and candidate list === */

/*
 * Count candidates up to 0xFF each time the list opens. With n candidates, index n is
 * the removal choice. Show at most four rows, including that choice.
 */
static void func_0018DB64(void) {
    s32 n = 0;
    while (D_8021B5C8[n] != 0xFF) {
        n++;
    }
    D_8021B5EC = n;
    if (D_8021B5EC >= 4) {
        D_8021B5EA[0] = 4;
    } else {
        D_8021B5EA[0] = n + 1;
    }
    /* Center shorter lists by half of the missing height at 15 pixels per row. */
    D_8021B590 = D_8017BFB0(0x400, 0, stage_map_draw_legion_candidate_list, 0x30, 0xE8, 0x9C, 0xF0, 0x30,
                                          (s16)((4 - D_8021B5EA[0]) * 15 / 2 + 99), 0x9C,
                                          (s16)((4 - D_8021B5EA[0]) * 15 / 2 + (s16)(D_8021B5EA[0] * 15 + 141)));
}

#define XY(x, y) (((((u32)(x) * 4) & 0xFFF) << 12) | (((u32)(y) * 4) & 0xFFF))

/* Draw the five slots, leader icons and cursor while the editor has textures. */
void stage_map_draw_site_legion_editor(void)
{
    s32 origin_x, origin_y;
    s32 index, x, y, selected_slot;
    u8 member, sprite;
    u8 *bank, *palette;
    SlotTextures *textures;
    if (!D_8021B59D || !D_801ED5C0) return;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | D_8021B5B8);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    stage_map_load_palette_256((u32)D_8021B5BC);
    /* The first 0x200 bytes hold the palette, followed by 56 strips two pixels high. */
    for (index = 0; index < 56; index++) {
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8021B5BC + 0x200 + index * 0x1E0));
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x070EF045);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5483C00, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0x3BC004);
        stage_map_draw_icon(40, 94 + index * 2, 93);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_801ED5C0->slot_texture);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C1FC);
    origin_x = 58;
    origin_y = 114;
    for (index = 0; index < 5; index++) {
        /* The grid highlight takes priority over the open slot palette. */
        if (index == D_8021B59E) palette = D_80212768;
        else if (index == D_8021B5A8) palette = D_801F39B0 + 96;
        else palette = D_801F39B0;
        stage_map_load_palette_16((u32)palette);
        stage_map_draw_icon(origin_x + D_8021B4B8[index][0] + 1, origin_y + D_8021B4B8[index][1] + 1, 92);
    }
    textures = D_801ED5C0;
    for (index = 0; index < 5; index++) {
        {
            /* Read live squad IDs at the 11 byte legion stride. */
            s32 offset = D_8021B5B4 * 11;
            u8 *members = (u8 *)D_801969BA + offset;
            member = members[index];
        }
        if (member != 255) {
            s32 primary, secondary;
            s32 display_class;
            s32 input_class, fallback_class;
            u8 leader;
            /* Here member is a squad ID. Its first character selects the icon. */
            leader = D_801971F2[member].members[0];
            x = origin_x + D_8021B4B8[index][0] + 8;
            y = origin_y + D_8021B4B8[index][1] + 14;
            primary = g_player_character_records[leader].record.primary_class_id;
            secondary = g_player_character_records[leader].record.secondary_class_id;
            display_class = primary;
            input_class = (u8)primary;
            fallback_class = (u8)secondary;
            sprite = class_get_icon_index(input_class, fallback_class);
            /*
             * Choose the primary texture bank only for a related class pair. Bit 0x80
             * of the selected class entry chooses the second bank.
             */
            if (D_80187C59[input_class][0] != fallback_class) {
                primary = secondary;
            } else {
                primary = display_class;
            }
            display_class = primary;
            bank = (D_8018ECE4[display_class][0] & 0x80) ? textures->second : textures->first;
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            stage_map_load_palette_256((u32)(bank + 0x200));
            COMBAT_DRAW_PAIR(0xFD500000, (u32)(bank + 0x400 + sprite * 0x180));
            COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5480400, 0x00080200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);
            stage_map_draw_icon(x, y - 24, 94);
            /* Mark the anchor separately from the class icon. */
            if (index == 0) {
                u32 right_bits, bottom_bits;
                right_bits = (((u32)(x + 22) * 4) & 0xFFF) << 12;
                D_8018F480 = 1;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE3001001, 0);
                COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F0BCC);
                COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x070D7156);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5100C00, 0x00080200);
                COMBAT_DRAW_PAIR(0xF2000000, 0x5C020);
                bottom_bits = (((u32)(y - 13) * 4) & 0xFFF) | 0xE4000000;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(right_bits | (bottom_bits & 0xFF000FFF), XY(x + 12, y - 22));
                COMBAT_DRAW_PAIR(0xE1000000, 0x01000000);
                COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                D_8018F480 = 2;
                COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            }
        }
    }
    selected_slot = D_8021B59E;
    x = origin_x + D_8021B4B8[selected_slot][0] + 11;
    y = origin_y + D_8021B4B8[selected_slot][1] - 30;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    {
        s32 offset = D_8021B5C0 & 15;
        stage_map_load_icon_texture(D_80212518, D_80212410, 16, 32, 2);
        stage_map_draw_icon(x, y + offset, 63);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    /* Pause the bounce in the list. Bit 7 reverses the low nibble at five pixels. */
    if (D_8021B5A8 == -1) {
        if (D_8021B5C0 & 0x80) {
            D_8021B5C0--;
            if (!(D_8021B5C0 & 15)) D_8021B5C0 &= 0x7F;
        } else {
            D_8021B5C0++;
            if ((D_8021B5C0 & 15) >= 5) D_8021B5C0 |= 0x80;
        }
    }
}

#undef XY

/* Draw the visible candidate names, removal label and selection for this panel page. */
void stage_map_draw_legion_candidate_list(Panel *panel, s32 slot)
{
    s16 *scroll;
    s32 pulse;
    s32 x, y, row, selected, step;
    u8 count;
    s32 row_y, cursor_y;
    if (PANEL_ALPHA(panel, slot) == 0) return;
    x = panel->field2C;
    y = panel->field30;
    pulse = D_8021B4E2;
    /*
     * Reverse the highlight pulse every 31 steps. The cursor uses its own eight step
     * cycle.
     */
    if ((pulse & 0x7F) >= 31) {
        D_8021B4E2 = (D_8021B4E2 & 0x80) ^ 0x80;
    }
    D_8021B4E2++;
    if (D_8021B4E2 & 0x80) D_8021B4E3 += 2;
    else D_8021B4E3 -= 2;
    D_80214F4C++;
    D_80214F4C %= 8;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, slot));
    count = D_8021B5EC + 1 >= 5 ? 4 : D_8021B5EC + 1;
    {
        Panel *active_panel;

        /* The final row selects a separate pair of heading strings. */
        if (D_8021B5E6 == D_8021B5EC) {
            func_0004ef34(D_801ED3FC, x + 8, y + 6);
            func_0004ef34(D_801ED400, x + 8, y + 21);
        } else {
            func_0004ef34(D_801ED3F4, x + 8, y + 6);
            func_0004ef34(D_801ED3F8, x + 8, y + 21);
        }
        row = 0;
        if (row < count) {
            active_panel = (Panel *)((u32)(slot * 2) + (u32)panel);
            /*
             * Relative to the first visible row, scroll[-1] is the selected index and
             * scroll[2] is the removal index.
             */
            /* KMC barrier: preserves callee-saved allocation for scroll and count. */
            do { scroll = &D_8021B5E8; } while (0);
            cursor_y = 37;
            for (; row < count; row++) {
                row_y = row * 15 + 34;
                selected = row + scroll[0];
                if (scroll[-1] == selected) {
                    stage_map_draw_selection_highlight(panel->field2C, panel->field34,
                                  (s32)((u32)y + row_y) + 4, (s32)((u32)y + row_y) + 19,
                                  D_8021B4E3);
                    stage_map_set_draw_alpha(active_panel->field18);
                    func_00050604();
                    stage_map_load_palette_16((u32)D_80211530);
                }
                /* Give the last row its own label before indexing any squad by ID. */
                if (selected == scroll[2]) {
                    func_0004ef34(D_8021B4B0, x + 38, (s32)((u32)y + row_y) + 4);
                } else {
                    func_0004ef34(g_player_character_records[D_801971F2[D_8021B5C8[selected]].members[0]].record.name,
                                  x + 14, (s32)((u32)y + row_y) + 4);
                }
                func_00050614();
                if (selected == D_8021B5EC) {
                    COMBAT_DRAW_PAIR(0xE7000000, 0x0);
                    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80212920);
                    COMBAT_DRAW_PAIR(0xE8000000, 0x0);
                    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0x0);
                    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
                    COMBAT_DRAW_PAIR(0xE7000000, 0x0);
                    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
                    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_80212898);
                    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0x0);
                    COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);
                    COMBAT_DRAW_PAIR(0xE7000000, 0x0);
                    COMBAT_DRAW_PAIR(0xF5400200, 0x0);
                    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
                    stage_map_draw_icon(x + 14, (s32)((u32)y + row_y) + 4, 19);
                }
                if (D_8021B5E6 == selected) {
                    s32 phase = D_80214F4C;
                    step = phase >= 4 ? 7 - phase : phase;
                    stage_map_set_scissor(panel->field2C - 16, PANEL_RECT(panel, 1),
                                  panel->field34, PANEL_RECT(panel, 3));
                    panel_draw_selection_cursor(x + step - 12, y + cursor_y + 4);
                }
                cursor_y += 15;
            }
        }
    }
    stage_map_set_scissor(0, 0, 320, 240);
    /* The scrollbar is needed when the inclusive last index reaches the window size. */
    if (D_8021B5EA[0] <= D_8021B5EC) {
        func_000535d0(panel, D_8021B5E8, D_8021B5EA[0], D_8021B5EC,
                      panel->field34 - 4, panel->field30 + 34, panel->field38 - 12);
    }
}

/* === Navigation and menu return === */

/*
 * Return a follower's anchor location or the unit's own location when bit 0x40 is
 * clear. The exit scan applies this to both sides.
 */
static __inline__ s32 unit_location(MapUnit *unit)
{
    if (!(unit->flags & 0x40)) return unit->location;
    return g_map_unit_ptrs[D_801969BA[func_0012E968(unit)][0]]->location;
}

/*
 * Handle help, grid movement and candidate scrolling. Queue accept or cancel for
 * stage_map_update_site_legion_editor. After fade out, use the remaining companions at
 * the site to restore the command menu group and position.
 */
void stage_map_handle_site_legion_editor_input(void)
{
    s32 flags, index, location;
    u16 buttons;
    MapUnit *unit, *other;
    s32 slot, previous;
    /*
     * Start at group 5, position 4. Either site bit in 0x300 adds one position, even
     * when both are set.
     */
    if (D_8021B5A0 == -100) {
        D_801F0DE0 = 4;
        D_801F0FE1 = map_unit_get_command_menu_mode(*(MapUnit **)((u32)g_map_unit_ptrs + D_801F3658 * sizeof(MapUnit *)));
        D_801F0FDF = 5;
        D_801F0FE0 = 4;
        unit = *(MapUnit **)((u32)g_map_unit_ptrs + D_801F3658 * sizeof(MapUnit *));
        location = unit_location(unit);
        if ((D_801951B0[location].flags & 0x100) || (D_801951B0[location].flags & 0x200)) {
            u8 *count = &D_801F0FE0;
            (*count)++;
        }
        /* KMC barrier: preserves saved-register allocation between flags and index. */
        do {
            flags = 0;
        } while (0);
        /*
         * The exit scan allows followers and resolves both locations through
         * unit_location. Require an active, wakeable companion with bit 0x02 clear at
         * the same effective site.
         */
        for (index = 0; index < 30; index++) {
            other = g_map_unit_ptrs[index];
            if (unit->squad_index != index && (other->flags & 1) && (other->flags & 0x12) == 0x10 &&
                unit_location(other) == location) {
                u8 found = flags | 1;
                flags = found;
                /*
                 * Set mask 0x04 only for an anchor with a companion whose 0x40 bit is
                 * clear or whose legion matches the anchor's.
                 */
                if ((unit->flags & 0x80) &&
                    (!(other->flags & 0x40) || func_0012E968(other) == func_0012E968(unit))) {
                    /* KMC barrier: preserves saved-register allocation between flags and index. */
                    do {
                        flags = found | 4;
                    } while (0);
                }
            }
        }
        /*
         * Without that companion, group zero at position 4 overrides the site
         * adjustment.
         */
        if (!(flags & 4)) {
            D_801F0FDF = 0;
            D_801F0FE0 = 4;
        }
        return;
    }
    /* Help takes priority at full opacity. Panel 0x300 suspends ordinary updates. */
    if ((*D_800C4BDC & D_801F0CA0[3]) && !func_0005526c(0x300) && D_8021B5B8 == 255) {
        func_00054e24(0x31059, 0x200, 152, 112, 168, 128, 24, 100, 296, 140);
        func_0015DF10(16);
        return;
    }
    if (!func_0005526c(0x300)) {
        previous = slot = D_8021B59E;
        if (D_8021B5B8 == 255) {
            /*
             * A pending message blocks navigation but still lets the action masks run.
             */
            if (!D_8021B5B9) {
                s32 member;
                s16 *last_row = &D_8021B5EC;
                if (*last_row >= 0) {
                    /*
                     * The shared cursor starts three halfwords before last_row. It
                     * handles single steps, paging and window scrolling.
                     */
                    stage_map_update_list_cursor((struct ShopCategoryRow *)(last_row - 3));
                    member = D_8021B5C8[last_row[-3]];
                } else {
                    buttons = *D_800C4C4C;
                    /*
                     * The grid places 0 above (1, 2) and (3, 4). Up subtracts two with
                     * a floor of zero. Down enters slot 1 from the anchor.
                     */
                    if (buttons & 0x800) {
                        slot = slot - 2 < 0 ? 0 : slot - 2;
                    } else if (buttons & 0x400) {
                        if (slot) {
                            s32 before = slot;
                            s32 next = before + 2;
                            if (next < 5) before = next;
                            slot = before;
                        } else {
                            slot = 1;
                        }
                    /*
                     * Left chooses odd slots and right chooses even slots. From the
                     * anchor they enter 1 and 2 respectively.
                     */
                    } else if (buttons & 0x200) {
                        if (slot == 0) slot = 1;
                        else if ((slot & 1) == 0) slot--;
                    } else if (buttons & 0x100) {
                        if (slot == 0) slot = 2;
                        else slot += slot & 1;
                    }
                    D_8021B59E = slot;
                    if (slot != previous) func_0015DF10(2);
                    {
                        s32 offset = D_8021B5B4 * 11;
                        u8 *members = (u8 *)D_801969BA + offset;
                        member = members[slot];
                    }
                }
                /* The display gets 0xFF for a vacant slot or the removal row. */
                D_801F3618 = member;
            }
            {
                u16 *actions = D_801F0CA0;
                u16 mask = *D_800C4BDC;
                /* Accept wins when both action masks are pressed. */
                if (mask & actions[0]) D_8021B5A0 = 1;
                else if (mask & actions[1]) D_8021B5A0 = -1;
            }
        }
        stage_map_update_site_legion_editor();
    }
}
