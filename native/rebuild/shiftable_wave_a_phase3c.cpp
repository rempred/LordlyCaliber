#include "rebuild/shiftable_wave_a.h"
#include "engine/project.h"
#include "engine/promotion.h"
#include "engine/rom.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/class_menu_layout.h"
#include "rebuild/compiler.h"
#include "rebuild/elf_linker.h"
#include "rebuild/new_campaign_runtime.h"
#include <QByteArray>
#include <QJsonArray>
#include <QString>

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
                    bool allowClobberLowerLayers = false,
                    ShiftableSourceContribution::Layer layer =
                        ShiftableSourceContribution::Layer::BuiltinFeature) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.symbol = symbol;
    c.layer = layer;
    c.kind = ShiftableSourceContribution::Kind::BodyReplace;
    c.replacement = std::move(body);
    c.allowClobberLowerLayers = allowClobberLowerLayers;
    composer.add(std::move(c));
}

QByteArray buildPromotionConfigPrelude(bool expanded, int classCount, bool familyTabs) {
    QByteArray header = expanded
                            ? ClassMenuLayout::buildLayout(classCount, familyTabs).cHeader
                            : readBuildFile(":/game/promotion/class_menu_config.h");
    header.replace("\r\n", "\n");
    header.replace("#include \"game/class_entry.h\"\n", "");
    header.replace("extern const ClassLine lc_class_lines[];\n",
                   "extern u16 g_class_change_table[];\n"
                   "#define lc_class_lines ((const ClassLine *)g_class_change_table)\n");
    header.replace("extern const u8 lc_bit_masks[];\n",
                   "extern u8 D_801EF370[];\n"
                   "#define lc_bit_masks D_801EF370\n");
    if (!expanded) {
        header.replace("extern u8 lc_discovery_flags[];\n",
                       "extern u8 g_unlocked_class_flags[];\n"
                       "#define lc_discovery_flags g_unlocked_class_flags\n");
        header.replace("extern u8 lc_named_class_map[];\n",
                       "extern const u8 D_801EF3B8[];\n"
                       "#define lc_named_class_map D_801EF3B8\n");
    }
    return header + "\n";
}

} // namespace

void composeWaveAPhase3C(const Project &project, ShiftableComposer &composer,
                         ShiftableManifest &manifest, const BuiltinShiftableOptions &options) {
    const auto tools = project.tools() ? *project.tools() : ToolSettings::load(project.rom());

    // -------------------------------------------------------------------------
    // 1. Class Runtime — Trap B1/B2/B3 + 4 calls + 4 portraitWords + fieldSprites + PersonalNames + Custom Story Flags
    // -------------------------------------------------------------------------
    if (options.relocateClasses) {
        manifest.classRuntime = true;

        // 1a. Trap B1: class_table_queries.c defines g_class_records[] in its own .data section.
        //     Redirect every internal getter unconditionally to extern lc_class_records[].
        {
            const QString classQueriesUnit = "src/engine/class_table_queries.c";
            addTransform(
                composer, "builtin:classes:relocated_queries_macro", classQueriesUnit, {},
                {{"#define RETURN_CLASS_FIELD(primary_id, secondary_id, field) \\\n"
                  "    int primary = (primary_id) & 0xFF; \\\n"
                  "    int alternate = (secondary_id) & 0xFF; \\\n"
                  "    if (g_class_records[primary].related_class_id == alternate) { \\\n"
                  "        return g_class_records[primary].field; \\\n"
                  "    } \\\n"
                  "    return g_class_records[alternate].field",
                  "extern CharacterClassRecord lc_class_records[];\n"
                  "#define RETURN_CLASS_FIELD(primary_id, secondary_id, field) \\\n"
                  "    int primary = (primary_id) & 0xFF; \\\n"
                  "    int alternate = (secondary_id) & 0xFF; \\\n"
                  "    if (lc_class_records[primary].related_class_id == alternate) { \\\n"
                  "        return lc_class_records[primary].field; \\\n"
                  "    } \\\n"
                  "    return lc_class_records[alternate].field"}});
            if (!tools.bugfixes().isEnabled("middle_row_attack_primary_class_lookup")) {
                addTransform(
                    composer, "builtin:classes:relocated_middle_row_attack", classQueriesUnit,
                    "class_get_middle_row_attack_id",
                    {{"related_class = g_class_records[primary_class_id & 0xFF].related_class_id;",
                      "related_class = lc_class_records[primary_class_id & 0xFF].related_class_id;"},
                     {"return ((CharacterClassRecord *)((u8 *)g_class_records + entry_offset))->middle_row_attack_id;",
                      "return ((CharacterClassRecord *)((u8 *)lc_class_records + entry_offset))->middle_row_attack_id;"}});
            }
        }

        // 1b. Trap B3: class_sprite_loader.c defines g_class_sprite_table[] in its own .data section.
        //     class_load_sprite reads roster appearances; func_00045bec reads dialogue appearances.
        {
            const QString spriteLoaderUnit = "src/engine/class_sprite_loader.c";
            addTransform(
                composer, "builtin:classes:relocated_sprite_table_decl", spriteLoaderUnit, {},
                {{"void *class_load_sprite(",
                  "extern ClassSpriteInfo lc_class_sprite_table[];\n"
                  "extern ClassSpriteInfo lc_dialogue_sprite_table[];\n"
                  "void *class_load_sprite("}});
            addTransform(
                composer, "builtin:classes:relocated_sprite_table_class", spriteLoaderUnit,
                "class_load_sprite",
                {{"g_class_sprite_table", "lc_class_sprite_table", true}});
            addTransform(
                composer, "builtin:classes:relocated_sprite_table_dialogue", spriteLoaderUnit,
                "func_00045bec",
                {{"g_class_sprite_table", "lc_dialogue_sprite_table", true}});
        }

        // 1c. 4 heap/secondary reset call owners (0x4e36c, 0x4e3bc, 0x1cf960, 0x1cf9c0)
        {
            const QString launchUnit = "src/engine/battle_and_cutscene_launch.c";
            addTransform(
                composer, "builtin:classes:launch_decls", launchUnit, {},
                {{"void func_00001314(void);",
                  "void func_00001314(void);\n"
                  "extern void lc_secondary_reset(void);\n"
                  "extern void lc_heap_reset(void *, u32);"}});
            addTransform(
                composer, "builtin:classes:launch_state2", launchUnit, "boot_scene_get_state_2",
                {{"    func_00001314();", "    lc_secondary_reset();"},
                 {"    resource_arena_init(D_80243DB0, BASE_RDRAM_END - (u32)D_80243DB0);",
                  "    lc_heap_reset(D_80243DB0, BASE_RDRAM_END - (u32)D_80243DB0);"}});
            addTransform(
                composer, "builtin:classes:launch_state8", launchUnit, "boot_scene_get_state_8",
                {{"    func_00001314();", "    lc_secondary_reset();"},
                 {"    resource_arena_init(D_80243DB0, BASE_RDRAM_END - (u32)D_80243DB0);",
                  "    lc_heap_reset(D_80243DB0, BASE_RDRAM_END - (u32)D_80243DB0);"}});
        }
        {
            const QString startUnit = "src/overlays/descriptor_15/campaign_start_menu_and_scene_resources.c";
            addTransform(
                composer, "builtin:classes:start_arena_decls", startUnit, {},
                {{"void func_00001314(void);",
                  "void func_00001314(void);\n"
                  "extern void lc_secondary_reset(void);\n"
                  "extern void lc_heap_reset(void *, u32);"}});
            addTransform(
                composer, "builtin:classes:start_arena_reset", startUnit,
                "campaign_reset_scene_resource_arena",
                {{"    func_00001314();", "    lc_secondary_reset();"},
                 {"    resource_arena_init(", "    lc_heap_reset("}});
            addTransform(
                composer, "builtin:classes:start_arena_reset2", startUnit, "func_001CF9C0",
                {{"    func_00001314();", "    lc_secondary_reset();"},
                 {"    resource_arena_init(", "    lc_heap_reset("}});
        }

        // 1d. PersonalNames (character_assign_name in 00040e80/inventory_and_roster.c)
        {
            const QString invUnit = "src/engine/inventory_and_roster.c";
            QByteArray decls = "extern char *lc_identity_names[];\n";
            if (options.expandedArmies)
                decls += "extern u8 lc_enemy_types[];\n";
            addTransform(
                composer, "builtin:classes:personal_names_decl", invUnit, {},
                {{"void character_assign_name(", decls + "void character_assign_name("}});
            QByteArray body =
                "{\n"
                "    u8 mode = (u8)table_mode;\n"
                "    int count = mode ? " +
                QByteArray(options.expandedArmies ? "256" : "100") +
                " : PLAYER_CHARACTER_TABLE_COUNT;\n"
                "    CharacterRecord *record;\n"
                "    const char *fixed;\n"
                "    int attempts = 32;\n"
                "    if ((int)record_index >= count)\n"
                "        return;\n"
                "    record = mode ? &g_scenario_character_records[record_index]\n"
                "                  : &g_player_character_records[record_index].record;\n"
                "    fixed = lc_identity_names[record->primary_class_id];\n"
                "    if (fixed) {\n"
                "        strcpy_0002c950(record->name, (const u8 *)fixed);\n"
                "        return;\n"
                "    }\n"
                "    while (attempts--) {\n"
                "        u32 name_bank = record->gender < 3 ? (u32)record->gender : 0U;\n"
                "        u8 *pool = resource_load_decompressed(((const u32 *)&g_resident_names.resources)[name_bank]);\n"
                "        u8 *chosen = pool;\n"
                "        int name_count = 256, skip, candidate;\n"
                "        if (!pool[0]) {\n"
                "            name_count = (int)(*(u32 *)(pool + 4));\n"
                "            chosen = pool + 8;\n"
                "        }\n"
                "        skip = rand() % name_count;\n"
                "        while (skip--)\n"
                "            while (*chosen++) {}\n"
                "        bzero(record->name, sizeof(record->name));\n"
                "        strcpy_0002c950(record->name, chosen);\n"
                "        resource_free(pool);\n"
                "        if (mode > 1)\n"
                "            return;\n"
                "        for (candidate = 1; candidate < count; ++candidate) {\n"
                "            CharacterRecord *other = mode ? &g_scenario_character_records[candidate]\n"
                "                                          : &g_player_character_records[candidate].record;\n";
            if (options.expandedArmies) {
                body +=
                    "            if (mode && lc_enemy_types[candidate] != 1)\n"
                    "                continue;\n";
            }
            body +=
                "            if (other != record && other->primary_class_id &&\n"
                "                !strcmp_0002c9e0(record->name, other->name))\n"
                "                break;\n"
                "        }\n"
                "        if (candidate == count)\n"
                "            return;\n"
                "    }\n"
                "}\n";
            addBodyReplace(composer, "builtin:classes:personal_names", invUnit,
                           "character_assign_name", std::move(body));
        }

        // 1d-bis. CRIT-A4: ovl_14 cutscene_find_character_by_class reads g_unique_character_names[primary]
        //         without bounds checking (for >= 184 hits reclaimed appearance RAM). Redirect to lc_identity_names.
        {
            const QString csHelperUnit = "src/overlays/descriptor_14/cutscene_scene_helpers.c";
            const QByteArray clsCountStr = QByteArray::number(std::clamp(options.classCount, 165, 255));
            addTransform(
                composer, "builtin:classes:ovl14_identity_decl", csHelperUnit, {},
                {{"#include \"game/cutscene_launch_buffers.h\"",
                  "#include \"game/cutscene_launch_buffers.h\"\nextern char *lc_identity_names[];"}});
            addTransform(
                composer, "builtin:classes:ovl14_identity_lookup", csHelperUnit,
                "cutscene_find_character_by_class",
                {{"    if (primary_class_id >= 0x54) {\n"
                  "        return g_unique_character_names[primary_class_id];\n"
                  "    }",
                  "    if ((u32)primary_class_id >= 0x54U && (u32)primary_class_id < " + clsCountStr + "U) {\n"
                  "        return lc_identity_names[primary_class_id];\n"
                  "    }"}});
        }
    }

    // 1e. Trap B2: item_and_equipment_queries.c defines g_equipment_table[] and D_8018E6CC[].
    //     Always redirect internal getters unconditionally when items or consumables relocate.
    {
        const QString itemQueriesUnit = "src/engine/item_and_equipment_queries.c";
        if (options.relocateItems) {
            addTransform(
                composer, "builtin:items:relocated_equipment_table", itemQueriesUnit, {},
                {{"#include \"game/resident_names.h\"",
                  "#include \"game/resident_names.h\"\n"
                  "extern const EquipmentRecord lc_equipment_table[];\n"
                  "#define g_equipment_table lc_equipment_table"},
                 {"const EquipmentRecord g_equipment_table[] = {",
                  "#undef g_equipment_table\n"
                  "const EquipmentRecord g_equipment_table[] = {"}});
        }
        if (options.relocateConsumables) {
            addTransform(
                composer, "builtin:consumables:relocated_item_table", itemQueriesUnit, {},
                {{"extern const ItemRecord D_8018E6CC[];",
                  "extern const ItemRecord D_8018E6CC[];\n"
                  "extern const ItemRecord lc_consumable_table[];\n"
                  "#define D_8018E6CC lc_consumable_table"},
                 {"const ItemRecord D_8018E6CC[] = {",
                  "#undef D_8018E6CC\n"
                  "const ItemRecord D_8018E6CC[] = {"}});
        }
    }

    // 1f. 4 portraitWords owners + ovl_08 fieldSprites when classCount > 165
    if (options.hasClassDialoguePortraits) {
        addTransform(
            composer, "builtin:classes:portrait_words_45bec",
            "src/engine/class_sprite_loader.c", "func_00045bec",
            {{"[(unsigned char)identity]", "[identity & 0x1FFU]", true}});
        addTransform(
            composer, "builtin:classes:portrait_words_ead04",
            "src/overlays/descriptor_02/dialogue_options_and_portrait_loading.c", "func_000ead04",
            {{"func_00045bec((u8)identity, (u8)variant, &palette);",
              "func_00045bec(identity & 0x1FF, (u8)variant, &palette);"}});
        addTransform(
            composer, "builtin:classes:portrait_words_ec838",
            "src/overlays/descriptor_03/stage_map_controller_and_dialogue.c", {},
            {{"g_state_slot_records[slot].unk90[2] = (u32)packed >> 8;",
              "g_state_slot_records[slot].unk90[2] = packed != 0 ? 1 : 0;"}});
        addTransform(
            composer, "builtin:classes:portrait_words_29ff74",
            "src/lib/loader_0029a4c0/cutscene_actor_draw_motion_and_dialogue.c", "func_0029FF74",
            {{"    return (s16)class_id;",
              "    return (s16)(class_id > 0 ? (class_id | 0x100) : class_id);"}});
        addTransform(
            composer, "builtin:classes:field_sprites_145210_decl",
            "src/overlays/descriptor_08/stage_map_marker_class_images.c", {},
            {{"s32 func_00145210(",
              "extern const u8 lc_field_sprites[];\ns32 func_00145210("}});
        addTransform(
            composer, "builtin:classes:field_sprites_145210",
            "src/overlays/descriptor_08/stage_map_marker_class_images.c", "func_00145210",
            {{"D_801FCE94[class_id]", "lc_field_sprites[class_id]"}});

        // CRIT-A1 & A2: Expanded class flags resource (0x3188AE, 164 bytes retail) for both
        // stage-end Zombie/Angel Knight transformations (loader_001b2670) and battle status
        // immunities (ovl_10). Guards class_id == 0 and >= classCount cleanly.
        const int flagLimit = std::clamp(options.classCount, 165, 255) - 1;
        const QByteArray flagLimitStr = QByteArray::number(flagLimit);
        {
            const QString endUnit =
                "src/overlays/scenario/loader_001b2670/scenario_end_results_and_transformations.c";
            addTransform(
                composer, "builtin:classes:end_class_flags_decl", endUnit, {},
                {{"u8 *g_scenario_end_class_flags;",
                  "extern unsigned char lc_class_flags_key[];\n"
                  "u8 *g_scenario_end_class_flags;\n"
                  "static inline u8 lc_end_class_flag(u8 cls) {\n"
                  "    return (u32)(cls - 1U) < " + flagLimitStr + "U ? g_scenario_end_class_flags[(u32)cls - 1U] : 0;\n"
                  "}"}});
            addTransform(
                composer, "builtin:classes:end_class_flags_prepare", endUnit,
                "scenario_end_prepare_fallen_transformations",
                {{"    g_scenario_end_class_flags = resource_alloc(resource_read_header_size(CLASS_FLAGS_RESOURCE_OFFSET));\n"
                  "    resource_dma_read(g_scenario_end_class_flags, CLASS_FLAGS_RESOURCE_OFFSET);",
                  "    g_scenario_end_class_flags = resource_alloc(resource_read_header_size((u32)lc_class_flags_key));\n"
                  "    resource_dma_read(g_scenario_end_class_flags, (u32)lc_class_flags_key);"},
                 {"            (g_scenario_end_class_flags[primary_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE) &&\n"
                  "            (g_scenario_end_class_flags[secondary_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE)) {",
                  "            (lc_end_class_flag(primary_class) & CLASS_FLAG_TRANSFORM_ELIGIBLE) &&\n"
                  "            (lc_end_class_flag(secondary_class) & CLASS_FLAG_TRANSFORM_ELIGIBLE)) {"}});
            addTransform(
                composer, "builtin:classes:end_class_flags_update", endUnit,
                "scenario_end_update_fallen_transformations",
                {{"                if (!(g_scenario_end_class_flags[primary_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE) ||\n"
                  "                    !(g_scenario_end_class_flags[base_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE))",
                  "                if (!(lc_end_class_flag(primary_class) & CLASS_FLAG_TRANSFORM_ELIGIBLE) ||\n"
                  "                    !(lc_end_class_flag(base_class) & CLASS_FLAG_TRANSFORM_ELIGIBLE))"},
                 {"            if ((g_scenario_end_class_flags[original_class - 1] & CLASS_FLAG_TRANSFORM_REPLACE_PRIMARY) &&\n"
                  "                (g_scenario_end_class_flags[secondary_class - 1] & CLASS_FLAG_TRANSFORM_REPLACE_PRIMARY))",
                  "            if ((lc_end_class_flag(original_class) & CLASS_FLAG_TRANSFORM_REPLACE_PRIMARY) &&\n"
                  "                (lc_end_class_flag(secondary_class) & CLASS_FLAG_TRANSFORM_REPLACE_PRIMARY))"}});
        }
        {
            const QString btlLookupUnit =
                "src/overlays/descriptor_10/battle_lookup_tables_and_utilities.c";
            addTransform(
                composer, "builtin:classes:battle_class_flags_decl", btlLookupUnit, {},
                {{"int battle_class_has_status_immunity(",
                  "extern unsigned char lc_class_flags_key[];\n"
                  "static inline u8 lc_battle_class_flag(int cls) {\n"
                  "    return (u32)(cls - 1) < " + flagLimitStr + "U ? g_battle_class_status_immunity_table[(u32)cls - 1U] : 0;\n"
                  "}\n"
                  "int battle_class_has_status_immunity("}});
            addTransform(
                composer, "builtin:classes:battle_class_flags_immunity", btlLookupUnit,
                "battle_class_has_status_immunity",
                {{"g_battle_class_status_immunity_table[(u32)first - 1u]", "lc_battle_class_flag(first)", true},
                 {"g_battle_class_status_immunity_table[(u32)second - 1u]", "lc_battle_class_flag(second)", true}});
            addTransform(
                composer, "builtin:classes:battle_class_flags_load", btlLookupUnit,
                "battle_load_lookup_tables",
                {{"    g_battle_class_status_immunity_table = resource_alloc(resource_read_header_size(0x3188AE));\n"
                  "    resource_dma_read(g_battle_class_status_immunity_table, 0x3188AE);",
                  "    g_battle_class_status_immunity_table = resource_alloc(resource_read_header_size((u32)lc_class_flags_key));\n"
                  "    resource_dma_read(g_battle_class_status_immunity_table, (u32)lc_class_flags_key);"}});
        }

        // CRIT-A3: Bank 0x1C farewell & Bank 0x1E class-change messages only cover retail uniques.
        addTransform(
            composer, "builtin:classes:release_bank1c_guard",
            "src/lib/army_org_release_roster_member.c", "func_000D0380",
            {{"        if (display_class < 0x54U) {\n            return;\n        }",
              "        if ((u32)(display_class - 0x54U) >= (0xA5U - 0x54U)) {\n            return;\n        }"}});
        addTransform(
            composer, "builtin:classes:overflow_bank1c_guard",
            "src/lib/army_org_resolve_roster_overflow.c", "func_000c71e0",
            {{"        if (record->primary_class_id >= 0x54) {",
              "        if ((u32)(record->primary_class_id - 0x54U) < (0xA5U - 0x54U)) {"}});
        addTransform(
            composer, "builtin:classes:change_menu_bank1e_guard",
            "src/lib/army_org_update_class_change_menu.c", "func_000cddf0",
            {{"                army_org_play_sound_effect(7);\n"
              "                army_org_load_class_sprite((s32) record->primary_class_id, 0);\n"
              "                army_org_show_message_at((record->primary_class_id - 0x51) | 0x1E0000, 1U);\n"
              "                break;\n\n            case 5:",
              "                if ((u32)(record->primary_class_id - 0x51U) >= 0x11U) {\n"
              "                    first_message = 0x37;\n"
              "                    break;\n"
              "                }\n"
              "                army_org_play_sound_effect(7);\n"
              "                army_org_load_class_sprite((s32) record->primary_class_id, 0);\n"
              "                army_org_show_message_at((record->primary_class_id - 0x51) | 0x1E0000, 1U);\n"
              "                break;\n\n            case 5:"},
             {"                case 3:\n"
              "                    army_org_play_sound_effect(7);\n"
              "                    army_org_load_class_sprite((s32) record->primary_class_id, 0);\n"
              "                    army_org_show_message_at((record->primary_class_id - 0x51) | 0x1E0000, 1U);\n"
              "                    break;",
              "                case 3:\n"
              "                    if ((u32)(record->primary_class_id - 0x51U) >= 0x11U) {\n"
              "                        selection_message = 0x37;\n"
              "                        break;\n"
              "                    }\n"
              "                    army_org_play_sound_effect(7);\n"
              "                    army_org_load_class_sprite((s32) record->primary_class_id, 0);\n"
              "                    army_org_show_message_at((record->primary_class_id - 0x51) | 0x1E0000, 1U);\n"
              "                    break;"}});

        // HIGH-A8: Bounds-guard D_801EE4F0[162][2] portrait offsets for custom classes >= 163.
        addTransform(
            composer, "builtin:classes:portrait_offset_guard",
            "src/ui/dma_00087200/army_org_member_inspection_panels.c", {},
            {{"                    portrait_oy = D_801EE4F0[secondary - 1][1];\n"
              "                    portrait_ox = D_801EE4F0[secondary - 1][0];",
              "                    portrait_oy = (u32)(secondary - 1U) < 162U ? D_801EE4F0[secondary - 1][1] : 0;\n"
              "                    portrait_ox = (u32)(secondary - 1U) < 162U ? D_801EE4F0[secondary - 1][0] : 0;"},
             {"                    s32 portrait_oy = D_801EE4F0[class_id - 1][1];\n"
              "                    s32 portrait_ox = D_801EE4F0[class_id - 1][0];",
              "                    s32 portrait_oy = (u32)(class_id - 1U) < 162U ? D_801EE4F0[class_id - 1][1] : 0;\n"
              "                    s32 portrait_ox = (u32)(class_id - 1U) < 162U ? D_801EE4F0[class_id - 1][0] : 0;"}});

        // HIGH-A10 & A11: Allow Rename Member & Love and Peace on custom classes >= 165.
        addTransform(
            composer, "builtin:classes:rename_custom_allow",
            "src/ui/dma_00087200/army_org_lists_and_squad_properties.c", "func_000bcb90",
            {{"character->record.primary_class_id >= 0x51",
              "(u32)(character->record.primary_class_id - 0x51U) < 84U"}});
        addTransform(
            composer, "builtin:classes:love_and_peace_custom_allow",
            "src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c",
            "func_001ADD4C",
            {{"if ((class_id >= 81) | (slot == 0)) {",
              "if (((u32)(class_id - 81U) < 84U) | (slot == 0)) {"}});
    }

    // 1f-bis. ovl_08 Stage-Map Leader Sprite Safety: lift 0xAA cap to LC_CLASS_COUNT and
    //         guarantee a non-NULL map marker sprite even for sprite-less leaders (Fighter/Amazon/
    //         Soldier/custom classes) or non-legion classes leading a legion.
    bool anyClassRecordModified = false;
    for (const auto &rec : project.records(Table::Classes)) {
        if (rec.bytes != rec.original) {
            anyClassRecordModified = true;
            break;
        }
    }
    const auto priorOvl08Manifest = ShiftableManifest::read(project.rom());
    const bool hasCampaignStart = options.campaignStart && !options.campaignStart->settings.isEmpty();
    const bool needsOvl08MarkerSafety =
        options.hasClassDialoguePortraits || options.expandedArmies || anyClassRecordModified ||
        options.independentScenarioMembers || hasCampaignStart ||
        (project.scenarios() && project.scenarios()->modified()) ||
        (project.graduationOath() && project.graduationOath()->squadsModified()) ||
        (priorOvl08Manifest && priorOvl08Manifest->ovl08MarkerSafety.value_or(false));
    if (needsOvl08MarkerSafety) {
        manifest.ovl08MarkerSafety = true;
        const int classLimit = options.hasClassDialoguePortraits
                                   ? std::clamp(options.classCount, 170, 256)
                                   : 170;
        const int spriteTableLimit = options.hasClassDialoguePortraits ? classLimit : 172;
        addTransform(
            composer, "builtin:ovl08:field_sprite_bounds",
            "src/overlays/descriptor_08/stage_map_marker_class_images.c", "func_00145210",
            {{"    } else {\n"
              "        image = D_801FCD50[",
              QString("    } else {\n"
                      "        if (class_id < 0 || class_id >= %1) return -1;\n"
                      "        image = D_801FCD50[")
                  .arg(spriteTableLimit)
                  .toLatin1()}});
        const QString markerAnimUnit = "src/overlays/descriptor_08/stage_map_marker_animation.c";
        if (options.expandedArmies) {
            addTransform(
                composer, "builtin:ovl08:marker_anim_cap_decl", markerAnimUnit, {},
                {{"extern s32 D_801F3658;",
                  "extern s32 D_801F3658;\n"
                  "extern int lc_enemy_is_soldier(unsigned int handle);"}});
        }
        const QByteArray enemySoldierGuard =
            options.expandedArmies ? QByteArray("lc_enemy_is_soldier(lc_mid)")
                                   : QByteArray("lc_mid >= 100");
        const QByteArray leaderSoldierGuard =
            options.expandedArmies ? QByteArray("lc_enemy_is_soldier(member)")
                                   : QByteArray("member >= 100");
        const QByteArray body1460B8 =
            QString("{\n"
                    "    u8 group = unit->squad_index;\n"
                    "    u8 member = D_801971F2[group].members[0];\n"
                    "    s32 lc_is_player = ((unit->flags & MAP_UNIT_FLAG_PLAYER) != 0 && group < 30);\n"
                    "    u8 primary = 0, fallback = 0, alternate;\n"
                    "    s32 selected = 6;\n"
                    "    if (member != 0) {\n"
                    "        if (lc_is_player) {\n"
                    "            if (member < 100) {\n"
                    "                primary = g_player_character_records[member].record.primary_class_id;\n"
                    "                fallback = g_player_character_records[member].record.secondary_class_id;\n"
                    "            }\n"
                    "        } else if (!(%2)) {\n"
                    "            primary = g_scenario_character_records[member].primary_class_id;\n"
                    "            fallback = g_scenario_character_records[member].secondary_class_id;\n"
                    "        }\n"
                    "    }\n"
                    "    if (primary != 0 || fallback != 0) {\n"
                    "        alternate = primary < %1 ? D_80187C59[primary][0] : 0;\n"
                    "        if (alternate == 0) {\n"
                    "            selected = primary;\n"
                    "            if (selected != fallback)\n"
                    "                selected = fallback;\n"
                    "        } else {\n"
                    "            selected = primary;\n"
                    "            if (alternate != fallback)\n"
                    "                selected = fallback;\n"
                    "        }\n"
                    "        if (selected >= %1)\n"
                    "            selected = fallback;\n"
                    "        if (func_00145210(selected, mode) == -1)\n"
                    "            selected = fallback;\n"
                    "    }\n"
                    "    if (func_00145210(selected, mode) == -1 && (mode == 0 || func_00145210(selected, 0) == -1)) {\n"
                    "        s32 lc_m;\n"
                    "        selected = 6;\n"
                    "        for (lc_m = 1; lc_m < 5; lc_m++) {\n"
                    "            u8 lc_mid = D_801971F2[group].members[lc_m];\n"
                    "            u8 lc_p = 0, lc_f = 0;\n"
                    "            if (lc_mid == 0) continue;\n"
                    "            if (lc_is_player) {\n"
                    "                if (lc_mid >= 100) continue;\n"
                    "                lc_p = g_player_character_records[lc_mid].record.primary_class_id;\n"
                    "                lc_f = g_player_character_records[lc_mid].record.secondary_class_id;\n"
                    "            } else {\n"
                    "                if (%3) continue;\n"
                    "                lc_p = g_scenario_character_records[lc_mid].primary_class_id;\n"
                    "                lc_f = g_scenario_character_records[lc_mid].secondary_class_id;\n"
                    "            }\n"
                    "            if (lc_p < %1 && func_00145210(lc_p, mode) != -1) { selected = lc_p; break; }\n"
                    "            if (lc_f < %1 && func_00145210(lc_f, mode) != -1) { selected = lc_f; break; }\n"
                    "            if (mode != 0 && lc_p < %1 && func_00145210(lc_p, 0) != -1) { selected = lc_p; break; }\n"
                    "            if (mode != 0 && lc_f < %1 && func_00145210(lc_f, 0) != -1) { selected = lc_f; break; }\n"
                    "        }\n"
                    "    }\n"
                    "    return selected;\n"
                    "}\n")
                .arg(classLimit)
                .arg(QString::fromLatin1(leaderSoldierGuard),
                     QString::fromLatin1(enemySoldierGuard))
                .toLatin1();
        addBodyReplace(composer, "builtin:ovl08:marker_leader_fallback", markerAnimUnit,
                       "func_001460B8", body1460B8);
        addTransform(
            composer, "builtin:ovl08:marker_pending_fallback", markerAnimUnit, {},
            {{"buffer->image = func_00145210(anim->header.fields.class_id, anim->header.fields.mode);",
              "{ s32 lc_img = func_00145210(anim->header.fields.class_id, anim->header.fields.mode); "
              "if (lc_img == -1) lc_img = func_00145210(anim->header.fields.class_id, 0); "
              "if (lc_img == -1) lc_img = 0x010; buffer->image = lc_img; }",
              true}});
        // CRIT-A5: stage_map_clash_preview.c lifts 0xAA cap and guards -1 (0xFFFF) archive crash.
        addTransform(
            composer, "builtin:ovl08:clash_preview_fallback",
            "src/overlays/scenario/loader_0017f9c0/stage_map_clash_preview.c",
            "stage_map_load_clash_leader_portraits",
            {{"        if (selected >= 0xAA) selected = fallback;",
              QString("        if (selected >= %1) selected = fallback;").arg(classLimit).toLatin1()},
             {"        index = func_00145210(selected, mode);\n"
              "        /* Retry with the secondary class once. The next lookup assumes success. */\n"
              "        if (index == -1) index = func_00145210(fallback, mode);",
              "        index = func_00145210(selected, mode);\n"
              "        if (index == -1) index = func_00145210(fallback, mode);\n"
              "        if (index == -1 && mode != 0) index = func_00145210(selected, 0);\n"
              "        if (index == -1 && mode != 0) index = func_00145210(fallback, 0);\n"
              "        if (index == -1) index = 0x010;"}});
    }

    // 1g. Custom Story Flag Callbacks (sEventCallbacks[] in 00040e80/story_event_interpreter.c)
    if (options.customStoryFlags) {
        const QString vmUnit = "src/engine/story_event_interpreter.c";
        addTransform(
            composer, "builtin:story_flags:callbacks", vmUnit, {},
            {{"s32 event_flag_test_word_argument(s32 flag);",
              "s32 event_flag_test_word_argument(s32 flag);\n"
              "extern s32 lc_event_story_flag_get(s32 flag);\n"
              "extern void lc_event_story_flag_set(s32 flag, s32 unused, s32 value);"},
             {"    { .read = (EventReadFn)event_flag_test_word_argument },",
              "    { .read = (EventReadFn)lc_event_story_flag_get },"},
             {"    { .write = event_flag_set_indexed },",
              "    { .write = lc_event_story_flag_set },"}});
        manifest.customStoryFlags = true;
    }

    // -------------------------------------------------------------------------
    // 2. Save Runtime — All 4 Shiftable Owners (0x74a9c, 0x74f90, 0x5ac70, 0xec6d4)
    // -------------------------------------------------------------------------
    if (options.waveASaveRuntime) {
        manifest.saveRuntime = true;

        // 2a. Controller Pak import (0x74a9c) + export (0x74f90) in 00071280/campaign_name_date_and_pak_menus.c
        {
            const QString pakUnit = "src/lib/loader_00071280/campaign_name_date_and_pak_menus.c";
            addTransform(
                composer, "builtin:save_runtime:pak_decls", pakUnit, {},
                {{"static s32 func_00074f90(void);",
                  "extern s32 lc_pak_import(u32 slot, const u8 *file, u32 size);\n"
                  "extern s32 lc_pak_export(u32 slot, u8 *file, u32 size);\n"
                  "static s32 func_00074f90(void);"}});
            const bool bf19 =
                tools.bugfixes().isEnabled("pak_and_load_screen_memory_and_status_fixes");
            addTransform(
                composer, "builtin:save_runtime:pak_import", pakUnit,
                "save_menu_import_pak_note_to_slot",
                {{bf19
                      ? QByteArray(
                            "            first = func_00005EC4(payload + 12, 0x1844);\n"
                            "            second = func_00005F60(payload + 12, 0x1844);\n"
                            "            /* A mismatch skips the entire write block without assigning a new status. */\n"
                            "            if (((u16 *)payload)[0] == first && ((u16 *)payload)[1] == second) {\n"
                            "                u8 *state = D_8019780C;\n"
                            "                /*\n"
                            "                 * Add the destination byte offset to both 16 bit checks before writing the\n"
                            "                 * 0x1850 byte record. Copy the preview separately to the menu cache.\n"
                            "                 */\n"
                            "                ((u16 *)payload)[0] += SAVE_OFFSET(state);\n"
                            "                ((u16 *)payload)[1] += SAVE_OFFSET(state);\n"
                            "                func_0001a4f0(SAVE_OFFSET(state), payload, 0x1850, 1);\n"
                            "                *(NoteHeader *)(SAVE_SLOT * 26 + D_8019780C + 0x264) = *header;\n"
                            "            } else {\n"
                            "                PAK_STATUS = 1;\n"
                            "            }")
                      : QByteArray(
                            "            first = func_00005EC4(payload + 12, 0x1844);\n"
                            "            second = func_00005F60(payload + 12, 0x1844);\n"
                            "            /* A mismatch skips the entire write block without assigning a new status. */\n"
                            "            if (((u16 *)payload)[0] == first && ((u16 *)payload)[1] == second) {\n"
                            "                u8 *state = D_8019780C;\n"
                            "                /*\n"
                            "                 * Add the destination byte offset to both 16 bit checks before writing the\n"
                            "                 * 0x1850 byte record. Copy the preview separately to the menu cache.\n"
                            "                 */\n"
                            "                ((u16 *)payload)[0] += SAVE_OFFSET(state);\n"
                            "                ((u16 *)payload)[1] += SAVE_OFFSET(state);\n"
                            "                func_0001a4f0(SAVE_OFFSET(state), payload, 0x1850, 1);\n"
                            "                *(NoteHeader *)(SAVE_SLOT * 26 + D_8019780C + 0x264) = *header;\n"
                            "            }"),
                  bf19
                      ? QByteArray(
                            "            if (lc_pak_import((u32)SAVE_SLOT, save, NOTE_SIZE(note))) {\n"
                            "                *(NoteHeader *)(SAVE_SLOT * 26 + D_8019780C + 0x264) = *header;\n"
                            "            } else {\n"
                            "                PAK_STATUS = 1;\n"
                            "            }")
                      : QByteArray(
                            "            if (lc_pak_import((u32)SAVE_SLOT, save, NOTE_SIZE(note))) {\n"
                            "                *(NoteHeader *)(SAVE_SLOT * 26 + D_8019780C + 0x264) = *header;\n"
                            "            }")}});
            addTransform(
                composer, "builtin:save_runtime:pak_export", pakUnit, "func_00074f90",
                {{"    func_0001a4f0(PAK_MENU->slot * 0x1850 + 0x10, save + 0x20, 0x1850, 0);\n"
                  "    ((SaveHdr712 *)save)->sum0 = func_00005EC4(save + 0x2C, 0x1844);\n"
                  "    ((SaveHdr712 *)save)->sum1 = func_00005F60(save + 0x2C, 0x1844);\n"
                  "    ((SaveHdr712 *)save)->rec = PAK_MENU->saves[PAK_MENU->slot];",
                  "    if (!lc_pak_export((u32)PAK_MENU->slot, save, 0x1900)) {\n"
                  "        resource_free(save);\n"
                  "        return 0;\n"
                  "    }"}});
        }

        // 2b. New-game clear lifecycle (0x5ac70 in 00040e80/campaign_initialize_army_defaults.c)
        {
            const QString initUnit = "src/lib/campaign_initialize_army_defaults.c";
            addTransform(
                composer, "builtin:save_runtime:clear_state_decl", initUnit, {},
                {{"void func_0005ac70(void)",
                  "extern void lc_clear_game_state(void *, s32);\n"
                  "void func_0005ac70(void)"}});
            addTransform(
                composer, "builtin:save_runtime:clear_state", initUnit, "func_0005ac70",
                {{"    bzero(D_80196A58, 0x94);",
                  "    lc_clear_game_state(D_80196A58, 0x94);"}});
        }
        // 2b-bis. HIGH-A12: Preset army / tutorial clear in ovl_17 must also clear expanded discovery & custom flags.
        {
            const QString presetUnit =
                "src/overlays/descriptor_17/campaign_menu_army_presets.c";
            addTransform(
                composer, "builtin:save_runtime:preset_clear_decl", presetUnit, {},
                {{"void bzero(void *destination, unsigned int size);",
                  "void bzero(void *destination, unsigned int size);\n"
                  "extern void lc_clear_game_state(void *, s32);"}});
            addTransform(
                composer, "builtin:save_runtime:preset_clear_state", presetUnit,
                "campaign_menu_reset_army_and_campaign_data",
                {{"    bzero(D_80196A58, 0x94);",
                  "    lc_clear_game_state(D_80196A58, 0x94);"}});
        }

        // 2c. Suspend save menu guard (0xec6d4 in ovl_03/stage_map_controller_and_dialogue.c)
        {
            const QString ovl3Unit = "src/overlays/descriptor_03/stage_map_controller_and_dialogue.c";
            addTransform(
                composer, "builtin:save_runtime:suspend_menu", ovl3Unit, {},
                {{"extern void boot_resource_probe_dispatch_prepare(s32 id);",
                  "extern void boot_resource_probe_dispatch_prepare(s32 id);\n"
                  "extern int lc_save_suspend_menu(void);"},
                 {"        case -1:\n"
                  "            boot_resource_probe_dispatch_prepare(14);\n"
                  "            boot_resource_probe_dispatch_prepare(15);\n"
                  "            return 0xFFFD;",
                  "        case -1:\n"
                  "            boot_resource_probe_dispatch_prepare(14);\n"
                  "            return (u16)lc_save_suspend_menu();"}});
        }
    }

    // -------------------------------------------------------------------------
    // 3. Promotion & Class-Family (ALL 11 Army Org TUs in slab:loader-dma-00087200)
    // -------------------------------------------------------------------------
    const bool anyPromotionCode =
        options.expandedClasses || options.promotionFamily || options.promotionMasks ||
        options.promotionFlags;
    if (!anyPromotionCode)
        return;

    const bool expanded = options.expandedClasses;
    const bool familyMode = expanded || options.promotionFamily;
    const bool maskEdit = expanded || options.promotionFamily || options.promotionMasks;
    const bool flagsEdit = expanded || options.promotionFamily || options.promotionFlags;
    const QByteArray configPrelude =
        buildPromotionConfigPrelude(expanded, options.classCount, options.familyTabs);

    if (expanded)
        manifest.promotionExpanded = true;
    else if (options.promotionFamily)
        manifest.promotionFamily = true;

    // 3a. Retail 81-class g_class_change_table[] edit when masks or flags changed in 81-class mode
    if (!expanded && (options.promotionMasks || options.promotionFlags) && project.promotion()) {
        const auto &promo = *project.promotion();
        const QByteArray retail = acceptedRomBytes(0xdbd2c, 162);
        QByteArray tableC = "u16 g_class_change_table[] = {\n";
        for (int i = 0; i < 82; ++i) {
            quint16 word = 0xFFFFU;
            if (i < 81) {
                const quint8 b0 = quint8((u8(retail, i * 2) & 0x0FU) | quint8(promo.flags[i]));
                const quint8 b1 = quint8(promo.masks[i]);
                word = quint16((quint16(b0) << 8) | b1);
            }
            if ((i % 8) == 0)
                tableC += "    ";
            tableC += QString("0x%1,").arg(word, 4, 16, QChar('0')).toUpper().toLatin1();
            tableC += ((i % 8) == 7 || i == 81) ? "\n" : " ";
        }
        tableC += "};";
        addTransform(
            composer, "builtin:promotion:retail_change_table",
            "src/ui/dma_00087200/army_org_class_equipment_and_roster_panels.c", {},
            {{"u16 g_class_change_table[] = {\n"
              "    0x0000, 0x0000, 0x8101, 0x0000, 0x8202, 0x8101, 0x8101, 0x8101,\n"
              "    0x8101, 0x8101, 0x8101, 0x8101, 0x8101, 0x8202, 0x8202, 0x8202,\n"
              "    0x8202, 0x8202, 0x8202, 0x8101, 0x0101, 0x0101, 0x8101, 0x8101,\n"
              "    0x8101, 0x8101, 0x8101, 0x8101, 0x8202, 0x8202, 0x8202, 0x8202,\n"
              "    0x8202, 0x0202, 0x8101, 0x8202, 0x0304, 0x0304, 0x0003, 0x8508,\n"
              "    0x8508, 0x8508, 0x0000, 0x0001, 0x0000, 0x0404, 0x0404, 0x0404,\n"
              "    0x0404, 0x0080, 0x0008, 0x0008, 0x0008, 0x0080, 0x0080, 0x0080,\n"
              "    0x0610, 0x0610, 0x0610, 0x0610, 0x0610, 0x0610, 0x0610, 0x0610,\n"
              "    0x0610, 0x0610, 0x0610, 0x0610, 0x0610, 0x0720, 0x0720, 0x0820,\n"
              "    0x0820, 0x0020, 0x0020, 0x0920, 0x0920, 0x0000, 0x0A40, 0x0A40,\n"
              "    0x0A40, 0xFFFF,\n"
              "};",
              tableC}});
        manifest.promotionMasks = promo.masks;
        manifest.promotionFlags = promo.flags;
    }

    // 3b. army_org_menu_controller.c (0xaeb8c + 0xae3f0)
    if (familyMode) {
        const QString ctrlUnit = "src/ui/dma_00087200/army_org_menu_controller.c";
        addTransform(composer, "builtin:promotion:ctrl_config", ctrlUnit, {},
                     {{"#include \"common/bcopy.h\"",
                       "#include \"common/bcopy.h\"\n" + configPrelude}});
        addTransform(composer, "builtin:promotion:ctrl_key", ctrlUnit, "army_org_update_menu",
                     {{"0x01E39C4EU", "LC_PROMOTION_KEY"}});
        if (expanded) {
            addTransform(composer, "builtin:promotion:ctrl_init", ctrlUnit, "army_org_init_menu",
                         {{"resource_alloc(0x2528);", "resource_alloc(LC_ARMY_BYTES);"},
                          {"bzero(g_army_org_workspace, 0x2528);",
                           "bzero(g_army_org_workspace, LC_ARMY_BYTES);"}});
        }
    }

    // 3c. army_org_browse_class_counts.c (0xcc828)
    if (familyMode) {
        const QString browseUnit = "src/lib/army_org_browse_class_counts.c";
        addTransform(composer, "builtin:promotion:browse_config", browseUnit, {},
                     {{"#include \"common/bcopy.h\"",
                       "#include \"common/bcopy.h\"\n" + configPrelude}});
        QVector<ShiftableAnchoredEdit> browseEdits{
            {"0x01E39C4E", "LC_PROMOTION_KEY"},
            {"menu->rows[list->position]", "CLASS_WORK->classes.ids[list->position]"},
            {"WORK->rows[", "CLASS_WORK->classes.ids[", true},
            {"WORK->categories[WORK->category_index]",
             "CLASS_WORK->tabs.ids[CLASS_WORK->menu.category]", true},
            {"WORK->categories[new_category]", "CLASS_WORK->tabs.ids[new_category]"},
            {"(u16)army_org_get_class_change_family((u8)WORK->selected_class)",
             "((u32)army_org_get_class_change_family((u8)CLASS_WORK->menu.selected) >> 16)"}};
        if (expanded) {
            browseEdits.append(ShiftableAnchoredEdit{
                "            case 3: {\n"
                "                u8 kind = record->secondary_class_id;\n"
                "                if ((u32)(kind - 36) < 3 || (u32)(kind - 42) < 14) {\n"
                "                    message_id = 55;\n"
                "                } else {\n"
                "                    show_class_message(record);\n"
                "                }\n"
                "                break;\n"
                "            }",
                "            case 3: {\n"
                "                u8 kind = record->secondary_class_id;\n"
                "                if ((u32)(kind - 36) < 3 || (u32)(kind - 42) < 14 ||\n"
                "                    (u32)(record->primary_class_id - 81) >= 17) {\n"
                "                    message_id = 55;\n"
                "                } else {\n"
                "                    show_class_message(record);\n"
                "                }\n"
                "                break;\n"
                "            }"});
            browseEdits.append(ShiftableAnchoredEdit{
                "                if (index < 42) {\n"
                "                    break;\n"
                "                }\n"
                "                if (!alternate || ((alternate != 0) & (alternate >= 42))) {",
                "                if (index < 42 || index >= 165) {\n"
                "                    break;\n"
                "                }\n"
                "                if (!alternate || ((alternate != 0) & ((u32)alternate - 42U < 123U))) {"});
        }
        addTransform(
            composer, "builtin:promotion:browse_body", browseUnit, "func_000cc828",
            std::move(browseEdits));
    }

    // 3d. army_org_buy_class_equipment_sets.c (0xcd3e8)
    if (familyMode) {
        const QString buyUnit = "src/lib/army_org_buy_class_equipment_sets.c";
        addTransform(composer, "builtin:promotion:buy_config", buyUnit, {},
                     {{"#include \"game/army_org.h\"",
                       configPrelude + "#include \"game/army_org.h\""}});
        addTransform(composer, "builtin:promotion:buy_body", buyUnit, "func_000cd3e8",
                     {{"0x01E39C4E", "LC_PROMOTION_KEY"},
                      {"choices->class_list[0] & 0x7F", "first_purchase_class()"}});
    }

    // 3e. army_org_update_class_change_menu.c (0xcddf0)
    if (familyMode) {
        const QString updUnit = "src/lib/army_org_update_class_change_menu.c";
        addTransform(composer, "builtin:promotion:update_menu_key", updUnit, "func_000cddf0",
                     {{"0x01E39C4E", "0x0223BD80U"}});
    }

    // 3f. army_org_lists_and_squad_properties.c (0xbbd50, 0xbbd80, 0xbc0bc, 0xbbdac)
    if (familyMode || maskEdit) {
        const QString listsUnit = "src/ui/dma_00087200/army_org_lists_and_squad_properties.c";
        addTransform(
            composer, "builtin:promotion:lists_config", listsUnit, {},
            {{"#include \"common/types.h\"",
              "#include \"common/types.h\"\nextern void bzero(void *, int);\n" + configPrelude}});
        if (expanded) {
            // HIGH-A6: Allow units in custom classes >= 165 to open Class Change.
            addTransform(
                composer, "builtin:promotion:mark_candidates_custom", listsUnit,
                "army_org_mark_class_change_candidates",
                {{"                    if (secondary - 0x24U < 3 ||\n"
                  "                        (secondary >= 0x2A && EXCLUDED_RELATED_CLASS(related))) {",
                  "                    if (secondary - 0x24U < 3 ||\n"
                  "                        ((u32)secondary - 0x2AU < 123U && EXCLUDED_RELATED_CLASS(related))) {"},
                 {"                } else if (secondary - 0x24U < 3 ||\n"
                  "                           ((u8)secondary >= 0x2A && EXCLUDED_RELATED_CLASS(related))) {",
                  "                } else if (secondary - 0x24U < 3 ||\n"
                  "                           ((u32)(u8)secondary - 0x2AU < 123U && EXCLUDED_RELATED_CLASS(related))) {"}});
        }
        if (familyMode) {
            addBodyReplace(
                composer, "builtin:promotion:family_lookup", listsUnit,
                "army_org_get_class_change_family",
                "{\n"
                "    u8 id = (u8)class_id;\n"
                "    return (s32)(id < LC_CLASS_COUNT ? CLASS_WORK->menu.data->family[id] : 0U);\n"
                "}\n");
        }
        if (maskEdit) {
            addBodyReplace(
                composer, "builtin:promotion:category_mask", listsUnit,
                "army_org_get_class_category_mask",
                "{\n"
                "    u32 id = (u8)class_id;\n"
                "    if (id >= LC_CLASS_COUNT)\n"
                "        return 0;\n"
                "    return (s32)LINE_MASK(CLASS_MASKS(CLASS_WORK), id);\n"
                "}\n");
            // Incorporates Bugfix 1.15 (8-category loop bound with u32 bitmask, zero stack overrun).
            addBodyReplace(
                composer, "builtin:promotion:unlocked_categories", listsUnit,
                "army_org_build_unlocked_class_categories",
                "{\n"
                "    ClassWorkspace *owner = CLASS_WORK;\n"
                "    u32 id, seen = 0, count = 0;\n"
                "#if LC_FAMILY_TABS\n"
                "    {\n"
                "        const u8 *tabs = owner->menu.images->tabs.category;\n"
                "        u32 category;\n"
                "        for (category = 1; category <= 255; ++category) {\n"
                "            for (id = 1; id < LC_CLASS_COUNT; ++id) {\n"
                "                u32 mask;\n"
                "                if (!CLASS_DISCOVERED(id)) continue;\n"
                "                mask = LINE_MASK(CLASS_MASKS(owner), id);\n"
                "                if (tabs[id] ? tabs[id] == category :\n"
                "                    category <= 8 && ((mask == 3 ? 3 : mask & (0U - mask)) & (1U << (category - 1)))) {\n"
                "                    owner->tabs.ids[count++] = (u8)category;\n"
                "                    break;\n"
                "                }\n"
                "            }\n"
                "        }\n"
                "        owner->tabs.ids[count] = 0;\n"
                "        return (u16)count;\n"
                "    }\n"
                "#else\n"
                "    for (id = 1; id < LC_CLASS_COUNT; ++id) {\n"
                "        u32 mask;\n"
                "        if (!CLASS_DISCOVERED(id)) continue;\n"
                "        mask = LINE_MASK(CLASS_MASKS(owner), id);\n"
                "        seen |= mask == 3 ? 3 : mask & (0U - mask);\n"
                "    }\n"
                "    for (id = 0; id < 8; ++id)\n"
                "        if (seen & (1U << id))\n"
                "            owner->tabs.ids[count++] = (u8)(id + 1);\n"
                "    owner->tabs.ids[count] = 9;\n"
                "    return (u16)count;\n"
                "#endif\n"
                "}\n",
                true);
            addBodyReplace(
                composer, "builtin:promotion:category_class_counts", listsUnit,
                "army_org_build_class_category_counts",
                "{\n"
                "    u32 categoryBit = 1U << ((category - 1U) & 31U), count = 0;\n"
                "    u32 id, actorId, index;\n"
                "    ClassWorkspace *owner = CLASS_WORK;\n"
                "    const CharacterRecord *actor;\n"
                "#if LC_FAMILY_TABS\n"
                "    const u8 *tabs = owner->menu.images->tabs.category;\n"
                "#endif\n"
                "    u16 *entries = owner->classes.ids;\n"
                "    u16 *current = owner->current.counts;\n"
                "    u16 *eligible = owner->eligible.counts;\n"
                "#if LC_FAMILY_TABS\n"
                "    if (category > 8) categoryBit = 0;\n"
                "    bzero(current, LC_CATEGORY_ELIGIBLE_OFFSET - LC_CATEGORY_CURRENT_OFFSET + LC_CATEGORY_CAPACITY * 2);\n"
                "#else\n"
                "    bzero(current, LC_CATEGORY_CAPACITY * 2);\n"
                "    bzero(eligible, LC_CATEGORY_CAPACITY * 2);\n"
                "#endif\n"
                "    for (id = 1; id < LC_CLASS_COUNT; ++id) {\n"
                "        u32 mask = LINE_MASK(CLASS_MASKS(owner), id);\n"
                "        if (!CLASS_DISCOVERED(id) ||\n"
                "#if LC_FAMILY_TABS\n"
                "            (tabs[id] ? tabs[id] != category : !(mask & categoryBit)))\n"
                "#else\n"
                "            !(mask & categoryBit))\n"
                "#endif\n"
                "            continue;\n"
                "        entries[count++] = (u16)id;\n"
                "    }\n"
                "    for (actorId = 1; actorId < PLAYER_CHARACTER_TABLE_COUNT; ++actorId) {\n"
                "        u32 primary, mask;\n"
                "        u8 secondary, alias;\n"
                "        actor = &g_player_character_records[actorId].record;\n"
                "        if (!actor->primary_class_id) continue;\n"
                "        primary = actor->primary_class_id;\n"
                "        secondary = actor->secondary_class_id;\n"
                "        alias = lc_named_class_map[primary];\n"
                "        id = (alias && g_class_records[primary].related_class_id == secondary) ? alias : secondary;\n"
                "        mask = id < LC_CLASS_COUNT ? LINE_MASK(CLASS_MASKS(owner), id) : 0;\n"
                "#if LC_FAMILY_TABS\n"
                "        if (tabs[id] ? tabs[id] != category : !(mask & categoryBit)) continue;\n"
                "#else\n"
                "        if (!(mask & categoryBit)) continue;\n"
                "#endif\n"
                "        for (index = 0; index < count && entries[index] != id; ++index) {}\n"
                "        if (index == count) ++count;\n"
                "        entries[index] = (u16)id;\n"
                "        ++current[index];\n"
                "        ++eligible[index];\n"
                "    }\n"
                "    entries[count] = 0;\n"
                "    for (actorId = 1; actorId < PLAYER_CHARACTER_TABLE_COUNT; ++actorId) {\n"
                "        u32 primary;\n"
                "        u8 secondary, alias;\n"
                "        actor = &g_player_character_records[actorId].record;\n"
                "        if (!actor->primary_class_id) continue;\n"
                "        primary = actor->primary_class_id;\n"
                "        secondary = actor->secondary_class_id;\n"
                "        alias = lc_named_class_map[primary];\n"
                "        id = (alias && g_class_records[primary].related_class_id == secondary) ? alias : secondary;\n"
                "        for (index = 0; index < count; ++index)\n"
                "            if (id != (u8)entries[index] && (u8)army_org_can_change_class((s32)actorId, (s32)entries[index]))\n"
                "                ++eligible[index];\n"
                "    }\n"
                "    return (u16)count;\n"
                "}\n");
        }
    }

    // 3g. army_org_class_change_and_selection_rules.c (0xbf248, 0xbf5dc, 0xc01dc)
    if (familyMode || flagsEdit) {
        const QString rulesUnit = "src/ui/dma_00087200/army_org_class_change_and_selection_rules.c";
        addTransform(composer, "builtin:promotion:rules_config", rulesUnit, {},
                     {{"#include \"game/character_record.h\"",
                       configPrelude + "#include \"game/character_record.h\""}});
        if (familyMode) {
            addBodyReplace(
                composer, "builtin:promotion:class_change_list", rulesUnit,
                "army_org_build_class_change_list",
                "{\n"
                "    ClassWorkspace *work = CLASS_WORK;\n"
                "    const u32 *families = work->menu.data->family;\n"
                "    u16 *entries = work->choices.values;\n"
                "    u32 selected = work->menu.selected;\n"
                "    u32 packed = selected < LC_CLASS_COUNT ? families[selected] : 0;\n"
                "    u32 family = packed & 65535U;\n"
                "    u32 behavior = packed >> 16;\n"
                "    u32 count = 0;\n"
                "    u32 id;\n"
                "    if (!family) {\n"
                "        entries[count++] = (u16)(selected | LC_DISABLED_FLAG);\n"
                "    } else {\n"
                "        for (id = 0; id < LC_CLASS_COUNT; ++id) {\n"
                "            u32 entry;\n"
                "            if ((families[id] & 65535U) != family &&\n"
                "                !(behavior == 1 && (id == 0x26 || id == 0x2B)) &&\n"
                "                !(behavior == 2 && id == 0x26))\n"
                "                continue;\n"
                "            if (!CLASS_DISCOVERED(id))\n"
                "                continue;\n"
                "            entry = id;\n"
                "            if (id == selected ||\n"
                "                (behavior != 1 && behavior != 2 && behavior != 5) ||\n"
                "                !(u8)army_org_can_change_class(work->menu.member, (s32)id))\n"
                "                entry |= LC_DISABLED_FLAG;\n"
                "            entries[count++] = (u16)entry;\n"
                "        }\n"
                "    }\n"
                "    work->menu.count = (u16)count;\n"
                "    entries[count] = 0;\n"
                "}\n");
        }
        if (flagsEdit) {
            addBodyReplace(
                composer, "builtin:promotion:purchasable_list", rulesUnit,
                "army_org_build_purchasable_class_list",
                "{\n"
                "    ClassWorkspace *owner;\n"
                "    u16 *entries;\n"
                "    u32 id, count = 0;\n"
                "    army_org_count_class_change_availability();\n"
                "    owner = CLASS_WORK;\n"
                "    entries = owner->choices.values;\n"
                "    for (id = 0; id < LC_CLASS_COUNT; ++id) {\n"
                "        u32 cost;\n"
                "        if (!(LINE_FLAGS(CLASS_FLAGS(owner), id) & 0x80))\n"
                "            continue;\n"
                "        if (!CLASS_DISCOVERED(id))\n"
                "            continue;\n"
                "        entries[count] = (u16)id;\n"
                "        cost = (u32)army_org_get_class_equipment_set_price((u8)id);\n"
                "        if ((u32)g_player_goth < cost || (u8)func_000bf88c((u8)id))\n"
                "            entries[count] |= LC_DISABLED_FLAG;\n"
                "        ++count;\n"
                "    }\n"
                "    entries[count] = 0;\n"
                "    owner->menu.count = (u16)count;\n"
                "}\n");
        }
        if (expanded) {
            const QByteArray memberSel =
                "    if ((checks & 128) && member == ARMY_ORG_EMPTY_SLOT)\n"
                "        return 8;\n"
                "    if (!c->primary_class_id)\n"
                "        return 0;\n"
                "    if ((checks & 4) || ((checks & 256) && mode == 9)) {\n"
                "        u8 primary = c->primary_class_id;\n"
                "        u8 secondary = c->secondary_class_id;\n"
                "        u8 related = lc_named_class_map[primary];\n"
                "        int named = (u32)primary - 81U < 84U;\n"
                "        int restricted = (u32)secondary - 36U < 3U;\n"
                "        int invalid;\n"
                "        if (!related)\n"
                "            related = g_class_records[primary].related_class_id;\n"
                "        invalid = (u32)related - 1U >= 41U;\n"
                "        if ((checks & 256) && mode == 9) {\n"
                "            if (named && invalid)\n"
                "                return 9;\n"
                "            if (restricted || (u32)secondary - 42U < 7U || ((u32)secondary - 42U < 123U && invalid))\n"
                "                return 10;\n"
                "        }\n"
                "        if ((checks & 4) && named && (restricted || invalid))\n"
                "            return 3;\n"
                "    }";
            addTransform(
                composer, "builtin:promotion:member_selection", rulesUnit, {},
                {{"    return c->primary_class_id >= 81;",
                  "    return (u32)c->primary_class_id - 81U < 84U;"},
                 {"    if (override && D_80187C59[primary][0] == secondary) secondary = override;",
                  "    if (override && g_class_records[primary].related_class_id == secondary) secondary = override;"},
                 {"    /* Test for the empty ID before the primary class test when bit 0x80 is requested. */\n"
                  "    if (checks & 128) {\n"
                  "        if (member == 255) result = 8;\n"
                  "    }\n"
                  "    if (result >= 0) return result;\n"
                  "    {\n"
                  "        u8 loaded = c->primary_class_id;\n"
                  "        if ((u8)loaded == 0) result = 0;\n"
                  "        if (result >= 0) return result;\n"
                  "        /*\n"
                  "         * Mode 9 tests the raw secondary before checking locks. Here a nonzero mapping always\n"
                  "         * wins over the related ID.\n"
                  "         */\n"
                  "        if ((checks & 256) && mode == 9) {\n"
                  "            u8 primary = loaded;\n"
                  "            u32 secondary = c->secondary_class_id;\n"
                  "            u8 mapped, override;\n"
                  "            override = D_801EF3B8[(u8)primary];\n"
                  "            mapped = primary;\n"
                  "            if (!override) mapped = D_80187C59[mapped][0];\n"
                  "            else mapped = override;\n"
                  "            /*\n"
                  "             * For primary IDs from 0x51, require a mapped or related ID from 1 through 0x29.\n"
                  "             */\n"
                  "            if (primary >= 81U && (!mapped || (mapped != 0 && mapped >= 42))) result = 9;\n"
                  "            /*\n"
                  "             * Reject secondary 0x24 through 0x26 and 0x2A through 0x30. Higher IDs also fail\n"
                  "             * when the mapped or related ID is zero or at least 0x2A.\n"
                  "             */\n"
                  "            else if ((unsigned)(secondary - 36) < 3 || (unsigned)(secondary - 42) < 7 ||\n"
                  "                    (secondary >= 42U && (!mapped || (mapped != 0 && mapped >= 42)))) result = 10;\n"
                  "        }\n"
                  "        if (result >= 0) return result;\n"
                  "    }\n"
                  "    /*\n"
                  "     * Bit 4 checks only primary IDs from 0x51. Code 3 means secondary is 0x24 through 0x26 or\n"
                  "     * the mapped or related ID falls outside 1 through 0x29.\n"
                  "     */\n"
                  "    if (checks & 4) {\n"
                  "        u8 primary = c->primary_class_id;\n"
                  "        u32 secondary = c->secondary_class_id;\n"
                  "        u8 mapped, override;\n"
                  "        override = D_801EF3B8[(u8)primary];\n"
                  "        mapped = primary;\n"
                  "        if (!override) mapped = D_80187C59[mapped][0];\n"
                  "        else mapped = override;\n"
                  "        if (primary >= 81U && ((u32)(secondary - 36) < 3 || !mapped || (mapped != 0 && mapped >= 42)))\n"
                  "            result = 3;\n"
                  "    }\n"
                  "    if (result >= 0) return result;",
                  memberSel},
                 {"        case 6: {\n"
                  "            u8 mapped = D_801EF3B8[(u8)primary];\n"
                  "            if (!mapped) mapped = D_80187C59[(u8)primary][0];\n"
                  "            if ((unsigned)(secondary - 36) < 3 || (unsigned)(secondary - 42) < 7 ||\n"
                  "                (secondary >= 42U && (!mapped || (mapped != 0 && mapped >= 42)))) result = 9;\n"
                  "            break;\n"
                  "        }",
                  "        case 6: {\n"
                  "            u8 mapped = lc_named_class_map[(u8)primary];\n"
                  "            if (!mapped) mapped = g_class_records[(u8)primary].related_class_id;\n"
                  "            if ((unsigned)(secondary - 36) < 3 || (unsigned)(secondary - 42) < 7 ||\n"
                  "                ((u32)secondary - 42U < 123U && (!mapped || (mapped != 0 && mapped >= 42)))) result = 9;\n"
                  "            break;\n"
                  "        }"}});
        }
    }

    // 3h. army_org_formation_and_class_checks.c (0xc37ec, 0xc3900, 0xc3dac + Trap B D_801EF3B8)
    if (familyMode) {
        const QString checksUnit = "src/ui/dma_00087200/army_org_formation_and_class_checks.c";
        addTransform(composer, "builtin:promotion:checks_config", checksUnit, {},
                     {{"#include \"common/types.h\"",
                       "#include \"common/types.h\"\n" + configPrelude}});
        addBodyReplace(
            composer, "builtin:promotion:masks_compatible", checksUnit,
            "army_org_class_change_masks_compatible",
            "{\n"
            "    u8 first = (u8)first_class, second = (u8)second_class;\n"
            "    u16 mask = (u16)army_org_get_class_category_mask(first);\n"
            "    u16 other = (u16)army_org_get_class_category_mask(second);\n"
            "    if (mask == 8) {\n"
            "        u32 family = (u32)army_org_get_class_change_family(first);\n"
            "        return (family >> 16) == 5 &&\n"
            "               (u16)army_org_get_class_change_family(second) == (u16)family;\n"
            "    }\n"
            "    return (mask == 1 || mask == 2) &&\n"
            "           (first == second || (u16)army_org_get_class_change_family(first)) &&\n"
            "           (mask & other) != 0;\n"
            "}\n");
        QVector<ShiftableAnchoredEdit> c3900Edits{
            {"class_masks_compatible((u8)current, new_class)",
             "army_org_class_change_masks_compatible((u8)current, new_class)"},
            {"(u8)current >= 0x2A",
             "(u32)current - 42U < (LC_CLASS_COUNT > 81 ? 123U : 214U)"},
            {"new_class < 0x51", "new_class < LC_CLASS_COUNT"}};
        if (expanded) {
            c3900Edits.append(ShiftableAnchoredEdit{"D_801EF3B8[primary]", "lc_named_class_map[primary]"});
        }
        addTransform(composer, "builtin:promotion:c3900", checksUnit, "func_000c3900",
                     std::move(c3900Edits));
        const bool bf116 = tools.bugfixes().isEnabled("roster_slot99_and_95_99_off_by_one");
        addBodyReplace(
            composer, "builtin:promotion:c3dac", checksUnit, "func_000c3dac",
            QByteArray(
                "{\n"
                "    u8 *flags = lc_discovery_flags;\n"
                "    unsigned int index, target, primary;\n"
                "    for (index = 1; index < PLAYER_CHARACTER_TABLE_COUNT; ++index) {\n"
                "        CharacterRecord *actor = &g_player_character_records[index].record;\n"
                "        primary = actor->primary_class_id;\n"
                "        target = primary < LC_RECORD_COUNT ? lc_named_class_map[primary] : 0;\n"
                "        if (target == 0) target = actor->secondary_class_id;\n"
                "        if (primary != 0 && target < LC_CLASS_COUNT)\n"
                "            flags[target >> 3] |= (u8)(1U << (target & 7));\n"
                "    }\n"
                "    for (target = 0; target < LC_DISCOVERY_SCAN_COUNT; ++target) {\n"
                "        if (flags[target >> 3] & (1U << (target & 7))) continue;\n"
                "        for (index = 1; index < ") +
                (bf116 ? "100" : "99") +
                "; ++index) {\n"
                "            if (func_000c3900((u8)index, (u8)target)) {\n"
                "                flags[target >> 3] |= (u8)(1U << (target & 7));\n"
                "            }\n"
                "        }\n"
                "    }\n"
                "}\n",
            true);
    }

    // 3i. army_org_class_change_preview.c (0xd0150 + HIGH-A7 radar/alignment < LC_CLASS_COUNT)
    if (familyMode) {
        const QString previewUnit = "src/ui/dma_00087200/army_org_class_change_preview.c";
        addTransform(composer, "builtin:promotion:preview_config", previewUnit, {},
                     {{"#include \"game/army_org.h\"",
                       configPrelude + "#include \"game/army_org.h\""}});
        if (expanded) {
            addTransform(
                composer, "builtin:promotion:preview_radar_expanded", previewUnit,
                "army_org_build_class_requirement_chart",
                {{"    can_preview = selected < 81;",
                  "    can_preview = selected < LC_CLASS_COUNT;"},
                 {"        if ((u16)active_menu->selected_class < 81) {",
                  "        if ((u16)active_menu->selected_class < LC_CLASS_COUNT) {"}});
        }
        addBodyReplace(
            composer, "builtin:promotion:d0150", previewUnit, "func_000d0150",
            "{\n"
            "    ClassWorkspace *owner = CLASS_WORK;\n"
            "    u32 actorId = owner->menu.member, index, count, behavior;\n"
            "    const CharacterRecord *actor;\n"
            "    u8 primary, secondary, alias, previous, target;\n"
            "    if (actorId == 0 || actorId >= 100) {\n"
            "        owner->menu.current = 0;\n"
            "        owner->menu.selected = 0;\n"
            "        owner->menu.cursor = 0;\n"
            "        owner->choices.values[0] = 0;\n"
            "        owner->menu.count = 1;\n"
            "        for (index = 0; index < 4; ++index)\n"
            "            owner->menu.equipment[index] = 0;\n"
            "        owner->menu.can_change = 0;\n"
            "        owner->menu.eligible_count = 0;\n"
            "        owner->menu.current_count = 0;\n"
            "        return;\n"
            "    }\n"
            "    previous = keep_previous ? (u8)owner->menu.selected : 0;\n"
            "    actor = &g_player_character_records[actorId].record;\n"
            "    primary = actor->primary_class_id;\n"
            "    secondary = actor->secondary_class_id;\n"
            "    alias = lc_named_class_map[primary];\n"
            "    target = secondary;\n"
            "    if (alias && g_class_records[primary].related_class_id == secondary)\n"
            "        target = alias;\n"
            "    owner->menu.current = target;\n"
            "    owner->menu.selected = target;\n"
            "    if (keep_previous) target = previous;\n"
            "    army_org_build_class_requirement_chart(target);\n"
            "    army_org_prepare_member_sprite_preview((u16)actorId);\n"
            "    army_org_build_class_change_list();\n"
            "    army_org_count_class_change_availability();\n"
            "    owner = CLASS_WORK;\n"
            "    count = owner->menu.count;\n"
            "    owner->menu.cursor = 0;\n"
            "    for (index = 0; index < count; ++index) {\n"
            "        u32 entry = owner->choices.values[index] & LC_CLASS_MASK;\n"
            "        if (entry == target) {\n"
            "            owner->menu.cursor = (u16)index;\n"
            "            break;\n"
            "        }\n"
            "    }\n"
            "    for (index = 0; index < 4; ++index) {\n"
            "        u16 item = army_org_get_character_equipment(0, (u8)actorId, (u8)(index + 1));\n"
            "        CLASS_WORK->menu.equipment[index] = item;\n"
            "    }\n"
            "    behavior = (u32)army_org_get_class_change_family((u8)CLASS_WORK->menu.selected) >> 16;\n"
            "    CLASS_WORK->menu.can_change = behavior == 1 || behavior == 2 || behavior == 5;\n"
            "    CLASS_WORK->menu.selected = target;\n"
            "}\n");
    }

    // 3j. army_org_menu_input_and_inventory.c (0xc91a0)
    if (familyMode) {
        const QString inputUnit = "src/ui/dma_00087200/army_org_menu_input_and_inventory.c";
        addTransform(composer, "builtin:promotion:input_config", inputUnit, {},
                     {{"#include \"common/bcopy.h\"",
                       "#include \"common/bcopy.h\"\n" + configPrelude}});
        addBodyReplace(
            composer, "builtin:promotion:c91a0", inputUnit,
            "army_org_handle_class_grid_input",
            "{\n"
            "    ClassWorkspace *data = CLASS_WORK;\n"
            "    u32 original = data->menu.cursor;\n"
            "    u32 selected = original;\n"
            "    u16 buttons = D_800E8100;\n"
            "    u16 repeat;\n"
            "    u32 count;\n"
            "    s32 result = 0;\n"
            "    if (buttons & 0x1000)\n"
            "        result = 3;\n"
            "    else if (buttons & 0x8000)\n"
            "        result = 1;\n"
            "    else if (buttons & 0x4000) {\n"
            "        army_org_play_sound_effect(1);\n"
            "        result = 2;\n"
            "    } else {\n"
            "        repeat = D_800E8700;\n"
            "        if (repeat & 0x800) {\n"
            "            if (selected & 3) --selected;\n"
            "        } else if (repeat & 0x400) {\n"
            "            if ((selected & 3) != 3) ++selected;\n"
            "        } else if (repeat & 0x200) {\n"
            "            if (selected >= 4) selected -= 4;\n"
            "        } else if (repeat & 0x100) {\n"
            "            count = data->menu.count;\n"
            "            if (count && (selected >> 2) < ((count - 1) >> 2)) selected += 4;\n"
            "        }\n"
            "        data->menu.cursor = (u16)selected;\n"
            "    }\n"
            "    data = CLASS_WORK;\n"
            "    selected = data->menu.cursor;\n"
            "    if (original == selected)\n"
            "        return result;\n"
            "    count = data->menu.count;\n"
            "    if (!count) {\n"
            "        data->menu.cursor = 0;\n"
            "        return result;\n"
            "    }\n"
            "    if (selected >= count) {\n"
            "        selected = count - 1;\n"
            "        data->menu.cursor = (u16)selected;\n"
            "    }\n"
            "    data->menu.selected = data->choices.values[selected] & LC_CLASS_MASK;\n"
            "    army_org_build_class_equipment_indices();\n"
            "    data = CLASS_WORK;\n"
            "    if (data->menu.mode & 0x200)\n"
            "        army_org_build_purchasable_class_list();\n"
            "    return result;\n"
            "}\n");
    }

    // 3k. army_org_roster_render.c (0xa4a00 — composes cleanly with Chaos Counter!)
    if (familyMode) {
        const QString renderUnit = "src/ui/dma_00087200/army_org_roster_render.c";
        const QByteArray renderHelper =
            "typedef struct {\n"
            "#if LC_DISABLED_FLAG == 128\n"
            "    u8 choice, unused;\n"
            "#else\n"
            "    u16 choice;\n"
            "#endif\n"
            "    u16 visible;\n"
            "} ProjectedClass;\n"
            "typedef struct {\n"
            "    u8 prefix[0x32c];\n"
            "    ProjectedClass rows[LC_DRAW_ROW_CAPACITY];\n"
            "    u32 used;\n"
            "} ClassProjection;\n"
            "typedef struct {\n"
            "    u8 prefix[0x1b10];\n"
            "    u8 matrices[LC_DRAW_ROW_CAPACITY][64];\n"
            "} ClassMatrices;\n"
            "static inline u8 class_draw_style(u16 choice, u16 selected)\n"
            "{\n"
            "    if ((choice & LC_CLASS_MASK) == selected)\n"
            "        return choice & LC_DISABLED_FLAG ? 5 : 0;\n"
            "    return choice & LC_DISABLED_FLAG ? 6 : 4;\n"
            "}\n"
            "static inline void lc_class_render_rows(ClassMatrices *output)\n"
            "{\n"
            "    ClassWorkspace *work = CLASS_WORK;\n"
            "    ClassProjection *projection = (ClassProjection *)work;\n"
            "    u32 modes = work->menu.mode & 0x300;\n"
            "#if LC_CLASS_COUNT > 81\n"
            "    if (modes) {\n"
            "#else\n"
            "    while (modes) {\n"
            "#endif\n"
            "        u32 index = 0;\n"
            "        u32 count = work->menu.count;\n"
            "#if LC_CLASS_COUNT > 81\n"
            "        if (count > LC_CLASS_COUNT)\n"
            "            return;\n"
            "        if (count > 81) {\n"
            "            if (work->menu.cursor > 40)\n"
            "                index = (work->menu.cursor - 40) & ~3U;\n"
            "            if (count > index + 81)\n"
            "                count = index + 81;\n"
            "        }\n"
            "#else\n"
            "        if (modes & 0x100) {\n"
            "            count = 21;\n"
            "            modes &= ~0x100U;\n"
            "        } else {\n"
            "            if (count > LC_CLASS_COUNT)\n"
            "                return;\n"
            "            modes = 0;\n"
            "        }\n"
            "#endif\n"
            "        for (; index < count && projection->used < LC_DRAW_ROW_CAPACITY; ++index) {\n"
            "            float x, y;\n"
            "            u32 row = projection->used;\n"
            "            u16 choice = work->choices.values[index];\n"
            "            if (!choice) {\n"
            "                projection->rows[row].visible = 0;\n"
            "                break;\n"
            "            }\n"
            "            projection->rows[row].choice = choice;\n"
            "            projection->rows[row].visible = 1;\n"
            "            army_org_project_four_column_list_entry(&x, &y, index);\n"
            "            guTranslate(output->matrices[row], x, y, 0);\n"
            "            projection->used = row + 1;\n"
            "        }\n"
            "    }\n"
            "}\n";
        addTransform(
            composer, "builtin:promotion:render_config", renderUnit, {},
            {{"#include \"common/bcopy.h\"",
              "#include \"common/bcopy.h\"\n" + configPrelude},
             {"void army_org_draw_roster_and_windows(u8 *buffer)",
              renderHelper + "\nvoid army_org_draw_roster_and_windows(u8 *buffer)"}});
        addTransform(
            composer, "builtin:promotion:render_rows", renderUnit,
            "army_org_draw_roster_and_windows",
            {{"        /*\n"
              "         * Both class passes start at the first choice and stop at zero. The first visits\n"
              "         * at most 21 entries. The second uses the count at +0x1BFC and appends to\n"
              "         * LIST_COUNT.\n"
              "         */\n"
              "        if (PROJECTION_FLAGS & 0x100) {\n"
              "            for (i = 0; i < 21; i++) {\n"
              "                ProjectionEntry *entry = MEMBER_ENTRY(LIST_COUNT);\n"
              "                if (class_choice(i) == 0) {\n"
              "                    entry->flags = 0;\n"
              "                    break;\n"
              "                }\n"
              "                army_org_project_four_column_list_entry(&draw.entry_x, &draw.entry_y, i);\n"
              "                entry->index = class_choice(i);\n"
              "                entry->flags = 1;\n"
              "                guTranslate(ROSTER_MATRICES(buffer)->members[LIST_COUNT], draw.entry_x, draw.entry_y, 0.0f);\n"
              "                LIST_COUNT++;\n"
              "            }\n"
              "        }\n"
              "        if (PROJECTION_FLAGS & 0x200) {\n"
              "            for (i = 0; i < PROJECTION->class_count; i++) {\n"
              "                ProjectionEntry *entry = MEMBER_ENTRY(LIST_COUNT);\n"
              "                if (class_choice(i) == 0) {\n"
              "                    entry->flags = 0;\n"
              "                    break;\n"
              "                }\n"
              "                army_org_project_four_column_list_entry(&draw.list_x, &draw.list_y, i);\n"
              "                entry->index = class_choice(i);\n"
              "                entry->flags = 1;\n"
              "                guTranslate(ROSTER_MATRICES(buffer)->members[LIST_COUNT], draw.list_x, draw.list_y, 0.0f);\n"
              "                LIST_COUNT++;\n"
              "            }\n"
              "        }",
              "        lc_class_render_rows((ClassMatrices *)buffer);"},
             {"                    if ((entry->index & 0x7F) == PROJECTION->field_5E8) {\n"
              "                        DRAW_COLOR = entry->index & 0x80 ? 5 : 0;\n"
              "                    } else {\n"
              "                        DRAW_COLOR = entry->index & 0x80 ? 6 : 4;\n"
              "                    }\n"
              "                    army_org_set_indexed_panel_color(DRAW_COLOR);\n"
              "                    func_000a7360(entry->index & 0x7F);",
              "                    DRAW_COLOR = class_draw_style(((ClassProjection *)STATE)->rows[i].choice, PROJECTION->field_5E8);\n"
              "                    army_org_set_indexed_panel_color(DRAW_COLOR);\n"
              "                    func_000a7360((u8)(((ClassProjection *)STATE)->rows[i].choice & LC_CLASS_MASK));"}});
    }

    // 3l. army_org_class_equipment_and_roster_panels.c (0x9b0f0 + 0x9bc80 for expandedClasses)
    if (expanded) {
        const QString panelsUnit = "src/ui/dma_00087200/army_org_class_equipment_and_roster_panels.c";
        QByteArray tabsHelper;
        if (options.familyTabs) {
            tabsHelper =
                "static inline void lc_category_tabs(int x, int y, int alpha) {\n"
                "    ClassWorkspace *owner = CLASS_WORK;\n"
                "    ClassTabArt *art = &owner->menu.images->tabs;\n"
                "    u8 *palette = owner->menu.palette + 0x5E0;\n"
                "    u32 selected = owner->menu.category, count = owner->menu.tab_count;\n"
                "    u32 first = (selected / 8) * 8, index;\n"
                "    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);\n"
                "    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);\n"
                "    y += 7;\n"
                "    for (index = first; index < count && index < first + 8; ++index) {\n"
                "        u32 category = owner->tabs.ids[index];\n"
                "        u32 icon = art->icons[category];\n"
                "        u32 color = index == selected ? 0xFFFFFF00 : 0x60606000;\n"
                "        int px = x + 4 + (index - first) * 15;\n"
                "        u32 left, top, right, bottom, uv;\n"
                "        if (px + 14 <= 0 || y + 14 <= 0)\n"
                "            continue;\n"
                "        right = ((px + 14) * 4) & 4095;\n"
                "        bottom = ((y + 14) * 4) & 4095;\n"
                "        uv = (px < 0 ? (-px * 32) << 16 : 0) | (y < 0 ? -y * 32 : 0);\n"
                "        left = px < 0 ? 0 : (px * 4) & 4095;\n"
                "        top = y < 0 ? 0 : (y * 4) & 4095;\n"
                "        army_org_load_8bit_panel_texture(palette, art->pixels[icon], 16, 14);\n"
                "        COMBAT_DRAW_PAIR(0xFA000000, color | (alpha & 255));\n"
                "        COMBAT_DRAW_PAIR(0xE4000000 | (right << 12) | bottom, (left << 12) | top);\n"
                "        COMBAT_DRAW_PAIR(0xE1000000, uv);\n"
                "        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);\n"
                "        COMBAT_DRAW_PAIR(0xE7000000, 0);\n"
                "    }\n"
                "}\n";
        }
        QVector<ShiftableAnchoredEdit> panelEdits{
            {"#include \"game/army_org_class_panel_draw.h\"",
             configPrelude + "#include \"game/army_org_class_panel_draw.h\"\n" + tabsHelper},
            {"(g_army_org_workspace + slot * 2)[0x1BEF]",
             "(u8)CLASS_WORK->classes.ids[slot]", true},
            {"(g_army_org_workspace + 2 * slot)[0x1BEF]",
             "(u8)CLASS_WORK->classes.ids[slot]", true},
            {"((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x1C2E / 2]",
             "CLASS_WORK->current.counts[slot]", true},
            {"((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x1C6E / 2]",
             "CLASS_WORK->eligible.counts[slot]", true}};
        if (options.familyTabs) {
            panelEdits.append(ShiftableAnchoredEdit{
                "    load_panel_numbers();\n"
                "    army_org_load_8bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x5E0, ARMY_ORG_PANEL_ASSETS->image + 0x5128, 112,\n"
                "                  14);\n"
                "    {\n"
                "        s32 visible = 0;\n"
                "        u8 *state = g_army_org_workspace;\n"
                "        row = 0;\n"
                "        /*\n"
                "         * The tab count is at 0x1DFF. Skip zero codes without leaving gaps between\n"
                "         * images.\n"
                "         */\n"
                "        if (g_army_org_workspace[0x1DFF]) {\n"
                "            do {\n"
                "                u8 tab = (state + row)[0x1E00];\n"
                "                if (tab) {\n"
                "                    s32 left = (x + 4) + visible * 15;\n"
                "                    u32 shade = state[0x9D] == row ? 255 : 96;\n"
                "                    COMBAT_DRAW_PAIR(0xFA000000, (shade << 24) | (shade << 16) | (shade << 8) |\n"
                "                                                     (u8)((s16 *)((u8 *)window + 0xE0))[page]);\n"
                "                    PANEL_RECT(left, y + 7, left + 14, y + 21, ((state + row)[0x1E00] - 1) * 14, 0);\n"
                "                    visible++;\n"
                "                }\n"
                "                state = g_army_org_workspace;\n"
                "                row++;\n"
                "            } while (row < (s32)state[0x1DFF]);\n"
                "        }\n"
                "    }",
                "    load_panel_numbers();\n"
                "    lc_category_tabs(x, y, alpha);"});
            panelEdits.append(ShiftableAnchoredEdit{
                "    load_panel_numbers();\n"
                "    army_org_load_8bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x5E0, ARMY_ORG_PANEL_ASSETS->image + 0x5128, 112,\n"
                "                  14);\n"
                "    {\n"
                "        s32 visible = 0;\n"
                "        for (row = 0; row < g_army_org_workspace[0x1DFF]; row++) {\n"
                "            /* Tab codes start at 1. The active shade uses the tab index at 0x9D. */\n"
                "            u8 tab = (g_army_org_workspace + row)[0x1E00];\n"
                "            if (tab) {\n"
                "                s32 left = (x + 4) + visible * 15;\n"
                "                u32 shade = g_army_org_workspace[0x9D] == row ? 255 : 96;\n"
                "                COMBAT_DRAW_PAIR(0xFA000000, (shade << 24) | (shade << 16) | (shade << 8) |\n"
                "                                                 (u8)((s16 *)((u8 *)window + 0xE0))[page]);\n"
                "                PANEL_RECT(left, y + 7, left + 14, y + 21,\n"
                "                           ((g_army_org_workspace + row)[0x1E00] - 1) * 14, 0);\n"
                "                visible++;\n"
                "            }\n"
                "        }\n"
                "    }",
                "    load_panel_numbers();\n"
                "    lc_category_tabs(x, y, alpha);"});
        }
        addTransform(composer, "builtin:promotion:expanded_panels", panelsUnit, {},
                     std::move(panelEdits));
    }
}

} // namespace lordly
