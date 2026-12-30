#include "rebuild/shiftable_wave_a.h"
#include "engine/day_night_transforms.h"
#include "engine/project.h"
#include "engine/tool_settings.h"

namespace lordly {
namespace {

void addTransform(ShiftableComposer &composer, const QString &sourceId, const QString &unitPath,
                  const QString &symbol, QVector<ShiftableAnchoredEdit> edits) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.symbol = symbol;
    c.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
    c.kind = ShiftableSourceContribution::Kind::AnchoredTransform;
    c.transforms = std::move(edits);
    composer.add(std::move(c));
}

void addBodyReplace(ShiftableComposer &composer, const QString &sourceId, const QString &unitPath,
                    const QString &symbol, QByteArray body, bool allowClobber = false) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.symbol = symbol;
    c.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
    c.kind = ShiftableSourceContribution::Kind::BodyReplace;
    c.replacement = std::move(body);
    c.allowClobberLowerLayers = allowClobber;
    composer.add(std::move(c));
}

QByteArray poolSoldierDecls() {
    return "extern int lc_enemy_is_soldier(unsigned int handle);\n"
           "static int lc_pool_soldier(int scenario, unsigned int member) {\n"
           "    return scenario ? lc_enemy_is_soldier(member) : member >= 100U;\n"
           "}\n";
}

QByteArray memberSoldierDecls() {
    return "extern int lc_member_is_soldier(unsigned int source, unsigned int handle);\n"
           "extern int lc_enemy_is_soldier(unsigned int handle);\n";
}

} // namespace

void composeWaveAPhase4(const Project &project, ShiftableComposer &composer,
                        ShiftableManifest &manifest, const BuiltinShiftableOptions &options) {
    if (project.rom().revision() != 0 || !options.expandedArmies)
        return;

    manifest.armyCapacity = true;
    const auto tools = project.tools() ? *project.tools() : ToolSettings::load(project.rom());
    const auto &bf = tools.bugfixes();
    const bool bf116 = bf.isEnabled("roster_slot99_and_95_99_off_by_one");
    const bool bf211 = bf.isEnabled("wild_monster_talk_table_and_target_fixes");
    const bool bf222 = bf.isEnabled("camp_legion_and_terrain_fixes");
    const bool bf510 = bf.isEnabled("defensive_bounds_and_type_guards");

    // -------------------------------------------------------------------------
    // 1. slab:cold-boot-loader-00040e80 (5 units)
    // -------------------------------------------------------------------------

    // 1a. event_flags_and_army_rules.c: army_clear_scenario_records (0x45f30)
    {
        const QString u = "src/engine/event_flags_and_army_rules.c";
        addTransform(composer, "builtin:capacity:clear_army_decl", u, {},
                     {{"void army_clear_scenario_records(void)",
                       "extern void lc_enemy_reset_army(void);\n"
                       "void army_clear_scenario_records(void)"}});
        addBodyReplace(composer, "builtin:capacity:clear_army", u, "army_clear_scenario_records",
                       "{\n    lc_enemy_reset_army();\n}\n");
    }

    // 1b. inventory_and_roster.c: character_delete_record (0x4196c)
    //     (character_assign_name 0x41c20 is already composed with expandedArmies in Phase 3C.)
    {
        const QString u = "src/engine/inventory_and_roster.c";
        addTransform(composer, "builtin:capacity:delete_char_decl", u, {},
                     {{"void character_delete_record(",
                       "extern void lc_capacity_delete_enemy(unsigned int member);\n"
                       "void character_delete_record("}});
        addTransform(composer, "builtin:capacity:delete_char", u, "character_delete_record",
                     {{"character = &g_scenario_character_records[member_index];",
                       "lc_capacity_delete_enemy(member_index);\n        return;"}});
    }

    // 1c. panel_text_input_and_motion.c: panel_expand_text_substitutions (0x55b28)
    {
        const QString u = "src/engine/panel_text_input_and_motion.c";
        addTransform(composer, "builtin:capacity:panel_subst_decl", u, {},
                     {{"static TextBanks D_80190E4C = {{",
                       poolSoldierDecls() + "static TextBanks D_80190E4C = {{"}});
        addTransform(composer, "builtin:capacity:panel_subst", u,
                     "panel_expand_text_substitutions",
                     {{"selected_index < 100", "!lc_pool_soldier(pool, selected_index)"}});
    }

    // 1d. mission_suspend_payload.c: SuspendPayload + 0x5b008 + 0x5b864
    {
        const QString u = "src/engine/mission_suspend_payload.c";
        addTransform(
            composer, "builtin:capacity:suspend_types", u, {},
            {{"    u16 header[20];\n    SuspendUnitRecord records[50];",
              "    u16 header[32];\n    SuspendUnitRecord records[61];"},
             {"extern MapUnit suspend_records_801910F0[50];",
              "extern MapUnit suspend_records_801910F0[61];"},
             {"extern u16 D_801936B8[20];",
              "extern u16 D_801936B8[31];"}});
        addTransform(
            composer, "builtin:capacity:suspend_load", u, "mission_suspend_restore_payload",
            {{"    D_801951A8 = 50;", "    D_801951A8 = 61;"},
             {"    for (i = 0; i < 20; ++i) {", "    for (i = 0; i < 31; ++i) {"},
             {"    for (i = 0; i < 50; ++i) {", "    for (i = 0; i < 61; ++i) {"}});
        addTransform(
            composer, "builtin:capacity:suspend_save", u, "func_0005b864",
            {{"    for (i = 0; i < 20; ++i)", "    for (i = 0; i < 31; ++i)"},
             {"    for (i = 0; i < 50; ++i) {", "    for (i = 0; i < 61; ++i) {"}});
    }

    // 1e. save_roster_and_probe_bits.c: D_80187444[14..15] normal-save scenario soldier slots
    //     (D_80187444[1] g_squad_records & [8] g_army_squad_order rebind automatically.)
    {
        const QString u = "src/engine/save_roster_and_probe_bits.c";
        addTransform(
            composer, "builtin:capacity:save_descriptor", u, {},
            {{"extern u16 D_801953F4[];",
              "extern u16 D_801953F4[];\n"
              "extern u16 lc_enemy_soldier_hp[];\n"
              "extern u8 lc_enemy_soldier_state[];"},
             {"{ (u8 *)&D_801953F4, 0x02, s_fields_scenario_hp, 120 },",
              "{ (u8 *)&lc_enemy_soldier_hp[100], 0x02, s_fields_scenario_hp, 120 },"},
             {"{ (u8 *)&g_func_001957D0_special_slot_state, 0x01, s_fields_scenario_status, 120 },",
              "{ (u8 *)&lc_enemy_soldier_state[100], 0x01, s_fields_scenario_status, 120 },"}});
    }

    // -------------------------------------------------------------------------
    // 2. slab:cold-boot-loader-00079730 (1 unit)
    // -------------------------------------------------------------------------
    {
        const QString u = "src/lib/loader_00079730/world_map_formation_and_font.c";
        addTransform(composer, "builtin:capacity:world_formation_decl", u, {},
                     {{"void world_map_build_formation_masks(",
                       poolSoldierDecls() + "void world_map_build_formation_masks("}});
        addTransform(composer, "builtin:capacity:world_formation_masks", u,
                     "world_map_build_formation_masks",
                     {{"member_index >= 100",
                       "lc_pool_soldier(display->source_record->flags & 0x80, member_index)"}});
        addTransform(composer, "builtin:capacity:world_formation_draw", u,
                     "world_map_draw_formation_preview",
                     {{"member_id >= 100", "lc_pool_soldier(D_801A8228, member_id)"}});
    }

    // -------------------------------------------------------------------------
    // 3. slab:loader-dma-00087200 (2 units)
    // -------------------------------------------------------------------------
    {
        const QString u = "src/ui/dma_00087200/army_org_roster_rows_and_panel_widgets.c";
        addTransform(composer, "builtin:capacity:army_org_totals_decl", u, {},
                     {{"void army_org_draw_member_stat_totals(",
                       poolSoldierDecls() + "void army_org_draw_member_stat_totals("}});
        addTransform(composer, "builtin:capacity:army_org_totals", u,
                     "army_org_draw_member_stat_totals",
                     {{"original_index < 100", "!lc_pool_soldier(table_mode, original_index)"}});
    }
    {
        const QString u = "src/ui/dma_00087200/army_org_equipment_stat_previews.c";
        addTransform(composer, "builtin:capacity:army_org_previews_decl", u, {},
                     {{"void army_org_get_character_class_ids(",
                       poolSoldierDecls() + "void army_org_get_character_class_ids("}});
        addTransform(
            composer, "builtin:capacity:army_org_previews", u, {},
            {{"(u8)character_index < CHARACTER_TABLE_CAPACITY",
              "!lc_pool_soldier((u8)table_mode, (u8)character_index)", true},
             {"original_index < CHARACTER_TABLE_CAPACITY",
              "!lc_pool_soldier((u8)table_mode, (u8)original_index)", true},
             {"character_index < CHARACTER_TABLE_CAPACITY",
              "!lc_pool_soldier((u8)table_mode, (u8)character_index)", true}});
    }

    // -------------------------------------------------------------------------
    // 4. ovl_07 (12 units)
    // -------------------------------------------------------------------------

    // 4a. stage_map_initialize_and_resume.c: 0x101ddc bound + D_8019367C drops_source_index
    {
        const QString u = "src/lib/stage_map_initialize_and_resume.c";
        addTransform(
            composer, "builtin:capacity:stage_init_drops_decl", u, {},
            {{"extern u16 D_8019367C[];",
              "extern u16 D_8019367C[];\nextern u16 lc_capacity_drops_index[];"}});
        addTransform(
            composer, "builtin:capacity:stage_init_and_drops", u, "func_00101DDC",
            {{"    for (index = 0; index < 50; ++index) {\n"
              "        if (D_801971F1[index][0] & 1)",
              "    for (index = 0; index < 61; ++index) {\n"
              "        if (D_801971F1[index][0] & 1)"},
             {"D_8019367C[source_index]", "lc_capacity_drops_index[source_index]", true}});
    }

    // 4b. stage_map_dispatch_unit_updates.c: D_8019367C drops_source_index (+ BF 3.6 Sleipnir 50->61 lift)
    {
        const QString u = "src/lib/stage_map_dispatch_unit_updates.c";
        addTransform(
            composer, "builtin:capacity:dispatch_drops_decl", u, {},
            {{"extern u8 D_8019367C[];",
              "extern u8 D_8019367C[];\nextern u16 lc_capacity_drops_index[];"}});
        QVector<ShiftableAnchoredEdit> dispatchEdits{
            {"((s16 *)D_8019367C)[unitIdx]", "((s16 *)lc_capacity_drops_index)[unitIdx]"}};
        if (bf.isEnabled("allow_sleipnir_on_any_legion_squad")) {
            dispatchEdits.append(ShiftableAnchoredEdit{
                "if (memberUnitId < 50 && mainUnits[memberUnitId] != 0 &&",
                "if (memberUnitId < 61 && mainUnits[memberUnitId] != 0 &&"});
        }
        addTransform(
            composer, "builtin:capacity:dispatch_drops", u, "func_00105CC0",
            std::move(dispatchEdits));
    }

    // 4c. stage_map_cursor_hits_contacts_and_event_checks.c: 6 bounds functions
    {
        const QString u = "src/lib/stage_map_cursor_hits_contacts_and_event_checks.c";
        addTransform(
            composer, "builtin:capacity:cursor_hits_0x108c1c", u, "func_00108C1C",
            {{"members = resource_alloc(0xCC);", "members = resource_alloc(0xF8);"},
             {"for (index = 30; index < 50; index++) {",
              "for (index = 30; index < 61; index++) {"}});
        addTransform(
            composer, "builtin:capacity:cursor_hits_0x1094bc", u, "func_001094BC",
            {{"for (; scan_index < 50; scan_index++, other_cursor++) {",
              "for (; scan_index < 61; scan_index++, other_cursor++) {", true}});
        addTransform(
            composer, "builtin:capacity:cursor_hits_0x109a48", u, "func_00109A48",
            {{"for (; scan_index < 50; scan_index++, slot++) {",
              "for (; scan_index < 61; scan_index++, slot++) {"}});
        addTransform(
            composer, "builtin:capacity:cursor_hits_0x109c04", u, "func_00109C04",
            {{"} while (index < 50);", "} while (index < 61);"}});
        addTransform(
            composer, "builtin:capacity:cursor_hits_0x10a128", u, "func_0010A128",
            {{"s32 members[51];", "s32 members[62];"},
             {"initial_index = 50;", "initial_index = 61;", true},
             {"for (owner = 0; owner < 50; owner++) {",
              "for (owner = 0; owner < 61; owner++) {"},
             {"if (owner >= 50) other->field_78 &= ~0x10;",
              "if (owner >= 61) other->field_78 &= ~0x10;"}});
        addTransform(
            composer, "builtin:capacity:cursor_hits_0x10adb8", u, "func_0010ADB8",
            {{"if (index >= 50) break;", "if (index >= 61) break;"},
             {"if (D_801E8680 > 50) {", "if (D_801E8680 >= 63) {"}});
    }

    // 4d. stage_map_camera_actions.c: 0x10ddb4 cleanup loop
    {
        const QString u = "src/overlays/descriptor_07/stage_map_camera_actions.c";
        addTransform(
            composer, "builtin:capacity:camera_cleanup_bound", u, "func_0010DDB4",
            {{"} while (cleanup_unit_index < 0x32);", "} while (cleanup_unit_index < 61);"}});
    }

    // 4e. stage_map_minimap_draw.c: 0x115440 unit dot loop
    {
        const QString u = "src/overlays/descriptor_07/stage_map_minimap_draw.c";
        addTransform(
            composer, "builtin:capacity:minimap_unit_bound", u, "func_00115440",
            {{"for (index = 0; index < 50; index++) {",
              "for (index = 0; index < 61; index++) {"}});
    }

    // 4f. stage_map_requests_and_battle_clashes.c: 0x1172b0, 0x118d0c, 0x1191cc, 0x119454
    {
        const QString u = "src/overlays/descriptor_07/stage_map_requests_and_battle_clashes.c";
        addTransform(
            composer, "builtin:capacity:clashes_decls", u, {},
            {{"extern void stage_site_penalize_chaos_frame(s32);",
              "extern void stage_site_penalize_chaos_frame(s32);\n" +
                  memberSoldierDecls() +
                  "extern unsigned short lc_enemy_soldier_hp[];\n"
                  "extern void lc_capacity_release_detached(unsigned int source, unsigned int member);"}});
        addTransform(
            composer, "builtin:capacity:clashes_requests_bounds", u,
            "stage_map_dispatch_pending_unit_requests",
            {{"for (nearby_index = 30; nearby_index < 50; nearby_index++) {",
              "for (nearby_index = 30; nearby_index < 61; nearby_index++) {"},
             {"if (nearby_index != 50) {", "if (nearby_index != 61) {"},
             {"for (other_index = 30; other_index < 50; other_index++) {",
              "for (other_index = 30; other_index < 61; other_index++) {"},
             {"if (other_index != 50) {", "if (other_index != 61) {"},
             {"for (unit_index = 30; unit_index < 50; unit_index++) {",
              "for (unit_index = 30; unit_index < 61; unit_index++) {"}});
        addTransform(
            composer, "builtin:capacity:clashes_0x118d0c_bounds", u,
            "map_unit_clear_opposing_pursuit_and_event_slot",
            {{"limit = 50;", "limit = 61;", true}});
        {
            QVector<ShiftableAnchoredEdit> edits;
            edits.append(ShiftableAnchoredEdit{
                "            if (member >= 100) {\n"
                "                BattleSoldierPool *table = &g_player_soldier_pool;\n"
                "                u32 scaled_member;\n"
                "                if (D_801971F1[source_offset] & 0x80)\n"
                "                    table = &g_scenario_soldier_pool;\n"
                "                /* Retain a named scale for the native add operand order. */\n"
                "                scaled_member = member * 2;\n"
                "                /*\n"
                "                 * Pool HP starts at +4. The offset 2 * member - 0xC4 is 4 + 2 * (member\n"
                "                 * - 100).\n"
                "                 */\n"
                "                if (*(u16 *)((u32)table + scaled_member - 0xC4) == 0) {\n"
                "                    *cursor = 0;",
                "            if (lc_member_is_soldier(source_index, member)) {\n"
                "                if (!(source_index < 30 ? g_player_soldier_pool.hp[member - 100]\n"
                "                                        : lc_enemy_soldier_hp[member])) {\n"
                "                    *cursor = 0;\n"
                "                    lc_capacity_release_detached(source_index, member);"});
            edits.append(ShiftableAnchoredEdit{
                "*other >= 100", "lc_member_is_soldier(source_index, *other)"});
            if (bf510) {
                edits.append(ShiftableAnchoredEdit{
                    "members[0] >= 100", "lc_member_is_soldier(source_index, members[0])"});
            }
            addTransform(composer, "builtin:capacity:clashes_0x1191cc", u, "func_001191CC",
                         std::move(edits));
        }
        addTransform(composer, "builtin:capacity:clashes_0x119454", u, "func_00119454",
                     {{"member < 100", "!lc_enemy_is_soldier(member)"}});
    }

    // 4g. stage_map_selection_and_event_handlers.c: tile 0x17 bound + D_801F0D54 Trap B
    {
        const QString u = "src/overlays/descriptor_07/stage_map_selection_and_event_handlers.c";
        addTransform(
            composer, "builtin:capacity:tile17_unit_limit", u,
            "stage_map_shift_units_on_tile_0x17",
            {{"    for (i = 0; i < 50; i++) {", "    for (i = 0; i < 61; i++) {"}});
        addTransform(
            composer, "builtin:capacity:stage13_slot41_trap_b", u, {},
            {{"!(*D_801F0D54 & 0x10)", "!(*(u32 *)g_map_unit_ptrs[41] & 0x10)"}});
    }

    // 4h. eset_unit_orders_and_supplies.c: 0x123458, 0x1237f0, 0x123e38, 0x124018, 0x124328
    {
        const QString u = "src/overlays/descriptor_07/eset_unit_orders_and_supplies.c";
        addTransform(
            composer, "builtin:capacity:eset_decls", u, {},
            {{"#include \"game/unit_record_lookup.h\"",
              "#include \"game/unit_record_lookup.h\"\n"
              "extern int lc_enemy_is_soldier(unsigned int handle);\n"
              "extern unsigned short lc_enemy_soldier_max_hp;"}});
        addTransform(
            composer, "builtin:capacity:eset_sec3", u, "eset_evaluate_section3_condition",
            {{"if (member_index >= 100) goto next_member;",
              "if (lc_enemy_is_soldier(member_index)) goto next_member;"}});
        addTransform(
            composer, "builtin:capacity:eset_sec2_gate", u, "eset_resolve_section2_gate",
            {{"if (D_801F0FDE < 15) {", "if (D_801F0FDE < 30) {", true},
             {"s32 available = 15 - D_801F0FDE;", "s32 available = 30 - D_801F0FDE;"},
             {"return fallback & -(D_801F0FDE < 15);",
              "return fallback & -(D_801F0FDE < 30);"}});
        addTransform(
            composer, "builtin:capacity:eset_cure_petrify", u, "func_00123E38",
            {{"if (member < 100) {", "if (!lc_enemy_is_soldier(member)) {", true}});
        addTransform(
            composer, "builtin:capacity:eset_heal", u, "func_00124018",
            {{"if (member < 100) {", "if (!lc_enemy_is_soldier(member)) {", true},
             {"D_8019532C[99]", "lc_enemy_soldier_max_hp"}});
        addTransform(
            composer, "builtin:capacity:eset_fatigue_item", u, "func_00124328",
            {{"if (member < 100) {", "if (!lc_enemy_is_soldier(member)) {", true}});
    }

    // 4i. squad_supply_end.c: func_00124520 + func_00124B98
    {
        const QString u = "src/lib/squad_supply_end.c";
        addTransform(composer, "builtin:capacity:supply_decl", u, {},
                     {{"#include \"game/unit_record_lookup.h\"",
                       "#include \"game/unit_record_lookup.h\"\n" + memberSoldierDecls()}});
        addTransform(composer, "builtin:capacity:supply_0x124520", u, "func_00124520",
                     {{"if (member >= 100)",
                       "if (lc_member_is_soldier(((const u8 *)unit)[4], member))"}});
        addTransform(composer, "builtin:capacity:supply_0x124b98", u, "func_00124B98",
                     {{"below_limit = member < 100;",
                       "below_limit = !lc_member_is_soldier(UNIT(u8, 4), member);"}});
    }

    // 4j. map_unit_lifecycle.c: MapUnitPoolCopy[61], 0x128e80, 0x129068, 0x12967c,
    //     0x129978, 0x12a050, 0x12a1a0, 0x12a828, 0x12a958
    {
        const QString u = "src/overlays/descriptor_07/map_unit_lifecycle.c";
        addTransform(
            composer, "builtin:capacity:lifecycle_decls", u, {},
            {{"typedef struct { MapUnit units[50]; } MapUnitPoolCopy;",
              "typedef struct { MapUnit units[61]; } MapUnitPoolCopy;\n" +
                  memberSoldierDecls() +
                  "extern unsigned char lc_enemy_types[];\n"
                  "extern void lc_enemy_release(unsigned int handle);\n"
                  "extern void lc_enemy_clear_members(void);"},
             {"extern MapUnit suspend_records_801910F0[50];",
              "extern MapUnit suspend_records_801910F0[61];"}});
        addTransform(
            composer, "builtin:capacity:lifecycle_exclusions", u,
            "stage_rebuild_character_recovery_exclusions",
            {{"bzero(D_801F0BD8, 200);", "bzero(D_801F0BD8, 356);"},
             {"    for (character_index = 1; character_index < 100; character_index++) {\n"
              "        if (g_scenario_character_records[character_index].secondary_class_id == 0)",
              "    for (character_index = 1; character_index < 256; character_index++) {\n"
              "        if (lc_enemy_types[character_index] != 1)"},
             {"for (source_index = 0; source_index < 50; source_index++) {",
              "for (source_index = 0; source_index < 61; source_index++) {"},
             {"if (member_index != 0 && (member_index = g_squad_records[source_index].members[member_slot]) < 100)\n"
              "                        (*(u8 *)((unsigned int)&D_801F0C3C + member_index)) |= 1;",
              "if (member_index != 0 && !lc_enemy_is_soldier(member_index))\n"
              "                        (*(u8 *)((unsigned int)&D_801F0C3C + member_index)) |= 1;"}});
        addTransform(
            composer, "builtin:capacity:lifecycle_move_type", u, "stage_squad_get_movement_type",
            {{"} else if (member_or_class_id >= 100) {",
              "} else if (lc_member_is_soldier(source_record[0] - 1, member_or_class_id)) {"}});
        addTransform(
            composer, "builtin:capacity:lifecycle_init_unit", u, "map_unit_init_from_squad",
            {{"if (member_index >= 100) {",
              "if (lc_member_is_soldier(squad_source_index, member_index)) {"}});
        addTransform(
            composer, "builtin:capacity:lifecycle_select_records", u, {},
            {{"    SquadRecord *metadata = g_squad_records;\n"
              "    for (; index < 50; ++index) {",
              "    SquadRecord *metadata = g_squad_records;\n"
              "    for (; index < 61; ++index) {"}});
        addTransform(
            composer, "builtin:capacity:lifecycle_init_restore", u,
            "stage_init_or_restore_map_units",
            {{"for (index = 0; index < 50; ++index)", "for (index = 0; index < 61; ++index)"},
             {"} while (index < 50);", "} while (index < 61);"},
             {"for (; index < 50; ++index) {", "for (; index < 61; ++index) {"}});
        addTransform(
            composer, "builtin:capacity:lifecycle_stage_exit", u,
            "stage_cleanup_runtime_units_and_enemies",
            {{"    index = 1;\n"
              "    /* An integer base preserves the shared address before both byte offsets.\n"
              "       Pointer CSE instead folds the base into a cursor and drops a retail instruction. */\n"
              "    /* The character cursor starts at slot 1 and the flag cursor at its +0x33 status byte. */\n"
              "    address = (u32)g_scenario_character_records;\n"
              "    status_flags = (u8 *)(address + 0x67);\n"
              "    character_bytes = (u8 *)(address + 0x34);\n"
              "    for (; index < 99; index++) {\n"
              "        bzero(character_bytes, 0x34);\n"
              "        character_bytes += 0x34;\n"
              "        /* Keep the flag publication after the clear call, as in the ROM. */\n"
              "        *status_flags &= 0x7F;\n"
              "        status_flags += 0x34;\n"
              "    }\n"
              "\n"
              "    /* D_801953F4 starts at the first soldier HP entry, indexed here from zero. */\n"
              "    for (index = 119; index >= 0; index--) {\n"
              "        D_801953F4[index] = 0;\n"
              "    }",
              "    lc_enemy_clear_members();"},
             {"for (; index < 50; index++) {", "for (; index < 61; index++) {"}});
        addTransform(
            composer, "builtin:capacity:lifecycle_post_stage_player", u,
            "stage_cleanup_post_stage_player_army",
            {{"for (index = 0; index < 50; index++) SQUADS[index].flags &= ~4;",
              "for (index = 0; index < 61; index++) SQUADS[index].flags &= ~4;"}});
        addTransform(
            composer, "builtin:capacity:lifecycle_clear_squad", u, "stage_clear_scenario_squad",
            {{"                /* Soldiers have separate HP and status arrays indexed by ID. */\n"
              "                if (member_index >= 100) {\n"
              "                    D_8019532C[member_index] = 0;\n"
              "                    D_80195480[member_index] = 0;\n"
              "                } else {\n"
              "                    bzero(&g_scenario_character_records[member_index], 52);\n"
              "                }",
              "                lc_enemy_release(member_index);"}});
        addTransform(
            composer, "builtin:capacity:lifecycle_defeat_cleanup", u, "map_unit_defeat_and_cleanup",
            {{"if (value >= 100) {",
              "if (lc_member_is_soldier(((MapUnit *)unit)->squad_index, value)) {"}});
    }

    // 4k. map_unit_queries_and_legion_support.c: 0x12da10, 0x12da9c, 0x12e7e8, 0x12e950, 0x12ecdc, 0x12f010
    {
        const QString u = "src/overlays/descriptor_07/map_unit_queries_and_legion_support.c";
        addTransform(composer, "builtin:capacity:queries_decl", u, {},
                     {{"s32 func_0012DA10(", memberSoldierDecls() + "s32 func_0012DA10("}});
        addTransform(composer, "builtin:capacity:queries_0x12da10", u, "func_0012DA10",
                     {{"member_index >= 100", "lc_member_is_soldier(source_index, member_index)"}});
        addTransform(composer, "builtin:capacity:queries_0x12da9c", u, "func_0012DA9C",
                     {{"member_index >= 100", "lc_member_is_soldier(source_index, member_index)"}});
        addTransform(composer, "builtin:capacity:queries_0x12e7e8", u,
                     "map_unit_get_squad_leader_or_first_member",
                     {{"if (member_index >= 100) {",
                       "if (lc_member_is_soldier(unit->source_index, member_index)) {"}});
        addTransform(composer, "builtin:capacity:queries_0x12e950", u,
                     "map_unit_index_below_limit_or_minus_one",
                     {{"if (index >= 0x32) {", "if (index >= 61) {"}});
        addTransform(composer, "builtin:capacity:queries_0x12ecdc", u,
                     "stage_squad_has_living_member",
                     {{"if (member_index >= 100) {",
                       "if (lc_member_is_soldier(squad_source_index, member_index)) {", true}});
        addTransform(composer, "builtin:capacity:queries_0x12f010", u,
                     "stage_squad_all_living_members_petrified",
                     {{"if (member_index >= 100) {",
                       "if (lc_member_is_soldier(squad_source_index, member_index)) {"}});
    }

    // 4l. stage_unit_and_site_services.c: 0x12f530, 0x12f8c0, 0x12fe58, 0x1305b4, 0x131050, 0x13109c, 0x1314d0
    {
        const QString u = "src/overlays/descriptor_07/stage_unit_and_site_services.c";
        addTransform(
            composer, "builtin:capacity:services_decl", u, {},
            {{"static inline s32 first_record_present(",
              memberSoldierDecls() +
                  "extern unsigned char lc_enemy_types[];\n"
                  "static inline s32 first_record_present("}});
        addTransform(
            composer, "builtin:capacity:services_inline_helpers", u, {},
            {{"    s32 member = D_801971F2[source_index][0];\n"
              "    if ((member == 0) | (member >= 100)) {",
              "    s32 member = D_801971F2[source_index][0];\n"
              "    if ((member == 0) | (lc_member_is_soldier(source_index, member))) {"},
             {"    s32 member = D_801971F2[source_index][0];\n"
              "    s32 flags;\n"
              "    if ((member == 0) | (member >= 100)) {",
              "    s32 member = D_801971F2[source_index][0];\n"
              "    s32 flags;\n"
              "    if ((member == 0) | (lc_member_is_soldier(source_index, member))) {"},
             {"    s32 value = D_801971F2[source_index][0];\n"
              "    s32 result = 0;\n"
              "    if ((value == 0) | (value >= 100))",
              "    s32 value = D_801971F2[source_index][0];\n"
              "    s32 result = 0;\n"
              "    if ((value == 0) | (lc_member_is_soldier(source_index, value)))"},
             {"    s32 value = g_squad_records[source_index].members[0];\n"
              "    s32 result = 0;\n"
              "    if ((value == 0) | (value >= 100))",
              "    s32 value = g_squad_records[source_index].members[0];\n"
              "    s32 result = 0;\n"
              "    if ((value == 0) | (lc_member_is_soldier(source_index, value)))"},
             {"    s32 value = D_801971F2[id][0];\n"
              "    s32 result = 0;\n"
              "    if ((value == 0) | (value >= 100))",
              "    s32 value = D_801971F2[id][0];\n"
              "    s32 result = 0;\n"
              "    if ((value == 0) | (lc_member_is_soldier(id, value)))", true}});
        {
            QVector<ShiftableAnchoredEdit> edits;
            edits.append(ShiftableAnchoredEdit{
                "high_members += member_id >= 100;",
                "high_members += lc_member_is_soldier(unit->source_index, member_id);"});
            if (bf510) {
                edits.append(ShiftableAnchoredEdit{
                    "member_base[0] >= 100",
                    "lc_member_is_soldier(unit->source_index, member_base[0])"});
            }
            addTransform(composer, "builtin:capacity:services_trim_legion", u,
                         "map_unit_trim_legion_to_soldier_capacity", std::move(edits));
        }
        // Only patch retail stage_update_day_night_class_forms when custom Day/Night rules
        // are not already replacing it with an expandedArmies-aware BodyReplace in Phase 2B.
        if (!project.dayNightTransforms().modified()) {
            addTransform(
                composer, "builtin:capacity:services_day_night", u,
                "stage_update_day_night_class_forms",
                {{"for (entry = 1; entry < 100; ++entry) {",
                  "for (entry = 1; entry < 256; ++entry) {\n"
                  "        if (lc_enemy_types[entry] != 1) continue;"},
                 {"for (; index < 50; ++index) {", "for (; index < 61; ++index) {"},
                 {"if (index == 50)", "if (index == 61)"}});
        }
        addTransform(composer, "builtin:capacity:services_clear_paths", u,
                     "stage_map_clear_all_unit_paths",
                     {{"for (i = 0; i < 50; i++) {", "for (i = 0; i < 61; i++) {"}});
        addTransform(composer, "builtin:capacity:services_0x13109c", u,
                     "stage_site_dispatch_with_owner_faction",
                     {{"} while (index < 50);", "} while (index < 61);"}});
        addTransform(composer, "builtin:capacity:services_has_equip", u,
                     "map_unit_squad_has_equipment",
                     {{"if (k >= 100 || k == 0) {",
                       "if (lc_member_is_soldier(sq, k) || k == 0) {"}});
    }

    // 4m. stage_unit_fatigue_and_recovery.c: 0x132d30, 0x133028, 0x133234, 0x133a8c, 0x133be0
    {
        const QString u = "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c";
        addTransform(
            composer, "builtin:capacity:fatigue_decls", u, {},
            {{"extern void stage_map_clear_all_unit_paths(void);",
              "extern void stage_map_clear_all_unit_paths(void);\n"
              "extern int lc_member_is_soldier(unsigned int source, unsigned int handle);\n"
              "extern unsigned char lc_capacity_availability[];\n"
              "extern unsigned char lc_enemy_types[];\n"
              "extern unsigned short lc_enemy_soldier_max_hp;"}});
        addTransform(
            composer, "builtin:capacity:fatigue_at_least_10", u,
            "stage_unit_has_fatigue_at_least_10",
            {{"if (id < 100) {",
              "if (!lc_member_is_soldier(unit->squad_index, id)) {", true}});
        addTransform(
            composer, "builtin:capacity:fatigue_below_90", u, "stage_unit_fatigue_below_90",
            {{"if (id < 100) {",
              "if (!lc_member_is_soldier(unit->squad_index, id)) {", true}});
        addTransform(
            composer, "builtin:capacity:fatigue_update_sweep", u,
            "stage_update_units_fatigue_and_recovery",
            {{"if (i >= 200) {", "if (i >= 356) {"},
             {"if (D_801F0C3C[i - 100] == 0) {",
              "if (!lc_capacity_availability[i] && (i < 100 || lc_enemy_types[i - 100] == 1)) {"},
             {"if (D_801EB2E0 >= 200) {", "if (D_801EB2E0 >= 356) {"}});
        if (bf222) {
            addTransform(
                composer, "builtin:capacity:fatigue_apply_state_legion", u,
                "stage_unit_apply_fatigue_state",
                {{"if (id != 0 && id < 100) {",
                  "if (id != 0 && !lc_member_is_soldier(sq, id)) {"}});
        }
        addTransform(
            composer, "builtin:capacity:fatigue_increment", u, "stage_unit_increment_fatigue",
            {{"if (id < 100) {",
              "if (!lc_member_is_soldier(((MapUnit *)u)->squad_index, id)) {"}});
        addTransform(
            composer, "builtin:capacity:fatigue_recover", u, "stage_unit_recover_fatigue_and_hp",
            {{"if (c >= 100) {",
              "if (lc_member_is_soldier(((MapUnit *)u)->squad_index, c)) {"},
             {"cap = &D_8019532C[99];", "cap = &lc_enemy_soldier_max_hp;"}});
    }

    // 4n. stage_map_squad_display.c: 0x135ee4, 0x136c38
    {
        const QString u = "src/overlays/descriptor_07/stage_map_squad_display.c";
        addTransform(composer, "builtin:capacity:squad_display_decl", u, {},
                     {{"static void func_00135EE4(",
                       memberSoldierDecls() + poolSoldierDecls() + "static void func_00135EE4("}});
        addTransform(
            composer, "builtin:capacity:squad_display_0x135ee4", u, "func_00135EE4",
            {{"if (k < 50) {", "if (k < 61) {"},
             {"if (id >= 100) {", "if (lc_pool_soldier(sq->number >= 31, id)) {"}});
        addTransform(
            composer, "builtin:capacity:squad_display_0x136c38", u,
            "stage_map_draw_squad_formations",
            {{"if (member_id >= 0x64U) {",
              "if (lc_member_is_soldier(*squad_index, member_id)) {"},
             {"if (value_member_id >= 0x64U) {",
              "if (lc_pool_soldier(display_pool_variant, value_member_id)) {"}});
    }

    // -------------------------------------------------------------------------
    // 5. ovl_09 (5 units)
    // -------------------------------------------------------------------------

    // 5a. stage_map_squad_summary.c: 0x14f300, 0x150550
    {
        const QString u = "src/overlays/descriptor_09/stage_map_squad_summary.c";
        addTransform(composer, "builtin:capacity:summary_decl", u, {},
                     {{"u32 stage_map_calc_squad_item_capacity(",
                       memberSoldierDecls() + "u32 stage_map_calc_squad_item_capacity("}});
        addTransform(
            composer, "builtin:capacity:summary_item_cap", u, "stage_map_calc_squad_item_capacity",
            {{"u8 below_limit = member_index < PLAYER_CHARACTER_TABLE_COUNT;",
              "u8 below_limit = !lc_member_is_soldier(squad_source_index, member_index);"}});
        addTransform(
            composer, "builtin:capacity:summary_0x150550", u, "func_00150550",
            {{"member_index >= PLAYER_CHARACTER_TABLE_COUNT",
              "lc_enemy_is_soldier(member_index)"},
             {"most_fatigued_index < 100", "!lc_enemy_is_soldier(most_fatigued_index)", true}});
    }

    // 5b. stage_map_icons_and_stat_previews.c: all 7 stat preview functions
    {
        const QString u = "src/overlays/descriptor_09/stage_map_icons_and_stat_previews.c";
        addTransform(composer, "builtin:capacity:ovl09_previews_decl", u, {},
                     {{"s16 stage_map_sum_equipment_stat_bonus(s32 side, s32 idx, s32 k);",
                       poolSoldierDecls() + "s16 stage_map_sum_equipment_stat_bonus(s32 side, s32 idx, s32 k);"}});
        addTransform(
            composer, "builtin:capacity:ovl09_previews", u, {},
            {{"raw_index < 100", "!lc_pool_soldier(record_pool, raw_index)", true},
             {"if (character_index >= 100)", "if (lc_pool_soldier(table_mode, character_index))"},
             {"member < PLAYER_CHARACTER_TABLE_COUNT", "!lc_pool_soldier(side, member)", true},
             {"u8 index = raw < 100 ? raw : 0;",
              "u8 index = !lc_pool_soldier((u8)alternate, raw) ? raw : 0;"}});
    }

    // 5c. stage_map_character_detail_draw.c: 0x1541c0
    {
        const QString u = "src/overlays/descriptor_09/stage_map_character_detail_draw.c";
        addTransform(composer, "builtin:capacity:ovl09_detail_decl", u, {},
                     {{"void stage_map_draw_equipped_character_stats(",
                       poolSoldierDecls() + "void stage_map_draw_equipped_character_stats("}});
        addTransform(composer, "builtin:capacity:ovl09_detail", u,
                     "stage_map_draw_equipped_character_stats",
                     {{"raw_index < 100U", "!lc_pool_soldier(record_pool, raw_index)"}});
    }

    // 5d. stage_map_unit_and_site_selection.c: 0x1587dc, 0x159474, 0x159fd4
    {
        const QString u = "src/overlays/descriptor_09/stage_map_unit_and_site_selection.c";
        addTransform(composer, "builtin:capacity:ovl09_sel_decl", u, {},
                     {{"extern s32 D_801F1070;",
                       "extern s32 D_801F1070;\n" + memberSoldierDecls() + poolSoldierDecls()}});
        addTransform(composer, "builtin:capacity:ovl09_sel_list", u,
                     "stage_map_build_selection_unit_list",
                     {{"if (member_index >= 100U) {",
                       "if (lc_member_is_soldier(group_id, member_index)) {"}});
        addTransform(composer, "builtin:capacity:ovl09_sel_ordered", u,
                     "stage_map_build_ordered_selection_list",
                     {{"if (member_index >= 100U) {",
                       "if (lc_pool_soldier(unit_index >= 30, member_index)) {"}});
        addTransform(
            composer, "builtin:capacity:ovl09_sel_draw", u,
            "stage_map_draw_unit_and_site_selection",
            {{"if ((member_index == 0) | (member_index >= 100)) {\n"
              "                                                continue;\n"
              "                                            }\n"
              "                                            if (g_scenario_character_records",
              "if ((member_index == 0) | (lc_enemy_is_soldier(member_index))) {\n"
              "                                                continue;\n"
              "                                            }\n"
              "                                            if (g_scenario_character_records"}});
    }

    // 5e. stage_map_character_help.c: 0x15df7c, 0x15e498
    {
        const QString u = "src/overlays/descriptor_09/stage_map_character_help.c";
        addTransform(composer, "builtin:capacity:ovl09_help_decl", u, {},
                     {{"static s32 func_0015E498(u8 kind);",
                       poolSoldierDecls() + "static s32 func_0015E498(u8 kind);"}});
        addTransform(composer, "builtin:capacity:ovl09_help_cursor", u,
                     "stage_map_init_character_help_cursor",
                     {{"D_801F401C < 100", "!lc_enemy_is_soldier(D_801F401C)"}});
        addTransform(composer, "builtin:capacity:ovl09_help_desc", u, "func_0015E498",
                     {{"D_801F401F >= PLAYER_CHARACTER_TABLE_COUNT",
                       "lc_pool_soldier(D_801F36A0 & 1, D_801F401F)", true}});
    }

    // -------------------------------------------------------------------------
    // 6. Scenario loaders (00188b60, 00195410, 001977e0, 001a9290)
    // -------------------------------------------------------------------------

    // 6a. stage_map_squad_member_panels.c: 0x188cdc, get_fatigue_scale, 0x189778, help selector
    {
        const QString u = "src/overlays/scenario/loader_00188b60/stage_map_squad_member_panels.c";
        addTransform(composer, "builtin:capacity:member_panels_decl", u, {},
                     {{"extern const u16 D_801EC740[];",
                       "extern const u16 D_801EC740[];\n" + poolSoldierDecls()},
                      {"(u32)index >= 100U", "lc_pool_soldier(pool, index)"},
                      {"if (D_801F401C >= 100) {",
                       "if (lc_pool_soldier(D_801F36A0 & 1, D_801F401C)) {"}});
        addTransform(
            composer, "builtin:capacity:member_panels_0x188cdc", u, "func_00188CDC",
            {{"if (member >= 100) {",
              "if (lc_pool_soldier(scenario_layout_flag || D_8021B573 >= 30, member)) {"},
             {"if (member_index >= 100) {\n                        if (D_8019532C",
              "if (lc_enemy_is_soldier(member_index)) {\n                        if (D_8019532C"}});
        addTransform(
            composer, "builtin:capacity:member_panels_0x189778", u,
            "stage_map_draw_squad_member_panel",
            {{"member_index >= 100", "lc_pool_soldier(record_pool, member_index)", true},
             {"member_index >= 0x64", "lc_pool_soldier(record_pool, member_index)", true},
             {"member_index < 100", "!lc_pool_soldier(record_pool, member_index)", true},
             {"member_index < 0x64", "!lc_pool_soldier(record_pool, member_index)", true},
             {"description_member >= 100",
              "lc_pool_soldier(description_pool_flags, description_member)"}});
    }

    // 6b. scenario_stage_setup.c: inlined lc_enemy_construct + 0x1957d0 + 0x1960a8 + drops_source_index
    {
        const QString u = "src/overlays/scenario/loader_00195410/scenario_stage_setup.c";
        const QByteArray helper =
            "extern unsigned char lc_enemy_types[];\n"
            "extern unsigned short lc_enemy_soldier_hp[];\n"
            "extern unsigned char lc_enemy_soldier_state[];\n"
            "extern unsigned char lc_capacity_active_sources[];\n"
            "extern unsigned short lc_enemy_soldier_max_hp;\n"
            "extern unsigned short lc_capacity_drops_index[];\n"
            "extern void lc_enemy_reset(void);\n"
            "static int lc_enemy_construct_local(const u8 *spec, u32 source)\n"
            "{\n"
            "    u32 id = source & 127U, flag, count = 1, selector, slot, i, free_count;\n"
            "    u8 kinds[5], selectors[5], positions[5], handles[5];\n"
            "    SquadRecord *record;\n"
            "    if (!spec || id < 30U || id >= 60U) return 0;\n"
            "    kinds[0] = 1;\n"
            "    selectors[0] = 0;\n"
            "    positions[0] = (u8)(spec[6] - 1);\n"
            "    for (selector = 1; selector <= 2; ++selector) {\n"
            "        u32 offset = selector == 1 ? 7 : 16;\n"
            "        if (!spec[offset]) continue;\n"
            "        for (slot = 0; slot < 3 && spec[offset + 6 + slot]; ++slot) {\n"
            "            if (count == 5) return 0;\n"
            "            kinds[count] = spec[offset] == 1 ? 2 : 1;\n"
            "            selectors[count] = (u8)selector;\n"
            "            positions[count++] = (u8)(spec[offset + 6 + slot] - 1);\n"
            "        }\n"
            "    }\n"
            "    free_count = 0;\n"
            "    for (i = 1; i <= 254 && free_count < count; ++i)\n"
            "        if (lc_enemy_types[i] == 0) handles[free_count++] = (u8)i;\n"
            "    if (free_count != count) return 0;\n"
            "    flag = !(source & 128U);\n"
            "    record = &g_squad_records[id];\n"
            "    lc_capacity_active_sources[id] = (u8)id;\n"
            "    record->number = (u8)(id + 1);\n"
            "    record->flags = flag ? 0x81 : 1;\n"
            "    bzero(record->members, sizeof(record->members));\n"
            "    for (i = 0; i < count; ++i) {\n"
            "        u32 handle = handles[i];\n"
            "        lc_enemy_types[handle] = kinds[i];\n"
            "        if (kinds[i] == 2) {\n"
            "            lc_enemy_soldier_hp[handle] = lc_enemy_soldier_max_hp;\n"
            "            lc_enemy_soldier_state[handle] = 0;\n"
            "        } else {\n"
            "            func_0019554C((int)handle, (const CharacterTemplate *)spec,\n"
            "                          (int)selectors[i], (int)flag, (int)id);\n"
            "        }\n"
            "        record->members[i] = (u8)handle;\n"
            "        record->positions[i] = positions[i];\n"
            "    }\n"
            "    record->field_18 = (u8)stage_squad_get_movement_type((u8 *)record);\n"
            "    bzero(record->items, sizeof(record->items));\n"
            "    return 1;\n"
            "}\n";
        addTransform(composer, "builtin:capacity:stage_setup_decls", u, {},
                     {{"void func_001957D0(", helper + "void func_001957D0("}});
        addTransform(
            composer, "builtin:capacity:stage_setup_0x1957d0", u, "func_001957D0",
            {{"    source_byte = (u8)source_index;",
              "    if ((source_index & 127) >= 30) {\n"
              "        lc_enemy_construct_local((const u8 *)incoming_source, (u32)source_index);\n"
              "        return;\n"
              "    }\n"
              "    source_byte = (u8)source_index;"}});
        addTransform(
            composer, "builtin:capacity:stage_setup_0x1960a8", u, "func_001960A8",
            {{"bzero((void *)((u32)g_scenario_character_records), 0x1450);", "lc_enemy_reset();"},
             {"bzero((void *)((u32)g_squad_records + 0x2EE), 0x1F4);",
              "bzero(&g_squad_records[30], 31 * sizeof(SquadRecord));"},
             {"bzero((void *)((u32)D_801F2700), 0xF00);",
              "bzero((void *)((u32)D_801F2700), 31 * 0xC0);"},
             {"bzero((void *)((u32)D_801F0D28), 0x50);",
              "bzero((void *)((u32)D_801F0D28), 31 * 4);"},
             {"} while (index < 0x32);", "} while (index < 61);"},
             {"row_drops = (u16 *)D_8019367C;", "row_drops = lc_capacity_drops_index;"}});
    }

    // 6c. shop_update_and_return_to_unit_menu.c: pointer arithmetic &D_801F0DE0 - 0x130 -> g_map_unit_ptrs
    {
        const QString u = "src/lib/shop_update_and_return_to_unit_menu.c";
        addTransform(
            composer, "builtin:capacity:shop_return_ptrs", u, {},
            {{"extern s32 D_801F0DE0;",
              "extern s32 D_801F0DE0;\nextern void *g_map_unit_ptrs[];"},
             {"*(void **)((u32)&D_801F0DE0 - 0x130 + index * 4)", "g_map_unit_ptrs[index]"}});
    }

    // 6d. scenario_item_use_and_map_rewards.c: 0x1add4c, 0x1ae25c
    {
        const QString u = "src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c";
        addTransform(composer, "builtin:capacity:rewards_decl", u, {},
                     {{"#include \"common/bcopy.h\"",
                       "#include \"common/bcopy.h\"\n"
                       "extern int lc_enemy_is_soldier(unsigned int handle);"}});
        addTransform(composer, "builtin:capacity:rewards_0x1add4c", u, "func_001ADD4C",
                     {{"if (member_index >= 100) {", "if (lc_enemy_is_soldier(member_index)) {"}});
        addTransform(composer, "builtin:capacity:rewards_0x1ae25c", u,
                     "scenario_update_and_draw_recruitment",
                     {{"if (member_id >= 100) {", "if (lc_enemy_is_soldier(member_id)) {"}});
    }

    // -------------------------------------------------------------------------
    // 7. ovl_15, ovl_10, ovl_14, 002447a0, 002a8d20 (7 units)
    // -------------------------------------------------------------------------

    // 7a. campaign_start_menu_and_scene_resources.c: 0x1d207c
    {
        const QString u = "src/overlays/descriptor_15/campaign_start_menu_and_scene_resources.c";
        addTransform(composer, "builtin:capacity:start_menu_decl", u, {},
                     {{"static void func_001D207C(",
                       "extern void lc_enemy_reset(void);\nstatic void func_001D207C("}});
        addTransform(
            composer, "builtin:capacity:start_menu_0x1d207c", u, "func_001D207C",
            {{"bzero(g_scenario_character_records, 0x1450);", "lc_enemy_reset();"},
             {"bzero(g_squad_records, 0x4E2);",
              "bzero(g_squad_records, 61 * sizeof(SquadRecord));"}});
    }

    // 7b. battle_formation_panels.c: 0x209774, 0x209f74
    {
        const QString u = "src/overlays/descriptor_10/battle_formation_panels.c";
        addTransform(composer, "builtin:capacity:battle_panels_decl", u, {},
                     {{"#include \"game/battle_callbacks.h\"",
                       "#include \"game/battle_callbacks.h\"\n" + memberSoldierDecls() +
                           "extern unsigned short lc_enemy_soldier_max_hp;"}});
        addTransform(composer, "builtin:capacity:battle_panels_0x209774", u, "func_00209774",
                     {{"(unsigned int)member_index >= 100",
                       "lc_member_is_soldier(squad_source_index, member_index)"}});
        addTransform(
            composer, "builtin:capacity:battle_panels_0x209f74", u, "func_00209F74",
            {{"icon_member_index >= 0x64U",
              "lc_member_is_soldier(formation->squad_source_index, icon_member_index)"},
             {"hp_member_index >= 0x64U",
              "lc_member_is_soldier(formation->squad_source_index, hp_member_index)"},
             {"scenario_hp_pool[0x63]", "lc_enemy_soldier_max_hp"}});
    }

    // 7c. battle_roster_setup.c: battle_roster_build_scene_actors (0x20db10)
    {
        const QString u = "src/overlays/descriptor_10/battle_roster_setup.c";
        const QByteArray helpers =
            memberSoldierDecls() +
            "extern unsigned short lc_enemy_soldier_hp[];\n"
            "extern unsigned char lc_enemy_soldier_state[];\n"
            "static u16 *lc_battle_soldier_hp(BattleSoldierPool *pool, u32 member) {\n"
            "    return pool == &g_player_soldier_pool ? &pool->hp[member - 100] : &lc_enemy_soldier_hp[member];\n"
            "}\n"
            "static u8 *lc_battle_soldier_status(BattleSoldierPool *pool, u32 member) {\n"
            "    return pool == &g_player_soldier_pool ? &pool->status_flags[member - 100] : &lc_enemy_soldier_state[member];\n"
            "}\n";
        addTransform(composer, "builtin:capacity:battle_setup_decl", u, {},
                     {{"void battle_roster_build_scene_actors(",
                       helpers + "void battle_roster_build_scene_actors("}});
        addTransform(
            composer, "builtin:capacity:battle_setup_0x20db10", u,
            "battle_roster_build_scene_actors",
            {{"member_index_or_count < 100",
              "!lc_member_is_soldier(squad_index, member_index_or_count)", true},
             {"soldier_pool->hp[member_index_or_count - 100]",
              "*lc_battle_soldier_hp(soldier_pool, member_index_or_count)", true},
             {"soldier_pool->hp[actor->member_index - 100]",
              "*lc_battle_soldier_hp(soldier_pool, actor->member_index)", true},
             {"soldier_pool->status_flags[actor->member_index - 100]",
              "*lc_battle_soldier_status(soldier_pool, actor->member_index)", true}});
    }

    // 7d. cutscene_scene_helpers.c: cutscene_find_character_by_class (0x283808)
    {
        const QString u = "src/overlays/descriptor_14/cutscene_scene_helpers.c";
        addTransform(composer, "builtin:capacity:cutscene_find_decl", u, {},
                     {{"void *cutscene_find_character_by_class(",
                       "extern unsigned char lc_enemy_types[];\n"
                       "void *cutscene_find_character_by_class("}});
        addTransform(
            composer, "builtin:capacity:cutscene_find", u, "cutscene_find_character_by_class",
            {{"    for (character_index = 0; character_index < 100; character_index++) {\n"
              "        if (g_scenario_character_records[character_index].primary_class_id == primary_class_id)",
              "    for (character_index = 0; character_index < 256; character_index++) {\n"
              "        if (character_index && lc_enemy_types[character_index] != 1) continue;\n"
              "        if (g_scenario_character_records[character_index].primary_class_id == primary_class_id)"}});
    }

    // 7e. cutscene_battle_roster_and_draw.c: 0x2aca3c, 0x2ad574
    {
        const QString u = "src/lib/dispatcher_002a8d20/cutscene_battle_roster_and_draw.c";
        addTransform(composer, "builtin:capacity:cutscene_roster_decl", u, {},
                     {{"#include \"game/actor_queries.h\"",
                       "#include \"game/actor_queries.h\"\n"
                       "extern int lc_enemy_is_soldier(unsigned int handle);"}});
        addTransform(composer, "builtin:capacity:cutscene_roster_0x2aca3c", u, "func_002ACA3C",
                     {{"squad_source->members[member_slot] < 100U",
                       "!lc_enemy_is_soldier(squad_source->members[member_slot])"}});
        addTransform(
            composer, "builtin:capacity:cutscene_roster_0x2ad574", u,
            "cutscene_is_roster_actor_excluded",
            {{"if (member_index < 100) {\n            /* Scenario",
              "if (!lc_enemy_is_soldier(member_index)) {\n            /* Scenario"}});
    }

    // 7f. scenario_transfer_squad_by_class_to_player.c: 0x249d98 (composes cleanly with Bugfix 1.16)
    {
        const QString u = "src/lib/scenario_transfer_squad_by_class_to_player.c";
        addTransform(
            composer, "builtin:capacity:transfer_decl", u, {},
            {{"u16 scenario_transfer_squad_by_class_to_player(",
              "extern unsigned int lc_capacity_find_enemy(unsigned int class_id);\n"
              "extern int lc_capacity_transfer_slots(unsigned int source, unsigned short *slots);\n"
              "extern int lc_enemy_is_soldier(unsigned int handle);\n"
              "u16 scenario_transfer_squad_by_class_to_player("}});
        QVector<ShiftableAnchoredEdit> edits;
        if (bf116) {
            edits.append(ShiftableAnchoredEdit{
                "    for (; index < CHARACTER_TABLE_CAPACITY; index++) {\n"
                "        if (g_scenario_character_records[index].primary_class_id == primary_class_id) {\n"
                "            break;\n"
                "        }\n"
                "    }\n"
                "    scenario_index = PLAYER_SQUAD_LIMIT;\n"
                "    if (index == CHARACTER_TABLE_CAPACITY) {",
                "    index = lc_capacity_find_enemy(primary_class_id);\n"
                "    scenario_index = PLAYER_SQUAD_LIMIT;\n"
                "    if (index == 255) {"});
            edits.append(ShiftableAnchoredEdit{
                "    {\n"
                "        u32 needed = 0;\n"
                "        u32 scan_offset = sizeof(CharacterRecord56);\n"
                "        for (slot = 0; slot < SQUAD_MEMBER_COUNT; slot++) {\n"
                "            u8 m = g_squad_records[source_squad_index].members[slot];\n"
                "            if (m != 0 && m < CHARACTER_TABLE_CAPACITY) {\n"
                "                needed++;\n"
                "            }\n"
                "        }\n"
                "        slot = 0;\n"
                "        next_free_index = free_character_indices;\n"
                "        for (index = 1; index < CHARACTER_TABLE_CAPACITY; index++, scan_offset += sizeof(CharacterRecord56)) {\n"
                "            if (((CharacterRecord56 *)((u8 *)g_player_character_records + scan_offset))->record.primary_class_id == 0) {\n"
                "                if (slot < SQUAD_MEMBER_COUNT) {\n"
                "                    *next_free_index = index;\n"
                "                }\n"
                "                next_free_index++;\n"
                "                slot++;\n"
                "            }\n"
                "        }\n"
                "        if (slot < needed) {\n"
                "            return (u16)source_squad_index;\n"
                "        }\n"
                "    }",
                "    if (!lc_capacity_transfer_slots(source_squad_index, free_character_indices)) return (u16)source_squad_index;"});
            edits.append(ShiftableAnchoredEdit{
                "        if (member_view->members[0] >= CHARACTER_TABLE_CAPACITY) {",
                "        if (lc_enemy_is_soldier(member_view->members[0])) {"});
        } else {
            edits.append(ShiftableAnchoredEdit{
                "    for (; index < SCENARIO_CHARACTER_LIMIT; index++) {\n"
                "        if (g_scenario_character_records[index].primary_class_id == primary_class_id) {\n"
                "            break;\n"
                "        }\n"
                "    }\n"
                "    scenario_index = PLAYER_SQUAD_LIMIT;\n"
                "    if (index == SCENARIO_CHARACTER_LIMIT) {",
                "    index = lc_capacity_find_enemy(primary_class_id);\n"
                "    scenario_index = PLAYER_SQUAD_LIMIT;\n"
                "    if (index == 255) {"});
            edits.append(ShiftableAnchoredEdit{
                "    /* The retail code iterates over the five member positions here. */\n"
                "    do {\n"
                "        ++slot;\n"
                "    } while (slot < SQUAD_MEMBER_COUNT);\n"
                "\n"
                "    slot = 0;\n"
                "    index = 0;\n"
                "    {\n"
                "        u32 scan_offset = 0;\n"
                "        /* The retail scan advances through every empty row and stores only the first five. */\n"
                "        next_free_index = free_character_indices;\n"
                "        for (; index < CHARACTER_TABLE_CAPACITY; index++, scan_offset += sizeof(CharacterRecord56)) {\n"
                "            if (((CharacterRecord56 *)((u8 *)g_player_character_records + scan_offset))->record.primary_class_id == 0) {\n"
                "                if (slot < SQUAD_MEMBER_COUNT) {\n"
                "                    *next_free_index = index;\n"
                "                }\n"
                "                next_free_index++;\n"
                "                slot++;\n"
                "            }\n"
                "        }\n"
                "    }",
                "    if (!lc_capacity_transfer_slots(source_squad_index, free_character_indices)) return (u16)source_squad_index;"});
        }
        edits.append(ShiftableAnchoredEdit{"scenario_index < SCENARIO_SQUAD_LIMIT",
                                           "scenario_index < 60"});
        edits.append(ShiftableAnchoredEdit{"scenario_index == SCENARIO_SQUAD_LIMIT",
                                           "scenario_index == 60"});
        addTransform(composer, "builtin:capacity:transfer_squad", u,
                     "scenario_transfer_squad_by_class_to_player", std::move(edits));
    }

    // -------------------------------------------------------------------------
    // 8. Battle loaders (00213b10, 0022a280, 0023a3a0)
    // -------------------------------------------------------------------------

    // 8a. 00213b10/battle_phases_menu_and_recruitment.c: define lc_capacity_talk_target &
    //     lc_capacity_persuasion locally (zero overlay calls from LC05CLAS!), plus 0x2142c4
    //     when !customSquads (Phase 2A already emits 0x2142c4 when customSquads is active).
    {
        const QString u = "src/battle/loader_00213b10/battle_phases_menu_and_recruitment.c";
        QByteArray defs =
            "extern u8 lc_enemy_types[];\n"
            "void *lc_capacity_talk_target(void)\n"
            "{\n";
        if (options.customSquads) {
            defs += "    if (lc_custom_state.active && lc_custom_state.talk_record)\n"
                    "        return (void *)lc_custom_state.talk_record;\n";
        }
        defs += "    return battle_roster_find_first_side_one();\n"
                "}\n"
                "s32 lc_capacity_persuasion(void)\n"
                "{\n"
                "    u32 id;\n"
                "    BattleRosterRecord *target;\n"
                "    s32 result = battle_roll_persuasion_outcome();\n"
                "    if (result != 0) return result;\n"
                "    target = (BattleRosterRecord *)lc_capacity_talk_target();\n"
                "    if (!target || !target->member_index || target->member_index > 254U ||\n"
                "        lc_enemy_types[target->member_index] != 1) {\n";
        if (options.customSquads)
            defs += "        lc_custom_state.persuaded = 0;\n";
        defs += "        return 2;\n"
                "    }\n"
                "    for (id = 1; id < 100U; ++id)\n"
                "        if (!g_player_character_records[id].record.primary_class_id) return 0;\n";
        if (options.customSquads)
            defs += "    lc_custom_state.persuaded = 0;\n";
        defs += "    return 2;\n"
                "}\n";
        ShiftableSourceContribution appendix;
        appendix.sourceId = "builtin:capacity:battle_talk_helpers";
        appendix.unitPath = u;
        appendix.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
        appendix.kind = ShiftableSourceContribution::Kind::UnitAppendix;
        appendix.replacement = defs;
        composer.add(std::move(appendix));

        if (!options.customSquads) {
            addTransform(composer, "builtin:capacity:phases_decls", u, {},
                         {{"int battle_is_special_encounter(void)",
                           "extern void *lc_capacity_talk_target(void);\n"
                           "extern u8 lc_enemy_types[];\n"
                           "int battle_is_special_encounter(void)"}});
            const QByteArray actorGuard = bf211
                ? QByteArray("    if (!destination_index || !actor || lc_enemy_types[actor->member_index] != 1) return;\n"
                             "    destination = &g_player_character_records[destination_index];")
                : QByteArray("    actor = (BattleRosterRecord *)lc_capacity_talk_target();\n"
                             "    if (!destination_index || !actor || lc_enemy_types[actor->member_index] != 1) return;\n"
                             "    destination = &g_player_character_records[destination_index];");
            addTransform(composer, "builtin:capacity:recruit", u,
                         "battle_recruit_side_one_member",
                         {{"    destination = &g_player_character_records[destination_index];",
                           actorGuard}});
        }
    }

    // 8b. 00213b10/battle_update_persuasion_sequence.c: 0x219a14 when !customSquads
    if (!options.customSquads) {
        const QString u = "src/battle/battle_update_persuasion_sequence.c";
        addTransform(composer, "builtin:capacity:talk_seq_decls", u, {},
                     {{"extern s32 battle_roll_persuasion_outcome(void);",
                       "extern s32 battle_roll_persuasion_outcome(void);\n"
                       "extern s32 lc_capacity_persuasion(void);\n"
                       "extern void *lc_capacity_talk_target(void);"}});
        QVector<ShiftableAnchoredEdit> talkEdits;
        talkEdits.append(ShiftableAnchoredEdit{"battle_roll_persuasion_outcome()",
                                               "lc_capacity_persuasion()"});
        if (bf211) {
            talkEdits.append(ShiftableAnchoredEdit{
                "persuasion_actor = (BattleRosterRecord *)battle_roster_find_first_side_one();",
                "persuasion_actor = (BattleRosterRecord *)lc_capacity_talk_target();"});
        } else {
            talkEdits.append(ShiftableAnchoredEdit{
                "(BattleRosterRecord *)battle_roster_find_first_side_one()",
                "(BattleRosterRecord *)lc_capacity_talk_target()", true});
        }
        addTransform(composer, "builtin:capacity:talk_seq", u,
                     "battle_update_persuasion_sequence", std::move(talkEdits));
    }

    // 8c. 00213b10/battle_sync_hp_and_panel_timers.c: func_0021B0A0 (0x21b0a0)
    {
        const QString u = "src/battle/battle_sync_hp_and_panel_timers.c";
        addTransform(composer, "builtin:capacity:sync_hp_decl", u, {},
                     {{"void func_0021B0A0(",
                       "extern int lc_enemy_is_soldier(unsigned int handle);\n"
                       "void func_0021B0A0("}});
        addTransform(composer, "builtin:capacity:sync_hp", u, "func_0021B0A0",
                     {{"if (scenario_member_index < 0x64U) {",
                       "if (!lc_enemy_is_soldier(scenario_member_index)) {"}});
    }

    // 8d. 00213b10/battle_scene_update_and_results.c: func_0021B894 (0x21b894)
    {
        const QString u = "src/battle/battle_scene_update_and_results.c";
        addTransform(composer, "builtin:capacity:battle_results_decl", u, {},
                     {{"s32 func_0021B894(",
                       "extern void lc_capacity_neutral_cleanup(void);\n"
                       "s32 func_0021B894("}});
        addTransform(
            composer, "builtin:capacity:battle_results_cleanup", u, "func_0021B894",
            {{"            last_secondary_class_id = 0;\n"
              "            slot = 0;\n"
              "            /* The source index is still needed here, before the byte is reused for the class ID. */\n"
              "            roster_address = (u32)g_scenario_character_records;\n"
              "            prior_squad_source = &g_squad_records[g_battle_side1_source.squad_index];\n"
              "            for (; slot < 5; slot++) {\n"
              "                member_index = prior_squad_source->members[slot];\n"
              "                if (member_index == 0) {\n"
              "                    continue;\n"
              "                }\n"
              "                last_secondary_class_id = g_scenario_character_records[member_index].secondary_class_id;\n"
              "                bzero((void *)(member_index * sizeof(CharacterRecord) + roster_address),\n"
              "                                sizeof(CharacterRecord));\n"
              "            }\n"
              "            bzero(prior_squad_source, sizeof(*prior_squad_source));\n"
              "            D_80193671 = 0;\n"
              "            g_battle_side1_source.squad_index = last_secondary_class_id;",
              "            lc_capacity_neutral_cleanup();"}});
    }

    // 8e. 00213b10/battle_actor_write_back_record.c: 0x21c140
    {
        const QString u = "src/battle/battle_actor_write_back_record.c";
        const QByteArray helpers =
            memberSoldierDecls() +
            "extern unsigned short lc_enemy_soldier_hp[];\n"
            "extern unsigned char lc_enemy_soldier_state[];\n"
            "static u16 *lc_wb_soldier_hp(BattleSoldierPool *pool, u32 member) {\n"
            "    return pool == &g_player_soldier_pool ? &pool->hp[member - 100] : &lc_enemy_soldier_hp[member];\n"
            "}\n"
            "static u8 *lc_wb_soldier_status(BattleSoldierPool *pool, u32 member) {\n"
            "    return pool == &g_player_soldier_pool ? &pool->status_flags[member - 100] : &lc_enemy_soldier_state[member];\n"
            "}\n";
        addTransform(composer, "builtin:capacity:actor_wb_decl", u, {},
                     {{"void battle_actor_write_back_record(",
                       helpers + "void battle_actor_write_back_record("}});
        addTransform(
            composer, "builtin:capacity:actor_wb", u, "battle_actor_write_back_record",
            {{"(unsigned int)member_index < 100",
              "!lc_member_is_soldier(squad_source_index, member_index)"},
             {"soldier_pool->hp[member_index - 100]",
              "*lc_wb_soldier_hp(soldier_pool, member_index)"},
             {"soldier_pool->status_flags[actor->member_index - 100]",
              "*lc_wb_soldier_status(soldier_pool, actor->member_index)", true}});
    }

    // 8f. 00213b10/battle_roster_write_back_members.c: 0x21c3b0
    {
        const QString u = "src/battle/battle_roster_write_back_members.c";
        addTransform(
            composer, "builtin:capacity:roster_wb_decl", u, {},
            {{"void battle_roster_write_back_members(",
              memberSoldierDecls() +
                  "extern unsigned short lc_enemy_soldier_hp[];\n"
                  "extern unsigned char lc_enemy_soldier_state[];\n"
                  "void battle_roster_write_back_members("}});
        addTransform(
            composer, "builtin:capacity:roster_wb", u, "battle_roster_write_back_members",
            {{"            if (member_index < 100) {",
              "            if (!lc_member_is_soldier(squad_source_index, member_index)) {"},
             {"            } else {\n"
              "                special_member_pool->hp[member_index - 100] = actor->hp;",
              "            } else if (squad_source_index >= 30) {\n"
              "                lc_enemy_soldier_hp[member_index] = actor->hp;\n"
              "                if (battle_actor_is_absent_or_has_flag_0(actor) == 0 &&\n"
              "                    battle_actor_has_flag_1(actor) != 0)\n"
              "                    lc_enemy_soldier_state[member_index] |= 4;\n"
              "                else\n"
              "                    lc_enemy_soldier_state[member_index] &= 0xFB;\n"
              "            } else {\n"
              "                special_member_pool->hp[member_index - 100] = actor->hp;"}});
    }

    // 8g. 00213b10/battle_command_stream_and_stat_modifiers.c: battle_actor_apply_stat_modifier (0x21d450)
    {
        const QString u = "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c";
        addTransform(composer, "builtin:capacity:stat_mod_decl", u, {},
                     {{"static void battle_actor_apply_stat_modifier(",
                       "extern int lc_enemy_is_soldier(unsigned int handle);\n"
                       "static void battle_actor_apply_stat_modifier("}});
        addTransform(
            composer, "builtin:capacity:stat_mod", u, "battle_actor_apply_stat_modifier",
            {{"if ((u32)actor->member_index < CHARACTER_TABLE_CAPACITY) {\n"
              "            character = &g_scenario_character_records",
              "if (!lc_enemy_is_soldier(actor->member_index)) {\n"
              "            character = &g_scenario_character_records"}});
    }

    // 8h. 0022a280/battle_roster_rules_and_modifiers.c: battle_count_legion_support_soldiers (0x2335e0)
    {
        const QString u = "src/battle/loader_0022a280/battle_roster_rules_and_modifiers.c";
        addTransform(
            composer, "builtin:capacity:legion_support_decl", u, {},
            {{"int battle_count_legion_support_soldiers(",
              poolSoldierDecls() +
                  "extern unsigned short lc_enemy_soldier_hp[];\n"
                  "extern unsigned char lc_enemy_soldier_state[];\n"
                  "extern unsigned short lc_enemy_soldier_max_hp;\n"
                  "int battle_count_legion_support_soldiers("}});
        addTransform(
            composer, "builtin:capacity:legion_support", u, "battle_count_legion_support_soldiers",
            {{"            if (index < 100) {\n"
              "                continue;\n"
              "            }\n"
              "            /*\n"
              "             * IDs 100 through 219 map to the 120 pool entries. This loop assumes the\n"
              "             * upper bound. Skip zero HP and status bit 0x04.\n"
              "             */\n"
              "            index -= 100;\n"
              "            if (pool->hp[index] && !(pool->status_flags[index] & 4)) {\n"
              "                /*\n"
              "                 * Count chunks of max_hp / 3, rounding up to a maximum of three.\n"
              "                 * Positive HP requires a nonzero chunk size.\n"
              "                 */\n"
              "                total += battle_count_soldiers_from_hp(pool->hp[index], pool->max_hp);\n"
              "            }",
              "            if (!lc_pool_soldier(side, index)) {\n"
              "                continue;\n"
              "            }\n"
              "            {\n"
              "                u16 hp = (pool == &g_player_soldier_pool) ? pool->hp[index - 100] : lc_enemy_soldier_hp[index];\n"
              "                u8 st = (pool == &g_player_soldier_pool) ? pool->status_flags[index - 100] : lc_enemy_soldier_state[index];\n"
              "                u16 mhp = (pool == &g_player_soldier_pool) ? pool->max_hp : lc_enemy_soldier_max_hp;\n"
              "                if (hp && !(st & 4))\n"
              "                    total += battle_count_soldiers_from_hp(hp, mhp);\n"
              "            }"}});
    }

    // 8i. 0023a3a0/battle_scenario_squad_setup.c: func_0023B048 (inlined lc_capacity_neutral_construct
    //     + optional lc_capacity_custom_materialize — zero overlay calls from LC05CLAS;
    //     strictly subsumes Bugfix 5.9 pool_exhaustion_guards via dedicated slot 60 & !handle guard).
    {
        const QString u = "src/lib/loader_0023a3a0/battle_scenario_squad_setup.c";
        QByteArray decls =
            "extern unsigned int lc_capacity_clear_neutral(void);\n"
            "extern int lc_enemy_allocate(unsigned int kind);\n"
            "extern unsigned char lc_enemy_types[];\n"
            "extern unsigned short lc_enemy_soldier_hp[];\n"
            "extern unsigned char lc_enemy_soldier_state[];\n"
            "extern unsigned short lc_enemy_soldier_max_hp;\n";
        if (options.customSquads) {
            decls +=
                "typedef struct { u8 class_id, cell; s8 level_offset; u8 reserved; u16 equipment_a, equipment_b; } LcCapCustomMember;\n"
                "typedef struct { u8 class_id, bonus; } LcCapCustomBonus;\n"
                "typedef struct {\n"
                "    u8 version, enabled, runtime_key, terrain_slot;\n"
                "    u8 member_count, persuasion, chance, retreat_hp;\n"
                "    LcCapCustomBonus bonus[3];\n"
                "    u8 reserved[2];\n"
                "    LcCapCustomMember member[5];\n"
                "    u8 message[64];\n"
                "} LcCapCustomProfile;\n"
                "typedef struct {\n"
                "    u8 pending, active, persuaded, reserved;\n"
                "    void *talk_record;\n"
                "    LcCapCustomProfile profile;\n"
                "} LcCapCustomState;\n"
                "extern LcCapCustomState lc_custom_state;\n"
                "static int lc_capacity_custom_materialize_local(SquadRecord *source, int base_level)\n"
                "{\n"
                "    LcCapCustomState *state = &lc_custom_state;\n"
                "    u32 available, id, member, count, free_id[5];\n"
                "    CharacterRecord *record;\n"
                "    const LcCapCustomMember *spec;\n"
                "    if (!state->pending || !state->active) return 0;\n"
                "    state->pending = 0;\n"
                "    count = state->profile.member_count;\n"
                "    if (count < 2 || count > 5) { state->active = 0; return 0; }\n"
                "    available = 0;\n"
                "    for (id = 1; id < 255U && available < count; ++id)\n"
                "        if (lc_enemy_types[id] == 0) free_id[available++] = id;\n"
                "    if (available < count) { state->active = 0; return 0; }\n"
                "    for (member = 0; member < count; ++member) {\n"
                "        int lvl;\n"
                "        id = free_id[member];\n"
                "        lc_enemy_types[id] = 1;\n"
                "        record = &g_scenario_character_records[id];\n"
                "        spec = &state->profile.member[member];\n"
                "        lvl = base_level + (int)spec->level_offset;\n"
                "        if (lvl < 1) lvl = 1;\n"
                "        else if (lvl > 255) lvl = 255;\n"
                "        character_build_from_class(record, spec->class_id, lvl, spec->equipment_a, spec->equipment_b);\n"
                "        if (member == 0) record->status_flags |= CHARACTER_STATUS_SQUAD_LEADER;\n"
                "        source->members[member] = (u8)id;\n"
                "        source->positions[member] = spec->cell;\n"
                "    }\n"
                "    return 1;\n"
                "}\n";
        }
        addTransform(composer, "builtin:capacity:neutral_decl", u, {},
                     {{"void func_0023B048(void)", decls + "void func_0023B048(void)"}});
        QByteArray body =
            "{\n"
            "    u32 class_id = g_battle_side1_source.squad_index;\n"
            "    u32 level = D_801936AC;\n"
            "    u32 special = D_801936E0 && D_801936A7 == 63;\n"
            "    u32 handle;\n"
            "    SquadRecord *source = &g_squad_records[60];\n"
            "    lc_capacity_clear_neutral();\n"
            "    g_battle_side1_source.squad_index = 60;\n"
            "    source->flags = 0x81;\n"
            "    if (special) level += 15;\n";
        if (options.customSquads)
            body += "    if (lc_capacity_custom_materialize_local(source, (int)level)) return;\n";
        body +=
            "    handle = (u32)lc_enemy_allocate(class_id == 1 ? 2 : 1);\n"
            "    if (!handle) return;\n"
            "    if (class_id == 1) {\n"
            "        lc_enemy_soldier_hp[handle] = lc_enemy_soldier_max_hp;\n"
            "        lc_enemy_soldier_state[handle] = 1;\n"
            "    } else {\n"
            "        character_build_from_class(&g_scenario_character_records[handle], (int)class_id, (int)level, 0, 0);\n"
            "    }\n"
            "    source->members[1] = (u8)handle;\n"
            "    source->positions[1] = special ? 7 : 4;\n"
            "}\n";
        addBodyReplace(composer, "builtin:capacity:neutral_construct", u, "func_0023B048",
                       std::move(body), true);
    }
}

} // namespace lordly
