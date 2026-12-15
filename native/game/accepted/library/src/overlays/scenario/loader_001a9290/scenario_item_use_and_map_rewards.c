/*
 * Stage item commands, from the first list selection through the resulting map changes.
 * func_001B0F78 runs the squad pack. scenario_update_inventory_item_use runs the
 * inventory list for the timed effect, map pickup and recruitment (IDs 21, 22 and 23).
 *
 * D_8021E194 holds the shared menu state. D_8021E3A0 and D_8021E3AA are the item and
 * target cursors. D_801971F2 starts at the members of each SquadRecord, two bytes into
 * the row. The inventory views use field00 for the ID, field02 for the equipped count
 * and field03 for the total.
 *
 * For squad items, check scenario_is_item_target_eligible, the preview in func_001AD0E4
 * and the effect in func_00041098 together. This menu owns the stock changes and the
 * item 20 unity gain. Inventory charges precede the pickup search and recruitment roll.
 * The recruitment draw callback performs the actual roster transfer.
 */

#include "common/bcopy.h"
#include "game/stage_map_camera_pointer.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/boot_command_stream.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/indexed_record_lookup.h"
#include "game/map_unit.h"
#include "game/ovl09_draw.h"
#include "game/panel_constructor.h"
#include "game/rect_0015f964.h"
#include "game/route_record.h"
#include "game/runtime_unit_source.h"
#include "game/scenario_1a9290.h"
#include "game/scenario_loader_draw.h"
#include "game/scene_projection.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_draw.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

/* Keep the alternate header declarations separate. The code uses the shared character records. */
#define D_801971F2 scenario_item_groups
#define g_player_character_records scenario_item_characters
#include "game/scenario_item_views.h"
#undef g_player_character_records
#undef D_801971F2

typedef double f64;

typedef struct {
    f32 field00;
    u8 pad04[0x10];
    f32 eye_x, field18, eye_z, target_x, field24, target_z;
} ScenarioCamera;

typedef struct { u16 field00, field02; } ScenarioInput;

typedef struct {
    u16 next;
    u8 unk02[2];
    s32 w4;
    s32 w8;
    s32 wC;
    s16 h10;
    u8 unk12[0x66];
} Blk78;

typedef struct {
    u8 count;
    u8 pad01;
    u16 flags[32];
} ScenarioChoices;

typedef struct RuntimeUnit RuntimeUnit;

/* The item labels and pickup tables precede the menu state in one initialized span. */
static u32 s_item_label_padding = 0;
static u8 D_8021DF60[8] = "Empty";
static u8 D_8021DF68[16] = "Not Applicable";
static u8 D_8021DF78[8] = "Target:";
static u8 D_8021DF80[20] = "\016Cannot\020cbe used\017";
static u8 D_8021DF94[12] = "HP recovery";
static u8 D_8021DFA0[28] = "\016Petrification\020crecovery\017";
static u8 D_8021DFBC[16] = "Resurrection";
static u8 D_8021DFCC[12] = "Level up";
static u8 D_8021DFD8[16] = "Maximum HP up";
static u8 D_8021DFE8[8] = "STR up";
static u8 D_8021DFF0[8] = "VIT up";
static u8 D_8021DFF8[8] = "INT up";
static u8 D_8021E000[8] = "MEN up";
static u8 D_8021E008[8] = "AGI up";
static u8 D_8021E010[8] = "DEX up";
static u8 D_8021E018[12] = "ALI rise";
static u8 D_8021E024[12] = "ALI fall";
static u8 D_8021E030[12] = "Luck change";

typedef struct {
    u8 duration, alpha, texture;
} PickupFrame;

static PickupFrame D_8021E03C[67] = {
    { 2, 12, 5 }, { 2, 24, 3 }, { 2, 36, 2 }, { 2, 48, 1 },
    { 2, 60, 4 }, { 2, 72, 14 }, { 2, 84, 11 }, { 2, 96, 12 },
    { 2, 108, 13 }, { 2, 120, 5 }, { 2, 132, 3 }, { 2, 144, 2 },
    { 2, 156, 1 }, { 2, 168, 4 }, { 2, 180, 14 }, { 2, 192, 11 },
    { 2, 204, 12 }, { 2, 216, 13 }, { 2, 228, 5 }, { 2, 240, 3 },
    { 2, 252, 2 }, { 2, 0xFF, 1 }, { 2, 0xFF, 4 }, { 2, 0xFF, 14 },
    { 2, 0xFF, 11 }, { 2, 0xFF, 12 }, { 2, 0xFF, 13 }, { 2, 0xFF, 5 },
    { 2, 0xFF, 3 }, { 2, 0xFF, 2 }, { 2, 0xFF, 1 }, { 2, 0xFF, 4 },
    { 2, 0xFF, 14 }, { 2, 0xFF, 11 }, { 2, 0xFF, 12 }, { 2, 0xFF, 13 },
    { 2, 0xFF, 5 }, { 2, 0xFF, 3 }, { 2, 0xFF, 2 }, { 2, 0xFF, 1 },
    { 2, 0xFF, 4 }, { 4, 0xFF, 14 }, { 4, 0xFF, 11 }, { 4, 0xFF, 12 },
    { 4, 0xFF, 13 }, { 4, 0xFF, 5 }, { 6, 0xFF, 3 }, { 8, 0xFF, 2 },
    { 10, 0xFF, 1 }, { 24, 0xFF, 4 }, { 2, 239, 4 }, { 2, 223, 4 },
    { 2, 207, 4 }, { 2, 191, 4 }, { 2, 175, 4 }, { 2, 159, 4 },
    { 2, 143, 4 }, { 2, 127, 4 }, { 2, 111, 4 }, { 2, 95, 4 },
    { 2, 79, 4 }, { 2, 63, 4 }, { 2, 47, 4 }, { 2, 31, 4 },
    { 2, 15, 4 }, { 2, 0, 4 }, { 0xFF, 0, 4 },
};

typedef struct {
    u8 duration, pad01[3];
    float field04, field08;
    u16 field0C, field0E;
    u8 field10, pad11[3];
} PickupStep;

/* The first duration precedes its pair of floats by four bytes. */
static PickupStep s_pickup_steps[7] = {
    { 2, { 0 }, 0.3f, 0.3f, 0x0700, 0x0700, 0, { 0 } },
    { 4, { 0 }, 0.6f, 0.6f, 0x0600, 0x0600, 5, { 0 } },
    { 4, { 0 }, 0.9f, 0.9f, 0x0480, 0x0480, 11, { 0 } },
    { 6, { 0 }, 1.0f, 1.0f, 0x0400, 0x0400, 12, { 0 } },
    { 8, { 0 }, 1.0f, 1.0f, 0x0400, 0x0400, 12, { 0 } },
    { 32, { 0 }, 1.0f, 1.0f, 0x0400, 0x0400, 11, { 0 } },
    { 0xFF, { 0 }, 1.0f, 1.0f, 0x0400, 0x0400, 11, { 0 } },
};

/*
 * D_8021E194 tracks the menu. D_8021E198 holds up to 20 map indices. The next two
 * tables give duration and image index for each recruitment marker step.
 */
static u32 D_8021E194 = 0;
static u8 D_8021E198[20] = { 0 };
static u8 D_8021E1AC[21] = { 2, 2, 3, 4, 1, 2, 2, 10, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4, 3, 4 };
static u8 D_8021E1C4[21] = { 6, 5, 4, 4, 4, 4, 5, 4, 4, 5, 6, 5, 4, 5, 6, 5, 4, 5, 6, 5, 4 };
static u8 D_8021E1D9 = 0;
static u8 D_8021E1DA = 255;
static u8 D_8021E1DB = 0;
static u8 D_8021E1DC = 0;
static u8 D_8021E1DD = 0;
static u8 D_8021E1DE = 0;
static u8 D_8021E1DF = 0;
static u8 D_8021E1E0 = 1;
static u8 D_8021E1E1 = 0;
static u8 D_8021E1E2 = 0;
static u8 D_8021E1E3 = 0;
static u8 D_8021E1E4 = 0;
static u8 D_8021E1E5 = 0;
static u8 D_8021E1E6 = 255;
static u8 D_8021E1E7 = 0;
static u8 D_8021E1E8 = 0;
static u8 D_8021E1E9 = 0;
static u8 D_8021E1EA = 0;
static u8 dataPadding[4] = { 0 };

extern ScenarioInput *D_801F0CA0;
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
/* Adjacent window slots retain indexed aliasing during list updates. */
Panel *D_8021E388[6];
extern u8 D_8021E3C0[];
extern u8 D_8021E3AB[];
u8 D_8021E3C3;
u8 D_8021E3C8;
u8 D_8021E3BF;
u8 D_8021E3BE;
u8 D_8021E369;
u8 D_8021E368;
u8 D_8021E3BC;
u8 D_8021E3BD;
s32 D_8021E3B4;
s32 D_8021E3B8;
s32 D_8021E3C4;
s32 D_8021E364;
void *D_8021E36C;
extern s16 D_8021E360;
extern s32 D_801F3618;
extern s32 D_801ED5B0;
extern s32 D_801F0B94;
extern s32 D_801F0B98;
extern s32 D_801F3658;
extern s32 D_80214F4C;
extern u8 D_80214F50;
extern u8 D_8018F481;
extern u8 D_8019EE40;
extern u8 D_80214F68;
extern u8 D_80214ED9[1];
extern u8 D_80214ECB[1];
extern u16 D_80214EC0;
extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[];
static const f64 D_8021E1F0;
static const f64 D_8021E1F8;
static const f64 D_8021E200;
Blk78 *D_8021E3CC;
u8 *D_8021E3D0;
extern s16 D_8021E3A6;
extern u8 D_801969BA[][11];
extern u8 D_80213648[];
extern u8 D_80210AA8[];
extern u8 D_80210A20[];
extern u8 D_80210258[];
extern const u16 D_80211530[];
extern const u16 D_80211558[];
extern const u16 D_80211578[];
extern const u8 D_802115A0[];
extern const u16 D_80211BC8[];
extern const u16 D_80212318[];
extern const u8 D_80211DD0[];
extern const char *const D_80213108[];
extern const char *const D_8021311C[];
extern const char *const D_80213130[];
u16 D_8021E370[1];
u16 D_8021E372[1];
#include "game/stage_map_message_table.h"

extern u8 D_8021E248[];
extern s16 D_8021E3B0;
extern s32 D_801F0DE0;
extern u8 D_80210298[];
extern const u8 D_80210DA8[];
extern u16 D_8019532C[];
extern u8 D_80195480[];
/*
 * Recruitment result, source group, selected source slot, free player row and result
 * panel phase, respectively.
 */
u8 D_8021E383;
u8 D_8021E384;
u8 D_8021E385;
u8 D_8021E386;
u8 D_8021E3E0;

s32 D_8021E374;
s32 D_8021E378;
extern Panel *D_801EB280;
extern const s8 D_8021E31C[];
extern void *D_801F3614;
extern u16 D_801F0B50;

extern Panel *D_801EB284;
extern ScenarioChoices D_801F0FE2;
extern u16 D_801F0FE4[];
extern u8 D_801F1024[];
extern u8 D_80196A38[];
extern ScenarioInventory g_equipment_inventory[];
extern u16 D_801F4020;
extern s8 D_801F0BC0;
extern u8 D_801F0BD1;
extern u8 D_801F1004[];
extern u8 D_801F1014[];
extern s32 D_801F0DE8[];
extern void *D_801EB2AC[];

extern float D_801F4014[];
extern float D_801F4018[];
extern float D_801F3628[];
extern float D_801F3688[];
extern float D_801F362C[];
extern float D_801F368C[];
extern float D_801F0DB8[];
extern float D_801F0DBC;
extern float D_801F0DC0;
extern float D_801F0DC4;
extern float D_801F3640[];
extern float D_801F36A8[];
extern float D_801F3A50[];

extern u8 D_801F365D;
extern u8 D_801969B9[][11];
u8 D_8021E37E;
u16 D_8021E37C;
extern u8 D_801F0FE1;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_80210219;
u8 D_8021E382;
extern u8 D_801F105A[];
u16 D_8021E380;
extern const double D_8021E320;
extern const double D_8021E328;

void scenario_draw_item_description_rows(Panel *panel, s32 slot);
void func_001AB72C(void);
void func_001AB768(void);
void func_001AB798(u8 *data, s32 key);
void func_0015DF10(u32 id);
struct ShopCategoryRow;
void stage_map_update_list_cursor(struct ShopCategoryRow *row);
void *resource_free(void *);
void func_00052284(Panel *panel);
void func_001ADC8C(CombatDrawVertex *v, s16 x0, s16 y0, s16 x1, s16 y1);
s32 inventory_find_item_index(s32);
u8 item_get_target_mode(s32 item);
u32 stage_map_calc_squad_item_capacity(s32 source_word);
s32 rand(void);
s32 stage_map_update_choice_dialog(s32 id, void *a, void *b, void *c, s32 sel, s32 d, s32 x2);
s32 stage_map_update_message_dialog(s32 id, void *a, void *b, void *c, s32 d, s32 x2);
float sinf(float);
float func_00020bf0(float);
void *resource_load_decompressed(u32 handle);
void *resource_alloc(unsigned int size);
void panel_load_text_bank_entry(u8 *buffer, s32 mode, s32 item);
void stage_map_set_draw_alpha(s32 alpha);
void func_00050604(void);
void func_00050614(void);
void stage_map_load_palette_256(u32);
void panel_draw_selection_cursor(s32 x, s32 y);
u8 item_get_category(s32 item);
s32 func_0005148c(void *text);
void stage_map_draw_bobbing_marker(s32 x, s32 y);
void func_0004cb6c(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t, s32 tile);
void stage_map_draw_hp_pair(s32, s32, u16, u16);
s16 stage_map_sum_equipment_stat_bonus(s32 side, s32 member_index, s32 stat_index);
u32 func_00022e60(void);
int sprintf(char *, const char *, ...);
u8 class_get_item_capacity(int primary_class_id, int secondary_class_id);
u16 func_0004f3c8(s8 *);
void stage_rebuild_character_recovery_exclusions(void);
int stage_squad_get_movement_type(u8 *source_record);
u8 stage_legion_get_movement_type(u8 *record);
void inventory_add_and_equip_equipment(u16 item_id);
u8 character_find_unused_roster_number(void);
signed char *equipment_get_name(int);
void stage_map_open_item_panel(s32);
s32 inventory_find_equipment_index(s32);
void func_00132CBC(void);
void func_001466E4(u32);
void stage_map_build_xz_spline(float *, float *, float *, float *, float *, s32);
void stage_map_close_item_panels(void);
void map_unit_clear_opposing_pursuit_and_event_slot(RuntimeUnit *);
void map_unit_clear_squad_deployed_flag(void *);
void func_00147BDC(void *);
s32 func_00147DA0(s32 id);
void stage_squad_compact_items(void *record);
void func_00147FA8(void);

static void func_001AD0E4(u16 item, s32 x, s32 y);
static void func_001ADB8C(void *x, s32 y, s32 item);

/* === Item selection and payment === */

/*
 * POOL_FLAG addresses soldier status. LOCATION_BYTE reads squad slot 0 of an 11 byte
 * legion row.
 */
#define POOL_FLAG(n) D_80191010[(n)]
#define LOCATION_BYTE(n) D_801969BA[(n)][0]

/*
 * Advance one menu update and return the next state. Zero lets the caller process the
 * outputs. Mode 0 reads the pack of group and returns a member ID for a chosen target.
 * Mode 1 passes group -1 and returns a map index for recruitment. List cancel clears
 * both item and target.
 *
 * The target mode has two distinct tests. Bit 0 opens a target picker. Exactly 2
 * applies the effect across the group and selects five animation pairs.
 */
u32 scenario_update_item_use_menu(s32 mode, s32 group, u16 *item, u8 *target)
{
    u32 state = D_8021E194;
    s32 i;
    u16 selected;
    MapUnit *unit;
    switch (state) {
    case 0:
        func_001AB72C();
        D_8021E3C3 = mode;
        D_8021E3B4 = group;
        *item = 0;
        *target = 0;
        /*
         * Cursor fields hold selection, scroll, page size, inclusive last index and
         * confirmed index. A confirmed index of 0xFF means no selection.
         */
        D_8021E3A0.field00 = 0;
        D_8021E3A0.field02 = 0;
        D_8021E3A0.field08 = 0xFF;
        D_8021E3AA.field06 = -1;
        if (D_8021E3C3 != 0) {
            D_8021E3A0.field04 = 3;
            D_8021E3A0.field06 = -1;
            /*
             * Only IDs 21 to 23 fit here. D_8021E3AB[21] starts at D_8021E3C0 and the
             * mode byte follows the three list bytes.
             */
            for (i = 21; i < 24; i++) {
                u8 inventory;
                D_8021E3AB[i] = 0;
                /* This menu tests the low byte of the 0x1FF miss result. */
                inventory = inventory_find_item_index((u16)i);
                /* List a row for any nonzero total, including copies marked equipped. */
                if (inventory != 0xFF && g_item_inventory[inventory].field03 != 0) {
                    D_8021E3A0.field06++;
                    D_8021E3C0[D_8021E3A0.field06] = i;
                }
            }
            if (D_8021E3A0.field06 == -1) {
                D_8021E194 = 0x400;
                D_8021E368 = 0x50;
                func_0015DF10(9);
                break;
            }
            D_8021E388[0] = func_00051eb0(0x400, 0, scenario_draw_item_list_panel, 24, 22, 32, 30, 24, 22, 178,
                (s16)(D_8021E3A0.field06 * 16 + 64));
            selected = D_8021E3C0[D_8021E3A0.field00];
        } else {
            /*
             * Show up to eight rows. The low byte of group selects the capacity
             * calculation, which sums class capacities and one per soldier.
             */
            D_8021E3A0.field04 = 8;
            D_8021E3A0.field06 = stage_map_calc_squad_item_capacity((u8)D_8021E3B4) - 1;
            D_8021E388[0] = func_00051eb0(0x400, 0, scenario_draw_item_list_panel, 24, 22, 32, 30, 24, 22, 178, 176);
            selected = D_801971F2[D_8021E3B4].items[D_8021E3A0.field00];
        }
        /*
         * Panels 0, 1 and 2 hold the list, details and description. Panel 3 is added
         * for individual target selection.
         */
        D_8021E388[1] = func_00051eb0(0, 0, scenario_draw_item_details_panel, 288, 24, 296, 32, 188, 24, 296, 174);
        D_8021E388[2] = func_00051eb0(0x100, 0, scenario_draw_item_description_rows, 156, 214, 164, 222, 24, 182, 296, 222);
        D_8021E388[3] = 0;
        D_8021E388[4] = 0;
        func_001AB798((u8 *)D_8021E388[0], D_8021E3B4);
        func_001AB798((u8 *)D_8021E388[1], (u16)selected);
        scenario_load_item_description_rows(D_8021E388[2], (u16)selected);
        D_8021E194 = 0x10000;
        D_8021E369 = 0;
        D_80214F50 = 0;
        D_8021E3BF = 0;
        D_8021E3BC = 0;
        D_80214F4C = 0;
        D_8021E3BD = 0x90;
        break;
    /* Allow three updates for opening before accepting list input. */
    case 0x10000:
        if (++D_8021E369 >= 3) {
            D_8021E194 = 1;
            D_8021E369 = 0;
        }
        break;
    case 1:
        if (*D_800C4BDC & D_801F0CA0->field00) {
            D_8021E3A0.field08 = D_8021E3A0.field00;
            if (D_8021E3C3 != 0)
                *item = D_8021E3C0[D_8021E3A0.field00];
            else
                *item = D_801971F2[D_8021E3B4].items[D_8021E3A0.field00];
            /*
             * The shared path snapshots slot 0 even when the inventory caller passed
             * group -1. Squad targeting refreshes both values as the cursor moves.
             */
            D_8021E3C4 = g_player_character_records[D_801971F2[D_8021E3B4].members[0]].record.hp;
            D_8021E3C8 = g_player_character_records[D_801971F2[D_8021E3B4].members[0]].record.status_flags;
            if (*item != 0) {
                /*
                 * Zero is an empty pack slot. Nonzero IDs from 24 up take the rejection
                 * dialog.
                 */
                if (*item >= 24) {
                    D_8021E194 = 0x400;
                    D_8021E368 = 0x6B;
                    func_0015DF10(9);
                } else if (item_get_target_mode(*item) & 1) {
                    D_8021E194 = 2;
                    D_8021E3BE = 0;
                    if (D_8021E3C3 != 0) {
                        s32 found;
                        u8 count;
                        /*
                         * Check map targets before roster room. Skip player units.
                         * Require the low clash mark, 0x20, wakeable and active bits
                         * together. Repeat this mask in state 2. func_001ADD4C checks
                         * members and classes later.
                         */
                        i = 30;
                        found = 0;
                        for (; i < 50; i++) {
                            unit = g_map_unit_ptrs[i];
                            if (unit->flags & MAP_UNIT_FLAG_PLAYER) continue;
                            if ((unit->flags & 0x01000031) == 0x01000031) {
                                found++;
                                break;
                            }
                        }
                        if (found == 0) {
                            D_8021E194 = 0x400;
                            D_8021E368 = 0x51;
                            func_0015DF10(9);
                        } else {
                            /*
                             * Rows 1 through 99 count as occupied by primary class. Keep
                             * both limits of 94 in sync when adjusting recruitment
                             * capacity.
                             */
                            i = 1;
                            count = 0;
                            for (; i < 100; i++)
                                if (g_player_character_records[i].record.primary_class_id != 0) count++;
                            if (count >= 94) {
                                D_8021E194 = 0x400;
                                D_8021E368 = 0x52;
                                func_0015DF10(9);
                            } else {
                                func_0015DF10(6);
                            }
                        }
                    } else {
                        func_0015DF10(6);
                    }
                } else if (D_8021E3C3 != 0 || *item == 8) {
                    if (*item == 8) {
                        s32 location;
                        unit = g_map_unit_ptrs[group];
                        location = func_0012E968(unit);
                        /*
                         * Item 8 cannot withdraw squad 0 or a follower whose legion
                         * starts with squad 0. The follower flag selects the rejection
                         * message.
                         */
                        if (group == 0 || ((unit->flags & 0x40) && LOCATION_BYTE(location) == 0)) {
                            D_8021E194 = 0x400;
                            if (unit->flags & 0x40) D_8021E368 = 0x7F;
                            else D_8021E368 = 0x7A;
                            func_0015DF10(9);
                        } else {
                            D_8021E194 = 0x80;
                            func_0015DF10(6);
                        }
                    } else if (*item == 22) {
                        /*
                         * Item 22 checks the stage byte here. The last range covers
                         * 0x3C and 0x3D. Keep the six exclusions aligned with
                         * scenario_draw_item_list_panel. A stage can pass with no
                         * pickups left.
                         */
                        u32 value = D_8018F481;
                        u32 masked_value = value & 0xFF;
                        if ((masked_value == 0x27) | (masked_value == 0x2F) ||
                            (masked_value == 0x30) | (masked_value == 0x33) || (u32)(value - 0x3C) < 2) {
                            D_8021E194 = 0x400;
                            D_8021E368 = 0x54;
                            func_0015DF10(9);
                        } else {
                            D_8021E194 = 0x80;
                            func_0015DF10(6);
                        }
                    } else {
                        D_8021E194 = 0x80;
                        func_0015DF10(6);
                    }
                } else if (scenario_is_item_target_eligible(*item, 0, D_8021E3B4)) {
                    /*
                     * For use without a chosen member, show the squad with no cell
                     * selected and preserve the list scroll for the return transition.
                     */
                    D_801ED5B0 = -1;
                    D_801F0B94 = 56;
                    D_801F0B98 = 96;
                    D_80214F50 = 0x11;
                    D_8021E194 = 4;
                    D_8021E3BE = 1;
                    D_801F3618 = D_8021E3B4;
                    D_8021E360 = D_8021E3A0.field02;
                    func_0015DF10(6);
                } else {
                    D_8021E3A0.field08 = 0xFF;
                    func_0015DF10(9);
                }
            } else {
                D_8021E3A0.field08 = 0xFF;
                func_0015DF10(9);
            }
        } else if (*D_800C4BDC & D_801F0CA0->field02) {
            D_8021E194 = 0x40;
            D_80214F50 = 0;
            *item = 0;
            *target = 0;
            func_0015DF10(1);
        } else {
            stage_map_update_list_cursor((struct ShopCategoryRow *)&D_8021E3A0);
        }
        if (D_8021E3C3 != 0) selected = D_8021E3C0[D_8021E3A0.field00];
        else selected = D_801971F2[D_8021E3B4].items[D_8021E3A0.field00];
        /* Refresh the keyed details and parsed description on navigation input. */
        if (*D_800C4C4C & 0xC0F) {
            resource_free(D_8021E388[1]->content);
            func_001AB798((u8 *)D_8021E388[1], (u16)selected);
            resource_free(D_8021E388[2]->content);
            scenario_load_item_description_rows(D_8021E388[2], (u16)selected);
        }
        break;
    /* Build the target view once the transition counter reaches four. */
    case 2:
        if (D_8021E3BE >= 4) {
            if (D_8021E3C3 != 0) {
                Panel *a, *b, *c, *d;
                /*
                 * Keep matching map indices in ascending order and display up to five
                 * at once.
                 */
                i = 30;
                D_8021E3AA.field06 = -1;
                for (; i < 50; i++) {
                    unit = g_map_unit_ptrs[i];
                    if (unit->flags & MAP_UNIT_FLAG_PLAYER) continue;
                            if ((unit->flags & 0x01000031) == 0x01000031) {
                        D_8021E3AA.field06++;
                        D_8021E198[D_8021E3AA.field06] = i;
                    }
                }
                if (D_8021E3AA.field06 < 5) D_8021E3AA.field04 = D_8021E3AA.field06 + 1;
                else D_8021E3AA.field04 = 5;
                D_8021E388[3] = func_00051eb0(0x400, 0, scenario_draw_item_target_panel, 24, 168, 178, 176, 24, 60, 178,
                    (s16)(D_8021E3AA.field04 * 15 + 102));
                func_001AB798((u8 *)D_8021E388[3], D_8021E3B4);
                /*
                 * Exchange the details and target panels in the linked list. Adjacent
                 * panels need separate handling.
                 */
                a = D_8021E388[1]->link00;
                b = D_8021E388[3]->link00;
                c = D_8021E388[1]->link04;
                d = D_8021E388[3]->link04;
                /* Branch-local stores preserve the four link reads before mutation. */
                if (b == D_8021E388[1]) {
                    D_8021E388[3]->link00 = a;
                    D_8021E388[3]->link04 = D_8021E388[1];
                    D_8021E388[1]->link04 = d;
                    D_8021E388[1]->link00 = D_8021E388[3];
                } else {
                    D_8021E388[3]->link00 = a;
                    D_8021E388[3]->link04 = c;
                    D_8021E388[1]->link04 = d;
                    D_8021E388[1]->link00 = b;
                    c->link00 = D_8021E388[3];
                    b->link04 = D_8021E388[1];
                }
                if (a != 0) a->link04 = D_8021E388[3];
                if (d != 0) d->link00 = D_8021E388[1];
            } else {
                /* Five squad slots map to nine cells. Start at the position of slot 0. */
                D_8021E3AA.field06 = 4;
                D_8021E3AA.field04 = 5;
                D_801F3618 = D_8021E3B4;
                D_801ED5B0 = D_801971F2[D_8021E3B4].positions[0];
                D_801F0B94 = 56;
                D_801F0B98 = 85;
                D_8021E3B8 = D_801ED5B0;
            }
            D_8021E3AA.field08 = 0xFF;
            D_80214F50 = 0x11;
            D_8021E194 = 4;
            D_8021E3AA.field00 = 0;
            D_8021E3AA.field02 = 0;
            D_8021E3BE = 1;
            D_8021E360 = D_8021E3A0.field02;
        } else D_8021E3BE++;
        break;
    /*
     * Scroll the chosen item to the top while shrinking the list. Target input or the
     * prompt starts at counter 13 for inventory and 17 for a squad.
     */
    case 4:
        if (D_8021E3A0.field00 != D_8021E3A0.field02) D_8021E3A0.field02++;
        if (D_8021E3C3 != 0) {
            if (D_8021E3BE > D_8021E3A0.field06) {
                if (D_8021E3BE >= 13) {
                    if (item_get_target_mode(*item) & 1) D_8021E194 = 8;
                    else D_8021E194 = 0x80;
                }
            } else {
                /* Keep the two height calculations separate before subtraction. */
                Panel *window = D_8021E388[0];
                s32 full_height = (D_8021E3A0.field06 + 1) * 15;
                s32 frame_height = D_8021E3BE * 16 - 48;
                window->field38 = full_height - frame_height;
                goto resize_item;
            }
        } else if (D_8021E3BE >= 8) {
            if (D_8021E3BE >= 17) {
                if (item_get_target_mode(*item) & 1) {
                    D_8021E388[3] = func_00051eb0(0x400, 0, scenario_draw_item_target_panel, 24, 168, 178, 176, 24, 152, 178, 176);
                    func_001AB798((u8 *)D_8021E388[3], D_8021E3B4);
                    D_8021E194 = 8;
                } else D_8021E194 = 0x80;
            }
        } else {
            D_8021E388[0]->field38 = 173 - D_8021E3BE * 16;
            goto resize_item;
        }
        D_8021E3BE++;
        break;
    /*
     * Select a map index from the compact list or a member ID from the squad slot. The
     * target cursor itself retains the row or slot index.
     */
    case 8: {
        u8 selected;
        if (D_8021E3C3 != 0) selected = D_8021E198[D_8021E3AA.field00];
        else selected = D_801971F2[D_8021E3B4].members[D_8021E3AA.field00];
        if (*D_800C4BDC & D_801F0CA0->field00) {
            if (scenario_is_item_target_eligible(*item, selected, 0)) {
                if (D_8021E3C3 != 0) {
                    SceneVec3f point;
                    f32 dx, dz, distance, reference, scaled_distance;
                    f64 origin_x;
                    D_8021E194 = 0x80;
                    D_8021E3AA.field08 = D_8021E3AA.field00;
                    *target = selected;
                    if (D_8021E3BF == 0) {
                        D_8021E388[1]->field4C = 238;
                        D_8021E388[1]->field50 = 95;
                        D_8021E388[1]->field54 = 246;
                        D_8021E388[1]->field58 = 103;
                        func_00052284(D_8021E388[1]);
                        D_8021E3BF = 1;
                        D_80214F50 = 0;
                    }
                    /*
                     * Scale the horizontal focus offset by the camera distance in these
                     * two axes and the two functions of half field00. Normalize against
                     * the fixed reference and keep the unit's Y and Z.
                     */
                    dz = ((ScenarioCamera *)D_8018F58C)->eye_z - ((ScenarioCamera *)D_8018F58C)->target_z;
                    dx = ((ScenarioCamera *)D_8018F58C)->field18 - ((ScenarioCamera *)D_8018F58C)->field24;
                    unit = g_map_unit_ptrs[D_8021E198[D_8021E3AA.field00]];
                    distance = __builtin_sqrtf(dz * dz + dx * dx);
                    reference = __builtin_sqrtf(108.32835f);
                    origin_x = unit->pos[0];
                    scaled_distance = distance * sinf((f32)((f64)(((ScenarioCamera *)D_8018F58C)->field00 / 2.0f) * D_8021E1F0));
                    scaled_distance /= func_00020bf0((f32)((f64)(((ScenarioCamera *)D_8018F58C)->field00 / 2.0f) * D_8021E1F8));
                    reference *= sinf(0.61075f);
                    reference /= func_00020bf0(0.6125f);
                    scaled_distance /= reference;
                    /*
                     * D_8021E200 scales the X displacement by 4.8. State 0x2000 allows
                     * inspection before the use prompt.
                     */
                    point.x = origin_x - (f64)scaled_distance * D_8021E200;
                    point.y = unit->pos[1];
                    point.z = unit->pos[2];
                    D_801F3658 = D_8021E198[D_8021E3AA.field00];
                    stage_map_begin_camera_action(point.x, point.y, point.z, D_8018F58C, 32);
                    D_8021E194 = 0x2000;
                    func_0015DF10(6);
                } else if (D_801ED5B0 == D_801971F2[D_8021E3B4].positions[D_8021E3AA.field00]) {
                    /*
                     * A vacant cell leaves the slot cursor on its previous member.
                     * Require the cell to match that slot before accepting the ID.
                     */
                    D_8021E3B8 = D_801ED5B0;
                    D_8021E194 = 0x80;
                    D_8021E3AA.field08 = D_8021E3AA.field00;
                    *target = selected;
                    func_0015DF10(6);
                } else func_0015DF10(9);
            } else func_0015DF10(9);
        } else if (*D_800C4BDC & D_801F0CA0->field02) {
            D_8021E194 = 0x10;
            D_8021E3A0.field08 = 0xFF;
            *item = 0;
            *target = 0;
            func_0015DF10(1);
        } else if (D_8021E3C3 != 0) {
            stage_map_update_list_cursor((struct ShopCategoryRow *)&D_8021E3AA);
        } else {
            u8 position = D_801ED5B0;
            u16 buttons = *D_800C4C4C;
            /*
             * Take one direction per update. A vertical step is three cells and a
             * horizontal step stays in the same row.
             */
            if (buttons & 0x800) {
                if (position >= 3) position = D_801ED5B0 - 3;
            } else if (buttons & 0x400) {
                if (position < 6) position = D_801ED5B0 + 3;
            } else if (buttons & 0x100) {
                if ((u8)(position % 3) != 0) position = D_801ED5B0 - 1;
            } else if (buttons & 0x200) {
                if ((u8)(position % 3) != 2) position = D_801ED5B0 + 1;
            }
            if (position != D_801ED5B0) func_0015DF10(2);
            for (i = 0; i <= D_8021E3AA.field06; i++) {
                if (D_801971F2[D_8021E3B4].members[i] != 0 &&
                    position == D_801971F2[D_8021E3B4].positions[i]) D_8021E3AA.field00 = i;
            }
            D_801ED5B0 = position;
            D_8021E3B8 = position;
            selected = D_801971F2[D_8021E3B4].members[D_8021E3AA.field00];
            /* Cache HP and status for items 7 and 6. Soldier IDs use separate arrays. */
            if (selected < 100) {
                D_8021E3C4 = g_player_character_records[selected].record.hp;
                D_8021E3C8 = g_player_character_records[selected].record.status_flags;
            } else {
                D_8021E3C4 = g_player_soldier_hp_table[selected];
                D_8021E3C8 = POOL_FLAG(selected);
            }
        }
        break;
    }
    /*
     * Back out of targeting. Restore details if camera focus closed them, or remove the
     * squad display before expanding the list.
     */
    case 0x10:
        if (D_8021E3C3 != 0) {
            if (D_8021E3BF != 0) {
                D_8021E388[1] = func_00051eb0(0, 0, scenario_draw_item_details_panel, 238, 95, 246, 103, 188, 24, 296, 174);
                func_001AB798((u8 *)D_8021E388[1], D_8021E3C0[D_8021E3A0.field00]);
                D_8021E3BF = 0;
                D_801F3658 = -1;
                D_80214F50 = 0;
            }
        } else {
            D_801F3618 = -1;
            D_80214F50 = 0x12;
        }
        func_00052284(D_8021E388[3]);
        D_8021E194 = 0x20;
        D_8021E3BE = 1;
        D_8021E388[3] = 0;
        D_8021E3AA.field06 = -1;
        break;
    /* Restore the scroll saved in D_8021E360 as the list regains its height. */
    case 0x20:
        if (D_8021E3C3 != 0) {
            if (D_8021E3BE >= 9) {
                if (D_8021E3A0.field02 != D_8021E360) D_8021E3A0.field02--;
                if (D_8021E3A0.field06 + 8 >= D_8021E3BE) {
                    D_8021E388[0]->field38 = D_8021E3BE * 16 - 64;
                    func_001ADC8C((CombatDrawVertex *)D_8021E388[0], (s16)D_8021E388[0]->field2C,
                        (s16)D_8021E388[0]->field30, (s16)D_8021E388[0]->field34,
                        (s16)D_8021E388[0]->field38);
                } else {
                    D_8021E194 = 1;
                }
            }
        } else {
            if (D_8021E3A0.field02 != D_8021E360) D_8021E3A0.field02--;
            if (D_8021E3BE >= 8) D_8021E194 = 1;
            else {
                D_8021E388[0]->field38 = D_8021E3BE * 16 + 64;
resize_item:
                func_001ADC8C((CombatDrawVertex *)D_8021E388[0], (s16)D_8021E388[0]->field2C,
                    (s16)D_8021E388[0]->field30, (s16)D_8021E388[0]->field34,
                    (s16)D_8021E388[0]->field38);
            }
        }
        D_8021E3BE++;
        break;
    /*
     * Close active panels once. A nonzero D_8021E3BF means panel 1 was already closed
     * for the camera view.
     */
    case 0x40:
        func_00052284(D_8021E388[0]);
        if (D_8021E3BF == 0) func_00052284(D_8021E388[1]);
        func_00052284(D_8021E388[2]);
        if (D_8021E388[3] != 0) func_00052284(D_8021E388[3]);
        if (D_8021E388[4] != 0) {
            func_00052284(D_8021E388[4]);
            func_00052284(D_8021E388[5]);
        }
        if (D_8021E3BF != 0) D_801F3658 = -1;
        D_8021E194 = 0x4000;
        D_8021E3BE = 0;
        break;
    /*
     * The withdrawal prompt names the leader of the first legion squad or of the solo
     * squad. Other prompts use the item name.
     */
    case 0x80:
        if (D_8021E3C3 != 0) selected = D_8021E3C0[D_8021E3A0.field00];
        else selected = D_801971F2[D_8021E3B4].items[D_8021E3A0.field00];
        if (*item == 8) {
            unit = g_map_unit_ptrs[group];
            if (unit->flags & 0x40)
                D_8021E36C = &g_player_character_records[D_801971F2[LOCATION_BYTE(func_0012E968(unit))].members[0]];
            else D_8021E36C = &g_player_character_records[D_801971F2[D_8021E3B4].members[0]];
        } else D_8021E36C = item_get_name((u8)selected);
        D_8021E194 = 0x100;
        break;
    case 0x100:
        {
            s32 message;
            u8 result;
            /*
             * Messages 30 and 125 distinguish solo and legion withdrawal. Accept only
             * result 1 with choice index zero.
             */
            if (*item == 8) {
                message = 30;
                unit = g_map_unit_ptrs[group];
                if (unit->flags & 0x40) message = 125;
            } else message = 101;
            result = stage_map_update_choice_dialog(message, D_8021E36C, 0, 0, 0, 2, 100);
            if (result == 1) {
                if (D_8019EE40 == 0) {
                    if (D_8021E3C3 == 0 && ((*item != 0) & (*item != 8))) {
                        u16 item_value = *item;
                        u8 member = *target;
                        u16 current, cap;
                        /*
                         * Preview once to preserve the rolls for IDs 10 through 19. For
                         * fatigue items 4 and 5, func_00041098 returns 20 and 50
                         * respectively. It subtracts that amount from character fatigue
                         * down to zero and leaves soldier fatigue alone.
                         */
                        D_8021E364 = func_00041098(0, 0, item_value, member);
                        if (item_value < 4) {
                            if (item_value == 3) {
                                /*
                                 * Item 3 offers 150 HP. Show each valid target's capped
                                 * gain. Retain the largest for group application, where
                                 * each character has its own ceiling.
                                 */
                                s32 maximum_gain;
                                i = 0;
                                maximum_gain = 0;
                                for (; i < 5; i++) {
                                    s32 blocked, gain;
                                    member = D_801971F2[D_8021E3B4].members[i];
                                    if (member != 0) {
                                        if (member < 100) {
                                            current = g_player_character_records[member].record.hp;
                                            cap = g_player_character_records[member].record.max_hp;
                                            blocked = g_player_character_records[member].record.status_flags & 4;
                                        } else {
                                            u32 segments, total;
                                            u16 third;
                                            current = g_player_soldier_hp_table[member];
                                            /*
                                             * Limit soldiers to their remaining HP
                                             * groups. Divide the pool maximum into
                                             * thirds and add the remainder only when
                                             * all three groups remain.
                                             */
                                            segments = func_00040FF4(0, member) & 0xFF;
                                            total = g_player_soldier_hp_table[99];
                                            third = total / 3;
                                            cap = third * segments;
                                            if (segments == 3) cap += total % 3;
                                            blocked = POOL_FLAG(member) & 4;
                                        }
                                        if ((current == 0) | (blocked != 0)) {
                                            /*
                                             * A final argument of 0xFF skips this pair.
                                             * An unblocked member at full HP still gets
                                             * a pair with zero gain.
                                             */
                                            scenario_init_item_effect_pair(item_value, 0, 0, i, 0xFF);
                                        } else {
                                            gain = (u16)cap < (u16)current + D_8021E364 ? (u16)cap - (u16)current : D_8021E364;
                                            if (maximum_gain < gain) maximum_gain = gain;
                                            scenario_init_item_effect_pair(item_value, D_8021E3B4, gain, i, i);
                                        }
                                    } else scenario_init_item_effect_pair(item_value, 0, 0, i, 0xFF);
                                }
                                D_8021E364 = maximum_gain;
                            } else {
                                s32 gain;
                                if (member < 100) {
                                    current = g_player_character_records[member].record.hp;
                                    cap = g_player_character_records[member].record.max_hp;
                                } else {
                                    u32 segments, total;
                                    u16 third;
                                    current = g_player_soldier_hp_table[member];
                                    segments = func_00040FF4(0, member) & 0xFF;
                                    total = D_80190F82.entries[0];
                                    third = total / 3;
                                    cap = third * segments;
                                    if (segments == 3) cap += total % 3;
                                }
                                /*
                                 * For items 1 and 2 retain only the gain that fits.
                                 * Pair 0 uses the member slot at the low byte of
                                 * D_8021E3AA.field00 for positioning.
                                 */
                                gain = (u16)current + D_8021E364 > (u16)cap ? (u16)cap - (u16)current : D_8021E364;
                                D_8021E364 = gain;
                                scenario_init_item_effect_pair(item_value, D_8021E3B4, gain, 0, D_8021E3AB[0]);
                            }
                        } else if (item_get_target_mode(item_value) & 1) {
                            scenario_init_item_effect_pair(item_value, D_8021E3B4, D_8021E364, 0, D_8021E3AB[0]);
                        } else {
                            /*
                             * Other group previews give the same value to each living
                             * member with bit 0x04 clear. Pair indices follow squad
                             * slots, including gaps.
                             */
                            for (i = 0; i < 5; i++) {
                                s32 blocked;
                                member = D_801971F2[D_8021E3B4].members[i];
                                if (member != 0) {
                                    if (member < 100) {
                                        current = g_player_character_records[member].record.hp;
                                        blocked = g_player_character_records[member].record.status_flags & 4;
                                    } else {
                                        current = g_player_soldier_hp_table[member];
                                        blocked = POOL_FLAG(member) & 4;
                                    }
                                    if ((current == 0) | (blocked != 0)) {
                                        scenario_init_item_effect_pair(item_value, 0, 0, i, 0xFF);
                                    } else {
                                        scenario_init_item_effect_pair(item_value, D_8021E3B4, D_8021E364, i, i);
                                    }
                                } else scenario_init_item_effect_pair(item_value, 0, 0, i, 0xFF);
                            }
                        }
                        D_801ED5B0 = -1;
                        D_8021E194 = 0x8000;
                        D_8021E3BE = 0;
                    } else D_8021E194 = 0x40;
                    D_80214F50 = 0xF;
                    /*
                     * Spend inventory items and withdrawal now, before the caller runs
                     * their effects. Only a packed item also clears a slot and reduces
                     * the equipped count.
                     */
                    if (D_8021E3C3 != 0 || *item == 8) {
                        u8 inventory = inventory_find_item_index(*item);
                        if (D_8021E3C3 == 0) {
                            D_801971F2[D_8021E3B4].items[D_8021E3A0.field00] = 0;
                            g_item_inventory[inventory].field02--;
                        }
                        g_item_inventory[inventory].field03--;
                    }
                } else {
                    D_8021E369 = 0;
                    D_8021E194 = 0x200;
                }
                func_0015DF10(6);
            } else if (result == 3) {
                D_8021E369 = 0;
                D_8021E194 = 0x200;
                func_0015DF10(1);
            }
        }
        break;
    /* A declined prompt restores the picker if one exists, otherwise the list. */
    case 0x200:
        if (D_8021E3AA.field06 >= 0) {
            D_8021E194 = 8;
            D_8021E3AA.field08 = 0xFF;
        } else {
            if (D_8021E3C3 != 0 || *item == 8) D_8021E194 = 1;
            else {
                D_801F3618 = -1;
                D_80214F50 = 0x12;
                D_8021E194 = 0x20;
                D_8021E3BE = 1;
                D_8021E3AA.field06 = -1;
            }
            D_8021E3A0.field08 = 0xFF;
        }
        break;
    /*
     * Rejections wait through the message in 0x800. A selected item permits a retry. An
     * empty inventory at entry releases resources and returns zero.
     */
    case 0x400:
        D_8021E194 = 0x800;
        break;
    case 0x800:
        if (stage_map_update_message_dialog(D_8021E368, 0, 0, 0, 1, 0x70) != 2) {
            D_8021E194 = 0x1000;
            func_0015DF10(6);
        }
        break;
    case 0x1000:
        if (*item != 0) {
            D_8021E194 = 1;
            D_8021E388[3] = 0;
            D_8021E3A0.field08 = 0xFF;
        } else {
            func_001AB768();
            D_8021E194 = 0;
        }
        break;
    /* Confirm the focused map unit or return to target selection without paying. */
    case 0x2000:
        if (*D_800C4BDC & D_801F0CA0->field00) {
            D_8021E194 = 0x80;
            func_0015DF10(6);
        } else if (*D_800C4BDC & D_801F0CA0->field02) {
            D_8021E194 = 8;
            D_8021E3AA.field08 = 0xFF;
            func_0015DF10(1);
        }
        break;
    /* Wait for the panel close counter before releasing the two resource banks. */
    case 0x4000:
        if (D_8021E3BE >= 11) {
            func_001AB768();
            D_8021E194 = 0;
        }
        D_8021E3BE++;
        break;
    /*
     * Ordinary squad items reach this state with stock still intact. Items 6 and 7
     * apply at count 12 and again at completion on the single target path.
     */
    case 0x8000:
        if (D_8021E3BE < 12) {
            D_8021E3BE++;
            if (D_8021E3BE == 12 && (u32)(*item - 6) < 2) {
                func_00041098(1, D_8021E364, *item, *target);
            }
        } else {
            if (D_80214F68 == 0) {
                u8 inventory;
                /*
                 * Require the first label enable byte after the shared animation flag
                 * clears. Clear both track enables only after seeing that completion
                 * signal.
                 */
                if (D_80214ED9[0] == 0) break;
                D_80214ECB[0] = 0;
                D_80214ED9[0] = 0;
                D_8021E194 = 0x20;
                D_8021E3BE = 1;
                D_801F3618 = -1;
                D_8021E3A0.field08 = 0xFF;
                D_8021E3B8 = -1;
                D_8021E3AA.field06 = -1;
                /*
                 * This is the deferred charge. Leave a gap in the pack until
                 * func_001B0F78 compacts the squad row on menu exit.
                 */
                inventory = inventory_find_item_index(*item);
                if (D_8021E3C3 == 0) {
                    D_801971F2[D_8021E3B4].items[D_8021E3A0.field00] = 0;
                    g_item_inventory[inventory].field02--;
                }
                g_item_inventory[inventory].field03--;
                resource_free(D_8021E388[2]->content);
                scenario_load_item_description_rows(D_8021E388[2], 0);
                /*
                 * Group application tests for mode 2 exactly. Item 20 changes one squad
                 * byte instead of applying an effect per member.
                 */
                if (item_get_target_mode(*item) == 2) {
                    if (*item == 20) {
                        /*
                         * field_0A here is unity at +0x0C in SquadRecord. Add the
                         * remainder modulo 5 plus 1 and cap at 100. The battle win path
                         * has its own cap of 99.
                         */
                        D_801971F2[D_8021E3B4].field_0A += rand() % 5 + 1;
                        if (D_801971F2[D_8021E3B4].field_0A >= 101)
                            D_801971F2[D_8021E3B4].field_0A = 100;
                    } else {
                        /*
                         * Recheck health and bit 0x04 at application time. Empty slots
                         * contribute no effect.
                         */
                        for (i = 0; i < 5; i++) {
                            u8 member = D_801971F2[D_8021E3B4].members[i];
                            u16 current;
                            s32 blocked;
                            if (member < 100) {
                                current = g_player_character_records[member].record.hp;
                                blocked = g_player_character_records[member].record.status_flags & 4;
                            } else {
                                current = g_player_soldier_hp_table[member];
                                blocked = POOL_FLAG(member) & 4;
                            }
                            if (((member != 0) & (current != 0)) && blocked == 0) {
                                if (member < 100) func_00041098(1, D_8021E364, *item, member);
                                else {
                                    /*
                                     * Pass the gap to the soldier segment cap. For
                                     * healing IDs 1 to 3 the engine computes its own
                                     * limit and adds the fixed item amount.
                                     */
                                    u16 previous = g_player_soldier_hp_table[member];
                                    u8 segments = func_00040FF4(0, member) & 0xFF;
                                    u16 third = g_player_soldier_hp_table[99] / 3;
                                    s32 cap = third * segments;
                                    if (segments == 3) cap += (u16)(g_player_soldier_hp_table[99] % 3);
                                    func_00041098(1, cap - previous, *item, member);
                                }
                            }
                        }
                    }
                } else {
                    func_00041098(1, D_8021E364, *item, *target);
                    /*
                     * When item 6 or 7 targets the leader, reset movement. Clear
                     * destination bit 0x00800000 and bit 0x02000000 and use the current
                     * position and map cell.
                     */
                    if ((u32)(*item - 6) < 2 && *target == D_801971F2[D_8021E3B4].members[0]) {
                        unit = g_map_unit_ptrs[D_801F3658];
                        func_0010746C(unit);
                        unit->words_7c[2] = -1;
                        unit->words_7c[1] = -1;
                        unit->bytes_90[2] = 0;
                        unit->bytes_90[1] = 0;
                        unit->bytes_b8[0] = 0;
                        unit->flags &= 0xFF7FFFFF;
                        unit->dest_pos[0] = unit->pos[0];
                        unit->dest_pos[1] = unit->pos[1];
                        unit->dest_pos[2] = unit->pos[2];
                        unit->home_tile = unit->map_cell;
                        unit->flags &= 0xFDFFFFFF;
                    }
                }
                if (D_8021E388[3] != 0) {
                    func_00052284(D_8021E388[3]);
                    D_8021E388[3] = 0;
                }
            }
            /*
             * Start the sprite track once. The first item's ID selects sound 19 below
             * 6, 20 for 6 and 7, or 21 from 8 up.
             */
            if (D_80214F68 != 0 && D_80214ECB[0] == 0) {
                D_80214ECB[0] = 1;
                if (D_80214EC0 < 6) func_0015DF10(19);
                else if (D_80214EC0 >= 8) func_0015DF10(21);
                else func_0015DF10(20);
            }
            scenario_advance_item_effects();
        }
        break;
    }
    return D_8021E194;
}

#undef POOL_FLAG
#undef LOCATION_BYTE

/* === Menu resources and descriptions === */

/* Acquire the icon and digit resources used by the item list. */
void func_001AB72C(void) {
    D_8021E3CC = resource_load_decompressed(0x1DF7BF8);
    D_8021E3D0 = resource_load_decompressed(0x1DC2EE8);
}

/* Release both menu resources when the list closes or opens empty. */
void func_001AB768(void) {
    resource_free(D_8021E3CC);
    resource_free(D_8021E3D0);
}

/* Attach a new PanelContent to the panel at data and store its lookup key. */
void func_001AB798(u8 *data, s32 key) {
    Panel *panel = (Panel *)data;
    PanelContent *content = resource_alloc(sizeof(PanelContent));

    panel->content = content;
    content->key = key;
    content->field5F0 = 0xFF;
}

/*
 * Load the low halfword of item from text bank 3, or use the fallback for zero. Attach
 * the text and up to 48 row pointers to window. Each pointer refers into the panel's
 * own copy of the text.
 */
void scenario_load_item_description_rows(Panel *window, s32 item)
{
    u8 buffer[0x500];
    PanelContent *data;
    u8 *cursor;
    s32 count;
    s32 consumed;
    s32 item_half = item & 0xFFFF;

    window->content = resource_alloc(0x604);
    bzero(buffer, 0x500);
    if (item_half != 0) {
        panel_load_text_bank_entry(buffer, 3, item_half);
    } else {
        bcopy(D_8021DF60, buffer, 0x500);
    }
    data = window->content;
    data->key = item;
    bcopy(buffer, data, 0x500);
    cursor = data->text;
    count = 1;
    consumed = 0;
    data->rows[0] = cursor;
    data->field5F7 = 0;
    /*
     * Scan up to 0x500 bytes. Lead bytes 0x81 to 0x9F and 0xE0 to 0xFC consume two
     * bytes. The pairs 0x40 0x6E and 0x81 0x97 both terminate a row and advance past
     * the delimiter.
     */
    do {
        u16 first = cursor[0];
        u8 second = cursor[1];
        if ((first < 0x81U) ||
            (((first >= 0xA0U) && (first < 0xE0U)) | (first >= 0xFDU))) {
            if ((first == 0x40) & (second == 0x6E)) {
                cursor[0] = 0;
                cursor += 2;
                data->rows[count] = cursor;
                count++;
                consumed += 2;
                if (count >= 48) {
                    consumed = 0x500;
                }
            } else {
                cursor++;
                consumed++;
            }
        } else if ((first == 0x81) & (second == 0x97)) {
            cursor[0] = 0;
            cursor += 2;
            data->rows[count] = cursor;
            count++;
            consumed += 2;
            if (count >= 48) {
                consumed = 0x500;
            }
        } else {
            cursor += 2;
            consumed += 2;
        }
    } while (consumed < 0x500);
    data->field5F0 = 0xFF;
    /* Show two rows at a time with a 15 pixel line step. */
    data->field5F4 = 2;
    data->field5F5 = count;
    data->field5F1 = 0;
    data->field5F2 = 0;
    data->field5F6 = 0xF;
}

#define PAIR COMBAT_DRAW_PAIR
#define STAGE_PAIR(id, a, b) ((((id) & 255) == (a)) | (((id) & 255) == (b)))
#define SYNC() PAIR(0xE7000000, 0)
#define PANEL_LIST() PAIR(0xDE000000, (u32)D_80213648)
#define PIXEL(v) (((u32)(v) * 4) & (u32)(~(s32)(s16)((u32)(v) * 4) >> 31) & 0xFFC)

/* === Item and target panels === */

/*
 * Draw up to eight rows at the panel's page alpha. The cursor highlights the current
 * row, while a confirmed row shifts four pixels to the right. Inventory mode also
 * prints total stock.
 */
void scenario_draw_item_list_panel(Panel *panel, s32 page)
{
    u8 visible;
    s32 y, x;
    s32 i;
    s32 arrow_y;
    s32 row;
    s32 pulse;
    PanelContent *content;
    u32 sync_opcode;
    s32 negative_origin_y;
    s32 row_height;
    if (!PANEL_ALPHA(panel, page)) return;
    /*
     * Animate the cursor and highlight in states 1, 8, 0x100 and 0x2000. The high bit
     * of D_8021E3BC reverses the intensity step.
     */
    if (D_8021E194 & 0x2109) {
        D_80214F4C++;
        D_80214F4C %= 8;
        pulse = D_8021E3BC;
        if ((pulse & 0x7F) >= 31) D_8021E3BC = (D_8021E3BC & 0x80) ^ 0x80;
        D_8021E3BC++;
        if (D_8021E3BC & 0x80) D_8021E3BD += 2;
        else D_8021E3BD -= 2;
    } else D_80214F4C = 0;
    y = panel->field30;
    content = panel->content;
    SYNC();
    if ((u16)panel->field28 != 3) func_000523b4(PANEL_ALPHA(panel, page));
    else stage_map_set_scissor(PANEL_RECT(panel, 0), PANEL_RECT(panel, 1), PANEL_RECT(panel, 2), PANEL_RECT(panel, 3));
    {
        s16 limit = D_8021E3A6;
        if (limit + 1 >= 9) visible = 8;
        else visible = limit + 1;
    }

    {
        Panel *alpha_panel;
        row_height = 16;
        i = 0;
        if (i < visible) {
            sync_opcode = 0xE7000000;
            for (; i < visible; i++) {
                s32 row_y = y + i * 16;
                arrow_y = i * row_height;
                alpha_panel = (Panel *)((u32)(page * 2) + (u32)panel);
                row = i + D_8021E3A0.field02;

                x = panel->field2C;
                if ((s16)D_8021E3A0.field08 == row) x += 4;
                if (row <= D_8021E3A0.field06) {
                    MapUnit *unit;
                    s32 record;
                    u16 item;
                    u8 entry;
                    u8 stage;
                    s32 stage_id;
                    PANEL_LIST();
                    stage_map_load_icon_texture(D_80210AA8, D_80210A20, 16, 16, 2);
                    stage_map_draw_icon(x + 4, row_y + 21, 19);
                    PAIR(sync_opcode, 0);
                    /*
                     * This lookup uses the panel key in both modes, even though
                     * inventory mode supplies -1 for the group.
                     */
                    unit = g_map_unit_ptrs[content->key];
                    record = func_0012E968(unit);
                    if (!D_8021E3C3) entry = D_801971F2[content->key].items[row];
                    else entry = D_8021E3C0[row];
                    /*
                     * Shade the restricted withdrawal and pickup rows and IDs 24 or
                     * higher. These duplicate the state 1 checks, so edit both sites to
                     * change availability.
                     */
                    if (((u8)entry == 8 && (!content->key || ((unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) && !D_801969BA[record][0]))) ||
                        (u8)entry >= 24 ||
                        ((u8)entry == 22 && ((stage = D_8018F481, stage_id = (u8)stage),
                            (STAGE_PAIR(stage_id, 39, 47) || STAGE_PAIR(stage_id, 48, 51) ||
                             (u32)(stage - 60) < 2U)))) {
                        s32 alpha;
                        u32 shade;
                        CombatDrawCommand *color;
                        PAIR(sync_opcode, 0);
                        PAIR(0xE200001C, 0x00504240);
                        PAIR(0xE3001001, 0x8000);
                        color = g_display_list_cursor++;
                        color->first = 0xFA000000;
                        alpha = alpha_panel->field18;
                        /* Cap the overlay alpha at 128. */
                        if (alpha <= 128) shade = alpha | ~255; else shade = -128;
                        color->second = shade;
                        PAIR(0xFD500000, (u32)(D_801F0B90 + 0x5B48));
                        PAIR(0xF5500000, 0x07000240);
                        PAIR(0xE6000000, 0);
                        PAIR(0xF3000000, 0x0703F800);
                        PAIR(sync_opcode, 0);
                        PAIR(0xF5400200, 0x240);
                        PAIR(0xF2000000, 0x3C03C);
                        stage_map_load_palette_16((u32)(D_801F36C0 + 0x8E0));
                        {
                            CombatDrawCommand *commands = g_display_list_cursor;
                            CombatDrawCommand *texture;
                            s32 wrapped_x, scaled;
                            u32 origin;
                            s32 top;
                            g_display_list_cursor = commands + 1;
                            commands[0].first = sync_opcode;
                            commands[0].second = 0;
                            g_display_list_cursor = commands + 2;
                            commands[1].first = (PIXEL(x + 148) << 12) | ((PIXEL(row_y + 32) | 0xE4000000) & 0xFF000FFFU);
                            wrapped_x = (s16)((u32)(x + 20) << 2);
                            commands[1].second = (PIXEL(x + 20) << 12) | PIXEL(row_y + 24);
                            texture = commands + 2;
                            g_display_list_cursor = commands + 3;
                            texture->first = 0xE1000000;
                            if (wrapped_x < 0) {
                                scaled = wrapped_x;
                                if (scaled > 0) scaled = 0;
                                scaled = -scaled;
                                origin = (u32)scaled << 16;
                            } else {
                                origin = 0;
                            }
                            top = row_y + 24;
                            if ((s32)((u32)top << 2) < 0) {
                                s32 clipped, nonpositive;
                                top = (u32)top << 18;
                                scaled = (s32)top >> 13;
                                nonpositive = (s32)scaled <= 0;
                                nonpositive = -nonpositive;
                                scaled &= nonpositive;
                                clipped = 32 - scaled;
                                texture->second = origin | (u16)clipped;
                            } else {
                                texture->second = origin | 32;
                            }
                            PAIR(0xF1000000, 0x00800400);
                            PAIR(sync_opcode, 0);
                        }
                        PAIR(sync_opcode, 0);
                        PAIR(0xE200001C, 0x0F0A7008);
                        func_000523b4(alpha_panel->field18);
                        PAIR(sync_opcode, 0);
                    }
                    PANEL_LIST();
                    stage_map_load_palette_16((u32)D_80210258);
                    PAIR(sync_opcode, 0);
                    if (D_8021E3A0.field00 == row) {
                        stage_map_draw_selection_highlight(panel->field2C, panel->field34, row_y + 20, row_y + 36, D_8021E3BD);
                        if ((u16)panel->field28 != 3) stage_map_set_draw_alpha(alpha_panel->field18);
                        func_00050604();
                        stage_map_load_palette_16((u32)D_80211530);
                    }
                    item = D_8021E3C3 ? D_8021E3C0[row] : D_801971F2[content->key].items[row];
                    func_0004ef34(item_get_name(item), x + 20, row_y + 21);
                    func_00050614();
                    if (item) {
                        PAIR(0xE3001001, 0x8000);
                        stage_map_load_palette_256((u32)D_8021E3CC);
                        func_001ADB8C((void *)(x + 4), row_y + 20, item);
                    }
                    /*
                     * Hide the list cursor while the target cursor has a valid last
                     * row.
                     */
                    if (D_8021E3A0.field00 == row && D_8021E3AA.field06 == -1) {
                        s32 offset = D_8021E194 == 1 ? (D_80214F4C >= 4 ? 7 - D_80214F4C : D_80214F4C) : 0;
                        stage_map_set_scissor(panel->field2C - 16, PANEL_RECT(panel, 1), panel->field34 - 1, PANEL_RECT(panel, 3));
                        negative_origin_y = -(u32)y;
                        panel_draw_selection_cursor(x + offset - 12, (arrow_y - negative_origin_y) + 23);
                    }
                }
            }
        }
    }
    if (D_8021E3C3) {
        PANEL_LIST();
        stage_map_load_icon_texture((void *)D_80211558, D_8021E3D0, 80, 17, 2);
        for (i = 0; i < visible; i++) {
            row = i + D_8021E3A0.field02;
            x = panel->field2C;
            if ((s16)D_8021E3A0.field08 == row) x += 4;
            if (row <= D_8021E3A0.field06) {
                stage_map_load_palette_16((u32)(D_8021E3A0.field00 == row || (s16)D_8021E3A0.field08 == row ? D_80211578 : D_80211558));
                /* The number shown is field03, with no deduction for equipped stock. */
                stage_map_draw_magnitude_digits(x + 128, y + i * 16 + 23, g_item_inventory[(u16)inventory_find_item_index(D_8021E3C0[row])].field03, 2);
            }
        }
    }
    x = panel->field2C;
    PANEL_LIST();
    stage_map_load_palette_256((u32)D_80211BC8);
    PAIR(0xFD500000, (u32)D_802115A0);
    PAIR(0xF5500000, 0x07000000);
    PAIR(0xE6000000, 0);
    PAIR(0xF3000000, 0x0730F093);
    SYNC();
    PAIR(0xF5481C00, 0);
    PAIR(0xF2000000, 0x1BC034);
    {
        CombatDrawCommand *commands = g_display_list_cursor;
        CombatDrawCommand *texture;
        s32 wrapped_x, scaled;
        u32 origin, vertical;
        g_display_list_cursor = commands + 1;
        commands[0].first = 0xE7000000;
        commands[0].second = 0;
        g_display_list_cursor = commands + 2;
        commands[1].first = (PIXEL(x + 18) << 12) | ((PIXEL(y + 19) | 0xE4000000) & 0xFF000FFFU);
        wrapped_x = (s16)((u32)(x + 4) << 2);
        commands[1].second = (PIXEL(x + 4) << 12) | PIXEL(y + 5);
        texture = commands + 2;
        g_display_list_cursor = commands + 3;
        texture->first = 0xE1000000;
        if (wrapped_x < 0) {
            scaled = wrapped_x * 8;
            if (scaled > 0) scaled = 0;
            scaled = 0xC00 - scaled;
            origin = (u32)scaled << 16;
        } else {
            origin = 0x0C000000;
        }
        texture->second = origin;
        if ((s32)((u32)(y + 5) << 2) < 0) {
            s32 clipped, nonpositive;
            clipped = (s32)((u32)(y + 5) << 18) >> 13;
            nonpositive = (s32)clipped <= 0;
            nonpositive = -nonpositive;
            clipped &= nonpositive;
            clipped = 0 - clipped;
            vertical = (u16)clipped;
            texture->second = origin | vertical;
        }
        PAIR(0xF1000000, 0x04000400);
        SYNC();
    }
    stage_map_set_scissor(panel->field2C, panel->field30 - 8, panel->field34 + 8, panel->field38);
    PANEL_LIST();
    PAIR(0xE3001201, 0);
    stage_map_load_icon_texture((void *)D_80212318, (void *)D_80211DD0, 48, 56, 2);
    stage_map_draw_icon(x + 32, y - 3, 42);
    if (D_8021E3C3) stage_map_draw_icon(x + 128, y - 3, 88);
    if ((D_8021E194 & 1) && D_8021E3A0.field04 <= D_8021E3A0.field06) {
        func_000535d0(panel, (u8)D_8021E3A0.field02, (u8)D_8021E3A0.field04, (u8)D_8021E3A0.field06,
            panel->field34 - 4, panel->field30 + 24, panel->field38 - 12);
    }
}

#undef PAIR
#undef STAGE_PAIR
#undef SYNC
#undef PANEL_LIST
#undef PIXEL

#define PANEL_LEVEL(p) (((s16 *)(p)->pad1A)[0])
#define PANEL_STEP(p) (((s16 *)(p)->pad1A)[1])
#define SLOT_ALPHA(panel, slot) (((s16 *)&(panel)->field18)[slot])

/*
 * Draw category and target mode from the panel's item key. Advance the preview fade and
 * draw member details only when the selected slot still matches the hovered cell.
 */
void scenario_draw_item_details_panel(Panel *panel, s32 slot)
{
    s32 x = panel->field2C;
    s32 y = panel->field30;
    PanelContent *content = panel->content;
    u16 item;
    u8 state;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (!(D_80214F50 & 0xF0)) func_000523b4(SLOT_ALPHA(panel, slot));
    item = (u16)content->key;
    if (item) {
        func_0004ef34((void *)D_80213108[item_get_category(item)], x + 4, y + 4);
        func_0004ef34((void *)D_8021311C[item_get_category(item)], x + 32, y + 17);
        func_0004ef34((void *)D_80213130[item_get_target_mode(item)], x + 32, y + 47);
    } else {
        s32 center = func_0005148c(D_8021DF68) / 2 - 52;
        func_0004ef34(D_8021DF68, x - center, y + 4);
        func_0004ef34((void *)D_80213130[0], x + 32, y + 17);
    }
    func_0004ef34(D_8021DF78, x + 4, y + 34);

    state = D_80214F50;
    if (state) {
        /*
         * Low nibble 1 or 2 starts the fade. States 3 and 4 change alpha by 32 once the
         * delay drops below four. The counters allow eight steps up or fourteen down.
         */
        switch (state & 15) {
        case 1:
            D_8021E372[0] = 8;
            PANEL_LEVEL(panel) = 0;
            PANEL_STEP(panel) = 32;
            D_8021E370[0] = 8;
            D_80214F50 = 0x13;
            break;
        case 2:
            D_8021E372[0] = 14;
            PANEL_LEVEL(panel) = 255;
            PANEL_STEP(panel) = 32;
            D_8021E370[0] = 8;
            D_80214F50 = 0x14;
            break;
        case 3:
            if (D_8021E370[0] < 4U) {
                if (D_8021E372[0])
                    PANEL_LEVEL(panel) = PANEL_LEVEL(panel) + PANEL_STEP(panel) < 256
                        ? (u16)PANEL_LEVEL(panel) + (u16)PANEL_STEP(panel) : 255;
                else D_80214F50 = 0xFF;
                D_8021E372[0]--;
            }
            if (D_8021E370[0]) D_8021E370[0]--;
            break;
        case 4:
            if (D_8021E370[0] < 4U) {
                if (D_8021E372[0])
                    PANEL_LEVEL(panel) = PANEL_LEVEL(panel) - PANEL_STEP(panel) >= 0
                        ? (u16)PANEL_LEVEL(panel) - (u16)PANEL_STEP(panel) : 0;
                else D_80214F50 = 0;
                D_8021E372[0]--;
            }
            if (D_8021E370[0]) D_8021E370[0]--;
            break;
        case 0: PANEL_LEVEL(panel) = 0; break;
        case 15: PANEL_LEVEL(panel) = 255; break;
        }
        /*
         * The exact state 0x0F uses the panel slot alpha. State 0xFF uses the full
         * preview level.
         */
        stage_map_set_draw_alpha(D_80214F50 == 15 ? SLOT_ALPHA(panel, slot) : PANEL_LEVEL(panel));
        if (D_8021E3C3 == 0 && D_8021E3B8 == D_801971F2[D_8021E3B4].positions[D_8021E3AA.field00]) {
            func_001AD0E4(item, x, y);
        }
    }
}

#undef PANEL_LEVEL
#undef PANEL_STEP
#undef SLOT_ALPHA

/* Draw the visible text rows from the scroll index using the given panel slot alpha. */
void scenario_draw_item_description_rows(Panel *panel, s32 slot) {
    s16 *alpha = (s16 *)(slot * 2 + (s32)panel);
    s32 i;
    if (alpha[0xC] != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        PanelContent *content = panel->content;
        CombatDrawCommand *g = g_display_list_cursor;
        g->first = 0xE7000000;
        g->second = 0;
        g_display_list_cursor = g + 1;
        func_000523b4(alpha[0xC]);
        for (i = 0; i < content->field5F4; i++) {
            s32 j = content->field5F1 + i;
            if (j < content->field5F5) {
                s32 dy = i * content->field5F6;
                dy += 5;
                func_0004ef34((s8 *)panel->content->rows[j], x + 6, y + dy);
            }
        }
    }
}

/* The scroll halfword sits two bytes into ScenarioCursor. */
#define CURSOR_FROM_SCROLL(p) ((ScenarioCursor *)((u8 *)(p) - 2))

/*
 * List up to five scenario leaders per page for inventory targeting. In squad mode show
 * the hovered character and mark slot 0, with a separate marker variant for a legion
 * anchor.
 */
void scenario_draw_item_target_panel(Panel *panel, s32 page)
{
    const s16 *scroll;
    s32 x, y, i, row, step;
    u8 visible;
    s32 row_y, arrow_y, right;
    MapUnit *unit;
    if (!PANEL_ALPHA(panel, page)) return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    if (D_8021E3C3) {
        func_0004ef34((void *)D_801ED290[STAGE_MESSAGE_ITEM_TARGET_0], x + 8, y + 6);
        func_0004ef34((void *)D_801ED290[STAGE_MESSAGE_ITEM_TARGET_1], x + 8, y + 21);
        visible = D_8021E3B0 + 1 >= 6 ? 5 : D_8021E3B0 + 1;
        {
            Panel *active_panel;
            i = 0;
            if (i < visible) {
                scroll = &D_8021E3AA.field02;
                active_panel = (Panel *)((u32)(page * 2) + (u32)panel);
                for (; i < visible; i++) {
                    row_y = i * 15 + 34;
                    arrow_y = i * 15 + 37;
                    row = i + CURSOR_FROM_SCROLL(scroll)->field02;
                    x = panel->field2C;
                    if ((s16)CURSOR_FROM_SCROLL(scroll)->field08 == row) x += 4;
                    if (CURSOR_FROM_SCROLL(scroll)->field00 == row) {
                        stage_map_draw_selection_highlight(panel->field2C, panel->field34,
                            (s32)((u32)y + row_y) + 4, (s32)((u32)y + row_y) + 19, D_8021E3BD);
                        stage_map_set_draw_alpha(active_panel->field18);
                        func_00050604();
                        stage_map_load_palette_16((u32)D_80211530);
                    }
                    /*
                     * The row maps to a squad index. Its slot 0 supplies the displayed
                     * name even though that slot is excluded from recruitment.
                     */
                    func_0004ef34(&g_scenario_character_records[D_801971F2[D_8021E198[row]].members[0]],
                        x + 14, (s32)((u32)y + row_y) + 4);
                    func_00050614();
                    if (CURSOR_FROM_SCROLL(scroll)->field00 == row) {
                        if (D_8021E194 == 8) {
                            s32 blink = D_80214F4C;
                            step = blink < 4 ? blink : 7 - blink;
                        } else step = 0;
                        stage_map_set_scissor(panel->field2C - 16, PANEL_RECT(panel, 1), panel->field34, PANEL_RECT(panel, 3));
                        panel_draw_selection_cursor(x + step - 12, (s32)((u32)y + arrow_y) + 4);
                    }
                }
            }
        }
        stage_map_set_scissor(0, 0, 320, 240);
        {
            s16 page_end, last;
            page_end = D_8021E3AA.field04;
            last = D_8021E3AA.field06;
            if (page_end <= last) {
                func_000535d0(panel, (u8)D_8021E3AA.field02, (u8)page_end, (u8)last,
                                      panel->field34 - 4, panel->field30 + 24, panel->field38 - 12);
            }
        }
        if (D_8021E194 == 0x2000 && D_801F0DE0 != 2) {
            y = panel->field30;
            stage_map_draw_bobbing_marker(panel->field2C + 210, y);
        }
    } else {
        s16 slot = D_8021E3AA.field00;
        u32 member;
        s32 position;
        member = D_801971F2[D_801F3658].members[slot];
        position = D_801971F2[D_8021E3B4].positions[slot];
        /* Use the placeholder for a cell mismatch or a soldier ID. */
        if (D_8021E3B8 == position && (member = (u8)member) < 100U) {
            func_0004ef34(&g_player_character_records[member], x + 22, y + 4);
            if (D_8021E3AA.field00 == 0) {
                s32 left, top, bottom;
                s32 flag;
                unit = g_map_unit_ptrs[D_801F3658];
                left = x + 5;
                D_8018F480 = 1;
                COMBAT_DRAW_PAIR(0xE3001001, 0);
                COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F0BCC);
                COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x070D7156);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5100C00, 0x00080200);
                top = y + 8;
                COMBAT_DRAW_PAIR(0xF2000000, 0x0005C020);
                flag = unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR;
                right = x + 12;
                if (flag) right = x + 14;
                bottom = y + 16;
                func_0004cb6c(left, top, right, bottom, flag ? 8 : 0, 0, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
        } else {
            func_0004ef34(D_8021E248, x + 22, y + 7);
        }
    }
}

#undef CURSOR_FROM_SCROLL

#define CLIP4(v) (((u32)(v) << 2) & (u32)(~(s32)(s16)((u32)(v) << 2) >> 31) & 0xFFC)
#define COMMAND(a,b) { CombatDrawCommand *g = g_display_list_cursor; g_display_list_cursor = g + 1; g->first=(u32)(a); g->second=(u32)(b); }

/* === Squad item previews and eligibility === */

/*
 * Preview item for the current squad slot at panel origin (x, y). This callback draws
 * values and affected rows. The use decision is made in
 * scenario_is_item_target_eligible and the engine supplies the actual effect amount.
 */
static void func_001AD0E4(u16 item, s32 x, s32 y)
{
    u32 member = D_801971F2[D_801F3658].members[D_8021E3AA.field00];
    u16 maximum, current, cap, next;
    s32 eligible, invalid;
    u32 displayed_next;
    s32 i, row_y, heal_y;
    u32 stat_member, masked_member;
    switch (item) {
    case 1: case 2:
        eligible = 1;
        stage_map_load_digit_sheet();
        if ((u8)member < 100) {
            maximum = g_player_character_records[(u8)member].record.max_hp;
            current = g_player_character_records[(u8)member].record.hp;
            cap = maximum;
            {
                s32 usable = current != 0;
                if (g_player_character_records[(u8)member].record.status_flags & CHARACTER_STATUS_PETRIFIED)
                    usable = 0;
                eligible = usable;
            }
        } else {
            u8 segments;
            u16 total, third;
            /*
             * For soldiers show the full pool maximum beside HP, but limit healing to
             * the remaining groups. This display checks zero HP below and omits the
             * soldier status check used on confirm.
             */
            current = g_player_soldier_hp_table[(u8)member];
            segments = func_00040FF4(0, member);
            total = D_80190F82.entries[0];
            third = total / 3;
            cap = third * segments;
            if (segments == 3)
                cap += total % 3;
            maximum = total;
        }
        invalid = eligible ^ 1;
        invalid |= ((u16)current == 0);
        if (invalid) {
            func_0004ef34(D_8021DF80, x + 0x10, y + 0x46);
        } else {
            stage_map_draw_hp_pair(x + 6, y + 0x50, (u16)current, maximum);
            stage_map_load_palette_16((u32)D_80210258);
            stage_map_draw_icon(x + 0x30, y + 0x5A, 0x3E);
            /*
             * Mirror the 100 and 300 HP amounts in func_00041098. Only a higher result
             * changes the number palette.
             */
            if (item == 1) {
                if ((u16)current + 100 > (u16)cap)
                    next = cap;
                else
                    next = current + 100;
            } else {
                if ((u16)current + 300 > (u16)cap)
                    next = cap;
                else
                    next = current + 300;
            }
            heal_y = y + 0x64;
            stage_map_draw_icon(x + 0x20, heal_y, 2);
            displayed_next = next;
            if ((u16)current < displayed_next)
                stage_map_load_palette_16((u32)D_80210298);
            stage_map_draw_signed_digits(x + 0x34, heal_y, displayed_next, -3);
            stage_map_draw_icon(x + 0x4A, heal_y, 7);
            stage_map_load_palette_16((u32)D_80210258);
            stage_map_draw_signed_digits(x + 0x52, heal_y, maximum, -3);
            func_0004ef34(D_8021DF94, x + 0x1C, y + 0x3C);
        }
        break;
    /* The two status prompts use the same cached checks as confirmation. */
    case 6:
        if (scenario_is_item_target_eligible(item, member, 0))
            func_0004ef34(D_8021DFA0, x + 0x1C, y + 0x46);
        else
            func_0004ef34(D_8021DF80, x + 0x10, y + 0x46);
        break;
    case 7:
        if (scenario_is_item_target_eligible(item, member, 0))
            func_0004ef34(D_8021DFBC, x + 0x1C, y + 0x46);
        else
            func_0004ef34(D_8021DF80, x + 0x10, y + 0x46);
        break;
    case 9: case 10: case 11: case 12:
    case 13: case 14: case 15: case 16:
        if (member >= 100) {
            func_0004ef34(D_8021DF80, x + 0x10, y + 0x46);
            break;
        }
        COMMAND(0xDE000000, D_80213648);
        stage_map_load_icon_texture(D_80210258, (void *)D_80210DA8, 0x20, 0x30, 0);
        i = 0;

        do {
            s32 row = 0x56 + i * 10;
            CombatDrawCommand *g = g_display_list_cursor;
            CombatDrawCommand *texture;
            u32 texture_word, texture_y, texture_y_field;
            s32 wrapped_x, scaled_x;
            g_display_list_cursor = g + 1;
            g[0].first = 0xE7000000;
            g[0].second = 0;
            g_display_list_cursor = g + 2;
            /* Keep the command-byte and lower-coordinate field mask: this
             * compiler otherwise reassociates the ORs and hoists the opcode. */
            g[1].first = (CLIP4(x + 0x1B) << 12) | ((CLIP4(y + row + 8) | 0xE4000000) & 0xFF000FFFU);
            wrapped_x = (s16)((u32)(x + 6) << 2);
            g[1].second = (CLIP4(x + 6) << 12) | CLIP4(y + row);
            scaled_x = (s32)((u32)wrapped_x << 10);
            texture = g + 2;
            g_display_list_cursor = g + 3;
            texture->first = 0xE1000000;
            texture_y = (u32)i << 8;
            if (wrapped_x < 0) {
                s32 scaled = scaled_x >> 7;
                if (scaled > 0) scaled = 0;
                texture_word = (u32)(0 - scaled) << 16;
            } else {
                texture_word = 0;
            }
            /* Separate branch stores preserve the cursor reload after clipping. */
            if ((s32)((u32)(y + row) << 2) < 0) {
                s32 scaled = (s32)((u32)(y + row) << 18) >> 13;
                if (scaled > 0) scaled = 0;
                texture_y_field = (u16)(texture_y - scaled);
                texture->second = texture_word | texture_y_field;
            } else {
                texture_y_field = (u16)texture_y;
                texture->second = texture_word | texture_y_field;
            }

            COMMAND(0xF1000000, 0x04000400);
            COMMAND(0xE7000000, 0);

            i++;
        } while (i < 6);
        stage_map_load_digit_sheet();
        stage_map_draw_icon(x + 6, y + 0x42, 1);
        {
            s32 number_x = g_player_character_records[member].record.level < 10 ? x + 0x30 : x + 0x2D;
            u32 shown_level;
            masked_member = member & 0xFF;
            shown_level = g_player_character_records[masked_member].record.level;

            stage_map_draw_signed_digits(number_x, y + 0x42, shown_level, 0);

        }
        {
            u16 shown_current = g_player_character_records[masked_member].record.hp;
            u16 shown_maximum = g_player_character_records[masked_member].record.max_hp;
            stage_map_draw_hp_pair(x + 6, y + 0x4C, shown_current, shown_maximum);
        }
        i = 0;
        stat_member = masked_member;
        row_y = 0x56;
        do {
            /*
             * Display the stored stat plus the second lookup, capped at 999. Only the
             * stored stat enters the eligibility test, so a displayed 999 need not
             * block use.
             */
            current = stage_map_get_stored_character_stat(0, stat_member, i);
            current += (u16)stage_map_sum_equipment_stat_bonus(0, stat_member, (u8)i);
            if (current >= 1000)
                current = 999;
            stage_map_draw_signed_digits(x + 0x26, y + row_y, current, -3);
            i++;
            row_y += 10;
        } while (i < 6);
        /*
         * Item 9 marks all eight rows. Items 10 through 16 mark just row item minus 9
         * in the sequence level, HP and six stats.
         */
        if (item == 9) {
            s32 arrow_y, second_arrow_y;
            i = 0;
            second_arrow_y = 0x42;
            arrow_y = 0x41;
            do {
                stage_map_draw_icon(x + 0x52, y + arrow_y, 0x3C);
                stage_map_draw_icon(x + 0x5B, y + second_arrow_y, 0x3A);
                second_arrow_y += 10;
                i++;
                arrow_y += 10;
            } while (i < 8);
        } else {
            s32 offset = (item - 9) * 10;
            s32 first_y = offset + 0x41;
            stage_map_draw_icon(x + 0x52, y + first_y, 0x3C);
            offset += 0x42;
            stage_map_draw_icon(x + 0x5B, y + offset, 0x3A);
        }
        switch (item) {
        case 9: func_0004ef34(D_8021DFCC, x + 10, y + 0x2E); break;
        case 10: func_0004ef34(D_8021DFD8, x + 10, y + 0x2E); break;
        case 11: func_0004ef34(D_8021DFE8, x + 20, y + 0x2E); break;
        case 12: func_0004ef34(D_8021DFF0, x + 20, y + 0x2E); break;
        case 13: func_0004ef34(D_8021DFF8, x + 20, y + 0x2E); break;
        case 14: func_0004ef34(D_8021E000, x + 20, y + 0x2E); break;
        case 15: func_0004ef34(D_8021E008, x + 20, y + 0x2E); break;
        case 16: func_0004ef34(D_8021E010, x + 20, y + 0x2E); break;
        }
        break;
    /*
     * These three text choices distinguish soldiers from characters. Alignment limits
     * are checked on use.
     */
    case 17:
        if (member >= 100)
            func_0004ef34(D_8021DF80, x + 0x10, y + 0x46);
        else
            func_0004ef34(D_8021E018, x + 10, y + 0x46);
        break;
    case 18:
        if (member >= 100)
            func_0004ef34(D_8021DF80, x + 0x10, y + 0x46);
        else
            func_0004ef34(D_8021E024, x + 10, y + 0x46);
        break;
    case 19:
        if (member >= 100)
            func_0004ef34(D_8021DF80, x + 0x10, y + 0x46);
        else
            func_0004ef34(D_8021E030, x + 0x22, y + 0x46);
        break;
    }
}

#undef CLIP4
#undef COMMAND

/*
 * Return whether item passes its local test. Use member for a single target and group
 * for the five slot scan of item 3. Items without a case pass here, including fatigue
 * items 4 and 5 even at zero fatigue. The menu still checks the list and target mode.
 */
u8 scenario_is_item_target_eligible(u16 item, u8 member, s32 group)
{
    u8 eligible = 1;
    u8 *cursor;
    u8 *end;
    switch (item) {
    /*
     * Both healing items require HP above zero and below the current cap, with
     * petrification bit 0x04 clear.
     */
    case 1:
    case 2:
        if (member < 100) {
            u16 current = g_player_character_records[member].record.hp;
            eligible = 0;
            if (current != 0 &&
                !(g_player_character_records[member].record.status_flags & CHARACTER_STATUS_PETRIFIED))
                eligible = current < g_player_character_records[member].record.max_hp;
        } else {
            /*
             * For M total HP, func_00040FF4 counts how many subtractions of floor(M /
             * 3) bring positive HP to zero or below, then caps the count at three.
             * Allow floor(M / 3) per group and add the remainder only for three groups.
             * With M of 101 the ceilings are 33, 66 and 101.
             */
            u8 segments = func_00040FF4(0, member);
            u16 total = D_80190F82.entries[0];
            u16 third = total / 3;
            s32 maximum = third * segments;
            u16 current;
            if (segments == 3)
                maximum += (u16)(total % 3);
            /* Entry 0 is the maximum. Soldier ID 100 starts at entry 1. */
            current = D_80190F82.entries[member - 99];
            eligible = 0;
            if (current != 0 && !(D_80191010[member] & 4))
                eligible = current < maximum;
        }
        break;
    case 3:
        /*
         * Accept on the first member who could use item 1. An entirely empty squad
         * leaves the initial true result untouched because no test runs.
         */
        cursor = D_801971F2[group].members;
        end = cursor + 5;
        do {
            if (*cursor != 0) {
                eligible = scenario_is_item_target_eligible(1, *cursor, 0);
                if (eligible != 0)
                    break;
            }
            cursor++;
        } while ((s32)cursor < (s32)end);
        break;
    /*
     * Items 6 and 7 use cached status and HP. Item 6 requires and clears bit 0x04. Item
     * 7 requires zero HP and its engine case uses a character row directly to restore
     * HP and clear that bit.
     */
    case 6:
        eligible = (D_8021E3C8 >> 2) & 1;
        break;
    case 7:
        eligible = D_8021E3C4 == 0;
        break;
    /*
     * IDs 9 through 19 exclude soldiers. There is no general HP or petrification check
     * for these items here.
     */
    case 9: case 10: case 11: case 12:
    case 13: case 14: case 15: case 16:
        if (member < 100) {
            /*
             * Item 9 raises level below 99. Item 10 raises maximum HP by 5 to 10. IDs
             * 11 to 16 each raise one stat by 2 to 4 in the order strength, vitality,
             * intelligence, mentality, agility and dexterity. Maximum HP and each stat
             * stop at 999.
             */
            if (item == 9)
                eligible = g_player_character_records[member].record.level < 99;
            else if (item == 10)
                eligible = g_player_character_records[member].record.max_hp < 999;
            else if (stage_map_get_stored_character_stat(0, member, item - 11) >= 999)
                return 0;
        } else {
            return 0;
        }
        break;
    /*
     * Item 17 adds 1 to 3 below alignment 100. Item 18 subtracts 1 to 3 above zero.
     * Item 19 has no local luck threshold and its change can be -1, 0 or 1.
     */
    case 17:
        eligible = 0;
        if (member < 100)
            eligible = g_player_character_records[member].record.alignment < 100;
        break;
    case 18:
        eligible = 0;
        if (member < 100)
            eligible = g_player_character_records[member].record.alignment != 0;
        break;
    case 19:
        eligible = member < 100;
        break;
    }
    return eligible;
}

/* Draw tile item minus 1 at (x, y) after the 0x200 byte palette, stride 0x100. */
static void func_001ADB8C(void *x, s32 y, s32 item) {
    u16 index = item - 1;

    COMBAT_DRAW_PAIR(0xFD500000, (u32)((u8 *)D_8021E3CC + (index * 0x100 + 0x200)));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
    stage_map_draw_icon((s32)x, y, 0x1B);
}

/* Set vertices 9 to 12 relative to (160, 120) with texture extents scaled by 64. */
void func_001ADC8C(CombatDrawVertex *v, s16 x0, s16 y0, s16 x1, s16 y1) {
    s32 cx = 160;
    s32 cy = 120;
    s16 sw = (x1 - x0 > 0 ? x1 - x0 : x0 - x1) - 1;
    s16 sh = (y1 - y0 > 0 ? y1 - y0 : y0 - y1) - 1;
    v[9].x = cx - x1;
    v[9].y = cy - y1;
    v[9].u = 0;
    v[9].v = sh << 6;
    v[10].x = cx - x1;
    v[10].y = cy - y0;
    v[10].u = 0;
    v[10].v = 0;
    v[11].x = cx - x0;
    v[11].y = cy - y0;
    v[11].u = sw << 6;
    v[11].v = 0;
    v[12].x = cx - x0;
    v[12].y = cy - y1;
    v[12].u = sw << 6;
    v[12].v = sh << 6;
}

/* === Item 23 recruitment === */

/* Prepare the group display and select a member slot when the selection is enabled. */
static void func_001ADD4C(u8 group_index)
{
    s32 first_free;
    s32 occupied;
    s32 slot;
    s32 active_members;
    u8 candidate_count;
    u8 candidate_slots[5];
    void **first_resource = D_801EB290;

    /*
     * The inventory handler has already charged item 23. Load the seven images once for
     * the squad at group_index.
     */
    if (*first_resource == 0) {
        *first_resource = boot_command_stream_dispatch(0x0218E9B4u, 0x14, -3, 0);
        D_801EB290[1] = boot_command_stream_dispatch(0x0218E9B4u, 0x14, -3, 1);
        D_801EB290[2] = boot_command_stream_dispatch(0x0218E9B4u, 0x14, -3, 2);
        D_801EB290[3] = boot_command_stream_dispatch(0x0218E9B4u, 0x14, -3, 3);
        D_801EB290[4] = boot_command_stream_dispatch(0x0218E9B4u, 0x14, -3, 4);
        D_801EB290[5] = boot_command_stream_dispatch(0x0218E9B4u, 0x14, -3, 5);
        D_801EB290[6] = boot_command_stream_dispatch(0x0218E9B4u, 0x14, -3, 6);
    }

    /*
     * Repeat the menu's roster check. A zero primary class marks a free row. Even with
     * room available, 94 occupied rows among 1 through 99 disable the roll.
     */
    first_free = 0;
    occupied = 0;
    slot = 1;
    D_8021E3E0 = 0;
    D_8021E384 = group_index;
    do {
        if (g_player_character_records[slot].record.primary_class_id != 0) {
            occupied++;
        } else if (first_free == 0) {
            first_free = slot;
        }
        slot++;
    } while (slot < 100);

    /*
     * D_8021E383 starts as a capacity check and ends as the success flag. D_8021E386
     * retains the destination for scenario_update_and_draw_recruitment.
     */
    if (occupied < 94) {
        D_8021E383 = 1;
    } else {
        D_8021E383 = 0;
    }
    D_8021E386 = first_free;

    slot = 0;
    active_members = 0;
    candidate_count = 0;
    /*
     * Count active members separately from potential recruits. Both require HP and a
     * clear status bit 0x04.
     */
    for (; slot < 5; slot++) {
        u32 member_index = D_801971F2[group_index].members[slot];

        if (member_index != 0) {
            /*
             * Soldiers can keep another member from being alone, but never enter the
             * candidate array.
             */
            if (member_index >= 100) {
                if (D_8019532C[member_index] != 0) {
                    u32 blocked = D_80195480[member_index] & 4;
                    active_members += blocked == 0;
                }
            } else {
                const CharacterRecord *member = &g_scenario_character_records[member_index];
                if (member->hp != 0 && (member->status_flags & 4) == 0) {
                    u32 class_id = member->primary_class_id;
                    /*
                     * Only nonleader slots with primary class below 81 and different
                     * from 0x37 can be picked. Excluded characters still count as
                     * active.
                     */
                    if ((class_id >= 81) | (slot == 0)) {
                        active_members++;
                        continue;
                    }
                    if (class_id != 0x37) {
                        candidate_slots[candidate_count] = slot;
                        candidate_count++;
                    }
                    active_members++;
                }
            }
        }
    }

    /*
     * A lone eligible subordinate needs at least one other active member. That other
     * member need not be eligible.
     */
    if (candidate_count == 0 || ((candidate_count == 1) & (active_members == 1))) {
        D_8021E383 = 0;
    }
    if (D_8021E383 != 0) {
        /*
         * Test the remainder against 75, then draw again only on success. Store the
         * chosen slot in D_8021E385 and resolve its member ID at transfer time.
         */
        if ((s32)func_00022e60() % 100 < 75) {
            D_8021E383 = 1;
        } else {
            D_8021E383 = 0;
        }
        if (D_8021E383 != 0) {
            D_8021E385 = candidate_slots[(s32)func_00022e60() % candidate_count];
        }
    }
}

/* Release recruitment image group 0x14 and clear its seven pointers if loaded. */
void scenario_release_recruitment_images(void) {
    void **p = D_801EB290;
    if (*p != 0) {
        boot_command_stream_resource_node_dispatch(0x218E9B4, 0x14, -0x11);
        *p = 0;
        D_801EB290[1] = 0;
        D_801EB290[2] = 0;
        D_801EB290[3] = 0;
        D_801EB290[4] = 0;
        D_801EB290[5] = 0;
        D_801EB290[6] = 0;
    }
}

/* Draw the recruit's name and second line or the failure text at the slot alpha. */
void scenario_draw_recruitment_result_panel(struct Panel *panel, s32 slot) {
    char buf[0x80];
    s16 *alpha = (s16 *)(slot * 2 + (s32)panel);
    if (alpha[0xC] != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        CombatDrawCommand *g = g_display_list_cursor;
        g->first = 0xE7000000;
        g->second = 0;
        g_display_list_cursor = g + 1;
        func_000523b4(alpha[0xC]);
        bzero(buf, 0x20);
        if (D_8021E383 != 0) {
            u8 *m = g_squad_records[D_8021E384].members;
            sprintf(buf, D_801ED290[STAGE_MESSAGE_PERSUADED_0], g_scenario_character_records[m[D_8021E385]].name);
            func_0004ef34(buf, x + 4, y + 2);
            func_0004ef34((signed char *)D_801ED290[STAGE_MESSAGE_PERSUADED_1], x + 4, y + 0x12);
        } else {
            func_0004ef34((signed char *)D_801ED290[STAGE_MESSAGE_PERSUASION_FAILED], x + 5, y + 2);
        }
    }
}

#define DRAW_X(x) COMBAT_DRAW_FIELD((u32)(x) << 2, 12, 12)
#define DRAW_Y(y) COMBAT_DRAW_FIELD((u32)(y) << 2, 0, 12)

/* Emit a 16 by 16 marker rectangle with the current vertical offset. */
static __inline__ void draw_marker_rectangle(CombatDrawCommand *draw, s32 x, s32 y)
{
    u32 packed_right_x = DRAW_X(x + 22);
    u32 packed_left_x = DRAW_X(x + 6);
    g_display_list_cursor = draw + 1;
    draw[0].first = 0xE7000000u;
    draw[0].second = 0;
    g_display_list_cursor = draw + 2;
    y -= D_8021E1E0;
    draw[1].first = packed_right_x | ((0xE4000000u | DRAW_Y(y + 10)) & 0xFF000FFFu);
    draw[1].second = packed_left_x | DRAW_Y(y - 6);
}

/* Project the cell and layer to a screen point and draw the member frame. */
static __inline__ void draw_member_sprite(s32 position)
{
    s32 layer, row, column, x, y;
    register u32 sync;
    void *const *resources;

    layer = position / 9;
    row = (position % 9) / 3;
    sync = 0xE7000000u;
    resources = D_801EB290;
    COMBAT_DRAW_PAIR(sync, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);
    COMBAT_DRAW_PAIR(0xE3001201, 0x00002000);
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xFB000000, D_8021E1D9);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)resources[D_8021E1DB]);
    COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
    column = position - (position / 3) * 3;
    x = row * 10 + 155;
    x -= column * 19;
    x += layer * 10;
    y = (column * 6 + 64) + row * 15;
    y += layer * 10;
    D_8021E374 = x;
    D_8021E378 = y;
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0737F125);
    COMBAT_DRAW_PAIR(sync, 0);
    COMBAT_DRAW_PAIR(0xF5100E00, 0x00080200);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0006C07C);
    COMBAT_DRAW_PAIR(sync, 0);
    COMBAT_DRAW_PAIR(DRAW_X(x + 28) | ((0xE4000000u | DRAW_Y(y + 32)) & 0xFF000FFFu),
                     DRAW_X(x) | DRAW_Y(y));
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(sync, 0);
    COMBAT_DRAW_PAIR(sync, 0);
}

/* === Recruitment animation and transfer === */

/* Advance the group display, its selection marker and the selected member transfer. */
void scenario_update_and_draw_recruitment(void)
{
    s32 slot;
    const u16 *extended_hp;
    s32 position;

    /*
     * The stage draw loop runs this update. Draw all active members, including the
     * leader and soldiers that could not be chosen.
     */
    slot = -1;
    while (++slot < 5) {
        u32 member_id;
        u32 status;
        extended_hp = D_8019532C;
        member_id = D_801971F2[D_8021E384].members[slot];
        if (member_id == 0) {
            continue;
        }
        if (member_id >= 100) {
            if (extended_hp[member_id] == 0) {
                continue;
            }
            status = D_80195480[member_id] & 4;
        } else {
            if (g_scenario_character_records[member_id].hp == 0) {
                continue;
            }
            status = g_scenario_character_records[member_id].status_flags & 4;
        }
        if (status == 0) {
            position = D_801971F2[D_8021E384].positions[slot];
            draw_member_sprite(position);
        }
    }

    if (D_8021E1DF == 1 && D_8021E1D9 == 32) {
        func_0015DF10(19);
    }
    /* Hold each of four images for four calls and count full cycles in D_8021E1DF. */
    if (++D_8021E1DC >= 4) {
        D_8021E1DC = 0;
        if (++D_8021E1DB >= 4) {
            D_8021E1DB = 0;
            if (++D_8021E1DF > 64) {
                D_8021E1DF = 64;
            }
        }
    }
    if ((D_8021E1DF >= 3 && D_8021E1DB >= 2) || D_8021E1DF >= 4) {
        if (D_8021E1D9 >= 16) {
            D_8021E1D9 -= 16;
        } else {
            D_8021E1D9 = 0;
        }
    } else if (D_8021E1DF != 0) {
        D_8021E1D9 = D_8021E1D9 < 240 ? D_8021E1D9 + 16 : 255;
    }

    if (D_8021E383 != 0) {
        if (D_8021E1DF >= 4) {
            s32 layer;
            s32 row;
            s32 column;
            s32 row_x;

            /*
             * After four cycles the marker advances by durations in D_8021E1AC. The
             * matching entry in D_8021E1C4 selects one of the seven loaded images.
             */
            if (++D_8021E1DE >= D_8021E1AC[D_8021E1DD]) {
                ++D_8021E1DD;
                D_8021E1DE = 0;
                if (D_8021E1DD >= 20) {
                    D_8021E1DD = 20;
                }
            }
            /*
             * Use the chosen slot's stored position. Each layer contains nine cells
             * arranged as three rows of three.
             */
            position = D_801971F2[D_8021E384].positions[D_8021E385];
            layer = position / 9;
            row = (position % 9) / 3;
            row_x = row * 10 + 155;
            column = position - (position / 3) * 3;
            D_8021E374 = row_x - column * 19 + layer * 10;
            D_8021E378 = (column * 6 + 64) + row * 15 + layer * 10;

            COMBAT_DRAW_PAIR(0xFB000000, D_8021E1DA);
            COMBAT_DRAW_PAIR(0xFD180000, (u32)D_801EB290[D_8021E1C4[D_8021E1DD]]);
            COMBAT_DRAW_PAIR(0xF5180000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x070FF100);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5180800, 0x00080200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);

            if (D_8021E1DD == 0) {
                D_8021E1E0 = 0;
            } else if (D_8021E1DD == 1) {
                D_8021E1E0 = 6;
            } else if (D_8021E1DD != 2) {
                if (D_8021E1DD == 3) {
                    D_8021E1E0 = 9;
                } else {
                    D_8021E1E0 = 8;
                }
            } else {
                D_8021E1E0 = 8;
            }
            draw_marker_rectangle(g_display_list_cursor, D_8021E374, D_8021E378);
            COMBAT_DRAW_PAIR(0xE1000000, 0);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    } else if (D_8021E1DF >= 4) {
        /* A failed roll skips the marker sequence but still waits for the fade below. */
        D_8021E1DD = 20;
    }

    if (D_8021E1DD < 20) {
        return;
    }
    if (D_8021E1DA >= 24) {
        D_8021E1DA -= 24;
        return;
    }

    /*
     * Phase 0 opens the result. At counter nine enter phase 1 and wait for the
     * inventory handler to acknowledge the result.
     */
    if (D_8021E3E0 == 0) {
        if (D_8021E1E1 >= 9) {
            D_8021E3E0 = 1;
            D_8021E1E1 = 0;
        } else {
            ++D_8021E1E1;
        }
        if (D_801EB280 == 0) {
            s32 width;
            s32 offset;
            if (D_8021E383 != 0) {
                u32 member_id = D_801971F2[D_8021E384].members[D_8021E385];
                s32 name_width = func_0005148c(&g_scenario_character_records[member_id]);
                u16 template_width = func_0004f3c8((signed char *)D_801ED290[STAGE_MESSAGE_PERSUADED_1]);
                width = name_width + (template_width - func_0004f3c8((s8 *)D_8021E31C));
                if (width < func_0004f3c8((s8 *)D_801ED290[STAGE_MESSAGE_PERSUADED_0])) {
                    width = func_0004f3c8((s8 *)D_801ED290[STAGE_MESSAGE_PERSUADED_0]);
                }
                offset = 8;
            } else {
                width = func_0004f3c8((signed char *)D_801ED290[STAGE_MESSAGE_PERSUASION_FAILED]);
                offset = 0;
            }
            D_801EB280 = func_00051eb0(0, 0, scenario_draw_recruitment_result_panel, 158,
                                      170 - offset, 162, 174 - offset,
                                      156 - width / 2, 162 - offset,
                                      164 + width / 2, (s16)((u32)offset * 2 + 182u) - offset);
        }
    } else if (D_8021E3E0 == 2) {
        /*
         * Phase 2 closes the panel independently of this counter. Once the counter
         * reaches seven, transfer the selected member on success only.
         */
        if (D_8021E1E1 >= 7) {
            if (D_8021E383 != 0) {
                u32 group_index = D_8021E384;
                u8 member_id = D_801971F2[group_index].members[D_8021E385];
                s32 item_slot = stage_map_calc_squad_item_capacity(group_index);
                u8 equipped_items = class_get_item_capacity(g_scenario_character_records[member_id].primary_class_id,
                                                  g_scenario_character_records[member_id].secondary_class_id);
                u8 destination_status;
                CharacterRecord56 *destination;
                CharacterRecord *record;
                u32 class_id;
                MapUnit *unit;

                /*
                 * Trim the old capacity from the end of the source pack. Items start at
                 * +0x0B in the member view, so +0x0A plus capacity C selects item C
                 * minus 1. Clear one byte for each point of departing class capacity.
                 */
                for (slot = 0; slot < equipped_items;) {
                    ++slot;
                    ((u8 *)&D_801971F2[D_8021E384])[(u8)item_slot + 0xA] = 0;
                    --item_slot;
                }
                {
                    u32 offset = sizeof(DisplayGroupRecord) * D_8021E384;
                    u8 *selected_members = (u8 *)D_801971F2 + offset;
                    u32 member_base = (u32)D_801971F2;
                    /*
                     * Clear the source member ID and status bit 0x80. The movement
                     * helper expects the full squad record, two bytes before the member
                     * view.
                     */
                    selected_members[D_8021E385] = 0;
                    g_scenario_character_records[member_id].status_flags &= 0x7F;
                    member_base -= 2;
                    D_801971F2[D_8021E384].movement_type =
                        stage_squad_get_movement_type((u8 *)(sizeof(DisplayGroupRecord) * D_8021E384 + member_base));
                }
                {
                    u8 unit_group_index = D_8021E384;
                    unit = g_map_unit_ptrs[unit_group_index];
                    unit->unit_kind = D_801971F2[unit_group_index].movement_type;
                }
                /*
                 * For a legion follower, recompute legion movement and write 11 minus
                 * its squad count to the legion's field_0A. This is separate from squad
                 * unity.
                 */
                if (unit->flags & 0x40) {
                    LegionRecord *record = &g_legion_records[func_0012E968(unit)];
                    record->move_type = stage_legion_get_movement_type((u8 *)record);
                    record->field_0A = 11 - map_unit_count_legion_squads(g_map_unit_ptrs[record->squads[0]]);
                }
                /*
                 * Count the four primary class defaults and the four stored slots
                 * independently. Each nonzero ID adds one total and one equipped copy
                 * up to 99, including repeated IDs.
                 */
                class_id = g_scenario_character_records[member_id].primary_class_id;
                inventory_add_and_equip_equipment(g_class_records[class_id].default_equipment_slot_0);
                inventory_add_and_equip_equipment(g_class_records[class_id].default_equipment_slot_1);
                inventory_add_and_equip_equipment(g_class_records[class_id].default_equipment_slot_2);
                inventory_add_and_equip_equipment(g_class_records[class_id].default_equipment_slot_3);
                inventory_add_and_equip_equipment(g_scenario_character_records[member_id].equipment_slot_0);
                inventory_add_and_equip_equipment(g_scenario_character_records[member_id].equipment_slot_1);
                inventory_add_and_equip_equipment(g_scenario_character_records[member_id].equipment_slot_2);
                inventory_add_and_equip_equipment(g_scenario_character_records[member_id].equipment_slot_3);
                destination_status = character_find_unused_roster_number();
                record = &g_scenario_character_records[member_id];
                destination = &g_player_character_records[D_8021E386];
                /*
                 * Copy the 0x34 byte scenario record into the free player row, source
                 * first. Keep the class pair, HP, stats, equipment and fatigue. Clear
                 * status and experience and initialize the player suffix. No player
                 * squad is assigned here.
                 */
                bcopy(record, &destination->record, sizeof(CharacterRecord));
                destination->record.status_flags = 0;
                destination->experience = 0;
                destination->field_36 = 0;
                destination->field_37 = 0;
                destination->field_34 = destination_status;
                stage_rebuild_character_recovery_exclusions();
            }
            /*
             * Reset animation state on both outcomes. The inventory handler observes
             * phase 3 and releases the image group.
             */
            D_8021E1DA = 255;
            D_8021E1E0 = 1;
            D_8021E1D9 = 0;
            D_8021E1DB = 0;
            D_8021E1DC = 0;
            D_8021E1DD = 0;
            D_8021E1DE = 0;
            D_8021E1DF = 0;
            D_8021E1E1 = 0;
            D_8021E3E0 = 3;
        } else {
            ++D_8021E1E1;
        }
        {
            Panel **dialog = &D_801EB280;
            if (*dialog == 0) {
                return;
            }
            func_00052284(*dialog);
            *dialog = 0;
            D_801F3618 = -1;
            D_801ED5B0 = -1;
        }
    }
}

#undef DRAW_X
#undef DRAW_Y

/* === Pickup result panels === */

#define PAIR COMBAT_DRAW_PAIR
#define COORD(n) (((u32)(n) * 4) & 0xFFF)
#define RECT(x, y) { \
    PAIR(0xE4000000 | (COORD((x) + 16) << 12) | COORD((y) + 16), (COORD(x) << 12) | COORD(y)); \
    PAIR(0xE1000000, 0); \
    PAIR(0xF1000000, 0x04000400); \
}
#define LOAD_ICON(tex, pal) { \
    PAIR(0xFD500000, (u32)(tex)); \
    PAIR(0xF5500000, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF3000000, 0x0707F400); \
    PAIR(0xE7000000, 0); \
    PAIR(0xF5480400, 0); \
    PAIR(0xF2000000, 0x0003C03C); \
    PAIR(0xFD100000, (u32)(pal)); \
    PAIR(0xE8000000, 0); \
    PAIR(0xF5000100, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF0000000, 0x073FC000); \
    PAIR(0xE7000000, 0); \
}

/* Draw the frame and 16 pixel equipment or item icon at the panel slot alpha. */
void scenario_draw_item_result_icon(Panel *panel, s32 slot) {
    s32 x, y, panel_x, panel_y;
    u16 selector;

    if (!((Panel *)((u32)panel + slot * 2))->field18)
        return;
    panel_x = panel->field2C;
    panel_y = panel->field30;
    g_display_list_cursor->first = 0xE7000000;
    g_display_list_cursor->second = 0;
    g_display_list_cursor++;
    y = panel_y + 16;
    func_000523b4(((Panel *)((u32)panel + slot * 2))->field18);
    x = panel_x + 12;
    PAIR(0xE3001001, 0);
    PAIR(0xFD180000, (u32)((PanelImages *)&D_801EB288)->frame);
    PAIR(0xF5180000, 0x07094150);
    PAIR(0xE6000000, 0);
    PAIR(0xF3000000, 0x070FF100);
    PAIR(0xE7000000, 0);
    PAIR(0xF5180800, 0x00094150);
    PAIR(0xF2000000, 0x0003C03C);
    PAIR(0xE7000000, 0);
    RECT(x, y);
    PAIR(0xE7000000, 0);

    y = panel_y + 12;
    PAIR(0xE7000000, 0);
    PAIR(0xE3001001, 0x8000);
    selector = D_801F0B50;
    if (selector & 0x8000) {
        LOAD_ICON((u8 *)((PaletteSlot *)&D_801EB28C)->palette + 0x200, ((PanelImages *)&D_801EB288)->palette);
    } else {
        LOAD_ICON((u8 *)D_801F3614 + ((selector << 8) + 0x100), D_801F3614);
    }
    PAIR(0xE7000000, 0);
    RECT(x, y);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
}

#undef PAIR
#undef COORD
#undef RECT
#undef LOAD_ICON

/* Draw the tagged equipment or item name, using the fallback text for zero. */
void scenario_draw_item_result_text(struct Panel *panel, s32 slot) {
    char buf[0x80];
    s16 *alpha = (s16 *)(slot * 2 + (s32)panel);
    if (alpha[0xC] != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        CombatDrawCommand *g = g_display_list_cursor;
        u16 id;
        void *s;
        g->first = 0xE7000000;
        g->second = 0;
        g_display_list_cursor = g + 1;
        func_000523b4(alpha[0xC]);
        bzero(buf, 0x20);
        id = D_801F0B50;
        if (id != 0) {
            signed char *name;
            if (id & 0x8000) {
                name = equipment_get_name(id & 0x7FFF);
            } else {
                name = item_get_name(id);
            }
            sprintf(buf, (char *)D_801ED290[STAGE_MESSAGE_FOUND_ITEM], name);
            s = buf;
        } else {
            s = (signed char *)D_801ED290[STAGE_MESSAGE_NO_ITEMS];
        }
        func_0004ef34(s, x + 5, y + 2);
    }
}

/*
 * Pass a nonzero low halfword of k to the item panel helper. For zero, center the
 * fallback text, play sound 0x2D3 and store the empty result.
 */
void scenario_open_item_result_panel(s32 k) {
    if ((u16)k != 0) {
        stage_map_open_item_panel((u16)k);
    } else {
        s32 w = (u16)func_0004f3c8((signed char *)D_801ED290[STAGE_MESSAGE_NO_ITEMS]);
        D_801EB284 = func_00051eb0(4, 0, scenario_draw_item_result_text, 0x9E, 0x7E, 0xA2, 0x82, (s16)(0x9C - (w >> 1)), 0x76,
                                   (s16)((w >> 1) + 0xA4), 0x8A);
        func_0015DF10(0x2D3);
        D_801F0B50 = k;
    }
}

/* === Item 22 map pickup selection and grant === */

/*
 * Return an uncollected map slot and mark its collection bit, or return -1 when the
 * list is exhausted. Each six byte stage record starts with the bit number, X, Z and
 * type, followed by the two byte ID. Type 1 adds the 0x8000 equipment tag.
 *
 * The per-slot bit number addresses D_80196A38. Taking one of two rows that share a bit
 * makes both unavailable on the next search.
 */
s32 scenario_select_and_mark_map_pickup(void)
{
    s32 candidates[17];
    s32 selected = -1;
    s32 count, marked, slot, ordinal;
    s32 bit, entry;

    bzero(candidates, sizeof(candidates));
    marked = 0;
    count = 0;
    /*
     * Keep slots in map order. The 17 element array needs one entry for the -1
     * terminator, leaving room for 16 available slots.
     */
    for (slot = 0; slot < D_801F0FE2.count; slot++) {
        bit = D_801F1024[slot];
        if (((D_80196A38[bit / 8] >> (bit % 8)) & 1) == 0) {
            candidates[count++] = slot;
            /*
             * The high bit counts equipment among the remaining entries. D_801F0FE4 is
             * the same selector array as D_801F0FE2.flags.
             */
            marked += D_801F0FE2.flags[slot] >> 15;
        }
    }
    candidates[count] = -1;
    if (count != 0) {
        if (marked != 0) {
            /*
             * An all equipment list skips the threshold roll. In a mixed list,
             * remainders 0 through 75 select equipment. A separate roll chooses its
             * ordinal among equipment rows only.
             */
            if (count == marked || (s32)func_00022e60() % 100 < 76) {
                ordinal = (s32)func_00022e60() % marked;
                for (slot = 0; candidates[slot] != -1; slot++) {
                    entry = candidates[slot];
                    if (D_801F0FE4[entry] & 0x8000) {
                        if (ordinal == 0) {
                            selected = entry;
                            break;
                        }
                        ordinal--;
                    }
                }
            } else {
                /*
                 * The ordinary item branch always takes the first remaining untagged
                 * row.
                 */
                for (slot = 0; candidates[slot] != -1; slot++) {
                    entry = candidates[slot];
                    if (!(D_801F0FE4[entry] & 0x8000)) {
                        selected = entry;
                        break;
                    }
                }
            }
        } else {
            /*
             * With no equipment left, take the first candidate without a selection
             * roll.
             */
            selected = candidates[0];
        }
    }
    if (selected != -1) {
        /* Mark before inventory credit. A full stack still uses the collection bit. */
        bit = D_801F1024[selected];
        D_80196A38[bit / 8] |= 1 << (bit % 8);
    }
    return selected;
}

#define LOAD_FRAME(i) boot_command_stream_dispatch(0x0218E9B4, 21, -3, i)
#define RANDOM_MOD(n) ((s32)func_00022e60() % (n))

/*
 * Credit slot immediately, save the tagged selector for the result panel and build the
 * five point camera path. A negative slot grants nothing but still starts the camera
 * sequence. Only total stock changes here.
 */
void scenario_grant_map_pickup_and_start_camera(s8 slot)
{
    u8 cells[3], sum;
    s32 i;

    if (slot >= 0) {
        D_801F0B50 = D_801F0FE4[slot];
        if (D_801F0B50 & 0x8000) {
            /*
             * Strip the equipment tag for the lookup. A 0x1FF miss needs a free row
             * among 278 entries, since the count check after the search still uses i.
             */
            u16 key = D_801F0B50 & 0x7FFF;
            i = (u16)inventory_find_equipment_index(key);
            if (i == 0x1FF) {
                for (i = 0; i < 278; i++) {
                    if (g_equipment_inventory[i].field00 == 0) {
                        g_equipment_inventory[i].field00 = key;
                        g_equipment_inventory[i].field03 = 1;
                        break;
                    }
                }
            } else g_equipment_inventory[i].field03++;
            if (g_equipment_inventory[i].field03 >= 100) g_equipment_inventory[i].field03 = 99;
        } else {
            /*
             * Ordinary items have 40 rows. Both inventories add one copy up to 99 and
             * assume room for a new ID.
             */
            i = (u16)inventory_find_item_index(D_801F0B50);
            if (i == 0x1FF) {
                for (i = 0; i < 40; i++) {
                    if (g_item_inventory[i].field00 == 0) {
                        g_item_inventory[i].field00 = D_801F0B50;
                        g_item_inventory[i].field03 = 1;
                        break;
                    }
                }
            } else g_item_inventory[i].field03++;
            if (g_item_inventory[i].field03 >= 100) g_item_inventory[i].field03 = 99;
        }
    } else D_801F0B50 = 0;

    func_00132CBC();
    D_801F0BC0 = slot;
    D_801EB2AC[0] = LOAD_FRAME(0);
    D_801EB2AC[1] = LOAD_FRAME(1);
    D_801EB2AC[2] = LOAD_FRAME(2);
    D_801EB2AC[3] = LOAD_FRAME(3);
    D_801EB2AC[4] = LOAD_FRAME(4);
    D_801EB2AC[5] = LOAD_FRAME(5);
    D_801F0DE8[0] = -1;
    /*
     * Save the target relative to the eye. The old target becomes point zero and the
     * first sample uses counter 1.
     */
    D_801F4014[0] = ((ScenarioCamera *)D_8018F58C)->target_x - ((ScenarioCamera *)D_8018F58C)->eye_x;
    D_801F4018[0] = ((ScenarioCamera *)D_8018F58C)->target_z - ((ScenarioCamera *)D_8018F58C)->eye_z;
    D_801F3628[0] = ((ScenarioCamera *)D_8018F58C)->target_x;
    D_801F3688[0] = ((ScenarioCamera *)D_8018F58C)->target_z;
    D_801F4020 = 1;
    D_801F0BD1 = 0;
    /*
     * Classify the starting target in two rows and three columns, divided at X of -5
     * and 5 and at Z of zero.
     */
    if (D_801F3628[0] < -5.0f) cells[0] = 0;
    else if (D_801F3628[0] < 5.0f) cells[0] = 1;
    else cells[0] = 2;
    if (D_801F3688[0] > 0.0f) cells[0] += 3;

    {
        s32 column_step = 1;
        s32 selected_cell;
        /*
         * Alternate rows. The first waypoint can use any column. The next moves one or
         * two columns modulo three.
         */
        selected_cell = ((cells[0] + 3) % 6 + RANDOM_MOD(3)) % 3;
        cells[0] = selected_cell + ((u8)((u32)cells[0] / 3) == 0 ? 3 : 0);
        selected_cell = (((cells[0] + 3) % 6 + column_step) + RANDOM_MOD(2)) % 3;
        cells[1] = selected_cell + ((u8)((u32)cells[0] / 3) == 0 ? 3 : 0);
    }
    /*
     * The two distinct column indices sum to 1, 2 or 3. Use the missing column for the
     * third waypoint and switch rows again.
     */
    sum = (u32)cells[0] % 3 + (u32)cells[1] % 3;
    if (sum == 1) cells[2] = !(u8)((u32)cells[1] / 3) ? 5 : 2;
    else if (sum == 2) cells[2] = !(u8)((u32)cells[1] / 3) ? 4 : 1;
    else cells[2] = (u8)((u32)cells[1] / 3) ? 0 : 3;

    /*
     * Place the three intermediate points inside the bounds. Each axis reserves one
     * unit at either end and four for the random offset from 0 to 4.
     */
    for (i = 0; i < 3; i++) {
        D_801F362C[i] = D_801F0DB8[0] + 1.0f + (u8)((u32)cells[i] % 3) *
            (D_801F0DB8[2] - D_801F0DB8[0] - 2.0f - 4.0f) / 2.0f + RANDOM_MOD(5);
        D_801F368C[i] = D_801F0DB8[1] + 1.0f + (u8)((u32)cells[i] / 3) *
            (D_801F0DB8[3] - D_801F0DB8[1] - 2.0f - 4.0f) + RANDOM_MOD(5);
    }
    /*
     * For a pickup, scale each coordinate byte across the full axis with divisor 255. A
     * zero selector instead picks a random endpoint inside a one unit margin.
     */
    if (D_801F0B50) {
        D_801F3628[4] = D_801F0DB8[0] + (D_801F0DC0 - D_801F0DB8[0]) * D_801F1004[slot] / 255.0f;
        D_801F368C[3] = D_801F0DBC + (D_801F0DC4 - D_801F0DBC) * D_801F1014[slot] / 255.0f;
    } else {
        /* Each span minus two must remain positive after conversion to an integer. */
        D_801F3628[4] = D_801F0DB8[0] + 1.0f + RANDOM_MOD((s32)(D_801F0DC0 - D_801F0DB8[0] - 2.0f));
        D_801F368C[3] = D_801F0DBC + 1.0f + RANDOM_MOD((s32)(D_801F0DC4 - D_801F0DBC - 2.0f));
    }
    stage_map_build_xz_spline(D_801F3640, D_801F3628, D_801F3688, D_801F36A8, D_801F3A50, 5);
    func_001466E4(2);
}

#undef LOAD_FRAME
#undef RANDOM_MOD

#define PAIR COMBAT_DRAW_PAIR
#define Y_COORD(y) (((u32)(y) * 4) & 0xFFF)
#define RELEASE(frame) boot_command_stream_resource_node_dispatch(0x0218E9B4, 21, -20, frame)

/*
 * Draw and advance the pickup sequence from the stage draw loop. Open the item or no
 * pickup notice when alpha reaches zero. The final entry waits for the fade and the
 * inventory handler's acknowledgement before releasing the six frames.
 */
void scenario_update_and_draw_map_pickup(void)
{
    s32 center = 160;
    /*
     * Each three byte entry holds duration, alpha and texture selector. The 32 pixel
     * square moves down as alpha falls.
     */
    s32 y = (255 - D_8021E03C[D_8021E1E2].alpha) / 12 + 92;
    PAIR(0xE7000000, 0);
    PAIR(0xE200001C, 0x005041C8);
    PAIR(0xFCFF9BFF, 0xFF34FE7F);
    PAIR(0xE3001201, 0x2000);
    PAIR(0xE3001001, 0);
    PAIR(0xFB000000, D_8021E03C[D_8021E1E2].alpha);
    /*
     * Selectors from 10 up reuse the image ten places earlier with a different texture
     * origin.
     */
    PAIR(0xFD180000, (u32)D_801EB2AC[D_8021E03C[D_8021E1E2].texture >= 10
        ? D_8021E03C[D_8021E1E2].texture - 10 : D_8021E03C[D_8021E1E2].texture]);
    PAIR(0xF5180000, 0x07094150);
    PAIR(0xE6000000, 0);
    PAIR(0xF3000000, 0x073FF080);
    PAIR(0xE7000000, 0);
    PAIR(0xF5181000, 0x94150);
    PAIR(0xF2000000, 0x7C07C);
    PAIR(0xE7000000, 0);
    PAIR(0xE4000000 | (Y_COORD(center + 16) << 12) | Y_COORD(y + 32), (Y_COORD(center - 16) << 12) | Y_COORD(y));
    PAIR(0xE1000000, (D_8021E03C[D_8021E1E2].texture >= 10) << 26);
    PAIR(0xF1000000, 0x04000400);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);

    /*
     * Compare the incremented counter with half the duration. While the spline runs,
     * loop entries 27 through 35.
     */
    if (++D_8021E1E3 >= (u32)(D_8021E03C[D_8021E1E2].duration >> 1)) {
        D_8021E1E3 = 0;
        if (++D_8021E1E2 >= 36U && D_801F4020) D_8021E1E2 = 27;
    }
    /*
     * Read the updated frame's alpha. The inventory grant has already happened by the
     * time this panel opens.
     */
    if (!D_8021E03C[D_8021E1E2].alpha) {
        if (D_801EB284 == 0) {
            u16 item;
            func_001466E4(0);
            item = D_801F0B50;
            if (item) stage_map_open_item_panel((u16)item);
            else {
                s32 width = func_0004f3c8((signed char *)D_801ED290[STAGE_MESSAGE_NO_ITEMS]);
                s32 half_width = width >> 1;
                D_801EB284 = func_00051eb0(4, 0, scenario_draw_item_result_text, 158, 126, 162, 130, 156 - half_width, 118, 164 + half_width, 138);
                func_0015DF10(0x2D3);
                D_801F0B50 = item;
            }
        }
        D_8021E1E5 += 32;
        if (D_8021E1E5 >= (u32)(s_pickup_steps[D_8021E1E4].duration >> 1)) {
            D_8021E1E4++;
            D_8021E1E5 = 0;
        }
        if (s_pickup_steps[D_8021E1E4].duration == 255) {
            D_8021E1E4 = 6;
            D_8021E1E5 = 0;
            if (D_8021E1E6 >= 64) D_8021E1E6 -= 64; else D_8021E1E6 = 0;
            if (D_8021E1E7 >= 16) D_8021E1E7 -= 16; else D_8021E1E7 = 0;
        } else {
            D_8021E1E7 = D_8021E1E7 >= 224 ? 255 : D_8021E1E7 + 32;
        }
    }
    /* Duration 0xFF holds the final entry until both counters permit cleanup. */
    if (D_8021E03C[D_8021E1E2].duration == 255) {
        D_8021E1E3 = 0;
        if (D_8021E1E6 == 0 && D_801F0BD1 == 0) {
            stage_map_close_item_panels();
            D_8021E1E2 = 0;
            D_8021E1E3 = 0;
            D_8021E1E4 = 0;
            D_8021E1E5 = 0;
            D_8021E1E6 = 255;
            D_8021E1E7 = 0;
            RELEASE(0);
            RELEASE(1);
            RELEASE(2);
            RELEASE(3);
            RELEASE(4);
            RELEASE(5);
            D_801EB2AC[0] = 0;
            D_801EB2AC[1] = 0;
            D_801EB2AC[2] = 0;
            D_801EB2AC[3] = 0;
            D_801EB2AC[4] = 0;
            D_801EB2AC[5] = 0;
        }
    }
}

#undef PAIR
#undef Y_COORD
#undef RELEASE

/* === Item 8 withdrawal === */

/*
 * Break the unit's reciprocal link and clear bit 0x02000000. A clash flag of 0x20000
 * starts a countdown at 30. Without it a solo unit clears bit 0x20 immediately.
 */
static __inline__ void unlink_unit(MapUnit *unit, s32 single)
{
    func_0010746C(unit);
    if (unit->flags & 0x20000) {
        unit->flags &= ~0x20000;
        D_8021E1E8 = 30;
    } else if (single) {
        unit->flags &= ~0x20;
    }
    /* Clear the other unit's word_78 bit while the partner index is still available. */
    if (unit->word_78 & 0x10) {
        g_map_unit_ptrs[unit->words_7c[0]]->word_78 &= ~0x10;
    }
    unit->words_7c[0] = -1;
    unit->word_78 &= ~0x10;
    unit->flags &= ~0x02000000;
}

/*
 * Clear pursuit and event state, mark the unit inactive, clear squad deployment and
 * release the display entry. The roster stays intact.
 */
static __inline__ void finish_unit(MapUnit *unit)
{
    map_unit_clear_opposing_pursuit_and_event_slot((RuntimeUnit *)unit);
    unit->flags = (unit->flags & ~1) | 0x20;
    map_unit_clear_squad_deployed_flag(unit);
    func_00147BDC(unit);
}

/*
 * Advance withdrawal of group or its entire legion when flag 0x40 is set. Return 0 for
 * a negative group or while waiting. Return 1 after clearing selection and restoring
 * map state 0. The item menu has already checked permission and charged the pack.
 */
s32 scenario_update_item_withdrawal(s32 group)
{
    MapUnit *unit, *leader;
    s32 row, all_ready;
    s32 i;
    s32 finished = 0;
    if (group < 0) return 0;
    leader = g_map_unit_ptrs[group];
    switch (D_8021E1E8) {
    /*
     * Start at phase 1 for a solo unit or 2 for the legion. Any unlink can extend the
     * shared countdown to 30.
     */
    case 0:
        D_8021E1E8++;
        if (!(leader->flags & 0x40)) {
            unlink_unit(leader, 1);
        } else {
            u32 member_row = func_0012E968(leader);
            u8 *members;
            D_8021E1E8 = 2;
            for (i = 0; i < 5; i++) {
                members = D_801969BA[member_row];
                if (members[i] != 0xFF) {
                    unit = g_map_unit_ptrs[members[i]];
                    unlink_unit(unit, 0);
                }
            }
        }
        func_0015DF10(0x17C);
        break;
    /*
     * Phase 1 tests bit 0x40 on the display entry for readiness. The 0x40 test on the
     * map unit itself chooses the legion path.
     */
    case 1:
        unit = leader;
        if (!(unit->flags & 0x40)) {
            if (!func_00147DA0((s32)unit)) break;
            finish_unit(unit);
        } else {
            u8 *members;
            row = func_0012E968(unit);
            all_ready = 1;
            members = D_801969BA[row];
            /*
             * Finish ready units inside the scan. Clear legion deployment bit 0x04 only
             * when every occupied slot passed in this update.
             */
            for (i = 0; i < 5; i++) {
                if (members[i] != 0xFF) {
                    unit = g_map_unit_ptrs[members[i]];
                    if (func_00147DA0((s32)unit)) finish_unit(unit);
                    else all_ready = 0;
                }
            }
            if (!all_ready) break;
            D_801969B9[row][0] &= ~4;
        }
        D_8021E1E8 = 0;
        D_801F3658 = -1;
        D_801F0DE0 = 0;
        D_801F0DE8[0] = 0;
        D_801F365D &= ~1;
        finished = 1;
        break;
    default:
        unit = leader;
        /*
         * On the step down to phase 1, clear bit 0x20 for every affected map unit. The
         * readiness check runs on the next update.
         */
        if (--D_8021E1E8 == 1) {
            if (!(unit->flags & 0x40)) {
                unit->flags &= ~0x20;
            } else {
                u8 *members = D_801969BA[func_0012E968(unit)];
                for (i = 0; i < 5; i++) {
                    if (members[i] != 0xFF) g_map_unit_ptrs[members[i]]->flags &= ~0x20;
                }
            }
        }
        break;
    }
    return finished;
}

/* === Stage command entry points === */

/*
 * Run the squad item menu for the selected map index. Once it returns zero, pack the
 * ten item bytes in order. A cleared item output restores the command menu. A retained
 * item starts withdrawal on the next call.
 */
void func_001B0F78(void)
{
    if (D_8021E1E9 == 0) {
        if (scenario_update_item_use_menu(0, D_801F3658, &D_8021E37C, &D_8021E37E) == 0) {
            stage_squad_compact_items(&g_squad_records[D_801F3658]);
            if (D_8021E37C == 0) {
                MapUnit **unit_slot;
                D_801F0DE0 = 4;
                unit_slot = &g_map_unit_ptrs[D_801F3658];
                D_801F0FE1 = map_unit_get_command_menu_mode(*unit_slot);
                D_801F0FDF = 2;
                D_801F0FE0 = 2;
            } else {
                D_8021E1E9++;
            }
        }
    } else if (scenario_update_item_withdrawal(D_801F3658)) {
        D_8021E1E9 = 0;
    }
}

/* Read the first image pointer to test whether the recruitment group is loaded. */
/* Inlining this read keeps KMC from holding the array base across the release call. */
static inline void *first_group_resource(void)
{
    return D_801EB290[0];
}

/*
 * Run the inventory menu, then advance its selected effect until the command can return
 * to map state 3. The menu has already spent one copy before any roll or pickup lookup.
 * D_8021E380 holds the item ID and D_8021E382 the chosen map index.
 */
void scenario_update_inventory_item_use(void)
{
    float outputs[9];
    D_80210219 = 0x22;
    if (D_8021E1EA == 0) {
        if (scenario_update_item_use_menu(1, -1, &D_8021E380, &D_8021E382)) return;
        switch (D_8021E380) {
        /*
         * Item 21 adds 60 up to 255. While the byte is nonzero the map clock takes half
         * as many steps and only the first unit substep updates fatigue and recovery.
         * stage_map_update_and_draw_timed_indicator counts down one unit per 30
         * eligible calls.
         */
        case 21:
            if (D_801F105A[0] < 196) D_801F105A[0] += 60;
            else D_801F105A[0] = 255;
            break;
        case 22:
            /*
             * Item 22 marks the selected bit before starting the grant and camera, even
             * if the inventory stack is already full.
             */
            scenario_grant_map_pickup_and_start_camera(scenario_select_and_mark_map_pickup());
            break;
        case 23:
            /*
             * Item 23 displays the chosen squad and rolls for a source slot. The draw
             * callback will transfer the member after acknowledgement.
             */
            D_801F0B94 = 116;
            D_801F0B98 = 82;
            D_801ED5B0 = -1;
            D_801F3618 = D_8021E382;
            func_001ADD4C(D_8021E382);
            break;
        default: goto finish;
        }
        D_8021E1EA = 1;
        return;
    }
    switch (D_8021E380) {
    case 21:
        break;
    case 23:
        /*
         * Confirm and cancel both acknowledge phase 1. Neither reverses the roll. Wait
         * for scenario_update_and_draw_recruitment to signal phase 3.
         */
        if ((*D_800C4BDC & (D_801F0CA0->field00 | D_801F0CA0->field02)) && D_8021E3E0 == 1) {
            D_8021E3E0 = 2;
            return;
        }
        if (D_8021E3E0 != 3) return;
        break;
    case 22:
        func_00147FA8();
        /*
         * Sample at counts 1 through 175. Keep the upper bound and divisor together
         * when changing the path duration.
         */
        if (D_801F4020 < 176U && D_801F0BD1 == 0) {
            float dx, dz, sample_x, sample_z;
            ScenarioCamera *camera;
            stage_map_sample_xz_spline(D_801F4020 / 175.0f, outputs, outputs + 1, D_801F3640,
                          D_801F3628, D_801F3688, D_801F36A8, D_801F3A50, 5);
            camera = (ScenarioCamera *)D_8018F58C;
            sample_z = outputs[1];
            sample_x = outputs[0];
            dx = camera->target_x - camera->eye_x;
            dz = camera->target_z - camera->eye_z;
            /*
             * Move the target halfway toward the sample. The final eye coordinates use
             * the original target to eye Z difference for both axes.
             */
            camera->target_x = (camera->target_x + sample_x) / 2.0f;
            camera->target_z = (camera->target_z + sample_z) / 2.0f;
            camera->eye_x = camera->target_x - dx;
            camera->eye_z = camera->target_z - dz;
            camera->eye_x = camera->target_x - sinf(D_801F4020 * D_8021E320 / D_8021E328) * D_801F4018[0];
            {
                ScenarioCamera *next_camera = (ScenarioCamera *)D_8018F58C;
                next_camera->eye_z = next_camera->target_z - func_00020bf0(D_801F4020 * D_8021E320 / D_8021E328) * D_801F4018[0];
            }
            D_801F4020++;
            return;
        }
        /*
         * A zero spline count lets the draw loop leave its repeating frames. Wait for
         * the counter to reach 64 before either button can dismiss the result.
         */
        if (D_801F0BD1 < 64) {
            D_801F4020 = 0;
            D_801F0BD1++;
            return;
        }
        if (!(*D_800C4BDC & (D_801F0CA0->field00 | D_801F0CA0->field02))) return;
        D_801F0BD1 = 0;
        D_801F0DE8[0] = 0;
        break;
    default:
        return;
    }
finish:
    /*
     * Release the recruitment images when present, then clear both menu outputs and the
     * wrapper phase.
     */
    if (first_group_resource()) {
        boot_command_stream_resource_node_dispatch(0x0218E9B4, 20, -17);
        D_801EB290[0] = 0;
        D_801EB290[1] = 0;
        D_801EB290[2] = 0;
        D_801EB290[3] = 0;
        D_801EB290[4] = 0;
        D_801EB290[5] = 0;
        D_801EB290[6] = 0;
    }
    D_801F0DE0 = 3;
    D_801F3658 = -1;
    D_801F0FE0 = 2;
    D_8021E382 = 0;
    D_8021E380 = 0;
    D_8021E1EA = 0;
    D_801F0DE8[0] = 0;
    D_80210219 = 0x11;
    D_801F365D |= 1;
}

/* Define these after use so KMC loads the named constants directly. */
static const f64 D_8021E1F0 = 0.01745;
static const f64 D_8021E1F8 = 0.0175;
static const f64 D_8021E200 = 4.8;
