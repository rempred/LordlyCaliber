#include "game/battle_scene_steps.h"
#include "game/battle_effect_updates.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_recruitment.h"

typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;
typedef s32 M2C_UNK;
typedef s8 M2C_UNK8;
typedef s16 M2C_UNK16;
typedef s32 M2C_UNK32;
typedef s64 M2C_UNK64;
void inventory_recount_equipped(void);
void func_0005a0f4(void);
void func_001F0B40(void);
void func_001FFE80(void);
void func_002071F4(void);
void func_00208D80(void);
void func_00208DC8(void *channel, s32 request);
void func_00208EB0(void);
void func_0020BD5C(s32 selector);
s32 func_0020BF6C(void);
s32 func_0020BF7C(void);
s32 battle_actor_is_side_one(void *);
void *battle_roster_lookup_actor(unsigned int index);
void func_00215CF0(void);
void func_00217BA8(void);
void func_0021840C(void);
void func_00218B58(void);
void battle_update_post_battle_rewards(void);
void func_0021A438(void);
void func_0021B0A0(void);
void func_0021B2E0(void);
void func_0021B438(void);
void battle_roster_reset_member_fatigue(void);
void battle_roster_write_back_members(void);
void func_002215D0(void);
s32 func_002224F4(void);
void func_0025FCB4(void);
M2C_UNK memset_00023780(void *, M2C_UNK);
extern u8 *volatile g_battle_scene_context;
extern u16 D_800E8100;
extern u8 D_800EB1F0[];
extern u8 D_80193670;
extern u8 D_80193671;
extern u8 D_80193672;
extern u8 D_80193673;
extern u8 D_801936E0;
extern u8 g_scenario_character_records[];
extern u8 g_battle_clash_descriptor;
extern u8 g_battle_side1_source;
extern u8 g_squad_records[];

u16 func_0021B894(s32 arg0) {
    s32 temp_a0_535;
    s32 var_a0_0;
    s32 var_a1_294;
    s32 actor_index;
    s32 var_v1_295;
    u16 temp_v1_276;
    u16 var_s3_33;
    s32 temp_s0_30;
    u8 temp_v0_156;
    u8 member_index;
    u8 last_secondary_class_id;
    u8 var_v0_378;
    u8 var_v0_417;
    void *temp_a0_234;
    void *temp_a0_80;
    void *prior_squad_source;
    BattleRosterRecord *temp_v0_341;
    BattleRosterRecord *temp_v0_399;
    void *actor;
    void *temp_v1_144;
    void *temp_v1_22;
    void *var_v0_150;
    u8 *scenario_roster_bytes;
    volatile u8 *flag_ptr;

    temp_v1_22 = g_battle_scene_context;
    temp_s0_30 = (*(u8 *)((s8 *)(temp_v1_22) + (0x6044)));
    var_s3_33 = 0;
    if ((s32) temp_s0_30 >= 9) {
        goto block_5;
    }
    if ((s32) temp_s0_30 >= 2) {
        goto block_23;
    }
    if (temp_s0_30 == 0) {
        goto block_11;
    }
    if (temp_s0_30 == 1) {
        goto block_18;
    }
    goto block_92;
block_5:
    if ((s32) temp_s0_30 >= 0xD) {
        goto block_9;
    }
    if ((s32) temp_s0_30 >= 0xB) {
        goto block_23;
    }
    if (temp_s0_30 == 0xA) {
        goto block_44;
    }
    goto block_92;
block_9:
    if (temp_s0_30 == 0x64) {
        goto block_91;
    }
    goto block_92;
block_11:
    func_00208D80();
    func_002071F4();
    func_001F0B40();
    if (!(D_800E8100 & 0x1000)) {
        goto block_17;
    }
    if (func_0020BF7C() != 0) {
        goto block_17;
    }
    if (D_801936E0 != 0) {
        goto block_17;
    }
    temp_a0_80 = g_battle_scene_context;
    if ((*(u8 *)((s8 *)(temp_a0_80) + (0x6044))) != 1) {
        goto block_17;
    }
    if ((*(u8 *)((s8 *)((temp_a0_80 + (*(u8 *)((s8 *)(temp_a0_80) + (0x6072))))) + (0x606E))) != 0) {
        goto block_17;
    }
    g_battle_clash_descriptor = (u8) (g_battle_clash_descriptor ^ 0x20);
    func_00208DC8(D_800EB1F0, 0x2D6);
block_17:
    func_0021B0A0();
    func_002215D0();
    func_00226AFC();
    func_0025FCB4();
    func_0021B438();
    func_0021B2E0();
    func_001FFE80();
    func_001F1E18();
    func_0005a0f4();
    func_00208EB0();
    goto block_92;
block_18:
    func_00208D80();
    func_00215CF0();
    func_002071F4();
    func_001F0B40();
    if (!(D_800E8100 & 0x1000)) {
        goto block_42;
    }
    if (func_0020BF7C() != 0) {
        goto block_42;
    }
    if (D_801936E0 != 0) {
        goto block_42;
    }
    temp_v1_144 = g_battle_scene_context;
    if ((*(u8 *)((s8 *)(temp_v1_144) + (0x6044))) != temp_s0_30) {
        goto block_42;
    }
    var_v0_150 = temp_v1_144 + (*(u8 *)((s8 *)(temp_v1_144) + (0x6072)));
    goto block_40;
block_23:
    func_00208D80();
    temp_v0_156 = (*(u8 *)((s8 *)g_battle_scene_context + (0x6044)));
    if ((u32) (temp_v0_156 - 2) >= 0xBU) {
        goto block_34;
    }
    switch (temp_v0_156) {
case 2:
    func_00217BA8();
    goto block_34;
case 3:
    func_0021840C();
    goto block_34;
case 4:
    func_00218B58();
    goto block_34;
case 5:
    battle_update_post_battle_rewards();
    goto block_34;
case 6:
    battle_update_persuasion_sequence();
    goto block_34;
case 7:
    func_00219F0C();
    goto block_34;
case 8:
    func_0021A438();
    goto block_34;
case 11:
    func_0021A5C8();
    goto block_34;
case 12:
    func_0021A9B4();
    }
block_34:
    func_002071F4();
    func_001F0B40();
    if ((*(s32 *)((s8 *)g_battle_scene_context + (0x604C))) & 1) {
        goto block_43;
    }
    if (!(D_800E8100 & 0x1000)) {
        goto block_42;
    }
    if (func_0020BF7C() != 0) {
        goto block_42;
    }
    if (D_801936E0 != 0) {
        goto block_42;
    }
    temp_a0_234 = g_battle_scene_context;
    if ((*(u8 *)((s8 *)(temp_a0_234) + (0x6044))) != 1) {
        goto block_42;
    }
    var_v0_150 = temp_a0_234 + (*(u8 *)((s8 *)(temp_a0_234) + (0x6072)));
block_40:
    if ((*(u8 *)((s8 *)(var_v0_150) + (0x606E))) != 0) {
        goto block_42;
    }
    g_battle_clash_descriptor = (u8) (g_battle_clash_descriptor ^ 0x20);
    func_00208DC8(D_800EB1F0, 0x2D6);
block_42:
    func_0021B0A0();
    func_002215D0();
    func_00226AFC();
    func_0025FCB4();
    func_0021B438();
    func_0021B2E0();
    func_001FFE80();
block_43:
    func_001F1E18();
    func_00208EB0();
    goto block_92;
block_44:
    temp_v1_276 = (*(u16 *)((s8 *)(temp_v1_22) + (0x606A)));
    *(s8 *)0x801CEAAB = 0;
    *(s8 *)0x801CEAAA = 0;
    *(s8 *)0x801CEAA9 = 0;
    *(s8 *)0x801CEAA8 = 0;
    var_s3_33 = 2;
    if (temp_v1_276 & 0x800) {
        goto block_52;
    }
    var_s3_33 = 1;
    if (temp_v1_276 != 0) {
        goto block_52;
    }
    if (func_0020BF6C() != 0) {
        var_a0_0 = 1;
        var_a1_294 = 0;
        var_v1_295 = 0x38;
loop_48:
        var_a0_0 += 1;
        var_a1_294 += (*(u8 *)((s8 *)((var_v1_295 + 0x80190000)) + (0x3BD1))) != 0;
        var_v1_295 += 0x38;
        if (var_a0_0 < 0x64) {
            goto loop_48;
        }
        var_s3_33 = 5;
        if (var_a1_294 >= 0x5F) {
            var_s3_33 = 6;
        }
    } else {
        var_s3_33 = 5;
    }
block_52:
    if ((*(u16 *)((s8 *)g_battle_scene_context + (0x6068))) != 0) {
        goto block_54;
    }
    flag_ptr = &D_80193672;
    *flag_ptr = (u8) (*flag_ptr | 1);
block_54:
    if ((*(u16 *)((s8 *)g_battle_scene_context + (0x6068))) != 1) {
        goto block_56;
    }
    flag_ptr = &D_80193673;
    *flag_ptr = (u8) (*flag_ptr | 1);
block_56:
    flag_ptr = &D_80193670;
    *flag_ptr = (u8) (*flag_ptr | 1);
    temp_v0_341 = battle_roster_find_first_side_zero_with_flag_9();
    if (temp_v0_341 == 0) {
        goto block_69;
    }
    if ((temp_v0_341->hp) != 0) {
        goto block_60;
    }
    if ((*(u8 *)((s8 *)g_battle_scene_context + (0x6089))) & 4) {
        goto block_60;
    }
    D_80193672 = (u8) (D_80193672 | 2);
    goto block_69;
block_60:
    if (temp_v0_341 == 0) {
        goto block_69;
    }
    if (battle_actor_has_flag_1(temp_v0_341) == 0) {
        goto block_64;
    }
    if ((*(u8 *)((s8 *)g_battle_scene_context + (0x6089))) & 4) {
        goto block_64;
    }
    flag_ptr = &D_80193672;
    var_v0_378 = *flag_ptr | 4;
    goto block_68;
block_64:
    if (temp_v0_341 == 0) {
        goto block_69;
    }
    if (battle_actor_has_flag_1(temp_v0_341) != 0) {
        goto block_69;
    }
    if (!((*(u8 *)((s8 *)g_battle_scene_context + (0x6089))) & 4)) {
        goto block_69;
    }
    flag_ptr = &D_80193672;
    var_v0_378 = *flag_ptr | 8;
block_68:
    *flag_ptr = var_v0_378;
block_69:
    temp_v0_399 = battle_roster_find_first_side_one_with_flag_9();
    if (temp_v0_399 == 0) {
        goto block_82;
    }
    if ((temp_v0_399->hp) != 0) {
        goto block_73;
    }
    if ((*(u8 *)((s8 *)g_battle_scene_context + (0x608A))) & 4) {
        goto block_73;
    }
    flag_ptr = &D_80193673;
    var_v0_417 = *flag_ptr | 2;
    goto block_81;
block_73:
    if (temp_v0_399 == 0) {
        goto block_82;
    }
    if (battle_actor_has_flag_1(temp_v0_399) == 0) {
        goto block_77;
    }
    if ((*(u8 *)((s8 *)g_battle_scene_context + (0x608A))) & 4) {
        goto block_77;
    }
    flag_ptr = &D_80193673;
    var_v0_417 = *flag_ptr | 4;
    goto block_81;
block_77:
    if (temp_v0_399 == 0) {
        goto block_82;
    }
    if (battle_actor_has_flag_1(temp_v0_399) != 0) {
        goto block_82;
    }
    if (!((*(u8 *)((s8 *)g_battle_scene_context + (0x608A))) & 4)) {
        goto block_82;
    }
    flag_ptr = &D_80193673;
    var_v0_417 = *flag_ptr | 8;
block_81:
    *flag_ptr = var_v0_417;
block_82:
    if (func_0020BF6C() == 0) {
        goto block_90;
    }
    for (actor_index = 0; actor_index < 0x14; actor_index++) {
        actor = battle_roster_lookup_actor(actor_index);
        if (actor == 0) {
            continue;
        }
        if (battle_actor_is_side_one(actor) == 0) {
            continue;
        }
        if (battle_actor_is_absent_or_has_flag_0(actor) != 0) {
            continue;
        }
        if (battle_actor_has_flag_1(actor) == 0) {
            break;
        }
    }
    if (actor_index < 0x14) {
        goto block_90;
    }
    flag_ptr = &D_80193670;
    *flag_ptr = (u8) (*flag_ptr | 0x10);
block_90:
    inventory_recount_equipped();
    battle_roster_reset_member_fatigue();
    func_0020BD5C(0x64);
    goto block_92;
block_91:
    return (*(u16 *)((s8 *)(temp_v1_22) + (0x606C)));
block_92:
    if (var_s3_33 == 0) {
        goto block_100;
    }
    battle_roster_write_back_members();
    func_002224F4();
    if (func_0020BF6C() == 0) {
        goto block_99;
    }
    last_secondary_class_id = 0;
    temp_s0_30 = 0;
    /* The source index is still needed here, before the byte is reused for the class ID. */
    scenario_roster_bytes = g_scenario_character_records;
    prior_squad_source = (g_battle_side1_source * 0x19) + g_squad_records;
    for (; (u32) temp_s0_30 < 5U; temp_s0_30++) {
        member_index = (*(u8 *)((s8 *)(prior_squad_source + temp_s0_30) + (2)));
        if (member_index == 0) {
            continue;
        }
        temp_a0_535 = member_index * 0x34;
        last_secondary_class_id = g_scenario_character_records[temp_a0_535 + 0x12];
        temp_a0_535 += (s32) scenario_roster_bytes;
        memset_00023780((void *) temp_a0_535, 0x34);
    }
    memset_00023780(prior_squad_source, 0x19);
    D_80193671 = 0;
    g_battle_side1_source = last_secondary_class_id;
block_99:
    (*(u16 *)((s8 *)g_battle_scene_context + (0x606C))) = var_s3_33;
block_100:
    return var_s3_33;
}
