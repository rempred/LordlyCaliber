/*
 * Squad member inspection on the stage map
 *
 * D_8021B470 pairs five panel pointers with the member IDs copied from SquadRecord.
 * The selected squad is cached in D_8021B573. D_8021B572 controls which values the
 * player can see. A slide changes panel order and the highlighted formation position
 * without rearranging the squad.
 *
 * Edit visibility in func_00188CDC and check the corresponding help selector in
 * func_0018BAB4. For preview balance, follow get_fatigue_scale and the row selection
 * in stage_map_draw_squad_member_panel. The displayed values and attack count are
 * computed here without writing back to the roster.
 */

#include "game/army_records.h"
#include "game/character_display_members.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/class_sprite.h"
#include "game/combat_draw_commands.h"
#include "game/dialog134.h"
#include "game/display_list_cursor.h"
#include "game/loader_2447a0_texture.h"
#include "game/map_unit.h"
#include "game/ovl09_draw.h"
#include "game/panel_constructor.h"
#include "game/scenario_188b60.h"
#include "game/scenario_loader_draw.h"
#include "game/unit_record_lookup.h"

/* === Panel data and input state === */

typedef struct {
    u8 field00;
    u8 field01;
    u8 field02[10];
} DescriptionEntry;

typedef struct InputRecord { u8 bytes[16]; } InputRecord;

/* The maximum at 0x80190F82 is shared by the player soldiers. */
typedef union {
    u16 entries[157];
    struct { u16 maximum; s16 values[156]; } pool;
} ScenarioPoolView;

u8 D_8021B524;
u16 *D_8021B540[5];
/* Requested slot, slide in progress, input delay, direction and current slot. */
u8 D_8021B56C;
u8 D_8021B56D;
u8 D_8021B56E;
u8 D_8021B56F;
u8 D_8021B570;
/* Member count becomes a blink counter after setup. Detail and squad follow. */
u8 D_8021B571;
u8 D_8021B572;
u8 D_8021B573;

extern s32 D_801F3658;
extern s32 D_801F3618;
extern s32 D_801ED5B0;
extern s32 D_801F0B94;
extern s32 D_801F0B98;
extern void *D_80214E80;
/* The five member bytes follow the five pointers at D_8021B470. */
extern u8 D_8021B484[5];
extern u8 D_8021B489;
extern s32 D_8021B520;
/* These HP and status views accept the original soldier ID, starting at 100. */
extern u16 g_player_soldier_hp_table[];
extern u16 D_8019532C[];
extern u8 D_80191010[];
extern u8 D_80195480[];
extern u8 D_8018F481;
extern void *D_8021B480[];
extern void *D_8021B538[];
extern void *D_8021B568[];
extern const InputRecord g_battle_action_table[];
extern ScenarioPoolView D_80190F82;
extern u16 D_801953F2;
extern u16 D_801F36BC;
extern CombatDrawCommand D_801EB1D0[];
extern u8 D_801F36A0;
extern s32 D_801F401C;
extern u8 D_80213EA4[];
extern u8 D_801E8564[];
extern u8 D_80210D80[];
extern u8 D_80210AF8[];
extern u8 D_802113D8[];
extern u8 D_802110B0[];
extern u8 D_80211508[];
extern u8 D_80211400[];
extern u8 D_801EC740[];
extern u8 D_801EC760[];
extern u8 D_8021B4A6;
extern u8 D_8021B4A5;
extern u8 D_8019EE40;
extern u8 D_801EACC0;
extern u8 D_80210219;
extern u8 D_801F365D;
extern u8 D_801F0FE1;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_80197AE6;
extern u8 D_80213EA5[][12];
extern s32 D_801F0DE0;
extern s32 D_801F0DE8;
extern void *D_8018F500;
extern void *D_8018F504;
extern void *D_8018F508;
extern u16 *D_801F0CA0;
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;

void *func_00001330(u32 bytes);
void *resource_load_decompressed(u32 key);
s32 func_80186210(s32 flag);
Panel *D_8017C29C(Panel *, s16 x1, s16 y1, s16 x2, s16 y2);
void D_8017C384(struct Panel *);
void *func_000016C4(void *ptr);
u8 class_get_item_capacity(s32, s32);
u8 class_get_leadership(s32, s32);
const u8 * class_get_name(s32, s32);
s32 class_get_row_attack_id(s32, s32, s32);
char * attack_get_name(s32);
s32 attack_get_category(s32);
u8 attack_resolve_effective_category(u8 *, s32, s32, s32, u8, u16, u16, u16, u16);
Panel * func_00055308(void);
/* The assembly stat readers consume the low byte of the member index word. */
u16 stage_map_calc_preview_physical_defense(u8 pool, s32 member_index);
u16 stage_map_calc_preview_magic_defense(u8 pool, s32 member_index);
u16 stage_map_calc_preview_dexterity_attack_power(u8, u8, u8);
u16 stage_map_calc_preview_physical_attack_power(u8, u8, u8);
u16 stage_map_calc_preview_magic_attack_power(u8, u8, u8);
void stage_map_load_alternate_digit_sheet(void);
void stage_map_draw_hp_pair(s32, s32, u16, u16);
void stage_map_draw_hp_labels(s32, s32);
void stage_map_draw_element_icon(s32, s32, s32);
void stage_map_draw_leadership_icon(s32, s32, u8);
void stage_map_draw_alignment_gauge(s32, s32, u8);
void stage_map_draw_alignment_marker(s32, s32, u8);
void stage_map_draw_equipped_character_stats(s32, s32, u8, s32);
void stage_map_draw_action_category_icon(s32, s32, u8);
void stage_map_draw_attack_count(s32, s32, s32);
void stage_map_draw_character_help_cursor(u8);
void func_00052284(Panel *panel);
s32 map_unit_get_command_menu_mode(void *unit);
s32 stage_is_id_3f_to_42(void);
void func_0015DF10(u32 sound);
void stage_map_init_character_help_cursor(void);
void stage_map_update_character_help_cursor(u8 index);
void stage_map_free_character_help_texture(void);
void *resource_free(void *pointer);

static void func_0018B9CC(u16 *p);
static void func_0018BA40(u16 *p);

/* === Panel creation and switching === */

/* Pass pixel edges to DRAW_STRIP in quarter pixels, with the supplied S and T. */
void stage_map_draw_member_texture_rect(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t) {
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    DRAW_STRIP(x0 * 4, y0 * 4, x1 * 4, y1 * 4, s, t);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * D_8021B489 selects setup or motion. Each occupied slot gets a panel, all five get
 * writable palettes and D_8021B56E delays ordinary input. A pending slide changes the
 * panel links before the active slot changes.
 */
/* Initialize character panels or advance the active member's panel transition. */
static void func_00188CDC(void)
{
    s32 palette_index;
    s32 slot;
    s32 scenario_layout_flag;

    if (D_8021B56E != 0) {
        D_8021B56E--;
    }
    palette_index = 4;
    if (D_8021B489 != 0) {
        Panel **panel_slot;
        s32 coordinate, left, right;

        u8 layout_bit = g_map_unit_ptrs[D_8021B573]->flags;
        u32 active_index = D_8021B570;
        u32 requested_index = D_8021B56C;

        layout_bit &= 8;
        scenario_layout_flag = layout_bit == 0;
        if (active_index == requested_index) {
            return;
        }
        /* Reserve one call to start the slide and block further selection changes. */
        if (D_8021B56D == 0) {
            D_8021B56D = 1;
            D_8021B520 = 0;
            D_8021B524 = 0;
            return;
        }
        /*
         * Direction zero moves the requested panel to the left. The other direction
         * moves the current panel to the right. Both return along the same path.
         */
        if (D_8021B56F == 0) {
            if (D_8021B524 == 0) {
                D_8021B520 = D_8021B520 + 0x1E;
            } else {
                D_8021B520 = D_8021B520 - 0x1E;
            }
            panel_slot = &D_8021B470.panels[D_8021B56C];
            if (scenario_layout_flag == 0 && D_8021B573 < 30) {
                coordinate = 0x24 - D_8021B520;
            } else {
                coordinate = 0x3D - D_8021B520;
            }
            left = (s16)coordinate;
            if (scenario_layout_flag == 0 && D_8021B573 < 30) {
                coordinate = 0x11C - D_8021B520;
            } else {
                coordinate = 0x103 - D_8021B520;
            }
            right = (s16)coordinate;
            D_8017C29C(*panel_slot, left, 0x18, right,
                       scenario_layout_flag == 0 && D_8021B573 < 30 ? 0x66 : 0x5F);
        } else {
            if (D_8021B524 == 0) {
                D_8021B520 = D_8021B520 + 0x1E;
            } else {
                D_8021B520 = D_8021B520 - 0x1E;
            }
            panel_slot = &D_8021B470.panels[D_8021B570];
            if (scenario_layout_flag == 0 && D_8021B573 < 30) {
                coordinate = D_8021B520 + 0x24;
            } else {
                coordinate = D_8021B520 + 0x3D;
            }
            left = (s16)coordinate;
            if (scenario_layout_flag == 0 && D_8021B573 < 30) {
                coordinate = D_8021B520 + 0x11C;
            } else {
                coordinate = D_8021B520 + 0x103;
            }
            right = (s16)coordinate;
            D_8017C29C(*panel_slot, left, 0x18, right,
                       scenario_layout_flag == 0 && D_8021B573 < 30 ? 0x66 : 0x5F);
        }

        /*
         * At 240 pixels, update the formation highlight and reorder the panel links.
         * Eight steps of 30 reach this point and eight more return to exactly zero.
         */
        if (D_8021B524 == 0) {
            if (D_8021B520 >= 0xF0) {
                s32 target_index = D_8021B56C;
                s32 position_or_scan_index;
                /* Bind the table here to retain the position-address schedule. */
                Panel **panel_table = D_8021B470.panels;
                Panel **current_slot, **target_slot;
                Panel *current, *target, *previous_current, *next, *previous;

                position_or_scan_index = g_squad_records[D_8021B573].positions[target_index];
                current_slot = &panel_table[D_8021B570];
                current = *current_slot;
                target_slot = &panel_table[target_index];
                target = *target_slot;
                previous_current = current->link00;
                D_801ED5B0 = position_or_scan_index;
                next = current->link04;
                /*
                 * When the target immediately precedes the current panel, move the
                 * current panel before the whole run of member panels.
                 */
                if (previous_current == target) {
                    Panel **search_table;
                    Panel **scan;
                    Panel *scan_predecessor;
                    Panel **following_slot;

                    slot = target_index;
                    search_table = panel_table;

                    /*
                     * Follow link00 until the predecessor is outside the five panel
                     * slots.
                     */
                    do {
                        scan_predecessor = search_table[slot]->link00;
                        for (position_or_scan_index = 0, scan = search_table; position_or_scan_index < 5; position_or_scan_index++, scan++) {
                            if (scan_predecessor == *scan) {
                                break;
                            }
                        }
                        if (position_or_scan_index == 5) {
                            break;
                        }
                        slot = position_or_scan_index;
                    } while (1);
                    following_slot = (Panel **)(slot * sizeof(Panel *) + (u32)search_table);
                    previous = (*following_slot)->link00;
                    previous->link04 = search_table[D_8021B570];
                    search_table[D_8021B570]->link00 = previous;
                    search_table[D_8021B570]->link04 = *following_slot;
                    (*following_slot)->link00 = search_table[D_8021B570];
                    search_table[D_8021B56C]->link04 = next;
                    if (next != 0) {
                        next->link00 = search_table[D_8021B56C];
                    }
                } else {
                    /*
                     * Otherwise detach the target and splice it just after the current
                     * panel.
                     */
                    previous = target->link00;
                    previous->link04 = target->link04;
                    {
                        Panel *reloaded_target = *target_slot;
                        previous = reloaded_target->link04;
                        previous->link00 = reloaded_target->link00;
                    }
                    (*current_slot)->link04 = *target_slot;
                    (*target_slot)->link00 = *current_slot;
                    (*target_slot)->link04 = next;
                    if (next != 0) {
                        next->link00 = *target_slot;
                    }
                }
                D_8021B524 = 1;
            }
        } else if (D_8021B520 == 0) {
            D_8021B524 = 0;
            D_8021B520 = 0;
            D_8021B56D = 0;
            /*
             * Commit the new active slot only after the panel has returned to its
             * origin.
             */
            D_8021B570 = D_8021B56C;
        }
    } else {
        u32 palette_entry_address;
        u16 **sprite_pixels;
        void **sprite_resource;
        u16 **sprite_pixel_table;
        void **sprite_resource_table;
        s32 squad_word;
        u32 squad_flags;
        u8 start_position;
        u32 member_count;
        void *display_resource;

        D_8021B571 = 0;
        /* Reserve 0x200 bytes per palette, including slots with no sprite. */
        /* The final advance on exit is address arithmetic, with no access. */
        palette_entry_address = (u32)&D_8021B558[4];
        do {
            *(u16 **)palette_entry_address = func_00001330(0x200);
            palette_index--;
            palette_entry_address -= sizeof(u16 *);
        } while (palette_index >= 0);
        squad_word = D_801F3658;
        squad_flags = g_map_unit_ptrs[(u8)squad_word]->flags;
        D_8021B573 = squad_word;
        /*
         * Sample detail visibility once. Player flag 8 always reveals it. Other units
         * need the low clash mark or stage bit 0x1C.
         */
        if ((squad_flags & 8) == 0) {
            scenario_layout_flag = 1;
            if (squad_flags & 0x01000000) {
                D_8021B572 = 1;
            } else {
                D_8021B572 = 0;
            }
            if (func_80186210(0x1C) != 0) {
                D_8021B572 = 1;
            }
        } else {
            scenario_layout_flag = 0;
            D_8021B572 = 1;
        }
        /* Invariant table bases let the compiler reduce both indexed cursors. */
        sprite_pixel_table = D_8021B540;
        sprite_resource_table = D_8021B528;

        /* Create in descending slot order, leaving a null pointer for each vacancy. */
        for (slot = 4; slot >= 0; slot--) {
            u32 member;

            sprite_pixels = &sprite_pixel_table[slot];
            sprite_resource = &sprite_resource_table[slot];

            D_8021B484[slot] = g_squad_records[D_8021B573].members[slot];
            if (D_8021B484[slot] != 0) {
                Panel *member_panel;
                u8 class_id, variant;
                u32 member_index;
                u32 status;

                D_8021B571++;
                /*
                 * Only a player flagged squad below 30 uses the wide panel and player
                 * sprite records. The draw callback selects its pool by squad index
                 * alone.
                 */
                if (scenario_layout_flag == 0 && D_8021B573 < 30) {
                    member_panel = func_8017BFB0(0, 0, stage_map_draw_squad_member_panel, 0x24, 0x18,
                                                 0x28, 0x1C, 0x24, 0x18, 0x11C, 0x66);
                } else {
                    member_panel = func_8017BFB0(0, 0, stage_map_draw_squad_member_panel, 0x3D, 0x18,
                                                 0x41, 0x1C, 0x3D, 0x18, 0x103, 0x5F);
                }
                D_8021B470.panels[slot] = member_panel;
                member = D_8021B484[slot];
                /*
                 * Soldiers borrow the primary class of record zero. The unit flag
                 * chooses palette variant 0 for player and 1 otherwise.
                 */
                /* Keep the original selector paths separate through loop allocation. */
                if (member >= 100) {
                    if (scenario_layout_flag == 0) {
                        variant = 0;
                        if (D_8021B573 < 30) {
                            class_id = g_player_character_records[0].record.primary_class_id;
                            *sprite_resource = func_8016FBE0(class_id, variant, sprite_pixels);
                            goto copy_sprite_palette;
                        } else {
                            class_id = g_scenario_character_records[0].primary_class_id;
                            *sprite_resource = func_8016FBE0(class_id, variant, sprite_pixels);
                            goto copy_sprite_palette;
                        }
                    } else {
                        class_id = g_scenario_character_records[0].primary_class_id;
                        variant = 1;
                        *sprite_resource = func_8016FBE0(class_id, variant, sprite_pixels);
                        goto copy_sprite_palette;
                    }
                } else if (scenario_layout_flag == 0) {
                    variant = 0;
                    if (D_8021B573 < 30) {
                        class_id = g_player_character_records[member].record.primary_class_id;
                        *sprite_resource = func_8016FBE0(class_id, variant, sprite_pixels);
                        goto copy_sprite_palette;
                    } else {
                        class_id = g_scenario_character_records[member].primary_class_id;
                    }
                    *sprite_resource = func_8016FBE0(class_id, variant, sprite_pixels);
                    goto copy_sprite_palette;
                } else {
                    u32 record_offset_words;

                    /*
                     * A revealed character in slot zero of squad 30 on stage 0x26 uses
                     * sprite class 0x54 and variant 0. This leaves the stored class
                     * pair alone.
                     */
                    if (D_8018F481 == 0x26 && ((D_8021B573 == 30) & (slot == 0))) {
                        variant = 0;
                        if (D_8021B572 != 0) {
                            class_id = 0x54;
                            goto load_sprite;
                        }
                        /* A scenario character occupies 13 words (0x34 bytes). */
                        record_offset_words = member * 13;
                    } else {
                        record_offset_words = D_8021B484[slot] * 13;
                    }
                    class_id = ((const CharacterRecord *)((const u8 *)g_scenario_character_records
                                + record_offset_words * 4))->primary_class_id;
                    variant = 1;
                }
load_sprite:
                *sprite_resource = func_8016FBE0(class_id, variant, sprite_pixels);
copy_sprite_palette:
                /*
                 * Change only the local palette. Zero HP dims it and skips the
                 * petrification test. Otherwise status bit 0x04 selects grayscale.
                 */
                stage_map_copy_member_palette(*sprite_pixels, D_8021B558[slot]);
                if (scenario_layout_flag == 0 && D_8021B573 < 30) {
                    member_index = D_8021B484[slot];
                    if (member_index >= 100) {
                        if (g_player_soldier_hp_table[member_index] == 0) {
                            func_0018BA40(D_8021B558[slot]);
                            continue;
                        }
                        status = D_80191010[member_index] & 4;
                    } else {
                        if (g_player_character_records[member_index].record.hp == 0) {
                            func_0018BA40(D_8021B558[slot]);
                            continue;
                        }
                        status = g_player_character_records[member_index].record.status_flags & 4;
                    }
                    if (status != 0) {
                        func_0018B9CC(D_8021B558[slot]);
                    }
                    continue;
                } else {
                    member_index = D_8021B484[slot];
                    if (member_index >= 100) {
                        if (D_8019532C[member_index] == 0) {
                            func_0018BA40(D_8021B558[slot]);
                            continue;
                        }
                        status = D_80195480[member_index] & 4;
                    } else {
                        if (g_scenario_character_records[member_index].hp == 0) {
                            func_0018BA40(D_8021B558[slot]);
                            continue;
                        }
                        status = g_scenario_character_records[member_index].status_flags & 4;
                    }
                }
                if (status != 0) {
                    func_0018B9CC(D_8021B558[slot]);
                }
            } else {
                D_8021B470.panels[slot] = 0;
            }
        }

        /*
         * The shared image and display origin serve the whole squad. Start with member
         * zero and defer normal input for 15 calls to this helper.
         */
        display_resource = resource_load_decompressed(0x01DC2D10);
        squad_word = D_8021B573;
        D_8021B489 = 1;
        D_80214E80 = display_resource;
        D_801F0B94 = 0x74;
        D_801F0B98 = 0x79;
        D_8021B56C = 0;
        D_8021B570 = 0;
        D_801F3618 = squad_word;
        start_position = g_squad_records[squad_word].positions[0];
        member_count = D_8021B571;
        D_8021B56D = 0;
        D_8021B56E = 0xF;
        D_801ED5B0 = start_position;
        /* Only a squad with at least two occupied slots blinks the two indicators. */
        if (member_count >= 2) {
            D_8021B571 = 1;
        } else {
            D_8021B571 = 0;
        }
    }
}

/*
 * Close occupied panels and clear the displayed squad. D_8021B480 points at the last
 * of the five panel entries, so i - 4 walks back to the first.
 */
void stage_map_close_squad_member_panels(void) {
    s32 i;
    D_8021B489 = 0;
    for (i = 4; i >= 0; i--) {
        if (D_8021B484[i] != 0) {
            D_8017C384(D_8021B480[i - 4]);
        }
    }
    D_801F3618 = -1;
}

/*
 * Release sprites for occupied slots, all five palettes and the shared image. The two
 * indexed bases here also start at the last slot.
 */
void stage_map_free_squad_member_panel_resources(void) {
    s32 i;
    for (i = 4; i >= 0; i--) {
        if (D_8021B484[i] != 0) {
            func_000016C4(D_8021B538[i - 4]);
        }
        func_000016C4(D_8021B568[i - 4]);
    }
    func_000016C4(D_80214E80);
}

/* === Member details and attack previews === */

/*
 * Return the display multiplier for member index in the player (0) or scenario pool.
 * Soldiers and fatigue below 70 use 1.0. Fatigue 70 through 79 uses 0.8, 80 through 89
 * uses 0.75 and 90 or more uses 0.5. The bar has its own 0.7 threshold.
 */
static inline float get_fatigue_scale(u8 index, u8 pool)
{
    const CharacterRecord *record;
    u32 fatigue;

    if (pool == 0) {
        record = &g_player_character_records[index].record;
    } else {
        record = &g_scenario_character_records[(u8)index];
    }
    if ((u32)index >= 100U || ((fatigue = record->fatigue) < 70U)) {
        return 1.0f;
    }
    if (fatigue < 80U) {
        return 0.8f;
    }
    if (fatigue < 90U) {
        return 0.75f;
    }
    return 0.5f;
}

/*
 * The slot parameter selects a panel page. Match the panel pointer to recover the
 * squad member slot. Publish the member, detail flags and resolved row action for
 * help. Hidden details still resolve an action and draw its background.
 */
/* Draw the selected squad member in its character display panel. */
void stage_map_draw_squad_member_panel(Panel *panel, s32 slot)
{
    u8 action_id;
    s32 panel_slot;
    s32 position_state;
    s32 squad_member_slot;
    s32 secondary_class;
    u8 leader_class_is_21;
    float stat_multiplier;
    float position_multiplier;
    s32 icon_fade;
    Panel **panel_cursor;
    s32 clip_left, clip_fade;
    s32 notice_counter_visible;
    s32 notice_x, notice_right;
    s32 action_position_value;
    s32 position_bonus;
    s32 class_icon_id;
    s32 fatigue_bar_height;
    void *squad;
    u16 second_stat;
    s32 army_detail_left;
    s32 army_detail_top;
    u32 icon_palette_base;
    u32 icon_palette_address;
    s32 action_kind;
    s32 army_detail_bottom;
    u16 first_stat;
    s32 stat_member;
    s32 record_pool;
    s32 panel_x;
    s32 panel_y;
    u32 texture_data_word;
    s32 fallback_index;
    u32 scenario_index;
    s32 decoded_action_kind;
    s32 scissor_top;
    s32 description_member;
    u8 description_pool_flags;
    s32 description_pool_index;
    s32 scissor_right;
    s32 scissor_bottom;
    s32 position_frame_left;
    s32 texture_origin_s_word;
    s32 action_icon_x;
    s32 position_stat_x;
    s32 position_value_x;
    s32 fatigue_frame_left;
    s32 fatigue_fill_left;
    s32 scissor_right_word;
    s32 notice_mark_left;
    u8 description_selector;
    s32 detail_x;
    s32 level_x;
    s32 hp_x;
    s32 hp_label_x;
    s32 first_stat_frame_left;
    s32 second_stat_frame_left;
    s32 first_stat_pool;
    s32 first_stat_x;
    s32 second_stat_x;
    s32 position_frame_top;
    s32 action_icon_y;
    s32 position_stat_y;
    s32 position_value_y;
    s32 action_label_x;
    s32 texture_edge_y;
    s32 alignment_icon_y;
    s32 fatigue_frame_top;
    s32 class_icon_y;
    s32 notice_top;
    s32 notice_mark_top;
    s32 element_icon_y;
    s32 status_alignment_y;
    s32 hp_y;
    s32 name_x;
    s32 class_name_x;
    s32 first_stat_frame_top;
    s32 second_stat_frame_top;
    s32 first_stat_y;
    s32 second_stat_y;
    s32 position_frame_right;
    s32 action_label_y;
    s32 fatigue_frame_right;
    s32 bar_y;
    s32 fatigue_fill_right;
    s32 notice_mark_right;
    s32 detail_right;
    s32 detail_y;
    s32 level_y;
    s32 name_y;
    s32 class_name_y;
    s32 first_stat_frame_right;
    s32 second_stat_frame_right;
    s32 position_frame_bottom;
    s32 texture_end_y;
    s32 texture_edge_end_y;
    s32 fatigue_frame_bottom;
    s32 fatigue_fill_bottom;
    s32 notice_bottom;
    s32 notice_mark_bottom;
    s32 first_stat_frame_bottom;
    s32 second_stat_frame_bottom;
    s32 position_stat;
    s32 position_kind;
    s32 fatigue_tile_offset;
    s32 stat_pool_byte;
    s32 member_index;
    s32 panel_index;
    s32 texture_y;
    s32 texture_x, texture_end_x, texture_edge_x;
    u32 texture_command_word;
    s32 icon_fade_color;
    u32 rectangle_word;
    s32 lower_edge_x;
    s32 lower_edge_y;
    u32 texture_work;
    char *action_label;
    s32 fatigue_fill_start;
    s32 scissor_end_word;
    const u8 *display_label;
    u32 rectangle_work;
    u32 lower_edge_word;
    s32 texture_origin_x;
    s32 texture_origin_y;
    u32 scissor_work;
    u16 current_hp;
    u16 maximum_hp;
    u32 notice_counter;
    s32 notice_counter_running;
    s32 show_notice;
    u8 army_action;
    u8 scenario_action;
    u8 description_counter;
    u8 squad_index;
    u8 description_flags;
    u8 icon_alignment;
    u8 icon_element;
    u8 status_alignment;
    u8 displayed_level;
    u8 primary_class;
    u8 fatigue_percent;
    u8 fatigue_for_height;
    s32 leader_class;
    CombatDrawCommand *fade_commands;
    void *fade_panel;
    CombatDrawCommand *fade_color_cursor, *fade_color_command;
    CombatDrawCommand *icon_bank_commands;
    CombatDrawCommand *rectangle_start;
    CombatDrawCommand *texture_command;
    CombatDrawCommand *stat_texture;
    CombatDrawCommand *indexed_texture;
    CombatDrawCommand *fatigue_texture;
    CombatDrawCommand *scissor_packet;
    CombatDrawCommand *initial_cursor;
    CombatDrawCommand *texture_commands;
    CombatDrawCommand *position_texture;
    CombatDrawCommand *rectangle_command;
    CombatDrawCommand *clipped_rectangle_tail;
    CombatDrawCommand *extended_draw_sync;
    CombatDrawCommand *scissor_command;
    CombatDrawCommand *description_draw_sync;
    CombatDrawCommand *description_draw_packet;
    CombatDrawCommand *indicator_packet;

    panel_slot = slot;
    position_state = 0;
    squad_member_slot = 0;
    member_index = 0;
    leader_class_is_21 = 0;
    /* Each page alpha is a halfword starting at panel offset +0x18. */
    fade_panel = (void *)((u32)slot * 2 + (u32)panel);
    if (PANEL_ALPHA(fade_panel, 0) != 0) {
        s32 fade;

        panel_x = panel->field2C;
        panel_y = panel->field30;
        initial_cursor = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        initial_cursor->first = 0xE7000000;
        initial_cursor->second = 0;
        fade = PANEL_ALPHA(fade_panel, 0);
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(initial_cursor + 1);
        func_000523b4(fade);
        panel_index = 0;
        panel_cursor = D_8021B470.panels;
        do {
            if (panel == *panel_cursor) {
                goto member_found;
            }
            panel_index++;
            panel_cursor++;
        } while (panel_index < 5);

load_squad:
        squad_index = D_8021B573;
        /*
         * Squads below 30 use the 0x38 byte player rows, the rest use 0x34 byte rows.
         */
        record_pool = squad_index >= 30U;
        squad = g_map_unit_ptrs[squad_index];
        if (record_pool == 0) {
            goto check_first_pool;
        }
        /*
         * Both pool paths check slot zero for a character ID from 1 to 99, nonzero HP
         * and no petrification before testing secondary class 0x21.
         */
        if (func_0012DA10(squad) == 0 || func_0012DA9C(squad) != 0) {
            goto select_record;
        }
        leader_class = g_scenario_character_records[g_squad_records[D_8021B573].members[0]].secondary_class_id;
        goto check_leader_class;

member_found:
        member_index = D_8021B470.member_indices[panel_index];
        squad_member_slot = panel_index;
        position_state = g_squad_records[D_8021B573].positions[panel_index];
        goto load_squad;

check_first_pool:
        if (func_0012DA10(squad) == 0 || func_0012DA9C(squad) != 0) {
            goto select_record;
        }
        leader_class = g_player_character_records[g_squad_records[D_8021B573].members[0]].record.secondary_class_id;

check_leader_class:
        if (leader_class == 0x21) {
            leader_class_is_21 = 1;
        }

select_record:
        /*
         * Soldiers use the class pair (1, 1) here for queries including the count.
         * Their row attack ID will come from character record zero instead.
         */
        if (member_index >= 100) {
            secondary_class = 1;
            primary_class = 1;
        } else if (record_pool == 0) {
            primary_class = g_player_character_records[member_index].record.primary_class_id;
            secondary_class = (s32) g_player_character_records[member_index].record.secondary_class_id;
        } else {
            primary_class = g_scenario_character_records[member_index].primary_class_id;
            secondary_class = (s32) g_scenario_character_records[member_index].secondary_class_id;
        }
        /*
         * Help reads the member ID plus bits 0x01 for scenario, 0x02 for details and
         * 0x04 for nonzero class leadership.
         */
        D_801F401C = member_index;
        D_801F36A0 = record_pool | (D_8021B572 * 2);
        if (class_get_leadership(primary_class, secondary_class) & 0xFF) {
            D_801F36A0 = (u8) (D_801F36A0 | 4);
        }
        /*
         * Alignment, leadership, element and level are drawn for characters even when
         * the HP numbers are hidden.
         */
        if (member_index < 100) {
            s32 icon_x;
            s32 class_icon_x;
            s32 element_icon_x;
            s32 status_alignment_x;

            icon_x = panel_x + 0x20;

            if (record_pool == 0) {
                alignment_icon_y = panel_y + 0xC;
            } else {
                alignment_icon_y = panel_y + 2;
            }
            if (record_pool == 0) {
                icon_alignment = g_player_character_records[member_index].record.alignment;
            } else {
                icon_alignment = g_scenario_character_records[member_index].alignment;
            }
            stage_map_draw_alignment_gauge(icon_x, alignment_icon_y, icon_alignment);
            class_icon_id = class_get_leadership(primary_class, secondary_class) & 0xFF;
            class_icon_x = panel_x + 5;
            if (record_pool == 0) {
                class_icon_y = panel_y + 0xC;
            } else {
                class_icon_y = panel_y + 2;
            }
            stage_map_draw_leadership_icon(class_icon_x, class_icon_y, class_icon_id);
            element_icon_x = panel_x + 0x10;
            if (record_pool == 0) {
                element_icon_y = panel_y + 0xC;
            } else {
                element_icon_y = panel_y + 2;
            }
            if (record_pool == 0) {
                icon_element = g_player_character_records[member_index].record.element;
            } else {
                icon_element = g_scenario_character_records[member_index].element;
            }
            stage_map_draw_element_icon(element_icon_x, element_icon_y, icon_element);
            stage_map_load_digit_sheet();
            status_alignment_x = panel_x + 0x20;
            if (record_pool == 0) {
                status_alignment_y = panel_y + 0xC;
            } else {
                status_alignment_y = panel_y + 2;
            }
            if (record_pool == 0) {
                status_alignment = g_player_character_records[member_index].record.alignment;
            } else {
                status_alignment = g_scenario_character_records[member_index].alignment;
            }
            stage_map_draw_alignment_marker(status_alignment_x, status_alignment_y, status_alignment);
            detail_x = panel_x + 0x50;
            if (record_pool != 0) {
                goto draw_detail_right;
            }
            {
                if (member_index != 0) {
                    army_detail_left = panel_x + 5;
                    goto draw_army_rows;
                }
                army_detail_left = panel_x + 5;
draw_army_rows:
                army_detail_top = panel_y + 2;
                army_detail_bottom = panel_y + 9;
                stage_map_draw_member_texture_rect(army_detail_left, army_detail_top, panel_x + 0x14, army_detail_bottom, 0x18, 0x1B);
                /*
                 * Only player character records have field_34 and the experience byte
                 * at +0x35. Capacity comes from the class pair.
                 */
                stage_map_draw_signed_digits(panel_x + 0x16, army_detail_top, g_player_character_records[member_index].field_34, 2);
                stage_map_draw_member_texture_rect(panel_x + 0x5C, army_detail_top, panel_x + 0x6D, army_detail_bottom, 0x23, 8);
                stage_map_draw_signed_digits(panel_x + 0x70, army_detail_top, g_player_character_records[member_index].experience, 0);
                stage_map_draw_signed_digits(panel_x + 0x90, army_detail_top,
                    class_get_item_capacity(g_player_character_records[member_index].record.primary_class_id,
                                            g_player_character_records[member_index].record.secondary_class_id) & 0xFF, 1);
            }
            detail_x = panel_x + 0x50;
            if (record_pool == 0) {
                detail_x = panel_x + 0x39;
            }
draw_detail_right:
            detail_y = panel_y + 2;
            if (record_pool == 0) {
                detail_right = panel_x + 0x47;
            } else {
                detail_right = panel_x + 0x5E;
            }
            stage_map_draw_member_texture_rect(detail_x, detail_y, detail_right, panel_y + 9, 0x14, 8);
            level_x = panel_x + 0x5F;
            if (record_pool == 0) {
                level_x = panel_x + 0x48;
            }
            level_y = panel_y + 2;
            if (record_pool == 0) {
                displayed_level = g_player_character_records[member_index].record.level;
            } else {
                displayed_level = g_scenario_character_records[member_index].level;
            }
            stage_map_draw_signed_digits(level_x, level_y, displayed_level, 2);
            if (D_8021B572 == 1) {
                hp_x = panel_x + 0xA6;
                if (record_pool != 0) {
                    hp_x = panel_x + 0x7B;
                }
                hp_y = panel_y + 2;
                if (record_pool == 0) {
                    current_hp = g_player_character_records[member_index].record.hp;
                } else {
                    current_hp = g_scenario_character_records[member_index].hp;
                }
                if (record_pool == 0) {
                    maximum_hp = g_player_character_records[member_index].record.max_hp;
                } else {
                    maximum_hp = g_scenario_character_records[member_index].max_hp;
                }
                goto draw_hp;
            }
            goto draw_hp_label;
        }
        /*
         * The player soldier row shows capacity 1. A soldier has individual current HP
         * but shares the maximum for its pool.
         */
        stage_map_load_digit_sheet();
        if (record_pool == 0) {
            stage_map_draw_signed_digits(panel_x + 0x90, panel_y + 2, 1U, 1);
        }
        if (D_8021B572 == 1) {
            hp_x = panel_x + 0xA6;
            if (record_pool != 0) {
                hp_x = panel_x + 0x7B;
            }
            hp_y = panel_y + 2;
            if (record_pool == 0) {
                current_hp = g_player_soldier_hp_table[member_index];
            } else {
                current_hp = D_8019532C[member_index];
            }
            if (record_pool == 0) {
                maximum_hp = D_80190F82.pool.maximum;
            } else {
                maximum_hp = D_801953F2;
            }
draw_hp:
            stage_map_draw_hp_pair(hp_x, hp_y, current_hp, maximum_hp);
            if (record_pool != 0) {
                goto select_member_display_name;
            }
            goto upload_class_indicator;
        } else {
draw_hp_label:
            /* With details hidden, draw just the HP labels in place of both numbers. */
            hp_label_x = panel_x + 0xA6;
            if (record_pool != 0) {
                hp_label_x = panel_x + 0x7B;
            }
            stage_map_draw_hp_labels(hp_label_x, panel_y + 2);
        }
        if (record_pool != 0) {
            goto select_member_display_name;
        }
upload_class_indicator:
        {
            void *texture_destination = D_801F36C0 + 0x2E0;
            void *texture_source = D_801F0B90 + 0x27A8;

            indicator_packet = (CombatDrawCommand *)gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(indicator_packet + 1);
            indicator_packet[0].first = 0xE7000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(indicator_packet + 2);
            indicator_packet[0].second = 0;
            indicator_packet[1].first = 0xD7000002;
            indicator_packet[1].second = 0x80008000;
            stage_map_load_icon_texture(texture_destination, texture_source, 0x10, 8, 2);
            stage_map_draw_icon(panel_x + 0x86, panel_y + 1, 0x47);
            if (record_pool == 0) {
                /* Convert the class movement type to a zero based icon index. */
                stage_map_draw_movement_type((class_get_movement_type(primary_class, secondary_class) - 1) & 0xFF, panel_x + 0xCF, panel_y + 0x3E);
            }
        }
select_member_display_name:
        if (member_index >= 100) {
            display_label = &D_8021B470.fallback_label_start;
        } else if (record_pool == 0) {
            display_label = g_player_character_records[member_index].record.name;
        } else {
            /*
             * This name substitution checks primary class 0x9C in any slot. The stage
             * 0x26 sprite exception above checks slot zero and requires visible
             * details.
             */
            if (D_8018F481 == 0x26 && ((D_8021B573 == 30) & (primary_class == 0x9C)) && D_8021B572 == 0) {
                display_label = D_801E8564;
            } else {
                display_label = g_scenario_character_records[member_index].name;
            }
        }
        name_x = panel_x + 0x34;
        if (record_pool == 0) {
            name_x = panel_x + 0x37;
        }
        name_y = panel_y + 0x14;
        if (record_pool == 0) {
            name_y = panel_y + 0xC;
        }
        func_0004ef34((void *)display_label, name_x, name_y);
        /* Soldiers use separate fallback strings for the member and class labels. */
        if (member_index >= 0x64) {
            display_label = &D_8021B470.fallback_class_label_start;
        } else {
            display_label = class_get_name(primary_class, secondary_class);
        }
        class_name_x = panel_x + 0x34;
        if (record_pool == 0) {
            class_name_x = panel_x + 0x94;
        }
        class_name_y = panel_y + 0x24;
        if (record_pool == 0) {
            class_name_y = panel_y + 0xC;
        }
        func_0004ef34((void *)display_label, class_name_x, class_name_y);
        /* === Defense previews === */

        texture_commands = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 1);
        texture_commands[0].first = 0xE7000000;
        texture_commands[0].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 2);
        texture_commands[1].first = 0xE3001001;
        texture_commands[1].second = 0x8000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 3);
        texture_commands[2].first = 0xFD100000;
        texture_commands[2].second = (u32)D_80210D80;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 4);
        texture_commands[3].first = 0xE8000000;
        texture_commands[3].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 5);
        texture_commands[4].first = 0xF5000100;
        texture_commands[4].second = 0x07000000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 6);
        texture_commands[5].first = 0xE6000000;
        texture_commands[5].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 7);
        texture_commands[6].first = 0xF0000000;
        texture_commands[6].second = 0x0703C000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 8);
        texture_commands[7].first = 0xE7000000;
        texture_commands[7].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 9);
        texture_commands[8].first = 0xD7000002;
        texture_commands[8].second = 0x80008000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 10);
        texture_commands[9].first = 0xFD500000;
        texture_commands[9].second = (u32)D_80210AF8;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 11);
        texture_commands[10].first = 0xF5500000;
        texture_commands[10].second = 0x07000000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 12);
        texture_commands[11].first = 0xE6000000;
        texture_commands[11].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 13);
        texture_commands[12].first = 0xF3000000;
        texture_commands[12].second = 0x0713F400;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 14);
        texture_commands[13].first = 0xE7000000;
        texture_commands[13].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 15);
        texture_commands[14].first = 0xF5400400;
        texture_commands[14].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_commands + 16);
        texture_commands[15].first = 0xF2000000;
        texture_commands[15].second = 0x7C09C;
        if (record_pool == 0) {
            first_stat_frame_left = panel_x + 0x68;
        } else {
            first_stat_frame_left = panel_x + 0x9F;
        }
        first_stat_frame_top = panel_y + 0xB;
        if (record_pool == 0) {
            first_stat_frame_top = panel_y + 0x38;
        }
        first_stat_frame_right = panel_x + 0xBE;
        if (record_pool == 0) {
            first_stat_frame_right = panel_x + 0x87;
        }
        first_stat_frame_bottom = panel_y + 0x1E;
        if (record_pool == 0) {
            first_stat_frame_bottom = panel_y + 0x4B;
        }
        stage_map_draw_member_texture_rect(first_stat_frame_left, first_stat_frame_top, first_stat_frame_right, first_stat_frame_bottom, 0, 0);
        second_stat_frame_left = panel_x + 0x9F;
        if (record_pool == 0) {
            second_stat_frame_left = panel_x + 0x8B;
        }
        second_stat_frame_top = panel_y + 0x1E;
        if (record_pool == 0) {
            second_stat_frame_top = panel_y + 0x37;
        }
        second_stat_frame_right = panel_x + 0xBE;
        if (record_pool == 0) {
            second_stat_frame_right = panel_x + 0xAA;
        }
        second_stat_frame_bottom = panel_y + 0x31;
        if (record_pool == 0) {
            second_stat_frame_bottom = panel_y + 0x4A;
        }
        stage_map_draw_member_texture_rect(second_stat_frame_left, second_stat_frame_top, second_stat_frame_right, second_stat_frame_bottom, 0, 0x14);
        /*
         * Both frames remain visible. Draw values only with details enabled and use
         * the alternate digits for any fatigue penalty.
         */
        if (D_8021B572 == 1) {
            stat_multiplier = get_fatigue_scale(member_index, record_pool);
            /* Stage the index in each mode so KMC retains the byte mask at their join. */
            if (stat_multiplier == 1.0f) {
                stat_pool_byte = record_pool & 0xFF;
                stage_map_load_digit_sheet();
                first_stat_pool = stat_pool_byte;
                stat_member = member_index & 0xFF;
            } else {
                stat_pool_byte = record_pool & 0xFF;
                stage_map_load_alternate_digit_sheet();
                first_stat_pool = stat_pool_byte;
                stat_member = member_index & 0xFF;
            }
            /*
             * The physical preview uses VIT and STR, the magic preview MEN and INT.
             * Both helpers include the secondary class physical resistance. Multiply
             * their u16 results by the fatigue scale, truncate and cap each at 999.
             */
            first_stat = stage_map_calc_preview_physical_defense(first_stat_pool, stat_member);
            second_stat = stage_map_calc_preview_magic_defense(stat_pool_byte, stat_member);
            first_stat = (u32)(stat_multiplier * (float)first_stat);
            second_stat = (u32)(stat_multiplier * (float)second_stat);
            if (first_stat >= 1000) {
                first_stat = 999;
            }
            if (second_stat >= 1000) {
                second_stat = 999;
            }
            first_stat_x = panel_x + 0xAB;
            if (record_pool == 0) {
                first_stat_x = panel_x + 0x74;
            }
            first_stat_y = panel_y + 0x12;
            if (record_pool == 0) {
                first_stat_y = panel_y + 0x3F;
            }
            stage_map_draw_signed_digits(first_stat_x, first_stat_y, first_stat, -3);
            second_stat_x = panel_x + 0xAB;
            if (record_pool == 0) {
                second_stat_x = panel_x + 0x97;
            }
            second_stat_y = panel_y + 0x25;
            if (record_pool == 0) {
                second_stat_y = panel_y + 0x3F;
            }
            stage_map_draw_signed_digits(second_stat_x, second_stat_y, second_stat, -3);
        }
        stage_map_load_digit_sheet();
        if (record_pool == 0) {
            /*
             * The separate player stat list includes equipment without this fatigue
             * scale.
             */
            stage_map_draw_equipped_character_stats(panel_x + 0x34, panel_y + 0x1D, 0, member_index);
        }
        /* === Formation row and effective action === */

        position_texture = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 1);
        position_texture[0].first = 0xE7000000;
        position_texture[0].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 2);
        position_texture[1].first = 0xE3001001;
        position_texture[1].second = 0x8000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 3);
        position_texture[2].first = 0xFD100000;
        position_texture[2].second = (u32)D_802113D8;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 4);
        position_texture[3].first = 0xE8000000;
        position_texture[3].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 5);
        position_texture[4].first = 0xF5000100;
        position_texture[4].second = 0x07000000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 6);
        position_texture[5].first = 0xE6000000;
        position_texture[5].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 7);
        position_texture[6].first = 0xF0000000;
        position_texture[6].second = 0x0703C000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 8);
        position_texture[7].first = 0xE7000000;
        position_texture[7].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 9);
        position_texture[8].first = 0xD7000002;
        position_texture[8].second = 0x80008000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 10);
        position_texture[9].first = 0xFD500000;
        position_texture[9].second = (u32)D_802110B0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 11);
        position_texture[10].first = 0xF5500000;
        position_texture[10].second = 0x07018060;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 12);
        position_texture[11].first = 0xE6000000;
        position_texture[11].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 13);
        position_texture[12].first = 0xF3000000;
        position_texture[12].second = 0x0718F400;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 14);
        position_texture[13].first = 0xE7000000;
        position_texture[13].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 15);
        texture_command_word = 0xF5400400;
        position_texture[14].first = texture_command_word;
        position_texture[14].second = 0x18060;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_texture + 16);
        position_texture[15].first = 0xF2000000;
        texture_data_word = 0x7C0C4;
        position_texture[15].second = texture_data_word;
        /*
         * Formation positions 0 to 2 use rear row 2, 3 to 5 use middle row 1 and 6 or
         * higher use front row 0. panel_index now selects the row texture.
         */
        if (position_state < 3) {
            panel_index = 0x21;
            position_kind = 2;
        } else if (position_state < 6) {
            panel_index = 0x11;
            position_kind = 1;
        } else {
            panel_index = 0;
            position_kind = 0;
        }
        position_frame_left = panel_x + 0x31;
        if (record_pool == 0) {
            position_frame_left = panel_x + 0x63;
        }
        position_frame_top = panel_y + 0x33;
        if (record_pool == 0) {
            position_frame_top = panel_y + 0x1B;
        }
        position_frame_right = panel_x + 0x48;
        if (record_pool == 0) {
            position_frame_right = panel_x + 0x7A;
        }
        position_frame_bottom = panel_y + 0x43;
        if (record_pool == 0) {
            position_frame_bottom = panel_y + 0x2B;
        }
        stage_map_draw_member_texture_rect(position_frame_left, position_frame_top, position_frame_right, position_frame_bottom, 0, panel_index);
        /* The mask keeps IDs below 100 and maps all soldier IDs to record zero. */
        fallback_index = member_index & (0 - (member_index < 0x64));
        /* Keep separate index lifetimes through CSE. The 52-byte scale drops
         * the top two bits from the 32-bit address calculation. */
        scenario_index = (u32)fallback_index & ((1u << 30) - 1);
        /*
         * Both pools start with the class row ID. A related primary class may supply
         * it, with 0xFF falling back to the secondary row. Resolution can rewrite
         * action_id using the element and four equipment slots.
         */
        if (record_pool == 0) {
            army_action = class_get_row_attack_id(
                g_player_character_records[fallback_index].record.primary_class_id,
                g_player_character_records[fallback_index].record.secondary_class_id, position_kind);
            action_id = army_action;
            attack_resolve_effective_category(&action_id,
                g_player_character_records[fallback_index].record.primary_class_id,
                g_player_character_records[fallback_index].record.secondary_class_id,
                army_action & 0xFF, g_player_character_records[fallback_index].record.element,
                g_player_character_records[fallback_index].record.equipment_slot_0,
                g_player_character_records[fallback_index].record.equipment_slot_1,
                g_player_character_records[fallback_index].record.equipment_slot_2,
                g_player_character_records[fallback_index].record.equipment_slot_3);
        } else {
            scenario_action = class_get_row_attack_id(
                g_scenario_character_records[scenario_index].primary_class_id,
                g_scenario_character_records[scenario_index].secondary_class_id, position_kind);
            action_id = scenario_action;
            attack_resolve_effective_category(&action_id,
                g_scenario_character_records[scenario_index].primary_class_id,
                g_scenario_character_records[scenario_index].secondary_class_id,
                scenario_action & 0xFF, g_scenario_character_records[scenario_index].element,
                g_scenario_character_records[scenario_index].equipment_slot_0,
                g_scenario_character_records[scenario_index].equipment_slot_1,
                g_scenario_character_records[scenario_index].equipment_slot_2,
                g_scenario_character_records[scenario_index].equipment_slot_3);
        }
        /*
         * Pack row in the high byte for help and final ID in the low byte. Query the
         * category again from that ID instead of saving the resolver return.
         */
        D_801F36BC = action_id | (position_kind << 8);
        decoded_action_kind = attack_get_category(action_id);
        fade_commands = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        fade_color_cursor = fade_commands + 1;
        fade_commands[0].first = 0xE7000000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)fade_color_cursor;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fade_commands + 2);
        fade_commands[0].second = 0;
        fade_commands[1].first = 0xFA000000;
        icon_fade = PANEL_ALPHA((u8 *)panel + panel_slot * 2, 0);
        action_kind = decoded_action_kind & 0xFF;
        /* Limit the background alpha to 128 while the panel fades in. */
        if (icon_fade < 0x81) {
            fade_color_command = fade_color_cursor;
            icon_fade_color = icon_fade | ~0xFF;
        } else {
            fade_color_command = fade_color_cursor;
            icon_fade_color = -0x80;
        }
        icon_palette_base = (s32)D_801F36C0;
        fade_color_command->second = icon_fade_color;
        {
            CombatDrawCommand *command = g_display_list_cursor++;

            command->first = 0xE200001C;
            command->second = 0x504240;
        }
        {
            CombatDrawCommand *command = g_display_list_cursor++;

            command->first = 0xFC119623;
            command->second = 0xFF2FFFFF;
        }
        {
            CombatDrawCommand *command = g_display_list_cursor++;

            command->first = 0xFD500000;
            command->second = (s32) (D_801F0B90 + 0x5B48);
        }
        {
            CombatDrawCommand *command = g_display_list_cursor++;

            command->first = 0xF5500000;
            command->second = 0x07000240;
        }
        {
            CombatDrawCommand *command = g_display_list_cursor++;

            command->first = 0xE6000000;
            command->second = 0;
        }
        {
            CombatDrawCommand *command = g_display_list_cursor++;

            command->first = 0xF3000000;
            command->second = 0x0703F800;
        }
        {
            CombatDrawCommand *command = g_display_list_cursor++;

            command->first = 0xE7000000;
            command->second = 0;
        }
        {
            CombatDrawCommand *command = g_display_list_cursor++;

            command->first = 0xF5400200;
            command->second = 0x240;
        }
        {
            CombatDrawCommand *command = g_display_list_cursor++;

            command->first = 0xF2000000;
            command->second = 0x3C03C;
        }
        /* Category 3 gets the second palette even when the action icon is hidden. */
        icon_palette_address = icon_palette_base + 0x880;
        if (action_kind == 3) {
            icon_palette_address = icon_palette_base + 0x8A0;
        }
        stage_map_load_palette_16(icon_palette_address);
        rectangle_start = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        rectangle_work = (u32)rectangle_start + 8;
        rectangle_start[0].first = 0xE7000000;
        rectangle_start[0].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)rectangle_work;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(rectangle_start + 2);
        /* Pack the clipped edges of the action background in quarter pixels. */
        if (record_pool == 0) {
            rectangle_command = (CombatDrawCommand *)rectangle_work;
            rectangle_word = (u32)(panel_x + 0xF2) << 18;
            rectangle_work = 0xE4000000;
            if ((s32)rectangle_word > 0) {
                goto pack_rectangle_right;
            }
        } else {
            rectangle_command = (CombatDrawCommand *)rectangle_work;
            rectangle_word = (u32)(panel_x + 0xC0) << 18;
            rectangle_work = 0xE4000000;
            if ((s32)rectangle_word > 0) {
pack_rectangle_right:
                rectangle_word = panel_x + 0xC0;
                if (record_pool == 0) {
                    rectangle_word = panel_x + 0xF2;
                }
                rectangle_work = ((rectangle_word * 4U & 0xFFCU) << 12) | 0xE4000000;
            }
        }
        if (record_pool == 0) {
            rectangle_word = (u32)(panel_y + 0x29) << 18;
            if ((s32)rectangle_word > 0) {
                goto pack_rectangle_bottom;
            }
            rectangle_word = rectangle_work;
        } else {
            rectangle_word = (u32)(panel_y + 0x41) << 18;
            if ((s32)rectangle_word > 0) {
pack_rectangle_bottom:
                if (record_pool == 0) {
                    rectangle_word = panel_y + 0x29;
                } else {
                    rectangle_word = panel_y + 0x41;
                }
                rectangle_word = rectangle_work | (rectangle_word * 4U & 0xFFCU);
            } else {
                rectangle_word = rectangle_work;
            }
        }
        rectangle_command->first = rectangle_word;
        if (record_pool == 0) {
            lower_edge_word = 0;
            if ((s32)((u32)(panel_x + 0x79) << 18) > 0) {
                goto pack_left_edge;
            }
        } else {
            lower_edge_word = 0;
            if ((s32)((u32)(panel_x + 0x47) << 18) > 0) {
pack_left_edge:
                lower_edge_x = panel_x + 0x47;
                if (record_pool == 0) {
                    lower_edge_x = panel_x + 0x79;
                }
                lower_edge_word = ((lower_edge_x * 4) & 0xFFC) << 0xC;
            }
        }
        if (record_pool == 0) {
            if ((s32)((u32)(panel_y + 0x1C) << 18) > 0) {
                goto pack_top_edge;
            }
        } else if ((s32)((u32)(panel_y + 0x34) << 18) > 0) {
pack_top_edge:
            lower_edge_y = panel_y + 0x34;
            if (record_pool == 0) {
                lower_edge_y = panel_y + 0x1C;
            }
            lower_edge_word |= (lower_edge_y * 4) & 0xFFC;
        }
        texture_work = (u32)gTitleCardDisplayListCursor;
        rectangle_command->second = lower_edge_word;
        lower_edge_word = texture_work + 8;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)lower_edge_word;
        texture_command = (CombatDrawCommand *)texture_work;
        texture_work = 0xE1000000;
        texture_command->first = texture_work;
        /* Offset the texture origin for the part clipped off during a slide. */
        if (record_pool == 0) {
            texture_origin_s_word = 0;
            if ((s32)((u32)(panel_x + 0x79) << 18) < 0) {
                goto clip_texture_x;
            }
        } else {
            texture_origin_s_word = 0;
            if ((s32)((u32)(panel_x + 0x47) << 18) < 0) {
clip_texture_x:
                if (record_pool == 0) {
                    texture_origin_s_word = 0;
                    if (((s16) ((panel_x + 0x79) * 4) * 0x11) < 0) {
                        goto pack_texture_x;
                    }
                } else {
                    texture_origin_s_word = 0;
                    if (((s16) ((panel_x + 0x47) * 4) * 0x11) < 0) {
pack_texture_x:
                        texture_origin_x = panel_x + 0x47;
                        if (record_pool == 0) {
                            texture_origin_x = panel_x + 0x79;
                        }
                        texture_origin_s_word = (0 - ((s32) ((s16) (texture_origin_x * 4) * 0x11) >> 4)) << 0x10;
                    }
                }
            }
        }
        if (record_pool == 0) {
            texture_work = (u32)(panel_y + 0x1C) << 2;
            if ((s32)texture_work < 0) {
                goto clip_texture_y;
            }
            texture_work = texture_origin_s_word | 0x20;
        } else {
            texture_work = (u32)(panel_y + 0x34) << 2;
            if ((s32)texture_work < 0) {
clip_texture_y:
                if (record_pool == 0) {
                    texture_work = (u32)(panel_y + 0x1C) << 18;
                    if ((s32)texture_work < 0) {
                        goto pack_texture_y;
                    }
                    texture_work = texture_origin_s_word | 0x20;
                } else {
                    texture_work = (u32)(panel_y + 0x34) << 18;
                    if ((s32)texture_work < 0) {
pack_texture_y:
                        texture_origin_y = panel_y + 0x34;
                        if (record_pool == 0) {
                            texture_origin_y = panel_y + 0x1C;
                        }
                        texture_work = texture_origin_s_word | ((0x20 - ((s32)((u32)texture_origin_y << 18) >> 13)) & 0xFFFF);
                    } else {
                        texture_work = texture_origin_s_word | 0x20;
                    }
                }
            } else {
                texture_work = texture_origin_s_word | 0x20;
            }
        }
        clipped_rectangle_tail = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        texture_command->second = texture_work;
        clipped_rectangle_tail[0].first = 0xF1000000;
        clipped_rectangle_tail[0].second = 0x880400;
        clipped_rectangle_tail[1].first = 0xE7000000;
        clipped_rectangle_tail[1].second = 0;
        clip_fade = PANEL_ALPHA((u32)panel_slot * 2U + (u32)panel, 0);
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(clipped_rectangle_tail + 1);
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(clipped_rectangle_tail + 2);
        func_000523b4(clip_fade);
        stat_texture = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 1);
        stat_texture[0].first = 0xE7000000;
        stat_texture[0].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 2);
        stat_texture[1].first = 0xE3001001;
        stat_texture[1].second = 0x8000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 3);
        stat_texture[2].first = 0xFD100000;
        stat_texture[2].second = (u32)D_80211508;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 4);
        stat_texture[3].first = 0xE8000000;
        stat_texture[3].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 5);
        stat_texture[4].first = 0xF5000100;
        stat_texture[4].second = 0x07000000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 6);
        stat_texture[5].first = 0xE6000000;
        stat_texture[5].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 7);
        stat_texture[6].first = 0xF0000000;
        stat_texture[6].second = 0x0703C000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 8);
        stat_texture[7].first = 0xE7000000;
        stat_texture[7].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 9);
        stat_texture[8].first = 0xD7000002;
        stat_texture[8].second = 0x80008000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 10);
        stat_texture[9].first = 0xFD500000;
        stat_texture[9].second = (u32)D_80211400;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 11);
        stat_texture[10].first = 0xF5500000;
        stat_texture[10].second = 0x07018060;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 12);
        stat_texture[11].first = 0xE6000000;
        stat_texture[11].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 13);
        stat_texture[12].first = 0xF3000000;
        stat_texture[12].second = 0x0707F400;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 14);
        stat_texture[13].first = 0xE7000000;
        stat_texture[13].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 15);
        stat_texture[14].first = 0xF5400400;
        stat_texture[14].second = 0x18060;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(stat_texture + 16);
        stat_texture[15].first = 0xF2000000;
        stat_texture[15].second = 0x7C03C;
        /* === Action power and count === */

        if (D_8021B572 == 1) {
            action_icon_x = panel_x + 0xA4;
            if (record_pool == 0) {
                action_icon_x = panel_x + 0xD5;
            }
            action_icon_y = panel_y + 0x32;
            if (record_pool == 0) {
                action_icon_y = panel_y + 0x1A;
            }
            stage_map_draw_action_category_icon(action_icon_x, action_icon_y, action_kind);
        }
        /*
         * Only values 1 and 2 at offset +3 of the 16 byte action record enable power.
         * Category 3 uses magic, 4 and 5 use dexterity, and the rest use physical
         * power. This calculation also runs with details hidden.
         */
        if ((u32) (g_battle_action_table[action_id].bytes[3] - 1) < 2U) {
            if (action_kind == 3) {
                position_stat = stage_map_calc_preview_magic_attack_power(record_pool, member_index, position_kind) & 0xFFFF;
            } else {
                if (action_kind < 3) {
                    goto normal_position_stat;
                }
                if (action_kind < 6) {
                    position_stat = stage_map_calc_preview_dexterity_attack_power(record_pool, member_index, position_kind) & 0xFFFF;
                } else {
normal_position_stat:
                    position_stat = stage_map_calc_preview_physical_attack_power(record_pool, member_index, position_kind) & 0xFFFF;
                }
            }
        } else {
            position_stat = 0;
        }
        /*
         * Apply fatigue after the row multiplier in the chosen power helper. The
         * visible result is truncated and limited to 0x3E7 (999).
         */
        position_multiplier = get_fatigue_scale(member_index, record_pool);
        position_stat = (s32) (position_multiplier * (float) position_stat);
        if (position_multiplier == 1.0f) {
            stage_map_load_digit_sheet();
        } else {
            stage_map_load_alternate_digit_sheet();
        }
        if (D_8021B572 == 1) {
            if (position_stat >= 0x3E7) {
                position_stat = 0x3E7;
            }
            position_stat_x = panel_x + 0x9C;
            if (record_pool == 0) {
                position_stat_x = panel_x + 0xD0;
            }
            position_stat_y = panel_y + 0x3B;
            if (record_pool == 0) {
                position_stat_y = panel_y + 0x23;
            }
            stage_map_draw_signed_digits(position_stat_x, position_stat_y, position_stat, -3);
            /*
             * Add one to the displayed count for a nonzero slot when the first
             * character passed the HP, status and class 0x21 checks. This bonus is
             * independent of the leadership icon and the power gate above.
             */
            position_bonus = squad_member_slot != 0;
            position_bonus = leader_class_is_21 & position_bonus;
            /* The class row count has its own 0xFF fallback. Zero is a valid count. */
            action_position_value = position_bonus + (class_get_row_attack_count(primary_class, secondary_class, position_kind) & 0xFF);
            if (record_pool == 0) {
                position_value_x = panel_x + 0xE6;
            } else {
                position_value_x = panel_x + 0xB2;
            }
            position_value_y = panel_y + 0x39;
            if (record_pool == 0) {
                position_value_y = panel_y + 0x21;
            }
            /*
             * The count renderer uses the remainder modulo 9 to select a texture
             * column.
             */
            stage_map_draw_attack_count(position_value_x, position_value_y, action_position_value);
            action_label = attack_get_name(action_id);
        } else {
            /*
             * The hidden path substitutes the action label and omits power and count.
             */
            action_label = (char *)D_801E8564;
        }
        action_label_x = panel_x + 0x47;
        if (record_pool == 0) {
            action_label_x = panel_x + 0x79;
        }
        action_label_y = panel_y + 0x34;
        if (record_pool == 0) {
            action_label_y = panel_y + 0x1C;
        }
        func_0004ef34(action_label, action_label_x, action_label_y);
        stage_map_load_digit_sheet();
        /* === Member sprite and fatigue bar === */

        indexed_texture = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 1);
        indexed_texture[0].first = 0xE7000000;
        indexed_texture[0].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 2);
        indexed_texture[1].first = 0xE3001001;
        indexed_texture[1].second = 0x8000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 3);
        indexed_texture[2].first = 0xFD100000;
        /* Use the slot's palette copy so dimming or grayscale stays local. */
        indexed_texture[2].second = (u32)D_8021B558[squad_member_slot];
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 4);
        indexed_texture[3].first = 0xE8000000;
        indexed_texture[3].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 5);
        indexed_texture[4].first = 0xF5000100;
        indexed_texture[4].second = 0x07000000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 6);
        indexed_texture[5].first = 0xE6000000;
        indexed_texture[5].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 7);
        indexed_texture[6].first = 0xF0000000;
        indexed_texture[6].second = 0x073FC000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 8);
        indexed_texture[7].first = 0xE7000000;
        indexed_texture[7].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 9);
        indexed_texture[8].first = 0xD7000002;
        indexed_texture[8].second = 0x80008000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 10);
        indexed_texture[9].first = 0xFD500000;
        indexed_texture[9].second = (u32)D_8021B528[squad_member_slot];
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 11);
        indexed_texture[10].first = 0xF5500000;
        indexed_texture[10].second = 0x07000000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 12);
        indexed_texture[11].first = 0xE6000000;
        indexed_texture[11].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 13);
        indexed_texture[12].first = 0xF3000000;
        indexed_texture[12].second = 0x073BF19A;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 14);
        indexed_texture[13].first = 0xE7000000;
        indexed_texture[13].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 15);
        indexed_texture[14].first = 0xF5480A00;
        indexed_texture[14].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(indexed_texture + 16);
        indexed_texture[15].first = 0xF2000000;
        indexed_texture[15].second = 0x9C0BC;
        texture_y = panel_y + 0x1C;
        texture_x = panel_x + 6;
        if (record_pool != 0) {
            texture_y = panel_y + 0x14;
        }
        texture_end_x = panel_x + 0x2E;
        if (record_pool != 0) {
            texture_end_y = panel_y + 0x44;
        } else {
            texture_end_y = panel_y + 0x4C;
        }
        stage_map_draw_member_texture_rect(texture_x, texture_y, texture_end_x, texture_end_y, 0, 0);
        texture_edge_y = panel_y + 0x1C;
        texture_edge_x = panel_x + 6;
        if (record_pool != 0) {
            texture_edge_y = panel_y + 0x14;
        }
        texture_end_x = panel_x + 0x2E;
        if (record_pool != 0) {
            texture_edge_end_y = panel_y + 0x44;
        } else {
            texture_edge_end_y = panel_y + 0x4C;
        }
        stage_map_draw_panel_border(texture_edge_x, texture_edge_y, texture_end_x, texture_edge_end_y);
        fatigue_texture = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 1);
        fatigue_texture[0].first = 0xE7000000;
        fatigue_texture[0].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 2);
        fatigue_texture[1].first = 0xE3001001;
        fatigue_texture[1].second = 0x8000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 3);
        fatigue_texture[2].first = 0xFD100000;
        fatigue_texture[2].second = (u32)D_801EC740;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 4);
        fatigue_texture[3].first = 0xE8000000;
        fatigue_texture[3].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 5);
        fatigue_texture[4].first = 0xF5000100;
        fatigue_texture[4].second = 0x07000000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 6);
        fatigue_texture[5].first = 0xE6000000;
        fatigue_texture[5].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 7);
        fatigue_texture[6].first = 0xF0000000;
        fatigue_texture[6].second = 0x0703C000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 8);
        fatigue_texture[7].first = 0xE7000000;
        fatigue_texture[7].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 9);
        fatigue_texture[8].first = 0xFD500000;
        fatigue_texture[8].second = (u32)D_801EC760;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 10);
        fatigue_texture[9].first = 0xF5500000;
        fatigue_texture[9].second = 0x07018060;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 11);
        fatigue_texture[10].first = 0xE6000000;
        fatigue_texture[10].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 12);
        fatigue_texture[11].first = 0xF3000000;
        fatigue_texture[11].second = 0x071FF200;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 13);
        fatigue_texture[12].first = 0xE7000000;
        fatigue_texture[12].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 14);
        fatigue_texture[13].first = 0xF5480800;
        fatigue_texture[13].second = 0x18060;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(fatigue_texture + 15);
        fatigue_texture[14].first = 0xF2000000;
        fatigue_texture[14].second = 0x7C07C;
        /*
         * Only characters get a bar. It remains visible when numeric details are
         * hidden.
         */
        if (member_index < 0x64) {
            float fatigue_ratio;

            if (record_pool == 0) {
                fatigue_percent = g_player_character_records[member_index].record.fatigue;
                fatigue_ratio = 100.0f;
            } else {
                fatigue_percent = g_scenario_character_records[member_index].fatigue;
                fatigue_ratio = 100.0f;
            }
            fatigue_tile_offset = 0;
            fatigue_ratio = (float)fatigue_percent / fatigue_ratio;
            /* This texture switch at 70 percent is separate from get_fatigue_scale. */
            if (fatigue_ratio >= 0.7f) {
                fatigue_tile_offset = 0x10;
            }
            if (record_pool == 0) {
                fatigue_for_height = g_player_character_records[member_index].record.fatigue;
            } else {
                fatigue_for_height = g_scenario_character_records[member_index].fatigue;
            }
            /*
             * Measure the empty part from the top as 16 minus floor(16 * fatigue /
             * 100). Values above 100 have no upper clamp here.
             */
            fatigue_bar_height = (fatigue_for_height * 0x10) / 100;
            fatigue_bar_height = 0x10 - fatigue_bar_height;
            if (record_pool == 0) {
                fatigue_frame_left = panel_x + 0xBC;
            } else {
                fatigue_frame_left = panel_x + 0x3A;
            }
            fatigue_frame_top = panel_y + 1;
            if (record_pool == 0) {
                fatigue_frame_top = panel_y + 0x3A;
            }
            fatigue_frame_right = panel_x + 0x4A;
            if (record_pool == 0) {
                fatigue_frame_right = panel_x + 0xCC;
            }
            fatigue_frame_bottom = panel_y + 0x11;
            if (record_pool == 0) {
                fatigue_frame_bottom = panel_y + 0x4A;
            }
            stage_map_draw_member_texture_rect(fatigue_frame_left, fatigue_frame_top, fatigue_frame_right, fatigue_frame_bottom, 0, fatigue_tile_offset);
            fatigue_fill_left = panel_x + 0x3A;
            if (record_pool == 0) {
                fatigue_fill_left = panel_x + 0xBC;
            }
            fatigue_fill_start = fatigue_bar_height + 1;
            if (record_pool == 0) {
                fatigue_fill_start = fatigue_bar_height + 0x3A;
            }
            bar_y = panel_y + fatigue_fill_start;
            if (record_pool == 0) {
                fatigue_fill_right = panel_x + 0xCC;
            } else {
                fatigue_fill_right = panel_x + 0x4A;
            }
            fatigue_fill_bottom = panel_y + 0x11;
            if (record_pool == 0) {
                fatigue_fill_bottom = panel_y + 0x4A;
            }
            fatigue_fill_start = 0x10;
            stage_map_draw_member_texture_rect(fatigue_fill_left, bar_y, fatigue_fill_right, fatigue_fill_bottom, fatigue_fill_start, fatigue_bar_height + fatigue_tile_offset);
            extended_draw_sync = (CombatDrawCommand *)gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(extended_draw_sync + 1);
            extended_draw_sync[0].first = 0xE7000000;
            extended_draw_sync[0].second = 0;
        }
        /* === Member indicators and help cursor === */

        scissor_packet = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        scissor_work = 0xE7000000;
        scissor_packet[0].first = scissor_work;
        scissor_packet[0].second = 0;
        /* Extend the panel clip area by 8 above and 36 below for the indicators. */
        clip_left = PANEL_RECT(panel, 0);
        scissor_work = (u32)(scissor_packet + 1);
        gTitleCardDisplayListCursor = (CombatDrawCommand *)scissor_work;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(scissor_packet + 2);
        if (clip_left >= 0) {
            scissor_command = (CombatDrawCommand *)scissor_work;
            scissor_work = (((s32)((float)clip_left * 4.0f) & 0xFFF) << 12) | 0xED000000;
        } else {
            scissor_command = (CombatDrawCommand *)scissor_work;
            scissor_work = 0xED000000;
        }
        scissor_top = PANEL_RECT(panel, 1) - 8;
        clip_left = scissor_work;
        if (scissor_top >= 0) {
            clip_left |= (s32) ((float) scissor_top * 4.0f) & 0xFFF;
        }
        scissor_command->first = clip_left;
        scissor_right = PANEL_RECT(panel, 2);
        /* Exact screen boundaries of 320 and 240 use 319 and 239 in quarter pixels. */
        if (scissor_right != 0x140) {
            scissor_right_word = ((s32) ((float) scissor_right * 4.0f) & 0xFFF) << 0xC;
        } else {
            scissor_right_word = 0x4FC000;
        }
        scissor_bottom = PANEL_RECT(panel, 3) + 0x24;
        if (scissor_bottom != 0xF0) {
            scissor_end_word = scissor_right_word | ((s32) ((float) scissor_bottom * 4.0f) & 0xFFF);
        } else {
            scissor_end_word = scissor_right_word | 0x3BC;
        }
        description_draw_sync = (CombatDrawCommand *)gTitleCardDisplayListCursor;
        /*
         * Show the paired indicators at counts 1 through 14 of the 30 count cycle.
         * Only the panel returned by func_00055308 advances it.
         */
        notice_counter = D_8021B571;
        scissor_command->second = scissor_end_word;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(description_draw_sync + 1);
        notice_counter_running = notice_counter != 0;
        notice_counter_visible = notice_counter < 15U;
        show_notice = notice_counter_running & notice_counter_visible;
        description_draw_sync[0].first = 0xE7000000;
        description_draw_sync[0].second = 0;
        if (show_notice && panel == func_00055308()) {
            notice_x = panel_x + 5;
            if (D_8021B56D == 0) {
                description_draw_packet = (CombatDrawCommand *)gTitleCardDisplayListCursor;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(description_draw_packet + 1);
                description_draw_packet[0].first = 0xDE000000;
                description_draw_packet[0].second = (u32)D_801EB1D0;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(description_draw_packet + 2);
                description_draw_packet[1].first = 0xE7000000;
                description_draw_packet[1].second = 0;
                if (record_pool == 0) {
                    notice_top = panel_y + 0x5F;
                } else {
                    notice_top = panel_y + 0x57;
                }
                notice_right = panel_x + 0x11;
                if (record_pool == 0) {
                    notice_bottom = panel_y + 0x6F;
                } else {
                    notice_bottom = panel_y + 0x67;
                }
                stage_map_draw_member_texture_rect(notice_x, notice_top, notice_right, notice_bottom, 0x11, 0);
                notice_mark_left = panel_x + 0xB6;
                if (record_pool == 0) {
                    notice_mark_left = panel_x + 0xE8;
                }
                notice_mark_top = panel_y + 0x57;
                if (record_pool == 0) {
                    notice_mark_top = panel_y + 0x5F;
                }
                notice_mark_right = panel_x + 0xC2;
                if (record_pool == 0) {
                    notice_mark_right = panel_x + 0xF4;
                }
                notice_mark_bottom = panel_y + 0x67;
                if (record_pool == 0) {
                    notice_mark_bottom = panel_y + 0x6F;
                }
                stage_map_draw_member_texture_rect(notice_mark_left, notice_mark_top, notice_mark_right, notice_mark_bottom, 3, 0);
            }
        }
        description_counter = D_8021B571;
        if (description_counter != 0) {
            if (panel == func_00055308()) {
                D_8021B571 = (u8) (D_8021B571 + 1);
            }
        }
        if (D_8021B571 >= 31U) {
            description_counter = 1;
            D_8021B571 = description_counter;
        }
        /*
         * Select help entries in character and soldier pairs. Player uses 0 and 1,
         * visible scenario uses 2 and 3, hidden scenario uses 4 and 5.
         */
        description_pool_flags = D_801F36A0;
        description_member = D_801F401C;
        description_pool_flags &= 1;
        description_pool_index = description_pool_flags;
        description_pool_index <<= 1;
        if (description_member >= 100) {
            description_selector = description_pool_index | 1;
        } else {
            description_selector = description_pool_index;
        }
        description_flags = D_801F36A0;
        if ((description_flags & 1) && !(description_flags & 2)) {
            description_selector += 2;
        }
        /* field01 is the same active byte read through D_80213EA5 at stride 12. */
        if (((const DescriptionEntry *)D_80213EA4)[description_selector].field01 != 0) {
            stage_map_draw_character_help_cursor(description_selector);
        }
    }
}

/* === Palette copies === */

/* For petrification, average each color's five bit RGB channels and set bit zero. */
static void func_0018B9CC(u16 *p) {
    s32 i;
    for (i = 0; i < 0x100; i++) {
        u32 c = *p;
        s32 v = (s32)((c >> 11) + ((c & 0x7C0) >> 6) + ((c & 0x3E) >> 1)) / 3;
        c = (v << 11) + (v << 6) + (v << 1) | 1;
        *p = c;
        p++;
    }
}

/* Halve each RGB channel in the zero HP palette and force the low bit to one. */
static void func_0018BA40(u16 *p) {
    s32 i;
    for (i = 0; i < 0x100; i++) {
        u16 c = *p;
        s32 r = c >> 11;
        s32 g = (c >> 6) & 0x1F;
        s32 b = (c >> 1) & 0x1F;
        *p = ((r >> 1) << 11) + ((g >> 1) << 6) + ((b >> 1) << 1) | 1;
        p++;
    }
}

/* Copy 256 halfword colors from source to the member's writable palette. */
void stage_map_copy_member_palette(const u16 *source, u16 *dest)
{
    s32 index;
    for (index = 0; index < 256; index++) {
        *dest++ = *source++;
    }
}

/* === Input and return paths === */

/* Close occupied panels, clear the formation display and start the close delay. */
static __inline__ void close_panels(void)
{
    s32 i;
    D_8021B489 = 0;
    for (i = 4; i >= 0; i--) {
        if (D_8021B484[i]) func_00052284(D_8021B470.panels[i]);
    }
    D_801F3618 = -1;
    D_8021B4A5++;
}

/*
 * Poll member inspection. D_801EACC0 bit 0 selects scenario detail, bit 1 requests
 * resource cleanup and bit 2 requests exit. Closing scenario detail can free its
 * panels while keeping inspection open. A full exit restores the player command menu
 * or deselects a scenario unit and unlocks the map.
 */
void func_0018BAB4(void)
{
    s32 result, i;
    u8 index;
    /*
     * Dialog 0x73 takes priority. Result 1 exits on choice zero and dismisses only the
     * prompt on choice one. Result 3 also dismisses just the prompt.
     */
    if (D_8021B4A6) {
        result = stage_map_update_choice_dialog(0x73, D_8018F500, D_8018F504, D_8018F508, 0, 2, 90);
        if (result == 1 && D_8019EE40 == 0) {
            D_8021B4A6 = 0;
            close_panels();
            D_801EACC0 |= 4;
            func_0015DF10(6);
        } else if ((result == 1 && D_8019EE40 == 1) || result == 3) {
            D_8021B4A6 = 0;
            func_0015DF10(1);
        }
        return;
    }
    if (D_8021B4A5) {
        /*
         * Cleanup begins when the increment reaches 11. A counter seeded to 10 takes
         * just one update.
         */
        if (++D_8021B4A5 < 11) return;
        D_8021B4A5 = 0;
        if (D_801EACC0 & 2) {
            D_801EACC0 &= ~2;
            for (i = 4; i >= 0; i--) {
                if (D_8021B484[i]) resource_free(D_8021B528[i]);
                resource_free(D_8021B558[i]);
            }
            resource_free(D_80214E80);
        }
        if (D_801EACC0 & 4) {
            D_801EACC0 = 0;
            D_80210219 = (D_80210219 & 15) | 0x10;
            stage_map_free_character_help_texture();
            if (D_801F3658 < 30) {
                D_801F0DE0 = 4;
                D_801F0FE1 = map_unit_get_command_menu_mode(*(MapUnit **)((u32)g_map_unit_ptrs + D_801F3658 * 4));
                D_801F0FDF = 0;
                /* Restore group zero at the position for the current unit menu mode. */
                switch (D_801F0FE1) {
                case 3: case 6: D_801F0FE0 = 4; break;
                case 2: D_801F0FE0 = 2; break;
                case 1: case 4: case 5: D_801F0FE0 = 3; break;
                case 9: D_801F0FE0 = 1; break;
                }
            } else {
                D_801F3658 = -1;
                D_801F0DE0 = 0;
                D_801F0DE8 = 0;
                D_801F365D &= ~1;
            }
        }
        return;
    }
    /*
     * Scenario squads have a preliminary step. Accept enters detail, cancel schedules
     * exit and bit 3 is set on either path or while waiting.
     */
    if (D_801F3658 >= 30 && !(D_801EACC0 & 1)) {
        if (*D_800C4BDC & D_801F0CA0[0]) {
            D_801EACC0 |= 3;
            D_80210219 = (D_80210219 & 15) | 0x20;
            func_0015DF10(6);
        } else if (*D_800C4BDC & D_801F0CA0[1]) {
            D_801EACC0 |= 4;
            D_8021B4A5 = 10;
            func_0015DF10(1);
        }
        D_801F0DE8 = -1;
        D_801EACC0 |= 8;
        return;
    }
    D_801EACC0 |= 2;
    {
        /* Rebuild the same six help selectors as the draw callback. */
        u8 base_index = (D_801F36A0 & 1) << 1;
        if (D_801F401C >= 100) {
            index = base_index | 1;
        } else {
            index = base_index;
        }
    }
    if ((D_801F36A0 & 1) && !(D_801F36A0 & 2)) index += 2;
    /*
     * Help gets priority over the opening delay. Active help consumes this update
     * before panel motion or ordinary input.
     */
    if ((*D_800C4BDC & D_801F0CA0[3]) && !D_80213EA5[index][0] && !D_8021B56D) {
        stage_map_init_character_help_cursor();
        D_80213EA5[index][0] = 1;
        func_0015DF10(0x2E1);
        return;
    }
    if (D_80213EA5[index][0]) {
        stage_map_update_character_help_cursor(index);
        return;
    }
    func_00188CDC();
    if (!D_8021B56D && !D_8021B56E) {
        /*
         * On stages 0x3F through 0x42 with D_80197AE6 equal to 4, either action asks
         * for confirmation before leaving a player squad.
         */
        if (*D_800C4BDC & D_801F0CA0[0]) {
            if (stage_is_id_3f_to_42() && D_80197AE6 == 4 && D_801F3658 < 30) {
                D_8021B4A6 = 1;
            } else {
                close_panels();
                D_801EACC0 |= 4;
            }
            func_0015DF10(1);
        } else if (*D_800C4BDC & D_801F0CA0[1]) {
            if (stage_is_id_3f_to_42() && D_80197AE6 == 4 && D_801F3658 < 30) {
                D_8021B4A6 = 1;
            } else {
                close_panels();
                /*
                 * Cancel returns a scenario squad to the preliminary step without bit
                 * 2.
                 */
                if (D_801F3658 >= 30) {
                    D_801EACC0 &= ~1;
                    D_80210219 = (D_80210219 & 15) | 0x10;
                } else {
                    D_801EACC0 |= 4;
                }
            }
            func_0015DF10(1);
        } else {
            s32 selection;
            /*
             * Masks 6 and 7 walk backward and forward through occupied panels,
             * wrapping across all five slots. A sole member selects itself without a
             * sound.
             */
            if (*D_800C4C4C & D_801F0CA0[6]) {
                {
                    s32 current;
                    s32 first;
                    current = D_8021B56C;
                    D_8021B56F = 0;
                    first = current == 0 ? 4 : current - 1;
                    for (selection = first; selection >= 0; selection--) {
                        if (D_8021B470.panels[selection]) break;
                    }
                }
                if (selection == -1) {
                    selection = 4;
                    for (; selection >= 0; selection--) {
                        if (D_8021B470.panels[selection]) break;
                    }
                }
            } else if (*D_800C4C4C & D_801F0CA0[7]) {
                {
                    u8 current;
                    s32 first;
                    D_8021B56F = 1;
                    current = D_8021B56C;
                    first = current == 4 ? 0 : current + 1;
                    for (selection = first; selection < 5; selection++) {
                        if (D_8021B470.panels[selection]) break;
                    }
                }
                if (selection == 5) {
                    selection = 0;
                    for (; selection < 5; selection++) {
                        if (D_8021B470.panels[selection]) break;
                    }
                }
            } else {
                return;
            }
            if (D_8021B56C != selection) {
                D_8021B56C = selection;
                func_0015DF10(6);
            }
        }
    }
}
