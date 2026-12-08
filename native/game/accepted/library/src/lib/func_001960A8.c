#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/ovl03_terrain_height.h"
#include "game/stage_map_site.h"
#include "game/unit_record_lookup.h"

#include "game/boot_command_stream.h"
#include "game/character_record.h"
#include "game/character_template.h"
#include "game/record_name_selection.h"

extern unsigned char D_8018F481_check1[];
extern unsigned char D_8018F481_check2[];
extern unsigned char D_8018F481_check3[];
extern unsigned char D_8018F481_check4[];
extern unsigned char D_80187CA1_second[];
extern unsigned char D_801F1035_second[];
extern unsigned char D_800E7AB9[];
extern unsigned char D_800E7AC6[];
extern unsigned char D_80187C42[];
extern unsigned char D_80187C44[];
extern unsigned char D_80187C46[];
extern unsigned char D_80187C48[];
extern unsigned char D_80187C64[];
extern unsigned char D_80187CA1[];
extern unsigned char D_8018A9F2[];
extern unsigned char D_8018F481[];
extern unsigned char D_80190F81[];
extern unsigned char D_80190F82[];
extern unsigned char D_8019367C[];
extern unsigned char D_801936AC[];
extern unsigned char g_item_inventory[];
extern unsigned char D_80193BD1[];
extern unsigned char D_80193BD2[];
extern unsigned char D_80193BD3[];
extern unsigned char D_80193BEA[];
extern unsigned char D_80193BEC[];
extern unsigned char D_80193BEE[];
extern unsigned char D_80193BF0[];
extern unsigned char D_80193C09[];
extern unsigned char D_801953F2[];
extern unsigned char D_80195571[];
extern unsigned char D_80195572[];
extern unsigned char D_80195573[];
extern unsigned char D_8019558A[];
extern unsigned char D_8019558C[];
extern unsigned char D_8019558E[];
extern unsigned char D_80195590[];
extern unsigned char D_80195592[];
extern unsigned char D_80195593[];
extern unsigned char D_801969B9[];
extern unsigned char D_801969BA[];
extern unsigned char D_801969BB[];
extern unsigned char D_801969BC[];
extern unsigned char D_801969BD[];
extern unsigned char D_801969BE[];
extern unsigned char D_801969BF[];
extern unsigned char D_801969C0[];
extern unsigned char D_801969C1[];
extern unsigned char D_801969C2[];
extern unsigned char g_stage_clock_hour[];
extern unsigned char D_80196A2E[];
extern unsigned char D_80196A2F[];
extern unsigned char D_80196AA4[];
extern unsigned char g_equipment_inventory[];
extern unsigned char D_801971F1[];
extern unsigned char D_801971F2[];
extern unsigned char D_801971FC[];
extern unsigned char D_801971FD[];
extern unsigned char D_80197207[];
extern unsigned char D_801974DE[];
extern unsigned char g_character_roster_order[];
extern unsigned char D_801E7E16[];
extern unsigned char g_map_unit_ptrs[];
extern unsigned char D_801F0D24[];
extern unsigned char D_801F0D28[];
extern unsigned char D_801F0D98[];
extern unsigned char D_801F0E0C[];
extern unsigned char D_801F0E0D[];
extern unsigned char D_801F0E18[];
extern unsigned char D_801F0E19[];
extern unsigned char D_801F0E1A[];
extern unsigned char D_801F0E1B[];
extern unsigned char D_801F0E1C[];
extern unsigned char D_801F0E1D[];
extern unsigned char D_801F0E1E[];
extern unsigned char D_801F0E1F[];
extern unsigned char D_801F0E20[];
extern unsigned char D_801F0E21[];
extern unsigned char D_801F0E22[];
extern unsigned char D_801F0EBA[];
extern unsigned char D_801F0EBE[];
extern unsigned char D_801F0EBF[];
extern unsigned char D_801F0EC0[];
extern unsigned char D_801F0EC1[];
extern unsigned char D_801F0EC2[];
extern unsigned char D_801F0EC3[];
extern unsigned char D_801F0EC4[];
extern unsigned char D_801F0EC5[];
extern unsigned char D_801F0EC6[];
extern unsigned char D_801F0EC7[];
extern unsigned char D_801F0EC8[];
extern unsigned char D_801F0EC9[];
extern unsigned char D_801F0ECA[];
extern unsigned char D_801F0ECB[];
extern unsigned char D_801F0ECC[];
extern unsigned char D_801F0ECD[];
extern unsigned char D_801F0ECE[];
extern unsigned char D_801F0ECF[];
extern unsigned char D_801F0FE2[];
extern unsigned char D_801F0FE4[];
extern unsigned char D_801F1004[];
extern unsigned char D_801F1014[];
extern unsigned char D_801F1024[];
extern unsigned char D_801F1035[];
extern unsigned char D_801F1036[];
extern unsigned char D_801F1037[];
extern unsigned char D_801F1080[];
extern unsigned char D_801F2640[];
extern unsigned char D_801F2700[];
extern unsigned char D_802172BC[];
extern unsigned char D_802172D0[];

typedef struct LoaderBytes17 { unsigned char bytes[17]; } LoaderBytes17;
extern LoaderBytes17 D_80195560_copy, D_80193BC0_copy, D_802172D0_copy_a, D_802172D0_copy_b;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;
typedef s32 M2C_UNK;
typedef struct RuntimeUnit RuntimeUnit;
typedef s8 M2C_UNK8;
typedef s16 M2C_UNK16;
typedef s32 M2C_UNK32;
typedef s64 M2C_UNK64;
s32 func_0005c110(M2C_UNK);
extern void func_00121DA8(RuntimeUnit *unit);
void func_00128E80(void);
u8 func_001291B4(u8 *);
void func_0012967C(s32);
s32 func_00130794(void);
extern void func_00130E60(u16, u8);
void func_00131B50(u16);
void func_00195D9C(u8, u8, u8, u8);
M2C_UNK func_801CC480(void *, f32, f32, f32, s32);
M2C_UNK memset_00023780(M2C_UNK, M2C_UNK);

void func_001960A8(void) {
    f32 position[3];
    f32 divisor;
    f32 maxX, maxY, firstMaxY, firstMaxX;
    void *bounds;
    s32 count;
    u8 *section1;
    u8 *templates;
    s32 priorGroup;
    s32 placementX;
    s32 index;
    void *cursor0;
    void *cursor1;
    s16 offset;
    s32 hi, lo;
    s32 sp88;
    s32 flagComparison;
    s32 activeValue;
    u8 headerScenario;
    s32 resourceOne, resourceMask;
    u16 *healthLevel;
    s32 dropValue;
    s32 healthValue;
    void *rowDrops;
    u16 templateId;
    s32 scenarioId;
    M2C_UNK var_a0_1417;
    f32 temp_f4_752;
    f32 temp_f4_762;
    f32 temp_f4_771;
    f32 temp_f6_761;
    f32 temp_f6_808;
    f32 temp_f8_802;
    f32 var_a1_788;
    f32 var_a2_789;
    f32 var_f0_894;
    s32 *temp_v1_1061;
    s32 *temp_v1_1068;
    s32 *temp_v1_1107;
    s32 temp_a0_1019;
    s32 temp_a0_651;
    s32 temp_a1_964;
    s32 temp_s0_1234;
    s32 temp_s1_1240;
    s32 temp_t2_625;
    s32 temp_v0_1076;
    s32 temp_v0_1115;
    s32 temp_v0_864;
    s32 temp_v0_883;
    s32 temp_v1_932;
    s32 var_a0_1191;
    s32 var_a2_952;
    s32 var_s0_1138;
    s32 var_s0_1183;
    u8 *group_row;
    s32 var_s1_403;
    s32 var_s1_565;
    s32 var_s2_1301;
    s32 var_s2_609;
    s32 var_s5_1216;
    u32 var_s6_610;
    s32 var_s7_1294;
    s32 var_v0_997;
    s32 var_v1_1307;
    s32 var_v1_169;
    u8 *section3Count;
    s32 var_v1_241;
    s32 var_v1_975;
    s32 new_character_index;
    s32 var_s7_947;
    s32 var_v0_1010;
    u16 *temp_a3_70;
    u16 *var_a2_71;
    u8 *temp_v0_59;
    u8 *temp_v0_605;
    u8 *var_a0_585;
    u8 *var_s2_1224;
    u8 *var_s3_1215;
    s32 var_s4_619;
    u8 *var_s5_1296;
    u8 *var_v1_1192;
    s32 temp_a0_1227;
    s32 temp_a0_960;
    s32 temp_s3_1299;
    s32 temp_t2_236;
    s32 temp_t2_608;
    s32 temp_v0_156;
    s32 temp_v0_162;
    s32 temp_v0_411;
    s32 starting_level_52;
    s32 starting_level_56;
    s32 temp_v0_62;
    s32 temp_v0_634;
    s32 temp_v0_990;
    s32 temp_v1_138;
    s32 temp_v1_429;
    u8 temp_v1_587;
    s32 temp_v1_711;
    s32 temp_v1_840;
    s32 temp_v1_880;
    s32 temp_v1_957;
    s32 secondary_class_id_52;
    s32 secondary_class_id_56;
    s32 var_s7_620;
    s32 var_s8_613;
    void *temp_a1_74;
    void *temp_a1_79;
    void *temp_a1_84;
    void *temp_a1_90;
    CharacterRecord56 *new_character;
    void *temp_s0_244;
    void *temp_s0_249;
    void *temp_s0_254;
    void *temp_s0_259;
    void *temp_s0_264;
    void *temp_s0_269;
    void *temp_s0_274;
    void *temp_s0_279;
    void *temp_s0_284;
    void *temp_s0_289;
    void *temp_s0_294;
    void *temp_s0_299;
    void *temp_s0_304;
    void *temp_s0_309;
    void *temp_s0_314;
    void *temp_s0_319;
    void *temp_s1_172;
    void *temp_s1_177;
    void *temp_s1_182;
    void *temp_s1_187;
    void *temp_s1_192;
    void *temp_s1_197;
    void *temp_s1_202;
    void *temp_s1_207;
    void *temp_s2_117;
    void *temp_s2_121;
    void *temp_s2_125;
    void *temp_s2_129;
    void *temp_v0_24;
    u32 var_a1_425;
    void *var_a1_63;
    void *var_s2_27;

    temp_v0_24 = (*(void **)((s8 *)(((*(u8 *)((u32)D_800E7AC6) * 4) + ((u32)D_800E7AC6))) + (-0x36)));
    offset = (*(s16 *)((s8 *)(temp_v0_24) + (0)));
    var_s2_27 = 0;
    if (offset != 0) {
        var_s2_27 = temp_v0_24 + offset;
    }
    offset = (*(s16 *)((s8 *)(temp_v0_24) + (2)));
    section1 = 0;
    if (offset != 0) {
        section1 = temp_v0_24 + offset;
    }
    offset = (*(s16 *)((s8 *)(temp_v0_24) + (4)));
    cursor0 = 0;
    if (offset != 0) {
        cursor0 = temp_v0_24 + offset;
    }
    offset = (*(s16 *)((s8 *)(temp_v0_24) + (6)));
    cursor1 = 0;
    if (offset != 0) {
        cursor1 = temp_v0_24 + offset;
    }
    if (var_s2_27 != 0) {
        headerScenario = *(u8 *)D_8018F481;
        temp_v1_429 = headerScenario << 1;
        temp_v1_429 += headerScenario;
        temp_v1_429 <<= 2;
        var_a1_63 = boot_command_stream_dispatch(0x021AF9F8, 0, -3, *(u8 *)(D_801E7E16 + temp_v1_429));
        index = 0;
        temp_v0_62 = *(u8 *)var_a1_63++;
        *(u8 *)((u32)D_801F0FE2) = temp_v0_62;
        if (temp_v0_62 != 0) {
            resourceOne = 1;
            resourceMask = 0x8000;
            temp_a3_70 = (u16 *)(D_801F0FE2 + 2);
            var_a2_71 = temp_a3_70;
            do {
                *(u8 *)(((u32)D_801F1024) + index) = *(u8 *)var_a1_63++;
                *(u8 *)(((u32)D_801F1004) + index) = *(u8 *)var_a1_63++;
                *(u8 *)(((u32)D_801F1014) + index) = *(u8 *)var_a1_63++;
                if (*(u8 *)var_a1_63++ == resourceOne) {
                    *var_a2_71 = resourceMask;
                } else {
                    *var_a2_71 = 0;
                }
                hi = *(u8 *)var_a1_63++;
                lo = *(u8 *)var_a1_63++;
                *var_a2_71 += (hi << 8) + lo;
                index++;
                var_a2_71++;
            } while (index < *((u8 *)temp_a3_70 - 2));
        }
        boot_command_stream_resource_node_dispatch(0x021AF9F8, 0, -0x11);
        *(u8 *)D_801F1035 = *(u8 *)var_s2_27++;
        *(u8 *)D_801F1036 = *(u8 *)var_s2_27++;
        *(u8 *)D_801F1037 = *(u8 *)var_s2_27++;
        *(s16 *)g_stage_clock_hour = *(u8 *)var_s2_27++;
        temp_v0_62 = *(u8 *)var_s2_27++;
        *(u8 *)D_80196A2F = 0;
        *(u8 *)D_80196A2E = temp_v0_62;
        temp_v1_138 = *(u8 *)var_s2_27;
        *(u8 *)D_801F0E0C = temp_v1_138;
        *(u8 *)D_801F0E0D = *((u8 *)var_s2_27 + 1);
        if (temp_v1_138 == 0) {
            *(u8 *)0x801F0E0C = 0xFF;
        }
    } else {
        (*(u8 *)((s8 *)((void *)((u32)D_801F1035)) + (0))) = 1U;
    }
    var_v1_169 = (u32)D_801F1035;
    temp_v0_156 = *(u8 *)var_v1_169;
    *(u8 *)((u32)D_80196AA4) = temp_v0_156;
    *(u8 *)((u32)D_801936AC) = temp_v0_156;
    if (cursor1 != 0) {
        temp_v0_162 = *(u8 *)cursor1;
        cursor1 = cursor1 + 1;
        *(u8 *)((u32)D_801F0E18) = temp_v0_162;
        index = 0;
        if (temp_v0_162 != 0) {
            section3Count = (u8 *)(var_v1_169 - 0x21D);
            var_v1_169 = 0;
            do {
                *(u8 *)(((u32)D_801F0E19) + var_v1_169) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1A) + var_v1_169) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1B) + var_v1_169) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1C) + var_v1_169) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1D) + var_v1_169) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1E) + var_v1_169) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E1F) + var_v1_169) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E20) + var_v1_169) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E21) + var_v1_169) = *(u8 *)cursor1++;
                *(u8 *)(((u32)D_801F0E22) + var_v1_169) = *(u8 *)cursor1++;
                index++;
                var_v1_169 += 10;
            } while (index < *section3Count);
        }
        *(s16 *)((u32)D_801F0EBA) = 0;
    } else {
        *(u8 *)((u32)D_801F0E18) = 0U;
    }
    if (cursor0 != 0) {
        count = *(u8 *)cursor0;
        cursor0 = cursor0 + 1;
        index = 0;
        if (count != 0) {
            var_v1_241 = 0;
            do {
                *(u8 *)(((u32)D_801F0EBE) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EBF) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC0) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC1) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC2) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC3) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC4) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC5) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC6) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC7) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC8) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0EC9) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECA) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECB) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECC) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECD) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECE) + var_v1_241) = *(u8 *)cursor0++;
                *(u8 *)(((u32)D_801F0ECF) + var_v1_241) = *(u8 *)cursor0++;
                index++;
                var_v1_241 += 18;
            } while (index < count);
        }
    }
    if (func_00130794() != 0) {
        memset_00023780(((u32)&g_player_soldier_pool), 0x16C);
        memset_00023780(((u32)g_player_character_records), 0x15E0);
        memset_00023780(((u32)g_squad_records), 0x2EE);
        memset_00023780(((u32)g_legion_records), 0x6E);
        memset_00023780(((u32)g_character_roster_order), 0x64);
        memset_00023780(((u32)g_army_squad_order), 0x1E);
        memset_00023780(((u32)g_army_legion_order), 0xA);
        memset_00023780(((u32)g_item_inventory), 0xA0);
        memset_00023780(((u32)g_equipment_inventory), 0x458);
        memset_00023780(((u32)&g_scenario_soldier_pool), 0x16C);
        memset_00023780(((u32)g_scenario_character_records), 0x1450);
        memset_00023780(((u32)g_squad_records + 0x2EE), 0x1F4);
        memset_00023780(((u32)D_801F1080), 0x1680);
        memset_00023780(((u32)g_map_unit_ptrs), 0x78);
        index = 0x1D;
        cursor0 = (s32 *)((u32)g_map_unit_ptrs + 0x74);
        var_s1_403 = ((u32)D_801F1080 + 0x15C0);
        do {
            *(s32 *)cursor0 = var_s1_403;
            cursor0 -= 4;
            index -= 1;
            var_s1_403 -= 0xC0;
        } while (index >= 0);
        temp_v0_411 = *(u8 *)((u32)D_8018F481);
        temp_v1_429 = (temp_v0_411 == 0x3F) | (temp_v0_411 == 0x41);
        temp_v0_411 = 1;
        if (temp_v1_429 == 0) {
            temp_v0_411 = 2;
        }
        *(s8 *)((u32)D_8018A9F2) = temp_v0_411;
    }
    var_a1_63 = D_80187C64;
    if (var_a1_63) {
        temp_v0_62 = *(u16 *)var_a1_63;
    } else {
        temp_v0_62 = *(u16 *)var_a1_63;
    }
    healthLevel = (u16 *)D_801F1035;
    temp_v1_429 = *(u8 *)healthLevel;
    temp_a0_651 = (s32)D_801953F2;
    *(u16 *)temp_a0_651 = temp_v0_62;
    if ((u32)temp_v1_429 >= 2) {
        index = 0;
        if (temp_v1_429 - 1 > 0) {
            var_a1_63 = (void *)(s32)*(u8 *)(var_a1_63 + 2);
health_iteration:
            {
                healthValue = *(u16 *)temp_a0_651;
                index++;
                temp_v1_429 = *(u8 *)healthLevel;
                healthValue++;
                temp_v0_62 = (s32)var_a1_63 + healthValue;
                temp_v1_429--;
                temp_v1_429 = index < temp_v1_429;
                *(u16 *)temp_a0_651 = temp_v0_62;
            }
            if (temp_v1_429) goto health_iteration;
        }
    }
    if (func_00130794() != 0) {
        *(u16 *)((u32)D_80190F82) = *(u16 *)((u32)D_801953F2);
    }
    /* Initialize slot zero with the scene's class and level inputs. */
    memset_00023780(((u32)g_scenario_character_records), 0x34);
    secondary_class_id_52 = *(u8 *)((u32)D_80187CA1);
    D_80195560_copy = D_802172D0_copy_a;
    *(s8 *)((u32)D_80195571) = 1;
    if (secondary_class_id_52 == 0) {
        secondary_class_id_52 = 1;
    }
    starting_level_52 = (*(u8 *)((s8 *)((void *)((u32)D_801F1035)) + (0)));
    character_init_stats_to_level(&g_scenario_character_records[0], (*(u8 *)((u32)D_80195572) = secondary_class_id_52, *(u8 *)((u32)D_80195573) = starting_level_52));
    *(s16 *)((u32)D_8019558A) = 0;
    *(s16 *)((u32)D_8019558C) = 0;
    *(s16 *)((u32)D_8019558E) = 0;
    *(s16 *)((u32)D_80195590) = 0;
    *(s8 *)((u32)D_80195592) = 0;
    *(s8 *)((u32)D_80195593) = 0;
    if (func_00130794() != 0) {
        memset_00023780(((u32)g_player_character_records), 0x38);
        secondary_class_id_56 = *(u8 *)((u32)D_80187CA1_second);
        D_80193BC0_copy = D_802172D0_copy_b;
        *(s8 *)((u32)D_80193BD1) = 1;
        if (secondary_class_id_56 == 0) {
            secondary_class_id_56 = 1;
        }
        starting_level_56 = (*(u8 *)((s8 *)((void *)((u32)D_801F1035_second)) + (0)));
        character_init_stats_to_level(&g_player_character_records[0].record, (*(u8 *)((u32)D_80193BD2) = secondary_class_id_56, *(u8 *)((u32)D_80193BD3) = starting_level_56));
    }
    var_s1_565 = ((u32)D_801F2700);
    memset_00023780(((u32)D_801F2700), 0xF00);
    cursor0 = (s32 *)((u32)D_801F0D28);
    memset_00023780(((u32)D_801F0D28), 0x50);
    index = 0x1E;
    do {
        *(s32 *)cursor0 = var_s1_565;
        cursor0 += 4;
        index += 1;
        var_s1_565 += 0xC0;
    } while (index < 0x32);
    index = 0;
    flagComparison = 0x81;
    temp_a0_651 = (s32)D_801969B9;
    do {
        temp_v1_587 = *(u8 *)temp_a0_651;
        index += 1;
        if ((temp_v1_587 & 0x81) == flagComparison) {
            *(u8 *)temp_a0_651 = temp_v1_587 & 0xFE;
        }
        temp_a0_651 += 0xB;
    } while (index < 0xA);
    if (section1 != 0) {
        priorGroup = 0;
        placementX = 0;
        temp_v0_605 = boot_command_stream_dispatch(0x021AE74C, 0, -3, 0U);
        temp_t2_608 = *section1;
        var_s2_609 = 0;
        var_s6_610 = 0;
        count = (s32) temp_t2_608;
        var_s8_613 = 0;
        templates = temp_v0_605;
        section1 += 1;
        temp_t2_625 = temp_t2_608 & (0 - (func_0005c110(0x11) == 0));
        var_s4_619 = (s32)section1;
        var_s7_620 = 0;
        index = 0;
        count = temp_t2_625;
        if (temp_t2_625 != 0) {
            bounds = (f32 *)D_801F0D98;
            divisor = 256.0f;
            rowDrops = D_8019367C;
            cursor0 = (void *)(var_s4_619 + 2);
first_row:
            {
                temp_v0_634 = *(u8 *)var_s4_619;
                if (temp_v0_634 != 0) {
                    if (var_s7_620 != temp_v0_634) {
                        placementX = ((u8 *)cursor0)[3];
                        var_s8_613 = ((u8 *)cursor0)[4];
                        var_s7_620 = temp_v0_634;
                    }
                } else {
                    var_s7_620 = 0;
                }
                temp_a0_651 = ((u8 *)cursor0)[1] << 8;
                templateId = ((u8 *)cursor0)[2] | temp_a0_651;
                scenarioId = *(u8 *)D_8018F481_check1;
                if ((scenarioId == 0x15) & (templateId == 0x1D6)) {
                    (*(u8 *)((s8 *)(cursor0) + (0))) |= 0x80;
                }
                scenarioId = *(u8 *)D_8018F481_check2;
                if ((scenarioId == 0x1B) & (templateId == 0x15E)) {
                    (*(u8 *)((s8 *)(cursor0) + (0))) |= 0x80;
                }
                scenarioId = *(u8 *)D_8018F481_check3;
                if ((scenarioId == 0x2A) & (templateId == 0x174)) {
                    (*(u8 *)((s8 *)(cursor0) + (0))) |= 0x80;
                }
                scenarioId = *(u8 *)D_8018F481_check4;
                if ((scenarioId == 4) & (templateId == 0x205)) {
                    (*(u8 *)((s8 *)(cursor0) + (0))) |= 0x80;
                }
                func_001957D0((const CharacterTemplate *)(templates + (templateId - 1) * 0x23),
                              *(u8 *)cursor0);
                temp_v1_711 = (*(u8 *)((s8 *)(cursor0) + (0))) & 0x7F;
                (*(u8 *)((s8 *)(cursor0) + (0))) = temp_v1_711;
                (*(u8 *)(D_801971FC + ((temp_v1_711 * 0x19)))) = (u8) (*(u8 *)((s8 *)(cursor0) + (9)));
                (*(s8 *)(D_80197207 + (((*(u8 *)((s8 *)(cursor0) + (0))) * 0x19)))) = (s8) ((*(u8 *)((s8 *)(cursor0) + (8))) - 1);
                func_0012967C((*(u8 *)((s8 *)(cursor0) + (0))));
                cursor1 = (*(void **)((s8 *)((((*(u8 *)((s8 *)(cursor0) + (0))) * 4) + 0x801F0000)) + (0xCB0)));
                (*(u8 *)((s8 *)(cursor1) + (0xBA))) = (u8) (*(u8 *)((s8 *)(cursor0) + (6)));
                (*(u8 *)((s8 *)(cursor1) + (0xBB))) = (u8) (*(u8 *)((s8 *)(cursor0) + (7)));
                if (var_s7_620 == 0) {
                    if ((*(u8 *)((s8 *)(cursor0) + (4))) == 0) {
                        func_0012EA80_row((*(u8 *)((s8 *)(cursor0) + (3))) - 1, position);
                    } else {
                        firstMaxX = ((f32 *)bounds)[2];
                        temp_f4_752 = ((f32 *)bounds)[0];
                        firstMaxX -= temp_f4_752;
                        firstMaxX *= (f32) (*(u8 *)((s8 *)(cursor0) + (3)));
                        firstMaxX /= divisor;
                        temp_f6_761 = temp_f4_752 + firstMaxX;
                        firstMaxY = ((f32 *)bounds)[3];
                        temp_f4_762 = ((f32 *)bounds)[1];
                        firstMaxY -= temp_f4_762;
                        position[0] = temp_f6_761;
                        firstMaxY *= (f32) (*(u8 *)((s8 *)(cursor0) + (4)));
                        firstMaxY /= divisor;
                        temp_f4_771 = temp_f4_762 + firstMaxY;
                        position[2] = temp_f4_771;
                        if ((*(s32 *)((s8 *)(cursor1) + (0x70))) == 1) {
                            position[1] = func_000F3428(*(u8 *)((u32)D_800E7AB9), temp_f6_761, temp_f4_771);
                        } else {
                            position[1] = func_000F315C(*(u8 *)((u32)D_800E7AB9), temp_f6_761, temp_f4_771);
                        }
                    }
                } else if (var_s8_613 == 0) {
                    func_0012EA80(placementX - 1, position);
                } else {
                    do {
                        maxX = ((f32 *)bounds)[2];
                        temp_f8_802 = ((f32 *)bounds)[0];
                        var_a1_788 = temp_f8_802 + (((maxX - temp_f8_802) * (f32) placementX) / divisor);
                        temp_f6_808 = ((f32 *)bounds)[1];
                        maxY = ((f32 *)bounds)[3];
                        var_a2_789 = temp_f6_808 + (((maxY - temp_f6_808) * (f32) var_s8_613) / divisor);
                    } while (0);
                    position[1] = func_000F315C(*(u8 *)((u32)D_800E7AB9), position[0] = var_a1_788, position[2] = var_a2_789);
                }
                /* Always zero; these live inputs preserve seven unused KMC spill slots. */
                func_801CC480(cursor1, position[0], position[1], position[2],
                    (((u32)index << 1) | ((u32)cursor0 << 1) | ((u32)cursor1 << 1) |
                     ((u32)var_s4_619 << 1) | ((u32)templates << 1) | ((u32)count << 1) |
                     ((u32)var_s7_620 << 1) | ((u32)bounds << 1)) & 1U);
                if (((u8) (*(u8 *)((s8 *)(cursor1) + (4))) < 0x1EU) || ((temp_v1_840 = (*(u8 *)((s8 *)(cursor1) + (0xBA))), ((temp_v1_840 < 4U) == 0)) && ((temp_v1_840 >= 0x14U) || ((temp_v1_840 -= 4), (*(u8 *)(D_801F0EBF + (((temp_v1_840 << 3) + temp_v1_840) << 1))) == 2)))) {
                    (*(s32 *)((s8 *)(cursor1) + (0))) = (s32) ((*(s32 *)((s8 *)(cursor1) + (0))) & ~1);
                    temp_v0_864 = (*(u8 *)((s8 *)(cursor0) + (0))) * 0x19;
                    (*(s8 *)(D_801971F1 + (temp_v0_864))) = (s8) ((*(u8 *)(D_801971F1 + (temp_v0_864))) & 0xFB);
                } else if (*(u8 *)var_s4_619 == 0) {
                    func_00121DA8(cursor1);
                }
                temp_v1_880 = (*(u8 *)((s8 *)(cursor0) + (5)));
                if (temp_v1_880 >= 3U) {
                    var_f0_894 = ((f32) (temp_v1_880 - 1) * 0.125f) - 0.25f;
                } else {
                    var_f0_894 = ((f32) (temp_v1_880 - 1) * 0.125f) + 0.75f;
                }
                (*(f32 *)((s8 *)(cursor1) + (0x18))) = var_f0_894;
                (*(f32 *)((s8 *)(cursor1) + (0x1C))) = var_f0_894;
                func_00195D9C((*(u8 *)((s8 *)(cursor0) + (0))), (*(u8 *)((s8 *)(cursor0) + (0xD))), (*(u8 *)((s8 *)(cursor0) + (0xE))), (*(u8 *)((s8 *)(cursor0) + (0xF))));
                if ((u8) (*(u8 *)((s8 *)(cursor1) + (4))) >= 0x1EU) {
                    index += 1;
                    temp_a0_651 = ((u8 *)cursor0)[0xC];
                    dropValue = temp_a0_651 | (((u8 *)cursor0)[0xB] << 8);
                    ((s16 *)rowDrops)[((u8 *)cursor0)[0]] = dropValue;
                    if ((*(u8 *)((s8 *)(cursor0) + (0xA))) != 0) {
                        temp_v1_932 = (*(u8 *)((s8 *)(cursor0) + (0))) * 2;
                        (*(u16 *)((s8 *)(temp_v1_932) + (((u32)rowDrops)))) = (u16) ((*(u16 *)((s8 *)(temp_v1_932) + (((u32)rowDrops)))) | 0x8000);
                    }
                } else {
                    index += 1;
                }
                cursor0 += 0x12;
                var_s4_619 += 0x12;
            }
            if (index < count) goto first_row;
        }
        var_s4_619 = (s32)section1;
        var_s8_613 = 9;
        var_s7_947 = 0;
        index = 0;
        if (count != 0) {
            cursor1 = (void *)0xFF;
            var_a2_952 = ((u32)D_801969BA);
            bounds = g_map_unit_ptrs;
            cursor0 = (void *)(var_s4_619 + 2);
            do {
                temp_v1_957 = *(u8 *)var_s4_619;
                if (temp_v1_957 != 0) {
                    temp_a0_960 = (*(u8 *)((s8 *)(cursor0) + (0)));
                    temp_a1_964 = temp_a0_960 >= 0x1EU;
                    if (temp_v1_957 != priorGroup) {
                        priorGroup = (s32) temp_v1_957;
                        var_s6_610 = 0;
                        if (temp_a1_964 & 0xFF) {
                            var_s8_613 += 1;
                        } else {
                            var_s7_947 += 1;
                        }
                        temp_a0_651 = 1;
                        var_v1_975 = 0xB;
loop_105:
                        if ((*(u8 *)(D_801969B9 + (var_v1_975))) & 1) {
                            temp_a0_651 += 1;
                            var_v1_975 += 0xB;
                            if (temp_a0_651 >= 0xA) {
                                var_s2_609 = -1;
                            } else {
                                goto loop_105;
                            }
                        } else {
                            var_s2_609 = temp_a0_651;
                        }
                        temp_v0_990 = *(u8 *)((u32)D_8018F481);
                        temp_v1_429 = (temp_v0_990 == 0x40) | (temp_v0_990 == 0x42);
                        if (temp_v1_429 != 0) {
                            var_s2_609 &= 0 - (*(u8 *)var_s4_619 != 4);
                        }
                        var_v0_997 = var_s2_609 * 2;
                        (*(u8 *)(D_801969B9 + ((((var_v0_997 + var_s2_609) * 4) - var_s2_609)))) = (temp_a1_964 & 0xFF) ? 0x81 : 1;
                        temp_a0_1019 = var_s2_609 * 0xB;
                        (*(s8 *)(D_801969BF + (temp_a0_1019))) = 0;
                        temp_v0_62 = *(u8 *)((s8 *)cursor0 - 1);
                        (*(u8 *)(D_801969BA + (temp_a0_1019))) = (u32)cursor1;
                        (*(u8 *)(D_801969BB + (temp_a0_1019))) = (u32)cursor1;
                        (*(u8 *)(D_801969BC + (temp_a0_1019))) = (u32)cursor1;
                        (*(u8 *)(D_801969BD + (temp_a0_1019))) = (u32)cursor1;
                        (*(u8 *)(D_801969BE + (temp_a0_1019))) = (u32)cursor1;
                        (*(u8 *)(D_801969C0 + (temp_a0_1019))) = temp_v0_62;
                        *(u8 *)(temp_a0_1019 + var_a2_952 + var_s6_610) = (*(u8 *)((s8 *)(cursor0) + (0)));
                        var_s6_610 += 1;
                        if (temp_a1_964 & 0xFF) {
                            (*(s8 *)((u8 *)g_legion_records + (temp_a0_1019))) = var_s8_613;
                        } else {
                            (*(s8 *)((u8 *)g_legion_records + (temp_a0_1019))) = var_s7_947;
                        }
                        temp_v1_1061 = (*(s32 **)((s8 *)(((*(u8 *)((s8 *)(cursor0) + (0))) * 4)) + (((u32)bounds))));
                        *temp_v1_1061 |= 0x40;
                        temp_v1_1068 = (*(s32 **)((s8 *)(((*(u8 *)((s8 *)(cursor0) + (0))) * 4)) + (((u32)bounds))));
                        *temp_v1_1068 |= 0x80;
                        temp_v0_1076 = (*(u8 *)((s8 *)(cursor0) + (0))) * 0x19;
                        (*(s8 *)(D_801971F1 + (temp_v0_1076))) = (s8) ((*(u8 *)(D_801971F1 + (temp_v0_1076))) | 2);
                        if (temp_a1_964 & 0xFF) {
                            sp88 = var_a2_952;
                            func_00121DA8((*(void **)((s8 *)(((*(u8 *)((s8 *)(cursor0) + (0))) * 4)) + (((u32)bounds)))));
                            goto block_118;
                        } else {
                            goto block_118;
                        }
                    } else {
                        *(u8 *)((var_s2_609 * 0xB) + var_a2_952 + var_s6_610) = temp_a0_960;
                        temp_v1_1107 = (*(s32 **)((s8 *)(((*(u8 *)((s8 *)(cursor0) + (0))) * 4)) + (((u32)bounds))));
                        *temp_v1_1107 |= 0x40;
                        temp_v0_1115 = (*(u8 *)((s8 *)(cursor0) + (0))) * 0x19;
                        var_s6_610 += 1;
                        (*(s8 *)(D_801971F1 + (temp_v0_1115))) = (s8) ((*(u8 *)(D_801971F1 + (temp_v0_1115))) & 0xFD);
                        goto block_118;
                    }
                } else {
block_118:
                    index += 1;
                }
                cursor0 += 0x12;
                var_s4_619 += 0x12;
            } while (index < count);
        }
        index = 0;
        var_s4_619 = (s32)g_map_unit_ptrs;
        activeValue = 0xB;
        group_row = (u8 *)g_legion_records;
        var_s0_1138 = 0;
        do {
            if ((*(u8 *)(D_801969B9 + var_s0_1138)) & 1) {
                (*(s8 *)(D_801969C1 + (var_s0_1138))) = func_001291B4(group_row);
                (*(s8 *)(D_801969C2 + (var_s0_1138))) = (s8) (activeValue - func_0012E8EC((*(RuntimeUnit **)((s8 *)(((*(u8 *)(D_801969BA + (var_s0_1138))) * 4)) + (((u32)var_s4_619))))));
            }
            group_row += 0xB;
            index += 1;
            var_s0_1138 += 0xB;
        } while (index < 0xA);
        boot_command_stream_resource_node_dispatch(0x021AE74C, 0, -0x11);
        if (func_00130794() != 0) {
            *(s8 *)((u32)D_80190F81) = 0x1E;
            var_s4_619 = 0;
            activeValue = 0x1C;
            cursor1 = (u8 *)((u32)D_801971FD);
            var_s0_1183 = 0;
            do {
                if ((*(u8 *)(D_801971F1 + (var_s0_1183))) & 1) {
                    var_a0_1191 = 0;
                    var_v1_1192 = cursor1;
loop_130:
                    var_a0_1191 += 1;
                    if (*var_v1_1192 == 0) {
                        *var_v1_1192 = activeValue;
                        func_00130E60(0x1C, 1);
                        cursor1 += 0x19;
                    } else {
                        var_v1_1192 += 1;
                        if (var_a0_1191 >= 0xA) {
                            goto block_133;
                        }
                        goto loop_130;
                    }
                } else {
block_133:
                    cursor1 += 0x19;
                }
                var_s4_619 += 1;
                var_s0_1183 += 0x19;
            } while (var_s4_619 < 0x1E);
            var_s4_619 = 0;
            var_s3_1215 = (u8 *)((u32)D_801971F2);
            var_s5_1216 = 0;
            do {
                if ((*(u8 *)(D_801971F1 + (var_s5_1216))) & 1) {
                    var_s2_1224 = var_s3_1215;
                    var_s6_610 = (u32)(var_s3_1215 + 5);
                    do {
                        temp_a0_1227 = *var_s2_1224;
                        if ((temp_a0_1227 != 0) & (temp_a0_1227 < 0x64U)) {
                            temp_s0_1234 = temp_a0_1227 * 0x38;
                            temp_s1_1240 = (*(u8 *)(D_80193BD1 + (temp_s0_1234))) * 0x48;
                            func_00131B50((*(u16 *)(D_80187C42 + (temp_s1_1240))));
                            func_00131B50((*(u16 *)(D_80187C44 + (temp_s1_1240))));
                            func_00131B50((*(u16 *)(D_80187C46 + (temp_s1_1240))));
                            func_00131B50((*(u16 *)(D_80187C48 + (temp_s1_1240))));
                            func_00131B50((*(u16 *)(D_80193BEA + (temp_s0_1234))));
                            func_00131B50((*(u16 *)(D_80193BEC + (temp_s0_1234))));
                            func_00131B50((*(u16 *)(D_80193BEE + (temp_s0_1234))));
                            func_00131B50((*(u16 *)(D_80193BF0 + (temp_s0_1234))));
                        }
                        var_s2_1224 += 1;
                    } while ((s32)var_s2_1224 < (s32)var_s6_610);
                }
                var_s3_1215 += 0x19;
                var_s4_619 += 1;
                var_s5_1216 += 0x19;
            } while (var_s4_619 < 0x1E);
            if ((*(u8 *)((u32)D_8018F481) == 0x41) && (*(u8 *)((u32)D_802172BC) != 0xFF)) {
                var_s7_1294 = 0;
                var_s6_610 = (u32)D_802172BC + 1;
                var_s5_1296 = (u8 *)((u32)D_802172BC);
                do {
                    var_s4_619 = *(u8 *)var_s6_610;
                    temp_s3_1299 = *var_s5_1296;
                    var_s2_1301 = 0;
                    if (var_s4_619 != 0) {
                        do {
                            new_character_index = 1;
                            if (*(u8 *)((u32)D_80193C09) != 0) {
                                var_v1_1307 = 0x38;
                                do {
                                    var_v1_1307 += 0x38;
                                    new_character_index += 1;
                                } while ((*(u8 *)(D_80193BD1 + (var_v1_1307))) != 0);
                            }
                            new_character = &g_player_character_records[new_character_index];
                            (*(u8 *)((s8 *)(new_character) + (0x11))) = temp_s3_1299;
                            (*(u8 *)((s8 *)(new_character) + (0x12))) = temp_s3_1299;
                            character_init_stats_to_level(&new_character->record, (*(u8 *)((s8 *)((void *)((u32)D_801F1035)) + (0))));
                            (*(s16 *)((s8 *)(new_character) + (0x30))) = 0;
                            (*(s16 *)((s8 *)(new_character) + (0x2E))) = 0;
                            (*(s16 *)((s8 *)(new_character) + (0x2C))) = 0;
                            (*(s16 *)((s8 *)(new_character) + (0x2A))) = 0;
                            (*(s8 *)((s8 *)(new_character) + (0x32))) = 0;
                            (*(s8 *)((s8 *)(new_character) + (0x33))) = 0;
                            character_assign_name(0, new_character_index & 0xFF);
                            (*(s8 *)((s8 *)(new_character) + (0x34))) = new_character_index;
                            (*(s8 *)((s8 *)(new_character) + (0x37))) = 0;
                            (*(s8 *)((s8 *)(new_character) + (0x36))) = 0;
                            (*(s8 *)((s8 *)(new_character) + (0x35))) = 0;
                            var_s2_1301 += 1;
                            func_00131B50((*(u16 *)((u8 *)0x80187C42 + (((*(u8 *)((s8 *)(new_character) + (0x11))) * 0x48)))));
                            func_00131B50((*(u16 *)((u8 *)0x80187C44 + (((*(u8 *)((s8 *)(new_character) + (0x11))) * 0x48)))));
                            func_00131B50((*(u16 *)((u8 *)0x80187C46 + (((*(u8 *)((s8 *)(new_character) + (0x11))) * 0x48)))));
                            func_00131B50((*(u16 *)((u8 *)0x80187C48 + (((*(u8 *)((s8 *)(new_character) + (0x11))) * 0x48)))));
                        } while (var_s2_1301 < (s32) var_s4_619);
                    }
                    var_s7_1294 += 2;
                    var_s6_610 += 2;
                    var_s5_1296 += 2;
                } while ((*(u8 *)(D_802172BC + (var_s7_1294))) != 0xFF);
            }
            if ((u32) (*(u8 *)((u32)D_8018F481) - 0x3F) < 2U) {
                func_00130E60(1, 0);
                func_00130E60(1, 0);
                func_00130E60(1, 0);
                func_00130E60(1, 0);
                func_00130E60(1, 0);
                func_00130E60(8, 0);
                func_00130E60(8, 0);
                func_00130E60(0x16, 0);
                var_a0_1417 = 0x16;
            } else {
                func_00130E60(2, 0);
                func_00130E60(2, 0);
                func_00130E60(2, 0);
                func_00130E60(2, 0);
                func_00130E60(2, 0);
                func_00130E60(3, 0);
                func_00130E60(3, 0);
                func_00130E60(3, 0);
                func_00130E60(3, 0);
                func_00130E60(3, 0);
                func_00130E60(4, 0);
                func_00130E60(4, 0);
                func_00130E60(4, 0);
                func_00130E60(4, 0);
                func_00130E60(4, 0);
                func_00130E60(5, 0);
                func_00130E60(5, 0);
                func_00130E60(5, 0);
                func_00130E60(5, 0);
                func_00130E60(5, 0);
                func_00130E60(8, 0);
                func_00130E60(8, 0);
                func_00130E60(8, 0);
                func_00130E60(8, 0);
                func_00130E60(8, 0);
                func_00130E60(0x15, 0);
                func_00130E60(0x15, 0);
                func_00130E60(0x16, 0);
                func_00130E60(0x16, 0);
                func_00130E60(0x16, 0);
                func_00130E60(0x17, 0);
                var_a0_1417 = 0x17;
            }
            func_00130E60(var_a0_1417, 0);
        }
    }
    func_00128E80();
}
