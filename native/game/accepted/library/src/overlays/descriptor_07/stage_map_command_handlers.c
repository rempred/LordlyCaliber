/*
 * Stage map command callbacks. D_801F3658 selects a MapUnit. D_801F0DE0
 * selects the next controller state and mask 0x01 in
 * D_801F365D locks ordinary cursor motion. In state 9, D_801F3680
 * chooses the reply handler and D_801F36D0 supplies the message ID.
 *
 * Follow each overlay load together with its state in func_00102FA0.
 * Several panels share a ROM range. Command visibility is decided separately
 * in stage_map_update_unit_command_menu. Check both paths when adding a
 * site service or changing eligibility.
 *
 * D_801969BA addresses the five squad IDs in each 11 byte LegionRecord.
 * Mask 0x40 can include the anchor. Site services generally read slot zero
 * for the location while retaining the selected squad for the command.
 */

#include "common/syncprintf.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/map_unit.h"
#include "game/runtime_unit_source.h"
#include "game/scenario_19c760.h"
#include "game/scenario_loader_1a4c10.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_events.h"
#include "game/stage_map_overlay_load.h"
#include "game/stage_map_selection.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

struct RuntimeUnit;

typedef struct {
    s8 field_0;
    s8 field_1;
    u8 field_2;
    u8 field_3;
    s8 field_4;
    s8 field_5;
} __attribute__((packed)) ScenarioB040Request;

typedef struct { u16 map_id; u8 pad02[6]; float x, y; } ScreenPoint;

extern u8 b040_icache_start[];
extern u8 b040_icache_end[];
extern u8 b040_dcache_start[];
extern u8 b040_dcache_end[];
extern u8 b040_dma_destination[];
extern u8 b040_bss_start[];
extern u8 b040_bss_end[];
extern u8 D_00165FC0[];
extern u8 D_00171EA0[];
extern s32 D_801F3658;
extern s32 D_801F0DE0;
extern u8 D_801F365D;
extern u8 D_80210219;
extern s32 D_801F1074;
extern s32 D_801F0DE8;
extern s32 D_801F0BAC;
extern u8 D_801F3674;
extern s16 D_801F36D0;
extern s32 D_801F0E00;
extern s32 D_801F0E04;
extern s32 D_801F0DFC;
extern void *D_8018F58C;
extern u8 D_801E900C;
extern char D_801EE1C0[];
extern char D_801EE1E4[];
extern u8 b46c_icache_start[];
extern u8 b46c_icache_end[];
extern u8 b46c_dcache_start[];
extern u8 b46c_dcache_end[];
extern u8 b46c_dma_destination[];
extern u8 b46c_bss_start[];
extern u8 b46c_bss_end[];
extern u8 D_00177ED0[];
extern u8 D_0017F9C0[];
extern u8 D_8018F53E;
extern u16 D_801E7D62;
extern u8 b598_icache_start[];
extern u8 b598_icache_end[];
extern u8 b598_dcache_start[];
extern u8 b598_dcache_end[];
extern u8 b598_dma_destination[];
extern u8 b598_bss_start[];
extern u8 b598_bss_end[];
extern u8 D_0019C760[];
extern u8 D_001A2C20[];
extern u8 D_801969BA[][11];
extern u8 b6a4_icache_start[];
extern u8 b6a4_icache_end[];
extern u8 b6a4_dcache_start[];
extern u8 b6a4_dcache_end[];
extern u8 b6a4_dma_destination[];
extern u8 b6a4_bss_start[];
extern u8 b6a4_bss_end[];
extern u8 D_00188B60[];
extern u8 D_0018F100[];
extern u8 s102_a_icache_start[];
extern u8 s102_a_icache_end[];
extern u8 s102_a_dcache_start[];
extern u8 s102_a_dcache_end[];
extern u8 s102_a_dma_destination[];
extern u8 s102_a_bss_start[];
extern u8 s102_a_bss_end[];
extern u8 ba0c_icache_start[];
extern u8 ba0c_icache_end[];
extern u8 ba0c_dcache_start[];
extern u8 ba0c_dcache_end[];
extern u8 ba0c_dma_destination[];
extern u8 ba0c_bss_start[];
extern u8 ba0c_bss_end[];
extern u8 D_00195410[];
extern u8 bb2c_icache_start[];
extern u8 bb2c_icache_end[];
extern u8 bb2c_dcache_start[];
extern u8 bb2c_dcache_end[];
extern u8 bb2c_dma_destination[];
extern u8 bb2c_bss_start[];
extern u8 bb2c_bss_end[];
extern u8 D_001977E0[];
extern u8 bc4c_icache_start[];
extern u8 bc4c_icache_end[];
extern u8 bc4c_dcache_start[];
extern u8 bc4c_dcache_end[];
extern u8 bc4c_dma_destination[];
extern u8 bc4c_bss_start[];
extern u8 bc4c_bss_end[];
extern u8 D_001A4C10[];
extern u8 D_001A9290[];
extern s32 D_801F0B94;
extern s32 D_801F0B98;
extern s32 D_801F3618;
extern s8 D_801F3680;
extern void *D_8018F500;
extern s32 D_8018F504;
extern s32 D_8018F508;
extern u8 c1a8_icache_start[];
extern u8 c1a8_icache_end[];
extern u8 c1a8_dcache_start[];
extern u8 c1a8_dcache_end[];
extern u8 c1a8_dma_destination[];
extern u8 c1a8_bss_start[];
extern u8 c1a8_bss_end[];
extern u8 D_001B2670[];
extern u8 D_800E7AC3;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
extern u8 D_801F0FDF;
extern u16 D_801F1042[];
extern s8 D_801F1039[];
extern u8 D_801F1052[];
extern ScreenPoint *D_801AB850;
extern u8 D_801969C1[][11];
extern float D_801F39A4;
extern s8 D_801F365C;
extern u8 overlay_a_icache_text_start[];
extern u8 overlay_a_icache_data_start[];
extern u8 overlay_a_dcache_data_start[];
extern u8 overlay_a_dcache_bss_start[];
extern u8 overlay_a_dma_text_start[];
extern u8 overlay_a_bss_start[];
extern u8 overlay_a_bss_end[];
extern u8 overlay_a_dma_rom_start[];
extern u8 overlay_a_dma_rom_end[];
extern u8 D_80219550;
extern u8 D_801971F1[][25];
extern s32 *D_801F39A8;

extern void func_8021A270(ScenarioB040Request);
extern s32 map_unit_index_below_limit_or_minus_one(s32);
extern void func_0015DF10(u32);
extern void func_00118644(u8 a, s32 loc);
extern s32 D_8017223C(s32 k);
extern void D_80186190(s32 a, s32 b);
extern s32 D_801AB0FC(s32, u8);
extern s32 func_801DA228(void *);
extern void *func_80070F30(u32);
extern void *func_800712C4(void *);
extern void func_80218700(s32 *);
extern void stage_site_dispatch_with_owner_faction(s32);
extern void func_8021AF8C(s32);
extern void func_802195E0(s32);
extern void func_80217E30(void);
extern void scenario_init_squad_formation_editor(void);
extern void D_8020CDA0(s32 k);
extern s32 stage_unit_is_at_liberated_site(u8 *);
extern s32 stage_unit_has_fatigue_at_least_10(u8 *);
extern s32 stage_unit_fatigue_below_90(u8 *);
extern void func_000f6b10(void *, float *, float *, float *);
extern void func_00109A48(struct RuntimeUnit *);
extern void os_inval_icache(void *, s32);
extern void os_inval_dcache(void *, s32);
extern void func_0002de50(u32, u8 *, u32);
extern void memset_00023780(void *, s32);
extern s32 stage_is_id_3f_to_42(void);
extern s32 D_80186210(s32 k);
extern s32 stage_squad_all_living_members_petrified(s32 index);
extern void *resource_alloc(u32 bytes);
extern void func_801F69FC(struct RuntimeUnit *unit);
extern s32 func_801DD244(void);
extern s32 stage_map_open_ordered_selection_list(void *, s32 *, s32);
extern void stage_map_clear_all_unit_paths(void);
extern void func_00147BDC(void *);
extern void *resource_free(void *);

void stage_map_open_deployment_list(void);

/* === Orders and map requests === */

/*
 * Open order settings for the selected unit in state 0x2B. The panel gets
 * two order bytes, a location present flag and a flag for either bit of
 * 0x2002. The two nibble writes below leave D_80210219 at 0x22.
 */
void stage_map_cmd_open_unit_order_settings(void)
{
    ScenarioB040Request request;
    MapUnit *record;

    func_800900C0(b040_icache_start, b040_icache_end - b040_icache_start);
    func_80090010(b040_dcache_start, b040_dcache_end - b040_dcache_start);
    func_8009DA50((u32)D_00165FC0, b040_dma_destination,
        (u32)D_00171EA0 - (u32)D_00165FC0);
    if (&b040_bss_start[0] != &b040_bss_end[0]) {
        func_80093380(b040_bss_start, b040_bss_end - b040_bss_start);
    }
    record = g_map_unit_ptrs[D_801F3658];
    D_801F0DE0 = 0x2B;
    /* Keep separate nibble writes: the pinned compiler folds the byte store
     * but retains two unused homes, reproducing the retail frame. */
    D_80210219 = (D_80210219 & 0xF0) | 2;
    D_80210219 = (D_80210219 & 0x0F) | 0x20;
    D_801F365D |= 1;
    /* Retail writes only bytes 2..5 of this six-byte argument. */
    /* Mask 0x2000 takes the first order from +0x98 instead of +0x91. */
    if (record->flags & 0x2000) {
        request.field_2 = record->byte_98;
    } else {
        request.field_2 = record->bytes_90[1];
    }
    request.field_3 = record->bytes_90[2];
    request.field_4 = record->location != -1;
    if (record->flags & 0x2002) {
        request.field_5 = 1;
    } else {
        request.field_5 = 0;
    }
    func_8021A270(request);
}

/*
 * Show the remaining route in state 0x2A with the cursor unlocked.
 * Use legion slot zero for the route and remember the prior selection.
 */
void stage_map_cmd_view_remaining_waypoints(void)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
        s32 member;
        D_801F1074 = D_801F3658;
        member = map_unit_index_below_limit_or_minus_one(D_801969BA[func_0012E968(unit)][0]);
        unit = g_map_unit_ptrs[member];
        D_801F3658 = member;
    }
    /* The byte at +0x20 counts points. An empty route takes dialog branch 15. */
    if (!unit->field_20) {
        if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)
            D_801F3658 = D_801F1074;
        D_801F0DE0 = 9;
        D_801F3680 = 15;
        D_801F36D0 = 108;
        D_801F3674 = 1;
        func_0015DF10(9);
        return;
    }
    func_800900C0(b040_icache_start, b040_icache_end - b040_icache_start);
    func_80090010(b040_dcache_start, b040_dcache_end - b040_dcache_start);
    func_8009DA50((u32)D_00165FC0, b040_dma_destination, (u32)D_00171EA0 - (u32)D_00165FC0);
    if (&b040_bss_start[0] != &b040_bss_end[0])
        func_80093380(b040_bss_start, b040_bss_end - b040_bss_start);
    D_801F0DE0 = 0x2A;
    D_801F0DE8 = 0;
    D_801F0BAC = 0;
    D_80210219 = (D_80210219 & 0xF0) | 2;
    D_80210219 = (D_80210219 & 0x0F) | 0x20;
    D_801F365D &= ~1;
}

/*
 * Prepare a site event with the selected squad and its effective site.
 * A successful query starts camera action 0x23 at the selected unit's
 * position. Failed queries alternate between two diagnostic strings.
 */
void stage_map_cmd_request_site_event(void)
{
    MapUnit *location_unit;
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        location_unit = unit;
    } else {
        location_unit = g_map_unit_ptrs[D_801969BA[func_0012E968(unit)][0]];
    }
    /* The site descriptor uses the location as its second side ID. */
    func_00118644(unit->squad_index, location_unit->location);
    if (D_8017223C(4) != 0) {
        /* Load through scalar pointers so KMC publishes the location before reading the coordinates. */
        s32 *location = &location_unit->location;
        float *x = &unit->pos[0];
        float *y = &unit->pos[1];
        float *z = &unit->pos[2];

        D_801F0DFC = 1;
        D_801F0E00 = D_801F3658;
        D_801F0E04 = *location;
        stage_map_begin_camera_action(*x, *y, *z, D_8018F58C, 0x23);
        D_80186190(0x1D, 1);
    } else if (D_801E900C == 0) {
        D_801E900C = 1;
        func_00023940(D_801EE1C0);
    } else {
        D_801E900C = 0;
        func_00023940(D_801EE1E4);
    }
}

/* Load the six slot timer panel in state 0x29 and hide and lock the cursor. */
void stage_map_cmd_open_six_slot_timer_panel(void)
{
    func_800900C0(b46c_icache_start, b46c_icache_end - b46c_icache_start);
    func_80090010(b46c_dcache_start, b46c_dcache_end - b46c_dcache_start);
    func_8009DA50((u32)D_00177ED0, b46c_dma_destination,
        (u32)D_0017F9C0 - (u32)D_00177ED0);
    if (&b46c_bss_start[0] != &b46c_bss_end[0]) {
        func_80093380(b46c_bss_start, b46c_bss_end - b46c_bss_start);
    }
    D_801F0DE0 = 0x29;
    D_801F0DE8 = -1;
    D_8018F53E = 1;
    D_801F365D |= 1;
}

/*
 * Queue request 0x500 in state 99. Save the selection in side zero before
 * clearing it. On readiness the controller sets state 4 and exit code 5.
 */
void stage_map_cmd_request_unit_exit_5(void)
{
    u16 a = D_801AB850->map_id;
    u16 v;
    D_801E7D62 = 0x500;
    v = D_801AB0FC(a, 15);
    D_801F0DE0 = 99;
    D_801E7D62 |= v;
    g_battle_side0_source.squad_index = D_801F3658;
    D_801F3658 = -1;
}

/* === Site services === */

/*
 * Open member exchange in state 0x28. Pass the site to the loaded panel,
 * which handles the choice of partner squad.
 */
void stage_map_cmd_open_site_member_exchange(void)
{
    MapUnit *record;
    s32 value;

    func_800900C0(b598_icache_start, b598_icache_end - b598_icache_start);
    func_80090010(b598_dcache_start, b598_dcache_end - b598_dcache_start);
    func_8009DA50((u32)D_0019C760, b598_dma_destination,
        (u32)D_001A2C20 - (u32)D_0019C760);
    if (&b598_bss_start[0] != &b598_bss_end[0]) {
        func_80093380(b598_bss_start, b598_bss_end - b598_bss_start);
    }
    record = g_map_unit_ptrs[D_801F3658];
    D_801F0DE0 = 0x28;
    if (!(*(u32 *)record & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        value = record->location;
    } else {
        value = g_map_unit_ptrs[D_801969BA[func_801DA228(record)][0]]->location;
    }
    func_8021B1B0(value);
}

/*
 * Build the legion editor's list of other squads at the effective site.
 * State 0x27 uses a temporary list of squad IDs terminated by -1.
 * Keep the count and fill predicates together when changing eligibility.
 */
void stage_map_cmd_open_site_legion_editor(void)
{
    MapUnit *record;
    MapUnit *other;
    s32 value, count, i, selected;
    u32 flags;
    s32 *list;

    func_800900C0(b6a4_icache_start, b6a4_icache_end - b6a4_icache_start);
    func_80090010(b6a4_dcache_start, b6a4_dcache_end - b6a4_dcache_start);
    func_8009DA50((u32)D_00188B60, b6a4_dma_destination,
        (u32)D_0018F100 - (u32)D_00188B60);
    if (&b6a4_bss_start[0] != &b6a4_bss_end[0]) {
        func_80093380(b6a4_bss_start, b6a4_bss_end - b6a4_bss_start);
    }
    selected = D_801F3658;
    D_801F0DE0 = 0x27;
    {
        MapUnit **slot = &g_map_unit_ptrs[selected];
        record = *slot;
    }
    if (!(record->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        value = record->location;
    } else {
        value = g_map_unit_ptrs[D_801969BA[func_801DA228(record)][0]]->location;
    }
    /*
     * Only the selected unit gets the slot zero location substitution.
     * Test each candidate's own location in the first 30 map slots.
     */
    for (i = 0, count = 0; i < 30; i++) {
        other = g_map_unit_ptrs[i];
        if (record->squad_index != i) {
            flags = other->flags;
            if (flags & 1) {
                /* Require wakeable, outside a legion and with bit 2 clear. */
                if ((flags & 0x50) == 0x10) {
                    if (!(flags & 2)) {
                        count += other->location == value;
                    }
                }
            }
        }
    }
    /* Reserve the terminator even if there are no partners. */
    list = func_80070F30((count + 1) * sizeof(*list));
    for (i = 0, count = 0; i < 30; i++) {
        other = g_map_unit_ptrs[i];
        if (record->squad_index != i) {
            flags = other->flags;
            if (flags & 1) {
                if ((flags & 0x50) == 0x10) {
                    if (!(flags & 2)) {
                        /* The exclusion compares slot i, but the list stores squad IDs. */
                        if (other->location == value) {
                            list[count++] = other->squad_index;
                        }
                    }
                }
            }
        }
    }
    list[count] = -1;
    func_80218700(list);
    func_800712C4(list);
    D_801F365D |= 1;
}

/*
 * Open the site panel in state 0x26. Pass the low 16 bits of the
 * effective location to the owner and faction dispatcher.
 */
void stage_map_cmd_open_unit_site_panel(void)
{
    MapUnit *unit;
    s32 site, selected;

    func_800900C0(s102_a_icache_start, s102_a_icache_end - s102_a_icache_start);
    func_80090010(s102_a_dcache_start, s102_a_dcache_end - s102_a_dcache_start);
    func_8009DA50((u32)D_00171EA0, s102_a_dma_destination, (u32)D_00177ED0 - (u32)D_00171EA0);
    if (&s102_a_bss_start[0] != &s102_a_bss_end[0])
        func_80093380(s102_a_bss_start, s102_a_bss_end - s102_a_bss_start);
    /* KMC barrier: preserves mode store scheduling ahead of unit lookup. */
    do {
        selected = D_801F3658;
        D_801F0DE0 = 0x26;
    } while (0);
    unit = g_map_unit_ptrs[selected];
    if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER))
        site = unit->location;
    else
        site = g_map_unit_ptrs[D_801969BA[func_0012E968(unit)][0]]->location;
    stage_site_dispatch_with_owner_faction((u16)site);
    D_80210219 = (D_80210219 & 0xF0) | 2;
    D_80210219 = (D_80210219 & 0x0F) | 0x20;
    D_801F365D |= 1;
}

/*
 * Open item exchange for the selected unit's effective site and lock the
 * map cursor while state 0x25 handles the exchange.
 */
void stage_map_cmd_open_site_item_exchange(void)
{
    MapUnit *record;
    s32 value, selected;

    func_800900C0(ba0c_icache_start, ba0c_icache_end - ba0c_icache_start);
    func_80090010(ba0c_dcache_start, ba0c_dcache_end - ba0c_dcache_start);
    func_8009DA50((u32)D_0018F100, ba0c_dma_destination,
        (u32)D_00195410 - (u32)D_0018F100);
    if (&ba0c_bss_start[0] != &ba0c_bss_end[0]) {
        func_80093380(ba0c_bss_start, ba0c_bss_end - ba0c_bss_start);
    }
    selected = D_801F3658;
    D_801F0DE0 = 0x25;
    {
        MapUnit **slot = &g_map_unit_ptrs[selected];
        record = *slot;
    }
    if (!(record->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        value = record->location;
    } else {
        value = g_map_unit_ptrs[D_801969BA[func_801DA228(record)][0]]->location;
    }
    func_8021AF8C(value);
    D_801F365D |= 1;
}

/*
 * Enter state 0x24 with the effective site index. The shop overlay
 * resolves stock from that site, so no item list is built here.
 */
void stage_map_cmd_open_site_shop(void)
{
    MapUnit *record;
    s32 value, selected;

    func_800900C0(bb2c_icache_start, bb2c_icache_end - bb2c_icache_start);
    func_80090010(bb2c_dcache_start, bb2c_dcache_end - bb2c_dcache_start);
    func_8009DA50((u32)D_001977E0, bb2c_dma_destination,
        (u32)D_0019C760 - (u32)D_001977E0);
    if (&bb2c_bss_start[0] != &bb2c_bss_end[0]) {
        func_80093380(bb2c_bss_start, bb2c_bss_end - bb2c_bss_start);
    }
    selected = D_801F3658;
    D_801F0DE0 = 0x24;
    {
        MapUnit **slot = &g_map_unit_ptrs[selected];
        record = *slot;
    }
    if (!(record->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        value = record->location;
    } else {
        value = g_map_unit_ptrs[D_801969BA[func_801DA228(record)][0]]->location;
    }
    func_802195E0(value);
    D_801F365D |= 1;
}

/* === Squad and legion panels === */

/*
 * Start leader selection in state 0x23 at (116, 108). Keep the original
 * map slot in D_801F3618 for the panel.
 */
void stage_map_cmd_open_squad_leader_selection(void)
{
    func_800900C0(bc4c_icache_start, bc4c_icache_end - bc4c_icache_start);
    func_80090010(bc4c_dcache_start, bc4c_dcache_end - bc4c_dcache_start);
    func_8009DA50((u32)D_001A4C10, bc4c_dma_destination,
        (u32)D_001A9290 - (u32)D_001A4C10);
    if (&bc4c_bss_start[0] != &bc4c_bss_end[0]) {
        func_80093380(bc4c_bss_start, bc4c_bss_end - bc4c_bss_start);
    }
    D_801F0DE0 = 0x23;
    D_801F0B94 = 0x74;
    D_801F0B98 = 0x6C;
    D_801F3618 = D_801F3658;
    func_80217E30();
}

/*
 * Ask for withdrawal using dialog branch 7. Confirmation in
 * stage_map_handle_command_dialog_response clears clash links and
 * deployment bit 0x20 for a solo squad or each occupied legion slot.
 */
void stage_map_cmd_prompt_unit_withdrawal(void)
{
    u32 flags;
    MapUnit **selected_unit;
    D_801F0DE0 = 9;
    selected_unit = &g_map_unit_ptrs[D_801F3658];
    flags = (*selected_unit)->flags;
    D_801F3680 = 7;
    /* Choose distinct prompts for solo, anchor and other legion members. */
    if (!(flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        D_801F36D0 = 0x1E;
    } else if (flags & MAP_UNIT_FLAG_LEGION_ANCHOR) {
        D_801F36D0 = 0x7D;
    } else {
        D_801F36D0 = 0x80;
    }
    D_801F3674 = 2;
    D_8018F500 = map_unit_get_squad_leader_or_first_member(g_map_unit_ptrs[D_801F3658]);
    D_8018F504 = 0;
    D_8018F508 = 0;
}

/*
 * Open the legion slot order editor. State 0x19 shares the leader
 * selection overlay but enters it through func_001A59F0.
 */
void stage_map_cmd_open_legion_slot_order(void)
{
    D_801F0DE0 = 0x19;
    func_800900C0(bc4c_icache_start,
        (u32)bc4c_icache_end - (u32)bc4c_icache_start);
    func_80090010(bc4c_dcache_start,
        (u32)bc4c_dcache_end - (u32)bc4c_dcache_start);
    func_8009DA50((u32)D_001A4C10, bc4c_dma_destination,
        (u32)D_001A9290 - (u32)D_001A4C10);
    if (&bc4c_bss_start[0] != &bc4c_bss_end[0]) {
        func_80093380(bc4c_bss_start,
            (u32)bc4c_bss_end - (u32)bc4c_bss_start);
    }
    func_001A59F0();
    D_801F365D |= 1;
}

/*
 * Enter the squad member panels in state 0x14. Preserve the low nibble
 * of D_80210219 while setting the upper nibble to 2.
 */
void stage_map_cmd_open_squad_member_panels(void)
{
    func_800900C0(b6a4_icache_start,
        (u32)b6a4_icache_end - (u32)b6a4_icache_start);
    func_80090010(b6a4_dcache_start,
        (u32)b6a4_dcache_end - (u32)b6a4_dcache_start);
    func_8009DA50((u32)D_00188B60, b6a4_dma_destination,
        (u32)D_0018F100 - (u32)D_00188B60);
    if (&b6a4_bss_start[0] != &b6a4_bss_end[0]) {
        func_80093380(b6a4_bss_start,
            (u32)b6a4_bss_end - (u32)b6a4_bss_start);
    }
    D_801F0DE0 = 0x14;
    D_801F365D |= 1;
    D_80210219 = (D_80210219 & 0x0F) | 0x20;
}

/* Open the selected squad's formation grid at (116, 108) in state 0x18. */
void stage_map_cmd_open_squad_formation_editor(void)
{
    func_800900C0(ba0c_icache_start,
        (u32)ba0c_icache_end - (u32)ba0c_icache_start);
    func_80090010(ba0c_dcache_start,
        (u32)ba0c_dcache_end - (u32)ba0c_dcache_start);
    func_8009DA50((u32)D_0018F100, ba0c_dma_destination,
        (u32)D_00195410 - (u32)D_0018F100);
    if (&ba0c_bss_start[0] != &ba0c_bss_end[0]) {
        func_80093380(ba0c_bss_start,
            (u32)ba0c_bss_end - (u32)ba0c_bss_start);
    }
    D_801F0DE0 = 0x18;
    D_801F0B94 = 0x74;
    D_801F0B98 = 0x6C;
    D_801F3618 = D_801F3658;
    scenario_init_squad_formation_editor();
}

/*
 * Request a legion pattern change using the anchor and legion indices.
 * The anchor's forced pattern flag redirects to message 0x0E. On success
 * stage_map_set_legion_formation_and_reopen_menu stores choice plus one.
 */
void stage_map_cmd_select_legion_formation(void)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    s32 legion_index = func_0012E968(unit);
    s32 unit_index;
    if (!(unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR)) {
        unit_index = map_unit_index_below_limit_or_minus_one(D_801969BA[legion_index][0]);
        unit = g_map_unit_ptrs[unit_index];
    } else {
        unit_index = D_801F3658;
    }
    /*
     * Formation zero disables stage_check_active_legion_support. Slots 1
     * and 2 link to slot zero. Slots 3 and 4 link through 1 and 2. Each
     * required link must be at most 1.04 world units apart in XZ.
     */
    if (!(unit->flags & MAP_UNIT_FLAG_FORCE_PATTERN_0)) {
        D_801F0DE0 = 0x10;
        D_801F0E00 = unit_index;
        D_801F0E04 = legion_index;
    } else {
        D_801F0DE0 = 9;
        D_801F3680 = 0xC;
        D_801F36D0 = 0xE;
        D_8020CDA0(9);
        D_801F3674 = 1;
    }
}

/* Open the squad strategy menu in state 0x17 with map movement locked. */
void stage_map_cmd_open_squad_strategy_menu(void)
{
    func_800900C0(ba0c_icache_start,
        (u32)ba0c_icache_end - (u32)ba0c_icache_start);
    func_80090010(ba0c_dcache_start,
        (u32)ba0c_dcache_end - (u32)ba0c_dcache_start);
    func_8009DA50((u32)D_0018F100, ba0c_dma_destination,
        (u32)D_00195410 - (u32)D_0018F100);
    if (&ba0c_bss_start[0] != &ba0c_bss_end[0]) {
        func_80093380(ba0c_bss_start,
            (u32)ba0c_bss_end - (u32)ba0c_bss_start);
    }
    D_801F0DE0 = 0x17;
    D_801F365D |= 1;
}

/*
 * Start deployment with no prior list choice. A retry can call
 * stage_map_open_deployment_list directly to reuse D_801F0E00.
 */
void stage_map_cmd_start_deployment_selection(void)
{
    D_801F0E00 = -1;
    stage_map_open_deployment_list();
}

/*
 * Open the selected squad's items in state 0x16. The panel compacts
 * the squad item slots when its mode 0 selection finishes.
 */
void stage_map_cmd_open_squad_items(void)
{
    func_800900C0(c1a8_icache_start, c1a8_icache_end - c1a8_icache_start);
    func_80090010(c1a8_dcache_start, c1a8_dcache_end - c1a8_dcache_start);
    func_8009DA50((u32)D_001A9290, c1a8_dma_destination,
        (u32)D_001B2670 - (u32)D_001A9290);
    if (&c1a8_bss_start[0] != &c1a8_bss_end[0]) {
        func_80093380(c1a8_bss_start, c1a8_bss_end - c1a8_bss_start);
    }
    D_801F0DE0 = 0x16;
    D_801F365D |= 1;
}

/*
 * Open the same overlay for inventory mode in state 0x15 and hide the
 * cursor. Item effects run in func_001B1070, where item 21 adds 60 to
 * D_801F105A with a cap of 255.
 */
void stage_map_cmd_open_inventory_items(void)
{
    func_800900C0(c1a8_icache_start,
        (u32)c1a8_icache_end - (u32)c1a8_icache_start);
    func_80090010(c1a8_dcache_start,
        (u32)c1a8_dcache_end - (u32)c1a8_dcache_start);
    func_8009DA50((u32)D_001A9290, c1a8_dma_destination,
        (u32)D_001B2670 - (u32)D_001A9290);
    if (&c1a8_bss_start[0] != &c1a8_bss_end[0]) {
        func_80093380(c1a8_bss_start,
            (u32)c1a8_bss_end - (u32)c1a8_bss_start);
    }
    D_801F0DE0 = 0x15;
    D_801F0DE8 = -1;
    D_801F365D |= 1;
}

/* === Manual camp commands === */

/* Send refusal message id through branch 8 with mode 1 and sound 9. */
static __inline__ void show_message(s32 id)
{
    D_801F0DE0 = 9;
    D_801F3680 = 8;
    D_801F36D0 = id;
    func_0015DF10(9);
    D_801F3674 = 1;
}

/*
 * Enter camp only after the site, terrain and fatigue checks pass in
 * that order. The first refusal determines the message. Entry sets
 * MAP_UNIT_FLAG_CLASH_ALT (0x20000) and refreshes the command menu.
 *
 * Recovery runs later in stage_unit_tick_rest_recovery. Camp or an
 * eligible site can start rest. Each rest step subtracts 3 from +0xB6
 * (6 with item 0x1B), with a separate step of 2 before 06:00 or from
 * 18:00. A value below the step resets to 180 and triggers recovery.
 * Eligible characters lose up to 2 fatigue and gain up to 1 HP.
 */
void stage_map_cmd_enter_camp(void)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    u8 *selector, *map;
    LegionRecord *legion;
    s32 tile;
    s32 i;

    /*
     * A stationary unit at a site with bit 0x02 already qualifies for
     * this refusal. For a legion the predicate checks slot zero.
     */
    if (stage_unit_is_at_liberated_site((u8 *)unit)) {
        if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER))
            show_message(19);
        else
            show_message(20);
        return;
    }
    /* Terrain uses the selected unit's own cell, even in a legion. */
    selector = &D_800E7AC3;
    map = *(u8 **)((u32)selector - *selector * -4 - 0x33);
    tile = map[unit->map_cell];
    /*
     * Manual entry excludes 8, 16, 17 and 18. The automatic solo
     * check in stage_unit_apply_fatigue_state also excludes 15 and 19.
     */
    if ((((u16)(tile & 0xffff) == 8) | ((u16)tile == 16)) || (u32)(tile - 17) < 2) {
        show_message(48);
        return;
    }
    /*
     * One living character at 10 suffices. The maximum spans occupied
     * squads, counts IDs 1 through 99 and has no petrification filter.
     */
    if (!stage_unit_has_fatigue_at_least_10((u8 *)unit))
        goto unavailable;
    if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
        legion = &g_legion_records[func_0012E968(unit)];
        for (i = 0; i < 5; ++i) {
            s32 member = legion->squads[i];
            if (member != 255) {
                s32 index = map_unit_index_below_limit_or_minus_one(member);
                /* Release paths for slot zero only. Every occupied slot camps. */
                if (i == 0)
                    func_001072B8(g_map_unit_ptrs[index]);
                g_map_unit_ptrs[index]->flags |= MAP_UNIT_FLAG_CLASH_ALT;
            }
        }
    } else {
        func_001072B8(unit);
        unit->flags |= MAP_UNIT_FLAG_CLASH_ALT;
    }
    D_801F0DE0 = 4;
    /*
     * Any camped legion squad selects menu mode 4. A solo unit with
     * an eligible first character gets mode 2 while camping.
     */
    D_801F0FE1 = map_unit_get_command_menu_mode(unit);
    D_801F0FE0 = 0;
    D_801F0FDF = 0;
    /*
     * Clear only the first timed region slot for the selected squad.
     * The parallel arrays hold squad ID, timer and region respectively.
     */
    for (i = 0; i < 8; ++i)
        if (D_801F1039[i] == unit->squad_index)
            break;
    if (i != 8) {
        D_801F1039[i] = -1;
        D_801F1042[i] = 0xFFFF;
        D_801F1052[i] = 0;
    }
    return;
unavailable:
    show_message(15);
}

/*
 * End camp for the selected squad or its entire legion. The same
 * character maximum must be strictly below 90. There is no terrain
 * recheck. A maximum of 90 still leads to branch 11, message 0x10.
 */
void stage_map_cmd_exit_camp(void)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    if (stage_unit_fatigue_below_90((u8 *)unit) != 0) {
        if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
            LegionRecord *legion = &g_legion_records[func_0012E968(unit)];
            s32 i;
            for (i = 0; i < 5; i++) {
                u8 member = legion->squads[i];
                if (member != 0xFF) {
                    g_map_unit_ptrs[map_unit_index_below_limit_or_minus_one(member)]->flags &= ~MAP_UNIT_FLAG_CLASH_ALT;
                }
            }
        } else {
            unit->flags &= ~MAP_UNIT_FLAG_CLASH_ALT;
        }
        D_801F0DE0 = 4;
        D_801F0FE1 = map_unit_get_command_menu_mode(unit);
        D_801F0FE0 = 0;
        D_801F0FDF = 0;
    } else {
        D_801F0DE0 = 9;
        D_801F3680 = 0xB;
        D_801F36D0 = 0x10;
        D_8020CDA0(9);
        D_801F3674 = 1;
    }
}

/* === Exit requests and route controls === */

/*
 * Queue request 0x100 with the map lookup result. When ready, state 99
 * selects state 3 and exit code 2.
 */
void stage_map_cmd_request_exit_2(void)
{
    u16 a = D_801AB850->map_id;
    u16 v;
    D_801E7D62 = 0x100;
    v = D_801AB0FC(a, 15);
    D_801F0DE0 = 99;
    D_801E7D62 |= v;
}

/*
 * Start an empty route preview in state 1. Reject movement type 7
 * before checking timed region slots. Only a successful edit takes a
 * snapshot and releases the cursor lock.
 */
void stage_map_cmd_begin_waypoint_edit(void)
{
    float projected[6];
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    s32 i;

    /* This clear applies to the original selection even on refusal. */
    unit->flags &= ~0x400000;
    if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
        /*
         * D_801969C1 addresses the movement type at legion offset +9.
         * Even the refusal path saves the old slot and selects the anchor.
         */
        if (D_801969C1[func_0012E968(unit)][0] == 7) {
            D_801F1074 = D_801F3658;
            D_801F3658 = map_unit_index_below_limit_or_minus_one(D_801969BA[func_0012E968(unit)][0]);
            D_801F0DE0 = 9;
            D_801F3680 = 10;
            D_801F36D0 = 34;
            func_0015DF10(9);
            D_801F3674 = 1;
            return;
        }
        D_801F1074 = D_801F3658;
        D_801F3658 = map_unit_index_below_limit_or_minus_one(D_801969BA[func_0012E968(unit)][0]);
        unit = g_map_unit_ptrs[D_801F3658];
        /* Move the cursor to the projected position of slot zero. */
        func_000f6b10(D_8018F58C, unit->pos, &projected[0], &projected[1]);
        {
            ScreenPoint *screen = D_801AB850;
            float x = projected[0];
            float y = projected[1];
            screen->x = x;
            screen->y = y;
        }
    } else if (unit->unit_kind == 7) {
        D_801F0DE0 = 9;
        D_801F3680 = 10;
        D_801F36D0 = 24;
        func_0015DF10(9);
        D_801F3674 = 1;
        return;
    }
    /* Check the unit now selected. A timed entry returns to choice 0. */
    for (i = 0; i < 8; ++i)
        if (D_801F1039[i] == unit->squad_index) break;
    if (i != 8) {
        D_801F0DE0 = 9;
        D_801F36D0 = 45;
        D_801F3680 = 9;
        func_0015DF10(9);
        D_801F3674 = 1;
        D_801F0FE0 = 0;
        return;
    }
    D_80210219 = 34;
    os_inval_icache(b040_icache_start, b040_icache_end - b040_icache_start);
    os_inval_dcache(b040_dcache_start, b040_dcache_end - b040_dcache_start);
    func_0002de50((u32)D_00165FC0, b040_dma_destination, (u32)D_00171EA0 - (u32)D_00165FC0);
    if (&b040_bss_start[0] != &b040_bss_end[0])
        memset_00023780(b040_bss_start, b040_bss_end - b040_bss_start);
    D_801F0DE0 = 1;
    D_801F365D &= ~1;
    /*
     * Save the old points before resetting the count and both bits of
     * 0x204. Cancel at count zero restores the record via func_00105C78.
     */
    stage_map_save_unit_for_waypoint_edit(unit);
    func_00109A48((void *)g_map_unit_ptrs[D_801F3658]);
    unit->field_20 = 0;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    D_801F39A4 = 0.05f;
}

/*
 * Select a facing in state 5. The type 7 refusal here only checks
 * legions. A timed region conflict uses the waypoint dialog with
 * choice 1 so the menu can return to the facing command.
 */
void stage_map_cmd_begin_facing_selection(void)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    s32 i;
    unit->flags &= ~0x400000;
    if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
        D_801F1074 = D_801F3658;
        D_801F3658 = map_unit_index_below_limit_or_minus_one(D_801969BA[func_0012E968(unit)][0]);
        unit = g_map_unit_ptrs[D_801F3658];
        if (D_801969C1[func_0012E968(unit)][0] == 7) {
            D_801F0DE0 = 9;
            D_801F3680 = 10;
            D_801F36D0 = 120;
            func_0015DF10(9);
            D_801F3674 = 1;
            return;
        }
    }
    for (i = 0; i < 8; i++)
        if (D_801F1039[i] == unit->squad_index)
            break;
    if (i != 8) {
        D_801F0DE0 = 9;
        D_801F36D0 = 45;
        D_801F3680 = 9;
        func_0015DF10(9);
        D_801F3674 = 1;
        D_801F0FE0 = 1;
        return;
    }

    func_800900C0(b040_icache_start, b040_icache_end - b040_icache_start);
    func_80090010(b040_dcache_start, b040_dcache_end - b040_dcache_start);
    func_8009DA50((u32)D_00165FC0, b040_dma_destination, (u32)D_00171EA0 - (u32)D_00165FC0);
    if (&b040_bss_start[0] != &b040_bss_end[0])
        func_80093380(b040_bss_start, b040_bss_end - b040_bss_start);
    /* KMC barrier: preserves mode store scheduling ahead of angle math. */
    do {
        D_801F0DE0 = 5;
    } while (0);
    /* Round a turn to the nearest eighth, then wrap direction 8 to 0. */
    D_801F365C = (s8)(s32)(unit->target_angle * 8.0f + 0.5f) % 8;
}

/* === Stage panels === */

/* Clear the unit selection and start the site overview in mode 1. */
void stage_map_cmd_start_site_overview(void)
{
    D_801F3658 = -1;
    func_800900C0(overlay_a_icache_text_start,
        (u32)overlay_a_icache_data_start - (u32)overlay_a_icache_text_start);
    func_80090010(overlay_a_dcache_data_start,
        (u32)overlay_a_dcache_bss_start - (u32)overlay_a_dcache_data_start);
    func_8009DA50((u32)overlay_a_dma_rom_start, overlay_a_dma_text_start,
        (u32)overlay_a_dma_rom_end - (u32)overlay_a_dma_rom_start);
    if (&overlay_a_bss_start[0] != &overlay_a_bss_end[0]) {
        func_80093380(overlay_a_bss_start,
            (u32)overlay_a_bss_end - (u32)overlay_a_bss_start);
    }
    func_802173B0(1);
}

/*
 * Load the options panel in state 0x20 without a selected unit and lock
 * the cursor. This overlay also supplies the two ordering panels.
 */
void stage_map_cmd_open_options_panel(void)
{
    func_800900C0(bc4c_icache_start,
        (u32)bc4c_icache_end - (u32)bc4c_icache_start);
    func_80090010(bc4c_dcache_start,
        (u32)bc4c_dcache_end - (u32)bc4c_dcache_start);
    func_8009DA50((u32)D_001A4C10, bc4c_dma_destination,
        (u32)D_001A9290 - (u32)D_001A4C10);
    if (&bc4c_bss_start[0] != &bc4c_bss_end[0]) {
        func_80093380(bc4c_bss_start,
            (u32)bc4c_bss_end - (u32)bc4c_bss_start);
    }
    D_801F0DE0 = 0x20;
    D_80219550 = 1;
    D_801F3658 = -1;
    D_801F365D |= 1;
}

/*
 * Ask to exit through branch 13. Stages 0x3F through 0x42 take priority
 * over the flag 0x11 query. Confirmation queues request 0x400 in the
 * reply handler. Cancel reopens state 3.
 */
void stage_map_cmd_prompt_stage_exit(void)
{
    D_801F0DE0 = 9;
    D_801F3680 = 13;
    if (stage_is_id_3f_to_42() != 0) {
        D_801F36D0 = 0x2F;
    } else if (D_80186210(0x11) != 0) {
        D_801F36D0 = 0x35;
    } else {
        D_801F36D0 = 0x23;
    }
    D_801F3674 = 2;
}

/* === Deployment eligibility and capacity === */

/*
 * Return 1 if every occupied squad in the five ID slots at member has
 * a living first character. Skip 0xFF. This test alone permits petrification.
 */
static __inline__ int members_available(u8 *member)
{
    int i;
    for (i = 0; i < 5; ++i)
        if (member[i] != 0xff && !func_0012DA10(g_map_unit_ptrs[member[i]]))
            return 0;
    return 1;
}

/*
 * Scan slots 0 through 29 twice. Return a sorted list ending in -1 or
 * null if no slot qualifies. Both passes must apply the same gates
 * because the first determines the allocation size.
 */
static s32 *func_0010CEC0(void)
{
    s32 count = 0, index = 0;
    /* These two passes independently scan the five-member rows. */
    u8 *fill_rows = (u8 *)D_801969BA;
    s32 *indices;
    MapUnit *unit;
    u32 flags;
    u8 *count_rows = (u8 *)D_801969BA;

    for (; index < 30; ++index) {
        unit = g_map_unit_ptrs[index];
        flags = unit->flags;
        /*
         * Inactive, player and wakeable. Legion entries also need squad
         * flag 2 and a living first character in every occupied squad.
         */
        if ((flags & 0x19) == 0x18) {
            if ((flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) && (!(D_801971F1[unit->squad_index][0] & 2) ||
                    !members_available(count_rows + func_0012E968(unit) * 11)))
                continue;
            if (stage_squad_all_living_members_petrified(index)) continue;
        } else {
            /*
             * Active, player and wakeable with 0x20 clear. Exclude a
             * follower only when it lacks the anchor bit.
             */
            if ((flags & 0x39) != 0x19 || stage_squad_all_living_members_petrified(index) || (unit->flags & 0xc0) == 0x40)
                continue;
        }
        /*
         * The squad check includes soldiers. Independently require the
         * first member to be a living character without status 0x04.
         */
        if (func_0012DA10(unit) && !func_0012DA9C(unit))
            ++count;
    }
    if (count != 0) {
        indices = resource_alloc((count + 1) * sizeof(*indices));
        count = 0;
        for (index = 0; index < 30; ++index) {
            unit = g_map_unit_ptrs[index];
            flags = unit->flags;
            if ((flags & 0x19) == 0x18) {
                if ((flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) && (!(D_801971F1[unit->squad_index][0] & 2) ||
                    !members_available(fill_rows + func_0012E968(unit) * 11)))
                    continue;
                if (stage_squad_all_living_members_petrified(index)) continue;
            } else {
                if ((flags & 0x39) != 0x19 || stage_squad_all_living_members_petrified(index) || (unit->flags & 0xc0) == 0x40)
                    continue;
            }
            if (func_0012DA10(unit) && !func_0012DA9C(unit))
                indices[count++] = index;
        }
        indices[count] = -1;
        /* Mode zero can add a missing anchor before ordering the list. */
        return stage_map_expand_and_sort_unit_list(indices, 0);
    }
    return 0;
}

/* Return the player deployment limit used by the free slot query. */
static __inline__ s16 unit_limit(void)
{
    /* Both paths return ten. The short return preserves KMC's result copy. */
    if (func_801DD244()) {
        return 10;
    }
    return 10;
}

/*
 * Return max(0, 10 minus deployed squads). Count squads below 30 with
 * all of 0x31 set, including individual legion members. The scan also
 * calls cleanup for entries with neither the active nor wakeable bit.
 */
s32 stage_map_count_free_deployment_slots(void)
{
    s32 index;
    s32 count = 0;
    s32 limit;
    /* The retail frame reserves 16 additional bytes without reading them. */
    u8 frame_padding[16];

    for (index = 0; index < g_map_unit_active_count; index++) {
        MapUnit *unit = g_map_unit_ptrs[index];
        if ((unit->flags & MAP_UNIT_FLAG_ACTIVE) && unit->squad_index < SQUAD_RECORD_COUNT) {
            if ((unit->flags & 0x30) == 0x30) {
                count++;
            }
        }
        if (!(unit->flags & 0x11)) {
            func_801F69FC((struct RuntimeUnit *)unit);
        }
    }
    limit = unit_limit();
    if (count >= limit) {
        return 0;
    }
    return limit - count;
}

/*
 * Open state 12 if there is a candidate and at least one free slot.
 * Message 8 means no candidates. Message 9 means a list exists but the
 * deployment limit has been reached. A legion must still fit in full
 * when stage_map_handle_deployment_selection checks the reply.
 */
void stage_map_open_deployment_list(void)
{
    s32 *list = func_0010CEC0();
    s32 i, count, remaining, limit;
    if (list) {
        count = 0;
        for (i = 0; i < g_map_unit_active_count; ++i) {
            MapUnit *unit = g_map_unit_ptrs[i];
            if ((unit->flags & MAP_UNIT_FLAG_ACTIVE) && unit->squad_index < SQUAD_RECORD_COUNT)
                count += (unit->flags & 0x30) == 0x30;
            if (!(unit->flags & 0x11))
                func_00147BDC(unit);
        }

        /*
         * Change this limit together with unit_limit and the reply's
         * used count (10 minus available). The kind 2 capacity check in
         * eset_resolve_section2_gate uses a separate count and limit of 15.
         */
        /* Both retail paths use the same capacity after querying the mode. */
        if (func_801DD244()) limit = 10;
        else limit = 10;
        remaining = 0;
        if (count < limit) remaining = limit - count;
        if (remaining) {
            D_801F0DE0 = 12;
            D_801F3658 = -1;
            /*
             * The reply handler releases this list. A capacity refusal
             * below frees it immediately.
             */
            D_801F39A8 = list;
            stage_map_clear_all_unit_paths();
            stage_map_open_ordered_selection_list(0, D_801F39A8, D_801F0E00);
        } else {
            D_801F0DE0 = 9;
            D_801F3680 = -1;
            D_801F36D0 = 9;
            func_0015DF10(9);
            D_801F3674 = 1;
            resource_free(list);
        }
    } else {
        D_801F0DE0 = 9;
        D_801F3680 = -1;
        D_801F36D0 = 8;
        func_0015DF10(9);
        D_801F3674 = 1;
    }
}
