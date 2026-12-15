/*
 * Class change preview for the member at workspace +0x18B.
 * ClassChangeMenu starts at the workspace base. The pointer at +0x80
 * addresses eight bytes per class, six stat minima and two alignment
 * bounds. The chart writes a shortfall mask at +0x7C and bounds at
 * +0x7D and +0x7E. Its vertex buffer pointer lives at +0x1ED0.
 *
 * Tune the radii and small gap adjustment here for readability. For
 * eligibility, follow the same row into army_org_can_change_class.
 * That check also covers class masks, gear and purchases. Targets 0x22
 * and 0x23 additionally require event_flag_test(3) and field_36 == 99.
 */
#include "game/army_org.h"
#include "game/boot_euler_matrix.h"
#include "game/character_equipment.h"
#include "game/character_record.h"
#include "game/combat_draw.h"

typedef struct ClassChangeMenu {
    u8 reserved_000[0x7C];
    u8 changes;
    u8 lower;
    u8 upper;
    u8 reserved_07F;
    u8 *previews;
    u8 reserved_084[0x18B - 0x84];
    u8 member;
    u8 reserved_18C[0x5E8 - 0x18C];
    s16 selected_class;
    s16 list_cursor;
    u8 current_class;
    u8 reserved_5ED[0x60C - 0x5ED];
    s8 can_accept;
    u8 reserved_60D[0x1BF6 - 0x60D];
    s16 field_1BF6;
    u8 reserved_1BF8[2];
    s16 field_1BFA;
    u16 class_count;
    u16 equipment_slots[4];
    u8 reserved_1C06[0x1C0E - 0x1C06];
    u16 class_list[(0x1DEC - 0x1C0E) / sizeof(u16)];
    u8 reserved_1DEC[0x1ED0 - 0x1DEC];
    CombatDrawVertex *radial_vertices;
} ClassChangeMenu;

u8 class_get_unit_size(int primary_class_id, int secondary_class_id);
extern int __builtin_abs(int);
extern const u8 D_801EF3B8[];
s32 army_org_get_class_change_family(s32);
void army_org_build_class_change_list(void);
void army_org_count_class_change_availability(void);
void army_org_prepare_member_sprite_preview(u16);

#define CLASS_CHANGE_MENU ((ClassChangeMenu *)g_army_org_workspace)

/* === Chart geometry === */
/* Return the distance above low, bounded by the width of the interval. */
static inline s32 radial_clamp(s32 raw, s32 low, s32 high)
{
    s32 value = raw - low;
    s32 range = high - low;

    if (value < 0) {
        value = 0;
    } else if (value > range) {
        value = range;
    }
    return value;
}

/* Keep the preview at least as high as the current stat on this axis. */
static inline s32 higher_stat(s32 value, s32 base)
{
    return value < base ? base : value;
}

/* KMC keeps the chart loop's byte stride when both coordinates use this offset. */
static inline CombatDrawVertex *axis_vertices(s32 offset)
{
    return (CombatDrawVertex *)(offset + (u32)CLASS_CHANGE_MENU->radial_vertices);
}

/* Write one corner relative to the center, truncating each coordinate before narrowing. */
static inline void plot_corner(s32 offset, s32 corner, CombatDrawVertex *vertices,
                               float angle, float radius, float center_y, float center_x)
{
    vertices[corner].x = (s16)(s32)(center_x - func_00020bf0(angle) * radius);
    vertices = axis_vertices(offset);
    vertices[corner].y = (s16)(s32)(sinf(angle) * radius + center_y);
}

/*
 * Each case reads a raw character field and the matching requirement byte.
 * A missing minimum (0xFF) or an ID outside the preview range uses the base.
 * After clipping, a positive gap of 1 through 15 adds 16 to the proposed
 * value, capped at maximum. For example, 80 against 85 plots 80 and 101.
 * The shortfall bit still compares the original 80 against 85.
 */
#define PLOT_STAT(index, field)                                                        \
    case index: {                                                                      \
        u8 proposed;                                                                   \
        s32 available;                                                                 \
        base_value = radial_clamp(character->field, minimum, maximum);                 \
        base_radius = (float)base_value / range * outer_radius;                        \
        proposed = preview[index];                                                     \
        available = proposed != 255;                                                   \
        available &= can_preview;                                                      \
        if (available) {                                                               \
            preview_value = radial_clamp(proposed, minimum, maximum);                  \
        } else {                                                                       \
            preview_value = base_value;                                                \
        }                                                                              \
        preview_value = higher_stat(preview_value, base_value);                        \
        if (base_value < preview_value && __builtin_abs(preview_value - base_value) < 16) { \
            preview_value = radial_clamp(preview_value + 16, minimum, maximum);        \
        }                                                                              \
        scaled_radius = (float)preview_value / range * preview_radius;                 \
        if (can_preview && preview[index] != missing && character->field < preview[index]) { \
            changes |= 1 << (index);                                                   \
        }                                                                              \
        break;                                                                         \
    }

/* === Requirements and alignment === */
/*
 * Use the low byte of class_index to plot six axes for the selected member.
 * Bits 0 through 5 follow the PLOT_STAT order. Either failed alignment
 * bound sets bit 6. The chart leaves the character and class records intact.
 */
void army_org_build_class_requirement_chart(s32 class_index)
{
    struct {
        s32 base[6];
        s32 preview[6];
    } stats;
    float angle, base_angle, range, degrees, scaled_radius, base_radius;
    s32 can_preview, missing;
    s32 preview_value, base_value, vertex_offset, maximum, minimum;
    s8 changes;
    u32 selected, axis;
    u8 lower;
    s32 upper;
    CharacterRecord *character;
    u8 *preview;
    ClassChangeMenu *menu, *active_menu;
    float center_y = 69.0f;
    float outer_radius = 24.0f;
    float preview_radius = 24.5f;
    float center_x = 100.0f;

    menu = CLASS_CHANGE_MENU;
    changes = 0;
    axis = 0;
    /* Only IDs below 0x51 enable stat comparisons. The row address is formed for every ID. */
    selected = class_index & 0xFF;
    can_preview = selected < 81;
    missing = 255;
    vertex_offset = 0;
    preview = menu->previews + selected * 8;
    character = &g_player_character_records[menu->member].record;

    do {
        /* Six 60 degree steps start at 90 degrees around (100, 69). */
        degrees = (float)(s32)axis * 60.0f + 90.0f;
        base_angle = (float)((double)(degrees / 180.0f) * 3.141592);
        plot_corner(vertex_offset, 1, axis_vertices(vertex_offset),
                    base_angle, outer_radius, center_y, center_x);

        /* The current class pair picks the scale, even while inspecting another class. */
        if (class_get_unit_size(character->primary_class_id, character->secondary_class_id) == 2) {
            minimum = 0;
            maximum = 135;
        } else {
            minimum = 0;
            maximum = 185;
        }
        scaled_radius = outer_radius;
        base_radius = scaled_radius;
        preview_value = 100;
        range = (float)(maximum - minimum);
        base_value = 100;
        switch (axis) {
        PLOT_STAT(0, strength)
        PLOT_STAT(1, vitality)
        PLOT_STAT(2, intelligence)
        PLOT_STAT(3, mentality)
        PLOT_STAT(4, agility)
        PLOT_STAT(5, dexterity)
        }
        stats.base[axis] = base_value;
        stats.preview[axis] = preview_value;
        angle = (float)((double)(degrees / 180.0f) * 3.141592);
        /*
         * Vertices 1 through 6 trace the outer edge. The next two rings start at
         * 8 and 15 and scale the clipped fractions by 24.0 and 24.5 respectively.
         */
        plot_corner(vertex_offset, 8, axis_vertices(vertex_offset),
                    angle, base_radius, center_y, center_x);
        plot_corner(vertex_offset, 15, axis_vertices(vertex_offset),
                    angle, scaled_radius, center_y, center_x);

        /*
         * Each 0xFF bound keeps its display default. Test the workspace class
         * here, but take both inclusive bounds from the argument's row. The two
         * IDs can differ while restoring a previous selection.
         */
        CLASS_CHANGE_MENU->lower = 0;
        CLASS_CHANGE_MENU->upper = 100;
        active_menu = CLASS_CHANGE_MENU;
        if ((u16)active_menu->selected_class < 81) {
            lower = preview[6];
            if (lower != missing) {
                active_menu->lower = lower;
                if (character->alignment < preview[6]) {
                    changes |= 0x40;
                }
            }
            upper = preview[7];
            if (upper != missing) {
                CLASS_CHANGE_MENU->upper = upper;
                if (character->alignment > preview[7]) {
                    changes |= 0x40;
                }
            }
        }
        axis++;
        CLASS_CHANGE_MENU->changes = changes;
        vertex_offset += sizeof(CombatDrawVertex);
    } while ((s32)axis < 6);

    /* Collapse an unchanged corner only when both neighbors also agree, wrapping at axis zero. */
    for (axis = 0; (s32)axis < 6; axis++) {
        if (stats.base[axis] == stats.preview[axis]) {
            s32 next = ((s32)axis + 1) % 6;
            s32 prev = axis ? ((s32)axis - 1) % 6 : 5;

            if (stats.base[next] == stats.preview[next] && stats.base[prev] == stats.preview[prev]) {
                CLASS_CHANGE_MENU->radial_vertices[axis + 15].x = 100;
                CLASS_CHANGE_MENU->radial_vertices[axis + 15].y = 69;
            }
        }
    }
}

/* === Class list and selection restore === */
/*
 * Rebuild class-change screen state for the current actor.
 * An invalid member index resets the result list, equipment preview slots, and UI state.
 * Otherwise, resolve the active class, rebuild class lists, locate the selected entry,
 * populate the four equipment slots, and update acceptance state.
 */
void func_000d0150(u8 keep_previous) {
    u8 member;
    u8 primary_class;
    u8 fallback_class;
    u8 mapped_class;
    u8 prev_class;
    u8 selected_class;
    s32 i;
    s32 status;

    member = CLASS_CHANGE_MENU->member;
    /*
     * A zero or out of range member gets one placeholder. This path clears
     * the counts at +0x1BF6 and +0x1BFA but leaves +0x1BF8 untouched.
     */
    if ((member == 0) | (member >= PLAYER_CHARACTER_TABLE_COUNT)) {
        ClassChangeMenu *menu = CLASS_CHANGE_MENU;
        menu->current_class = 0;
        menu->selected_class = 0;
        CLASS_CHANGE_MENU->list_cursor = 0;
        CLASS_CHANGE_MENU->class_list[0] = 0;
        CLASS_CHANGE_MENU->class_count = 1;
        for (i = 3; i >= 0; i--) {
            CLASS_CHANGE_MENU->equipment_slots[i] = 0;
        }
        CLASS_CHANGE_MENU->can_accept = 0;
        CLASS_CHANGE_MENU->field_1BFA = 0;
        CLASS_CHANGE_MENU->field_1BF6 = 0;
        return;
    }

    prev_class = 0;
    if (keep_previous) {
        prev_class = (u8)CLASS_CHANGE_MENU->selected_class;
    }

    /*
     * Use the nonzero mapping in D_801EF3B8 only when the primary row's
     * related class byte (stride 0x48) matches the secondary class.
     */
    primary_class = g_player_character_records[member].record.primary_class_id;
    mapped_class = D_801EF3B8[primary_class];
    fallback_class = g_player_character_records[member].record.secondary_class_id;

    if (mapped_class == 0) {
        selected_class = fallback_class;
    } else if (g_class_records[primary_class].related_class_id == fallback_class) {
        selected_class = mapped_class;
    } else {
        selected_class = fallback_class;
    }

    {
        ClassChangeMenu *menu = CLASS_CHANGE_MENU;
        menu->current_class = selected_class;
        menu->selected_class = selected_class;
    }

    /*
     * keep_previous changes the local chart and search target first. The
     * list, roster counts and family test still see the current class in
     * selected_class at +0x5E8 until the final store.
     */
    if (keep_previous) {
        selected_class = prev_class;
    }

    army_org_build_class_requirement_chart(selected_class);
    army_org_prepare_member_sprite_preview(member);
    /*
     * The list builder marks the current class and unavailable choices
     * with 0x80. It filters by unlocked classes and family, with extra
     * IDs 0x26 and 0x2B for family 1 and 0x26 for family 2. A zero family
     * produces only the disabled current class.
     */
    army_org_build_class_change_list();
    /*
     * Let C count members already in this class and Q count qualifying
     * members in other classes. The three totals at +0x1BF6 are C, C plus
     * Q limited by the free stock of each nonzero default, and C + Q.
     */
    army_org_count_class_change_availability();

    /* Ignore the disabled bit (0x80) when restoring the cursor. A miss leaves it at row zero. */
    CLASS_CHANGE_MENU->list_cursor = 0;
    for (i = 0; i < CLASS_CHANGE_MENU->class_count; i++) {
        if (selected_class == (CLASS_CHANGE_MENU->class_list[i] & 0x7F)) {
            CLASS_CHANGE_MENU->list_cursor = i;
            break;
        }
    }

    /* Read effective slots 1 through 4 into the halfwords at +0x1BFE. */
    for (i = 0; i < 4; i++) {
        u16 equip = army_org_get_character_equipment(0, member, (u8)(i + 1));
        /* KMC adds the slot stride before the field displacement. */
        u8 *workspace = g_army_org_workspace;
        s32 offset = i * sizeof(u16);
        *(u16 *)(workspace + offset + ARMY_ORG_OFFSETOF(ClassChangeMenu, equipment_slots)) = equip;
    }

    /* Only families 1, 2 and 5 set can_accept. Individual choices can still be disabled. */
    status = army_org_get_class_change_family((u8)CLASS_CHANGE_MENU->selected_class);
    CLASS_CHANGE_MENU->can_accept = (((u32)((status - 1) & 0xFFFF) < 2U) | ((status & 0xFFFF) == 5));
    CLASS_CHANGE_MENU->selected_class = selected_class;
}
