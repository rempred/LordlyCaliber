#include "game/army_records.h"
#include "game/scenario_1b_scene.h"
#include "game/scenario_1b_resources.h"
#include "game/character_record.h"
#include "game/class_sprite.h"
#include "game/panel_constructor.h"
#include "game/sound_channel_services.h"
#include "game/unit_record_lookup.h"

#include "game/character_display_records.h"
#include "game/character_equipment_preview.h"

extern u16 *D_800C4BDC, *D_801F0CA0;
extern u8 D_8021C74D, D_8021C7FB, D_8021C7FC, D_8021C988, D_8021C9B1;
extern u8 D_8021C9B2, D_8021C9B3, D_8021C9B4, *D_8021C9B8;
extern unsigned long long D_8021C9C0_mask[2];

extern Panel *D_8021CB2C;
extern SoundChannel D_800EB240;
void *resource_free(void *);
s32 rand(void);
s32 func_001B5FE0(void);
void func_00052284(Panel *);
s32 inventory_find_equipment_index(s32);
u8 func_00045514(s32);
void func_00131B50(u16);
int func_00129068(u8 *);
u8 func_001291B4(u8 *);
#define MEMBER(i) g_player_character_records[(i)].record
#define CLASS(i) g_class_records[(i)]
#define IN_MASK(i) (D_8021C9C0_mask[(i) / 64] & (s32)(1U << ((i) % 64)))

static inline void reset_scan(void)
{
    D_8021C74D = 0;
    D_8021C9B1 = 0;
    D_8021C7FB = 0;
    D_8021C7FC = 0;
    resource_free(D_8021C9B8);
}
static inline void add_equipped(u16 item)
{
    if (item) {
        u16 index = inventory_find_equipment_index(item);
        if (index != 0x1FF) {
            g_equipment_inventory[index].equipped_count++;
            if (g_equipment_inventory[index].equipped_count >= 100)
                g_equipment_inventory[index].equipped_count = 99;
        }
    }
}
static inline void remove_equipped(u16 item)
{
    if (item) {
        u16 index = inventory_find_equipment_index(item);
        g_equipment_inventory[index].equipped_count--;
        if (!func_00045514(item))
            g_equipment_inventory[index].total_count--;
    }
}
void func_001B6538(void)
{
    s32 member;
    u8 original, replacement, found, base_class;
    switch (D_8021C9B1) {
    case 1:
        D_8021C9B4 = 0;
        for (member = D_8021C7FC + 1; member < 100; member++) {
            u8 cls = MEMBER(member).primary_class_id, base = MEMBER(member).secondary_class_id;
            if ((MEMBER(member).hp == 0) & (cls != 0)) {
                if (!(D_8021C9B8[cls - 1] & 16) || !(D_8021C9B8[base - 1] & 16))
                    continue;
                if (MEMBER(member).gender) {
                    D_8021C7FC = member;
                    if (!(MEMBER(member).status_flags & 2)) {
                        if ((u8)func_001B5FE0() && MEMBER(member).intelligence >= 60 &&
                            MEMBER(member).mentality >= 61 && MEMBER(member).dexterity >= 57 &&
                            (u32)(MEMBER(member).alignment - 50) < 51) {
                            if (rand() % 400 >= MEMBER(member).luck) {
                                if (!(MEMBER(member).status_flags & 2) && rand() % 10 < 3) {
                                    if (IN_MASK(member))
                                        goto count_member;
                                    break;
                                }
                            } else {
                                D_8021C9B4 = 1;
                                break;
                            }
                        } else {
                            if (!(MEMBER(member).status_flags & 2) && rand() % 10 < 3) {
                                if (IN_MASK(member))
                                    goto count_member;
                                break;
                            }
                        }
                    }
                } else if (!(MEMBER(member).status_flags & 2)) {
                    D_8021C7FC = member;
                    if (rand() % 10 < 3 && !(D_8021C9C0_mask[member / 64] & (s32)(1U << (member % 64))))
                        break;
                }
            count_member:
                if (++D_8021C7FB == D_8021C9B2) {
                    reset_scan();
                    return;
                }
            }
        }
        D_8021C9F0[0] = func_00045ae0(MEMBER(member).primary_class_id, 0, &D_8021C9F8[0]);
        if (D_8021C9B4) {
            D_8021C9F0[1] = func_00045ae0(0x24, 0, &D_8021C9F8[1]);
            func_0003fb94(&D_800EB240, 0x2BE);
        } else {
            D_8021C9F0[1] = func_00045ae0(MEMBER(member).gender + 0x2D, 0, &D_8021C9F8[1]);
            func_0003fb94(&D_800EB240, 0x2C8);
        }
        D_8021CB2C = func_00051eb0(0, 0, func_001B60AC, 156, 156, 164, 164, 68, 130, 252, 190);
        D_8021CB2C->field22 = member;
        D_8021C9B1 = 2;
        D_8021C9B3 = 255;
        D_8021C988 = 0;
        break;
    case 2:
        if (D_8021C988 >= 24) {
            if (D_8021C988 < 88)
                D_8021C9B3 = D_8021C9B3 < 4 ? 0 : D_8021C9B3 - 4;
            else
                D_8021C9B1 = 3;
        }
        D_8021C988++;
        break;
    case 3:
        if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
            D_8021C9B1 = 4;
            D_8021C988 = 0;
        }
        break;
    case 4:
        func_00052284(D_8021CB2C);
        D_8021C9B1 = 5;
        break;
    case 5:
        if (D_8021C988 >= 13) {
            original = MEMBER(D_8021C7FC).primary_class_id;
            base_class = MEMBER(D_8021C7FC).secondary_class_id;
            replacement = D_8021C9B4 ? 0x24 : MEMBER(D_8021C7FC).gender + 0x2D;
            if ((D_8021C9B8[original - 1] & 32) && (D_8021C9B8[base_class - 1] & 32))
                MEMBER(D_8021C7FC).primary_class_id = replacement;
            MEMBER(D_8021C7FC).secondary_class_id = replacement;
            MEMBER(D_8021C7FC).hp = MEMBER(D_8021C7FC).max_hp;
            if (D_8021C9B4) {
                add_equipped(CLASS(replacement).default_equipment_slot_0);
                add_equipped(CLASS(replacement).default_equipment_slot_1);
                add_equipped(CLASS(replacement).default_equipment_slot_2);
                add_equipped(CLASS(replacement).default_equipment_slot_3);
            } else {
                func_00131B50(CLASS(replacement).default_equipment_slot_0);
                func_00131B50(CLASS(replacement).default_equipment_slot_1);
                func_00131B50(CLASS(replacement).default_equipment_slot_2);
                func_00131B50(CLASS(replacement).default_equipment_slot_3);
            }
            remove_equipped(CLASS(original).default_equipment_slot_0);
            remove_equipped(CLASS(original).default_equipment_slot_1);
            remove_equipped(CLASS(original).default_equipment_slot_2);
            remove_equipped(CLASS(original).default_equipment_slot_3);
            remove_equipped(MEMBER(D_8021C7FC).equipment_slot_0);
            remove_equipped(MEMBER(D_8021C7FC).equipment_slot_1);
            remove_equipped(MEMBER(D_8021C7FC).equipment_slot_2);
            remove_equipped(MEMBER(D_8021C7FC).equipment_slot_3);

            MEMBER(D_8021C7FC).equipment_slot_0 = 0;
            MEMBER(D_8021C7FC).equipment_slot_1 = 0;
            MEMBER(D_8021C7FC).equipment_slot_2 = 0;
            MEMBER(D_8021C7FC).equipment_slot_3 = 0;
            {
                u8 *begin, *cursor, *limit;
                member = 0;
                found = 0;
                begin = g_squad_records[0].members;
                do {
                    cursor = begin;
                    limit = begin + 5;
                    do {
                        if (D_8021C7FC == *cursor) {
                            found = 1;
                            goto unit_search_done;
                        }
                        cursor++;
                    } while ((s32)cursor < (s32)limit);
                    member++;
                    begin += sizeof(SquadRecord);
                } while (member < 30);
            }
        unit_search_done:
            if (found) {
                u8 formation = func_00129068((u8 *)&g_squad_records[member]);
                DisplayUnit *state;
                g_squad_records[member].field_18 = formation;
                state = g_map_unit_ptrs[member];
                state->field_70 = formation;
                if (state->flags & 0x40) {
                    LegionRecord *row = &g_legion_records[func_0012E968(state)];
                    row->move_type = func_001291B4((u8 *)row);
                }
            }
            if (++D_8021C7FB == D_8021C9B2)
                reset_scan();
            else
                D_8021C9B1 = 1;
            resource_free(D_8021C9F0[0]);
            resource_free(D_8021C9F0[1]);
        } else
            D_8021C988++;
        break;
    }
}
