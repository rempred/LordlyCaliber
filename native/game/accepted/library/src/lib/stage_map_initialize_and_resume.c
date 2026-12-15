/*
 * Initialize the stage map or restore it after a scene change.
 * Set up units, lighting and shared graphics, then recover the selection
 * and any pending post-battle item panel.
 */
#include "game/ovl09_draw.h"
#include "game/dialogue_inserts.h"
#include "game/sound_channel_table.h"
#include "game/stage_map_lighting.h"
#include "common/bcopy.h"
#include "game/runtime_unit_source.h"
#include "game/unit_record_lookup.h"
#include "game/unit_cleanup.h"
#include "game/map_unit.h"
#include "game/army_records.h"
#include "game/battle_clash.h"

typedef float f32;

typedef struct StageCursor {
    u8 pad_00[4];
    u8 level;                 /* +0x04 */
    u8 pad_05[0x0B];
    f32 angle;                /* +0x10 */
    f32 speed;                /* +0x14 */
} StageCursor;

/* D_801F0D90 is the base used to clear the timer slots at D_801F1042. */
typedef struct StageMapReset {
    u8 level;                 /* +0x00 */
    u8 pad_01[0x2B1];
    u16 slot_words[8];        /* +0x2B2 */
} StageMapReset;

typedef char StageCursor_size[(sizeof(StageCursor) == 0x18) ? 1 : -1];
typedef char StageMapReset_size[(sizeof(StageMapReset) == 0x2C2) ? 1 : -1];

extern void func_0005c090(s32, s32);
extern s32 func_0005c110(s32);
extern void story_event_reload_programs(void);
extern void stage_squad_compact_items(void *);
extern void stage_init_or_restore_map_units(s32);
extern void stage_cleanup_runtime_units_and_enemies(void);
extern void func_00113C28(void);
extern void *resource_alloc(u32);
extern s32 func_00119454(void);
extern u32 func_00022e60(void);
void stage_map_open_item_panel(int);
extern void func_00130E60(u16, u8);
extern s32 stage_is_id_3f_to_42(void);
extern void *resource_load_decompressed(u32);
extern void *boot_command_stream_dispatch(u32, ...);
extern void stage_map_load_shared_sprite_textures(void);
extern void func_00101CE0(void);

extern u8 D_8018F481, D_800E9C16, D_80193670;
extern s32 D_80186FF0, D_800EB0DC;
extern void *D_801AB850;
#define D_801AB850 ((StageCursor *)D_801AB850)
extern MapUnit *D_801F0D28, *D_801F0D2C;
#include "game/stage_map_parameters.h"
extern u8 D_801971F1[][25];
extern u8 D_800E7AC3, D_80196A34, D_80197AE7[], D_801939CC;
extern s32 g_scenario_resource_containers[];
extern u16 D_8019367C[];
extern const u16 D_801EDB18[][4];
extern u8 D_801E7D60;
extern s32 D_801F0D84, D_80214F64;
extern f32 D_801F3A38, D_801F0D94;
extern u8 D_801F0D90;
extern s32 D_801F0DA8, D_801F0DAC, D_801F0DB0;
extern s32 D_801F0DE0, D_801F0DE4, D_801F0DE8, D_801F0DEC;
extern s32 D_801F0DF0, D_801F0DF4, D_801F0DF8, D_801F0DFC;
extern s32 D_801F0E00, D_801F0E04;
typedef struct { u8 value; } ClockByte;
extern struct { ClockByte hour, minute, other_hour, other_minute; } gStageMapClock;
extern u8 D_801F0E08, D_801F0E09, D_801F0E0B;
extern u8 D_801F0E0C, D_801F0E0D, D_801F0E0E, D_801F0E0F;
extern u8 D_801F0E10, D_801F0E11, D_801F0E12, D_801F0E13;
extern u8 D_801F0E14, D_801F0E15, D_801F0E16, D_801F0E17, D_801F0E18;
extern u16 D_801F0EBA, D_801F0EBC;
extern u8 D_801F0FDE, D_801F0FDF, D_801F0FE0, D_801F0FE1, D_801F0FE2;
extern u8 D_801F1034, D_801F1035, D_801F1036, D_801F1037, D_801F1038;
extern s8 D_801F1039[];
extern u16 D_801F1042[], D_801F105C, D_801F1060[];
extern u8 D_801F1052[], D_801F105A, D_801F105E, D_801F105F, D_801F106C;
extern s32 D_801F3658, D_801F1074, D_801F36C4, D_801F36C8, D_801F36CC;
extern s32 D_801F0BA8, D_801F0BAC;
extern void *D_801F0BB0;
extern s16 D_801F36D0;
extern u16 D_801F36A2;
extern u8 D_801F365D, D_801F3674, D_801F3A34;
extern s8 D_801F3680;
typedef struct { s32 value; } ScreenCoordinate;
extern struct { ScreenCoordinate x, y; } gStageMapClockOrigin;
extern s32 D_801F3610, D_801F39A8, D_801F360C;
extern s32 D_801F0BC4, D_801F0BC8;
extern void *D_801F3620;
extern u8 D_8018F55A, D_8018F55B;
extern void *D_801F0B90, *D_801F36C0, *D_801F3614, *D_801F3654;
extern void *D_801F0BCC, *D_801F0B58, *D_801F0B5C, *D_801F0B60;
extern void *D_801F0B64, *D_801F0B68, *D_801F0B6C, *D_801F0B70, *D_801F0B74;
extern void *D_801F39A0, *D_801F4010, *D_801F0B54, *D_801F361C;
extern s32 D_801F3618, D_801F3660, D_801F0CA8;
extern u8 D_80214F68, D_801EB318[], D_801F36D8[];
extern u16 D_801F3706[][32];
extern u8 D_801E8240[];
extern u8 D_801F0BA0, D_801F0BA1, D_801F0BA2, D_801F0BA3;

void func_00101DDC(void)
{
    s32 index, state;
    /* Six unused words keep the 0x50-byte KMC frame with these typed locals. */
    volatile u32 unused_scratch[6];
    MapUnit *unit, *other;
    s32 code, source_index, other_index;
    s32 blocked;

    func_0015DF70();
    D_801F0D84 = 2;
    D_80214F64 = 0;
    D_801F3A38 = 1.6f;
    func_0005c090(0x21, 0);
    {
        s32 next = D_801E7E10[D_8018F481].sound_index;
        s32 *current = &D_800EB0DC;
        /* D_800EB0DC names saved[0] in the channel at D_800EB0B0. */
        if (*current != next + 1)
            func_0003FC40((SoundChannel *)((u8 *)current - 0x2C), next, 10);
    }
    story_event_reload_programs();
    for (index = 0; index < 50; ++index) {
        if (D_801971F1[index][0] & 1)
            stage_squad_compact_items(&g_squad_records[index]);
    }
    D_801F365D = 0;
    if (D_80186FF0 == -1) {
        stage_init_or_restore_map_units(-1);
        if (D_801F1034 != D_8018F481) {
            stage_cleanup_runtime_units_and_enemies();
            D_80186FF0 = 0;
        }
    }
    stage_init_or_restore_map_units(D_80186FF0);
    if (D_80186FF0 == 0) {
        StageCursor *current = D_801AB850;
        s32 reset_index = 0;
        StageMapReset *reset = (StageMapReset *)&D_801F0D90;
        u8 *selector;
        s32 empty_source = -1;
        u16 *slot_words;
        f32 saved_angle;
        s32 saved_word;
        s32 selector_index;
        s32 *banks, *selected_bank;

        D_80196A34 = 0;
        reset->level = current->level;
        selector = &D_800E7AC3;
        saved_angle = current->angle;
        slot_words = reset->slot_words;
        selector_index = *selector;
        D_801F0DA8 = 64;
        D_801F0DAC = 64;
        /* The selector at D_800E7AC3 belongs to the table at D_800E7A90. */
        banks = (s32 *)(selector - 0x33);
        selected_bank = banks + selector_index;
        D_801F0D94 = saved_angle;
        saved_word = *selected_bank;
        D_801F0DE0 = 0;
        D_801F0DE4 = 0;
        D_801F0DE8 = 0;
        D_801F0DEC = 0;
        D_801F0DF0 = 0;
        D_801F0DF4 = 0;
        D_801F0DF8 = 0;
        D_801F0DFC = 0;
        D_801F0E00 = 0;
        D_801F0E04 = 0;
        D_801F0E08 = 0;
        D_801F0E09 = 0;
        gStageMapClock.hour.value = 0;
        D_801F0E0B = 0;
        D_801F0E0C = 0xFF;
        D_801F0E0D = 0xFF;
        D_801F0E0E = 0;
        D_801F0E0F = 0;
        D_801F0E10 = 0;
        D_801F0E11 = 0;
        D_801F0E12 = 0;
        D_801F0E13 = 0;
        D_801F0DB0 = saved_word;
        D_801F0E14 = 0;
        D_801F1034 = 0xFF;
        D_801F0E15 = 0;
        D_801F0E16 = 0;
        D_801F0E17 = 0;
        D_801F0EBA = 0;
        D_801F0FDF = 0;
        D_801F0FE0 = 0;
        D_801F0FE1 = 0;
        D_801F1035 = 1;
        D_801F0FE2 = 0;
        D_801F0E18 = 0;
        D_801F0EBA = 0;
        D_801F0EBC = 0;
        D_801F0FDE = 0;
        D_801F1036 = 0;
        D_801F1037 = 0;
        D_801F105A = 0;
        D_801F105C = 0;
        D_801F105E = 0;
        D_801F105F = 0;
        D_801F1038 = 0;
        for (reset_index = 0; reset_index < 8; ++reset_index) {
            D_801F1039[reset_index] = empty_source;
            *slot_words = 0xFFFF;
            D_801F1052[reset_index] = 0;
            ++slot_words;
        }
        for (reset_index = 5; reset_index >= 0; --reset_index)
            D_801F1060[reset_index] = 0;
        D_801939CC = 0xFF;
        D_801F106C = 0;
        bzero(D_80197AE7, 8);
    }
    D_801F3658 = -1;
    D_801F1074 = -1;
    D_801F36C4 = -1;
    D_801F36C8 = -1;
    D_801F36CC = -1;
    D_801F0BA8 = -1;
    D_801F36D0 = -1;
    D_801F0BAC = 0;
    D_801F0BB0 = 0;
    D_801F3610 = 0;
    D_801F3680 = -1;
    D_801F3674 = 0;
    D_801F39A8 = 0;
    D_801F3A34 = 0;
    func_00113C28();
    gStageMapClockOrigin.x.value = 0x14A;
    D_801F360C = 15;
    D_801F0BC4 = -104;
    D_801F0BC8 = 131;
    D_801F3620 = resource_alloc(0x25800);
    D_8018F55A = 0;
    D_8018F55B = 0xFF;
    if (D_80186FF0 != 0) {
        D_801AB850->level = D_801F0D90;
        D_801AB850->angle = D_801F0D94;
        D_801AB850->speed = 0.0f;
    }
    if (D_80186FF0 == 1 && D_80193670 == 0)
        D_80186FF0 = 3;
    stage_map_update_time_of_day_lighting(0);
    state = D_80186FF0;
    if (state == 1) {
        if (func_00119454()) {
            unit = g_map_unit_ptrs[g_battle_side0_source.squad_index];
            if (D_800E9C16 == 2) {
                D_801F0DE0 = 45;
                D_801F0DE8 = 0;
                D_801F365D |= 1;
                if (func_0012DA9C(unit))
                    D_801F36D0 = 0x187;
                else
                    D_801F36D0 = 0x155;
                D_8018F500 = map_unit_get_squad_leader_or_first_member(unit);
                D_801F3680 = 1;
            } else if (D_800E9C16 == 1) {
                D_801F0DE0 = 9;
                D_801F0DE8 = 0;
                D_801F365D |= 1;
                if (func_0012DA9C(unit))
                    D_801F36D0 = 0x34;
                else
                    D_801F36D0 = 0x24;
                D_8018F500 = map_unit_get_squad_leader_or_first_member(unit);
                D_801F3680 = -1;
                D_801F3674 = 2;
            }
            {
                u32 unit_flags;
                func_0010746C(unit);
                unit_flags = unit->flags;
                unit->words_7c[1] = -1;
                unit->words_7c[2] = -1;
                unit->bytes_90[2] = 0;
                unit->bytes_90[1] = 0;
                unit_flags &= ~0x800000U;
                unit_flags &= ~0x2000U;
                unit_flags |= 0x02000000;
                unit->flags = unit_flags;
            }
        } else {
            source_index = g_battle_side1_source.squad_index;
            other_index = g_battle_side0_source.squad_index;
            unit = g_map_unit_ptrs[source_index];
            code = D_8019367C[source_index];
            other = g_map_unit_ptrs[other_index];
            if (g_battle_clash_descriptor.flags & 0x40) {
                const u16 *row = D_801EDB18[0];
                u16 value;
                index = 0;
                if (*row != 0) {
                    /* KMC barrier: preserves loop weighting and read/compare backedge codegen. */
                    /* The original has a separate first comparison read. */
                    value = *(volatile u16 *)row;
                    do {
                        if (value != source_index) {
                            row += 4;
                            value = *row;
                            ++index;
                        } else {
                            break;
                        }
                    } while (value != 0);
                }
                code = ((const u16 *)D_801EDB18 + 1)[index * 4 + (s32)func_00022e60() % 3];
                if ((D_80193670 & 0x10) && func_0012DA10(other) && !func_0012DA9C(other) && code != 0) {
                    D_801F0DE0 = 30;
                    D_801F0DE8 = -1;
                    D_801F365D |= 1;
                    if (D_800E9C16 == 2 && func_0012DA10(other) && !func_001319F0(other) &&
                        !func_0012DA9C(other)) {
                        D_801F0E00 = other->squad_index;
                        D_8018F500 = map_unit_get_squad_leader_or_first_member(other);
                        D_801F36D0 = 0x1A0;
                        D_801F36A2 = code;
                        D_801F365D |= 4;
                    } else {
                        stage_map_open_item_panel(code);
                    }
                    func_00130E60(code, 0);
                    D_801E7D60 = 0;
                } else {
                    D_801F0DE0 = 0;
                    D_801F0DE8 = 0;
                    D_801F365D &= 0xFE;
                }
            } else if ((u32)(D_8018F481 - 45) < 2) {
                blocked = 0;
                if (!(unit->flags & 0x10)) {
                    u32 id = unit->squad_index;
                    if (id == 30) {
                        u32 flag_bits = D_801F0D2C->flags & 0x11;
                        blocked = flag_bits == 0;
                    } else if (id == 31) {
                        if (!(D_801F0D28->flags & 0x11))
                            blocked = 1;
                    } else if (!func_0012DA10(other)) {
                        blocked = 1;
                    } else if (func_0012DA9C(other)) {
                        blocked = 1;
                    }
                } else {
                    blocked = 1;
                }
                if (!blocked && (code & 0x7FFF) && (s32)func_00022e60() % 100 < 80) {
                    D_801F0DE0 = 30;
                    D_801F0DE8 = -1;
                    D_801F365D |= 1;
                    if (D_800E9C16 == 2 && func_0012DA10(other) && !func_001319F0(other) &&
                        !func_0012DA9C(other)) {
                        D_801F0E00 = other->squad_index;
                        D_8018F500 = map_unit_get_squad_leader_or_first_member(other);
                        D_801F36D0 = 0x1A0;
                        D_801F36A2 = code;
                        D_801F365D |= 4;
                    } else {
                        stage_map_open_item_panel(code);
                    }
                    func_00130E60(code, 0);
                    D_8019367C[source_index] = 0;
                    D_801E7D60 = 0;
                } else {
                    D_801F0DE0 = 0;
                    D_801F0DE8 = 0;
                    D_801F365D &= 0xFE;
                }
            } else if (func_0012DA10(other) && !func_0012DA9C(other) &&
                       ((((unit->flags >> 4) ^ 1) & 1) & (code != 0)) &&
                       source_index != 30 && (code & 0x7FFF) &&
                       (stage_is_id_3f_to_42() || (s32)func_00022e60() % 100 < 80)) {
                D_801F0DE8 = -1;
                D_801F0DE0 = 30;
                D_801F365D |= 1;
                if (D_800E9C16 == 2 && func_0012DA10(other) && !func_001319F0(other) &&
                    !func_0012DA9C(other)) {
                    D_801F0E00 = other->squad_index;
                    D_8018F500 = map_unit_get_squad_leader_or_first_member(other);
                    D_801F36D0 = 0x1A0;
                    D_801F36A2 = code;
                    D_801F365D |= 4;
                } else {
                    stage_map_open_item_panel(code);
                }
                func_00130E60(code, 0);
                D_8019367C[source_index] = 0;
                D_801E7D60 = 0;
            } else {
                D_801F0DE0 = 0;
                D_801F0DE8 = 0;
                D_801F365D &= 0xFE;
            }
        }
    } else if (state == 2) {
        D_801F0DE0 = 3;
        D_801F0FE0 = 1;
        D_801F0DE8 = 0;
        D_801F3658 = -1;
        D_801F365D |= 1;
    } else if (state == 3) {
        s32 *state_word = &D_801F0DE0;
        *state_word = 0;
        D_801F0DE8 = 0;
        if (func_0005c110(0x1D)) {
            s32 selection = g_battle_side0_source.squad_index;
            s32 result;
            u32 post_index;
            MapUnit *call_unit;
            /* KMC barrier: keeps state-word publication ahead of indexed unit load. */
            do {
                *state_word = 4;
                D_801F0DE8 = 0;
            } while (0);
            call_unit = g_map_unit_ptrs[selection];
            D_801F3658 = selection;
            D_801F365D |= 1;
            result = map_unit_get_command_menu_mode(call_unit);
            post_index = D_801F3658;
            D_801F0FE1 = result;
            D_801F0FDF = 5;
            D_801F0FE0 = 0;
            {
                /* Separate loads keep the three byte stores ahead of the flag update. */
                MapUnit **slot = g_map_unit_ptrs + post_index;
                u32 *flags = &(*slot)->flags;
                *flags &= ~0x10000000U;
            }
        }
    } else if (state == -1) {
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
    } else if (state == 5) {
        s32 selection = g_battle_side0_source.squad_index;
        MapUnit *call_unit;
        /* KMC barrier: keeps state-word publication ahead of indexed unit load. */
        do {
            D_801F0DE0 = 4;
            D_801F0DE8 = 0;
        } while (0);
        call_unit = g_map_unit_ptrs[selection];
        D_801F3658 = selection;
        D_801F365D |= 1;
        D_801F0FE1 = map_unit_get_command_menu_mode(call_unit);
        D_801F0FDF = 5;
        D_801F0FE0 = 2;
    }
    func_0005c090(0x1D, 0);
    D_801F0B90 = resource_load_decompressed(0x01DC873E);
    D_801F36C0 = resource_load_decompressed(0x01DCB92C);
    D_801F3614 = resource_load_decompressed(0x01DF7BF8);
    D_801F3654 = boot_command_stream_dispatch(0x0218E9B4, 25, -3, 0);
    D_801F0BCC = boot_command_stream_dispatch(0x0218E9B4, 25, -3, 5);
    D_801F0B58 = boot_command_stream_dispatch(0x0218E9B4, 23, -3, 0);
    D_801F0B5C = boot_command_stream_dispatch(0x0218E9B4, 23, -3, 1);
    D_801F0B60 = boot_command_stream_dispatch(0x0218E9B4, 23, -3, 2);
    D_801F0B64 = boot_command_stream_dispatch(0x0218E9B4, 23, -3, 3);
    D_801F0B68 = boot_command_stream_dispatch(0x0218E9B4, 23, -3, 4);
    D_801F0B6C = boot_command_stream_dispatch(0x0218E9B4, 23, -3, 5);
    D_801F0B70 = boot_command_stream_dispatch(0x0218E9B4, 23, -3, 6);
    D_801F0B74 = boot_command_stream_dispatch(0x0218E9B4, 23, -3, 7);
    stage_map_load_shared_sprite_textures();
    D_80214F68 = 0;
    D_801F39A0 = boot_command_stream_dispatch(0x0218E9B4, 3, -3, 0);
    D_801F4010 = boot_command_stream_dispatch(0x0218E9B4, 26, -3, 0);
    D_801F0B54 = boot_command_stream_dispatch(0x0218E9B4, 26, -3, 1);
    boot_command_stream_dispatch(0x02093576, 2, -3, 0);
    boot_command_stream_dispatch(0x02093576, 2, -3, 6);
    boot_command_stream_dispatch(0x02093576, 2, -4, 2);
    boot_command_stream_dispatch(0x02093576, 3, -4, 0);
    {
        u32 context = D_8018F481;
        D_801F3618 = -1;
        D_801F3660 = -1;
        D_80186FF0 = 0;
        if ((context & 0xFF) == 0x27) {
            D_801F361C = boot_command_stream_dispatch(0x021AF9F8, 1, -3, 2);
        } else if ((u32)(context - 0x2F) < 2 || (u32)(context - 0x3C) < 2) {
            D_801F361C = boot_command_stream_dispatch(0x021AF9F8, 1, -3, 0);
        } else if ((context & 0xFF) == 0x33) {
            D_801F361C = boot_command_stream_dispatch(0x021AF9F8, 1, -3, 1);
        } else {
            D_801F361C = 0;
        }
    }
    bcopy(D_801EB318, D_801F36D8, 0x200);
    if (D_8018F481 == 0xD) {
        if (func_0005c110(0xE)) {
            for (index = 7; index >= 0; --index)
                D_801F3706[index][0] = 0xFFFF;
        }
    } else if (D_8018F481 == 0x11) {
        if (func_0005c110(0xF)) {
            for (index = 7; index >= 0; --index)
                D_801F3706[index][0] = 0xFFFF;
        }
    }
    func_00101CE0();
    {
        StageCursor *current = D_801AB850;
        s32 column_offset = current->level * 4;
        s32 row_offset = D_8018F481 * 12;
        column_offset += row_offset;
        D_801F0BA0 = D_801E8240[column_offset];
        column_offset = current->level * 4;
        column_offset += row_offset;
        D_801F0BA1 = D_801E8240[column_offset + 1];
        column_offset = current->level * 4;
        column_offset += row_offset;
        D_801F0BA2 = D_801E8240[column_offset + 2];
        column_offset = current->level * 4;
        column_offset += row_offset;
        D_801F0BA3 = D_801E8240[column_offset + 3];
    }
    D_801F0CA8 = 0;
}
