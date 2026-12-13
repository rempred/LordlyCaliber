/*
 * Selected squad and legion summaries on the stage map.
 * D_80214E90 selects the unit and squad used by the panels. D_80214EB0 holds the lower
 * summary and D_80214EB4 the optional legion panel. Their display callbacks read roster,
 * movement and fatigue data each time they draw.
 *
 * For inventory changes, start at stage_map_calc_squad_item_capacity. Its result bounds the
 * shop search and site exchange as well as both item displays. SquadRecord declares ten item
 * bytes while the shifted DisplayGroupRecord view declares eight. Check both views before
 * increasing class capacities.
 */
#include "common/types.h"
#include "game/army_records.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
/* Keep the volatile cursor view on its address alias beside the Ovl16Gfx view. */
#define gTitleCardDisplayListCursor D_800E9BA0
#include "game/display_list_cursor.h"
#undef gTitleCardDisplayListCursor
#include "game/icon_coordinate.h"
#include "game/map_unit.h"
#include "game/ovl09_draw.h"
#include "game/ovl16_rectangle.h"
#include "game/panel_constructor.h"
#include "game/scenario_loader_draw.h"
#include "game/unit_record_lookup.h"

/* Closing a panel reloads its slot between rectangle writes. */
typedef union {
    Panel *panel;
    volatile Panel *volatile closing;
} PanelReference;

u8 D_80214E51;
u8 D_80214E52;
s16 D_80214EA0;
PanelReference D_80214EB0;
s16 D_80214F60;

extern PanelReference D_80214EB4;
extern s32 D_801F0DE0;
extern s32 D_80214E90;
extern u8 D_80210218;
extern u8 D_80210219;
extern u8 D_80214E50;
extern const double D_80214C90;
extern const double D_80214C98;
extern const double D_80214CA0;
extern const double D_80214CA8;
extern const double D_80214CB0;
extern const double D_80214CB8;
extern u8 D_80193BC0[];
extern u8 D_801EC740[];
extern u8 D_801EC760[];
extern u8 D_8020EA80[];
extern u8 D_8020EC88[];
extern u8 D_8020F4F8[];
extern u8 D_80213648[];
extern u8 D_8018F481;
extern u8 D_80197208[];
extern u16 D_80195578[];
extern u8 D_80195592[];
extern u8 D_80195593[];
extern u8 D_801E8564[];
extern u8 D_802107D0[];

static u32 D_802109D0[2] = { 0xDF000000, 0 };
static u16 D_802109D8[16] = {
    0x0001, 0x21BB, 0x5B31, 0x5DBF, 0x0E61, 0x0DCB, 0x0481, 0x2A49,
    0x3B49, 0x95D7, 0xA65B, 0x6C89, 0xF763, 0xEE26, 0x5295, 0xFFFF,
};
static u16 D_802109F8[16] = {
    0x18C7, 0x294B, 0x3A1F, 0x4A53, 0x4D1B, 0x5A07, 0x5DBF, 0x5B31,
    0x6B5B, 0x9519, 0xAD6B, 0xD68D, 0xDEF7, 0xEE26, 0xF761, 0xFFFF,
};

extern u8 D_80212560[];
extern void *D_8021315C[];
extern u8 D_802102D8[];
extern u8 D_80210348[];
extern u8 D_80210AA8[];
extern u8 D_80210A20[];
extern u8 *D_801F3614;

void func_00052284(Panel *panel);
Panel *func_0005219c(Panel *panel, s16 left, s16 top, s16 right, s16 bottom);
u8 class_get_item_capacity(int primary_class, int alternate_class);
void *D_8016B070(u8 strategy);
int __builtin_abs(int value);
void stage_map_load_palette_256(u32 palette);

static void func_00151C30(u16 squad_index, s32 item_count, s32 x, s32 y);

/* Track the lower panel in the low nibble and the legion panel in the high nibble. */
#define SET_LOW_FLAGS()  (D_80214E51 = (D_80214E51 & 0xF0) | (D_80210219 & 0x0F))
#define SET_HIGH_FLAGS() (D_80214E51 = (D_80214E51 & 0x0F) | (D_80210219 & 0xF0))
/* RDP coordinates are 10.2 fixed point. Negative wrapped coordinates clip to zero. */
#define RECT_COORD(coordinate) \
    (((u32)(coordinate) << 2) & ((u32)((s32)~(s16)((u32)(coordinate) << 2) >> 31)) & 0xFFC)
#define PLAYER_ROWS ((CharacterRecord56 *)0x80193BC0U)
#define SCENARIO_ROWS ((CharacterRecord *)0x80195560U)
#define SQUAD_ROWS ((SquadRecord *)0x801971F0U)
/*
 * This view starts at SquadRecord.members, two bytes past number and flags, with the same
 * stride.
 */
#define DISPLAY_GROUPS ((DisplayGroupRecord *)0x801971F2U)
#define COORD(v) ((short)((v) * 4))
#define CLAMPED(v) (COORD(v) > 0 ? COORD(v) : 0)
#define CORNER(x, y) (COMBAT_DRAW_FIELD(CLAMPED(x), 12, 12) | COMBAT_DRAW_FIELD(CLAMPED(y), 0, 12))
#define MIN_ZERO(v) ((v) < 0 ? (v) : 0)
#define CLIP_OFFSET(v) MIN_ZERO(((int)COORD(v) * 1024) >> 7)

/* === Opening and moving the summaries === */
/* Set panel flag 0x08 while preserving the other constructor flags. */
static inline void mark_panel(volatile Panel *panel)
{
    u32 flags = panel->flags;
    flags |= 8;
    panel->flags = flags;
}

/* Give each existing panel an eight pixel square closing target at its current height. */
static inline void close_panels(void)
{
    volatile Panel *panel;

    panel = D_80214EB0.panel;
    panel->field4C = 24;
    D_80214EB0.closing->field50 = D_80214EA0;
    D_80214EB0.closing->field54 = 32;
    D_80214EB0.closing->field58 = D_80214EA0 + 8;
    func_00052284(D_80214EB0.panel);

    panel = D_80214EB4.panel;
    if (panel) {
        panel->field4C = 288;
        D_80214EB4.closing->field50 = D_80214F60;
        D_80214EB4.closing->field54 = 296;
        D_80214EB4.closing->field58 = D_80214F60 + 8;
        func_00052284(D_80214EB4.panel);
    }
}

/* Apply the current legion y coordinate to its 150 by 48 rectangle when present. */
static inline void move_secondary_panel(Panel *volatile *slot)
{
    if (*slot) {
        func_0005219c(*slot, 146, D_80214F60, 296, D_80214F60 + 48);
    }
}

/*
 * Open for unit on a nonzero show request, or start closing on zero. Return the open byte
 * after handling the request. Repeated show calls animate the existing panels without
 * replacing the selected index.
 */
u8 stage_map_update_squad_summary_panels(s32 show, s32 unit)
{
    MapUnit *map_unit;

    if (show && !D_80210218) {
        /*
         * Deployment state 12 supplies D_80214E90 from the list preview before requesting the
         * panel.
         */
        if (D_801F0DE0 != 12) {
            D_80214E90 = unit;
        }
        map_unit = g_map_unit_ptrs[D_80214E90];
        D_80214E51 = D_80214E52 = D_80210219;

        /*
         * Indices below 30 use a 36 pixel player panel. The 24 pixel scenario panel sits six
         * pixels lower. Both start at y = 285 when bit 0 is clear.
         */
        if (D_80214E90 < SQUAD_RECORD_COUNT) {
            if (D_80210219 & 1) {
                D_80214EA0 = 188;
            } else {
                D_80214EA0 = 285;
            }
            D_80214EB0.panel = func_00051eb0(0x4000, 0, stage_map_draw_player_squad_summary,
                24, D_80214EA0, 32, D_80214EA0 + 8,
                24, D_80214EA0, 296, D_80214EA0 + 36);
        } else {
            if (D_80210219 & 1) {
                D_80214EA0 = 194;
            } else {
                D_80214EA0 = 285;
            }
            D_80214EB0.panel = func_00051eb0(0x4000, 0, func_00150550,
                24, D_80214EA0, 32, D_80214EA0 + 8,
                24, D_80214EA0, 296, D_80214EA0 + 24);
        }
        mark_panel(D_80214EB0.panel);

        /*
         * Only units with the legion follower flag get a second panel, and deployment
         * suppresses it.
         */
        if ((map_unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) && D_801F0DE0 != 12) {
            if (D_80210219 & 0x10) {
                D_80214F60 = 20;
            } else {
                D_80214F60 = -63;
            }
            D_80214EB4.panel = func_00051eb0(0x4000, 0, stage_map_draw_legion_summary,
                288, D_80214F60, 296, D_80214F60 + 8,
                146, D_80214F60, 296, D_80214F60 + 48);
        } else {
            D_80214EB4.panel = 0;
        }
        D_80210218 = 1;
    }

    if (!show && D_80210218) {
        close_panels();
        D_80210218 = 0;
        D_80214E51 = D_80214E52 = D_80210219;
    }
    /*
     * D_80214E52 tracks the latest request. D_80214E51 starts with the previous one and
     * receives each new nibble as its panel crosses the target.
     */
    if (D_80210219 != D_80214E52) {
        D_80214E51 = D_80214E52;
        D_80214E52 = D_80210219;
    }
    if (D_80210219 != D_80214E51 && D_80210218) {
        /*
         * Mask 1 moves up to the shown position and takes precedence over mask 2, which hides
         * below.
         */
        if (D_80210219 & 1) {
            if (D_80214E90 < SQUAD_RECORD_COUNT) {
                D_80214EA0 -= D_80214C90;
                if (D_80214EA0 < 188) {
                    D_80214EA0 = 188;
                    SET_LOW_FLAGS();
                }
                func_0005219c(D_80214EB0.panel, 24, D_80214EA0, 296, D_80214EA0 + 36);
            } else {
                D_80214EA0 -= D_80214C98;
                if (D_80214EA0 < 194) {
                    D_80214EA0 = 194;
                    SET_LOW_FLAGS();
                }
                func_0005219c(D_80214EB0.panel, 24, D_80214EA0, 296, D_80214EA0 + 24);
            }
        } else if (D_80210219 & 2) {
            if (D_80214E90 < SQUAD_RECORD_COUNT) {
                D_80214EA0 += D_80214CA0;
                if (D_80214EA0 > 285) {
                    D_80214EA0 = 285;
                    SET_LOW_FLAGS();
                }
                func_0005219c(D_80214EB0.panel, 24, D_80214EA0, 296, D_80214EA0 + 36);
            } else {
                D_80214EA0 += D_80214CA8;
                if (D_80214EA0 > 285) {
                    D_80214EA0 = 285;
                    SET_LOW_FLAGS();
                }
                func_0005219c(D_80214EB0.panel, 24, D_80214EA0, 296, D_80214EA0 + 24);
            }
        }

        /* The upper panel moves down to 20 for 0x10 or up to negative 63 for 0x20. */
        if (D_80210219 & 0x10) {
            D_80214F60 += D_80214CB0;
            if (D_80214F60 > 20) {
                D_80214F60 = 20;
                SET_HIGH_FLAGS();
            }
            move_secondary_panel(&D_80214EB4.panel);
        } else if (D_80210219 & 0x20) {
            D_80214F60 -= D_80214CB8;
            if (D_80214F60 < -63) {
                D_80214F60 = -63;
                SET_HIGH_FLAGS();
            }
            move_secondary_panel(&D_80214EB4.panel);
        }
        /*
         * Test the previous motion latch before recording whether any of the four direction
         * bits is set.
         */
        if (D_80214E50) {
            func_0005a0f4();
        }
        if (D_80210219 & 0x33) {
            D_80214E50 = 1;
        } else {
            D_80214E50 = 0;
        }
    }
    return D_80210218;
}

/* === Squad item capacity === */
/*
 * Return the sum for all five slots of the squad selected by the low byte of source_word.
 * Empty slots add zero, character IDs 1 through 99 add their class capacity and every ID from
 * 100 up adds one. HP, status and formation position do not enter the sum.
 *
 * Site exchange uses the first capacity as the boundary between squads. The shop counts empty
 * slots below the low byte of the limit. After a clash, cleanup can clear slots from capacity
 * through 9. With squad flag 0x80 clear it also decrements the inventory count for each
 * nonempty slot it clears.
 */
/* Sum the member class values using the squad's persistent roster. */
u32 stage_map_calc_squad_item_capacity(s32 source_word)
{
    u8 squad_source_index = (u8)source_word;
    u16 total = 0;
    /* The squad index chooses the record pool for every character in the row. */
    s32 uses_army_roster = squad_source_index < SQUAD_RECORD_COUNT;
    u8 *member_slots = D_801971F2[squad_source_index].members;
    s32 member_slot;

    for (member_slot = 0; member_slot < SQUAD_MEMBER_SLOT_COUNT; ++member_slot) {
        u32 member_index = member_slots[member_slot];
        s32 present = member_index != 0;
        u8 below_limit = member_index < PLAYER_CHARACTER_TABLE_COUNT;
        if (present & below_limit) {
            /* Consume the byte result in its class-table branch. GCC 2.7
             * allocates the real sum before the cursor with this form, then
             * merges both source call sites into one emitted call. */
            /*
             * class_get_item_capacity reads +0x47 of the primary class when its
             * related_class_id equals the secondary ID, or +0x47 of the secondary class
             * otherwise.
             */
            if (uses_army_roster) {
                CharacterRecord *row = &PLAYER_ROWS[member_index].record;
                total += class_get_item_capacity(row->primary_class_id, row->secondary_class_id);
            } else {
                CharacterRecord *row = &SCENARIO_ROWS[member_index];
                total += class_get_item_capacity(row->primary_class_id, row->secondary_class_id);
            }
        } else {
            /* IDs of 100 or more each add one slot. ID zero adds nothing. */
            if (!below_limit)
                ++total;
        }
    }
    /* The halfword sum is returned without a ten slot clamp. */
    return (u16)total;
}

/* === Player squad panel === */
/* Add a formation marker offset to its panel coordinate. */
static inline s32 panel_coord(s32 base, s32 offset)
{
    return base + offset;
}

/*
 * Draw the selected player squad when this panel slot is visible. Show all usable item slots,
 * a gauge for the highest eligible fatigue and a formation marker for a legion follower.
 */
void stage_map_draw_player_squad_summary(Panel *panel, s32 panel_slot)
{
    u8 formation_slots[5];
    s32 group_index;
    s32 slot_count;
    MapUnit *unit_record;

    s32 banner_right_x_shifted;
    s32 banner_left_x_shifted;
    s32 banner_mid_y_fixed;
    s32 banner_left_x;
    s32 left_icon_x;
    s32 stats_group_offset;
    s32 banner_top_y;
    s32 top_label_y;
    s32 legion_index;
    s32 panel_x;
    s32 panel_y;
    s32 selected_group;
    s32 unit_flags;
    s32 formation_slot_index;
    u32 formation_word;
    u32 status_value;
    u8 *member_cursor;
    u8 *slot_cursor;
    u8 member_fatigue;
    u8 max_fatigue;
    s32 most_fatigued_member;
    void *members_end;

    if (PANEL_ALPHA(panel, panel_slot) != 0) {
        selected_group = D_80214E90;
        group_index = selected_group;
        panel_x = panel->field2C;
        panel_y = panel->field30;
        /* The low half of formation_word supplies the item count for func_00151C30. */
        formation_word = stage_map_calc_squad_item_capacity((s32)((u8)group_index));
        unit_record = g_map_unit_ptrs[selected_group];
        {
            CombatDrawCommand *sync = g_display_list_cursor;
            s32 fade_value;

            sync->first = 0xE7000000;
            sync->second = 0;
            fade_value = PANEL_ALPHA(panel, panel_slot);
            g_display_list_cursor = sync + 1;
            slot_count = formation_word & 0xFFFF;
            func_000523b4(fade_value);
        }
        /*
         * Draw the field_17 label and the first member name. Player records are 0x38 bytes
         * apart.
         */
        func_0004ef34(D_8016B070(SQUAD_ROWS[selected_group].field_17), panel_x + 0x62,
                      panel_y + 2);
        func_0004ef34((DISPLAY_GROUPS[selected_group].members[0] * 0x38) + D_80193BC0, panel_x + 0x2A,
                      panel_y + 0x12);
        unit_flags = unit_record->flags;
        /*
         * Panel field28 equal to 2 suppresses the banner. Flag 0x2000 bypasses the checks on
         * flag 2, field_20 and bytes_90[1].
         */
        if (((unit_flags & 0x2000) || ((unit_flags & 2) && (unit_record->field_20 != 0) &&
                                       (unit_record->bytes_90[1] != 0))) &&
            ((u16)panel->field28 != 2)) {
            stage_map_set_scissor(0, 0, 0x140, 0xF0);
            D_8018F480 = 0;
            COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
            COMBAT_DRAW_PAIR(0xE3001001, 0x00008000);
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8020EA80);
            COMBAT_DRAW_PAIR(0xE8000000, 0);
            COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8020EC88);
            COMBAT_DRAW_PAIR(0xF5500000, 0x07080270);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x072070CD);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5481400, 0x00080270);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0013C030);
            COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            {
                u32 lower_right_y;
                banner_right_x_shifted = (((panel_x + 0x115) * 4) & 0xFFF) << 0xC;
                banner_mid_y_fixed = ((panel_y - 0x11) * 4) & 0xFFF;
                lower_right_y = (u32)banner_mid_y_fixed | 0xE4000000u;
                banner_left_x = panel_x + 0xC5;
                banner_top_y = panel_y - 0x1E;
                banner_left_x_shifted = ((banner_left_x * 4) & 0xFFF) << 0xC;
                COMBAT_DRAW_PAIR((u32)banner_right_x_shifted | lower_right_y,
                                 (u32)(banner_left_x_shifted | ((banner_top_y * 4) & 0xFFF)));
            }
            COMBAT_DRAW_PAIR(0xE1000000, 0);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8020EC88 + 0x410));
            COMBAT_DRAW_PAIR(0xF5500000, 0x07080270);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0722F0CD);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5481400, 0x00080270);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0013C034);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            {
                u32 lower_right_y = (u32)(((panel_y - 3) * 4) & 0xFFF) | 0xE4000000u;
                COMBAT_DRAW_PAIR((u32)banner_right_x_shifted | lower_right_y,
                                 (u32)(banner_left_x_shifted | banner_mid_y_fixed));
            }
            COMBAT_DRAW_PAIR(0xE1000000, 0);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);

            /*
             * Flag 0x2000 selects tile 1 or 3 using bytes_90[2]. The other path selects 0 or
             * 2 using bytes_90[1]. A byte of 1 selects the smaller index in each pair.
             */
            if (unit_record->flags & 0x2000) {
                status_value = (unit_record->bytes_90[2] != 1) ? 3 : 1;
            } else {
                status_value = (unit_record->bytes_90[1] != 1) ? 2 : 0;
            }

            COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8020F4F8);
            COMBAT_DRAW_PAIR(0xF5500000, 0x07080270);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0727F0CD);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5481400, 0x00080270);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0013C03C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            {
                u32 lower_right_x = (u32)((((banner_left_x + 0x15) * 4) & 0xFFF) << 0xC);
                u32 lower_right_y = (u32)(((banner_top_y + 0x15) * 4) & 0xFFF) | 0xE4000000u;
                COMBAT_DRAW_PAIR(
                    lower_right_x | lower_right_y,
                    (u32)(((((banner_left_x + 5) * 4) & 0xFFF) << 0xC) | (((banner_top_y + 5) * 4) & 0xFFF)));
            }
            COMBAT_DRAW_PAIR(0xE1000000, (u32)(status_value << 0x19));
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            /*
             * The low bit chooses the image strip and the upper bit selects a position within
             * it.
             */
            if (status_value & 1) {
                COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8020F4F8 + 0x910));
                COMBAT_DRAW_PAIR(0xF5500000, 0x07080270);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x072070CD);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5481400, 0x00080270);
                COMBAT_DRAW_PAIR(0xF2000000, 0x0013C030);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                {
                    u32 lower_right_x = (u32)((((banner_left_x + 0x3F) * 4) & 0xFFF) << 0xC);
                    u32 lower_right_y = (u32)(((banner_top_y + 0x14) * 4) & 0xFFF) | 0xE4000000u;
                    COMBAT_DRAW_PAIR(
                        lower_right_x | lower_right_y,
                        (u32)(((((banner_left_x + 0x1E) * 4) & 0xFFF) << 0xC) | (((banner_top_y + 7) * 4) & 0xFFF)));
                }
                COMBAT_DRAW_PAIR(0xE1000000, (u32)((status_value >> 1) * 0x05000000));
                COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            } else {
                COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8020F4F8 + 0x500));
                COMBAT_DRAW_PAIR(0xF5500000, 0x07080270);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x072070CD);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5481400, 0x00080270);
                COMBAT_DRAW_PAIR(0xF2000000, 0x0013C030);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                {
                    u32 lower_right_x = (u32)((((banner_left_x + 0x3F) * 4) & 0xFFF) << 0xC);
                    u32 lower_right_y = (u32)(((banner_top_y + 0x14) * 4) & 0xFFF) | 0xE4000000u;
                    COMBAT_DRAW_PAIR(
                        lower_right_x | lower_right_y,
                        (u32)(((((banner_left_x + 0x1E) * 4) & 0xFFF) << 0xC) | (((banner_top_y + 7) * 4) & 0xFFF)));
                }
                COMBAT_DRAW_PAIR(0xE1000000, (u32)((status_value >> 1) * 0x05000000));
                COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }

            stage_map_set_scissor(PANEL_RECT(panel, 0), PANEL_RECT(panel, 1) - 0xC,
                          PANEL_RECT(panel, 2), PANEL_RECT(panel, 3));
        }
        left_icon_x = panel_x + 4;
        stage_map_load_digit_sheet();
        top_label_y = panel_y + 4;
        stage_map_draw_icon(left_icon_x, top_label_y, 4);
        stage_map_draw_icon(panel_x + 0x17, top_label_y, 0);
        stage_map_draw_icon(left_icon_x, panel_y + 0x16, 5);
        stats_group_offset = group_index * sizeof(DisplayGroupRecord);
        status_value = SQUAD_ROWS[group_index].number;
        stage_map_draw_signed_digits(panel_x + 0x28, top_label_y, (s32)status_value, 2);
        /*
         * Subtract one for the movement sheet. Movement zero becomes 0xFF, leaving only the
         * base icon.
         */
        stage_map_draw_movement_type((DISPLAY_GROUPS[group_index].movement_type - 1) & 0xFF, panel_x + 0xEF,
                      panel_y + 0x14);
        stage_map_draw_icon_24(panel_x + 0x52, panel_y + 2);
        func_00151C30((u16)group_index, slot_count, panel_x + 0xA4, panel_y + 1);
        /*
         * Consider only living, unpetrified characters with IDs 1 through 99. A strict
         * increase keeps the earlier member on ties and leaves 0xFF when every eligible value
         * is zero.
         */
        most_fatigued_member = 0xFF;
        max_fatigue = 0;
        member_cursor = stats_group_offset + (u8 *)D_801971F2;
        members_end = member_cursor + 5;
        do {
            s32 member_id = *member_cursor;
            if (((member_id == 0) | ((u32)member_id >= (u32)PLAYER_CHARACTER_TABLE_COUNT)) == 0) {
                if (PLAYER_ROWS[member_id].record.hp != 0) {
                    if (!(PLAYER_ROWS[member_id].record.status_flags & CHARACTER_STATUS_PETRIFIED)) {
                        member_fatigue = PLAYER_ROWS[member_id].record.fatigue;
                        if (max_fatigue < member_fatigue) {
                            max_fatigue = member_fatigue;
                            most_fatigued_member = member_id;
                        }
                    }
                }
            }
            member_cursor++;
        } while ((s32)member_cursor < (s32)members_end);
        {
            s16 split_wrapped_left_x;
            s16 fatigue_wrapped_left_x;
            s32 fatigue_texture_t;
            s32 split_texture_t;
            s32 fatigue_unfilled;
            s32 split_x_offset;
            s32 fatigue_x_offset;
            s32 fatigue_origin_s_word;
            s32 split_origin_s_word;
            s32 fatigue_texture_row;
            CombatDrawCommand *fatigue_origin;
            CombatDrawCommand *fatigue_split_origin;
            CombatDrawCommand *fatigue_setup;
            CombatDrawCommand *fatigue_sync;
            fatigue_setup = g_display_list_cursor;
            g_display_list_cursor = fatigue_setup + 1;
            fatigue_setup[0].first = 0xE7000000;
            fatigue_setup[0].second = 0;
            g_display_list_cursor = fatigue_setup + 2;
            fatigue_setup[1].first = 0xE3001001;
            fatigue_setup[1].second = 0x8000;
            g_display_list_cursor = fatigue_setup + 3;
            fatigue_setup[2].first = 0xFD100000;
            fatigue_setup[2].second = (u32)D_801EC740;
            g_display_list_cursor = fatigue_setup + 4;
            fatigue_setup[3].first = 0xE8000000;
            fatigue_setup[3].second = 0;
            g_display_list_cursor = fatigue_setup + 5;
            fatigue_setup[4].first = 0xF5000100;
            fatigue_setup[4].second = 0x07000000;
            g_display_list_cursor = fatigue_setup + 6;
            fatigue_setup[5].first = 0xE6000000;
            fatigue_setup[5].second = 0;
            g_display_list_cursor = fatigue_setup + 7;
            fatigue_setup[6].first = 0xF0000000;
            fatigue_setup[6].second = 0x0703C000;
            g_display_list_cursor = fatigue_setup + 8;
            fatigue_setup[7].first = 0xE7000000;
            fatigue_setup[7].second = 0;
            g_display_list_cursor = fatigue_setup + 9;
            fatigue_setup[8].first = 0xFD500000;
            fatigue_setup[8].second = (u32)D_801EC760;
            g_display_list_cursor = fatigue_setup + 10;
            fatigue_setup[9].first = 0xF5500000;
            fatigue_setup[9].second = 0x07018060;
            g_display_list_cursor = fatigue_setup + 11;
            fatigue_setup[10].first = 0xE6000000;
            fatigue_setup[10].second = 0;
            g_display_list_cursor = fatigue_setup + 12;
            fatigue_setup[11].first = 0xF3000000;
            fatigue_setup[11].second = 0x071FF200;
            g_display_list_cursor = fatigue_setup + 13;
            fatigue_setup[12].first = 0xE7000000;
            fatigue_setup[12].second = 0;
            g_display_list_cursor = fatigue_setup + 14;
            fatigue_setup[13].first = 0xF5480800;
            fatigue_setup[13].second = 0x18060;
            g_display_list_cursor = fatigue_setup + 15;
            fatigue_setup[14].first = 0xF2000000;
            fatigue_setup[14].second = 0x7C07C;
            if (most_fatigued_member < 100) {
                s32 selected_fatigue = ((CharacterRecord56 *)D_80193BC0)[most_fatigued_member].record.fatigue;

                fatigue_texture_row = 0;
                /* Switch texture rows at 70 fatigue. This changes the gauge art only. */
                if ((float)selected_fatigue / 100.0f >= 0.7f) {
                    fatigue_texture_row = 0x10;
                }
                {
                    CombatDrawCommand *sync;
                    CombatDrawCommand *rectangle;
                    s32 top_x;
                    s32 right_x;
                    s32 bottom_y;
                    u32 lower_right_x;
                    u32 lower_right_y;
                    u32 upper_left_x;
                    u32 upper_left;

                    /*
                     * Subtract the integer filled height from 16. At 70 fatigue the lower 11
                     * pixels are filled. There is no clamp above 100.
                     */
                    fatigue_unfilled = (selected_fatigue * 16) / 100;
                    fatigue_unfilled = 16 - fatigue_unfilled;
                    sync = g_display_list_cursor++;
                    sync->first = 0xE7000000;
                    sync->second = 0;

                    rectangle = g_display_list_cursor++;
                    right_x = panel_x + 0x97;
                    lower_right_x = RECT_COORD(right_x) << 12;
                    bottom_y = panel_y + 0x21;
                    lower_right_y = RECT_COORD(bottom_y) | 0xE4000000u;
                    rectangle->first = lower_right_x | lower_right_y;

                    top_x = panel_x + 0x87;
                    fatigue_wrapped_left_x = (s16)((u32)top_x << 2);
                    upper_left_x = RECT_COORD(top_x) << 12;
                    upper_left = upper_left_x | RECT_COORD(panel_y + 17);
                    rectangle->second = upper_left;
                    fatigue_origin = g_display_list_cursor++;
                    fatigue_origin->first = 0xE1000000u;
                }
                fatigue_texture_t = fatigue_texture_row << 5;
                if (fatigue_wrapped_left_x < 0) {
                    fatigue_x_offset = fatigue_wrapped_left_x * 8;
                    fatigue_origin_s_word = (u32)(0 - (fatigue_x_offset & (0 - (fatigue_x_offset < 1))))
                                            << 16;
                } else {
                    fatigue_origin_s_word = 0;
                }
                {
                    s32 texture_y = panel_y + 17;
                    u32 *origin_word = &fatigue_origin->second;

                    if ((s32)((u32)texture_y << 2) < 0) {
                        s32 offset = (s32)((u32)texture_y << 18) >> 13;
                        u16 clipped_t;
                        s32 nonpositive = offset < 1;

                        nonpositive = -nonpositive;
                        offset &= nonpositive;
                        clipped_t = fatigue_texture_t - offset;
                        *origin_word = fatigue_origin_s_word | clipped_t;
                    } else {
                        *origin_word = fatigue_origin_s_word | fatigue_texture_t;
                    }
                }
                {
                    CombatDrawCommand *step;
                    CombatDrawCommand *first_sync;
                    CombatDrawCommand *second_sync;
                    CombatDrawCommand *rectangle;
                    s32 top_x;
                    s32 right_x;
                    s32 bottom_y;
                    s32 top_y;
                    s32 top_y_delta;
                    u32 lower_right_x;
                    u32 lower_right_y;
                    u32 upper_left_x;
                    u32 upper_left;

                    step = g_display_list_cursor++;
                    step->first = 0xF1000000;
                    step->second = 0x04000400;
                    first_sync = g_display_list_cursor++;
                    first_sync->first = 0xE7000000;
                    first_sync->second = 0;
                    second_sync = g_display_list_cursor++;
                    second_sync->first = 0xE7000000;
                    second_sync->second = 0;

                    rectangle = g_display_list_cursor++;
                    right_x = panel_x + 0x97;
                    lower_right_x = RECT_COORD(right_x) << 12;
                    bottom_y = panel_y + 0x21;
                    lower_right_y = RECT_COORD(bottom_y) | 0xE4000000u;
                    rectangle->first = lower_right_x | lower_right_y;

                    top_x = panel_x + 0x87;
                    split_wrapped_left_x = (s16)((u32)top_x << 2);
                    upper_left_x = RECT_COORD(top_x) << 12;
                    /*
                     * Start the overlay below the unfilled portion, keeping the bottom edge
                     * fixed.
                     */
                    top_y_delta = fatigue_unfilled + 17;
                    top_y = panel_y;
                    top_y += top_y_delta;
                    upper_left = upper_left_x | RECT_COORD(top_y);
                    rectangle->second = upper_left;
                    fatigue_split_origin = g_display_list_cursor++;
                    fatigue_split_origin->first = 0xE1000000u;
                }
                /*
                 * Advance the source by the same vertical distance, in units of 1/32 pixel.
                 */
                split_texture_t = (fatigue_unfilled + fatigue_texture_row) << 5;
                if (split_wrapped_left_x < 0) {
                    split_x_offset = split_wrapped_left_x * 8;
                    split_origin_s_word = (u32)(0x200 - (split_x_offset & (0 - (split_x_offset < 1)))) << 16;
                } else {
                    split_origin_s_word = 0x02000000;
                }
                {
                    s32 texture_y;
                    s32 texture_y_delta;
                    u32 *origin_word = &fatigue_split_origin->second;

                    texture_y_delta = fatigue_unfilled + 17;
                    texture_y = panel_y;
                    texture_y += texture_y_delta;

                    if ((s32)((u32)texture_y << 2) < 0) {
                        s32 offset = (s32)((u32)texture_y << 18) >> 13;
                        u16 clipped_t;
                        s32 nonpositive = offset < 1;

                        nonpositive = -nonpositive;
                        offset &= nonpositive;
                        clipped_t = split_texture_t - offset;
                        *origin_word = split_origin_s_word | clipped_t;
                    } else {
                        *origin_word = split_origin_s_word | (u16)split_texture_t;
                    }
                }
                fatigue_sync = g_display_list_cursor;
                g_display_list_cursor = fatigue_sync + 1;
                fatigue_sync[0].first = 0xF1000000;
                g_display_list_cursor = fatigue_sync + 2;
                fatigue_sync[0].second = 0x04000400;
                fatigue_sync[1].first = 0xE7000000;
                fatigue_sync[1].second = 0;
            } else {
                /* No positive eligible fatigue was found. */
                stage_map_draw_icon(panel_x + 0x87, panel_y + 17, 0x52);
            }
        }
        {
            CombatDrawCommand *sync = g_display_list_cursor;
            sync->first = 0xE7000000;
            sync->second = 0;
            g_display_list_cursor = sync + 1;
        }
        if (unit_record->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
            /*
             * The flag assumes a valid legion. The returned index is used without a failure
             * check.
             */
            legion_index = func_0012E968(unit_record);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
            stage_map_load_icon_texture(D_801F36C0 + 0x360,
                          D_801F0B90 + ((g_legion_records[(u8)legion_index].formation << 7) + 0x11C8), 0x10U,
                          0x10U, 2U);
            stage_map_draw_icon(panel_x + 0x3C, panel_y + 1, 0x21);
            stage_map_load_icon_texture(D_801F36C0 + 0x1A0, D_801F0B90 + 0x1648, 0x10U, 4U, 2U);
            /*
             * Find the selected squad in the five slots produced for this formation. A miss
             * would pass index 5 to the coordinate table.
             */
            func_0012AE10(formation_slots, (u8 *)&g_legion_records[(u8)legion_index],
                          g_legion_records[(u8)legion_index].formation);
            formation_slot_index = 0;
            slot_cursor = formation_slots;
            while (formation_slot_index < 5 && *slot_cursor != group_index) {
                formation_slot_index++;
                slot_cursor++;
            }
            {
                /*
                 * The high nibble gives x in three pixel steps and the low nibble gives y in
                 * pixels.
                 */
                s32 packed = D_80210217[g_legion_records[(u8)legion_index].formation][formation_slot_index];
                stage_map_draw_icon(panel_coord(panel_x, (packed >> 4) * 3 + 0x3C),
                              panel_coord(panel_y, (packed & 0xF) + 1), 0x36);
            }
        }
    }
}

/* === Scenario squad panel === */
/*
 * For indices from 30 up, use scenario character rows and draw one compact marker per usable
 * item slot. The selected unit can also change the displayed name and extra icon.
 */
/* Draw the selected squad summary, including its fatigue and status markers. */
void func_00150550(Panel *panel, s32 panel_slot)
{
    void *label;
    s16 split_wrapped_left_x;
    s16 marker_wrapped_left_x;
    s16 fatigue_wrapped_left_x;
    MapUnit **unit_slot;
    MapUnit *unit;
    s32 marker_texture_s;
    s32 fatigue_texture_t;
    s32 split_texture_t;
    s32 group_offset;
    s32 squad_index;
    s32 x;
    s32 y;
    s32 marker_count;
    s32 fatigue_unfilled;
    s32 marker_y;
    s32 capacity;
    s32 split_x_offset;
    s32 marker_y_offset;
    s32 member_offset;
    s32 fatigue_x_offset;
    s32 marker_x_offset;
    s32 fatigue_origin_s_word;
    s32 split_origin_s_word;
    s32 marker_command_word;
    s32 label_x;
    u8 marker_tile;
    s32 fatigue_texture_row;
    s32 marker_index;
    s32 marker_x;
    s32 marker_fixed_right_x;
    s32 marker_wrapped_right_x;
    u8 *member_index_cursor;
    u32 member_index;
    u32 member_fatigue;
    u8 marker_value;
    u32 max_fatigue;
    s32 most_fatigued_index;
    u8 *members_end;
    CombatDrawCommand *fatigue_origin;
    CombatDrawCommand *fatigue_split_origin;
    CombatDrawCommand *marker_origin;
    CombatDrawCommand *special_tile_setup;
    CombatDrawCommand *fatigue_setup;
    CombatDrawCommand *marker_setup;
    u32 texture_control;
    u32 texture_load_extent;
    u32 texture_render_tile;
    u32 texture_size;
    CombatDrawCommand *fatigue_sync;
    CombatDrawCommand *marker_sync;

    if (PANEL_ALPHA(panel, panel_slot) != 0) {
        squad_index = D_80214E90;
        x = panel->field2C;
        y = panel->field30;
        capacity = stage_map_calc_squad_item_capacity((u8)squad_index);
        {
            u32 unit_slots_address = (u32)g_map_unit_ptrs;
            u32 unit_slot_offset = (u32)squad_index * sizeof(*unit_slot);

            unit_slot_offset += unit_slots_address;
            unit_slot = (MapUnit **)unit_slot_offset;
        }
        unit = *unit_slot;
        {
            CombatDrawCommand *initial_sync = D_800E9BA0;
            s32 fade_value;

            initial_sync->first = 0xE7000000;
            initial_sync->second = 0;
            fade_value = PANEL_ALPHA(panel, panel_slot);
            /* KMC barrier: preserves cursor store scheduling before fade call. */
            do {
                D_800E9BA0 = initial_sync + 1;
            } while (0);
            marker_count = capacity & 0xFFFF;
            func_000523b4(fade_value);
        }
        /*
         * On stage 0x26, index 30 uses a substitute label while bit 0x01000000 is clear. The
         * member record stays unchanged.
         */
        if ((D_8018F481 == 0x26) & (squad_index == 30)
            && !((*unit_slot)->flags & MAP_UNIT_FLAG_CLASH_MARK_LO)) {
            label = D_801E8564;
        } else {
            label = g_scenario_character_records[D_801971F2[squad_index].members[0]].name;
        }
        label_x = x + 0x2A;
        func_0004ef34(label, label_x, y + 4);
        stage_map_load_digit_sheet();
        stage_map_draw_icon(x + 4, y + 8, 5);
        group_offset = squad_index * sizeof(DisplayGroupRecord);
        /* D_80197208 addresses movement_type at +0x16 in the shifted group view. */
        stage_map_draw_movement_type((u8)(D_80197208[group_offset] - 1), x + 0xED, y + 6);
        most_fatigued_index = 0xFF;
        max_fatigue = 0;
        member_index_cursor = (u8 *)D_801971F2 + group_offset;
        members_end = member_index_cursor + 5;
        do {
            member_index = *member_index_cursor;
            if ((member_index == 0) | (member_index >= PLAYER_CHARACTER_TABLE_COUNT)) {
                continue;
            }
            /* In each 0x34 byte row, HP is at +0x18, fatigue at +0x32 and status at +0x33. */
            member_offset = member_index * sizeof(CharacterRecord);
            /* Halfword indexing makes KMC hoist the symbol address out of the loop. */
            if (*(u16 *)((u8 *)D_80195578 + member_offset) == 0) {
                continue;
            }
            if (D_80195593[member_offset] & CHARACTER_STATUS_PETRIFIED) {
                continue;
            }
            member_fatigue = D_80195592[member_offset];
            /*
             * As in the player panel, keep the first maximum among living, unpetrified
             * characters.
             */
            if (max_fatigue < member_fatigue) {
                max_fatigue = member_fatigue;
                most_fatigued_index = member_index;
            }
        } while ((s32)++member_index_cursor < (s32)members_end);
        fatigue_setup = D_800E9BA0;
        D_800E9BA0 = fatigue_setup + 1;
        fatigue_setup[0].first = 0xE7000000;
        fatigue_setup[0].second = 0;
        D_800E9BA0 = fatigue_setup + 2;
        fatigue_setup[1].first = 0xE3001001;
        fatigue_setup[1].second = 0x8000;
        D_800E9BA0 = fatigue_setup + 3;
        fatigue_setup[2].first = 0xFD100000;
        fatigue_setup[2].second = (u32)D_801EC740;
        D_800E9BA0 = fatigue_setup + 4;
        fatigue_setup[3].first = 0xE8000000;
        fatigue_setup[3].second = 0;
        D_800E9BA0 = fatigue_setup + 5;
        fatigue_setup[4].first = 0xF5000100;
        fatigue_setup[4].second = 0x07000000;
        D_800E9BA0 = fatigue_setup + 6;
        fatigue_setup[5].first = 0xE6000000;
        fatigue_setup[5].second = 0;
        D_800E9BA0 = fatigue_setup + 7;
        fatigue_setup[6].first = 0xF0000000;
        fatigue_setup[6].second = 0x0703C000;
        D_800E9BA0 = fatigue_setup + 8;
        fatigue_setup[7].first = 0xE7000000;
        fatigue_setup[7].second = 0;
        D_800E9BA0 = fatigue_setup + 9;
        fatigue_setup[8].first = 0xFD500000;
        fatigue_setup[8].second = (u32)D_801EC760;
        D_800E9BA0 = fatigue_setup + 10;
        fatigue_setup[9].first = 0xF5500000;
        fatigue_setup[9].second = 0x07018060;
        D_800E9BA0 = fatigue_setup + 11;
        fatigue_setup[10].first = 0xE6000000;
        fatigue_setup[10].second = 0;
        D_800E9BA0 = fatigue_setup + 12;
        fatigue_setup[11].first = 0xF3000000;
        fatigue_setup[11].second = 0x071FF200;
        D_800E9BA0 = fatigue_setup + 13;
        fatigue_setup[12].first = 0xE7000000;
        fatigue_setup[12].second = 0;
        D_800E9BA0 = fatigue_setup + 14;
        fatigue_setup[13].first = 0xF5480800;
        fatigue_setup[13].second = 0x18060;
        g_display_list_cursor = fatigue_setup + 15;
        fatigue_setup[14].first = 0xF2000000;
        fatigue_setup[14].second = 0x7C07C;
        if (most_fatigued_index < 100) {
            s32 selected_fatigue = g_scenario_character_records[most_fatigued_index].fatigue;

            fatigue_texture_row = 0;
            /*
             * Keep the 70 threshold in sync with the player gauge and the separate list
             * display.
             */
            if ((float)selected_fatigue / 100.0f >= 0.7f) {
                fatigue_texture_row = 0x10;
            }
            {
                CombatDrawCommand *sync;
                CombatDrawCommand *rectangle;
                s32 top_x;
                s32 right_x;
                s32 bottom_y;
                u32 lower_right_x;
                u32 lower_right_y;
                u32 upper_left_x;
                u32 upper_left;

                /* The second rectangle begins this many unfilled pixels below y + 3. */
                fatigue_unfilled = (selected_fatigue * 16) / 100;
                fatigue_unfilled = 16 - fatigue_unfilled;
                sync = g_display_list_cursor++;
                sync->first = 0xE7000000;
                sync->second = 0;

                rectangle = g_display_list_cursor++;
                right_x = x + 0xAD;
                lower_right_x = RECT_COORD(right_x) << 12;
                bottom_y = y + 0x13;
                lower_right_y = RECT_COORD(bottom_y) | 0xE4000000u;
                rectangle->first = lower_right_x | lower_right_y;

                top_x = x + 0x9D;
                fatigue_wrapped_left_x = (s16)((u32)top_x << 2);
                upper_left_x = RECT_COORD(top_x) << 12;
                upper_left = upper_left_x | RECT_COORD(y + 3);
                rectangle->second = upper_left;
                fatigue_origin = g_display_list_cursor++;
                fatigue_origin->first = 0xE1000000u;
            }
            fatigue_texture_t = fatigue_texture_row << 5;
            if (fatigue_wrapped_left_x < 0) {
                fatigue_x_offset = fatigue_wrapped_left_x * 8;
                fatigue_origin_s_word = (u32)(0 - (fatigue_x_offset & (0 - (fatigue_x_offset < 1)))) << 16;
            } else {
                fatigue_origin_s_word = 0;
            }
            {
                s32 texture_y = y + 3;
                u32 *origin_word = &fatigue_origin->second;

                if ((s32)((u32)texture_y << 2) < 0) {
                    s32 offset = (s32)((u32)texture_y << 18) >> 13;
                    u16 clipped_t;
                    s32 nonpositive = offset < 1;

                    nonpositive = -nonpositive;
                    offset &= nonpositive;
                    clipped_t = fatigue_texture_t - offset;
                    *origin_word = fatigue_origin_s_word | clipped_t;
                } else {
                    *origin_word = fatigue_origin_s_word | fatigue_texture_t;
                }
            }
            {
                CombatDrawCommand *step;
                CombatDrawCommand *first_sync;
                CombatDrawCommand *second_sync;
                CombatDrawCommand *rectangle;
                s32 top_x;
                s32 right_x;
                s32 bottom_y;
                s32 top_y;
                s32 top_y_delta;
                u32 lower_right_x;
                u32 lower_right_y;
                u32 upper_left_x;
                u32 upper_left;

                step = g_display_list_cursor++;
                step->first = 0xF1000000;
                step->second = 0x04000400;
                first_sync = g_display_list_cursor++;
                first_sync->first = 0xE7000000;
                first_sync->second = 0;
                second_sync = g_display_list_cursor++;
                second_sync->first = 0xE7000000;
                second_sync->second = 0;

                rectangle = g_display_list_cursor++;
                right_x = x + 0xAD;
                lower_right_x = RECT_COORD(right_x) << 12;
                bottom_y = y + 0x13;
                lower_right_y = RECT_COORD(bottom_y) | 0xE4000000u;
                rectangle->first = lower_right_x | lower_right_y;

                top_x = x + 0x9D;
                split_wrapped_left_x = (s16)((u32)top_x << 2);
                upper_left_x = RECT_COORD(top_x) << 12;
                top_y_delta = fatigue_unfilled + 3;
                top_y = y;
                top_y += top_y_delta;
                upper_left = upper_left_x | RECT_COORD(top_y);
                rectangle->second = upper_left;
                fatigue_split_origin = g_display_list_cursor++;
                fatigue_split_origin->first = 0xE1000000u;
            }
            split_texture_t = (fatigue_unfilled + fatigue_texture_row) << 5;
            if (split_wrapped_left_x < 0) {
                split_x_offset = split_wrapped_left_x * 8;
                split_origin_s_word = (u32)(0x200 - (split_x_offset & (0 - (split_x_offset < 1)))) << 16;
            } else {
                split_origin_s_word = 0x02000000;
            }
            {
                s32 texture_y;
                s32 texture_y_delta;
                u32 *origin_word = &fatigue_split_origin->second;

                texture_y_delta = fatigue_unfilled + 3;
                texture_y = y;
                texture_y += texture_y_delta;

                if ((s32)((u32)texture_y << 2) < 0) {
                    s32 offset = (s32)((u32)texture_y << 18) >> 13;
                    u16 clipped_t;
                    s32 nonpositive = offset < 1;

                    nonpositive = -nonpositive;
                    offset &= nonpositive;
                    clipped_t = split_texture_t - offset;
                    *origin_word = split_origin_s_word | clipped_t;
                } else {
                    *origin_word = split_origin_s_word | (u16)split_texture_t;
                }
            }
            fatigue_sync = D_800E9BA0;
            D_800E9BA0 = fatigue_sync + 1;
            fatigue_sync[0].first = 0xF1000000;
            D_800E9BA0 = fatigue_sync + 2;
            fatigue_sync[0].second = 0x04000400;
            fatigue_sync[1].first = 0xE7000000;
            fatigue_sync[1].second = 0;
        } else {
            stage_map_draw_icon(x + 0x9D, y + 3, 0x52);
        }
        special_tile_setup = D_800E9BA0;
        special_tile_setup[0].first = 0xE7000000;
        special_tile_setup[0].second = 0;
        D_800E9BA0 = special_tile_setup + 1;
        /* The compact summary uses icon 0x16 for the legion follower flag. */
        if (unit->flags & 0x40) {
            D_800E9BA0 = special_tile_setup + 2;
            special_tile_setup[1].first = 0xDE000000;
            special_tile_setup[1].second = (u32)D_80213648;
            stage_map_load_icon_texture(D_802109D8, D_802107D0, 0x40, 0x10, 2);
            stage_map_draw_icon(x + 0x89, y + 4, 0x16);
        }
        texture_control = 0xE3001001;
        texture_load_extent = 0x070FF100;
        texture_render_tile = 0xF5101000;
        texture_size = 0x7C01C;
        marker_setup = D_800E9BA0;
        marker_x = x + 0xB2;
        marker_index = 0;
        D_800E9BA0 = marker_setup + 1;
        marker_setup[0].first = 0xE7000000;
        marker_setup[0].second = 0;
        D_800E9BA0 = marker_setup + 2;
        marker_setup[1].first = texture_control;
        marker_setup[1].second = 0;
        D_800E9BA0 = marker_setup + 3;
        marker_setup[2].first = 0xFD100000;
        marker_setup[2].second = (u32)D_80212560;
        D_800E9BA0 = marker_setup + 4;
        marker_setup[3].first = 0xF5100000;
        marker_setup[3].second = 0x07000000;
        D_800E9BA0 = marker_setup + 5;
        marker_setup[4].first = 0xE6000000;
        marker_setup[4].second = 0;
        D_800E9BA0 = marker_setup + 6;
        marker_setup[5].first = 0xF3000000;
        marker_setup[5].second = texture_load_extent;
        D_800E9BA0 = marker_setup + 7;
        marker_setup[6].first = 0xE7000000;
        marker_setup[6].second = 0;
        D_800E9BA0 = marker_setup + 8;
        marker_setup[7].first = texture_render_tile;
        marker_setup[7].second = 0;
        D_800E9BA0 = marker_setup + 9;
        marker_setup[8].first = 0xF2000000;
        marker_setup[8].second = texture_size;
        /*
         * The loop trusts the capacity even though DisplayGroupRecord.items declares eight
         * bytes.
         */
        if (marker_index < marker_count) {
            u32 edge_column = 0;
            u32 wrapped_right;
            u32 fixed_right;
            u32 pipe_sync_word = 0xE7000000;

            /* Advance the two right-edge representations alongside the item index. */
            wrapped_right = ((u32)marker_x << 18) + 0x200000;
            fixed_right = (u32)marker_x * 4 + 0x20;
            do {
                marker_fixed_right_x = fixed_right + edge_column * (5 << 2);
                marker_wrapped_right_x = wrapped_right + edge_column * (5 << 18);
                {
                    /*
                     * Successive markers advance five pixels and alternate between y + 12 and
                     * y + 4.
                     */
                    s32 row_offset = (marker_index % 2) * 8 - 12;
                    const u8 *items = D_801971F2[squad_index].items;

                    marker_value = items[marker_index];
                    marker_y = y - row_offset;
                }
                /*
                 * Empty uses tile 3. IDs 1 through 3 use tile 0, 4 and 5 use tile 1, and
                 * higher IDs use tile 2.
                 */
                if (marker_value == 0) {
                    marker_tile = 3;
                } else if (marker_value <= 3U) {
                    marker_tile = 0;
                } else if (marker_value < 6U) {
                    marker_tile = 1;
                } else {
                    marker_tile = 2;
                }
                {
                    CombatDrawCommand *pipe_sync;
                    CombatDrawCommand *rectangle;
                    CombatDrawCommand *after_origin;
                    CombatDrawCommand *prepared_origin;
                    u32 lower_right_x;
                    u32 lower_right_y;
                    u32 upper_left_x;
                    u32 upper_left;

                    pipe_sync = D_800E9BA0;
                    lower_right_x = (marker_fixed_right_x & ((s32)~(marker_wrapped_right_x >> 16) >> 31) & 0xFFF) << 12;
                    rectangle = pipe_sync + 1;
                    prepared_origin = pipe_sync + 2;
                    g_display_list_cursor = rectangle;
                    /* KMC barrier: preserves lower-right coordinate store scheduling. */
                    do {
                        lower_right_y = RECT_COORD(marker_y + 8) | 0xE4000000u;
                        rectangle->first = lower_right_x | lower_right_y;
                    } while (0);

                    marker_wrapped_left_x = (s16)((u32)marker_x << 2);
                    upper_left_x = (((u32)marker_x << 2) & (u32)((s32)~marker_wrapped_left_x >> 31) & 0xFFC) << 12;
                    upper_left = upper_left_x | RECT_COORD(marker_y);
                    after_origin = pipe_sync + 3;
                    /* KMC barrier: preserves cursor updates and packet write scheduling. */
                    do {
                        g_display_list_cursor = prepared_origin;
                        D_800E9BA0 = after_origin;
                        rectangle->second = upper_left;
                        marker_origin = prepared_origin;
                        marker_texture_s = marker_tile << 8;
                        pipe_sync->first = pipe_sync_word;
                        pipe_sync->second = 0;
                        marker_origin->first = 0xE1000000;
                    } while (0);
                }
                if (marker_wrapped_left_x < 0) {
                    marker_x_offset = marker_wrapped_left_x * 8;
                    marker_command_word = (u32)(marker_texture_s - (marker_x_offset & (0 - (marker_x_offset < 1)))) << 16;
                } else {
                    marker_command_word = (u32)(u16)marker_texture_s << 16;
                }
                marker_origin[0].second = marker_command_word;
                if ((s32)((u32)marker_y << 2) < 0) {
                    marker_y_offset = (s32)((u32)marker_y << 18) >> 13;
                    marker_origin[0].second = (s32) (marker_command_word | ((0 - (marker_y_offset & (0 - (marker_y_offset < 1)))) & 0xFFFF));
                }
                marker_command_word = 0x04000400;
                ++edge_column;
                marker_sync = D_800E9BA0;
                marker_x += 5;
                D_800E9BA0 = marker_sync + 1;
                marker_sync[0].first = 0xF1000000;
                D_800E9BA0 = marker_sync + 2;
                D_800E9BA0 = marker_sync + 3;
                marker_sync[0].second = marker_command_word;
                marker_sync[1].first = pipe_sync_word;
                marker_sync[1].second = 0;
                marker_sync[2].first = pipe_sync_word;
                marker_sync[2].second = 0;
            } while (++marker_index < marker_count);
        }
    }
}

/* === Legion panel === */
/*
 * Draw the legion containing the selected unit. Its formation indexes both an image and a
 * label. The unit must resolve to a valid legion.
 */
void stage_map_draw_legion_summary(Panel *panel, s32 slot)
{
    if (PANEL_ALPHA(panel, slot)) {
        s32 x = panel->field2C, y = panel->field30;
        s32 group = func_0012E968(g_map_unit_ptrs[D_80214E90]);
        CombatDrawCommand *command = g_display_list_cursor;
        command->first = 0xE7000000;
        command->second = 0;
        g_display_list_cursor = command + 1;
        func_000523b4(PANEL_ALPHA(panel, slot));
        stage_map_load_digit_sheet();
        stage_map_draw_icon(x + 4, y + 4, 8);
        stage_map_draw_icon(x + 6, y + 18, 5);
        /*
         * Only selections below 30 show the legion number. Discard its high bit for the
         * digit.
         */
        if (D_80214E90 < SQUAD_RECORD_COUNT) {
            stage_map_draw_icon(x + 34, y + 4, 0);
            stage_map_draw_signed_digits(x + 52, y + 4, g_legion_records[group].number & 127, 1);
        }
        stage_map_draw_icon(x + 96, y + 3, 6);
        stage_map_draw_split_row_digits(x + 129, y + 4, g_legion_records[group].field_0A, 2);
        stage_map_draw_movement_type(g_legion_records[group].move_type - 1, x + 114, y + 30);
        stage_map_load_icon_texture(D_801F36C0 + 0x360, D_801F0B90 + (g_legion_records[group].formation * 128 + 0x11C8), 16, 16, 2);
        stage_map_draw_icon(x + 4, y + 28, 33);
        /*
         * Legion flag 0x80 selects scenario records for the name in slot 0 of the lead squad.
         */
        if (g_legion_records[group].flags & 128) {
            func_0004ef34(&g_scenario_character_records[D_801971F2[g_legion_records[group].squads[0]].members[0]], x + 44, y + 13);
        } else {
            func_0004ef34(&g_player_character_records[D_801971F2[g_legion_records[group].squads[0]].members[0]], x + 44, y + 13);
        }
        func_0004ef34(D_8021315C[g_legion_records[group].formation], x + 22, y + 28);
    }
}

/* === Digits and movement icons === */
/*
 * Draw from right to left. Width zero chooses one to three places, positive widths pad with
 * zeros and negative widths suppress leading zeros.
 */
void stage_map_draw_signed_digits(s32 x, s32 y, s32 value, s32 digits)
{
    s32 number = value;
    s32 skip_leading;
    s32 magnitude;
    s32 digit_x;
    s32 column;
    skip_leading = 0;
    magnitude = __builtin_abs(number);
    if (digits == 0) {
        if (magnitude < 10) digits = 1;
        else if (magnitude < 100) digits = 2;
        else digits = 3;
        number = magnitude;
    } else if (digits < 0) {
        digits = -digits;
        skip_leading = 1;
        number = magnitude;
    } else {
        number = magnitude;
    }
    digit_x = x + (digits - 1) * 7;
    for (column = 0; column < digits; column++) {
        s32 digit = number % 10;
        if (((skip_leading != 0) & (number == 0)) && column != 0) {
            /* Only the digit drawing is skipped. The sign check still runs. */
        } else {
            OVL16_GFX(0xE7000000, 0);
            OVL16_RECT(digit_x, y, digit_x + 6, y + 7, digit * 6 * 32, 0, 1024, 1024);
            OVL16_GFX(0xE7000000, 0);
        }
        number /= 10;
        digit_x -= 7;
        /*
         * In suppressed mode, place sign icon 0x6A as soon as the remaining magnitude reaches
         * zero.
         */
        if (((number == 0) & (value < 0)) && skip_leading) {
            stage_map_draw_icon(digit_x, y, 0x6A);
            break;
        }
    }
    if ((value < 0) & (skip_leading == 0))
        stage_map_draw_icon(digit_x, y, 0x6A);
    OVL16_GFX(0xE7000000, 0);
}

/* Draw the magnitude with zero on a separate texture row and no sign icon. */
void stage_map_draw_split_row_digits(int left, int y, unsigned int value, int digits)
{
    int suppress = 0;
    int magnitude;
    int number = (int)value;
    int index, digit, column, x;
    magnitude = __builtin_abs(number);
    if (digits == 0) {
        if (magnitude < 10) digits = 1;
        else if (magnitude < 100) digits = 2;
        else digits = 3;
    } else if (digits < 0) {
        digits = -digits;
        suppress = 1;
    }
    number = magnitude;
    x = left + (digits - 1) * 7;
    for (index = 0; index < digits; index++) {
        digit = number % 10;
        /* Digits 1 through 9 use columns 0 through 8. Zero uses column 0 on the other row. */
        column = digit;
        if (digit != 0) --column;
        if (suppress && number == 0 && index != 0) {
            /* Advance the column without drawing leading zeroes. */
        } else {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLAMPED(x + 7), 12, 12)) | COMBAT_DRAW_FIELD(CLAMPED(y + 9), 0, 12), CORNER(x, y));
            COMBAT_DRAW_PAIR(0xE1000000,
                COMBAT_DRAW_FIELD((column * 224) -
                    (COORD(x) < 0 ? CLIP_OFFSET(x) : 0), 16, 16) |
                COMBAT_DRAW_FIELD((digit ? 0x200 : 0x340) -
                    (y * 4 < 0 ? CLIP_OFFSET(y) : 0), 0, 16));
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
        number /= 10;
        x -= 7;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Convert a negative quarter pixel coordinate to a signed texture displacement. */
static inline s32 clipped_texture_offset(s32 pixel)
{
    s32 delta = (s16)(pixel * 4) * 8;
    return delta < 0 ? delta : 0;
}

/* Advance the packed horizontal texture origin past the clipped left edge. */
static inline u32 texture_origin_x(s32 left, s32 base)
{
    if ((s16)(left * 4) < 0) {
        return (u32)(base - clipped_texture_offset(left)) << 16;
    }
    return (u32)base << 16;
}

/* Draw base icon 0x49 and, unless movement is 0xFF, a cell from the three column sheet. */
void stage_map_draw_movement_type(u8 movement, s32 x, s32 y)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    stage_map_load_icon_texture(D_801F36C0 + 0x80, D_801F0B90 + 0x5D0, 16, 12, 2);
    stage_map_draw_icon(x, y, 0x49);
    if (movement != 255) {
        CombatDrawCommand *rect, *origin, *scale;
        u8 column, row;
        u32 texture_s;
        s16 texture_t;
        u32 high;

        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
        stage_map_load_icon_texture(D_802102D8, D_80210348, 64, 36, 2);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        rect = g_display_list_cursor++;
        rect->first = 0xE4000000 |
            (((u32)CLIP_PIXEL(x + 27) & 0xFFF) << 12) |
            ((u32)CLIP_PIXEL(y + 12) & 0xFFF);
        rect->second = (((u32)CLIP_PIXEL(x + 10) & 0xFFF) << 12) |
            ((u32)CLIP_PIXEL(y) & 0xFFF);
        origin = g_display_list_cursor++;
        origin->first = 0xE1000000;
        /* Each movement cell advances 17 pixels horizontally or 12 vertically. */
        row = movement / 3U;
        /* KMC barrier: preserve the clip-mask and divide-by-three instruction order. */
        do {
            texture_t = row * 12 * 32;
        } while (0);
        column = movement % 3U;
        texture_s = (column * 17U * 1024U) >> 5;
        high = texture_origin_x(x + 10, texture_s);
        origin->second = high |
            (u16)(y * 4 < 0 ? texture_t - clipped_texture_offset(y) : texture_t);
        scale = g_display_list_cursor++;
        scale->first = 0xF1000000;
        scale->second = 0x04000400;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

/* Use palette D_802109F8 for icon 24 on the shared 64 by 16 image. */
void stage_map_draw_icon_24(s32 x, s32 y)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    stage_map_load_icon_texture(D_802109F8, D_802107D0, 64, 16, 2);
    stage_map_draw_icon(x, y, 24);
}

/* === Player item slots === */
/*
 * Draw item_count backgrounds, then overlay art only for nonzero item IDs in the same slots.
 * The caller passes the full capacity, including empty positions.
 */
static void func_00151C30(u16 squad_index, s32 item_count, s32 x, s32 y)
{
    s32 item_slot, left, top, column_x;
    s32 offset;
    s32 slots_to_draw;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    stage_map_load_icon_texture(D_80210AA8, D_80210A20, 16, 16, 2);
    slots_to_draw = item_count;
    for (item_slot = 0; item_slot < slots_to_draw; item_slot++) {
        /*
         * Five columns at 17 pixel intervals. The second row starts 19 pixels farther left
         * and 17 pixels lower.
         */
        column_x = (item_slot % 5) * 17;
        if (item_slot < 5) {
            offset = column_x + 8;
            left = x + offset;
        } else {
            offset = column_x - 11;
            left = x + offset;
        }

        if (item_slot < 5) {
            stage_map_draw_icon(left, y, 19);
        } else {
            stage_map_draw_icon(left, y + 17, 19);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    stage_map_load_palette_256((u32)D_801F3614);

    for (item_slot = 0; item_slot < slots_to_draw; item_slot++) {
        if (g_squad_records[squad_index].items[item_slot]) {
            s32 column_index = item_slot - (item_slot / 5) * 5;
            column_x = column_index * 16;
            column_x += column_index;
            if (item_slot < 5) {
                offset = column_x + 8;
                left = x + offset;
            } else {
                offset = column_x - 11;
                left = x + offset;
            }
            top = y;
            if (item_slot >= 5) {
                top = y + 17;
            }

            /*
             * The item image begins at 0x100 times the item ID plus another 0x100 bytes from
             * D_801F3614.
             */
            COMBAT_DRAW_PAIR(0xFD500000,
                (u32)(D_801F3614 + (g_squad_records[squad_index].items[item_slot] * 256 + 256)));
            COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5480400, 0);
            COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            stage_map_draw_icon(left, top, 27);
        }
    }
}
