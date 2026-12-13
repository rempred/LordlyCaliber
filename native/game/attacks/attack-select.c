#include "battle-state.h"
/* Adapted from accepted func_0022EF50.c, SHA256 63f8e3a0205e8969cf4a296466fd9856c2c1ccda779c0dc0be8d93c338cb0dfb.
 * The original source remains unchanged. */

s32 class_get_row_attack_id(s32, s32, s32);
u8 attack_resolve_effective_category(u8 *, s32, s32, s32, u8, u16, u16, u16, u16);
s32 battle_attack_id_to_effect_id(u8);
u16 battle_actor_find_weapon(void *);
void *battle_roster_lookup_actor(u32);
u8 battle_formation_row_to_rank(s32);
int lc_behavior(int);
int lc_attack_template_choice(int, int);
int lc_attack_resolved_kind(int);
extern u8 g_battle_selection_cycle;
void lc_attack_select(BattleRosterRecord *actor) {
    u8 selected_code;
    s32 score_5d;
    s32 initial_code;
    void *other_record;
    s32 score_49;
    s32 score_39;
    s32 score_41;
    s32 score_51;
    s32 kind_range;
    s32 kind;
    s8 selected_kind;
    u32 table_index;
    u8 initial_selection;
    u8 special_selection;
    u8 chosen_code;
    u8 table_code;
    initial_selection = class_get_row_attack_id(
        actor->primary_class_id.bytes.low, actor->secondary_class_id.bytes.low,
        battle_formation_row_to_rank(actor->formation_row) & 0xFF);
    selected_code = initial_selection;
    kind = attack_get_category(initial_selection & 0xFF);
    if (actor->secondary_class_id.word == 0xA4) {
        special_selection = class_get_row_attack_id(actor->primary_class_id.bytes.low, 0xA4U,
                                                    (g_battle_selection_cycle % 3) & 0xFF);
        selected_code = special_selection;
        kind = attack_get_category(special_selection & 0xFF);
    }
    kind_range = kind - 3;
    if ((((u32)(kind_range & 0xFF) < 2U) | ((kind & 0xFF) == 5)) == 0) {
        goto unchanged;
    }
    initial_code = selected_code;
    if ((u32)(lc_behavior(initial_code) - 0x31) < 2U) {
        actor->action_kind = 3;
        other_record = battle_roster_lookup_actor(battle_select_rear_row_first_target_index(actor));
        selected_code = lc_attack_template_choice(initial_code, 0x39);
        if (other_record != 0) {
            actor->action_id = lc_attack_template_choice(initial_code, 0x39);
            actor->action_kind = lc_attack_resolved_kind(actor->action_id);
            score_39 = battle_resolve_single_attack_amount(actor, other_record, 0, 0, 2);
            actor->action_id = lc_attack_template_choice(initial_code, 0x41);
            actor->action_kind = lc_attack_resolved_kind(actor->action_id);
            score_41 = battle_resolve_single_attack_amount(actor, other_record, 0, 0, 2);
            actor->action_id = lc_attack_template_choice(initial_code, 0x49);
            actor->action_kind = lc_attack_resolved_kind(actor->action_id);
            score_49 = battle_resolve_single_attack_amount(actor, other_record, 0, 0, 2);
            actor->action_id = lc_attack_template_choice(initial_code, 0x51);
            actor->action_kind = lc_attack_resolved_kind(actor->action_id);
            score_51 = battle_resolve_single_attack_amount(actor, other_record, 0, 0, 2);
            actor->action_id = lc_attack_template_choice(initial_code, 0x5D);
            actor->action_kind = lc_attack_resolved_kind(actor->action_id);
            score_5d = battle_resolve_single_attack_amount(actor, other_record, 0, 0, 2);
            if ((score_39 >= score_41) & (score_39 >= score_49)) {
                if ((score_39 >= score_51) & (score_39 >= score_5d)) {
                    selected_code = lc_attack_template_choice(initial_code, 0x39);
                    goto selected;
                }
            }
            if ((score_41 >= score_49) & (score_41 >= score_51)) {
                if (score_41 >= score_5d) {
                    chosen_code = lc_attack_template_choice(initial_code, 0x41);
                    goto chosen;
                }
            }
            if ((score_49 >= score_51) & (score_49 >= score_5d)) {
                chosen_code = lc_attack_template_choice(initial_code, 0x49);
            } else if (score_51 >= score_5d) {
                /* Publishing directly in these final two arms preserves the
                 * retail branch. Joining them through chosen_code lets the
                 * pinned compiler replace it with arithmetic selection. */
                selected_code = lc_attack_template_choice(initial_code, 0x51);
                goto selected;
            } else {
                selected_code = lc_attack_template_choice(initial_code, 0x5D);
                goto selected;
            }
        chosen:
            selected_code = chosen_code;
        }
    } else {
        initial_code &= 0xFF;
        if (lc_behavior(initial_code) == 0x91) {
            table_index = equipment_get_element(battle_actor_find_weapon(actor) & 0xFFFF) & 0xFF;
            switch (table_index) {
            case 1:
                table_code = 0x93;
                break;
            case 2:
                table_code = 0x94;
                break;
            case 3:
                table_code = 0x95;
                break;
            case 4:
                table_code = 0x96;
                break;
            case 5:
                table_code = 0x97;
                break;
            case 6:
                table_code = 0x98;
                break;
            default:
            case 0:
                table_code = 0x92;
                break;
            }
            selected_code = lc_attack_template_choice(initial_code, table_code);
            selected_kind = 4;
        } else {
            selected_kind = attack_resolve_effective_category(
                &selected_code, actor->primary_class_id.bytes.low,
                actor->secondary_class_id.bytes.low, initial_code, (s32)actor->element,
                (s32)actor->equipment_slot_0, (s32)actor->equipment_slot_1,
                (s32)actor->equipment_slot_2, (s32)actor->equipment_slot_3);
        }
        actor->action_kind = selected_kind;
    }
selected:
    actor->action_kind = lc_attack_resolved_kind(selected_code);
    actor->action_id = (s32)selected_code;
    /* Retail reloads this byte at the common publication tail. The local
     * volatile read preserves that observed load instead of reusing its value. */
    attack_timing(actor)->effect_id =
        (s32)(battle_attack_id_to_effect_id(*(volatile u8 *)&selected_code) & 0xFF);
    return;
unchanged:
    actor->action_kind = kind;
    kind_range = selected_code;
    attack_timing(actor)->effect_id = -1;
    actor->action_id = kind_range;
    return;
}
