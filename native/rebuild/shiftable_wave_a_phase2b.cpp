#include "rebuild/shiftable_wave_a.h"
#include "engine/army_artwork.h"
#include "engine/avatar_artwork.h"
#include "engine/category_icons.h"
#include "engine/consumable_effects.h"
#include "engine/day_night_transforms.h"
#include "engine/leader_affinity.h"
#include "engine/project.h"
#include "engine/rom.h"
#include "engine/weapon_types.h"
#include "rebuild/accepted_rom.h"

namespace lordly {
namespace {

void addTransform(ShiftableComposer &composer, const QString &sourceId, const QString &unitPath,
                  const QString &symbol, QVector<ShiftableAnchoredEdit> edits,
                  ShiftableSourceContribution::Layer layer =
                      ShiftableSourceContribution::Layer::BuiltinFeature) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.symbol = symbol;
    c.layer = layer;
    c.kind = ShiftableSourceContribution::Kind::AnchoredTransform;
    c.transforms = std::move(edits);
    composer.add(std::move(c));
}

void addBodyReplace(ShiftableComposer &composer, const QString &sourceId, const QString &unitPath,
                    const QString &symbol, QByteArray body,
                    ShiftableSourceContribution::Layer layer =
                        ShiftableSourceContribution::Layer::BuiltinFeature) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.symbol = symbol;
    c.layer = layer;
    c.kind = ShiftableSourceContribution::Kind::BodyReplace;
    c.replacement = std::move(body);
    composer.add(std::move(c));
}

} // namespace

void composeWaveAPhase2B(const Project &project, ShiftableComposer &composer,
                         ShiftableManifest &manifest, const BuiltinShiftableOptions &options) {
    const auto tools = project.tools() ? *project.tools() : ToolSettings::load(project.rom());

    // -------------------------------------------------------------------------
    // 1. Day/Night Class Transforms (ovl_07 + 00079730 -> unconditional Wave A)
    // -------------------------------------------------------------------------
    if (project.dayNightTransforms().modified()) {
        const auto &dn = project.dayNightTransforms();
        dn.validate(int(project.records(Table::Classes).size()));
        const auto &rules = dn.rules();

        // 1a. Stage map: ovl_07/stage_unit_and_site_services.c -> stage_update_day_night_class_forms
        {
            const QString stageUnit = "src/overlays/descriptor_07/stage_unit_and_site_services.c";
            QByteArray decls;
            decls += "typedef struct LcDayNightRule { u8 day_class; u8 night_class; u8 flags; } LcDayNightRule;\n";
            if (options.expandedArmies)
                decls += "extern u8 lc_enemy_types[];\n";
            decls += "static const LcDayNightRule lc_day_night_rules[] = {\n";
            if (rules.isEmpty()) {
                decls += "    {0, 0, 0}\n";
            } else {
                for (const auto &r : rules) {
                    const int flags = (r.daytimeSleep ? 1 : 0) | (r.swapPortrait ? 2 : 0) |
                                      (r.worldMapNightForm ? 4 : 0);
                    decls += QString("    {%1, %2, %3},\n")
                                 .arg(r.dayClass).arg(r.nightClass).arg(flags).toLatin1();
                }
            }
            decls += "};\n";
            decls += QString("#define LC_DAY_NIGHT_COUNT %1\n"
                             "#define LC_DN_SCENARIO_CHARS %2\n"
                             "#define LC_DN_ENEMY_SQUAD_END %3\n")
                         .arg(rules.size())
                         .arg(options.expandedArmies ? 256 : 100)
                         .arg(options.expandedArmies ? 61 : 50)
                         .toLatin1();
            decls +=
                "static const LcDayNightRule *lc_dn_transform(CharacterRecord *member, int day, int world)\n"
                "{\n"
                "    int index;\n"
                "    if (member->primary_class_id == CLASS_ID_NONE) return 0;\n"
                "    for (index = 0; index < LC_DAY_NIGHT_COUNT; ++index) {\n"
                "        const LcDayNightRule *rule = &lc_day_night_rules[index];\n"
                "        int use_day = world ? !(rule->flags & 4) : day;\n"
                "        u8 from = use_day ? rule->night_class : rule->day_class;\n"
                "        u8 to = use_day ? rule->day_class : rule->night_class;\n"
                "        if (member->secondary_class_id != from) continue;\n"
                "        if ((rule->flags & 2) && member->primary_class_id == from)\n"
                "            member->primary_class_id = to;\n"
                "        member->secondary_class_id = to;\n"
                "        return rule;\n"
                "    }\n"
                "    return 0;\n"
                "}\n"
                "static s32 lc_dn_find_squad(s32 start, s32 end, s32 entry)\n"
                "{\n"
                "    s32 index, slot;\n"
                "    for (index = start; index < end; ++index) {\n"
                "        SquadRecord *s = &g_squad_records[index];\n"
                "        if (!s->flags) continue;\n"
                "        for (slot = 0; slot < 5; ++slot)\n"
                "            if (s->members[slot] == entry) return index;\n"
                "    }\n"
                "    return -1;\n"
                "}\n"
                "static LegionRecord *lc_dn_refresh_squad(s32 index, s32 mode, SquadRecord *source, MapUnit **out_unit)\n"
                "{\n"
                "    s32 g, slot;\n"
                "    MapUnit *unit = g_map_unit_ptrs[index];\n"
                "    source->field_18 = stage_squad_get_movement_type((u8 *)source);\n"
                "    if (mode < 3) unit->unit_kind = source->field_18;\n"
                "    for (g = 0; g < 10; ++g) {\n"
                "        LegionRecord *cand = &g_legion_records[g];\n"
                "        if (!cand->flags) continue;\n"
                "        for (slot = 0; slot < 5; ++slot) {\n"
                "            if (cand->squads[slot] == index) {\n"
                "                cand->move_type = stage_legion_get_movement_type((u8 *)cand);\n"
                "                *out_unit = unit;\n"
                "                return cand;\n"
                "            }\n"
                "        }\n"
                "    }\n"
                "    *out_unit = unit;\n"
                "    return 0;\n"
                "}\n"
                "static void lc_dn_stop_motion(MapUnit *unit, s32 clear_ac)\n"
                "{\n"
                "    func_0010746C(unit);\n"
                "    unit->word_24 = 0;\n"
                "    unit->bytes_90[2] = 0;\n"
                "    unit->bytes_90[1] = 0;\n"
                "    unit->words_7c[1] = (u32)-1;\n"
                "    unit->words_7c[2] = (u32)-1;\n"
                "    if (clear_ac) unit->flags &= ~0x2000U;\n"
                "    if (unit->flags & MAP_UNIT_FLAG_NO_DORMANT) {\n"
                "        unit->flags &= ~0x1000U;\n"
                "        if (clear_ac) unit->floats_ac[0] = 0.0f;\n"
                "        unit->floats_ac[1] = 0.0f;\n"
                "        unit->bytes_b4[0] = 0;\n"
                "    }\n"
                "}\n"
                "static s32 lc_dn_should_reset(MapUnit *unit)\n"
                "{\n"
                "    u8 squad = unit->squad_index;\n"
                "    u8 id = g_squad_records[squad].members[0];\n"
                "    const CharacterRecord *leader;\n"
                "    if (!id) return 1;\n"
                "    if (squad < SQUAD_RECORD_COUNT) {\n"
                "        if (id >= PLAYER_CHARACTER_TABLE_COUNT) return 1;\n"
                "        leader = &g_player_character_records[id].record;\n"
                "    } else {\n";
            if (options.expandedArmies) {
                decls += "        if (lc_enemy_types[id] == 2) return 1;\n";
            } else {
                decls += "        if (id >= PLAYER_CHARACTER_TABLE_COUNT) return 1;\n";
            }
            decls +=
                "        leader = &g_scenario_character_records[id];\n"
                "    }\n"
                "    return !leader->hp || (leader->status_flags & CHARACTER_STATUS_PETRIFIED);\n"
                "}\n";

            addTransform(composer, "builtin:day_night:stage_decls", stageUnit, {},
                         {{"extern void func_00147E28(s32 id);",
                           "extern void func_00147E28(s32 id);\n" + decls}});

            QByteArray body =
                "{\n"
                "    s32 entry, index;\n"
                "    s32 is_day = (mode == 1) || (mode != 0 && mode != 3 && (u32)(g_stage_clock_hour - 6) < 12);\n"
                "    SquadRecord *source;\n"
                "    LegionRecord *group;\n"
                "    MapUnit *unit;\n"
                "    for (entry = 1; entry < PLAYER_CHARACTER_TABLE_COUNT; ++entry) {\n"
                "        const LcDayNightRule *rule = lc_dn_transform(&g_player_character_records[entry].record, is_day, mode == 3);\n"
                "        if (!rule) continue;\n"
                "        index = lc_dn_find_squad(0, 30, entry);\n"
                "        if (index < 0) continue;\n"
                "        source = &g_squad_records[index];\n"
                "        group = lc_dn_refresh_squad(index, mode, source, &unit);\n"
                "        if (mode == 3 || !(source->flags & 4)) continue;\n"
                "        if ((rule->flags & 1) && mode != 0) {\n"
                "            if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) || (unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR)) {\n"
                "                lc_dn_stop_motion(unit, 1);\n"
                "            } else if (group) {\n"
                "                s32 member_index;\n"
                "                for (member_index = 0; member_index < 5; ++member_index) {\n"
                "                    u32 source_index = group->squads[member_index];\n"
                "                    if (source_index != 0xFF)\n"
                "                        lc_dn_stop_motion(g_map_unit_ptrs[source_index], 0);\n"
                "                }\n"
                "            }\n"
                "            if (mode < 2) unit->word_78 |= 0x80000;\n"
                "        } else if ((rule->flags & 1) && mode == 0) {\n"
                "            unit->word_78 |= 0x02000000;\n"
                "        }\n"
                "        if (mode < 2 && (unit->flags & MAP_UNIT_FLAG_WAKEABLE)) {\n"
                "            func_00147E28((s32)unit);\n"
                "            if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) && mode == 0 && lc_dn_should_reset(unit)) {\n"
                "                func_0010746C(unit);\n"
                "                unit->bytes_90[2] = 0;\n"
                "                unit->bytes_90[1] = 0;\n"
                "                unit->words_7c[1] = (u32)-1;\n"
                "                unit->words_7c[2] = (u32)-1;\n"
                "                unit->flags &= ~0x802000U;\n"
                "                unit->flags |= 0x02000000;\n"
                "            }\n"
                "        }\n"
                "    }\n"
                "    if (mode == 3) return;\n"
                "    for (entry = 1; entry < LC_DN_SCENARIO_CHARS; ++entry) {\n";
            if (options.expandedArmies)
                body += "        if (lc_enemy_types[entry] != 1) continue;\n";
            body +=
                "        if (!lc_dn_transform(&g_scenario_character_records[entry], is_day, 0)) continue;\n"
                "        index = lc_dn_find_squad(SQUAD_RECORD_COUNT, LC_DN_ENEMY_SQUAD_END, entry);\n"
                "        if (index < 0) continue;\n"
                "        source = &g_squad_records[index];\n"
                "        lc_dn_refresh_squad(index, mode, source, &unit);\n"
                "        if ((source->flags & 4) && mode < 2 && (unit->flags & MAP_UNIT_FLAG_WAKEABLE))\n"
                "            func_00147E28((s32)unit);\n"
                "    }\n"
                "}\n";
            addBodyReplace(composer, "builtin:day_night:stage_body", stageUnit,
                           "stage_update_day_night_class_forms", std::move(body));
        }

        // 1b. World map cleanup: 00079730/world_map_routes_and_menu_helpers.c -> func_0007e2e4
        {
            const QString worldUnit = "src/lib/loader_00079730/world_map_routes_and_menu_helpers.c";
            QByteArray table;
            table += QString("#define LC_WORLD_REVERT_COUNT %1\n"
                             "static const u8 lc_world_revert_pairs[] = {\n")
                         .arg(rules.size()).toLatin1();
            if (rules.isEmpty()) {
                table += "    0, 0\n";
            } else {
                for (const auto &r : rules) {
                    const int fromCls = r.worldMapNightForm ? r.dayClass : r.nightClass;
                    const int toCls = r.worldMapNightForm ? r.nightClass : r.dayClass;
                    table += QString("    %1, %2,\n").arg(fromCls).arg(toCls).toLatin1();
                }
            }
            table += "};\n";
            addTransform(composer, "builtin:day_night:world_decls", worldUnit, {},
                         {{"#include \"game/character_record.h\"",
                           "#include \"game/character_record.h\"\n" + table}});
            QByteArray body =
                "{\n"
                "    u32 i, total = 0, count = 0, third, avg;\n"
                "    CharacterRecord56 *member = g_player_character_records + 1;\n"
                "    CharacterRecord *soldier = &g_player_character_records[0].record;\n"
                "    for (i = 0; i < 10; ++i) g_legion_records[i].flags &= 1;\n"
                "    for (i = 0; i < SQUAD_RECORD_COUNT; ++i) g_squad_records[i].flags &= 3;\n"
                "    for (i = PLAYER_CHARACTER_TABLE_COUNT - 1; i; --i, ++member) {\n"
                "        CharacterRecord *row = &member->record;\n"
                "        if (row->primary_class_id) {\n"
                "#if LC_WORLD_REVERT_COUNT > 0\n"
                "            const u8 *rp = lc_world_revert_pairs;\n"
                "            const u8 *end = rp + LC_WORLD_REVERT_COUNT * 2;\n"
                "            do {\n"
                "                u32 f = rp[0], t = rp[1];\n"
                "                rp += 2;\n"
                "                if (row->secondary_class_id == f) row->secondary_class_id = t;\n"
                "                if (row->primary_class_id == f) row->primary_class_id = t;\n"
                "            } while (rp != end);\n"
                "#endif\n"
                "            if (row->hp) row->hp = row->max_hp;\n"
                "            row->fatigue = 0;\n"
                "            row->status_flags &= CHARACTER_STATUS_SQUAD_LEADER;\n"
                "            total += row->level;\n"
                "            count++;\n"
                "        }\n"
                "    }\n"
                "    avg = count ? total / count : 0;\n"
                "    character_init_stats_to_level(soldier, (u8)avg);\n"
                "    third = soldier->hp / 3;\n"
                "    for (i = PLAYER_CHARACTER_TABLE_COUNT; i != PLAYER_CHARACTER_TABLE_COUNT + 120; ++i) {\n"
                "        u32 rank = (u8)func_00040FF4(0, (s32)i);\n"
                "        u16 hp = soldier->max_hp;\n"
                "        if (rank < 3) hp = (u16)(third * rank);\n"
                "        g_player_soldier_hp_table[i] = hp;\n"
                "        D_80191010[i] = 0;\n"
                "    }\n"
                "    g_player_soldier_hp_table[99] = soldier->max_hp;\n"
                "    inventory_recount_equipped();\n"
                "}\n";
            addBodyReplace(composer, "builtin:day_night:world_body", worldUnit,
                           "func_0007e2e4", std::move(body));
        }
        manifest.dayNightTransforms = dn.json();
    }

    // -------------------------------------------------------------------------
    // 2. Independent Scenario Members (00195410 -> Wave A when !expandedArmies)
    // -------------------------------------------------------------------------
    if (options.independentScenarioMembers && !options.expandedArmies) {
        const QString scenUnit = "src/overlays/scenario/loader_00195410/scenario_stage_setup.c";
        addBodyReplace(
            composer, "builtin:scenarios:independent_member", scenUnit, "func_0019554C",
            "{\n"
            "    u8 source_index = (u8)source_index_word;\n"
            "    CharacterRecord *record;\n"
            "    const u8 *raw = (const u8 *)source;\n"
            "    const u8 *spec;\n"
            "    int offset, member;\n"
            "    u8 cls, copy;\n"
            "    record = (force_scenario_roster || source_index >= 30)\n"
            "                 ? &g_scenario_character_records[record_index]\n"
            "                 : &g_player_character_records[record_index].record;\n"
            "    offset = template_member == 0 ? 0 : template_member == 1 ? 7 : 16;\n"
            "    spec = raw + offset;\n"
            "    if (template_member && raw[25] == 'L' && raw[26] == 'S') {\n"
            "        member = 1;\n"
            "        while (member < 5 && g_squad_records[source_index].members[member]) ++member;\n"
            "        if (member < 5) {\n"
            "            offset = (raw[25 + member * 2] << 8) | raw[26 + member * 2];\n"
            "            spec = raw + offset * 35;\n"
            "        }\n"
            "    }\n"
            "    cls = spec[0];\n"
            "    record->primary_class_id = cls;\n"
            "    copy = g_class_records[cls].related_class_id;\n"
            "    record->secondary_class_id = copy ? copy : cls;\n"
            "    character_init_stats_to_level(record, (u8)(D_801F1035[0] + spec[1]));\n"
            "    record->equipment_slot_0 = 0;\n"
            "    record->equipment_slot_1 = 0;\n"
            "    record->equipment_slot_2 = 0;\n"
            "    record->equipment_slot_3 = 0;\n"
            "    scenario_apply_equipment_category_override((s16)((spec[2] << 8) | spec[3]), record);\n"
            "    scenario_apply_equipment_category_override((s16)((spec[4] << 8) | spec[5]), record);\n"
            "    record->fatigue = 0;\n"
            "    record->status_flags = template_member == 0 ? 0x82 : 0x80;\n"
            "    character_assign_name(force_scenario_roster != 0 || source_index >= 30, (u8)record_index);\n"
            "    if (stage_is_id_3f_to_42() && source_index == 30 && template_member == 0) {\n"
            "        bzero(record->name, sizeof(record->name));\n"
            "        strcpy_0002c950(record->name, (const u8 *)g_func_0019554C_string);\n"
            "    }\n"
            "    if (!force_scenario_roster && source_index < 30) {\n"
            "        CharacterRecord56 *player = (CharacterRecord56 *)record;\n"
            "        player->field_34 = record_index;\n"
            "        player->experience = player->field_36 = player->field_37 = 0;\n"
            "    }\n"
            "}\n");
        manifest.scenarioMembers = true;
    }

    // -------------------------------------------------------------------------
    // 3. Independent Training Constructor (0023a3a0 -> Wave A when !expandedArmies)
    // -------------------------------------------------------------------------
    if (options.independentTraining && !options.expandedArmies) {
        const QString trainUnit = "src/lib/loader_0023a3a0/battle_scenario_squad_setup.c";
        QByteArray helpers =
            "typedef struct { u8 class_id; s8 level_delta; u8 first_high, first_low, second_high, second_low; } LcTrainingMember;\n"
            "typedef union {\n"
            "    u8 raw[0x23];\n"
            "    struct {\n"
            "        LcTrainingMember leader; u8 position;\n"
            "        LcTrainingMember second; u8 second_positions[3];\n"
            "        LcTrainingMember third; u8 third_positions[3];\n"
            "        u8 signature[2], links[8];\n"
            "    } lineup;\n"
            "} LcTrainingRow;\n"
            "static int lc_training_strongest_level(const SquadRecord *unit)\n"
            "{\n"
            "    int slot, maximum = 0;\n"
            "    for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; ++slot) {\n"
            "        u8 id = unit->members[slot];\n"
            "        if (id && id < PLAYER_CHARACTER_TABLE_COUNT) {\n"
            "            int level = g_player_character_records[id].record.level;\n"
            "            if (level > maximum) maximum = level;\n"
            "        }\n"
            "    }\n"
            "    return maximum < 99 ? maximum : 99;\n"
            "}\n"
            "static int lc_training_load_opponents(LcTrainingRow *rows)\n"
            "{\n"
            "    ResourceArchiveInput input = D_801D16B0.input;\n"
            "    ResourceArchiveRequest request = D_801D16B0.request;\n"
            "    int id = D_80197B60 ? (D_80197B60 & 32767) : ((D_80193670 << 8) | D_80193671);\n"
            "    u32 *link = (u32 *)resource_dma_read(0, 0x021ae74c);\n"
            "    u32 key = *link;\n"
            "    const LcTrainingRow *source;\n"
            "    int independent, slot, count = 1;\n"
            "    resource_free(link);\n"
            "    input.size = resource_read_header_size(key);\n"
            "    input.buffer = resource_dma_read(0, key);\n"
            "    request.record_index = 0;\n"
            "    boot_resource_archive_load_many(&input, &request, 1);\n"
            "    resource_free(input.buffer);\n"
            "    source = &((const LcTrainingRow *)request.buffer)[id];\n"
            "    memcpy_aligned(rows, source, sizeof(*rows));\n"
            "    independent = rows->lineup.signature[0] == 'L' && rows->lineup.signature[1] == 'S';\n"
            "    if (independent) {\n"
            "        for (slot = 0; slot < 3; ++slot) {\n"
            "            count += rows->lineup.second_positions[slot] != 0;\n"
            "            count += rows->lineup.third_positions[slot] != 0;\n"
            "        }\n"
            "        if (count < 2 || count > SQUAD_MEMBER_SLOT_COUNT)\n"
            "            independent = -1;\n"
            "        else\n"
            "            memcpy_aligned(rows + 1, source + 1, (count - 1) * sizeof(*rows));\n"
            "    }\n"
            "    resource_free(request.buffer);\n"
            "    return independent;\n"
            "}\n"
            "static int lc_training_create_member(const LcTrainingMember *member, int level)\n"
            "{\n"
            "    int id;\n"
            "    if (member->class_id == 1) {\n"
            "        BattleSoldierPool *pool = &g_scenario_soldier_pool;\n"
            "        for (id = 0; id < 120 && (pool->status_flags[id] & 1); ++id) {}\n"
            "        if (id == 120) return 0;\n"
            "        pool->hp[id] = pool->max_hp;\n"
            "        pool->status_flags[id] = 1;\n"
            "        return id + PLAYER_CHARACTER_TABLE_COUNT;\n"
            "    }\n"
            "    for (id = 1; id < 99 && g_scenario_character_records[id].primary_class_id; ++id) {}\n"
            "    if (id == 99) return 0;\n"
            "    character_build_from_class(&g_scenario_character_records[id], member->class_id,\n"
            "                               level + member->level_delta,\n"
            "                               (member->first_high << 8) | member->first_low,\n"
            "                               (member->second_high << 8) | member->second_low);\n"
            "    return id;\n"
            "}\n";
        addTransform(composer, "builtin:training:decls", trainUnit, {},
                     {{"void story_event_free_programs(void);",
                       "void story_event_free_programs(void);\n" + helpers}});
        addBodyReplace(
            composer, "builtin:training:constructor", trainUnit,
            "battle_build_side_one_squad_from_template",
            "{\n"
            "    LcTrainingRow rows[SQUAD_MEMBER_SLOT_COUNT];\n"
            "    SquadRecord *out = &g_squad_records[SQUAD_RECORD_COUNT];\n"
            "    int group, slot, count = 0, independent, level;\n"
            "    u8 selector = D_80193672;\n"
            "    if (g_battle_side1_source.squad_index == SQUAD_RECORD_COUNT) return;\n"
            "    independent = lc_training_load_opponents(rows);\n"
            "    if (independent < 0) return;\n"
            "    g_battle_side1_source.squad_index = SQUAD_RECORD_COUNT;\n"
            "    level = lc_training_strongest_level(&g_squad_records[g_battle_side0_source.squad_index]);\n"
            "    bzero(g_scenario_character_records, 99 * sizeof(CharacterRecord));\n"
            "    bzero(&g_scenario_soldier_pool, sizeof(BattleSoldierPool));\n"
            "    g_scenario_soldier_pool.total_count = g_scenario_soldier_pool.reserve_count = 120;\n"
            "    character_build_from_class(&g_scenario_character_records[0], 1, level, 0, 0);\n"
            "    g_scenario_soldier_pool.max_hp = g_scenario_character_records[0].max_hp;\n"
            "    bzero(out, sizeof(*out));\n"
            "    for (group = 0; group < 3; ++group) {\n"
            "        const LcTrainingMember *member = group == 0 ? &rows->lineup.leader :\n"
            "                                         group == 1 ? &rows->lineup.second : &rows->lineup.third;\n"
            "        const u8 *positions = group == 0 ? &rows->lineup.position :\n"
            "                              group == 1 ? rows->lineup.second_positions : rows->lineup.third_positions;\n"
            "        if (group && !member->class_id) continue;\n"
            "        for (slot = 0; slot < (group ? 3 : 1); ++slot) {\n"
            "            int id;\n"
            "            if (group && !positions[slot]) continue;\n"
            "            if (count >= SQUAD_MEMBER_SLOT_COUNT) return;\n"
            "            id = lc_training_create_member(independent ? &rows[count].lineup.leader : member, level);\n"
            "            if (!id) return;\n"
            "            out->members[count] = id;\n"
            "            out->positions[count] = positions[slot] - 1;\n"
            "            if (!count) {\n"
            "                if (id < PLAYER_CHARACTER_TABLE_COUNT)\n"
            "                    g_scenario_character_records[id].status_flags = CHARACTER_STATUS_SQUAD_LEADER;\n"
            "                out->flags = 0x81;\n"
            "                out->field_0C = selector;\n"
            "            }\n"
            "            ++count;\n"
            "        }\n"
            "    }\n"
            "    if (g_battle_clash_descriptor.flags & 8) {\n"
            "        D_801936A8 = 0x44;\n"
            "        story_event_reload_programs();\n"
            "        func_0004813C(8);\n"
            "        story_event_free_programs();\n"
            "    }\n"
            "}\n");
        manifest.trainingConstructor = true;
    }

    // -------------------------------------------------------------------------
    // 4. Leader Affinity (0022a280/battle_roster_rules_and_modifiers.c -> Wave A)
    // -------------------------------------------------------------------------
    if (options.relocateLeaderAffinity) {
        const bool fixPetrifiedLeader =
            tools.bugfixes().isEnabled("fix_leader_affinity_fallthrough_and_petrify");
        const QString affUnit = "src/battle/loader_0022a280/battle_roster_rules_and_modifiers.c";
        addTransform(
            composer, "builtin:leader_affinity:decls", affUnit, {},
            {{"#include \"game/equipment_data.h\"",
              "#include \"game/equipment_data.h\"\n"
              "typedef struct {\n"
              "    char signature[8];\n"
              "    u32 bytes, groups;\n"
              "    u8 reserved[48];\n"
              "    u8 membership[256];\n"
              "    s8 bonuses[1];\n"
              "} LcAffinityData;\n"
              "extern const LcAffinityData lc_affinity_data;\n"}});
        QByteArray body;
        body += "{\n"
                "    BattleRosterRecord *leader = battle_actor_is_side_zero(u)\n"
                "        ? (BattleRosterRecord *)battle_roster_find_first_side_zero_with_flag_9()\n"
                "        : (BattleRosterRecord *)battle_roster_find_first_side_one_with_flag_9();\n"
                "    u32 leader_cls, member_cls, group;\n";
        if (fixPetrifiedLeader) {
            body += "    if (battle_actor_is_absent_or_has_flag_0(leader) || battle_actor_has_flag_1(leader))\n"
                    "        return 0;\n";
        } else {
            body += "    if (battle_actor_is_absent_or_has_flag_0(leader) || battle_actor_has_flag_1(u))\n"
                    "        return 0;\n";
        }
        body += "    leader_cls = leader->secondary_class_id.word;\n"
                "    member_cls = u->secondary_class_id.word;\n"
                "    if (leader_cls == CLASS_ID_NONE || leader_cls >= 256 || member_cls >= 256)\n"
                "        return 0;\n"
                "    group = lc_affinity_data.membership[member_cls];\n"
                "    if (group >= lc_affinity_data.groups)\n"
                "        return 0;\n"
                "    return lc_affinity_data.bonuses[leader_cls * lc_affinity_data.groups + group];\n"
                "}\n";
        addBodyReplace(composer, "builtin:leader_affinity:body", affUnit,
                       "battle_compute_leader_class_bonus", std::move(body));
    }

    // -------------------------------------------------------------------------
    // 5. Weapon Types (6 TUs across 00040e80, 001977e0, 00087200 -> Wave A)
    // -------------------------------------------------------------------------
    if (options.relocateWeaponTypes) {
        // 5a. 00040e80/item_and_equipment_queries.c: equipment_is_weapon + equipment_find_weapon
        {
            const QString eqUnit = "src/engine/item_and_equipment_queries.c";
            addBodyReplace(
                composer, "builtin:weapon_types:is_weapon", eqUnit, "equipment_is_weapon",
                "{\n"
                "    u32 type = g_equipment_table[(u16)equipment_id].category;\n"
                "    return (type - 1U < 13U) | (type == 24U) | (type - 26U < 229U);\n"
                "}\n");
            addBodyReplace(
                composer, "builtin:weapon_types:find_weapon", eqUnit, "equipment_find_weapon",
                "{\n"
                "    if (equipment_is_weapon(item0)) return (u16)item0;\n"
                "    if (equipment_is_weapon(item1)) return (u16)item1;\n"
                "    if (equipment_is_weapon(item2)) return (u16)item2;\n"
                "    if (equipment_is_weapon(item3)) return (u16)item3;\n"
                "    return 0;\n"
                "}\n");
        }
        // 5b. 001977e0/shop_equipment_category_index.c: func_0019B1B0
        {
            const QString catUnit = "src/lib/shop_equipment_category_index.c";
            addTransform(composer, "builtin:weapon_types:shop_cat_decls", catUnit, {},
                         {{"#include \"common/types.h\"",
                           "#include \"common/types.h\"\n"
                           "extern u8 D_8018C410[][32];\n"
                           "extern u8 lc_type_groups[256];"}});
            addBodyReplace(
                composer, "builtin:weapon_types:shop_cat_body", catUnit, "func_0019B1B0",
                "{\n"
                "    return lc_type_groups[D_8018C410[equipment_id][0]];\n"
                "}\n");
        }
        // 5c. 001977e0/shop_sort_equipment_by_category_and_price.c: func_0019B800
        {
            const QString sortUnit = "src/lib/shop_sort_equipment_by_category_and_price.c";
            addTransform(composer, "builtin:weapon_types:shop_sort_decls", sortUnit, {},
                         {{"#include \"game/shop_price_interface.h\"",
                           "#include \"game/shop_price_interface.h\"\n"
                           "extern u8 func_0019B1B0(u32 equipment_id);"}});
            addBodyReplace(
                composer, "builtin:weapon_types:shop_sort_body", sortUnit, "func_0019B800",
                "{\n"
                "    s32 first, second, start, category_first;\n"
                "    u8 *category_count;\n"
                "    u32 *price_entries, special_id;\n"
                "    for (category_first = 0; category_first < count - 1; category_first++) {\n"
                "        for (first = category_first + 1; first < count; first++) {\n"
                "            u32 first_category = func_0019B1B0(D_8021A010[category_first]);\n"
                "            u32 second_category = func_0019B1B0(D_8021A010[first]);\n"
                "            if (second_category < first_category) {\n"
                "                u32 temporary = D_8021A010[category_first];\n"
                "                D_8021A010[category_first] = D_8021A010[first];\n"
                "                D_8021A010[first] = temporary;\n"
                "            }\n"
                "        }\n"
                "    }\n"
                "    start = 0;\n"
                "    price_entries = D_8021A010;\n"
                "    special_id = 250;\n"
                "    category_count = D_8021A114;\n"
                "    do {\n"
                "        if (*category_count != 0) {\n"
                "            for (first = 0; first < *category_count - 1; first++) {\n"
                "                for (second = first + 1; second < *category_count; second++) {\n"
                "                    s32 first_price, second_price;\n"
                "                    u32 item_id = price_entries[start + first];\n"
                "                    if (item_id == special_id)\n"
                "                        first_price = func_0019BD14();\n"
                "                    else\n"
                "                        first_price = D_8018C414[item_id][0];\n"
                "                    item_id = price_entries[second + start];\n"
                "                    if (item_id == special_id)\n"
                "                        second_price = func_0019BD14();\n"
                "                    else\n"
                "                        second_price = D_8018C414[item_id][0];\n"
                "                    if (second_price < first_price) {\n"
                "                        u32 temporary = price_entries[start + first];\n"
                "                        price_entries[start + first] = price_entries[second + start];\n"
                "                        price_entries[second + start] = temporary;\n"
                "                    }\n"
                "                }\n"
                "            }\n"
                "        }\n"
                "        start += *category_count;\n"
                "        category_count++;\n"
                "    } while ((s32)category_count < (s32)(D_8021A114 + 6));\n"
                "}\n");
        }
        // 5d. 00087200/army_org_inventory_trade_and_squad_panels.c: D_801EE404 -> lc_weapon_type_labels
        {
            const QString invUnit = "src/ui/dma_00087200/army_org_inventory_trade_and_squad_panels.c";
            addTransform(composer, "builtin:weapon_types:army_labels_decls", invUnit, {},
                         {{"extern s8 *D_801EE404[];",
                           "extern s8 *D_801EE404[];\n"
                           "extern s8 *lc_weapon_type_labels[];\n"
                           "#define D_801EE404 lc_weapon_type_labels"}});
        }
        // 5e. 001977e0/shop_draw_item_and_equipment_details.c: D_802130A0.labels -> lc_weapon_type_labels
        {
            const QString shopDetUnit = "src/lib/shop_draw_item_and_equipment_details.c";
            addTransform(composer, "builtin:weapon_types:shop_labels_decls", shopDetUnit, {},
                         {{"extern const char *const D_80213140[];",
                           "extern const char *const D_80213140[];\n"
                           "extern const char *const lc_weapon_type_labels[];"}});
            addTransform(composer, "builtin:weapon_types:shop_labels_body", shopDetUnit,
                         "func_001994B4",
                         {{"D_802130A0.labels[equipment_get_category(argument_item) - 1]",
                           "lc_weapon_type_labels[equipment_get_category(argument_item)]"}});
        }
        // 5f. 00040e80/panel_text_input_and_motion.c: weapon type help key 0x01DE39DA (line 778)
        {
            const QString panelUnit = "src/engine/panel_text_input_and_motion.c";
            addTransform(composer, "builtin:weapon_types:help_decls", panelUnit, {},
                         {{"static TextBanks D_80190E4C = {{",
                           "extern unsigned char lc_weapon_type_help_key[];\n"
                           "static TextBanks D_80190E4C = {{"}});
            addTransform(composer, "builtin:weapon_types:help_body", panelUnit,
                         "panel_expand_text_substitutions",
                         {{"func_000559f8(output, 0x01DE39DA, equipment_get_category(D_801939DE) + 76);",
                           "func_000559f8(output, (s32)lc_weapon_type_help_key, equipment_get_category(D_801939DE) + 76);"}});
        }
    }

    // -------------------------------------------------------------------------
    // 6. Descriptions (all 5 banks + expandedClasses routing -> Wave A)
    // -------------------------------------------------------------------------
    const bool waveAPanelText =
        options.relocateItemText || options.relocateClassText || options.relocateConsumableText ||
        options.relocateActionText || options.relocateLocationText || options.expandedClasses ||
        options.relocateWeaponTypes;
    if (waveAPanelText) {
        const QString panelUnit = "src/engine/panel_text_input_and_motion.c";
        QByteArray decls;
        if (options.relocateItemText) decls += "extern unsigned char lc_text_key_items[];\n";
        if (options.relocateClassText) decls += "extern unsigned char lc_text_key_classes[];\n";
        if (options.relocateConsumableText) decls += "extern unsigned char lc_text_key_consumables[];\n";
        if (options.relocateActionText) decls += "extern unsigned char lc_text_key_actions[];\n";
        if (options.relocateLocationText) decls += "extern unsigned char lc_text_key_locations[];\n";
        if (options.expandedArmies) decls += "extern int lc_enemy_is_soldier(unsigned int handle);\n";
        if (!decls.isEmpty()) {
            addTransform(composer, "builtin:descriptions:decls", panelUnit, {},
                         {{"static TextBanks D_80190E4C = {{", decls + "static TextBanks D_80190E4C = {{"}});
        }

        QVector<ShiftableAnchoredEdit> substEdits;
        if (options.relocateItemText)
            substEdits.append({"0x01DE0090", "(s32)lc_text_key_items", true});
        if (options.relocateConsumableText)
            substEdits.append({"0x01DE31CA", "(s32)lc_text_key_consumables", true});
        if (options.relocateClassText)
            substEdits.append({"0x01DE45D4", "(s32)lc_text_key_classes", true});
        if (options.relocateActionText)
            substEdits.append({"0x01DE67C2", "(s32)lc_text_key_actions", true});
        if (options.expandedArmies)
            substEdits.append(ShiftableAnchoredEdit{"selected_index < 100",
                               "!(pool ? lc_enemy_is_soldier(selected_index) : selected_index >= 100)"});
        if (!substEdits.isEmpty()) {
            addTransform(composer, "builtin:descriptions:subst", panelUnit,
                         "panel_expand_text_substitutions", std::move(substEdits));
        }

        QByteArray bankAssigns;
        if (options.relocateItemText) bankAssigns += "    banks.key[0] = (s32)lc_text_key_items;\n";
        if (options.relocateConsumableText) bankAssigns += "    banks.key[3] = (s32)lc_text_key_consumables;\n";
        if (options.relocateClassText) bankAssigns += "    banks.key[5] = (s32)lc_text_key_classes;\n";
        if (options.relocateLocationText) bankAssigns += "    banks.key[11] = (s32)lc_text_key_locations;\n";
        if (options.relocateActionText) bankAssigns += "    banks.key[15] = (s32)lc_text_key_actions;\n";
        QByteArray preLoad = bankAssigns;
        if (options.expandedClasses) {
            preLoad += "    if (bank == 5) {\n"
                       "        if (entry == 256) entry = 224;\n"
                       "        else if ((u32)entry - 165U < 91U) entry += 60;\n"
                       "    }\n";
        }
        if (!preLoad.isEmpty()) {
            addTransform(composer, "builtin:descriptions:func_000564d0", panelUnit,
                         "func_000564d0",
                         {{"    func_000559f8(original, banks.key[bank], entry);",
                           preLoad + "    func_000559f8(original, banks.key[bank], entry);"}});
        }
    }
    if (options.expandedClasses) {
        const QString helpUnit = "src/overlays/descriptor_09/stage_map_character_help.c";
        QVector<ShiftableAnchoredEdit> helpEdits;
        helpEdits.append(ShiftableAnchoredEdit{"    u8 class_id;\n    u8 secondary_class_id;",
                          "    u32 class_id;\n    u8 secondary_class_id;"});
        helpEdits.append(ShiftableAnchoredEdit{"class_id = 0xE0;", "class_id = 256;"});
        if (options.expandedArmies) {
            addTransform(composer, "builtin:descriptions:help_cap_decl", helpUnit, {},
                         {{"static s32 func_0015E498(u8 kind);",
                           "extern int lc_enemy_is_soldier(unsigned int handle);\n"
                           "static s32 func_0015E498(u8 kind);"}});
            helpEdits.append({"D_801F401F >= PLAYER_CHARACTER_TABLE_COUNT",
                              "((D_801F36A0 & 1) ? lc_enemy_is_soldier(D_801F401F) : D_801F401F >= PLAYER_CHARACTER_TABLE_COUNT)",
                              true});
        }
        addTransform(composer, "builtin:descriptions:func_0015E498", helpUnit,
                     "func_0015E498", std::move(helpEdits));
    }

    // -------------------------------------------------------------------------
    // 7. Category Icons (00087200/army_org_menu_controller.c -> Wave A)
    // -------------------------------------------------------------------------
    if (options.relocateCategoryIcons && !options.expandedClasses) {
        const QString armyUnit = "src/ui/dma_00087200/army_org_menu_controller.c";
        addTransform(composer, "builtin:category_icons:decls", armyUnit, {},
                     {{"#include \"common/bcopy.h\"",
                       "extern unsigned char lc_category_icon_key[];\n#include \"common/bcopy.h\""}});
        addTransform(composer, "builtin:category_icons:key", armyUnit, "army_org_update_menu",
                     {{"0x01DC873EU", "(u32)lc_category_icon_key"}});
    }

    // -------------------------------------------------------------------------
    // 8. Portraits (00040e80/class_sprite_loader.c -> Wave A)
    // -------------------------------------------------------------------------
    if (options.relocatePortraits) {
        const QString spriteUnit = "src/engine/class_sprite_loader.c";
        addTransform(composer, "builtin:portraits:decls", spriteUnit, {},
                     {{"void *class_load_sprite(",
                       "extern unsigned char lc_portrait_dir_key[];\nvoid *class_load_sprite("}});
        addTransform(composer, "builtin:portraits:class_load_sprite", spriteUnit, "class_load_sprite",
                     {{"0x1DFB6EA", "(u32)lc_portrait_dir_key", true}});
        QVector<ShiftableAnchoredEdit> becEdits{{"0x01DFB6EA", "(u32)lc_portrait_dir_key"}};
        if (options.relocateClasses) {
            becEdits.append({"[(unsigned char)identity]",
                             "[identity & 0x1FFU]", true});
        }
        addTransform(composer, "builtin:portraits:func_00045bec", spriteUnit, "func_00045bec",
                     std::move(becEdits));
    }

    // -------------------------------------------------------------------------
    // 9. Army Artwork (all 6 TUs -> Wave A, per-function so capacity functions stay untouched)
    // -------------------------------------------------------------------------
    if (options.relocateArmyArtwork) {
        struct ArmyTu {
            const char *unit;
            const char *incAnchor;
            const char *fn1;
            const char *fn2;
            bool hasBack;
            bool upperPad;
            bool suffixU;
        };
        static constexpr ArmyTu armyTus[] = {
            {"src/lib/loader_00079730/world_map_formation_and_font.c", "#include \"game/character_record.h\"",
             "world_map_init_formation_preview", nullptr, false, false, false},
            {"src/ui/dma_00087200/army_org_menu_controller.c", "#include \"common/bcopy.h\"",
             "army_org_update_menu", nullptr, false, true, true},
            {"src/overlays/descriptor_07/stage_map_squad_display.c", "#include \"common/bcopy.h\"",
             "func_0013581C", nullptr, false, true, false},
            {"src/overlays/scenario/loader_0018f100/scenario_site_item_exchange.c", "#include \"common/types.h\"",
             "func_00194F1C", nullptr, false, false, false},
            {"src/overlays/descriptor_10/battle_formation_panels.c", "#include \"common/bcopy.h\"",
             "func_0020934C", "func_002094F8", true, false, false},
            {"src/overlays/descriptor_16/shop_recovery_menu.c", "#include \"game/battle_image_record.h\"",
             "shop_recovery_load_menu_resources", nullptr, false, false, false},
        };
        for (const auto &tu : armyTus) {
            const QString unit = QString::fromLatin1(tu.unit);
            if (options.expandedClasses && unit.endsWith("army_org_menu_controller.c"))
                continue;
            QByteArray decls =
                "extern unsigned char lc_army_atlas_key_0[];\n"
                "extern unsigned char lc_army_atlas_key_2[];\n"
                "extern unsigned char lc_army_atlas_key_4[];\n";
            if (tu.hasBack) {
                decls +=
                    "extern unsigned char lc_army_atlas_key_1[];\n"
                    "extern unsigned char lc_army_atlas_key_3[];\n"
                    "extern unsigned char lc_army_atlas_key_5[];\n";
            }
            addTransform(composer, "builtin:army_artwork:decls:" + unit, unit, {},
                         {{QByteArray(tu.incAnchor), decls + QByteArray(tu.incAnchor), false}});
            auto lit = [&](const char *hex) -> QByteArray {
                return QByteArray(tu.upperPad ? "0x0" : "0x") + hex + (tu.suffixU ? "U" : "");
            };
            QVector<ShiftableAnchoredEdit> fnEdits;
            fnEdits.append({lit("1DBB2AC"), "(u32)lc_army_atlas_key_0", true});
            fnEdits.append({lit("1DC3320"), "(u32)lc_army_atlas_key_2", true});
            if (!unit.endsWith("scenario_site_item_exchange.c"))
                fnEdits.append({lit("1DB47A0"), "(u32)lc_army_atlas_key_4", true});
            if (tu.hasBack) {
                fnEdits.append({lit("1DBEF10"), "(u32)lc_army_atlas_key_1", true});
                fnEdits.append({lit("1DC5E6C"), "(u32)lc_army_atlas_key_3", true});
                fnEdits.append({lit("1DB7F5C"), "(u32)lc_army_atlas_key_5", true});
            }
            addTransform(composer, "builtin:army_artwork:" + QString::fromLatin1(tu.fn1),
                         unit, QString::fromLatin1(tu.fn1), fnEdits);
            if (tu.fn2) {
                addTransform(composer, "builtin:army_artwork:" + QString::fromLatin1(tu.fn2),
                             unit, QString::fromLatin1(tu.fn2), fnEdits);
            }
        }
    }

    // -------------------------------------------------------------------------
    // 10. Phase 2C: Consumable Effects & Effect Trees -> 100% Wave A
    // Reclaims ~19 KiB of permanent 4 MiB RAM from LCITEMD1 by keeping all 6
    // functions in their native shiftable scopes instead of duplicating them in LC05CLAS.
    // -------------------------------------------------------------------------
    if (options.relocateConsumableEffects || options.hasConsumableTrees) {
        const auto effects =
            project.consumableEffects() ? *project.consumableEffects()
                                        : ConsumableEffects::load(project.rom());
        const QString invUnit = "src/engine/inventory_and_roster.c";
        QByteArray invDecls;
        if (options.hasConsumableTrees) {
            invDecls =
                "extern const u16 lc_effect_parameters[15];\n"
                "extern int lc_tree_has(int);\n"
                "extern s32 lc_tree_effect(u8, s32, u16, u8);\n";
        } else {
            manifest.consumableEffects = effects.models();
            QByteArray paramInit;
            for (const auto &v : ConsumableEffects::definitions()) {
                const auto d = v.toObject();
                const auto m = effects.models()[d["key"].toString()].toObject();
                if (!paramInit.isEmpty())
                    paramInit += ", ";
                if (d["kind"] == "magnitude") {
                    paramInit += QByteArray::number(quint16(m["magnitude"].toInt()));
                } else {
                    const quint16 lo = quint16(qint16(m["minimum"].toInt()));
                    const quint16 width = quint16(m["maximum"].toInt() - m["minimum"].toInt() + 1);
                    paramInit += QByteArray::number(lo) + ", " + QByteArray::number(width);
                }
            }
            invDecls = "static const u16 lc_effect_parameters[15] = { " + paramInit + " };\n";
        }
        invDecls +=
            "static u16 *lc_item_stat(CharacterRecord *row, unsigned index)\n"
            "{\n"
            "    if (index == 0) return &row->strength;\n"
            "    if (index == 1) return &row->vitality;\n"
            "    if (index == 2) return &row->intelligence;\n"
            "    if (index == 3) return &row->mentality;\n"
            "    if (index == 4) return &row->agility;\n"
            "    return &row->dexterity;\n"
            "}\n";
        addTransform(composer, "builtin:consumable_effects:decls", invUnit, {},
                     {{"#include \"game/resident_names.h\"",
                       "#include \"game/resident_names.h\"\n" + invDecls}});

        QByteArray effBody =
            "{\n"
            "    CharacterRecord *character = &g_player_character_records[target_index].record;\n"
            "    u16 amount;\n"
            "    s32 current, maximum, parameter;\n"
            "    u16 *stat;\n"
            "    u8 *byte_stat;\n";
        if (options.hasConsumableTrees) {
            effBody +=
                "    if (lc_tree_has(item_id))\n"
                "        return lc_tree_effect(apply_effect, effect_value, item_id, target_index);\n";
        }
        effBody +=
            "    if (item_id >= 1 && item_id <= 3) {\n"
            "        amount = lc_effect_parameters[item_id - 1];\n"
            "        if (apply_effect) {\n"
            "            if (target_index >= PLAYER_CHARACTER_TABLE_COUNT) {\n"
            "                u16 step = D_80190F82.pool.maximum / 3U;\n"
            "                s32 segment_size = (u16)(D_80190F82.pool.maximum / 3U);\n"
            "                s16 remaining = D_80190F82.pool.values[target_index - PLAYER_CHARACTER_TABLE_COUNT];\n"
            "                s16 count = 0;\n"
            "                u16 limit;\n"
            "                if (!step)\n"
            "                    return amount;\n"
            "                while (remaining > 0) {\n"
            "                    remaining -= step;\n"
            "                    count++;\n"
            "                }\n"
            "                if (count >= 4)\n"
            "                    count = 3;\n"
            "                if ((u32)(u8)count >= 3)\n"
            "                    limit = D_80190F82.pool.maximum;\n"
            "                else\n"
            "                    limit = segment_size * (u8)count;\n"
            "                if (limit < g_player_soldier_hp_table[target_index] + amount)\n"
            "                    g_player_soldier_hp_table[target_index] = limit;\n"
            "                else\n"
            "                    g_player_soldier_hp_table[target_index] += amount;\n"
            "            } else if (character->hp != 0) {\n"
            "                if (character->max_hp < character->hp + effect_value)\n"
            "                    character->hp = character->max_hp;\n"
            "                else\n"
            "                    character->hp += effect_value;\n"
            "            }\n"
            "        }\n"
            "        return amount;\n"
            "    }\n"
            "    if (item_id == 4 || item_id == 5) {\n"
            "        amount = lc_effect_parameters[item_id - 1];\n"
            "        if (apply_effect && target_index < PLAYER_CHARACTER_TABLE_COUNT) {\n"
            "            if (character->fatigue - effect_value < 0)\n"
            "                character->fatigue = 0;\n"
            "            else\n"
            "                character->fatigue -= effect_value;\n"
            "        }\n"
            "        return amount;\n"
            "    }\n"
            "    if (item_id == 6) {\n"
            "        if (apply_effect) {\n"
            "            if (target_index >= PLAYER_CHARACTER_TABLE_COUNT)\n"
            "                D_80191010[target_index] &= 0xFB;\n"
            "            else\n"
            "                character->status_flags &= 0xFB;\n"
            "        }\n"
            "        return 0;\n"
            "    }\n"
            "    if (item_id == 7) {\n"
            "        maximum = character->max_hp;\n"
            "        if (apply_effect) {\n"
            "            if (maximum >= character->hp + effect_value)\n"
            "                character->hp += effect_value;\n"
            "            else\n"
            "                character->hp = character->max_hp;\n"
            "            character->status_flags &= 0xFB;\n"
            "        }\n"
            "        return maximum;\n"
            "    }\n"
            "    if (item_id == 9) {\n"
            "        if (!apply_effect) {\n"
            "            rand();\n"
            "            return 1;\n"
            "        }\n"
            "        character_apply_level_up(character);\n"
            "        return 0;\n"
            "    }\n"
            "    if (item_id < 10 || item_id > 19)\n"
            "        return 0;\n"
            "    if (item_id == 10) {\n"
            "        parameter = 5;\n"
            "        stat = &character->max_hp;\n"
            "    } else if (item_id <= 16) {\n"
            "        parameter = 7;\n"
            "        stat = lc_item_stat(character, item_id - 11);\n"
            "    } else {\n"
            "        parameter = 9 + (item_id - 17) * 2;\n"
            "    }\n"
            "    if (!apply_effect)\n"
            "        return rand() % (s32)lc_effect_parameters[parameter + 1] +\n"
            "               (s16)lc_effect_parameters[parameter];\n"
            "    if (item_id <= 16) {\n"
            "        current = *stat;\n"
            "        maximum = 999;\n"
            "    } else {\n"
            "        byte_stat = item_id == 19 ? &character->luck : &character->alignment;\n"
            "        current = *byte_stat;\n"
            "        maximum = 100;\n"
            "    }\n"
            "    current += (s16)effect_value;\n"
            "    if (current > maximum)\n"
            "        current = maximum;\n"
            "    else if (current < 0)\n"
            "        current = 0;\n"
            "    if (item_id <= 16)\n"
            "        *stat = current;\n"
            "    else\n"
            "        *byte_stat = current;\n"
            "    return 0;\n"
            "}\n";
        addBodyReplace(composer, "builtin:consumable_effects:body", invUnit,
                       "func_00041098", std::move(effBody));
    }

    if (options.hasConsumableTrees) {
        // 10b. Army Org selection flags: func_000c4650
        {
            const QString selUnit = "src/ui/dma_00087200/army_org_selection_flags.c";
            addTransform(composer, "builtin:consumable_tree:sel_decls", selUnit, {},
                         {{"#include \"game/scenario_item_effect.h\"",
                           "#include \"game/scenario_item_effect.h\"\n"
                           "extern void lc_tree_context(int);\n"
                           "extern int lc_tree_has(int);\n"
                           "extern int lc_tree_allowed(int, int, int);"}});
            addTransform(
                composer, "builtin:consumable_tree:000c4650", selUnit, "func_000c4650",
                {{"    u8 capped;\n",
                  "    u8 capped;\n"
                  "    lc_tree_context(0);\n"
                  "    if (lc_tree_has(item_id)) {\n"
                  "        if (item_get_target_mode(item_id) == 1) {\n"
                  "            for (index = 0; index < ARMY_ORG_MEMBER_INIT_COUNT; index++) {\n"
                  "                u8 *f = &ARMY_ORG_WORKSPACE->members[index].flags;\n"
                  "                if (index && !(*f & ARMY_ORG_FLAG_LOCKED) &&\n"
                  "                    (index >= PLAYER_CHARACTER_TABLE_COUNT ||\n"
                  "                     g_player_character_records[index].record.secondary_class_id) &&\n"
                  "                    lc_tree_allowed(item_id, index, 0)) {\n"
                  "                    *f &= 0x7F;\n"
                  "                    available++;\n"
                  "                } else {\n"
                  "                    *f |= 0x80;\n"
                  "                }\n"
                  "            }\n"
                  "        } else {\n"
                  "            for (index = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {\n"
                  "                ArmyOrgSquad *sq = &ARMY_ORG_WORKSPACE->squads[index];\n"
                  "                int j, ok = 0;\n"
                  "                if (sq->leader == ARMY_ORG_EMPTY_SLOT) continue;\n"
                  "                for (j = 0; j < ARMY_ORG_SQUAD_FORMATION_SLOTS; j++)\n"
                  "                    if (sq->members[j] != ARMY_ORG_EMPTY_SLOT &&\n"
                  "                        lc_tree_allowed(item_id, sq->members[j], 0))\n"
                  "                        ok = 1;\n"
                  "                if (ok && !(sq->flags & ARMY_ORG_FLAG_LOCKED)) {\n"
                  "                    sq->flags &= 0x7F;\n"
                  "                    available++;\n"
                  "                } else {\n"
                  "                    sq->flags |= 0x80;\n"
                  "                }\n"
                  "            }\n"
                  "        }\n"
                  "        return available;\n"
                  "    }\n"}});
        }

        // 10c. Army Org item use menu: army_org_update_item_use_menu (0x0c9850)
        {
            const QString armyInvUnit = "src/ui/dma_00087200/army_org_menu_input_and_inventory.c";
            addTransform(composer, "builtin:consumable_tree:army_inv_decls", armyInvUnit, {},
                         {{"s32 func_00041098(u8 apply_effect, s32 effect_value, u16 item_id, u8 target_index);",
                           "s32 func_00041098(u8 apply_effect, s32 effect_value, u16 item_id, u8 target_index);\n"
                           "extern int lc_tree_has(int);\n"
                           "extern int lc_tree_prepare(int, int, int, int);\n"
                           "extern void lc_item_visual_select(int, u8 *, u8 *);"}});
            addTransform(
                composer, "builtin:consumable_tree:000c9850", armyInvUnit,
                "army_org_update_item_use_menu",
                {{"            result = func_00041098(0, 0, item, item_state[0x18B]);",
                  "            lc_item_visual_select(item, (u8 *)INVENTORY(item_state)->resources[0], (u8 *)INVENTORY(item_state)->resources[1]);\n"
                  "            result = func_00041098(0, 0, item, item_state[0x18B]);"},
                 {"        entry = ROW_INDEX(initial, selection->position);\n\n        item = g_item_inventory[entry].field00;\n",
                  "        entry = ROW_INDEX(initial, selection->position);\n\n        item = g_item_inventory[entry].field00;\n"
                  "        lc_item_visual_select(item, (u8 *)INVENTORY(g_army_org_workspace)->resources[0], (u8 *)INVENTORY(g_army_org_workspace)->resources[1]);\n"},
                 {"                        s32 result = func_00041098(0, 0, item, members[0x18B]);\n"
                  "                        u8 *result_base = g_army_org_workspace;",
                  "                        s32 result;\n"
                  "                        u8 *result_base;\n"
                  "                        if (lc_tree_has(item)) {\n"
                  "                            if (item_get_target_mode(item) == 1)\n"
                  "                                result = output ? 0 : lc_tree_prepare(item, members[0x18B], 0, 1);\n"
                  "                            else\n"
                  "                                result = lc_tree_prepare(item, ((ArmyOrgWorkspace *)group_members)->squads[0].members[value], 0, 1);\n"
                  "                        } else {\n"
                  "                            result = func_00041098(0, 0, item, members[0x18B]);\n"
                  "                        }\n"
                  "                        result_base = g_army_org_workspace;"}});
        }

        // 10d. Stage Map item use menu, preview panel & eligibility: 001a9290
        {
            const QString stageItemUnit =
                "src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c";
            addTransform(
                composer, "builtin:consumable_tree:stage_decls", stageItemUnit, {},
                {{"#include \"game/unit_record_lookup.h\"",
                  "#include \"game/unit_record_lookup.h\"\n"
                  "extern int lc_tree_has(int);\n"
                  "extern void lc_tree_context(int);\n"
                  "extern int lc_tree_allowed(int, int, int);\n"
                  "extern int lc_tree_prepare(int, int, int, int);\n"
                  "extern int lc_fixed_heal(int, int);\n"
                  "extern void lc_item_visual_select(int, u8 *, u8 *);\n"
                  "extern const u16 lc_effect_parameters[];\n"
                  "extern u8 *lc_item_map_pixels;\n"
                  "extern u8 *lc_item_map_palettes;"}});

            // scenario_is_item_target_eligible (0x1ad8cc): preserve native probe for Heal Pack (item 3).
            addTransform(
                composer, "builtin:consumable_tree:native_elig_helper", stageItemUnit, {},
                {{"u8 scenario_is_item_target_eligible(u16 item, u8 member, s32 group)",
                  "static u8 lc_native_map_item_allowed(u16 item, u8 member, s32 group)\n"
                  "{\n"
                  "    u8 eligible = 1;\n"
                  "    u8 *cursor;\n"
                  "    u8 *end;\n"
                  "    switch (item) {\n"
                  "    case 1:\n"
                  "    case 2:\n"
                  "        if (member < 100) {\n"
                  "            u16 current = g_player_character_records[member].record.hp;\n"
                  "            eligible = 0;\n"
                  "            if (current != 0 && !(g_player_character_records[member].record.status_flags & CHARACTER_STATUS_PETRIFIED))\n"
                  "                eligible = current < g_player_character_records[member].record.max_hp;\n"
                  "        } else {\n"
                  "            u8 segments = func_00040FF4(0, member);\n"
                  "            u16 total = D_80190F82.entries[0];\n"
                  "            u16 third = total / 3;\n"
                  "            s32 maximum = third * segments;\n"
                  "            u16 current;\n"
                  "            if (segments == 3) maximum += (u16)(total % 3);\n"
                  "            current = D_80190F82.entries[member - 99];\n"
                  "            eligible = 0;\n"
                  "            if (current != 0 && !(D_80191010[member] & 4))\n"
                  "                eligible = current < maximum;\n"
                  "        }\n"
                  "        break;\n"
                  "    case 3:\n"
                  "        cursor = D_801971F2[group].members;\n"
                  "        end = cursor + 5;\n"
                  "        do {\n"
                  "            if (*cursor != 0) {\n"
                  "                eligible = lc_native_map_item_allowed(1, *cursor, 0);\n"
                  "                if (eligible != 0) break;\n"
                  "            }\n"
                  "            cursor++;\n"
                  "        } while ((s32)cursor < (s32)end);\n"
                  "        break;\n"
                  "    case 6:\n"
                  "        eligible = (D_8021E3C8 >> 2) & 1;\n"
                  "        break;\n"
                  "    case 7:\n"
                  "        eligible = D_8021E3C4 == 0;\n"
                  "        break;\n"
                  "    case 9: case 10: case 11: case 12:\n"
                  "    case 13: case 14: case 15: case 16:\n"
                  "        if (member < 100) {\n"
                  "            if (item == 9) eligible = g_player_character_records[member].record.level < 99;\n"
                  "            else if (item == 10) eligible = g_player_character_records[member].record.max_hp < 999;\n"
                  "            else if (stage_map_get_stored_character_stat(0, member, item - 11) >= 999) return 0;\n"
                  "        } else { return 0; }\n"
                  "        break;\n"
                  "    case 17:\n"
                  "        eligible = 0;\n"
                  "        if (member < 100) eligible = g_player_character_records[member].record.alignment < 100;\n"
                  "        break;\n"
                  "    case 18:\n"
                  "        eligible = 0;\n"
                  "        if (member < 100) eligible = g_player_character_records[member].record.alignment != 0;\n"
                  "        break;\n"
                  "    case 19:\n"
                  "        eligible = member < 100;\n"
                  "        break;\n"
                  "    }\n"
                  "    return eligible;\n"
                  "}\n\n"
                  "u8 scenario_is_item_target_eligible(u16 item, u8 member, s32 group)"}});
            addBodyReplace(
                composer, "builtin:consumable_tree:001ad8cc", stageItemUnit,
                "scenario_is_item_target_eligible",
                "{\n"
                "    lc_tree_context(1);\n"
                "    if (lc_tree_has(item)) {\n"
                "        int i;\n"
                "        if (item_get_target_mode(item) == 2) {\n"
                "            for (i = 0; i < 5; i++)\n"
                "                if (lc_tree_allowed(item, D_801971F2[group].members[i], 1))\n"
                "                    return 1;\n"
                "            return 0;\n"
                "        }\n"
                "        return lc_tree_allowed(item, member, 1);\n"
                "    }\n"
                "    return lc_native_map_item_allowed(item, member, group);\n"
                "}\n");

            // func_001AD0E4 (0x1ad0e4): item preview panel
            addTransform(
                composer, "builtin:consumable_tree:001ad0e4", stageItemUnit, "func_001AD0E4",
                {{"    u32 stat_member, masked_member;\n"
                  "    switch (item) {",
                  "    u32 stat_member, masked_member;\n"
                  "    int custom = lc_tree_has(item);\n"
                  "    int amount = lc_fixed_heal(item, member);\n"
                  "    if (custom && amount < 0) {\n"
                  "        if (!lc_tree_allowed(item, member, 1))\n"
                  "            func_0004ef34(D_8021DF80, x + 0x10, y + 0x46);\n"
                  "        return;\n"
                  "    }\n"
                  "    switch (custom ? 1 : item) {"},
                 {"        invalid = eligible ^ 1;",
                  "        if (custom) eligible = lc_tree_allowed(item, member, 1);\n"
                  "        invalid = eligible ^ 1;"},
                 {"            if (item == 1) {\n"
                  "                if ((u16)current + 100 > (u16)cap)\n"
                  "                    next = cap;\n"
                  "                else\n"
                  "                    next = current + 100;\n"
                  "            } else {\n"
                  "                if ((u16)current + 300 > (u16)cap)\n"
                  "                    next = cap;\n"
                  "                else\n"
                  "                    next = current + 300;\n"
                  "            }",
                  "            if (!custom) amount = lc_effect_parameters[item - 1];\n"
                  "            next = current + amount > cap ? cap : current + amount;"}});

            // scenario_update_item_use_menu (0x1a9290)
            QVector<ShiftableAnchoredEdit> menuEdits;
            if (options.consumableCount > 45) {
                menuEdits.append(ShiftableAnchoredEdit{
                    "                if (*item >= 24) {",
                    "                if (*item >= 24 && !(*item >= 45 && lc_tree_has(*item) && "
                    "(item_get_target_mode(*item) == 1 || item_get_target_mode(*item) == 2))) {"});
            }
            menuEdits.append(ShiftableAnchoredEdit{
                "            if (result == 1) {\n"
                "                if (D_8019EE40 == 0) {",
                "            if (result == 1) {\n"
                "                lc_item_visual_select(*item, lc_item_map_pixels, lc_item_map_palettes);\n"
                "                if (D_8019EE40 == 0) {"});
            menuEdits.append(ShiftableAnchoredEdit{
                "                        D_8021E364 = func_00041098(0, 0, item_value, member);\n"
                "                        if (item_value < 4) {",
                "                        D_8021E364 = 0;\n"
                "                        if (lc_tree_has(item_value)) {\n"
                "                            if (item_get_target_mode(item_value) == 2) {\n"
                "                                for (i = 0; i < 5; i++) {\n"
                "                                    int id = D_801971F2[D_8021E3B4].members[i];\n"
                "                                    int amount = lc_tree_prepare(item_value, id, 1, 1);\n"
                "                                    scenario_init_item_effect_pair(item_value, D_8021E3B4, amount, i, id ? i : 255);\n"
                "                                }\n"
                "                            } else {\n"
                "                                D_8021E364 = lc_tree_prepare(item_value, member, 1, 1);\n"
                "                                scenario_init_item_effect_pair(item_value, D_8021E3B4, D_8021E364, 0, (u8)D_8021E3AA.field00);\n"
                "                            }\n"
                "                        } else if ((D_8021E364 = func_00041098(0, 0, item_value, member)), item_value < 4) {"});
            menuEdits.append(ShiftableAnchoredEdit{
                "            if (D_8021E3BE == 12 && (u32)(*item - 6) < 2) {",
                "            if (D_8021E3BE == 12 && !lc_tree_has(*item) && (u32)(*item - 6) < 2) {"});
            menuEdits.append(ShiftableAnchoredEdit{
                "                if (item_get_target_mode(*item) == 2) {",
                "                if (lc_tree_has(*item)) {\n"
                "                    u8 leader = D_801971F2[D_8021E3B4].members[0];\n"
                "                    u16 beforeHp = leader < 100 ? g_player_character_records[leader].record.hp : g_player_soldier_hp_table[leader];\n"
                "                    u8 beforeStone = (leader < 100 ? g_player_character_records[leader].record.status_flags : POOL_FLAG(leader)) & 4;\n"
                "                    if (item_get_target_mode(*item) == 2) {\n"
                "                        for (i = 0; i < 5; i++)\n"
                "                            func_00041098(1, 0, *item, D_801971F2[D_8021E3B4].members[i]);\n"
                "                    } else {\n"
                "                        func_00041098(1, 0, *item, *target);\n"
                "                    }\n"
                "                    if ((beforeHp == 0) != ((leader < 100 ? g_player_character_records[leader].record.hp : g_player_soldier_hp_table[leader]) == 0) ||\n"
                "                        beforeStone != ((leader < 100 ? g_player_character_records[leader].record.status_flags : POOL_FLAG(leader)) & 4)) {\n"
                "                        unit = g_map_unit_ptrs[D_801F3658];\n"
                "                        func_0010746C(unit);\n"
                "                        unit->words_7c[2] = -1;\n"
                "                        unit->words_7c[1] = -1;\n"
                "                        unit->bytes_90[2] = 0;\n"
                "                        unit->bytes_90[1] = 0;\n"
                "                        unit->bytes_b8[0] = 0;\n"
                "                        unit->flags &= 0xFF7FFFFF;\n"
                "                        unit->dest_pos[0] = unit->pos[0];\n"
                "                        unit->dest_pos[1] = unit->pos[1];\n"
                "                        unit->dest_pos[2] = unit->pos[2];\n"
                "                        unit->home_tile = unit->map_cell;\n"
                "                        unit->flags &= 0xFDFFFFFF;\n"
                "                    }\n"
                "                } else if (item_get_target_mode(*item) == 2) {"});
            addTransform(composer, "builtin:consumable_tree:001a9290", stageItemUnit,
                         "scenario_update_item_use_menu", menuEdits);
        }
    }
}

} // namespace lordly
