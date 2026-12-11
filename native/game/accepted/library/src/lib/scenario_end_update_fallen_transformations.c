#include "game/army_records.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/class_sprite.h"
#include "game/map_unit.h"
#include "game/panel_constructor.h"
#include "game/scenario_1b_resources.h"
#include "game/scenario_1b_scene.h"
#include "game/sound_channel_services.h"
#include "game/unit_record_lookup.h"

extern u16 *D_800C4BDC, *D_801F0CA0;
extern SoundChannel D_800EB240;

void *resource_free(void *);
s32 rand(void);
void func_00052284(Panel *);
u8 equipment_get_rank(s32);
int stage_squad_get_movement_type(u8 *);
u8 stage_legion_get_movement_type(u8 *);

#define ANGEL_KNIGHT_MIN_INTELLIGENCE 60
#define ANGEL_KNIGHT_MIN_MENTALITY    61
#define ANGEL_KNIGHT_MIN_DEXTERITY    57
#define ANGEL_KNIGHT_MIN_ALIGNMENT    50
#define ANGEL_KNIGHT_ALIGNMENT_SPAN   51 /* Alignment 50..100 inclusive */
#define ANGEL_KNIGHT_LUCK_ROLL_MOD    400

#define ZOMBIE_ROLL_MOD       10
#define ZOMBIE_ROLL_THRESHOLD 3 /* 30% chance (0..2 out of 0..9) */

#define SFX_TRANSFORM_ANGEL_KNIGHT 0x2BE
#define SFX_TRANSFORM_ZOMBIE       0x2C8

#define TRANSFORM_PANEL_ALPHA_OPAQUE 255
#define TRANSFORM_FADE_HOLD_FRAMES   24
#define TRANSFORM_FADE_END_FRAME     88 /* 24 hold frames + 64 cross-fade frames */
#define TRANSFORM_FADE_ALPHA_STEP    4
#define TRANSFORM_PANEL_CLOSE_FRAMES 13

#define PLAYER_RECORD(i) g_player_character_records[(i)].record
#define CLASS_RECORD(i)  g_class_records[(i)]
/* Matches the 32-bit R4300 sllv bit-masking used in scenario_end_prepare_fallen_transformations. */
#define IS_MASTABA_PROTECTED(i) \
    (g_scenario_end_mastaba_protected_mask[(i) / 64] & (s32)(1U << ((i) % 64)))

static inline void reset_transformation_scan(void)
{
    g_scenario_end_active = 0;
    g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_IDLE;
    g_scenario_end_transform_checked_count = 0;
    g_scenario_end_transform_scan_index = 0;
    resource_free(g_scenario_end_class_flags);
}

/* Increments equipped_count for an Angel Knight default item already verified
 * to have spare stock in g_equipment_inventory. */
static inline void equip_existing_item(u16 item_id)
{
    if (item_id) {
        u16 index = inventory_find_equipment_index(item_id);
        if (index != EQUIPMENT_INVENTORY_NOT_FOUND) {
            g_equipment_inventory[index].equipped_count++;
            if (g_equipment_inventory[index].equipped_count >= EQUIPMENT_INVENTORY_STACK_LIMIT)
                g_equipment_inventory[index].equipped_count = EQUIPMENT_INVENTORY_MAX_STACK;
        }
    }
}

/* Unequips an item from the character; rank-0 (class default / non-stashable)
 * items are also removed from total_count. */
static inline void unequip_item(u16 item_id)
{
    if (item_id) {
        u16 index = inventory_find_equipment_index(item_id);
        g_equipment_inventory[index].equipped_count--;
        if (!equipment_get_rank(item_id))
            g_equipment_inventory[index].total_count--;
    }
}

/* Drives the scenario-end Angel Knight / Zombie fallen-unit transformation
 * state machine: scans fallen units, rolls eligibility, cross-fades the reveal
 * panel, and commits class, equipment, and squad/legion movement updates. */
void scenario_end_update_fallen_transformations(void)
{
    s32 member;
    u8 original_class, replacement_class, found, secondary_class;

    switch (g_scenario_end_transform_phase) {
    case SCENARIO_END_TRANSFORM_PHASE_SCAN:
        g_scenario_end_transform_is_angel_knight = 0;
        for (member = g_scenario_end_transform_scan_index + 1;
             member < PLAYER_CHARACTER_TABLE_COUNT; member++) {
            u8 primary_class = PLAYER_RECORD(member).primary_class_id;
            u8 base_class = PLAYER_RECORD(member).secondary_class_id;
            /* Bitwise & preserves KMC GCC's branchless sltiu/sltu/and evaluation. */
            if ((PLAYER_RECORD(member).hp == 0) & (primary_class != CLASS_ID_NONE)) {
                if (!(g_scenario_end_class_flags[primary_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE) ||
                    !(g_scenario_end_class_flags[base_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE))
                    continue;
                if (PLAYER_RECORD(member).gender) {
                    /* Female fallen characters roll for Angel Knight first, then Female Zombie. */
                    g_scenario_end_transform_scan_index = member;
                    if (!(PLAYER_RECORD(member).status_flags & CHARACTER_STATUS_SQUAD_LEADER)) {
                        if ((u8)scenario_end_has_spare_angel_knight_equipment() &&
                            PLAYER_RECORD(member).intelligence >= ANGEL_KNIGHT_MIN_INTELLIGENCE &&
                            PLAYER_RECORD(member).mentality >= ANGEL_KNIGHT_MIN_MENTALITY &&
                            PLAYER_RECORD(member).dexterity >= ANGEL_KNIGHT_MIN_DEXTERITY &&
                            (u32)(PLAYER_RECORD(member).alignment - ANGEL_KNIGHT_MIN_ALIGNMENT) <
                                ANGEL_KNIGHT_ALIGNMENT_SPAN) {
                            if (rand() % ANGEL_KNIGHT_LUCK_ROLL_MOD >= PLAYER_RECORD(member).luck) {
                                /* Redundant leader-flag test matches original KMC control flow. */
                                if (!(PLAYER_RECORD(member).status_flags & CHARACTER_STATUS_SQUAD_LEADER) &&
                                    rand() % ZOMBIE_ROLL_MOD < ZOMBIE_ROLL_THRESHOLD) {
                                    if (IS_MASTABA_PROTECTED(member))
                                        goto count_member;
                                    break;
                                }
                            } else {
                                g_scenario_end_transform_is_angel_knight = 1;
                                break;
                            }
                        } else {
                            if (!(PLAYER_RECORD(member).status_flags & CHARACTER_STATUS_SQUAD_LEADER) &&
                                rand() % ZOMBIE_ROLL_MOD < ZOMBIE_ROLL_THRESHOLD) {
                                if (IS_MASTABA_PROTECTED(member))
                                    goto count_member;
                                break;
                            }
                        }
                    }
                } else if (!(PLAYER_RECORD(member).status_flags & CHARACTER_STATUS_SQUAD_LEADER)) {
                    /* Male non-leader fallen characters roll only for Male Zombie. */
                    g_scenario_end_transform_scan_index = member;
                    if (rand() % ZOMBIE_ROLL_MOD < ZOMBIE_ROLL_THRESHOLD &&
                        !IS_MASTABA_PROTECTED(member))
                        break;
                }
            count_member:
                if (++g_scenario_end_transform_checked_count == g_scenario_end_transform_eligible_count) {
                    reset_transformation_scan();
                    return;
                }
            }
        }
        g_scenario_end_transform_portraits[0] =
            class_load_sprite(PLAYER_RECORD(member).primary_class_id, 0,
                              &g_scenario_end_transform_palettes[0]);
        if (g_scenario_end_transform_is_angel_knight) {
            g_scenario_end_transform_portraits[1] =
                class_load_sprite(CLASS_ID_ANGEL_KNIGHT, 0, &g_scenario_end_transform_palettes[1]);
            func_0003fb94(&D_800EB240, SFX_TRANSFORM_ANGEL_KNIGHT);
        } else {
            g_scenario_end_transform_portraits[1] =
                class_load_sprite(PLAYER_RECORD(member).gender + CLASS_ID_ZOMBIE_MALE, 0,
                                  &g_scenario_end_transform_palettes[1]);
            func_0003fb94(&D_800EB240, SFX_TRANSFORM_ZOMBIE);
        }
        g_scenario_end_transform_panel =
            func_00051eb0(0, 0, scenario_end_draw_transformation_panel,
                          156, 156, 164, 164, 68, 130, 252, 190);
        g_scenario_end_transform_panel->field22 = member;
        g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_CROSSFADE;
        g_scenario_end_transform_portrait_alpha = TRANSFORM_PANEL_ALPHA_OPAQUE;
        g_scenario_end_transform_timer = 0;
        break;

    case SCENARIO_END_TRANSFORM_PHASE_CROSSFADE:
        if (g_scenario_end_transform_timer >= TRANSFORM_FADE_HOLD_FRAMES) {
            if (g_scenario_end_transform_timer < TRANSFORM_FADE_END_FRAME)
                g_scenario_end_transform_portrait_alpha =
                    g_scenario_end_transform_portrait_alpha < TRANSFORM_FADE_ALPHA_STEP
                        ? 0
                        : g_scenario_end_transform_portrait_alpha - TRANSFORM_FADE_ALPHA_STEP;
            else
                g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_WAIT_INPUT;
        }
        g_scenario_end_transform_timer++;
        break;

    case SCENARIO_END_TRANSFORM_PHASE_WAIT_INPUT:
        /* Wait for confirm or cancel button press. */
        if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
            g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_CLOSE_PANEL;
            g_scenario_end_transform_timer = 0;
        }
        break;

    case SCENARIO_END_TRANSFORM_PHASE_CLOSE_PANEL:
        func_00052284(g_scenario_end_transform_panel);
        g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_COMMIT;
        break;

    case SCENARIO_END_TRANSFORM_PHASE_COMMIT:
        if (g_scenario_end_transform_timer >= TRANSFORM_PANEL_CLOSE_FRAMES) {
            original_class = PLAYER_RECORD(g_scenario_end_transform_scan_index).primary_class_id;
            secondary_class = PLAYER_RECORD(g_scenario_end_transform_scan_index).secondary_class_id;
            replacement_class = g_scenario_end_transform_is_angel_knight
                ? CLASS_ID_ANGEL_KNIGHT
                : PLAYER_RECORD(g_scenario_end_transform_scan_index).gender + CLASS_ID_ZOMBIE_MALE;
            if ((g_scenario_end_class_flags[original_class - 1] & CLASS_FLAG_TRANSFORM_REPLACE_PRIMARY) &&
                (g_scenario_end_class_flags[secondary_class - 1] & CLASS_FLAG_TRANSFORM_REPLACE_PRIMARY))
                PLAYER_RECORD(g_scenario_end_transform_scan_index).primary_class_id = replacement_class;
            PLAYER_RECORD(g_scenario_end_transform_scan_index).secondary_class_id = replacement_class;
            PLAYER_RECORD(g_scenario_end_transform_scan_index).hp =
                PLAYER_RECORD(g_scenario_end_transform_scan_index).max_hp;

            if (g_scenario_end_transform_is_angel_knight) {
                equip_existing_item(CLASS_RECORD(replacement_class).default_equipment_slot_0);
                equip_existing_item(CLASS_RECORD(replacement_class).default_equipment_slot_1);
                equip_existing_item(CLASS_RECORD(replacement_class).default_equipment_slot_2);
                equip_existing_item(CLASS_RECORD(replacement_class).default_equipment_slot_3);
            } else {
                inventory_add_and_equip_equipment(CLASS_RECORD(replacement_class).default_equipment_slot_0);
                inventory_add_and_equip_equipment(CLASS_RECORD(replacement_class).default_equipment_slot_1);
                inventory_add_and_equip_equipment(CLASS_RECORD(replacement_class).default_equipment_slot_2);
                inventory_add_and_equip_equipment(CLASS_RECORD(replacement_class).default_equipment_slot_3);
            }
            unequip_item(CLASS_RECORD(original_class).default_equipment_slot_0);
            unequip_item(CLASS_RECORD(original_class).default_equipment_slot_1);
            unequip_item(CLASS_RECORD(original_class).default_equipment_slot_2);
            unequip_item(CLASS_RECORD(original_class).default_equipment_slot_3);
            unequip_item(PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_0);
            unequip_item(PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_1);
            unequip_item(PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_2);
            unequip_item(PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_3);

            PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_0 = 0;
            PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_1 = 0;
            PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_2 = 0;
            PLAYER_RECORD(g_scenario_end_transform_scan_index).equipment_slot_3 = 0;

            /* Locate the character's squad to refresh squad and legion movement types. */
            {
                u8 *begin, *cursor, *limit;
                member = 0;
                found = 0;
                begin = g_squad_records[0].members;
                do {
                    cursor = begin;
                    limit = begin + SQUAD_MEMBER_SLOT_COUNT;
                    do {
                        if (g_scenario_end_transform_scan_index == *cursor) {
                            found = 1;
                            goto unit_search_done;
                        }
                        cursor++;
                    } while ((s32)cursor < (s32)limit);
                    member++;
                    begin += sizeof(SquadRecord);
                } while (member < SQUAD_RECORD_COUNT);
            }
        unit_search_done:
            if (found) {
                u8 move_type = stage_squad_get_movement_type((u8 *)&g_squad_records[member]);
                MapUnit *map_unit;
                g_squad_records[member].field_18 = move_type;
                map_unit = g_map_unit_ptrs[member];
                map_unit->unit_kind = move_type;
                if (map_unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
                    LegionRecord *legion = &g_legion_records[func_0012E968(map_unit)];
                    legion->move_type = stage_legion_get_movement_type((u8 *)legion);
                }
            }
            if (++g_scenario_end_transform_checked_count == g_scenario_end_transform_eligible_count)
                reset_transformation_scan();
            else
                g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_SCAN;
            resource_free(g_scenario_end_transform_portraits[0]);
            resource_free(g_scenario_end_transform_portraits[1]);
        } else
            g_scenario_end_transform_timer++;
        break;
    }
}
