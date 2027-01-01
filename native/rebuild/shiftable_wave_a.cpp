#include "rebuild/shiftable_wave_a.h"
#include "engine/animation_overrides.h"
#include "engine/chaos_counter.h"
#include "engine/day_night_transforms.h"
#include "engine/display_tool.h"
#include "engine/high_attack.h"
#include "engine/icon_artwork.h"
#include "engine/mission_tables.h"
#include "engine/portal_spawner.h"
#include "engine/project.h"
#include "engine/scenarios.h"
#include "engine/tool_artwork.h"
#include "engine/weapon_status.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/elf_linker.h"
#include <QByteArray>
#include <QStringList>
#include <cmath>

namespace lordly {
namespace {

int ruleCycle(int percent) { return int(std::round(18000.0 / percent)); }

QByteArray formatCBytes(const QByteArray &bytes) {
    QByteArray out;
    out.reserve(bytes.size() * 5);
    for (int i = 0; i < bytes.size(); ++i) {
        if (i) {
            out += ',';
            if ((i % 16) == 0)
                out += '\n';
        }
        out += QByteArray::number(quint8(bytes[i]));
    }
    return out;
}

QByteArray formatMatchupRows(int width, int amount) {
    QByteArray out = "{\n";
    for (int r = 0; r < width; ++r) {
        out += "    { ";
        for (int c = 0; c < width; ++c) {
            int val = 0;
            if (r > 0 && r == c)
                val = amount;
            else if ((r == 1 && c == 3) || (r == 3 && c == 1) ||
                     (r == 2 && c == 4) || (r == 4 && c == 2) ||
                     (width > 6 && ((r == 5 && c == 6) || (r == 6 && c == 5))))
                val = -amount;
            out += QByteArray::number(val);
            if (c + 1 < width)
                out += ", ";
        }
        out += " },\n";
    }
    out += "}";
    return out;
}

void addRuleTransform(ShiftableComposer &composer, const QString &id, const QString &unit,
                      const QString &symbol, QVector<ShiftableAnchoredEdit> transforms) {
    ShiftableSourceContribution c;
    c.sourceId = id;
    c.unitPath = unit;
    c.symbol = symbol;
    c.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
    c.kind = ShiftableSourceContribution::Kind::AnchoredTransform;
    c.transforms = std::move(transforms);
    composer.add(std::move(c));
}

void addUnitAppendix(ShiftableComposer &composer, const QString &id, const QString &unit,
                     QByteArray appendix) {
    ShiftableSourceContribution c;
    c.sourceId = id;
    c.unitPath = unit;
    c.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
    c.kind = ShiftableSourceContribution::Kind::UnitAppendix;
    c.replacement = std::move(appendix);
    composer.add(std::move(c));
}

} // namespace

void composeBuiltinShiftableFeatures(const Project &project, ShiftableComposer &composer,
                                     ShiftableManifest &manifest,
                                     QMap<QString, QByteArray> &headerOverrides,
                                     const BuiltinShiftableOptions &options) {
    if (project.rom().revision() != 0)
        return;
    const auto tools = project.tools() ? *project.tools() : ToolSettings::load(project.rom());

    // 1. Zero-SMC High Attack: reorder BattleCommandStream so fixed metadata sits in +0x000..+0x063
    //    and commands[] is trailing (0x4000 B / 16 KiB / 8x in 4 MiB RAM; 0xEF9C B / 60 KiB / 30x in 8 MiB Expansion Pak at 0x80450000).
    //    Factor alloc/free/clear helpers into battle_command_stream_and_stat_modifiers.c (~4.4 KiB overflow)
    //    so battle_scene_state.c (33.6 KiB) and battle_turn_resolution.c (36.7 KiB) stay 100% in-place!
    if (tools.highAttack().enabled()) {
        headerOverrides["include/game/battle_scene.h"] = HighAttack::zeroSmcBattleSceneHeader();
        manifest.highAttack = true;

        // 1a. battle_scene_state.c (ovl_10): delegate scene context + stream alloc & teardown to
        //     compact helpers so battle_scene_state.c shrinks and stays 100% in-place!
        addRuleTransform(
            composer, "builtin:high_attack:scene_init",
            "src/overlays/descriptor_10/battle_scene_state.c", "battle_scene_init",
            {{"    g_battle_scene_context = resource_alloc(sizeof(*g_battle_scene_context));\n"
              "    bzero(g_battle_scene_context, sizeof(*g_battle_scene_context));\n"
              "    /*\n"
              "     * The stream aliases scene +0x57E0. Setting +0x6084 allows petrified character templates\n"
              "     * through the roster builder's status check.\n"
              "     */\n"
              "    g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;",
              "    lc_alloc_battle_stream();"}});
        addRuleTransform(
            composer, "builtin:high_attack:scene_teardown",
            "src/overlays/descriptor_10/battle_scene_state.c", "battle_scene_teardown",
            {{"resource_free(g_battle_scene_context);",
              "lc_free_battle_stream(g_battle_scene_context);"}});

        // 1b. battle_scene_scenery_and_terrain.c (ovl_10): recompile with reordered header and
        //     host lc_alloc_battle_stream / lc_free_battle_stream / lc_clear_battle_stream in ovl_10
        //     (the authoritative owner of g_battle_scene_context & g_battle_command_stream), because
        //     pre-battle cutscenes (002a8d20/002ae3c0) and Recovery Shop (ovl_16) allocate/free
        //     BattleSceneContext while slab:resource-loader-00213b10 is NOT loaded!
        addUnitAppendix(
            composer, "builtin:high_attack:stream_helpers",
            "src/overlays/descriptor_10/battle_scene_scenery_and_terrain.c",
            "void lc_alloc_battle_stream(void) {\n"
            "    BattleCommandStream *stream;\n"
            "    g_battle_scene_context = resource_alloc(sizeof(*g_battle_scene_context));\n"
            "    bzero(g_battle_scene_context, (int)sizeof(*g_battle_scene_context));\n"
            "    if (*(volatile u32 *)0x80000318U >= 0x00800000U) {\n"
            "        stream = (BattleCommandStream *)0x80450000U;\n"
            "        bzero(stream, 0xF000);\n"
            "    } else {\n"
            "        stream = (BattleCommandStream *)resource_alloc(sizeof(*stream));\n"
            "        bzero(stream, (int)sizeof(*stream));\n"
            "    }\n"
            "    g_battle_command_stream = stream;\n"
            "}\n"
            "void lc_free_battle_stream(BattleSceneContext *ctx) {\n"
            "    if (g_battle_command_stream != 0 && (u32)g_battle_command_stream < 0x80400000U &&\n"
            "        (ctx == 0 || (u8 *)g_battle_command_stream != ctx->field_57E0)) {\n"
            "        resource_free(g_battle_command_stream);\n"
            "    }\n"
            "    g_battle_command_stream = 0;\n"
            "    if (ctx != 0) {\n"
            "        resource_free(ctx);\n"
            "    }\n"
            "}\n"
            "void lc_clear_battle_stream(BattleCommandStream *stream) {\n"
            "    bzero(stream->commands, ((u32)stream >= 0x80400000U) ? 0xEF9C : (int)sizeof(stream->commands));\n"
            "}\n");

        // 1b2. Route ALL remaining BattleSceneContext init/teardown sites through ovl_10's
        //      lc_alloc_battle_stream / lc_free_battle_stream so pre-battle cutscenes (e.g.
        //      Tenne Plains Cutscene 14 -> 0xD7 handoff), cutscene roster setups, and Recovery
        //      Shop never leave g_battle_command_stream aliased to the 0x864-byte field_57E0 slot.
        addRuleTransform(
            composer, "builtin:high_attack:cutscene_battle_init",
            "src/lib/dispatcher_002a8d20/cutscene_battle_roster_and_draw.c",
            "cutscene_init_battle_context",
            {{"    g_battle_scene_context = resource_alloc(sizeof(*g_battle_scene_context));\n"
              "    bzero(g_battle_scene_context, sizeof(*g_battle_scene_context));\n"
              "    g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;",
              "    lc_alloc_battle_stream();"}});
        addRuleTransform(
            composer, "builtin:high_attack:cutscene_battle_free",
            "src/lib/dispatcher_002a8d20/cutscene_battle_fade_and_actor_helpers.c",
            "cutscene_release_battle_context",
            {{"        resource_free(g_battle_scene_context);",
              "        lc_free_battle_stream(g_battle_scene_context);"}});
        addRuleTransform(
            composer, "builtin:high_attack:cutscene_roster_init",
            "src/lib/dispatcher_002ae3c0/cutscene_roster_actor_setup.c",
            "func_002B8610",
            {{"    BattleSceneContext *context;\n"
              "    battle_art_load_scene_tables();\n"
              "    context = resource_alloc(sizeof(*context));\n"
              "    g_battle_scene_context = context;\n"
              "    bzero(context, sizeof(*context));\n"
              "    g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;",
              "    battle_art_load_scene_tables();\n"
              "    lc_alloc_battle_stream();"}});
        addRuleTransform(
            composer, "builtin:high_attack:cutscene_roster_free",
            "src/lib/dispatcher_002ae3c0/cutscene_actor_projection_and_scene_draw.c",
            "func_002AE510",
            {{"    resource_free(g_battle_scene_context);",
              "    lc_free_battle_stream(g_battle_scene_context);"}});
        addRuleTransform(
            composer, "builtin:high_attack:shop_recovery_init",
            "src/overlays/descriptor_16/shop_recovery_scene.c",
            "shop_recovery_init_scene",
            {{"    BattleSceneContext *buf;\n", ""},
             {"    buf = resource_alloc(sizeof(*buf));\n"
              "    g_battle_scene_context = buf;\n"
              "    bzero(buf, sizeof(*buf));\n"
              "    g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;",
              "    lc_alloc_battle_stream();"}});
        addRuleTransform(
            composer, "builtin:high_attack:shop_recovery_free",
            "src/overlays/descriptor_16/shop_recovery_scene.c",
            "shop_recovery_release_scene",
            {{"        resource_free(g_battle_scene_context);",
              "        lc_free_battle_stream(g_battle_scene_context);"}});

        // 1c. battle_command_playback.c (00213b10): composes natively with Wave A Attacks.
        {
            QVector<ShiftableAnchoredEdit> playbackEdits{
                {"command = (u8 *)g_battle_command_stream + (g_battle_command_stream->cursor + 0x10u);",
                 "command = g_battle_command_stream->commands + g_battle_command_stream->cursor;"},
                {"if (((u8 *)g_battle_command_stream + g_battle_command_stream->cursor)[0x12] == g_battle_command_stream->elapsed)",
                 "if (command[2] == g_battle_command_stream->elapsed)"}};
            addRuleTransform(composer, "builtin:high_attack:playback",
                             "src/battle/battle_command_playback.c", "func_0021EBBC",
                             std::move(playbackEdits));
        }

        // 1d. battle_update_persuasion_sequence.c (00213b10): recompile with reordered header.
        addUnitAppendix(composer, "builtin:high_attack:persuasion_recompile",
                        "src/battle/battle_update_persuasion_sequence.c",
                        "/* Zero-SMC High Attack recompile */");

        // 1e. battle_command_stream_and_stat_modifiers.c (00213b10): remove +0x10 raw offsets, add capacity guard,
        //     and compose AnimationOverrides when active.
        addRuleTransform(
            composer, "builtin:high_attack:next_offset",
            "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c",
            "battle_command_next_offset",
            {{"record = (u8 *)context + offset;\n"
              "        type = record[0x10];",
              "record = context->commands + offset;\n"
              "        type = record[0];"},
             {"record[0x13]", "record[3]", true},
             {"scan_base = (u8 *)context;\n"
              "            do {\n"
              "                offset++;\n"
              "            } while (*(u8 *)((u32)scan_base + offset + 0x10) == 0);",
              "scan_base = context->commands;\n"
              "            do {\n"
              "                offset++;\n"
              "            } while (offset < (u32)context->length && scan_base[offset] == 0);"}});
        addRuleTransform(
            composer, "builtin:high_attack:remove_cmd",
            "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c",
            "func_0021D374",
            {{"record = (u8 *)initial_context + offset;\n"
              "    type = record[0x10];\n"
              "    /*\n"
              "     * Save the tag at +1 within the record. The delay at +2 is left out of this adjustment.\n"
              "     */\n"
              "    adjustment = record[0x11];",
              "record = initial_context->commands + offset;\n"
              "    type = record[0];\n"
              "    adjustment = record[1];"},
             {"record[0x13]", "record[3]", true}});
        QVector<ShiftableAnchoredEdit> insertEdits;
        insertEdits.append(ShiftableAnchoredEdit{
            "insert_pos = stream_entries + write_offset;",
            "{\n"
            "        u32 lc_cap = ((u32)g_battle_command_stream >= 0x80400000U) ? 0xEF9CU : (u32)sizeof(g_battle_command_stream->commands);\n"
            "        u32 lc_reserve = (command == 0x40 || command == 0x41) ? 0U : 4U;\n"
            "        if ((u32)g_battle_command_stream->length + cmd_size + lc_reserve > lc_cap) {\n"
            "            return;\n"
            "        }\n"
            "    }\n"
            "    insert_pos = stream_entries + write_offset;"});
        addRuleTransform(
            composer, "builtin:high_attack:insert_cmd",
            "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c",
            "func_0021CBC4", std::move(insertEdits));

        // 1f. battle_phases_menu_and_recruitment.c (00213b10): remove hardcoded +0x836/+0x84F/[0x205] offsets.
        addRuleTransform(
            composer, "builtin:high_attack:undead_positions",
            "src/battle/loader_00213b10/battle_phases_menu_and_recruitment.c", {},
            {{"((u8 *)g_battle_command_stream + slot)[0x836]",
              "g_battle_command_stream->field_830[6 + slot]"},
             {"((u8 *)g_battle_command_stream + slot)[0x84F]",
              "((u8 *)g_battle_command_stream->field_848)[7 + slot]"},
             {"((s32 *)g_battle_command_stream)[0x205] = 0;",
              "g_battle_command_stream->length = 0;", true}});

        // 1g. battle_strike_contact.c & battle_update_flee_sequence.c (00213b10): recompile with reordered header.
        addUnitAppendix(composer, "builtin:high_attack:strike_recompile",
                        "src/battle/loader_00213b10/battle_strike_contact.c",
                        "/* Zero-SMC High Attack recompile */");
        addUnitAppendix(composer, "builtin:high_attack:flee_recompile",
                        "src/lib/battle_update_flee_sequence.c",
                        "/* Zero-SMC High Attack recompile */");

        // 1h. battle_turn_resolution.c (0022a280): delegate adaptive stream clear so TU stays in-place.
        addRuleTransform(
            composer, "builtin:high_attack:clear_stream",
            "src/battle/loader_0022a280/battle_turn_resolution.c",
            "battle_build_command_stream",
            {{"bzero(clearContext->commands, sizeof(clearContext->commands));",
              "lc_clear_battle_stream(clearContext);"}});
    }

    // 1i. Relocated Persuasion Table 2 (0x31D32C class behavior: hp_target, flee_hp_pct, counterattack_pct).
    if (options.persuasionTable2Modified) {
        const QString phasesUnit = "src/battle/loader_00213b10/battle_phases_menu_and_recruitment.c";
        const bool bugfix211 = tools.bugfixes().isEnabled("wild_monster_talk_table_and_target_fixes");
        addRuleTransform(
            composer, "builtin:persuasion:table2_decl", phasesUnit, {},
            {{"extern const double D_801E6658;",
              "extern const double D_801E6658;\nextern u8 lc_persuasion_table2_key[];"}});
        addRuleTransform(
            composer, "builtin:persuasion:table2_lookup", phasesUnit,
            "battle_get_class_persuasion_values",
            {{"u8 *resource = resource_dma_read(0, 0x31D32C);",
              "u8 *resource = resource_dma_read(0, (u32)lc_persuasion_table2_key);"}});
        if (!bugfix211) {
            addRuleTransform(
                composer, "builtin:persuasion:table2_inline_forward", phasesUnit, {},
                {{"static inline void lookup_class_values(u8 class_id, u8 *first, u8 *second, u8 *third)\n"
                  "{\n"
                  "    u8 *resource = resource_dma_read(0, 0x31D32C);\n"
                  "    u8 *table = resource + ((s32 *)resource)[1];\n"
                  "    int offset;\n"
                  "\n"
                  "    for (offset = 0; table[offset] != 0xFF; offset += 4) {\n"
                  "        if (table[offset] == class_id) {\n"
                  "            break;\n"
                  "        }\n"
                  "    }\n"
                  "    if (first) {\n"
                  "        *first = table[offset + 1];\n"
                  "    }\n"
                  "    if (second) {\n"
                  "        *second = table[offset + 2];\n"
                  "    }\n"
                  "    if (third) {\n"
                  "        *third = table[offset + 3];\n"
                  "    }\n"
                  "    resource_free(resource);\n"
                  "}",
                  "static inline void lookup_class_values(u8 class_id, u8 *first, u8 *second, u8 *third)\n"
                  "{\n"
                  "    battle_get_class_persuasion_values(class_id, first, second, third);\n"
                  "}"}});
        }
    }

    // 2. Battle BGM overrides in battle_play_bgm (slab:resource-loader-00213b10).
    if (!tools.battleBgm().isDefault()) {
        const auto &bgm = tools.battleBgm();
        manifest.battleBgm = bgm.json();
        QVector<ShiftableAnchoredEdit> edits;
        if (bgm.finalBoss != BattleBgmSettings::defaultFinalBoss)
            edits.append(ShiftableAnchoredEdit{"PLAY(31);", QString("PLAY(%1);").arg(bgm.finalBoss).toLatin1()});
        if (bgm.bossGroupA != BattleBgmSettings::defaultBossGroupA)
            edits.append(ShiftableAnchoredEdit{"PLAY(29);", QString("PLAY(%1);").arg(bgm.bossGroupA).toLatin1()});
        if (bgm.bossGroupB != BattleBgmSettings::defaultBossGroupB)
            edits.append(ShiftableAnchoredEdit{"PLAY(30);", QString("PLAY(%1);").arg(bgm.bossGroupB).toLatin1()});
        if (bgm.bossFallback != BattleBgmSettings::defaultBossFallback)
            edits.append(ShiftableAnchoredEdit{"PLAY(28);", QString("PLAY(%1);").arg(bgm.bossFallback).toLatin1()});
        if (bgm.legion != BattleBgmSettings::defaultLegion)
            edits.append(ShiftableAnchoredEdit{"PLAY(27);", QString("PLAY(%1);").arg(bgm.legion).toLatin1()});
        if (bgm.normal != BattleBgmSettings::defaultNormal)
            edits.append(ShiftableAnchoredEdit{"PLAY(26);", QString("PLAY(%1);").arg(bgm.normal).toLatin1()});
        if (!edits.isEmpty()) {
            addRuleTransform(
                composer, "builtin:battle_bgm",
                "src/battle/loader_00213b10/battle_phases_menu_and_recruitment.c",
                "battle_play_bgm", std::move(edits));
        }
    }

    // 2b. Global situation BGM overrides (14 non-battle situations across menus, world map, outcomes).
    if (!tools.situationBgm().isDefault()) {
        const auto &s = tools.situationBgm();
        manifest.situationBgm = s.json();
        if (s.introLogo != SituationBgmSettings::defaultIntroLogo) {
            addRuleTransform(
                composer, "builtin:situation_bgm:intro_logo",
                "src/overlays/descriptor_15/campaign_intro_scene.c", {},
                {{"if (++current->resources.frame == 50) func_0003fb94(&g_bgm_sound_channel, 52);",
                  QString("if (++current->resources.frame == 50) func_0003fb94(&g_bgm_sound_channel, %1);")
                      .arg(s.introLogo)
                      .toLatin1()}});
        }
        if (s.titleScreen != SituationBgmSettings::defaultTitleScreen) {
            addRuleTransform(
                composer, "builtin:situation_bgm:title_screen",
                "src/overlays/descriptor_15/campaign_start_menu_and_scene_resources.c", {},
                {{"if (!D_801BA6F0) func_0003FC40(&g_bgm_sound_channel, 0, 10);",
                  QString("if (!D_801BA6F0) func_0003FC40(&g_bgm_sound_channel, %1, 10);")
                      .arg(s.titleScreen)
                      .toLatin1()}});
        }
        if (s.prologue != SituationBgmSettings::defaultPrologue) {
            addRuleTransform(
                composer, "builtin:situation_bgm:prologue",
                "src/overlays/descriptor_06/prologue_card_script.c", {},
                {{"case 20: D_801B3390->pc++; func_0003FC40(&g_bgm_sound_channel, 0x35, 40); break;",
                  QString("case 20: D_801B3390->pc++; func_0003FC40(&g_bgm_sound_channel, %1, 40); break;")
                      .arg(s.prologue)
                      .toLatin1()}});
        }
        if (s.newGameMenu != SituationBgmSettings::defaultNewGameMenu) {
            addRuleTransform(
                composer, "builtin:situation_bgm:new_game",
                "src/overlays/descriptor_17/campaign_menu_choices_and_launch.c",
                "func_0006b488",
                {{"case 1:\n        func_0003fb94(&g_bgm_sound_channel, 3);",
                  QString("case 1:\n        func_0003fb94(&g_bgm_sound_channel, %1);")
                      .arg(s.newGameMenu)
                      .toLatin1()},
                 {"case 7:\n        func_0003fb94(&g_bgm_sound_channel, 3);",
                  QString("case 7:\n        func_0003fb94(&g_bgm_sound_channel, %1);")
                      .arg(s.newGameMenu)
                      .toLatin1()}});
        }
        if (s.saveLoadMenu != SituationBgmSettings::defaultSaveLoadMenu) {
            addRuleTransform(
                composer, "builtin:situation_bgm:save_load",
                "src/overlays/descriptor_15/save_menu_load_scene.c", {},
                {{"case 0:\n        func_0003FC40(&g_bgm_sound_channel, 4, 10);",
                  QString("case 0:\n        func_0003FC40(&g_bgm_sound_channel, %1, 10);")
                      .arg(s.saveLoadMenu)
                      .toLatin1()}});
        }
        if (s.worldMap != SituationBgmSettings::defaultWorldMap) {
            addRuleTransform(
                composer, "builtin:situation_bgm:world_map_ctrl",
                "src/lib/loader_00079730/world_map_controller.c", {},
                {{"if (g_bgm_sound_channel[0].saved[0] != 7) {\n        func_0003FC40(g_bgm_sound_channel, 6, 10);\n    }",
                  QString("if (g_bgm_sound_channel[0].saved[0] != %1) {\n        func_0003FC40(g_bgm_sound_channel, %2, 10);\n    }")
                      .arg(s.worldMap + 1)
                      .arg(s.worldMap)
                      .toLatin1()}});
            addRuleTransform(
                composer, "builtin:situation_bgm:world_map_launch",
                "src/overlays/descriptor_17/campaign_menu_choices_and_launch.c",
                "func_0006b488",
                {{"case 21:\n        func_0003fb94(&g_bgm_sound_channel, 6);",
                  QString("case 21:\n        func_0003fb94(&g_bgm_sound_channel, %1);")
                      .arg(s.worldMap)
                      .toLatin1()}});
        }
        if (s.organizeAndReport != SituationBgmSettings::defaultOrganizeAndReport) {
            addRuleTransform(
                composer, "builtin:situation_bgm:organize",
                "src/lib/dispatcher_00286bd0/cutscene_panel_scene_and_subject_grid.c", {},
                {{"g_cutscene_panel_params->field0C = resource_load_decompressed(0x1885534);\n    func_0003FC40(&g_bgm_sound_channel, 7, 5);",
                  QString("g_cutscene_panel_params->field0C = resource_load_decompressed(0x1885534);\n    func_0003FC40(&g_bgm_sound_channel, %1, 5);")
                      .arg(s.organizeAndReport)
                      .toLatin1()},
                 {"g_cutscene_panel_params->field0C = resource_load_decompressed(0x01885534);\n    func_0003FC40(&g_bgm_sound_channel, 7, 5);",
                  QString("g_cutscene_panel_params->field0C = resource_load_decompressed(0x01885534);\n    func_0003FC40(&g_bgm_sound_channel, %1, 5);")
                      .arg(s.organizeAndReport)
                      .toLatin1()}});
        }
        if (s.shopAndChurch != SituationBgmSettings::defaultShopAndChurch) {
            addRuleTransform(
                composer, "builtin:situation_bgm:shop_church",
                "src/overlays/descriptor_16/shop_recovery_scene.c", {},
                {{"*(s16 **)task->unk00 = D_8022C880;\n        func_0003FC40(&g_bgm_sound_channel, 55, 10);",
                  QString("*(s16 **)task->unk00 = D_8022C880;\n        func_0003FC40(&g_bgm_sound_channel, %1, 10);")
                      .arg(s.shopAndChurch)
                      .toLatin1()}});
        }
        if (s.classDemo != SituationBgmSettings::defaultClassDemo) {
            addRuleTransform(
                composer, "builtin:situation_bgm:class_demo",
                "src/lib/loader_0023b220/class_demo_scene.c", {},
                {{"case 0:\n        func_0003FC40(&g_bgm_sound_channel, 2, 10);",
                  QString("case 0:\n        func_0003FC40(&g_bgm_sound_channel, %1, 10);")
                      .arg(s.classDemo)
                      .toLatin1()}});
        }
        if (s.chapterCard != SituationBgmSettings::defaultChapterCard) {
            addRuleTransform(
                composer, "builtin:situation_bgm:chapter_card",
                "src/overlays/descriptor_15/cutscene_caption_sequence.c", {},
                {{"case 2:\n        func_0003fb94(&g_bgm_sound_channel, 16);",
                  QString("case 2:\n        func_0003fb94(&g_bgm_sound_channel, %1);")
                      .arg(s.chapterCard)
                      .toLatin1()}});
        }
        if (s.stageVictory != SituationBgmSettings::defaultStageVictory) {
            addRuleTransform(
                composer, "builtin:situation_bgm:stage_victory",
                "src/overlays/descriptor_07/stage_map_events_and_outcomes.c", {},
                {{"if (final_word != 0xB) {\n                func_0003FC40((SoundChannel *)(final_state - 0x2C), 0xA, 0xA);\n            }",
                  QString("if (final_word != %1) {\n                func_0003FC40((SoundChannel *)(final_state - 0x2C), %2, 0xA);\n            }")
                      .arg(s.stageVictory + 1)
                      .arg(s.stageVictory)
                      .toLatin1()}});
        }
        if (s.stageDefeat != SituationBgmSettings::defaultStageDefeat) {
            addRuleTransform(
                composer, "builtin:situation_bgm:stage_defeat",
                "src/overlays/scenario/loader_001a2c20/stage_map_defeat_transition.c", {},
                {{"D_80216F70 ^= D_80216F70;\n    func_0003FC40(&g_bgm_sound_channel, 11, 10);",
                  QString("D_80216F70 ^= D_80216F70;\n    func_0003FC40(&g_bgm_sound_channel, %1, 10);")
                      .arg(s.stageDefeat)
                      .toLatin1()}});
        }
        if (s.battleVictory != SituationBgmSettings::defaultBattleVictory ||
            s.battleDefeat != SituationBgmSettings::defaultBattleDefeat) {
            QVector<ShiftableAnchoredEdit> outcomeEdits;
            if (s.battleVictory != SituationBgmSettings::defaultBattleVictory) {
                outcomeEdits.append(
                    {"func_0003FC40(&g_bgm_sound_channel, 33, 10);",
                     QString("func_0003FC40(&g_bgm_sound_channel, %1, 10);").arg(s.battleVictory).toLatin1()});
            }
            if (s.battleDefeat != SituationBgmSettings::defaultBattleDefeat) {
                outcomeEdits.append(
                    {"func_0003FC40(&g_bgm_sound_channel, 32, 10);",
                     QString("func_0003FC40(&g_bgm_sound_channel, %1, 10);").arg(s.battleDefeat).toLatin1()});
            }
            addRuleTransform(
                composer, "builtin:situation_bgm:battle_outcomes",
                "src/battle/loader_00213b10/battle_phases_menu_and_recruitment.c", {},
                std::move(outcomeEdits));
        }
    }

    // 2c. Custom Music Library (slots 0..127: LCBGM1 VADPCM cartridge streaming + native libmus MIDI).
    //     Uses 0 bytes of extra RAM by DMAing a 16-byte LcBgmEntry from ROM tail via CHANNEL_40(channel)->song.
    const auto customMusic = project.customMusic() ? *project.customMusic()
                                                   : CustomMusicLibrary::load(project.rom());
    if (!customMusic.isEmpty()) {
        manifest.customMusic = QJsonObject{{"pending", true}};
        addRuleTransform(
            composer, "builtin:custom_music:loader_decls",
            "src/boot/loader_0003f1b0/tu_0003f758.c", {},
            {{"extern s32 D_80164760;",
              "extern s32 D_80164760;\n"
              "extern MusBank D_80164770;\n"
              "extern void func_000121b4(MusBank *bank, u8 *wave_bank);\n"
              "extern u8 lc_custom_bgm_table_rom[];"}});
        addRuleTransform(
            composer, "builtin:custom_music:loader",
            "src/boot/loader_0003f1b0/tu_0003f758.c", "func_0003fa18",
            {{"    s32 index = channel->saved[0] - 1;\n"
              "\n"
              "    if (func_00011f08(channel->handle))\n"
              "        func_00011e54(channel->handle, 0);\n"
              "    func_0001a380(D_800EB4F0[index].start, CHANNEL_40(channel)->song,\n"
              "                  D_800EB4F0[index].end - D_800EB4F0[index].start + 4);\n"
              "    func_000118c4(2, D_800EB2E0[index].volume);\n"
              "    start_channel(channel, index);\n"
              "    CHANNEL_10(channel)->field_20 = channel->saved[0];",
              "    s32 index = channel->saved[0] - 1;\n"
              "    u8 *buf = CHANNEL_40(channel)->song;\n"
              "\n"
              "    if (func_00011f08(channel->handle))\n"
              "        func_00011e54(channel->handle, 0);\n"
              "    if ((u32)index < 128U && &channel->handle != &D_800EB150.handle) {\n"
              "        u32 e0, e1, e2, e3;\n"
              "        func_0001a380((u32)lc_custom_bgm_table_rom + ((u32)index << 4), buf, 16U);\n"
              "        e0 = ((u32 *)buf)[0];\n"
              "        e1 = ((u32 *)buf)[1];\n"
              "        e2 = ((u32 *)buf)[2];\n"
              "        e3 = ((u32 *)buf)[3];\n"
              "        if (e0 != 0U) {\n"
              "            u32 vol = e3 >> 16;\n"
              "            u32 song_rel = e3 & 0xFFFFU;\n"
              "            s32 rev = (e2 != 0U) ? 0 : 13;\n"
              "            func_0001a380(e0, buf, e1);\n"
              "            func_000118c4(2, (s32)vol);\n"
              "            if (e2 != 0U) {\n"
              "                func_000121b4((MusBank *)buf, (u8 *)e2);\n"
              "                func_000121f0((MusBank *)buf);\n"
              "            } else {\n"
              "                func_000121f0(&D_80164770);\n"
              "            }\n"
              "            channel->handle = func_000118f0(buf + song_rel);\n"
              "            func_0001212c(*(volatile s32 *)&channel->handle, rev);\n"
              "            CHANNEL_10(channel)->field_20 = channel->saved[0];\n"
              "            return;\n"
              "        }\n"
              "    }\n"
              "    if ((u32)index >= 66U) {\n"
              "        CHANNEL_10(channel)->field_20 = channel->saved[0];\n"
              "        return;\n"
              "    }\n"
              "    if (&channel->handle != &D_800EB150.handle)\n"
              "        func_000121f0(&D_80164770);\n"
              "    func_0001a380(D_800EB4F0[index].start, buf,\n"
              "                  D_800EB4F0[index].end - D_800EB4F0[index].start + 4);\n"
              "    func_000118c4(2, D_800EB2E0[index].volume);\n"
              "    start_channel(channel, index);\n"
              "    CHANNEL_10(channel)->field_20 = channel->saved[0];"}});

        // Extend Sound Test list (campaign_music_menu.c) with any added custom slots 66..127.
        QVector<int> addedSlots;
        for (auto it = customMusic.tracks().cbegin(); it != customMusic.tracks().cend(); ++it)
            if (it.key() >= CustomMusicLibrary::firstAddedSlot)
                addedSlots.append(it.key());
        if (!addedSlots.isEmpty()) {
            QByteArray extraList;
            for (int s : addedSlots)
                extraList += QString(" %1,").arg(s).toLatin1();
            const int newFull = 61 + int(addedSlots.size());
            const int newShort = 59 + int(addedSlots.size());
            addRuleTransform(
                composer, "builtin:custom_music:sound_test",
                "src/overlays/descriptor_15/campaign_music_menu.c", {},
                {{"    61, 62, 63, 64, 65,\n};",
                  QByteArray("    61, 62, 63, 64, 65,") + extraList + "\n};"},
                 {"    state->count = 61;\n"
                  "    limit = 61;\n"
                  "    if (full_list == 0) {\n"
                  "        limit = 59;\n"
                  "    }",
                  QString("    state->count = %1;\n"
                          "    limit = %1;\n"
                          "    if (full_list == 0) {\n"
                          "        limit = %2;\n"
                          "    }").arg(newFull).arg(newShort).toLatin1()},
                 {"    for (; index < 61; entry++, index++, byte_offset += sizeof(*entry)) {",
                  QString("    for (; index < %1; entry++, index++, byte_offset += sizeof(*entry)) {")
                      .arg(newFull)
                      .toLatin1()}});
        }
    }

    // 3. Stage-Map Fatigue Tier Indicator (ovl_07 TLUT + ovl_09 + slab:scenario-loader-00188b60).
    //    Recolors the >= 70 fatigue gauge fill into three distinct visual tiers matching the exact
    //    combat penalty cliffs: 70-79 Yellow (-5%), 80-89 Orange (-18%), 90-100 Red (-40%).
    if (tools.fatigueTierHud()) {
        manifest.fatigueTierHud = true;
        addUnitAppendix(
            composer, "builtin:fatigue_hud:tlut",
            "src/overlays/descriptor_07/stage_map_textures_and_framebuffer.c",
            "const u16 lc_fatigue_tier_tlut[3][16] __attribute__((aligned(8))) = {\n"
            "    { 0x41D1, 0x41D1, 0x62D9, 0x62D9, 0x6B1D, 0x6B1D, 0x7413, 0x9D59,\n"
            "      0x8413, 0xDEE6, 0xE5C1, 0xE5C1, 0xFFE9, 0xFFE9, 0x0001, 0x0001 },\n"
            "    { 0x41D1, 0x41D1, 0x62D9, 0x62D9, 0x6B1D, 0x6B1D, 0x7413, 0x9D59,\n"
            "      0x8413, 0xDEE6, 0xEB41, 0xEB41, 0xFD05, 0xFD05, 0x0001, 0x0001 },\n"
            "    { 0x41D1, 0x41D1, 0x62D9, 0x62D9, 0x6B1D, 0x6B1D, 0x7413, 0x9D59,\n"
            "      0x8413, 0xDEE6, 0xB043, 0xB043, 0xF1C7, 0xF1C7, 0x0001, 0x0001 },\n"
            "};\n");
        addRuleTransform(
            composer, "builtin:fatigue_hud:summary_decl",
            "src/overlays/descriptor_09/stage_map_squad_summary.c", {},
            {{"extern const u16 D_801EC740[];",
              "extern const u16 D_801EC740[];\nextern const u16 lc_fatigue_tier_tlut[3][16];"}});
        addRuleTransform(
            composer, "builtin:fatigue_hud:summary_player",
            "src/overlays/descriptor_09/stage_map_squad_summary.c", {},
            {{"g_display_list_cursor = fatigue_setup + 3;\n"
              "            fatigue_setup[2].first = 0xFD100000;\n"
              "            fatigue_setup[2].second = (u32)D_801EC740;",
              "g_display_list_cursor = fatigue_setup + 3;\n"
              "            fatigue_setup[2].first = 0xFD100000;\n"
              "            {\n"
              "                u32 lc_f = (most_fatigued_member < 100) ? g_player_character_records[most_fatigued_member].record.fatigue : 0U;\n"
              "                fatigue_setup[2].second = (u32)(lc_f >= 90 ? lc_fatigue_tier_tlut[2] : lc_f >= 80 ? lc_fatigue_tier_tlut[1] : lc_f >= 70 ? lc_fatigue_tier_tlut[0] : D_801EC740);\n"
              "            }"}});
        addRuleTransform(
            composer, "builtin:fatigue_hud:summary_enemy",
            "src/overlays/descriptor_09/stage_map_squad_summary.c", {},
            {{"D_800E9BA0 = fatigue_setup + 3;\n"
              "        fatigue_setup[2].first = 0xFD100000;\n"
              "        fatigue_setup[2].second = (u32)D_801EC740;",
              "D_800E9BA0 = fatigue_setup + 3;\n"
              "        fatigue_setup[2].first = 0xFD100000;\n"
              "        {\n"
              "            u32 lc_f = (most_fatigued_index < 100) ? g_scenario_character_records[most_fatigued_index].fatigue : 0U;\n"
              "            fatigue_setup[2].second = (u32)(lc_f >= 90 ? lc_fatigue_tier_tlut[2] : lc_f >= 80 ? lc_fatigue_tier_tlut[1] : lc_f >= 70 ? lc_fatigue_tier_tlut[0] : D_801EC740);\n"
              "        }"}});
        addRuleTransform(
            composer, "builtin:fatigue_hud:list_decl",
            "src/overlays/descriptor_09/stage_map_unit_and_site_selection.c", {},
            {{"extern u8 D_800E7AB8;",
              "extern u8 D_800E7AB8;\nextern const u16 lc_fatigue_tier_tlut[3][16];"}});
        addRuleTransform(
            composer, "builtin:fatigue_hud:list_draw",
            "src/overlays/descriptor_09/stage_map_unit_and_site_selection.c",
            "stage_map_draw_unit_and_site_selection",
            {{"COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801EC740);",
              "COMBAT_DRAW_PAIR(0xFD100000, (u32)((u32)digit_selected >= 90 ? lc_fatigue_tier_tlut[2] : (u32)digit_selected >= 80 ? lc_fatigue_tier_tlut[1] : (u32)digit_selected >= 70 ? lc_fatigue_tier_tlut[0] : D_801EC740));"}});
        addRuleTransform(
            composer, "builtin:fatigue_hud:member_decl",
            "src/overlays/scenario/loader_00188b60/stage_map_squad_member_panels.c", {},
            {{"extern const u16 D_801EC740[];",
              "extern const u16 D_801EC740[];\nextern const u16 lc_fatigue_tier_tlut[3][16];"}});
        addRuleTransform(
            composer, "builtin:fatigue_hud:member_draw",
            "src/overlays/scenario/loader_00188b60/stage_map_squad_member_panels.c", {},
            {{"fatigue_texture[2].second = (u32)D_801EC740;",
              "{\n"
              "            u32 lc_f = (member_index < 0x64)\n"
              "                ? (record_pool == 0 ? g_player_character_records[member_index].record.fatigue\n"
              "                                    : g_scenario_character_records[member_index].fatigue)\n"
              "                : 0U;\n"
              "            fatigue_texture[2].second = (u32)(lc_f >= 90 ? lc_fatigue_tier_tlut[2] : lc_f >= 80 ? lc_fatigue_tier_tlut[1] : lc_f >= 70 ? lc_fatigue_tier_tlut[0] : D_801EC740);\n"
              "        }"},
             {"            float fatigue_ratio;\n"
              "\n"
              "            if (record_pool == 0) {\n"
              "                fatigue_percent = g_player_character_records[member_index].record.fatigue;\n"
              "                fatigue_ratio = 100.0f;\n"
              "            } else {\n"
              "                fatigue_percent = g_scenario_character_records[member_index].fatigue;\n"
              "                fatigue_ratio = 100.0f;\n"
              "            }\n"
              "            fatigue_tile_offset = 0;\n"
              "            fatigue_ratio = (float)fatigue_percent / fatigue_ratio;\n"
              "            /* This texture switch at 70 percent is separate from get_fatigue_scale. */\n"
              "            if (fatigue_ratio >= 0.7f) {\n"
              "                fatigue_tile_offset = 0x10;\n"
              "            }",
              "            fatigue_percent = (record_pool == 0)\n"
              "                ? g_player_character_records[member_index].record.fatigue\n"
              "                : g_scenario_character_records[member_index].fatigue;\n"
              "            fatigue_tile_offset = (fatigue_percent >= 70) ? 0x10 : 0;"}});
    }

    // 4. Portal Spawners (Key 54 in-place fast path, or ROM-streamed any-scenario runtime inside ovl_07).
    const auto portalSpawner =
        project.portalSpawner() ? *project.portalSpawner() : PortalSpawner::load(project.rom());
    if (portalSpawner.isRetailKey54Only()) {
        manifest.portalSpawner = portalSpawner.json();
        QByteArray spawnInit = "StageMapSpawn D_801E8580[4] = {\n";
        for (int i = 0; i < PortalSpawner::legacyWaveCount; ++i) {
            const auto &pl = portalSpawner.rows()[i].placement;
            spawnInit += QString("    { %1, %2, %3, %4, %5, %6, %7, %8 },\n")
                             .arg(pl[0]).arg(pl[1]).arg(pl[2]).arg(pl[3])
                             .arg(pl[4]).arg(pl[5]).arg(pl[6]).arg(pl[7])
                             .toLatin1();
        }
        spawnInit += "};";

        QByteArray tmplInit = "u8 D_801E85A0[4][sizeof(CharacterTemplate)] = {\n";
        for (int i = 0; i < PortalSpawner::legacyWaveCount; ++i) {
            const auto &sq = portalSpawner.rows()[i].squad;
            tmplInit += "    {\n        ";
            for (int b = 0; b < 35; ++b) {
                tmplInit += QByteArray::number(int(u8(sq, b))) + ", ";
                if (b == 6 || b == 15)
                    tmplInit += "\n        ";
            }
            tmplInit += "\n    },\n";
        }
        tmplInit += "};";

        addRuleTransform(
            composer, "builtin:key54_portals:tables",
            "src/overlays/descriptor_07/stage_map_commands_and_routes.c", {},
            {{"StageMapSpawn D_801E8580[4] = {\n"
              "    { 80, 3, 4, 4, 196, 98, 8, 11 },\n"
              "    { 80, 2, 8, 4, 227, 113, 8, 13 },\n"
              "    { 80, 2, 6, 4, 196, 98, 8, 12 },\n"
              "    { 80, 3, 10, 4, 227, 113, 8, 14 },\n"
              "};",
              spawnInit},
             {"u8 D_801E85A0[4][sizeof(CharacterTemplate)] = {\n"
              "    {\n"
              "        54, 1, 0, 0, 0, 0, 2,\n"
              "        55, 0, 0, 64, 0, 0, 7, 0, 0,\n"
              "        55, 0, 0, 0, 0, 0, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,\n"
              "    },\n"
              "    {\n"
              "        54, 1, 0, 0, 0, 0, 5,\n"
              "        53, 0, 0, 2, 0, 0, 7, 8, 0,\n"
              "        53, 0, 0, 0, 0, 0, 1, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,\n"
              "    },\n"
              "    {\n"
              "        116, 2, 0, 0, 0, 0, 8,\n"
              "        53, 0, 0, 0, 0, 0, 7, 9, 0,\n"
              "        55, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,\n"
              "    },\n"
              "    {\n"
              "        49, 2, 0, 0, 0, 0, 2,\n"
              "        55, 0, 0, 0, 0, 0, 8, 0, 0,\n"
              "        54, 0, 0, 0, 0, 0, 1, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,\n"
              "    },\n"
              "};",
              tmplInit}});

        const auto &h = portalSpawner.hours();
        if (h != PortalSpawner::defaultHours) {
            addRuleTransform(
                composer, "builtin:key54_portals:hours",
                "src/overlays/descriptor_07/stage_map_advance_clock.c", "func_00105A6C",
                {{"if (hour == 3 || hour == 9 || hour == 15 || hour == 21) {",
                  QString("if (hour == %1 || hour == %2 || hour == %3 || hour == %4) {")
                      .arg(h[0]).arg(h[1]).arg(h[2]).arg(h[3])
                      .toLatin1()}});
        }
    } else if (portalSpawner.needsGeneralizedRuntime()) {
        manifest.portalSpawner = portalSpawner.json();
        const bool overrideKey54 = portalSpawner.key54UsesGeneralizedRuntime();
        const bool usesCustomFlags = portalSpawner.usesCustomStoryFlags();
        const int maxStagePortals = portalSpawner.maxActivePortalsInAnyScenario();

        if (maxStagePortals > 0) {
            QByteArray portalCode;
            portalCode += "extern u8 lc_portal_table_rom[];\n";
            portalCode += "extern u8 g_scenario_character_records[][0x34];\n";
            portalCode += "extern u8 g_stage_site_records[][0x24];\n";
            portalCode += "extern u8 D_80196A2D, D_80196A33;\n";
            portalCode += "extern s32 D_801F0DE0;\n";
            portalCode += "extern s16 D_801936B8[];\n";
            portalCode += "extern u16 D_801953F4[];\n";
            portalCode += "extern s32 event_flag_test(s16 flag);\n";
            if (usesCustomFlags)
                portalCode += "extern u8 lc_custom_story_flags[];\n";
            portalCode += QString("#define LC_MAX_STAGE_PORTALS %1\n").arg(maxStagePortals).toLatin1();
            portalCode +=
                "#define LC_PORTAL_DMA_ALIGN16(buf) ((u8 *)((((u32)(buf) + 15U) >> 4) << 4))\n"
                "typedef struct {\n"
                "    u32 portals_rel;\n"
                "    u32 waves_rel;\n"
                "    u32 stage_hour_mask;\n"
                "    u16 portal_count;\n"
                "    u16 pad;\n"
                "} LcPortalStageDir;\n"
                "typedef struct {\n"
                "    u32 hour_mask;\n"
                "    u16 start_param;\n"
                "    u16 stop_param;\n"
                "    u16 wave_count;\n"
                "    u16 first_wave;\n"
                "    u8 map_x;\n"
                "    u8 map_z;\n"
                "    u8 facing;\n"
                "    u8 max_active;\n"
                "    u8 max_total;\n"
                "    u8 flags;\n"
                "    u8 start_cond;\n"
                "    u8 stop_cond;\n"
                "    u8 route_mode;\n"
                "    u8 move_mode;\n"
                "    u8 idle_mode;\n"
                "    u8 target_site;\n"
                "    u8 target_x;\n"
                "    u8 target_z;\n"
                "    u8 pad[6];\n"
                "} LcPortalDef;\n"
                "typedef struct {\n"
                "    u8 squad[35];\n"
                "    u8 alignment;\n"
                "    u8 strategy;\n"
                "    u8 supply_policy;\n"
                "    u8 eset_node_id;\n"
                "    u8 need_chars;\n"
                "    u8 need_soldiers;\n"
                "    u8 pad0;\n"
                "    u16 drop_item_id;\n"
                "    u8 pad1[4];\n"
                "} LcPortalWave;\n"
                "typedef struct {\n"
                "    u16 last_stamp;\n"
                "    u16 wave_cursor;\n"
                "    u8 total_spawned;\n"
                "    u8 pad;\n"
                "} LcPortalState;\n"
                "typedef char lc_assert_pdir[(sizeof(LcPortalStageDir) == 16) ? 1 : -1];\n"
                "typedef char lc_assert_pdef[(sizeof(LcPortalDef) == 32) ? 1 : -1];\n"
                "typedef char lc_assert_pwave[(sizeof(LcPortalWave) == 48) ? 1 : -1];\n"
                "static u8 lc_portal_stage_key;\n"
                "static u8 lc_portal_last_hour;\n"
                "static u8 lc_portal_backoff;\n"
                "static u8 lc_portal_dma_raw[128];\n"
                "static LcPortalState lc_portal_state[LC_MAX_STAGE_PORTALS];\n"
                "void lc_reset_custom_portals(void) {\n"
                "    lc_portal_stage_key = 0;\n"
                "    lc_portal_last_hour = 0xFF;\n"
                "    lc_portal_backoff = 0;\n"
                "}\n"
                "static s32 lc_portal_test_flag(u16 fid) {\n"
                "    if (fid < 256U) return event_flag_test((s16)fid) != 0;\n";
            if (usesCustomFlags) {
                portalCode +=
                    "    if (fid < 768U) {\n"
                    "        u32 idx = (u32)fid - 256U;\n"
                    "        return ((lc_custom_story_flags[idx >> 3] >> (idx & 7U)) & 1U) != 0;\n"
                    "    }\n";
            }
            if (options.expandedArmies) {
                portalCode +=
                    "    return 0;\n"
                    "}\n"
                    "extern u8 lc_enemy_types[];\n"
                    "static s32 lc_portal_has_roster_room(u8 need_chars, u8 need_soldiers) {\n"
                    "    s32 i, free_slots = 0, need = (s32)need_chars + (s32)need_soldiers;\n"
                    "    for (i = 1; i < 255 && free_slots < need; ++i) {\n"
                    "        if (lc_enemy_types[i] == 0) ++free_slots;\n"
                    "    }\n"
                    "    return free_slots >= need;\n"
                    "}\n";
            } else {
                portalCode +=
                    "    return 0;\n"
                    "}\n"
                    "static s32 lc_portal_has_roster_room(u8 need_chars, u8 need_soldiers) {\n"
                    "    s32 i, free_c = 0, free_s = 0;\n"
                    "    for (i = 1; i < 100 && free_c < (s32)need_chars; ++i) {\n"
                    "        if (g_scenario_character_records[i][0x12] == 0) ++free_c;\n"
                    "    }\n"
                    "    if (free_c < (s32)need_chars) return 0;\n"
                    "    for (i = 0; i < 120 && free_s < (s32)need_soldiers; ++i) {\n"
                    "        if (D_801953F4[i] == 0) ++free_s;\n"
                    "    }\n"
                    "    return free_s >= (s32)need_soldiers;\n"
                    "}\n";
            }
            portalCode +=
                "static void lc_tick_custom_portals(void) {\n"
                "    u8 stage = D_8018F481;\n"
                "    u8 hour;\n"
                "    u16 stamp;\n"
                "    s32 p, u, slot, limit, spawned;\n"
                "    LcPortalStageDir *dir = (LcPortalStageDir *)LC_PORTAL_DMA_ALIGN16(lc_portal_dma_raw);\n"
                "    LcPortalDef *def = (LcPortalDef *)((u8 *)dir + 16);\n"
                "    LcPortalWave *w = (LcPortalWave *)((u8 *)dir + 48);\n"
                "    if (lc_portal_stage_key != stage) {\n"
                "        s32 i;\n"
                "        lc_portal_stage_key = stage;\n"
                "        lc_portal_last_hour = 0xFF;\n"
                "        lc_portal_backoff = 0;\n"
                "        if (stage < 133U) {\n"
                "            func_0002de50((u32)lc_portal_table_rom + ((u32)stage << 4), (u8 *)dir, 16U);\n"
                "        } else {\n"
                "            dir->portals_rel = 0;\n"
                "            dir->portal_count = 0;\n"
                "        }\n"
                "        if (dir->portal_count > LC_MAX_STAGE_PORTALS) {\n"
                "            dir->portal_count = LC_MAX_STAGE_PORTALS;\n"
                "        }\n"
                "        for (i = 0; i < (s32)dir->portal_count; ++i) {\n"
                "            lc_portal_state[i].last_stamp = 0xFFFFU;\n"
                "            lc_portal_state[i].wave_cursor = 0;\n"
                "            lc_portal_state[i].total_spawned = 0;\n"
                "        }\n"
                "    }\n"
                "    if (dir->portal_count == 0 || dir->portals_rel == 0) return;\n"
                "    if (func_0005c110(0x11) != 0 || D_801F0DE0 != 0) return;\n"
                "    hour = D_80196A2D;\n"
                "    if (hour >= 24U || !(dir->stage_hour_mask & (1U << hour))) {\n"
                "        lc_portal_last_hour = hour;\n"
                "        lc_portal_backoff = 0;\n"
                "        return;\n"
                "    }\n"
                "    if (lc_portal_last_hour != hour) {\n"
                "        lc_portal_last_hour = hour;\n"
                "        lc_portal_backoff = 0;\n"
                "    }\n"
                "    if (lc_portal_backoff != 0) {\n"
                "        lc_portal_backoff--;\n"
                "        return;\n"
                "    }\n"
                "    stamp = (u16)(((u16)D_80196A33 << 5) | (u16)hour);\n"
                "    spawned = 0;\n"
                "    for (p = 0; p < (s32)dir->portal_count; ++p) {\n"
                "        MapUnit *su;\n"
                "        f32 xMin, zMin, xSpan, zSpan, sx, sy, sz, angle;\n"
                "        u32 wIdx;\n"
                "        if (lc_portal_state[p].last_stamp == stamp) continue;\n"
                "        func_0002de50((u32)lc_portal_table_rom + dir->portals_rel + ((u32)p << 5), (u8 *)def, 32U);\n"
                "        if (!(def->hour_mask & (1U << hour))) continue;\n"
                "        if (def->max_total != 0 && lc_portal_state[p].total_spawned >= def->max_total) continue;\n"
                "        if (def->start_cond == 1 && !lc_portal_test_flag(def->start_param)) continue;\n"
                "        if (def->stop_cond == 1 && lc_portal_test_flag(def->stop_param)) continue;\n"
                "        if (def->stop_cond == 2 && def->stop_param < 20U && ((*(u16 *)&g_stage_site_records[def->stop_param][0]) & 2U)) continue;\n"
                "        limit = g_map_unit_active_count;\n"
                "        if (limit > 60) limit = 60;\n"
                "        if (def->stop_cond == 3 && def->stop_param < (u16)limit && !(g_map_unit_ptrs[def->stop_param]->flags & 0x10U)) continue;\n"
                "        if (D_801F0FDE[0] >= def->max_active) continue;\n"
                "        slot = -1;\n"
                "        for (u = 32; u < limit; ++u) {\n"
                "            if (!(g_map_unit_ptrs[u]->flags & 0x11U)) { slot = u; break; }\n"
                "        }\n"
                "        if (slot < 0) continue;\n"
                "        if (def->wave_count == 0) continue;\n"
                "        wIdx = (u32)def->first_wave + ((u32)lc_portal_state[p].wave_cursor % (u32)def->wave_count);\n"
                "        func_0002de50((u32)lc_portal_table_rom + dir->waves_rel + (wIdx * 48U), (u8 *)w, 48U);\n"
                "        if (!lc_portal_has_roster_room(w->need_chars, w->need_soldiers)) continue;\n"
                "        os_inval_icache(__ob64_r3062_vram_start, ((u32)D_802172B0) - ((u32)__ob64_r3062_vram_start));\n"
                "        os_inval_dcache(D_802172B0_data, ((u32)__ob64_r3067_vram_end) - ((u32)D_802172B0_data));\n"
                "        func_0002de50((u32)D_00195410, D_80214F80_dma, (u32)D_001977E0 - (u32)D_00195410);\n"
                "        if (((u32)D_80217350_end) != ((u32)D_80217350_start)) {\n"
                "            bzero(D_80217350_start, ((u32)D_80217350_end) - ((u32)D_80217350_start));\n"
                "        }\n"
                "        func_001957D0((const CharacterTemplate *)w->squad, slot & 0xFF);\n"
                "        if (!(((u8 *)g_squad_records)[slot * 0x19 + 1] & 1U)) continue;\n"
                "        ((u8 *)g_squad_records)[slot * 0x19 + 12] = w->alignment;\n"
                "        ((u8 *)g_squad_records)[slot * 0x19 + 23] = w->strategy;\n"
                "        map_unit_init_from_squad(slot);\n"
                "        su = g_map_unit_ptrs[slot];\n"
                "        su->eset_node_id = (def->route_mode == 3) ? w->eset_node_id : 0;\n"
                "        su->bytes_bb[0] = w->supply_policy;\n"
                "        xMin = *(f32 *)D_801F0D98;\n"
                "        zMin = *(f32 *)D_801F0D9C;\n"
                "        xSpan = *(f32 *)D_801F0DA0 - xMin;\n"
                "        zSpan = *(f32 *)D_801F0DA4 - zMin;\n"
                "        sx = xMin + (xSpan * (f32)def->map_x) / 256.0f;\n"
                "        sz = zMin + (zSpan * (f32)def->map_z) / 256.0f;\n"
                "        sy = (su->unit_kind == 1) ? func_000F3428(D_800E7AB9[0], sx, sz) : func_000F315C(D_800E7AB9[0], sx, sz);\n"
                "        func_00120BC0((RuntimeUnit *)su, sx, sy, sz, 0);\n"
                "        angle = (def->facing >= 3U) ? (((f32)(def->facing - 1) * 0.125f) - 0.25f) : (((f32)(def->facing - 1) * 0.125f) + 0.75f);\n"
                "        su->angle = angle;\n"
                "        su->target_angle = angle;\n"
                "        scenario_init_squad_items_from_presets(slot & 0xFF, 0, 0, 0);\n"
                "        D_801936B8[slot - 30] = (s16)w->drop_item_id;\n"
                "        stage_rebuild_character_recovery_exclusions();\n"
                "        func_00121DA8((RuntimeUnit *)su);\n"
                "        if (def->route_mode != 3) {\n"
                "            f32 dest[3];\n"
                "            if (def->route_mode == 0) {\n"
                "                func_0012EA80(-1, dest);\n"
                "            } else if (def->route_mode == 1) {\n"
                "                func_0012EA80((s32)def->target_site, dest);\n"
                "            } else {\n"
                "                dest[0] = xMin + (xSpan * (f32)def->target_x) / 256.0f;\n"
                "                dest[2] = zMin + (zSpan * (f32)def->target_z) / 256.0f;\n"
                "                dest[1] = (su->unit_kind == 1) ? func_000F3428(D_800E7AB9[0], dest[0], dest[2]) : func_000F315C(D_800E7AB9[0], dest[0], dest[2]);\n"
                "            }\n"
                "            if (su->pos[0] == dest[0] && su->pos[2] == dest[2]) {\n"
                "                dest[2] = (dest[2] + 0.0001f < *(f32 *)D_801F0DA4) ? (dest[2] + 0.0001f) : (dest[2] - 0.0001f);\n"
                "            }\n"
                "            map_unit_set_single_waypoint((RuntimeUnit *)su, dest[0], dest[1], dest[2]);\n"
                "            if (def->move_mode == 1) {\n"
                "                su->bytes_90[1] = 1;\n"
                "                su->words_7c[2] = -1;\n"
                "            } else if (def->move_mode == 2) {\n"
                "                su->bytes_90[1] = 2;\n"
                "                su->words_7c[2] = -1;\n"
                "                su->words_7c[3] = 90;\n"
                "            }\n"
                "            su->bytes_90[2] = def->idle_mode;\n"
                "            if (def->idle_mode == 2) {\n"
                "                su->bytes_90[2] = 0;\n"
                "                su->flags |= MAP_UNIT_FLAG_HAS_DEST;\n"
                "                su->dest_pos[0] = dest[0];\n"
                "                su->dest_pos[1] = dest[1];\n"
                "                su->dest_pos[2] = dest[2];\n"
                "                su->home_tile = (s32)su->words_58[0];\n"
                "            }\n"
                "        }\n"
                "        if (def->flags & 1U) su->flags |= 0x80000U;\n"
                "        D_801F0FDE[0]++;\n"
                "        lc_portal_state[p].last_stamp = stamp;\n"
                "        lc_portal_state[p].wave_cursor = (u16)(((u32)lc_portal_state[p].wave_cursor + 1U) % (u32)def->wave_count);\n"
                "        if (lc_portal_state[p].total_spawned < 255U) lc_portal_state[p].total_spawned++;\n"
                "        spawned = 1;\n"
                "        break;\n"
                "    }\n"
                "    if (!spawned) {\n"
                "        lc_portal_backoff = 14;\n"
                "    }\n"
                "}\n";
            if (options.movementActive) {
                portalCode.replace(
                    "static void lc_tick_custom_portals(void) {",
                    "extern int lc_movement_rule(unsigned int, unsigned int);\n"
                    "static void lc_tick_custom_portals(void) {");
                portalCode.replace("(su->unit_kind == 1)", "lc_movement_rule(su->unit_kind, 1)");
            }

            addRuleTransform(
                composer, "builtin:custom_portals:decl",
                "src/lib/stage_map_dispatch_unit_updates.c", {},
                {{"void os_inval_icache(void *, s32);",
                  "void os_inval_icache(void *, s32);\nstatic void lc_tick_custom_portals(void);"}});
            addRuleTransform(
                composer, "builtin:custom_portals:dispatch",
                "src/lib/stage_map_dispatch_unit_updates.c", "func_00105CC0",
                {{"    if (D_8018F481 != 0x36) {\n        return;\n    }",
                  overrideKey54
                      ? QByteArray("    lc_tick_custom_portals();\n    return;")
                      : QByteArray("    lc_tick_custom_portals();\n    if (D_8018F481 != 0x36) {\n        return;\n    }")}});
            addUnitAppendix(
                composer, "builtin:custom_portals:runtime",
                "src/lib/stage_map_dispatch_unit_updates.c", portalCode);
            addRuleTransform(
                composer, "builtin:custom_portals:reset",
                "src/lib/stage_map_update_and_exit.c", {},
                {{"void func_0005c078(void);",
                  "void func_0005c078(void);\nextern void lc_reset_custom_portals(void);"},
                 {"            if (*current_record != loaded_stage_id) {",
                  "            if (*current_record != loaded_stage_id) {\n                lc_reset_custom_portals();"}});
        } else if (overrideKey54) {
            // User deleted all Key 54 portals and added none elsewhere: suppress retail Key 54 spawner.
            addRuleTransform(
                composer, "builtin:custom_portals:disable_key54",
                "src/lib/stage_map_dispatch_unit_updates.c", "func_00105CC0",
                {{"    if (D_8018F481 != 0x36) {\n        return;\n    }",
                  "    return;"}});
        }
    }

    // 5. Mission-end fallen transformation rules (Option B teardown knobs: Zombie % and Angel Knight Luck divisor).
    {
        const auto &rules = tools.gameRules();
        const int zombieChance = rules.value("zombieChance");
        const int akDiv = rules.value("angelKnightDivisor");
        if (zombieChance != 30 || akDiv != 400) {
            QVector<ShiftableAnchoredEdit> edits;
            if (zombieChance != 30) {
                edits.append(ShiftableAnchoredEdit{
                    "#define ZOMBIE_ROLL_MOD       10\n"
                    "#define ZOMBIE_ROLL_THRESHOLD 3 /* 30% chance (0..2 out of 0..9) */",
                    QString("#define ZOMBIE_ROLL_MOD       100\n"
                            "#define ZOMBIE_ROLL_THRESHOLD %1")
                        .arg(zombieChance)
                        .toLatin1()});
                manifest.gameRules["zombieChance"] = zombieChance;
            }
            if (akDiv != 400) {
                if (akDiv == 0) {
                    edits.append(ShiftableAnchoredEdit{
                        "if (rand() % ANGEL_KNIGHT_LUCK_ROLL_MOD >= PLAYER_RECORD(member).luck) {",
                        "if (1) {"});
                } else {
                    edits.append(ShiftableAnchoredEdit{
                        "#define ANGEL_KNIGHT_LUCK_ROLL_MOD    400",
                        QString("#define ANGEL_KNIGHT_LUCK_ROLL_MOD    %1").arg(akDiv).toLatin1()});
                }
                manifest.gameRules["angelKnightDivisor"] = akDiv;
            }
            if (!edits.isEmpty()) {
                addRuleTransform(
                    composer, "builtin:rule:fallenTransform",
                    "src/overlays/scenario/loader_001b2670/scenario_end_results_and_transformations.c",
                    {}, std::move(edits));
            }
        }

        // 5b. Real Petrification rules (shiftable C only; 100% Stock 4 MiB compatible).
        const int petrifyRec = rules.value("petrificationRecoveryChance");
        const int petrifyPost = rules.value("petrificationPostBattle");
        const int petrifyDmg = rules.value("petrifiedDamagePercent");
        if (petrifyRec != 0) {
            manifest.gameRules["petrificationRecoveryChance"] = petrifyRec;
            addRuleTransform(
                composer, "builtin:rule:petrify_recovery_decl",
                "src/battle/loader_0022a280/battle_turn_resolution.c", {},
                {{"static s32 func_0022EDD4(void *record, s32 *out_time)",
                  "extern s32 lc_petrify_recover(void *record, s32 *out_time, u32 bound);\n"
                  "static s32 func_0022EDD4(void *record, s32 *out_time)"}});
            addRuleTransform(
                composer, "builtin:rule:petrify_recovery_hook",
                "src/battle/loader_0022a280/battle_turn_resolution.c",
                "battle_actor_resolve_turn",
                {{"    if (battle_actor_is_absent_or_has_flag_0(record) != 0 || battle_actor_has_flag_1(record) != 0) {",
                  "    if (battle_actor_is_absent_or_has_flag_0(record) == 0 && battle_actor_has_flag_1(record) != 0) {\n"
                  "        return lc_petrify_recover(record, out_time, *(u32 *)(g_battle_command_stream->field_825 + 3));\n"
                  "    }\n"
                  "    if (battle_actor_is_absent_or_has_flag_0(record) != 0) {"}});
            const QByteArray cond =
                petrifyRec < 0
                    ? QByteArray("(u32)actor->luck >= lc_roll")
                    : QString("lc_roll < %1U").arg(petrifyRec).toLatin1();
            addUnitAppendix(
                composer, "builtin:rule:petrify_recovery_impl",
                "src/battle/loader_0022a280/battle_attack_amount.c",
                "extern void battle_command_insert_actor_only(s32, s32, void *);\n"
                "extern void battle_command_insert_1_payload_word(s32, s32, void *, s32);\n"
                "extern s32 battle_evaluate_playback_length(void *, s32, s32 *);\n"
                "extern s32 rand(void);\n"
                "s32 lc_petrify_recover(void *record, s32 *out_time, u32 bound)\n"
                "{\n"
                "    BattleRosterRecord *actor = (BattleRosterRecord *)record;\n"
                "    s32 current = actor->scheduled_time;\n"
                "    s32 requested = *out_time;\n"
                "    u32 cap, random0, random1, lc_roll;\n"
                "    s32 time;\n"
                "    if (current < requested) current = requested;\n"
                "    actor->scheduled_time = current;\n"
                "    cap = (bound < (u32)current) ? (u32)current : bound;\n"
                "    actor->scheduled_time = (s32)cap;\n"
                "    battle_command_insert_actor_only(0x1C, (s32)cap, record);\n"
                "    time = actor->scheduled_time;\n"
                "    actor->actions_used += 1;\n"
                "    random0 = (u32)rand();\n"
                "    random1 = (u32)rand();\n"
                "    lc_roll = ((((random0 << 18) & 0x0C000000U) | (random1 << 15) | (u32)rand()) % 100U);\n"
                "    if (" + cond + ") {\n"
                "        battle_command_insert_1_payload_word(0x24, time, record, 0xFF);\n"
                "        actor->battle_flags &= ~2U;\n"
                "        time += battle_evaluate_playback_length((u8 *)actor->primary_children[0] + 0x44, 0x27, 0);\n"
                "        time += 0x16;\n"
                "        battle_command_insert_actor_only(0x2C, time, record);\n"
                "        if (battle_actor_has_flag_3(record) != 0) {\n"
                "            battle_command_insert_1_payload_word(0x1A, time, record, 0xFF);\n"
                "            time += battle_evaluate_playback_length((u8 *)actor->primary_children[0] + 0x44, 0x20, 0);\n"
                "        } else if (battle_actor_has_flag_2(record) != 0) {\n"
                "            battle_command_insert_1_payload_word(0x25, time, record, 0xFF);\n"
                "            time += battle_evaluate_playback_length((u8 *)actor->primary_children[0] + 0x44, 0x22, 0);\n"
                "        } else if ((actor->battle_flags & 0x10U) != 0U) {\n"
                "            battle_command_insert_1_payload_word(0x27, time, record, 0xFF);\n"
                "        }\n"
                "        actor->scheduled_time = time;\n"
                "        *out_time = time;\n"
                "        return 1;\n"
                "    }\n"
                "    *out_time = time;\n"
                "    return 0;\n"
                "}\n");
            addRuleTransform(
                composer, "builtin:rule:petrify_recovery_stop_check",
                "src/overlays/descriptor_10/battle_roster_setup.c",
                "battle_roster_should_stop_actions",
                {{"        if (battle_actor_has_flag_1(u)) {\n            continue;\n        }",
                  "        /* Allow petrified actors to spend remaining actions on recovery rolls. */"}});
        }
        if (petrifyDmg != 100) {
            manifest.gameRules["petrifiedDamagePercent"] = petrifyDmg;
            addRuleTransform(
                composer, "builtin:rule:petrified_damage_scale",
                "src/battle/loader_0022a280/battle_attack_amount.c",
                "battle_compute_attack_amount",
                {{"    /* Even a zero or negative replacement gets the minimum before the event check. */\n"
                  "    if (amount < 1) {",
                  QString("    if (!secondary && !(flags & 1) && battle_actor_has_flag_1(target) != 0 &&\n"
                          "        g_battle_action_table[actor->action_id].bytes[3] != 2) {\n"
                          "        u8 lc_eff = g_battle_action_table[actor->action_id].bytes[PRIMARY_EFFECT_OFFSET];\n"
                          "        if (lc_eff != 3 && lc_eff != 4 && lc_eff != 5 && lc_eff != 6 && lc_eff != 9) {\n"
                          "            amount = (amount * %1) / 100;\n"
                          "        }\n"
                          "    }\n"
                          "    /* Even a zero or negative replacement gets the minimum before the event check. */\n"
                          "    if (amount < 1) {")
                      .arg(petrifyDmg)
                      .toLatin1()}});
        }
        if (petrifyPost == 1 || petrifyPost == 2) {
            manifest.gameRules["petrificationPostBattle"] = petrifyPost;
            const QByteArray postCleanup =
                petrifyPost == 1
                    ? QByteArray(
                          "    if (result_code != 0) {\n"
                          "        battle_roster_write_back_members();\n"
                          "        {\n"
                          "            s32 lc_i, lc_s0_ok = 0, lc_s1_ok = 0;\n"
                          "            for (lc_i = 0; lc_i < 20; lc_i++) {\n"
                          "                BattleRosterRecord *lc_a = (BattleRosterRecord *)battle_roster_lookup_actor(lc_i);\n"
                          "                if (lc_a != 0 && battle_actor_is_absent_or_has_flag_0(lc_a) == 0 &&\n"
                          "                    battle_actor_has_flag_1(lc_a) == 0) {\n"
                          "                    if (battle_actor_is_side_zero(lc_a) != 0) lc_s0_ok = 1;\n"
                          "                    else lc_s1_ok = 1;\n"
                          "                }\n"
                          "            }\n"
                          "            for (lc_i = 0; lc_i < 20; lc_i++) {\n"
                          "                BattleRosterRecord *lc_a = (BattleRosterRecord *)battle_roster_lookup_actor(lc_i);\n"
                          "                if (lc_a != 0 && battle_actor_is_absent_or_has_flag_0(lc_a) == 0 &&\n"
                          "                    battle_actor_has_flag_1(lc_a) != 0) {\n"
                          "                    if ((battle_actor_is_side_zero(lc_a) != 0) ? lc_s0_ok : lc_s1_ok) {\n"
                          "                        lc_a->battle_flags &= ~2U;\n"
                          "                    }\n"
                          "                }\n"
                          "            }\n"
                          "            battle_roster_write_back_members();\n"
                          "        }\n"
                          "        battle_write_back_and_query_result_flags();")
                    : QByteArray(
                          "    if (result_code != 0) {\n"
                          "        battle_roster_write_back_members();\n"
                          "        {\n"
                          "            s32 lc_i;\n"
                          "            for (lc_i = 0; lc_i < 20; lc_i++) {\n"
                          "                BattleRosterRecord *lc_a = (BattleRosterRecord *)battle_roster_lookup_actor(lc_i);\n"
                          "                if (lc_a != 0 && battle_actor_is_absent_or_has_flag_0(lc_a) == 0) {\n"
                          "                    lc_a->battle_flags &= ~2U;\n"
                          "                }\n"
                          "            }\n"
                          "            battle_roster_write_back_members();\n"
                          "        }\n"
                          "        battle_write_back_and_query_result_flags();");
            addRuleTransform(
                composer, "builtin:rule:petrify_post_battle",
                "src/battle/battle_scene_update_and_results.c", "func_0021B894",
                {{"    if (result_code != 0) {\n"
                  "        battle_roster_write_back_members();\n"
                  "        battle_write_back_and_query_result_flags();",
                  postCleanup}});
        }
    }

    // 5c. Graduation Oath questions, gift equipment, stat bonuses, archetypes & starting squads / custom recruitment templates.
    {
        const auto oath =
            project.graduationOath() ? *project.graduationOath() : GraduationOath::load(project.rom());
        if (oath.available() && oath.modified()) {
            manifest.graduationOath = oath.json();
            const int N = oath.archetypeCount();
            const int Q = oath.questionCount();
            const bool expandedArch = oath.usesExpandedArchetypes();
            if (oath.optionsModified() || oath.giftsModified() || expandedArch ||
                oath.usesExpandedQuestions() || oath.usesExpandedGifts()) {
                QVector<ShiftableAnchoredEdit> edits;

                // 1. Dynamic questions, choice words, archetype score weights & variable-length gift tables
                QByteArray tables;
                tables += QString("typedef struct { s8 text[36]; u8 scores[%1]; } LcOathOption;\n").arg(N).toLatin1();
                if (expandedArch)
                    tables += "extern u8 lc_custom_story_flags[64];\n";
                QVector<int> qOffsets(Q, 0);
                QVector<int> qCounts(Q, 0);
                int totalChoices = 0;
                tables += "static const LcOathOption lc_oath_options[] = {\n";
                for (int q = 0; q < Q; ++q) {
                    const auto &qu = oath.question(q);
                    qOffsets[q] = totalChoices;
                    qCounts[q] = int(qu.options.size());
                    for (const auto &o : qu.options) {
                        QString escaped = o.text;
                        escaped.replace('\\', "\\\\").replace('"', "\\\"");
                        tables += QString("    { \"%1\", { ").arg(escaped).toLatin1();
                        for (int a = 0; a < N; ++a) {
                            if (a) tables += ", ";
                            tables += QByteArray::number(int(o.scores[a]));
                        }
                        tables += " } },\n";
                        totalChoices++;
                    }
                }
                tables += "};\n";
                tables += QString("static const u16 lc_oath_q_off[%1] = { ").arg(Q).toLatin1();
                for (int q = 0; q < Q; ++q) {
                    if (q) tables += ", ";
                    tables += QByteArray::number(qOffsets[q]);
                }
                tables += " };\n";
                tables += QString("static const u8 lc_oath_q_cnt[%1] = { ").arg(Q).toLatin1();
                for (int q = 0; q < Q; ++q) {
                    if (q) tables += ", ";
                    tables += QByteArray::number(qCounts[q]);
                }
                tables += " };\n";

                QVector<quint16> rankFlat;
                QVector<int> rankOff(N * 4, 0);
                QVector<int> rankCnt(N * 4, 0);
                for (int a = 0; a < N; ++a) {
                    for (int t = 0; t < 4; ++t) {
                        rankOff[a * 4 + t] = int(rankFlat.size());
                        const auto &list = oath.rankGifts(a, t);
                        rankCnt[a * 4 + t] = int(list.size());
                        for (quint16 id : list) rankFlat.append(id);
                    }
                }
                if (rankFlat.isEmpty()) rankFlat.append(0xFFFF);
                tables += "static const u16 lc_rank_gift_items[] = { ";
                for (int i = 0; i < rankFlat.size(); ++i) {
                    if (i) tables += ", ";
                    tables += QByteArray::number(rankFlat[i]);
                }
                tables += " };\n";
                tables += QString("static const u16 lc_rank_gift_off[%1] = { ").arg(N * 4).toLatin1();
                for (int i = 0; i < N * 4; ++i) {
                    if (i) tables += ", ";
                    tables += QByteArray::number(rankOff[i]);
                }
                tables += " };\n";
                tables += QString("static const u8 lc_rank_gift_cnt[%1] = { ").arg(N * 4).toLatin1();
                for (int i = 0; i < N * 4; ++i) {
                    if (i) tables += ", ";
                    tables += QByteArray::number(rankCnt[i]);
                }
                tables += " };\n";

                QVector<quint16> bonusFlat;
                QVector<int> bonusOff(N, 0);
                QVector<int> bonusCnt(N, 0);
                for (int a = 0; a < N; ++a) {
                    bonusOff[a] = int(bonusFlat.size());
                    const auto &list = oath.bonusGifts(a);
                    bonusCnt[a] = int(list.size());
                    for (quint16 id : list) bonusFlat.append(id);
                }
                if (bonusFlat.isEmpty()) bonusFlat.append(0xFFFF);
                tables += "static const u16 lc_bonus_gift_items[] = { ";
                for (int i = 0; i < bonusFlat.size(); ++i) {
                    if (i) tables += ", ";
                    tables += QByteArray::number(bonusFlat[i]);
                }
                tables += " };\n";
                tables += QString("static const u16 lc_bonus_gift_off[%1] = { ").arg(N).toLatin1();
                for (int i = 0; i < N; ++i) {
                    if (i) tables += ", ";
                    tables += QByteArray::number(bonusOff[i]);
                }
                tables += " };\n";
                tables += QString("static const u8 lc_bonus_gift_cnt[%1] = { ").arg(N).toLatin1();
                for (int i = 0; i < N; ++i) {
                    if (i) tables += ", ";
                    tables += QByteArray::number(bonusCnt[i]);
                }
                tables += " };\n";
                tables += QString(
                    "static s32 lc_preset_to_q(s32 preset) {\n"
                    "    if (preset >= 25 && preset <= 30) return preset - 25;\n"
                    "    if (preset >= 40 && preset <= 45) return 6 + (preset - 40);\n"
                    "    return -1;\n"
                    "}\n"
                    "#define LC_OATH_ARCH_COUNT %1\n"
                    "#define LC_OATH_Q_COUNT %2\n"
                    "#define LC_OATH_MAX_GIFTS 64\n").arg(N).arg(Q).toLatin1();

                edits.append(ShiftableAnchoredEdit{
                    "static ScoredOption D_80238AA0[36] = {\n"
                    "    { \"ardor\", { 12, 16, 8, 4, 0 } },\n"
                    "    { \"passion\", { 16, 0, 12, 8, 4 } },\n"
                    "    { \"vigor\", { 0, 4, 16, 12, 8 } },\n"
                    "    { \"talent\", { 4, 8, 0, 16, 12 } },\n"
                    "    { \"belief\", { 16, 4, 4, 16, 4 } },\n"
                    "    { \"hatred\", { 4, 16, 16, 4, 4 } },\n"
                    "    { \"hope\", { 12, 16, 8, 4, 4 } },\n"
                    "    { \"greed\", { 4, 8, 0, 16, 12 } },\n"
                    "    { \"order\", { 4, 8, 16, 12, 4 } },\n"
                    "    { \"silence\", { 16, 0, 12, 8, 4 } },\n"
                    "    { \"anarchy\", { 0, 4, 16, 12, 8 } },\n"
                    "    { \"control\", { 12, 16, 8, 4, 0 } },\n"
                    "    { \"valor\", { 12, 8, 16, 0, 4 } },\n"
                    "    { \"purity\", { 0, 16, 4, 8, 12 } },\n"
                    "    { \"might\", { 16, 12, 0, 4, 8 } },\n"
                    "    { \"triumph\", { 8, 4, 12, 16, 0 } },\n"
                    "    { \"sacrifice\", { 8, 4, 12, 16, 4 } },\n"
                    "    { \"trust\", { 16, 12, 4, 8, 4 } },\n"
                    "    { \"love\", { 0, 16, 4, 8, 12 } },\n"
                    "    { \"truth\", { 16, 4, 4, 16, 4 } },\n"
                    "    { \"freedom\", { 16, 12, 0, 4, 8 } },\n"
                    "    { \"embrace\", { 8, 4, 12, 16, 0 } },\n"
                    "    { \"lust\", { 4, 16, 16, 4, 4 } },\n"
                    "    { \"glory\", { 12, 8, 16, 0, 4 } },\n"
                    "    { \"strife\", { 0, 16, 4, 8, 12 } },\n"
                    "    { \"serenity\", { 12, 8, 16, 0, 4 } },\n"
                    "    { \"wealth\", { 8, 4, 12, 16, 0 } },\n"
                    "    { \"reform\", { 12, 16, 8, 4, 4 } },\n"
                    "    { \"fertility\", { 16, 12, 0, 4, 8 } },\n"
                    "    { \"peace\", { 4, 8, 16, 12, 4 } },\n"
                    "    { \"changes\", { 0, 4, 16, 12, 8 } },\n"
                    "    { \"law\", { 16, 12, 4, 8, 4 } },\n"
                    "    { \"ideal\", { 16, 0, 12, 8, 4 } },\n"
                    "    { \"honor\", { 4, 8, 0, 16, 12 } },\n"
                    "    { \"rule\", { 12, 16, 8, 4, 0 } },\n"
                    "    { \"chaos\", { 8, 4, 12, 16, 4 } },\n"
                    "};",
                    tables});

                // 2. func_002A4B44: rank N archetypes, persist ranks, award up to 64 gifts (1st..4th + bonus)
                QByteArray rankStore =
                    "    D_801936A6 = (u8)((order.id[0] & 3) | ((order.id[1] & 3) << 2) |\n"
                    "                      ((order.id[2] & 3) << 4) | ((order.id[3] & 3) << 6));\n";
                if (expandedArch) {
                    rankStore +=
                        "    lc_custom_story_flags[60] = (u8)order.id[0];\n"
                        "    lc_custom_story_flags[61] = (u8)order.id[1];\n"
                        "    lc_custom_story_flags[62] = (u8)order.id[2];\n"
                        "    lc_custom_story_flags[63] = (u8)order.id[3];\n";
                }
                edits.append(ShiftableAnchoredEdit{
                    "{\n"
                    "    Rank ranked[4], swap;\n"
                    "    Order order = D_802393C8;\n"
                    "    u8 *scores = (u8 *)g_cutscene_scene_manager->scores;\n"
                    "    s16 round, i;\n"
                    "    for (round = 0; round < 4; round++) {\n"
                    "        ranked[3].score = scores[0];\n"
                    "        ranked[2].score = scores[1];\n"
                    "        ranked[1].score = scores[3];\n"
                    "        ranked[0].score = scores[2];\n"
                    "        ranked[2].id = 1;\n"
                    "        ranked[1].id = 2;\n"
                    "        ranked[3].id = 0;\n"
                    "        ranked[0].id = 3;\n"
                    "        if (round > 0) ranked[3 - order.id[0]].score -= 32;\n"
                    "        if (round > 1) ranked[3 - order.id[1]].score -= 32;\n"
                    "        if (round > 2) ranked[3 - order.id[2]].score -= 32;\n"
                    "        for (i = 0; i < 3; i++) {\n"
                    "            if (ranked[i].score > ranked[i+1].score) {\n"
                    "                memcpy_aligned(&swap, &ranked[i + 1], 4);\n"
                    "                memcpy_aligned(&ranked[i + 1], &ranked[i], 4);\n"
                    "                memcpy_aligned(&ranked[i], &swap, 4);\n"
                    "                i = -1;\n"
                    "            }\n"
                    "        }\n"
                    "        order.id[round] = ranked[3].id;\n"
                    "    }\n"
                    "    D_801936A6 = (u8)order.id[0] + (u8)order.id[1] * 4 + (u8)order.id[2] * 16 + (u8)order.id[3] * 64;\n"
                    "    for (round = 0; round < 3; round++)\n"
                    "        memcpy_aligned(&choices->ids[round * 4], D_80239084[order.id[round] * 3 + round], 8);\n"
                    "    {\n"
                    "        s32 index = (s16)order.id[0];\n"
                    "        order.id[0] = D_802390E4[index][0];\n"
                    "        order.id[1] = D_802390E4[index][1];\n"
                    "        memcpy_aligned(&choices->ids[12], &order, 4);\n"
                    "    }\n"
                    "    for (i = 0; i < 13; i++) {\n"
                    "        for (round = 0; round < 14; round++) {\n"
                    "            if ((choices->ids[i] == choices->ids[round]) & (i != round)) {\n"
                    "                choices->ids[round] = 0xFFFF;\n"
                    "                choices->counts[i]++;\n"
                    "            }\n"
                    "        }\n"
                    "    }\n"
                    "    for (i = 0; i < 13; i++) {\n"
                    "        u16 left = choices->ids[i], right = choices->ids[i + 1];\n"
                    "        if (right < left) {\n"
                    "            u16 amount = choices->counts[i+1];\n"
                    "            choices->ids[i+1] = left;\n"
                    "            choices->ids[i] = right;\n"
                    "            choices->counts[i+1] = choices->counts[i];\n"
                    "            choices->counts[i] = amount;\n"
                    "            i = -1;\n"
                    "        }\n"
                    "    }\n"
                    "    for (i = 0; i < 14; i++) {\n"
                    "        if (choices->ids[i] != 0xFFFF) inventory_add_equipment(choices->ids[i], (u8)(choices->counts[i] + 1), 0);\n"
                    "    }\n"
                    "    resource_free(g_cutscene_scene_manager->scores);\n"
                    "    g_cutscene_scene_manager->scores = 0;\n"
                    "}",
                    QByteArray(
                    "{\n"
                    "    Rank ranked[LC_OATH_ARCH_COUNT], swap;\n"
                    "    Order order = D_802393C8;\n"
                    "    u16 *scores = (u16 *)g_cutscene_scene_manager->scores;\n"
                    "    u16 *ids = (u16 *)choices;\n"
                    "    u16 *counts = ids + LC_OATH_MAX_GIFTS;\n"
                    "    s16 round, i, a, k, total;\n"
                    "    for (round = 0; round < 4; round++) {\n"
                    "        for (a = 0; a < LC_OATH_ARCH_COUNT; a++) {\n"
                    "            ranked[LC_OATH_ARCH_COUNT - 1 - a].score = scores ? (s16)scores[a] : 0;\n"
                    "            ranked[LC_OATH_ARCH_COUNT - 1 - a].id = (u16)a;\n"
                    "        }\n"
                    "        for (k = 0; k < round; k++) {\n"
                    "            ranked[LC_OATH_ARCH_COUNT - 1 - order.id[k]].score -= 32;\n"
                    "        }\n"
                    "        for (i = 0; i < LC_OATH_ARCH_COUNT - 1; i++) {\n"
                    "            if (ranked[i].score > ranked[i + 1].score) {\n"
                    "                swap = ranked[i + 1];\n"
                    "                ranked[i + 1] = ranked[i];\n"
                    "                ranked[i] = swap;\n"
                    "                i = -1;\n"
                    "            }\n"
                    "        }\n"
                    "        order.id[round] = ranked[LC_OATH_ARCH_COUNT - 1].id;\n"
                    "    }\n") + rankStore + QByteArray(
                    "    for (i = 0; i < LC_OATH_MAX_GIFTS; i++) {\n"
                    "        ids[i] = 0xFFFF;\n"
                    "        counts[i] = 0;\n"
                    "    }\n"
                    "    total = 0;\n"
                    "    for (round = 0; round < 4; round++) {\n"
                    "        s32 key = (s32)order.id[round] * 4 + round;\n"
                    "        u16 off = lc_rank_gift_off[key];\n"
                    "        u8 cnt = lc_rank_gift_cnt[key];\n"
                    "        for (k = 0; k < (s16)cnt && total < LC_OATH_MAX_GIFTS; k++) {\n"
                    "            u16 item = lc_rank_gift_items[off + k];\n"
                    "            if (item != 0xFFFF) ids[total++] = item;\n"
                    "        }\n"
                    "    }\n"
                    "    {\n"
                    "        s32 w = (s32)order.id[0];\n"
                    "        u16 off = lc_bonus_gift_off[w];\n"
                    "        u8 cnt = lc_bonus_gift_cnt[w];\n"
                    "        for (k = 0; k < (s16)cnt && total < LC_OATH_MAX_GIFTS; k++) {\n"
                    "            u16 item = lc_bonus_gift_items[off + k];\n"
                    "            if (item != 0xFFFF) ids[total++] = item;\n"
                    "        }\n"
                    "    }\n"
                    "    for (i = 0; i < LC_OATH_MAX_GIFTS - 1; i++) {\n"
                    "        if (ids[i] == 0xFFFF) continue;\n"
                    "        for (round = i + 1; round < LC_OATH_MAX_GIFTS; round++) {\n"
                    "            if (ids[i] == ids[round]) {\n"
                    "                ids[round] = 0xFFFF;\n"
                    "                counts[i]++;\n"
                    "            }\n"
                    "        }\n"
                    "    }\n"
                    "    for (i = 0; i < LC_OATH_MAX_GIFTS - 1; i++) {\n"
                    "        u16 left = ids[i], right = ids[i + 1];\n"
                    "        if (right < left) {\n"
                    "            u16 amount = counts[i + 1];\n"
                    "            ids[i + 1] = left;\n"
                    "            ids[i] = right;\n"
                    "            counts[i + 1] = counts[i];\n"
                    "            counts[i] = amount;\n"
                    "            i = -1;\n"
                    "        }\n"
                    "    }\n"
                    "    for (i = 0; i < LC_OATH_MAX_GIFTS; i++) {\n"
                    "        if (ids[i] != 0xFFFF) inventory_add_equipment(ids[i], (u8)(counts[i] + 1), 0);\n"
                    "    }\n"
                    "    if (g_cutscene_scene_manager->scores) {\n"
                    "        resource_free(g_cutscene_scene_manager->scores);\n"
                    "        g_cutscene_scene_manager->scores = 0;\n"
                    "    }\n"
                    "}")});

                // 3. func_002A4F78: variable question & choice count; 0xFF sentinel for Element choice (preset 32)
                edits.append(ShiftableAnchoredEdit{
                    "    if (preset != 32) {\n"
                    "        for (row = 0; row < 6; row++) {\n"
                    "            s8 *text = D_80238AA0[(preset - 25) * 6 + row].text;\n"
                    "            content->rows[row] = (u8 *)cursor;\n"
                    "            strcpy_0002c950((unsigned char *)cursor, (const unsigned char *)text);\n"
                    "            cursor = cursor + strlen(text);\n"
                    "            cursor++;\n"
                    "        }\n"
                    "        content->field5F5 = 6;\n"
                    "    } else {\n"
                    "        for (row = 0; row < 4; row++) {\n"
                    "            content->rows[row] = (u8 *)cursor;\n"
                    "            strcpy_0002c950((unsigned char *)cursor, (const unsigned char *)D_80239064[row].text);\n"
                    "            cursor = cursor + strlen(D_80239064[row].text);\n"
                    "            cursor++;\n"
                    "        }\n"
                    "        content->field5F5 = 4;\n"
                    "    }\n"
                    "    content->field5F3 = 0x17;\n"
                    "    content->field5FE = 2;\n"
                    "    content->field5F0 = 6;\n"
                    "    content->field5F6 = 16;\n"
                    "    content->key = key;\n"
                    "    panel->field25 = 1;\n"
                    "    content->field5F4 = preset - 25;",
                    "    if (preset != 32) {\n"
                    "        s32 qi = lc_preset_to_q(preset);\n"
                    "        u8 cnt = (qi >= 0 && qi < LC_OATH_Q_COUNT) ? lc_oath_q_cnt[qi] : 0;\n"
                    "        u16 off = (qi >= 0 && qi < LC_OATH_Q_COUNT) ? lc_oath_q_off[qi] : 0;\n"
                    "        for (row = 0; row < cnt; row++) {\n"
                    "            const s8 *text = lc_oath_options[off + row].text;\n"
                    "            content->rows[row] = (u8 *)cursor;\n"
                    "            strcpy_0002c950((unsigned char *)cursor, (const unsigned char *)text);\n"
                    "            cursor = cursor + strlen(text);\n"
                    "            cursor++;\n"
                    "        }\n"
                    "        content->field5F5 = cnt;\n"
                    "        content->field5F4 = (u8)qi;\n"
                    "    } else {\n"
                    "        for (row = 0; row < 4; row++) {\n"
                    "            content->rows[row] = (u8 *)cursor;\n"
                    "            strcpy_0002c950((unsigned char *)cursor, (const unsigned char *)D_80239064[row].text);\n"
                    "            cursor = cursor + strlen(D_80239064[row].text);\n"
                    "            cursor++;\n"
                    "        }\n"
                    "        content->field5F5 = 4;\n"
                    "        content->field5F4 = 0xFF;\n"
                    "    }\n"
                    "    content->field5F3 = 0x17;\n"
                    "    content->field5FE = 2;\n"
                    "    content->field5F0 = 6;\n"
                    "    content->field5F6 = 16;\n"
                    "    content->key = key;\n"
                    "    panel->field25 = 1;"});

                // 4. Expand gift panel buffer limit from 14 -> 64 and dynamic quantity label (" x2".." x99")
                addRuleTransform(
                    composer, "builtin:graduation_oath:a_gift_panel_init",
                    "src/lib/loader_0029a4c0/cutscene_opening_choices_and_equipment.c",
                    "func_002A5120",
                    {{"    for (; index < 14; index++) {\n"
                      "        if (choices[index] == 0xFFFF) break;\n"
                      "        count++;\n"
                      "    }",
                      "    for (; index < LC_OATH_MAX_GIFTS; index++) {\n"
                      "        if (choices[index] == 0xFFFF) break;\n"
                      "        count++;\n"
                      "    }"}});
                edits.append(ShiftableAnchoredEdit{
                    "    for (; index < 14; index++) {\n"
                    "        if (choices[index] == 0xFFFF) break;\n"
                    "        count++;\n"
                    "    }",
                    "    for (; index < LC_OATH_MAX_GIFTS; index++) {\n"
                    "        if (choices[index] == 0xFFFF) break;\n"
                    "        count++;\n"
                    "    }"});
                edits.append(ShiftableAnchoredEdit{
                    "        for (row = 0; row < 6; row++) {\n"
                    "            line_y = row * 16 + 6;\n"
                    "            func_0004f2ac(content->rows[row], x + 24, y + (s32)line_y);\n"
                    "        }",
                    "        for (row = 0; row < (s16)content->field5F5; row++) {\n"
                    "            line_y = row * 16 + 6;\n"
                    "            func_0004f2ac(content->rows[row], x + 24, y + (s32)line_y);\n"
                    "        }"});
                edits.append(ShiftableAnchoredEdit{
                    "    choices[1] = 0xFFFF;\n"
                    "    choices[0xE] = 0;",
                    "    choices[1] = 0xFFFF;\n"
                    "    choices[LC_OATH_MAX_GIFTS] = 0;"});
                edits.append(ShiftableAnchoredEdit{
                    "            if (choices[index + 14] != 0) {\n"
                    "                PAIR(0xE7000000, 0);\n"
                    "                func_0004ef34(s_multipliers[choices[index + 14] - 1], (u16)x + 112, (u16)y);\n"
                    "            }",
                    "            if (choices[index + LC_OATH_MAX_GIFTS] != 0) {\n"
                    "                u32 qty = (u32)choices[index + LC_OATH_MAX_GIFTS] + 1;\n"
                    "                u8 qty_buf[8];\n"
                    "                if (qty > 99) qty = 99;\n"
                    "                qty_buf[0] = ' '; qty_buf[1] = 'x';\n"
                    "                if (qty >= 10) {\n"
                    "                    qty_buf[2] = (u8)('0' + (qty / 10));\n"
                    "                    qty_buf[3] = (u8)('0' + (qty % 10));\n"
                    "                    qty_buf[4] = 0;\n"
                    "                } else {\n"
                    "                    qty_buf[2] = (u8)('0' + qty);\n"
                    "                    qty_buf[3] = 0;\n"
                    "                }\n"
                    "                PAIR(0xE7000000, 0);\n"
                    "                func_0004ef34(qty_buf, (u16)x + 112, (u16)y);\n"
                    "            }"});
                // 5. func_002A6150: expanded question presets 40..45, auto-sized choice panel height, 256B gift buffer
                edits.append(ShiftableAnchoredEdit{
                    "    case 25: case 26: case 27: case 28: case 29: case 30:\n"
                    "        panel = func_00051eb0(0x1000, 0, func_002A51F0, 110, 210, 210, 210, 110, 100, 210, 210);\n"
                    "        func_002A4F78(panel, preset + 0x20000);\n"
                    "        break;\n"
                    "    case 31:\n"
                    "        install_resources(0);\n"
                    "        panel = func_00051eb0(0x100, 0,func_002A5CFC, 70, 206, 250, 206, 70, 130, 250, 206);\n"
                    "        slot->field04 = resource_alloc(0x38);\n"
                    "        bzero(slot->field04, 0x38);\n"
                    "        func_002A4B44(slot->field04);\n"
                    "        install_choices(panel, 0x100, slot);\n"
                    "        break;",
                    "    case 25: case 26: case 27: case 28: case 29: case 30:\n"
                    "    case 40: case 41: case 42: case 43: case 44: case 45: {\n"
                    "        s32 lc_qi = lc_preset_to_q(preset);\n"
                    "        s32 lc_cnt = (lc_qi >= 0 && lc_qi < LC_OATH_Q_COUNT) ? (s32)lc_oath_q_cnt[lc_qi] : 6;\n"
                    "        s32 lc_h = lc_cnt * 16 + 14;\n"
                    "        s32 lc_top = 210 - lc_h;\n"
                    "        if (lc_top < 24) lc_top = 24;\n"
                    "        panel = func_00051eb0(0x1000, 0, func_002A51F0, 110, 210, 210, 210, 110, lc_top, 210, lc_top + lc_h);\n"
                    "        func_002A4F78(panel, preset + 0x20000);\n"
                    "        break;\n"
                    "    }\n"
                    "    case 31:\n"
                    "        install_resources(0);\n"
                    "        panel = func_00051eb0(0x100, 0,func_002A5CFC, 70, 206, 250, 206, 70, 130, 250, 206);\n"
                    "        slot->field04 = resource_alloc(LC_OATH_MAX_GIFTS * 4);\n"
                    "        bzero(slot->field04, LC_OATH_MAX_GIFTS * 4);\n"
                    "        func_002A4B44(slot->field04);\n"
                    "        install_choices(panel, 0x100, slot);\n"
                    "        break;"});
                edits.append(ShiftableAnchoredEdit{
                    "    case 34:\n"
                    "        panel = func_00051eb0(0x100, 0,func_002A5CFC, 100, 155, 220, 155, 100, 130, 220, 155);\n"
                    "        slot->field04 = resource_alloc(0x38);\n"
                    "        bzero(slot->field04, 0x38);\n"
                    "        {\n"
                    "            u16 *choices = slot->field04;\n"
                    "            choices[0] = D_8019715E;\n"
                    "            if (choices[0] & 0x200) install_resources(1);\n"
                    "            else install_resources(0);\n"
                    "            choices[1] = 0xFFFF;\n"
                    "            choices[14] = 0;\n"
                    "        }\n"
                    "        install_choices(panel, 0x100,slot);\n"
                    "        break;\n"
                    "    case 35: case 36:\n"
                    "        panel = func_00051eb0(0x100, 0,func_002A5CFC, 100, 155, 220, 155, 100, 130, 220, 155);\n"
                    "        slot->field04 = resource_alloc(0x38);\n"
                    "        bzero(slot->field04, 0x38);\n"
                    "        {\n"
                    "            u16 *choices = slot->field04;\n"
                    "            choices[0] = D_8019715E;\n"
                    "            if (choices[0] & 0x200) install_resources(1);\n"
                    "            else install_resources(0);\n"
                    "            choices[1] = 0xFFFF;\n"
                    "            choices[14] = 0;\n"
                    "        }",
                    "    case 34:\n"
                    "        panel = func_00051eb0(0x100, 0,func_002A5CFC, 100, 155, 220, 155, 100, 130, 220, 155);\n"
                    "        slot->field04 = resource_alloc(LC_OATH_MAX_GIFTS * 4);\n"
                    "        bzero(slot->field04, LC_OATH_MAX_GIFTS * 4);\n"
                    "        {\n"
                    "            u16 *choices = slot->field04;\n"
                    "            choices[0] = D_8019715E;\n"
                    "            if (choices[0] & 0x200) install_resources(1);\n"
                    "            else install_resources(0);\n"
                    "            choices[1] = 0xFFFF;\n"
                    "            choices[LC_OATH_MAX_GIFTS] = 0;\n"
                    "        }\n"
                    "        install_choices(panel, 0x100,slot);\n"
                    "        break;\n"
                    "    case 35: case 36:\n"
                    "        panel = func_00051eb0(0x100, 0,func_002A5CFC, 100, 155, 220, 155, 100, 130, 220, 155);\n"
                    "        slot->field04 = resource_alloc(LC_OATH_MAX_GIFTS * 4);\n"
                    "        bzero(slot->field04, LC_OATH_MAX_GIFTS * 4);\n"
                    "        {\n"
                    "            u16 *choices = slot->field04;\n"
                    "            choices[0] = D_8019715E;\n"
                    "            if (choices[0] & 0x200) install_resources(1);\n"
                    "            else install_resources(0);\n"
                    "            choices[1] = 0xFFFF;\n"
                    "            choices[LC_OATH_MAX_GIFTS] = 0;\n"
                    "        }"});
                // 6. func_002A68C0: dynamic choice count wrap, u16 score accumulator for N archetypes, 0xFF element check
                edits.append(ShiftableAnchoredEdit{
                    "    u8 category = content->field5F4;\n"
                    "    s16 count = (-(category != 7) & 6) | 4;\n"
                    "    s8 wrap = count;\n"
                    "    u16 buttons;\n"
                    "    switch (content->field5F0) {\n"
                    "    case 6:\n"
                    "        if (panel->field18 != 0xFF) break;\n"
                    "        buttons = D_800E8100;\n"
                    "        if (buttons & 0x8000) {\n"
                    "            if (category == 7) {\n"
                    "                D_80193C12 = D_80239064[(s8)panel->field22].value;\n"
                    "                D_8018F51C = (void *)D_80239064[(s8)panel->field22].text;\n"
                    "            } else {\n"
                    "                u8 *totals = *(u8 **)((u8 *)g_cutscene_scene_manager + 0x19F4);\n"
                    "                ScoredOption *option;\n"
                    "                if (!totals) {\n"
                    "                    totals = resource_alloc(5);\n"
                    "                    *(u8 **)((u8 *)g_cutscene_scene_manager + 0x19F4) = totals;\n"
                    "                    bzero(totals, 5);\n"
                    "                }\n"
                    "                option = &D_80238AA0[content->field5F4 * 6 + (s8)panel->field22];\n"
                    "                totals[0] += option->scores[0];\n"
                    "                totals[1] += option->scores[1];\n"
                    "                totals[2] += option->scores[2];\n"
                    "                totals[3] += option->scores[3];\n"
                    "                totals[4] += option->scores[4];\n"
                    "                D_8018F51C = option->text;\n"
                    "            }",
                    "    u8 category = content->field5F4;\n"
                    "    s16 count = (s16)content->field5F5;\n"
                    "    s8 wrap = (s8)count;\n"
                    "    u16 buttons;\n"
                    "    switch (content->field5F0) {\n"
                    "    case 6:\n"
                    "        if (panel->field18 != 0xFF) break;\n"
                    "        buttons = D_800E8100;\n"
                    "        if (buttons & 0x8000) {\n"
                    "            if (category == 0xFF) {\n"
                    "                D_80193C12 = D_80239064[(s8)panel->field22].value;\n"
                    "                D_8018F51C = (void *)D_80239064[(s8)panel->field22].text;\n"
                    "            } else {\n"
                    "                u16 *totals = *(u16 **)((u8 *)g_cutscene_scene_manager + 0x19F4);\n"
                    "                const LcOathOption *option;\n"
                    "                s32 lc_a;\n"
                    "                if (!totals) {\n"
                    "                    totals = (u16 *)resource_alloc(LC_OATH_ARCH_COUNT * sizeof(u16));\n"
                    "                    *(u16 **)((u8 *)g_cutscene_scene_manager + 0x19F4) = totals;\n"
                    "                    bzero(totals, LC_OATH_ARCH_COUNT * sizeof(u16));\n"
                    "                }\n"
                    "                option = &lc_oath_options[lc_oath_q_off[category] + (s8)panel->field22];\n"
                    "                for (lc_a = 0; lc_a < LC_OATH_ARCH_COUNT; lc_a++) {\n"
                    "                    totals[lc_a] = (u16)(totals[lc_a] + option->scores[lc_a]);\n"
                    "                }\n"
                    "                D_8018F51C = (void *)option->text;\n"
                    "            }"});
                // 7. func_002A6E50: dispatch expanded presets 40..45
                edits.append(ShiftableAnchoredEdit{
                    "            case 25: case 26: case 27: case 28: case 29: case 30: case 32:",
                    "            case 25: case 26: case 27: case 28: case 29: case 30: case 32:\n"
                    "            case 40: case 41: case 42: case 43: case 44: case 45:"});

                addRuleTransform(
                    composer, "builtin:graduation_oath:choices_and_gifts",
                    "src/lib/loader_0029a4c0/cutscene_opening_choices_and_equipment.c",
                    {}, std::move(edits));

                if (Q > GraduationOath::retailQuestionCount) {
                    // Cutscene VM opcode 0x62 dispatches preset < 4 or 25..34 to func_002A6150 and
                    // sends everything else to cutscene_panel_open (which only handles 4..24).
                    // Expanding 10U -> 21U routes expanded oath presets 40..45 to func_002A6150
                    // with zero code growth (same 8,000-byte in-place slot in descriptor_14).
                    addRuleTransform(
                        composer, "builtin:graduation_oath:vm_panel_dispatch",
                        "src/overlays/descriptor_14/cutscene_script_vm.c",
                        "func_00284288",
                        {{"            if (preset < 4 || (u32)(preset - 0x19) < 10U) {",
                          "            if (preset < 4 || (u32)(preset - 0x19) < 21U) {"}});
                }
            }
            if (expandedArch) {
                addRuleTransform(
                    composer, "builtin:graduation_oath:rank_readback",
                    "src/engine/story_event_dispatch_and_army_actions.c", "func_0004890C",
                    {{"    return (D_801936A6 >> (i * 2)) & 3;",
                      QString("    extern u8 lc_custom_story_flags[64];\n"
                              "    u8 v = lc_custom_story_flags[60 + (i & 3)];\n"
                              "    return v < %1 ? v : 0;")
                          .arg(N)
                          .toLatin1()}});
                addRuleTransform(
                    composer, "builtin:graduation_oath:story_oath_slots",
                    "src/engine/story_event_interpreter.c", "story_event_run_program",
                    {{"            if (argument == 5) {\n"
                      "                army_remove_class_or_queue_roster_request(0, 0, ((u8)func_0004890C(0) * 4) + 0x1AE, 1);\n"
                      "            } else if (argument == 6) {\n"
                      "                army_remove_class_or_queue_roster_request(0, 0, ((u8)func_0004890C(1) * 4) + 0x1AF, 1);\n"
                      "            } else if (argument == 7) {\n"
                      "                army_remove_class_or_queue_roster_request(0, 0, ((u8)func_0004890C(2) * 4) + 0x1B0, 1);\n"
                      "            } else if (argument == 8) {\n"
                      "                army_remove_class_or_queue_roster_request(0, 0, ((u8)func_0004890C(3) * 4) + 0x1B1, 1);\n"
                      "            }",
                      "            if (argument == 5) {\n"
                      "                army_remove_class_or_queue_roster_request(0, 0, 0x4000 | (((u8)func_0004890C(0) * 4) + 0), 1);\n"
                      "            } else if (argument == 6) {\n"
                      "                army_remove_class_or_queue_roster_request(0, 0, 0x4000 | (((u8)func_0004890C(1) * 4) + 1), 1);\n"
                      "            } else if (argument == 7) {\n"
                      "                army_remove_class_or_queue_roster_request(0, 0, 0x4000 | (((u8)func_0004890C(2) * 4) + 2), 1);\n"
                      "            } else if (argument == 8) {\n"
                      "                army_remove_class_or_queue_roster_request(0, 0, 0x4000 | (((u8)func_0004890C(3) * 4) + 3), 1);\n"
                      "            }"}});
            }
            if (oath.statOffsetsModified() || expandedArch) {
                QByteArray statInit = QString("    static const s8 lc_oath_stat_offsets[%1][8] = {\n").arg(N).toLatin1();
                for (int a = 0; a < N; ++a) {
                    statInit += "        { ";
                    for (int s = 0; s < GraduationOath::statCount; ++s) {
                        if (s) statInit += ", ";
                        statInit += QByteArray::number(int(oath.statOffset(a, s)));
                    }
                    statInit += " },\n";
                }
                statInit += "    };\n";
                addRuleTransform(
                    composer, "builtin:graduation_oath:stat_offsets",
                    "src/lib/func_00248C20.c", {},
                    {{"#define ADJUST_STAT(field, column, scale) { \\\n"
                      "    double value; \\\n"
                      "    gain = func_00248A3C(scale) + (scale) + offsets.offset[group][column]; \\\n"
                      "    current = character->record.field; \\\n"
                      "    value = current + gain; \\\n"
                      "    character->record.field = cap_stat(value); \\\n"
                      "}",
                      "#define ADJUST_STAT(field, column, scale) { \\\n"
                      "    double value; \\\n"
                      "    gain = func_00248A3C(scale) + (scale) + lc_oath_stat_offsets[group][column]; \\\n"
                      "    current = character->record.field; \\\n"
                      "    value = current + gain; \\\n"
                      "    character->record.field = cap_stat(value); \\\n"
                      "}"},
                     {"    StatOffsets offsets = D_801D7B98;", statInit},
                     {"    group = func_0004890C(0);",
                      QString("    group = func_0004890C(0);\n    if (group >= %1) group = 0;").arg(N).toLatin1()},
                     {"    gain = func_00248A3C(5.0) + 5.0 + offsets.offset[group][7];",
                      "    gain = func_00248A3C(5.0) + 5.0 + lc_oath_stat_offsets[group][7];"}});
            }
            if (options.graduationTemplates) {
                const auto &res = *options.graduationTemplates;
                if (res.usesIndependent) {
                    addRuleTransform(
                        composer, "builtin:graduation_oath:independent_squad_recruit",
                        "src/lib/army_load_roster_template.c", "func_00249A14",
                        {{"    memcpy_aligned(scratch.source_record,\n"
                          "                   scratch.second.buffer + record_index * 0x23, 0x23);\n"
                          "    slot_count = 1;\n"
                          "    resource_free(scratch.second.buffer);\n"
                          "    bzero(scratch.staged, 0x28);\n"
                          "\n"
                          "    scratch.staged[0] = scratch.source_record[0];\n"
                          "    scratch.staged[2] = scratch.source_record[1];\n"
                          "    *(u16 *)(scratch.staged + 4) =\n"
                          "        (scratch.source_record[2] << 8) + scratch.source_record[3];\n"
                          "    *(u16 *)(scratch.staged + 6) =\n"
                          "        (scratch.source_record[4] << 8) + scratch.source_record[5];\n"
                          "    scratch.staged[1] = scratch.source_record[6];\n"
                          "\n"
                          "    for (; (u8)group < 2; group++) {\n"
                          "        member = 0;\n"
                          "        while ((u8)member < 3) {\n"
                          "            if (scratch.source_record[13 + (u8)group * 9 + (u8)member] != 0) {\n"
                          "                u8 *slot = (u8 *)&scratch + ((u8)slot_count * 8);\n"
                          "                slot[0] = scratch.source_record[7 + (u8)group * 9];\n"
                          "                slot[2] = scratch.source_record[8 + (u8)group * 9];\n"
                          "                *(u16 *)(slot + 4) =\n"
                          "                    (scratch.source_record[9 + (u8)group * 9] << 8) +\n"
                          "                    scratch.source_record[10 + (u8)group * 9];\n"
                          "                *(u16 *)(slot + 6) =\n"
                          "                    (scratch.source_record[11 + (u8)group * 9] << 8) +\n"
                          "                    scratch.source_record[12 + (u8)group * 9];\n"
                          "                slot_count++;\n"
                          "                slot[1] = scratch.source_record[13 + (u8)group * 9 + (u8)member];\n"
                          "            }\n"
                          "            member++;\n"
                          "        }\n"
                          "    }",
                          "    memcpy_aligned(scratch.source_record,\n"
                          "                   scratch.second.buffer + record_index * 0x23, 0x23);\n"
                          "    bzero(scratch.staged, 0x28);\n"
                          "    if (scratch.source_record[25] == 'L' && scratch.source_record[26] == 'S') {\n"
                          "        static const u8 lc_cells[5] = { 6, 13, 14, 15, 22 };\n"
                          "        s32 lc_i;\n"
                          "        slot_count = 0;\n"
                          "        for (lc_i = 0; lc_i < 5; lc_i++) {\n"
                          "            u8 lc_cell = scratch.source_record[lc_cells[lc_i]];\n"
                          "            if (lc_cell != 0) {\n"
                          "                u8 *lc_rec = scratch.second.buffer + (record_index + lc_i) * 0x23;\n"
                          "                u8 *slot = (u8 *)&scratch + ((u8)slot_count * 8);\n"
                          "                slot[0] = lc_rec[0];\n"
                          "                slot[1] = lc_cell;\n"
                          "                slot[2] = lc_rec[1];\n"
                          "                *(u16 *)(slot + 4) = (lc_rec[2] << 8) + lc_rec[3];\n"
                          "                *(u16 *)(slot + 6) = (lc_rec[4] << 8) + lc_rec[5];\n"
                          "                slot_count++;\n"
                          "            }\n"
                          "        }\n"
                          "        resource_free(scratch.second.buffer);\n"
                          "    } else {\n"
                          "        slot_count = 1;\n"
                          "        resource_free(scratch.second.buffer);\n"
                          "        scratch.staged[0] = scratch.source_record[0];\n"
                          "        scratch.staged[2] = scratch.source_record[1];\n"
                          "        *(u16 *)(scratch.staged + 4) =\n"
                          "            (scratch.source_record[2] << 8) + scratch.source_record[3];\n"
                          "        *(u16 *)(scratch.staged + 6) =\n"
                          "            (scratch.source_record[4] << 8) + scratch.source_record[5];\n"
                          "        scratch.staged[1] = scratch.source_record[6];\n"
                          "        for (; (u8)group < 2; group++) {\n"
                          "            member = 0;\n"
                          "            while ((u8)member < 3) {\n"
                          "                if (scratch.source_record[13 + (u8)group * 9 + (u8)member] != 0) {\n"
                          "                    u8 *slot = (u8 *)&scratch + ((u8)slot_count * 8);\n"
                          "                    slot[0] = scratch.source_record[7 + (u8)group * 9];\n"
                          "                    slot[2] = scratch.source_record[8 + (u8)group * 9];\n"
                          "                    *(u16 *)(slot + 4) =\n"
                          "                        (scratch.source_record[9 + (u8)group * 9] << 8) +\n"
                          "                        scratch.source_record[10 + (u8)group * 9];\n"
                          "                    *(u16 *)(slot + 6) =\n"
                          "                        (scratch.source_record[11 + (u8)group * 9] << 8) +\n"
                          "                        scratch.source_record[12 + (u8)group * 9];\n"
                          "                    slot_count++;\n"
                          "                    slot[1] = scratch.source_record[13 + (u8)group * 9 + (u8)member];\n"
                          "                }\n"
                          "                member++;\n"
                          "            }\n"
                          "        }\n"
                          "    }"}});
                }
                bool anySlotRemapped = (res.magnusTemplateId != GraduationOath::retailMagnusTemplate) ||
                                       expandedArch || !res.extraStartingSquads.isEmpty();
                for (int a = 0; a < res.oathTemplateIds.size() && !anySlotRemapped; ++a)
                    for (int s = 0; s < GraduationOath::oathSquadSlots && !anySlotRemapped; ++s)
                        if (a >= GraduationOath::retailArchetypeCount ||
                            res.oathTemplateIds[a][s] != GraduationOath::retailOathTemplateId(s, a))
                            anySlotRemapped = true;
                if (anySlotRemapped) {
                    QByteArray remapArr;
                    for (int a = 0; a < res.oathTemplateIds.size(); ++a)
                        for (int s = 0; s < GraduationOath::oathSquadSlots; ++s) {
                            if (a || s) remapArr += ", ";
                            remapArr += QByteArray::number(res.oathTemplateIds[a][s]);
                        }
                    QByteArray extraCode;
                    if (!res.extraStartingSquads.isEmpty()) {
                        extraCode +=
                            "            if (lc_slot == 1 || lc_slot == 3) {\n"
                            "                static const struct { u16 tpl; s8 joinPt; s8 condArch; u8 condRank; u8 bonus; } lc_extras[] = {\n";
                        for (const auto &e : res.extraStartingSquads) {
                            extraCode += QString("                    { %1, %2, %3, %4, %5 },\n")
                                             .arg(e.templateId)
                                             .arg(e.joinPoint == StartingJoinPoint::TennePlains ? 1 : 0)
                                             .arg(e.conditionArchetype)
                                             .arg(e.conditionRank)
                                             .arg(e.applyStatBonus ? 1 : 0)
                                             .toLatin1();
                        }
                        extraCode += QString(
                            "                };\n"
                            "                s32 lc_ei;\n"
                            "                s32 lc_wantPt = (lc_slot == 3) ? 1 : 0;\n"
                            "                for (lc_ei = 0; lc_ei < %1; lc_ei++) {\n"
                            "                    if (lc_extras[lc_ei].joinPt != lc_wantPt) continue;\n"
                            "                    if (lc_extras[lc_ei].condArch >= 0 &&\n"
                            "                        (s32)func_0004890C(lc_extras[lc_ei].condRank) != (s32)lc_extras[lc_ei].condArch) continue;\n"
                            "                    if (count_squads() >= 30 || count_characters() >= 95) break;\n"
                            "                    func_00249A14(lc_extras[lc_ei].tpl, lc_extras[lc_ei].bonus, 1);\n"
                            "                }\n"
                            "            }\n")
                            .arg(res.extraStartingSquads.size())
                            .toLatin1();
                    }
                    QVector<ShiftableAnchoredEdit> applyEdits;
                    applyEdits.append(ShiftableAnchoredEdit{
                        "        func_00249A14(D_8018F320.index, D_8018F320.option, 1);",
                        QString("        {\n"
                                "            extern u8 func_0004890C(u8 selector);\n"
                                "            static const u16 lc_oath_remap[%1] = { ")
                                .arg(res.oathTemplateIds.size() * 4)
                                .toLatin1() +
                            remapArr +
                            QString(" };\n"
                                    "            s32 lc_orig = D_8018F320.index;\n"
                                    "            s32 lc_idx = lc_orig;\n"
                                    "            s32 lc_slot = -1;\n"
                                    "            if (lc_orig == 400) lc_idx = %1;\n"
                                    "            else if (lc_orig >= 0x4000 && lc_orig < 0x4000 + %2) {\n"
                                    "                lc_slot = (lc_orig - 0x4000) & 3;\n"
                                    "                lc_idx = lc_oath_remap[lc_orig - 0x4000];\n"
                                    "            } else if (lc_orig >= 430 && lc_orig <= 445) {\n"
                                    "                lc_slot = (lc_orig - 430) & 3;\n"
                                    "                lc_idx = lc_oath_remap[lc_orig - 430];\n"
                                    "            }\n"
                                    "            func_00249A14(lc_idx, D_8018F320.option, 1);\n")
                                .arg(res.magnusTemplateId)
                                .arg(res.oathTemplateIds.size() * 4)
                                .toLatin1() +
                            extraCode +
                            "        }"});
                    addRuleTransform(
                        composer, "builtin:graduation_oath:starting_squad_remap",
                        "src/lib/story_event_apply_roster_request.c", "func_0024A1E0",
                        std::move(applyEdits));
                }
            }
        }
    }

    // 6. Fortress castle-gate point remapper (ovl_07): allows Keys 39, 47, 48, 51, 60, 61 to
    //    append new strongholds after their native castle-gate points without disturbing gate IDs.
    if (options.fortressSiteRemap) {
        manifest.fortressSiteRemap = true;
        addRuleTransform(
            composer, "builtin:fortress_sites:count",
            "src/overlays/descriptor_07/stage_site_records_and_unit_pursuit.c",
            "stage_site_load_records_or_refresh_occupants",
            {{"    if ((scenario & 0xFF) == 0x27) {\n"
              "        D_801F1070 = 3;\n"
              "    } else if ((u32)(scenario - 0x2F) < 2 || (u32)(scenario - 0x3C) < 2) {\n"
              "        D_801F1070 = 6;\n"
              "    } else if ((scenario & 0xFF) == 0x33) {\n"
              "        D_801F1070 = 4;\n"
              "    }",
              "    if ((scenario & 0xFF) == 0x27) {\n"
              "        D_801F1070 -= 3;\n"
              "    } else if ((u32)(scenario - 0x2F) < 2 || (u32)(scenario - 0x3C) < 2) {\n"
              "        D_801F1070 -= 7;\n"
              "    } else if ((scenario & 0xFF) == 0x33) {\n"
              "        D_801F1070 -= 3;\n"
              "    }"}});
        addRuleTransform(
            composer, "builtin:fortress_sites:coords_decl",
            "src/overlays/descriptor_07/map_unit_queries_and_legion_support.c", {},
            {{"extern u8 D_801974E0[];",
              "extern u8 D_801974E0[];\ns32 lc_fortress_site_point(s32 site);\nvoid lc_raw_point_coords(s32 site, float *out);"}});
        addRuleTransform(
            composer, "builtin:fortress_sites:coords",
            "src/overlays/descriptor_07/map_unit_queries_and_legion_support.c",
            "func_0012EA80",
            {{"    x = coordinates[index * 2];\n"
              "    z = coordinates[index * 2 + 1];",
              "    {\n"
              "        s32 lc_pt = lc_fortress_site_point(index);\n"
              "        x = coordinates[lc_pt * 2];\n"
              "        z = coordinates[lc_pt * 2 + 1];\n"
              "    }"}});
        addUnitAppendix(
            composer, "builtin:fortress_sites:helpers",
            "src/overlays/descriptor_07/map_unit_queries_and_legion_support.c",
            "s32 lc_fortress_site_point(s32 site)\n"
            "{\n"
            "    u8 s = D_8018F481;\n"
            "    if (s == 0x27 && site >= 3) return site + 3;\n"
            "    if (((u32)(s - 0x2F) < 2U || (u32)(s - 0x3C) < 2U) && site >= 6) return site + 7;\n"
            "    if (s == 0x33 && site >= 4) return site + 3;\n"
            "    return site;\n"
            "}\n"
            "void lc_raw_point_coords(s32 site, float *out)\n"
            "{\n"
            "    s32 index = site;\n"
            "    float *coordinates;\n"
            "    float x, z;\n"
            "    s32 stage;\n"
            "    u8 *context;\n"
            "    u32 displacement;\n"
            "    if (site == -1) {\n"
            "        for (index = 0; index < D_801F1070; ++index)\n"
            "            if (g_stage_site_records[index].flags & 0x10)\n"
            "                break;\n"
            "        index = lc_fortress_site_point(index);\n"
            "    }\n"
            "    context = &D_800E7AC5;\n"
            "    displacement = -((u32)*context << 2);\n"
            "    context = (u8 *)((u32)context - displacement);\n"
            "    coordinates = *(float **)((u32)context - 0x35) + 7;\n"
            "    x = coordinates[index * 2];\n"
            "    z = coordinates[index * 2 + 1];\n"
            "    stage = D_8018F481;\n"
            "    if (((stage & 0xFF) == 0x27 && site == 0) ||\n"
            "        (((stage >= 0x2F && stage <= 0x30) || (stage >= 0x3C && stage <= 0x3D))\n"
            "             ? site == 0 : ((stage & 0xFF) == 0x33 && site == 0))) {\n"
            "        x = D_801F0D28[2];\n"
            "        z = D_801F0D28[4];\n"
            "    }\n"
            "    *out++ = x;\n"
            "    *out++ = func_000F315C(D_800E7AB9, x, z);\n"
            "    *out = z;\n"
            "}\n");
        addRuleTransform(
            composer, "builtin:fortress_sites:pick_decl",
            "src/overlays/descriptor_07/stage_map_hit_tests_and_passability.c", {},
            {{"extern s32 func_00131984(void);",
              "extern s32 func_00131984(void);\nextern s32 lc_fortress_site_point(s32 site);"}});
        addRuleTransform(
            composer, "builtin:fortress_sites:pick",
            "src/overlays/descriptor_07/stage_map_hit_tests_and_passability.c",
            "func_00108500",
            {{"        } else {\n"
              "            point[0] = x = first[2 * i];\n"
              "            z = first[2 * i + 1];\n"
              "            point[1] = func_000F315C(D_800E7AB9, x, point[2] = z);\n"
              "        }",
              "        } else {\n"
              "            s32 lc_pt = lc_fortress_site_point(i);\n"
              "            point[0] = x = first[2 * lc_pt];\n"
              "            z = first[2 * lc_pt + 1];\n"
              "            point[1] = func_000F315C(D_800E7AB9, x, point[2] = z);\n"
              "        }"}});
        addRuleTransform(
            composer, "builtin:fortress_sites:eset_decl",
            "src/overlays/descriptor_07/eset_unit_orders_and_supplies.c", {},
            {{"extern u8 D_800E7AB9;",
              "extern u8 D_800E7AB9;\nextern void lc_raw_point_coords(s32 site, float *out);"}});
        addRuleTransform(
            composer, "builtin:fortress_sites:eset_waypoints",
            "src/overlays/descriptor_07/eset_unit_orders_and_supplies.c",
            "eset_apply_section2_node",
            {{"func_0012EA80(first_value - 1, &points[0]);",
              "lc_raw_point_coords(first_value - 1, &points[0]);"},
             {"func_0012EA80(second_value - 1, &points[3]);",
              "lc_raw_point_coords(second_value - 1, &points[3]);"},
             {"func_0012EA80(third_value - 1, &points[6]);",
              "lc_raw_point_coords(third_value - 1, &points[6]);"}});
        addRuleTransform(
            composer, "builtin:fortress_sites:event_prox_decl",
            "src/lib/stage_map_cursor_hits_contacts_and_event_checks.c", {},
            {{"#include \"game/unit_record_lookup.h\"",
              "#include \"game/unit_record_lookup.h\"\nextern void lc_raw_point_coords(s32 site, float *out);"}});
        addRuleTransform(
            composer, "builtin:fortress_sites:event_prox",
            "src/lib/stage_map_cursor_hits_contacts_and_event_checks.c",
            "func_0010A718",
            {{"func_0012EA80(record[6] - 1, point);",
              "lc_raw_point_coords(record[6] - 1, point);"}});
    }

    // 7. 4 MiB Shiftable Animation Overrides (inlined table + lookup in 00213b10, mode carrier in
    //    0022a280 and ovl_10; eliminates legacy 0x80460000 / 0x27B0000 Expansion Pak module).
    if (options.hasAnimationOverrides && project.animationOverrides() &&
        project.animationOverrides()->available() && !project.animationOverrides()->entries().isEmpty()) {
        const auto classes = project.classData();
        const int count = int(project.animationOverrides()->entries().size());
        const QByteArray fullTable = project.animationOverrides()->table(classes);
        const QByteArray activeTable = fullTable.left(count * 8);
        manifest.animationOverridesTable = activeTable;

        QByteArray rowsInit;
        for (int i = 0; i < count; ++i) {
            rowsInit += QString("    { %1, %2, %3, %4, %5, %6, %7, %8 },\n")
                            .arg(u8(activeTable, i * 8 + 0))
                            .arg(u8(activeTable, i * 8 + 1))
                            .arg(u8(activeTable, i * 8 + 2))
                            .arg(u8(activeTable, i * 8 + 3))
                            .arg(u8(activeTable, i * 8 + 4))
                            .arg(u8(activeTable, i * 8 + 5))
                            .arg(u8(activeTable, i * 8 + 6))
                            .arg(u8(activeTable, i * 8 + 7))
                            .toLatin1();
        }
        addRuleTransform(
            composer, "builtin:animation_overrides:decl",
            "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c", {},
            {{"void func_0021CBC4(int, int, void *, int, int, int, int, int, int);",
              "void func_0021CBC4(int, int, void *, int, int, int, int, int, int);\n"
              "int lc_anim_override(int command, const BattleRosterRecord *actor, int action, int selector);"}});
        addRuleTransform(
            composer, "builtin:animation_overrides:insert_hook",
            "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c",
            "func_0021CBC4",
            {{"delay_rem = delay;",
              "if (command == 6 || command == 7 || command == 11) {\n"
              "        if (command == 11) payload3 = lc_anim_override(command, (const BattleRosterRecord *)actor, payload1, payload3);\n"
              "        else payload1 = lc_anim_override(command, (const BattleRosterRecord *)actor, 0, payload1);\n"
              "    }\n"
              "    delay_rem = delay;"}});
        addUnitAppendix(
            composer, "builtin:animation_overrides:lookup",
            "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c",
            "typedef struct { u8 source, owner, action, match, original, normal, blocked, body; } LcAnimOverride;\n"
            "static const LcAnimOverride lc_anim_overrides[" + QByteArray::number(count) + "] = {\n" +
            rowsInit +
            "};\n"
            "int lc_anim_override(int command, const BattleRosterRecord *actor, int action, int selector)\n"
            "{\n"
            "    u32 i, flags, body, mode = ((u32)selector >> 8) & 255U;\n"
            "    if (!actor || mode > 2U) return selector;\n"
            "    if (command == 6 || command == 7) action = (int)actor->action_id;\n"
            "    else if (command == 11) action = (u8)action;\n"
            "    else return selector;\n"
            "    flags = actor->battle_flags;\n"
            "    body = ((flags >> 9) & 2U) | ((flags >> 8) & 1U);\n"
            "    for (i = 0; i < " + QByteArray::number(count) + "U; ++i) {\n"
            "        const LcAnimOverride *row = &lc_anim_overrides[i];\n"
            "        if (row->source != (u32)actor->primary_class_id.word ||\n"
            "            row->owner != (u32)actor->secondary_class_id.word || row->action != (u32)action)\n"
            "            continue;\n"
            "        if ((row->match & 1U) && row->original != (u8)selector) continue;\n"
            "        if ((row->match & 2U) && row->body != body) continue;\n"
            "        return (selector & ~255) | (mode == 2U ? row->blocked : row->normal);\n"
            "    }\n"
            "    return selector;\n"
            "}\n");
        addRuleTransform(
            composer, "builtin:animation_overrides:turn_resolution",
            "src/battle/loader_0022a280/battle_turn_resolution.c", {},
            {{"battle_command_insert_3_payload_words(0x21, special_start_time, source, 0xFF, attack_art_id & 0xFF,",
              "battle_command_insert_3_payload_words(0x21, special_start_time, source, 0xFF, attack_art_id & 0xFFFF,"},
             {"battle_command_insert_3_payload_words(6, start_time + approach_time, source, 0xFF, attack_art_id & 0xFF,",
              "battle_command_insert_3_payload_words(6, start_time + approach_time, source, 0xFF, attack_art_id & 0xFFFF,"},
             {"battle_command_insert_3_payload_words(7, start_time + approach_time, source, 0xFF, attack_art_id & 0xFF,",
              "battle_command_insert_3_payload_words(7, start_time + approach_time, source, 0xFF, attack_art_id & 0xFFFF,"},
             {"        mode1) & 0xFF;", "        mode1);"},
             {"    func_001F0E64(&local.record, stream_code1);",
              "    func_001F0E64(&local.record, (u8)stream_code1);"},
             {"    selector = (u8)battle_art_get_action_pose_selector(",
              "    selector = battle_art_get_action_pose_selector("},
             {"    func_001F0E64(&work.fields.state.record, selector);",
              "    func_001F0E64(&work.fields.state.record, (u8)selector);"}});
        addRuleTransform(
            composer, "builtin:animation_overrides:pose_selector",
            "src/overlays/descriptor_10/battle_art_tables.c",
            "battle_art_get_action_pose_selector",
            {{"            return entry[rawMode + 1];",
              "            return (rawMode << 8) | entry[rawMode + 1];"},
             {"    return 0x28;",
              "    return (rawMode << 8) | 0x28;"}});
    }

    // 8. 4 MiB Shiftable Reserve XP (caller stays in-place in ovl_07 stage_map_events_and_outcomes.c;
    //    helper lives in tiny sibling TU stage_map_selection_ring_init.c so the 18 KiB outcome TU never overflows).
    {
        const int reserveXp = tools.gameRules().value("reserveXp");
        if (reserveXp > 0) {
            manifest.gameRules["reserveXp"] = reserveXp;
            addRuleTransform(
                composer, "builtin:reserve_xp:decls",
                "src/overlays/descriptor_07/stage_map_events_and_outcomes.c", {},
                {{"#include \"game/character_record.h\"",
                  "#include \"game/character_record.h\"\nextern void lc_distribute_reserve_xp(u32 amount);"}});
            addRuleTransform(
                composer, "builtin:reserve_xp:call",
                "src/overlays/descriptor_07/stage_map_events_and_outcomes.c",
                "func_001390F0",
                {{"(((50 - threshold_value) > 0 ? (50 - threshold_value) : (threshold_value - 50)) * amount / 25) + base_value;",
                  "((50 - threshold_value) * amount / 25) + base_value;"},
                 {"(((threshold_value - 50) > 0 ? (threshold_value - 50) : (50 - threshold_value)) * amount / 50) + base_value;",
                  "((threshold_value - 50) * amount / 50) + base_value;"},
                 {"func_00130E60(D_8021C740, 0);",
                  QString("func_00130E60(D_8021C740, 0);\n            lc_distribute_reserve_xp(%1U);")
                      .arg(reserveXp)
                      .toLatin1()}});
            addUnitAppendix(
                composer, "builtin:reserve_xp:impl",
                "src/overlays/descriptor_07/stage_map_selection_ring_init.c",
                "typedef unsigned char lc_u8;\n"
                "typedef unsigned short lc_u16;\n"
                "typedef unsigned int lc_u32;\n"
                "typedef struct {\n"
                "    lc_u8 pad00[0x11]; lc_u8 primary_class_id; lc_u8 secondary_class_id; lc_u8 level;\n"
                "    lc_u8 pad14[4]; lc_u16 hp; lc_u8 pad1a[0x19]; lc_u8 status_flags;\n"
                "    lc_u8 field_34; lc_u8 experience; lc_u8 pad36[2];\n"
                "} LcReserveChar56;\n"
                "typedef struct { lc_u8 number, flags, members[5], rest[18]; } LcReserveSquad;\n"
                "typedef char lc_res_c56_chk[(sizeof(LcReserveChar56) == 56) ? 1 : -1];\n"
                "typedef char lc_res_sq_chk[(sizeof(LcReserveSquad) == 25) ? 1 : -1];\n"
                "extern LcReserveChar56 g_player_character_records[];\n"
                "extern LcReserveSquad g_squad_records[];\n"
                "extern void character_apply_level_up(void *);\n"
                "void lc_distribute_reserve_xp(lc_u32 amount)\n"
                "{\n"
                "    lc_u8 active[100];\n"
                "    int index, slot;\n"
                "    for (index = 0; index < 100; ++index)\n"
                "        active[index] = 0;\n"
                "    for (index = 0; index < 30; ++index) {\n"
                "        if (!(g_squad_records[index].flags & 1))\n"
                "            continue;\n"
                "        for (slot = 0; slot < 5; ++slot) {\n"
                "            lc_u8 id = g_squad_records[index].members[slot];\n"
                "            if (id < 100)\n"
                "                active[id] = 1;\n"
                "        }\n"
                "    }\n"
                "    for (index = 1; index < 100; ++index) {\n"
                "        LcReserveChar56 *member = &g_player_character_records[index];\n"
                "        if (!active[index] && member->primary_class_id > 1 &&\n"
                "            member->level < 99 && member->hp &&\n"
                "            !(member->status_flags & 6)) {\n"
                "            lc_u32 xp = member->experience + amount;\n"
                "            if (xp >= 100U) {\n"
                "                character_apply_level_up(member);\n"
                "                xp = 0U;\n"
                "            }\n"
                "            member->experience = (lc_u8)xp;\n"
                "        }\n"
                "    }\n"
                "}\n");
        }
    }

    // 9. 4 MiB Shiftable Show Luck on Character Cards (caller stays in-place in 28 KiB widgets TU;
    //    helper lives in tiny sibling TU army_org_sound_and_window_input.c).
    if (tools.displayTool(ToolLabel::Luck).enabled()) {
        manifest.displayLuck = true;
        const auto luckDef = DisplayTool::definition(ToolLabel::Luck);
        const auto luckMod = luckDef["sites"].toArray().last().toObject();
        const int luckRom = luckMod["rom"].toInt();
        const QByteArray luckTex =
            (project.rom().bytes().mid(luckRom, 4) != QByteArray(4, char(-1)) &&
             project.rom().bytes().size() >= luckRom + 0x520 + 512)
                ? project.rom().bytes().mid(luckRom + 0x520, 512)
                : displayToolTexture(project.rom(), ToolLabel::Luck);
        addRuleTransform(
            composer, "builtin:display:luck",
            "src/ui/dma_00087200/army_org_roster_rows_and_panel_widgets.c", {},
            {{"static inline void draw_member_footer(s32 x, s32 y)",
              "extern void lc_luck_draw(const void *character);\n"
              "static inline void draw_member_footer(s32 x, s32 y, const CharacterRecord *character)"},
             {"    army_org_load_4bit_panel_texture(assets->palette + 0x2E0, assets->image + 0x27A8, 16, 8, 2);\n"
              "    army_org_draw_panel_icon(x, y, 0x4D);",
              "    if (character) lc_luck_draw(character);\n"
              "    army_org_load_4bit_panel_texture(assets->palette + 0x2E0, assets->image + 0x27A8, 16, 8, 2);\n"
              "    army_org_draw_panel_icon(x, y, 0x4D);"},
             {"        draw_member_footer(x + 168, y + 3);",
              "        draw_member_footer(x + 168, y + 3, 0);"},
             {"    draw_member_footer(x + 168, y + 3);",
              "    draw_member_footer(x + 168, y + 3, &character->record);"},
             {"alignment / (100.0f / 7.0f)", "alignment * 7 / 100"}});
        addUnitAppendix(
            composer, "builtin:display:luck_impl",
            "src/ui/dma_00087200/army_org_sound_and_window_input.c",
            "typedef struct { u32 first; u32 second; } LcLuckGfx;\n"
            "static const u16 lc_luck_pal[16] __attribute__((aligned(8))) = {0, 0x2907, 0xf7b5, 0x94d3};\n"
            "static const u8 lc_luck_tex[512] __attribute__((aligned(8))) = {\n" +
            formatCBytes(luckTex) +
            "\n};\n"
            "#define LC_LUCK_SYNC {0xe7000000U, 0}\n"
            "#define LC_LUCK_TEX LC_LUCK_SYNC, {0xfd100000U, 0}, {0xe8000000U, 0}, "
            "{0xf5000100U, 0x07000000U}, {0xe6000000U, 0}, {0xf0000000U, 0x0703c000U}, "
            "LC_LUCK_SYNC, {0xfd500000U, 0}, {0xf5500000U, 0x07000000U}, "
            "{0xe6000000U, 0}, {0xf3000000U, 0x070ff200U}, LC_LUCK_SYNC, {0xf5400800U, 0}, "
            "{0xf2000000U, 0x000fc03cU}, LC_LUCK_SYNC\n"
            "#define LC_LUCK_RECT(x, y, w, h, uv) "
            "{0xe4000000U | (((u32)((x) + (w))) << 14) | (((u32)((y) + (h))) << 2), (((u32)(x)) << 14) | (((u32)(y)) << 2)}, "
            "{0xe1000000U, (uv)}, {0xf1000000U, 0x04000400U}, LC_LUCK_SYNC\n"
            "#define LC_LUCK_DIGIT(x, y) LC_LUCK_RECT(x, y, 6, 8, 0x03000000U)\n"
            "static const LcLuckGfx lc_luck_tmpl[31] = {\n"
            "    LC_LUCK_TEX, LC_LUCK_RECT(110, 31, 18, 8, 0),\n"
            "    LC_LUCK_DIGIT(131, 31), LC_LUCK_DIGIT(138, 31), LC_LUCK_DIGIT(145, 31)\n"
            "};\n"
            "void lc_luck_draw(const void *character_ptr)\n"
            "{\n"
            "    LcLuckGfx **cursor = (LcLuckGfx **)0x800E9BA0U;\n"
            "    LcLuckGfx *out = *cursor;\n"
            "    unsigned i, value, column, digits;\n"
            "    if (!out || !character_ptr) return;\n"
            "    value = ((const u8 *)character_ptr)[0x28];\n"
            "    if (value > 100U) value = 100U;\n"
            "    for (i = 0; i < 31U; ++i) out[i] = lc_luck_tmpl[i];\n"
            "    out[1].second = (u32)lc_luck_pal;\n"
            "    out[7].second = (u32)lc_luck_tex;\n"
            "    *cursor = out + 31;\n"
            "    digits = value < 10U ? 1U : value < 100U ? 2U : 3U;\n"
            "    column = digits;\n"
            "    while (digits--) {\n"
            "        out[20 + 4 * --column].second = (value % 10U) * 0x00c00000U | 0x100U;\n"
            "        value /= 10U;\n"
            "    }\n"
            "}\n");
    }

    // 10. 4 MiB Shiftable Show Average Alignment on Visible Squads (caller stays in-place in 54 KiB
    //     ovl_09 selection TU; helper lives in small sibling TU stage_map_character_help.c).
    if (tools.displayTool(ToolLabel::Alignment).enabled()) {
        manifest.displayAlignment = true;
        {
            const auto alignDef = DisplayTool::definition(ToolLabel::Alignment);
            const auto alignMod = alignDef["sites"].toArray().last().toObject();
            const int alignRom = alignMod["rom"].toInt();
            const QByteArray alignTex =
                (project.rom().bytes().mid(alignRom, 4) != QByteArray(4, char(-1)) &&
                 project.rom().bytes().size() >= alignRom + 0x520 + 512)
                    ? project.rom().bytes().mid(alignRom + 0x520, 512)
                    : displayToolTexture(project.rom(), ToolLabel::Alignment);
            addRuleTransform(
                composer, "builtin:display:alignment_decl",
                "src/overlays/descriptor_09/stage_map_unit_and_site_selection.c", {},
                {{"extern s32 D_801F1070;",
                  "extern s32 D_801F1070;\n"
                  "extern void lc_alignment_draw(const void *rows, u32 count, u32 first, const void *state);"}});
            addRuleTransform(
                composer, "builtin:display:alignment",
                "src/overlays/descriptor_09/stage_map_unit_and_site_selection.c",
                "stage_map_draw_unit_and_site_selection",
                {{"            label_rows = display_row_count;\n        }\n        }",
                  "            label_rows = display_row_count;\n        }\n        }\n"
                  "        lc_alignment_draw(draw_work.rows, display_row_count, selected_page->indices.bytes.first_index, D_80213778);"},
                 {"float fatigue_fraction;", "u32 fatigue_percent;"},
                 {"fatigue_fraction = (float)(s32)digit_selected / 100.0f;", "fatigue_percent = digit_selected;"},
                 {"fatigue_fraction >= 0.7f", "fatigue_percent >= 70"},
                 {"(s32)(fatigue_fraction * 16.0f)", "fatigue_percent * 16 / 100"}});
            addUnitAppendix(
                composer, "builtin:display:alignment_impl",
                "src/overlays/descriptor_09/stage_map_character_help.c",
                "typedef struct { u32 first; u32 second; } LcAliGfx;\n"
                "static const u16 lc_align_pal[16] __attribute__((aligned(8))) = {0, 0x2907, 0xf7b5, 0x94d3};\n"
                "static const u8 lc_align_tex[512] __attribute__((aligned(8))) = {\n" +
                formatCBytes(alignTex) +
                "\n};\n"
                "#define LC_ALI_SYNC {0xe7000000U, 0}\n"
                "#define LC_ALI_TEX LC_ALI_SYNC, {0xfd100000U, 0}, {0xe8000000U, 0}, "
                "{0xf5000100U, 0x07000000U}, {0xe6000000U, 0}, {0xf0000000U, 0x0703c000U}, "
                "LC_ALI_SYNC, {0xfd500000U, 0}, {0xf5500000U, 0x07000000U}, "
                "{0xe6000000U, 0}, {0xf3000000U, 0x070ff200U}, LC_ALI_SYNC, {0xf5400800U, 0}, "
                "{0xf2000000U, 0x000fc03cU}, LC_ALI_SYNC\n"
                "#define LC_ALI_RECT(x, y, w, h, uv) "
                "{0xe4000000U | (((u32)((x) + (w))) << 14) | (((u32)((y) + (h))) << 2), (((u32)(x)) << 14) | (((u32)(y)) << 2)}, "
                "{0xe1000000U, (uv)}, {0xf1000000U, 0x04000400U}, LC_ALI_SYNC\n"
                "#define LC_ALI_DIGIT(x, y) LC_ALI_RECT(x, y, 6, 8, 0x03000000U)\n"
                "#define LC_ALI_ROW(y, lbl) {LC_ALI_TEX, LC_ALI_RECT(136, 20, 18, 8, lbl), LC_ALI_DIGIT(135, y), LC_ALI_DIGIT(141, y), LC_ALI_DIGIT(147, y)}\n"
                "static const LcAliGfx lc_align_tmpl[6][31] = {\n"
                "    LC_ALI_ROW(31, 0), LC_ALI_ROW(47, 0x03000000U), LC_ALI_ROW(63, 0x03000000U),\n"
                "    LC_ALI_ROW(79, 0x03000000U), LC_ALI_ROW(95, 0x03000000U), LC_ALI_ROW(111, 0x03000000U)\n"
                "};\n"
                "static void lc_align_draw_value(unsigned row, unsigned value)\n"
                "{\n"
                "    LcAliGfx **cursor = (LcAliGfx **)0x800E9BA0U;\n"
                "    LcAliGfx *out = *cursor;\n"
                "    unsigned i, column = 3, digits;\n"
                "    if (value > 100U) value = 100U;\n"
                "    for (i = 0; i < 31U; ++i) out[i] = lc_align_tmpl[row][i];\n"
                "    out[1].second = (u32)lc_align_pal;\n"
                "    out[7].second = (u32)lc_align_tex;\n"
                "    *cursor = out + 31;\n"
                "    digits = value < 10U ? 1U : value < 100U ? 2U : 3U;\n"
                "    while (digits--) {\n"
                "        out[20 + 4 * --column].second = (value % 10U) * 0x00c00000U | 0x100U;\n"
                "        value /= 10U;\n"
                "    }\n"
                "}\n"
                "void lc_alignment_draw(const void *rows_ptr, u32 count, u32 first, const void *state_ptr)\n"
                "{\n"
                "    const u8 *squads = *(const u8 * const *)0x80187454U;\n"
                "    const s32 *order = *(const s32 * const *)0x800E7A94U;\n"
                "    const u8 *rows = (const u8 *)rows_ptr;\n"
                "    const u8 *st = (const u8 *)state_ptr;\n"
                "    u32 i;\n"
                "    if (!(*(void **)0x800E9BA0U) || !squads || !rows || !st || count > 6U) return;\n"
                "    for (i = 0; i < count; ++i) {\n"
                "        u32 idx;\n"
                "        const u8 *r = rows + i * 8;\n"
                "        u8 mode;\n"
                "        if ((r[4] & 1) || r[5] < 129 || r[5] >= 159) continue;\n"
                "        mode = st[0x5E];\n"
                "        if (mode == 3) {\n"
                "            u32 j, src = 0;\n"
                "            for (j = 0; j < first + i; ++j)\n"
                "                if (st[0x3D8 + j * 8 + 4] != 0xFE) ++src;\n"
                "            idx = (u32)order[src];\n"
                "        } else if (mode == 2) {\n"
                "            idx = st[0x60 + (first + i + st[0x5F7]) * 12];\n"
                "        } else if (mode == 0) {\n"
                "            idx = st[0x60 + (first + i) * 12];\n"
                "        } else {\n"
                "            continue;\n"
                "        }\n"
                "        if (idx < 30U) {\n"
                "            const u8 *sq = squads + idx * 25;\n"
                "            u32 slot, total = 0, cnt = 0;\n"
                "            for (slot = 0; slot < 5U; ++slot) {\n"
                "                u8 cid = sq[2 + slot];\n"
                "                if (!cid || cid >= 99) continue;\n"
                "                total += g_player_character_records[cid].record.alignment;\n"
                "                ++cnt;\n"
                "            }\n"
                "            lc_align_draw_value(i, cnt ? total / cnt : 50U);\n"
                "        }\n"
                "    }\n"
                "}\n");
        }
    }

    // 11. 4 MiB Shiftable Chaos Frame Counter (caller stays in-place in 24 KiB roster renderer by
    //     replacing float *4.0f clip math with integer <<2; helper lives in tiny sibling TU
    //     army_org_sound_and_window_input.c).
    if (tools.chaosCounter().enabled()) {
        manifest.chaosCounter = true;
        const auto chaosMod = ChaosCounter::sites().last().toObject();
        const int chaosRom = chaosMod["rom"].toInt();
        const QByteArray chaosLabel =
            (project.rom().bytes().mid(chaosRom, 4) != QByteArray(4, char(-1)) &&
             project.rom().bytes().size() >= chaosRom + 0x700 + 384)
                ? project.rom().bytes().mid(chaosRom + 0x700, 384)
                : chaosFrameTitle(project.rom());
        addRuleTransform(
            composer, "builtin:chaos_counter:decl",
            "src/ui/dma_00087200/army_org_roster_render.c", {},
            {{"static void func_000a7d7c(s32 member, s32 x, s32 y);",
              "static void func_000a7d7c(s32 member, s32 x, s32 y);\n"
              "extern void lc_chaos_maybe_draw(const ArmyOrgWindow *window);"}});
        addRuleTransform(
            composer, "builtin:chaos_counter:hook",
            "src/ui/dma_00087200/army_org_roster_render.c", {},
            {{"                        clip = g_display_list_cursor++;\n"
              "                        clip->first = 0xED000000 | COMBAT_DRAW_FIELD((s32)(draw.edges[0][i] * 4.0f), 12, 12) |\n"
              "                                      COMBAT_DRAW_FIELD((s32)(draw.edges[1][i] * 4.0f), 0, 12);\n"
              "                        right = draw.edges[2][i] == 320 ? 0x4FC000 : COMBAT_DRAW_FIELD((s32)(draw.edges[2][i] * 4.0f), 12, 12);\n"
              "                        if (draw.edges[3][i] != 240) {\n"
              "                            bottom = right | COMBAT_DRAW_FIELD((s32)(draw.edges[3][i] * 4.0f), 0, 12);",
              "                        if (window->id == 6) lc_chaos_maybe_draw(window);\n"
              "                        clip = g_display_list_cursor++;\n"
              "                        clip->first = 0xED000000 | COMBAT_DRAW_FIELD(draw.edges[0][i] << 2, 12, 12) |\n"
              "                                      COMBAT_DRAW_FIELD(draw.edges[1][i] << 2, 0, 12);\n"
              "                        right = draw.edges[2][i] == 320 ? 0x4FC000 : COMBAT_DRAW_FIELD(draw.edges[2][i] << 2, 12, 12);\n"
              "                        if (draw.edges[3][i] != 240) {\n"
              "                            bottom = right | COMBAT_DRAW_FIELD(draw.edges[3][i] << 2, 0, 12);"}});
        addUnitAppendix(
            composer, "builtin:chaos_counter:impl",
            "src/ui/dma_00087200/army_org_sound_and_window_input.c",
            "extern u8 g_chaos_frame;\n"
            "typedef struct { u32 first; u32 second; } LcChaosGfx;\n"
            "typedef struct { u32 reserved; u8 *image; u8 *palette; } LcChaosAssets;\n"
            "typedef struct { s16 x, y, z; u16 flag; s16 s, t; u32 color; } LcChaosVertex;\n"
            "static const LcChaosVertex lc_chaos_vertices[4] __attribute__((aligned(8))) = {\n"
            "    {-146, 72, 0, 0, 0, 1472, 0xffffffffU},\n"
            "    {-146, 96, 0, 0, 0, 0, 0xffffffffU},\n"
            "    {-84, 96, 0, 0, 3904, 0, 0xffffffffU},\n"
            "    {-84, 72, 0, 0, 3904, 1472, 0xffffffffU}\n"
            "};\n"
            "static const u8 lc_chaos_label[384] __attribute__((aligned(8))) = {\n" +
            formatCBytes(chaosLabel) +
            "\n};\n"
            "static const u32 lc_chaos_digits[10] = {\n"
            "    0x00000340U, 0x00000200U, 0x00e00200U, 0x01c00200U, 0x02a00200U,\n"
            "    0x03800200U, 0x04600200U, 0x05400200U, 0x06200200U, 0x07000200U\n"
            "};\n"
            "static const LcChaosGfx lc_chaos_cmds[117] = {\n"
            "    {0xed000000U, 0x004fc3bcU}, {0xe7000000U, 0}, {0xe7000000U, 0}, {0xde000000U, 0x060035e8U},\n"
            "    {0x01004008U, 0}, {0x06000204U, 0x00000406U}, {0xe7000000U, 0}, {0xde000000U, 0x06003690U},\n"
            "    {0xfd500000U, 0x060034c0U}, {0xf5500000U, 0x0708c240U}, {0xe6000000U, 0}, {0xf3000000U, 0x0701f800U},\n"
            "    {0xe7000000U, 0}, {0xf5400200U, 0x0008c240U}, {0xf2000000U, 0x0003c01cU}, {0xe7000000U, 0},\n"
            "    {0xe44c8070U, 0x003c0050U}, {0xe1000000U, 0x01000000U}, {0xf1000000U, 0x04000400U}, {0xe7000000U, 0},\n"
            "    {0xe43e00c0U, 0x003c0050U}, {0xe1000000U, 0x01000000U}, {0xf1000000U, 0x04000400U}, {0xe7000000U, 0},\n"
            "    {0xfd500000U, 0x06003500U}, {0xf5500000U, 0x0708c240U}, {0xe6000000U, 0}, {0xf3000000U, 0x0701f800U},\n"
            "    {0xe7000000U, 0}, {0xf5400200U, 0x0008c240U}, {0xf2000000U, 0x0003c01cU}, {0xe7000000U, 0},\n"
            "    {0xe44d80c4U, 0x004b8050U}, {0xe1000000U, 0x01000000U}, {0xf1000000U, 0x04000400U}, {0xe7000000U, 0},\n"
            "    {0xfd500000U, 0x06003580U}, {0xf5500000U, 0x0708c240U}, {0xe6000000U, 0}, {0xf3000000U, 0x0701f800U},\n"
            "    {0xe7000000U, 0}, {0xf5400200U, 0x0008c240U}, {0xf2000000U, 0x0003c01cU}, {0xe7000000U, 0},\n"
            "    {0xe44c80d0U, 0x003c00b0U}, {0xe1000000U, 0x01000000U}, {0xf1000000U, 0x04000400U}, {0xe7000000U, 0},\n"
            "    {0xfd500000U, 0x06003540U}, {0xf5500000U, 0x0708c240U}, {0xe6000000U, 0}, {0xf3000000U, 0x0701f800U},\n"
            "    {0xe7000000U, 0}, {0xf5400200U, 0x0008c240U}, {0xf2000000U, 0x0003c01cU}, {0xe7000000U, 0},\n"
            "    {0xe44d80d0U, 0x004b80b0U}, {0xe1000000U, 0x01000000U}, {0xf1000000U, 0x04000400U}, {0xe7000000U, 0},\n"
            "    {0xe7000000U, 0}, {0xe7000000U, 0}, {0xed3d4064U, 0x004c40bcU}, {0xe7000000U, 0},\n"
            "    {0xfa000000U, 0xffffffffU}, {0xe3000c00U, 0}, {0xe3001201U, 0}, {0xe200001cU, 0x0f0a7008U},\n"
            "    {0xfc119623U, 0xff2fffffU}, {0xde000000U, 0x060047a0U}, {0xfd500000U, 0}, {0xf5500000U, 0x07000000U},\n"
            "    {0xe6000000U, 0}, {0xf3000000U, 0x073ff200U}, {0xe7000000U, 0}, {0xf5400800U, 0},\n"
            "    {0xf2000000U, 0x000fc0fcU}, {0xe7000000U, 0}, {0xe44700a4U, 0x00454080U}, {0xe1000000U, 0},\n"
            "    {0xf1000000U, 0x04000400U}, {0xe7000000U, 0}, {0xe7000000U, 0}, {0xe448c0a4U, 0x00470080U},\n"
            "    {0xe1000000U, 0}, {0xf1000000U, 0x04000400U}, {0xe7000000U, 0}, {0xe7000000U, 0},\n"
            "    {0xe44a80a4U, 0x0048c080U}, {0xe1000000U, 0}, {0xf1000000U, 0x04000400U}, {0xe7000000U, 0},\n"
            "    {0xe7000000U, 0},\n"
            "    {0xed000000U, 0x004fc3bcU}, {0xe7000000U, 0}, {0xfd100000U, 0}, {0xe8000000U, 0},\n"
            "    {0xf5000100U, 0x07000000U}, {0xe6000000U, 0}, {0xf0000000U, 0x0703c000U}, {0xe7000000U, 0},\n"
            "    {0xfd500000U, 0}, {0xf5500000U, 0x07000000U}, {0xe6000000U, 0}, {0xf3000000U, 0x070bf2abU},\n"
            "    {0xe7000000U, 0}, {0xf5400600U, 0}, {0xf2000000U, 0x000bc03cU}, {0xe7000000U, 0},\n"
            "    {0xe4448068U, 0x003c0048U}, {0xe1000000U, 0}, {0xf1000000U, 0x04000400U}, {0xe7000000U, 0},\n"
            "    {0xe44d8068U, 0x00448048U}, {0xe1000000U, 0x00000100U}, {0xf1000000U, 0x04000400U}, {0xe7000000U, 0}\n"
            "};\n"
            "void lc_chaos_draw_inline(void)\n"
            "{\n"
            "    LcChaosGfx **cursor = (LcChaosGfx **)0x800E9BA0U;\n"
            "    LcChaosGfx *out = *cursor;\n"
            "    LcChaosAssets *assets = (LcChaosAssets *)g_army_org_workspace;\n"
            "    u32 value = g_chaos_frame;\n"
            "    u32 i;\n"
            "    if (!out || !assets) return;\n"
            "    if (value > 100U) value = 100U;\n"
            "    for (i = 0; i < 117U; ++i) out[i] = lc_chaos_cmds[i];\n"
            "    out[4].second = (u32)lc_chaos_vertices;\n"
            "    out[70].second = (u32)(assets->image + 0x948);\n"
            "    out[79].second = lc_chaos_digits[value / 100U];\n"
            "    out[84].second = lc_chaos_digits[(value / 10U) % 10U];\n"
            "    out[89].second = lc_chaos_digits[value % 10U];\n"
            "    out[95].second = (u32)(assets->palette + 0x320);\n"
            "    out[101].second = (u32)lc_chaos_label;\n"
            "    *cursor = out + 117;\n"
            "}\n"
            "void lc_chaos_maybe_draw(const ArmyOrgWindow *window)\n"
            "{\n"
            "    s32 i;\n"
            "    if (!window || window->current[0] != 24 || window->current[1] != 200 ||\n"
            "        window->current[2] != 110 || window->current[3] != 224) return;\n"
            "    for (i = 0; i < 10; ++i) {\n"
            "        ArmyOrgWindow *hw = &ARMY_ORG_WINDOWS->windows[i];\n"
            "        if ((hw->flags & 3) == 3 && hw->id == 0x15 &&\n"
            "            hw->current[0] == 24 && hw->current[1] == 24 &&\n"
            "            hw->current[2] == 232 && hw->current[3] == 52) {\n"
            "            lc_chaos_draw_inline();\n"
            "            return;\n"
            "        }\n"
            "    }\n"
            "}\n");
    }

    // 12. Custom Consumables (IDs 45..254) and Configurable Consumable Bag Capacity (40..254).
    //     Works on Stock 4 MiB N64 hardware alongside ShiftableLinker external symbol rebinding.
    //     (Note: D_8018E6CC table getter redirection lives cleanly in composeWaveAPhase3C.)
    if (options.relocateConsumables) {
        // Relocated consumable alphabetical sort-name resource (0x1DC80AE).
        addRuleTransform(
            composer, "builtin:consumables:sort_names_decl",
            "src/ui/dma_00087200/army_org_menu_input_and_inventory.c", {},
            {{"#include \"common/bcopy.h\"",
              "extern unsigned char lc_consumable_sort_names_key[];\n#include \"common/bcopy.h\""}});
        addRuleTransform(
            composer, "builtin:consumables:sort_names_key",
            "src/ui/dma_00087200/army_org_menu_input_and_inventory.c",
            "army_org_update_inventory_sort_menu",
            {{"allocation->resources[1] = resource_load_decompressed(0x1DC80AE);",
              "allocation->resources[1] = resource_load_decompressed((u32)lc_consumable_sort_names_key);"}});

        // Allow custom consumables with authored effect trees (targetMode 1 or 2) to render
        // unshaded in the battlefield squad-item list panel.
        if (options.hasConsumableTrees) {
            addRuleTransform(
                composer, "builtin:consumables:stage_shade_decl",
                "src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c", {},
                {{"#include \"common/bcopy.h\"",
                  "extern int lc_tree_has(int);\n#include \"common/bcopy.h\""}});
            addRuleTransform(
                composer, "builtin:consumables:stage_shade",
                "src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c",
                "scenario_draw_item_list_panel",
                {{"                        (u8)entry >= 24 ||",
                  "                        ((u8)entry >= 24 && !((u8)entry >= 45 && lc_tree_has((u8)entry) && "
                  "(item_get_target_mode((u8)entry) == 1 || item_get_target_mode((u8)entry) == 2))) ||"}});
        } else {
            // HIGH-B10: Treeless custom consumables (>= 45) must mark all targets ineligible in Army Org.
            addRuleTransform(
                composer, "builtin:consumables:treeless_ineligible",
                "src/ui/dma_00087200/army_org_selection_flags.c", "func_000c4650",
                {{"    u8 capped;\n",
                  "    u8 capped;\n"
                  "    if (item_id >= 45) {\n"
                  "        for (index = 0; index < ARMY_ORG_MEMBER_INIT_COUNT; index++)\n"
                  "            ARMY_ORG_WORKSPACE->members[index].flags |= 0x80;\n"
                  "        for (index = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++)\n"
                  "            if (ARMY_ORG_WORKSPACE->squads[index].leader != ARMY_ORG_EMPTY_SLOT)\n"
                  "                ARMY_ORG_WORKSPACE->squads[index].flags |= 0x80;\n"
                  "        return 0;\n"
                  "    }\n"}});
        }

        // HIGH-B13: Category label width check on consumables must inspect item_get_category, not equipment_get_category.
        if (!tools.bugfixes().isEnabled("army_org_and_shop_display_polish")) {
            addRuleTransform(
                composer, "builtin:consumables:category_label_width",
                "src/ui/dma_00087200/army_org_inventory_trade_and_squad_panels.c", {},
                {{"                    if ((u8)D_801EE404[equipment_get_category(id)][0] == 14) {\n"
                  "                        bcopy(g_army_org_item_category_names[item_get_category(id)], label, 5);",
                  "                    if ((u8)g_army_org_item_category_names[item_get_category(id)][0] == 14) {\n"
                  "                        bcopy(g_army_org_item_category_names[item_get_category(id)], label, 5);"}});
        }
    }

    // HIGH-B6 & B8: TMEM effect-label bounds/tree mapping + Army Org squad-flag 0x80 check.
    if (options.relocateConsumables || options.hasConsumableTrees) {
        if (options.hasConsumableTrees) {
            addRuleTransform(
                composer, "builtin:consumables:stage_effect_label_decl",
                "src/overlays/scenario/loader_001a9290/scenario_item_effect_display.c", {},
                {{"#include \"game/scenario_1a9290.h\"",
                  "#include \"game/scenario_1a9290.h\"\nextern int lc_tree_display_kind(int);"}});
            addRuleTransform(
                composer, "builtin:consumables:army_effect_label_decl",
                "src/ui/dma_00087200/army_org_squad_formation_draw.c", {},
                {{"#include \"common/types.h\"",
                  "#include \"common/types.h\"\nextern int lc_tree_display_kind(int);"}});
        }
        const QByteArray stageKindResolve =
            options.hasConsumableTrees
                ? QByteArray("    effect = D_80214ECE;\n    if (effect->enabled) {\n        item = effect->item;\n        if (item >= 45U) item = (u32)lc_tree_display_kind((int)item);")
                : QByteArray("    effect = D_80214ECE;\n    if (effect->enabled) {\n        item = effect->item;\n        if (item >= 45U) item = 0;");
        addRuleTransform(
            composer, "builtin:consumables:stage_effect_label_bounds",
            "src/overlays/scenario/loader_001a9290/scenario_item_effect_display.c",
            "scenario_draw_item_effects",
            {{"    effect = D_80214ECE;\n    if (effect->enabled) {\n        item = effect->item;", stageKindResolve},
             {"        if (item < 4U) {", "        if (item >= 1U && item < 4U) {"},
             {"        } else if (item >= 9U) {",
              "        } else if (item >= 9U && item <= 19U) {"},
             {"            } else if (D_80214ECE[0].value < 0) {",
              "            } else if (D_80214ECE[0].value < 0 && item >= 18U && item <= 19U) {"}});
        const QByteArray armyKindResolve =
            options.hasConsumableTrees
                ? QByteArray("            kind = overlay->kind;\n            if (kind >= 45) kind = lc_tree_display_kind(kind);")
                : QByteArray("            kind = overlay->kind;\n            if (kind >= 45) kind = 0;");
        addRuleTransform(
            composer, "builtin:consumables:army_effect_label_bounds",
            "src/ui/dma_00087200/army_org_squad_formation_draw.c", {},
            {{"            kind = overlay->kind;\n            if (kind >= 9) {",
              armyKindResolve + "\n            if (kind >= 9 && kind <= 19) {"},
             {"                } else if (*(s32 *)(overlay_menu + 0x2500) < 0) {",
              "                } else if (*(s32 *)(overlay_menu + 0x2500) < 0 && kind >= 18 && kind <= 19) {"}});
        if (!tools.bugfixes().isEnabled("consumable_caps_and_dowsing_rod_rng")) {
            addRuleTransform(
                composer, "builtin:consumables:army_squad_flag_check",
                "src/ui/dma_00087200/army_org_menu_input_and_inventory.c",
                "army_org_update_item_use_menu",
                {{"                /* Here 0x80 is tested on the squad ID itself. The lock check reads squad flags. */\n"
                  "                if (entry & 0x80) {",
                  "                if (((ArmyOrgWorkspace *)confirm_base)->squads[entry].flags & 0x80) {"}});
        }
    }

    // CRIT-B1, B3, B5 & HIGH-B7: Guard all 0x1FF consumable bag OOB writes/reads and zero-stock ghost slots.
    if (options.relocateConsumables || options.bagCapacity > 40) {
        const int bagCap = std::clamp(options.bagCapacity, 40, 254);
        const QByteArray bagCapStr = QByteArray::number(bagCap);
        const bool bf122 = tools.bugfixes().isEnabled("squad_pack_compaction_duplication");
        const bool bf510 = tools.bugfixes().isEnabled("defensive_bounds_and_type_guards");

        // CRIT-B1: inventory_recount_equipped guards 0x1FF miss on every save load.
        addRuleTransform(
            composer, "builtin:bag_guard:recount",
            "src/engine/inventory_and_roster.c", "inventory_recount_equipped",
            {{"                    items[index].field02 = g_item_inventory[index].field02 + 1;",
              "                    if (index < " + bagCapStr + ") items[index].field02 = g_item_inventory[index].field02 + 1;"}});

        // CRIT-B3: scenario_grant_map_pickup_and_start_camera guards full-bag i == bagCap.
        addRuleTransform(
            composer, "builtin:bag_guard:map_pickup",
            "src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c",
            "scenario_grant_map_pickup_and_start_camera",
            {{"            if (g_item_inventory[i].field03 >= 100) g_item_inventory[i].field03 = 99;",
              "            if (i < " + bagCapStr + " && g_item_inventory[i].field03 >= 100) g_item_inventory[i].field03 = 99;"}});

        // CRIT-B5 + HIGH-B7: scenario_item_use_and_map_rewards.c u16 inventory + bounds + clear ghost slot.
        addRuleTransform(
            composer, "builtin:bag_guard:stage_item_use",
            "src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c",
            "scenario_update_item_use_menu",
            {{"                    if (D_8021E3C3 != 0 || *item == 8) {\n"
              "                        u8 inventory = inventory_find_item_index(*item);\n"
              "                        if (D_8021E3C3 == 0) {\n"
              "                            D_801971F2[D_8021E3B4].items[D_8021E3A0.field00] = 0;\n"
              "                            g_item_inventory[inventory].field02--;\n"
              "                        }\n"
              "                        g_item_inventory[inventory].field03--;\n"
              "                    }",
              "                    if (D_8021E3C3 != 0 || *item == 8) {\n"
              "                        u16 inventory = (u16)inventory_find_item_index(*item);\n"
              "                        if (D_8021E3C3 == 0) {\n"
              "                            D_801971F2[D_8021E3B4].items[D_8021E3A0.field00] = 0;\n"
              "                            if (inventory < " + bagCapStr + " && g_item_inventory[inventory].field02 > 0)\n"
              "                                g_item_inventory[inventory].field02--;\n"
              "                        }\n"
              "                        if (inventory < " + bagCapStr + " && g_item_inventory[inventory].field03 > 0) {\n"
              "                            g_item_inventory[inventory].field03--;\n"
              "                            if (g_item_inventory[inventory].field03 == 0)\n"
              "                                g_item_inventory[inventory].field00 = 0;\n"
              "                        }\n"
              "                    }"},
             {"                u8 inventory;\n"
              "                /*\n"
              "                 * Require the first label enable byte after the shared animation flag",
              "                u16 inventory;\n"
              "                /*\n"
              "                 * Require the first label enable byte after the shared animation flag"},
             {"                inventory = inventory_find_item_index(*item);\n"
              "                if (D_8021E3C3 == 0) {\n"
              "                    D_801971F2[D_8021E3B4].items[D_8021E3A0.field00] = 0;\n"
              "                    g_item_inventory[inventory].field02--;\n"
              "                }\n"
              "                g_item_inventory[inventory].field03--;",
              "                inventory = (u16)inventory_find_item_index(*item);\n"
              "                if (D_8021E3C3 == 0) {\n"
              "                    D_801971F2[D_8021E3B4].items[D_8021E3A0.field00] = 0;\n"
              "                    if (inventory < " + bagCapStr + " && g_item_inventory[inventory].field02 > 0)\n"
              "                        g_item_inventory[inventory].field02--;\n"
              "                }\n"
              "                if (inventory < " + bagCapStr + " && g_item_inventory[inventory].field03 > 0) {\n"
              "                    g_item_inventory[inventory].field03--;\n"
              "                    if (g_item_inventory[inventory].field03 == 0)\n"
              "                        g_item_inventory[inventory].field00 = 0;\n"
              "                }"}});
        addRuleTransform(
            composer, "builtin:bag_guard:stage_list_qty",
            "src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c",
            "scenario_draw_item_list_panel",
            {{"                stage_map_draw_magnitude_digits(x + 128, y + i * 16 + 23, g_item_inventory[(u16)inventory_find_item_index(D_8021E3C0[row])].field03, 2);",
              "                { u16 lc_ii = (u16)inventory_find_item_index(D_8021E3C0[row]);\n"
              "                  stage_map_draw_magnitude_digits(x + 128, y + i * 16 + 23, lc_ii < " + bagCapStr + " ? g_item_inventory[lc_ii].field03 : 0, 2); }"}});
        addRuleTransform(
            composer, "builtin:bag_guard:edit_squad_pack",
            "src/lib/army_org_edit_squad_pack.c", {},
            {{"                    g_item_inventory[(u16)inventory_find_item_index(item)].field02--;",
              "                    { u16 lc_ii = (u16)inventory_find_item_index(item); if (lc_ii < " + bagCapStr + " && g_item_inventory[lc_ii].field02 > 0) g_item_inventory[lc_ii].field02--; }",
              true}});
        addRuleTransform(
            composer, "builtin:bag_guard:roster_unequip_item",
            "src/ui/dma_00087200/army_org_roster_and_equipment.c", {},
            {{"                    g_item_inventory[(u16)inventory_find_item_index(*item)].field02--;",
              "                    { u16 lc_ii = (u16)inventory_find_item_index(*item); if (lc_ii < " + bagCapStr + " && g_item_inventory[lc_ii].field02 > 0) g_item_inventory[lc_ii].field02--; }"}});
        addRuleTransform(
            composer, "builtin:bag_guard:squad_disband_items",
            "src/ui/dma_00087200/army_org_squad_workspace.c", {},
            {{"            u16 inventory_index = inventory_find_item_index(squad->items[slot]);\n"
              "            g_item_inventory[inventory_index].field02--;",
              "            u16 inventory_index = (u16)inventory_find_item_index(squad->items[slot]);\n"
              "            if (inventory_index < " + bagCapStr + " && g_item_inventory[inventory_index].field02 > 0)\n"
              "                g_item_inventory[inventory_index].field02--;\n"}});
        if (!bf122) {
            addRuleTransform(
                composer, "builtin:bag_guard:pack_capacity_trim",
                "src/ui/dma_00087200/army_org_lists_and_squad_properties.c",
                "army_org_update_squad_item_capacity",
                {{"            u16 stock = inventory_find_item_index(item);\n"
                  "            g_item_inventory[stock].field02--;",
                  "            u16 stock = (u16)inventory_find_item_index(item);\n"
                  "            if (stock < " + bagCapStr + " && g_item_inventory[stock].field02 != 0)\n"
                  "                g_item_inventory[stock].field02--;\n"}});
        }
        if (!bf510) {
            addRuleTransform(
                composer, "builtin:bag_guard:stage_excess_trim",
                "src/overlays/descriptor_07/stage_map_requests_and_battle_clashes.c",
                "func_001191CC",
                {{"                        u16 index = inventory_find_item_index(id);\n"
                  "                        /* Existing aliases name byte02 of one four-byte row.\n"
                  "                         * Separate spellings retain native load/store addresses. */\n"
                  "                        g_item_inventory[index * 4 + 2] = D_80193AC2[index * 4] - 1;",
                  "                        u16 index = (u16)inventory_find_item_index(id);\n"
                  "                        if (index < " + bagCapStr + " && D_80193AC2[index * 4] != 0)\n"
                  "                            g_item_inventory[index * 4 + 2] = D_80193AC2[index * 4] - 1;"}});
        }

        // HIGH-B7: Selling final copy of a consumable/equipment clears ID so zero-stock rows don't leak bag slots.
        addRuleTransform(
            composer, "builtin:bag_guard:sale_clear_ghost_slot",
            "src/ui/dma_00087200/army_org_menu_input_and_inventory.c",
            "army_org_update_inventory_sale_menu",
            {{"            if (!entry->total_count) {\n"
              "                u16 last_index;\n"
              "                u8 remaining;",
              "            if (!entry->total_count) {\n"
              "                u16 last_index;\n"
              "                u8 remaining;\n"
              "                entry->equipment_id = 0;"}});
    }

    // CRIT-B4 + M1: Shop purchase quantity limit guards divide-by-zero & full-bag / full-equip-inv,
    // and shop squad-pack insertion guards full-bag miss.
    if (options.relocateConsumables || options.bagCapacity > 40 ||
        options.relocateItems || options.equipmentInventoryCapacity > 278) {
        const int bagCap = std::clamp(options.bagCapacity, 40, 254);
        const int eqCapShop = std::clamp(options.equipmentInventoryCapacity, 278, 510);
        const QByteArray bagCapStr = QByteArray::number(bagCap);
        const QByteArray eqCapShopStr = QByteArray::number(eqCapShop);
        addRuleTransform(
            composer, "builtin:shop_guard:purchase_limit_decl",
            "src/lib/shop_purchase_quantity_limit.c", {},
            {{"extern u8 D_80196B03[];",
              "extern u8 D_80196B03[];\n"
              "typedef struct { u16 id; u8 assigned; u8 total; } LcShopInvSlot;\n"
              "extern LcShopInvSlot g_item_inventory[];\n"
              "extern LcShopInvSlot g_equipment_inventory[];"}});
        addRuleTransform(
            composer, "builtin:shop_guard:purchase_limit",
            "src/lib/shop_purchase_quantity_limit.c", "func_0019B26C",
            {{"        quantity = g_player_goth / D_8018E6D2[item_id * 6];\n"
              "        slot = inventory_find_item_index(item_id);\n"
              "        if (slot == 0x1FF) {\n"
              "            if (quantity >= 100) {\n"
              "                quantity = 99;\n"
              "            }\n"
              "        } else {",
              "        price = D_8018E6D2[item_id * 6];\n"
              "        if (price == 0) {\n"
              "            return 0;\n"
              "        }\n"
              "        quantity = g_player_goth / (u32)price;\n"
              "        slot = inventory_find_item_index(item_id);\n"
              "        if (slot == 0x1FF) {\n"
              "            s32 lc_free = 0, lc_i;\n"
              "            for (lc_i = 0; lc_i < " + bagCapStr + "; lc_i++) {\n"
              "                if (g_item_inventory[lc_i].id == 0) { lc_free = 1; break; }\n"
              "            }\n"
              "            if (!lc_free) return 0;\n"
              "            if (quantity >= 100) {\n"
              "                quantity = 99;\n"
              "            }\n"
              "        } else {"},
             {"        quantity = g_player_goth / (u32)price;\n"
              "        slot = inventory_find_equipment_index(item_id);\n"
              "        if (slot == 0x1FF) {\n"
              "            if (quantity >= 100) {\n"
              "                quantity = 99;\n"
              "            }\n"
              "        } else {",
              "        if (price == 0) {\n"
              "            return 0;\n"
              "        }\n"
              "        quantity = g_player_goth / (u32)price;\n"
              "        slot = inventory_find_equipment_index(item_id);\n"
              "        if (slot == 0x1FF) {\n"
              "            s32 lc_free = 0, lc_i;\n"
              "            for (lc_i = 0; lc_i < " + eqCapShopStr + "; lc_i++) {\n"
              "                if (g_equipment_inventory[lc_i].id == 0) { lc_free = 1; break; }\n"
              "            }\n"
              "            if (!lc_free) return 0;\n"
              "            if (quantity >= 100) {\n"
              "                quantity = 99;\n"
              "            }\n"
              "        } else {"}});
        addRuleTransform(
            composer, "builtin:shop_guard:case12_pack_decl",
            "src/lib/shop_update_purchase_menu.c", {},
            {{"extern void func_0019B63C(",
              "extern s32 inventory_find_item_index(s32);\nextern void func_0019B63C("}});
        addRuleTransform(
            composer, "builtin:shop_guard:case12_pack_guard",
            "src/lib/shop_update_purchase_menu.c", "func_001977E0",
            {{"                func_0019B63C((u16)D_80219F00.selected_id, remaining);\n"
              "                    for (index = 0; index < 10 && (u8)remaining != 0;\n"
              "                         index++) {\n"
              "                        u8 *slot = &g_squad_records[D_801F3658].items[index];\n"
              "                        if (*slot == 0) {\n"
              "                            *slot = D_80219F08;\n"
              "                            remaining--;\n"
              "                        }\n"
              "                    }",
              "                if ((u16)inventory_find_item_index((u16)D_80219F00.selected_id) < " + bagCapStr + ") {\n"
              "                    func_0019B63C((u16)D_80219F00.selected_id, remaining);\n"
              "                    for (index = 0; index < 10 && (u8)remaining != 0;\n"
              "                         index++) {\n"
              "                        u8 *slot = &g_squad_records[D_801F3658].items[index];\n"
              "                        if (*slot == 0) {\n"
              "                            *slot = D_80219F08;\n"
              "                            remaining--;\n"
              "                        }\n"
              "                    }\n"
              "                }"}});
    }

    if (options.bagCapacity > 40) {
        const int cap = std::clamp(options.bagCapacity, 40, 254);
        const QByteArray capStr = QByteArray::number(cap);
        const QByteArray capLastStr = QByteArray::number(cap - 1);
        const QByteArray capBytesStr = QByteArray::number(cap * 4);
        manifest.gameRules["consumableBagCapacity"] = cap;

        addRuleTransform(
            composer, "builtin:bag_cap:find_item",
            "src/engine/inventory_and_roster.c", "inventory_find_item_index",
            {{"for (; count < 0x28; count++, record++) {",
              "for (; count < " + capStr + "; count++, record++) {"}});
        addRuleTransform(
            composer, "builtin:bag_cap:recount",
            "src/engine/inventory_and_roster.c", "inventory_recount_equipped",
            {{"for (row = 39; row >= 0; row--)",
              "for (row = " + capLastStr + "; row >= 0; row--)"},
             {"index = find_entry((InventoryEntry *)items, item, 40);",
              "index = find_entry((InventoryEntry *)items, item, " + capStr + ");"}});
        addRuleTransform(
            composer, "builtin:bag_cap:story_avail",
            "src/engine/story_event_dispatch_and_army_actions.c",
            "inventory_get_available_item_count",
            {{"if (slot < 40) {", "if (slot < " + capStr + ") {"}});
        addRuleTransform(
            composer, "builtin:bag_cap:story_total",
            "src/engine/story_event_dispatch_and_army_actions.c",
            "inventory_get_item_total_count",
            {{"if (slot < 40) {", "if (slot < " + capStr + ") {"}});
        addRuleTransform(
            composer, "builtin:bag_cap:preset_clear",
            "src/overlays/descriptor_17/campaign_menu_army_presets.c",
            "campaign_menu_reset_army_and_campaign_data",
            {{"bzero(g_item_inventory, 0xa0);",
              "bzero(g_item_inventory, " + capBytesStr + ");"}});
        addRuleTransform(
            composer, "builtin:bag_cap:army_ctrl",
            "src/ui/dma_00087200/army_org_menu_controller.c", "army_org_update_menu",
            {{"for (inventoryIndex = 0; inventoryIndex < 40; inventoryIndex++) {",
              "for (inventoryIndex = 0; inventoryIndex < " + capStr + "; inventoryIndex++) {"}});
        addRuleTransform(
            composer, "builtin:bag_cap:army_pack_list",
            "src/ui/dma_00087200/army_org_lists_and_squad_properties.c",
            "army_org_build_squad_pack_item_list",
            {{"for (slot = 0; slot < 0x28; slot++) {",
              "for (slot = 0; slot < " + capStr + "; slot++) {"}});
        addRuleTransform(
            composer, "builtin:bag_cap:army_filtered_list",
            "src/ui/dma_00087200/army_org_lists_and_squad_properties.c",
            "army_org_build_filtered_inventory_list",
            {{"    if (item_mode) {\n        capacity = 40;\n    }",
              "    if (item_mode) {\n        capacity = " + capStr + ";\n    }"}});
        addRuleTransform(
            composer, "builtin:bag_cap:army_occupied_count",
            "src/ui/dma_00087200/army_org_lists_and_squad_properties.c",
            "army_org_count_occupied_item_inventory_slots",
            {{"for (slot = 0; slot < 0x28; slot++) {",
              "for (slot = 0; slot < " + capStr + "; slot++) {"}});
        addRuleTransform(
            composer, "builtin:bag_cap:unit_cleanup",
            "src/overlays/descriptor_07/map_unit_lifecycle.c",
            "map_unit_defeat_and_cleanup",
            {{"end = inventory + 160;",
              "end = inventory + " + capBytesStr + ";"}});
        addRuleTransform(
            composer, "builtin:bag_cap:stage_setup_clear",
            "src/overlays/scenario/loader_00195410/scenario_stage_setup.c",
            "func_001960A8",
            {{"bzero((void *)((u32)g_item_inventory), 0xA0);",
              "bzero((void *)((u32)g_item_inventory), " + capBytesStr + ");"}});
        addRuleTransform(
            composer, "builtin:bag_cap:start_menu_clear",
            "src/overlays/descriptor_15/campaign_start_menu_and_scene_resources.c",
            "func_001D207C",
            {{"bzero(g_item_inventory, 0xA0);",
              "bzero(g_item_inventory, " + capBytesStr + ");"}});
        addRuleTransform(
            composer, "builtin:bag_cap:stage_grant",
            "src/overlays/descriptor_07/stage_unit_and_site_services.c",
            "func_00130E60",
            {{"        for (index = 0; index < 40; index++) {\n"
              "            if (g_item_inventory[index].item == item) {",
              "        for (index = 0; index < " + capStr + "; index++) {\n"
              "            if (g_item_inventory[index].item == item) {"},
             {"        if (index != 40) {\n            return;\n        }",
              "        if (index != " + capStr + ") {\n            return;\n        }"},
             {"        for (index = 0; index < 40; index++) {\n"
              "            if (g_item_inventory[index].item == 0) {",
              "        for (index = 0; index < " + capStr + "; index++) {\n"
              "            if (g_item_inventory[index].item == 0) {"},
             {"        if (index == 40) {\n            func_00023940(D_801EE8C8, item);\n        }",
              "        if (index == " + capStr + ") {\n            func_00023940(D_801EE8C8, item);\n        }"}});
        addRuleTransform(
            composer, "builtin:bag_cap:shop_add",
            "src/lib/shop_add_purchased_stock.c", "func_0019B4C4",
            {{"for (index = 0; index < 40; index++) {",
              "for (index = 0; index < " + capStr + "; index++) {"}});
        addRuleTransform(
            composer, "builtin:bag_cap:shop_reserve",
            "src/lib/shop_reserve_squad_pack_items.c", "func_0019B63C",
            {{"for (index = 0; index < 40; index++) {",
              "for (index = 0; index < " + capStr + "; index++) {"}});
        addRuleTransform(
            composer, "builtin:bag_cap:map_pickup",
            "src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c",
            "scenario_grant_map_pickup_and_start_camera",
            {{"for (i = 0; i < 40; i++) {",
              "for (i = 0; i < " + capStr + "; i++) {"}});
        // Wave 3B: lift hardcoded retail 40-slot bag bounds introduced by Layer-0 bugfixes 1.22 & 5.10.
        if (tools.bugfixes().isEnabled("squad_pack_compaction_duplication")) {
            addRuleTransform(
                composer, "builtin:bag_cap:bf122_pack_compaction",
                "src/ui/dma_00087200/army_org_lists_and_squad_properties.c",
                "army_org_update_squad_item_capacity",
                {{"if (stock < 40 && g_item_inventory[stock].field02 != 0) {",
                  "if (stock < " + capStr + " && g_item_inventory[stock].field02 != 0) {"}});
        }
        if (tools.bugfixes().isEnabled("defensive_bounds_and_type_guards")) {
            addRuleTransform(
                composer, "builtin:bag_cap:bf510_excess_trim",
                "src/overlays/descriptor_07/stage_map_requests_and_battle_clashes.c",
                "func_001191CC",
                {{"if (index < 40 && D_80193AC2[index * 4] != 0) {",
                  "if (index < " + capStr + " && D_80193AC2[index * 4] != 0) {"}});
        }
    }

    // Wave 3A/3B: Relocated & expanded g_equipment_inventory (279..510 slots) + 0x1FF OOB guards.
    {
        const int eqCap = std::clamp(options.equipmentInventoryCapacity, 278, 510);
        const auto &bf = tools.bugfixes();
        const bool bf112 = bf.isEnabled("story_promotion_equipment_stock_fix");
        const bool bf115 = bf.isEnabled("army_org_formation_class_panel_oob_reads");
        const bool bf410 = bf.isEnabled("army_org_and_shop_display_polish");
        const bool bf510 = bf.isEnabled("defensive_bounds_and_type_guards");
        const bool guardEquipOob = options.relocateItems || eqCap > 278 || bf510;
        const QByteArray eqCapStr = QByteArray::number(eqCap);
        const QByteArray eqBytesStr = QByteArray::number(eqCap * 4);

        if (eqCap > 278) {
            QByteArray hdr = readBuildFile(
                ":/game/accepted/library/include/game/character_equipment_preview.h");
            hdr.replace("#define EQUIPMENT_INVENTORY_CAPACITY    0x116",
                        "#define EQUIPMENT_INVENTORY_CAPACITY    " + eqCapStr);
            hdr.replace("#define EQUIPMENT_INVENTORY_CHECK_LIMIT 0x117",
                        "#define EQUIPMENT_INVENTORY_CHECK_LIMIT " + eqCapStr);
            headerOverrides["include/game/character_equipment_preview.h"] = std::move(hdr);
        }

        if (guardEquipOob) {
            // Carbon Pro Extra #1: func_000bf88c marks class equipment set unpurchasable when needed
            // distinct new equipment slots (slot == 0x1FF) exceed free empty inventory slots.
            addRuleTransform(
                composer, "builtin:equip_inv_cap:set_free_slots_check",
                "src/ui/dma_00087200/army_org_class_change_and_selection_rules.c",
                "func_000bf88c",
                {{"    s32 index;\n"
                  "    s32 full;\n"
                  "    for (index = 0, full = 0; index < 4; index++) {\n"
                  "        u16 equipment = g_army_org_default_equipment_getters[index](class_id, class_id);\n"
                  "        if (equipment != 0) {\n"
                  "            u16 slot = inventory_find_equipment_index(equipment);\n"
                  "            if (slot != 0x1FF && g_equipment_inventory[slot].total_count >= 99) {\n"
                  "                full = 1;\n"
                  "            }\n"
                  "        }\n"
                  "    }\n"
                  "    return full;",
                  "    s32 index, k, free_slots = 0, needed = 0;\n"
                  "    u16 missing_ids[4];\n"
                  "    for (index = 0; index < 4; index++) {\n"
                  "        u16 equipment = g_army_org_default_equipment_getters[index](class_id, class_id);\n"
                  "        if (equipment != 0) {\n"
                  "            u16 slot = inventory_find_equipment_index(equipment);\n"
                  "            if (slot != 0x1FF) {\n"
                  "                if (slot < " + eqCapStr + " && g_equipment_inventory[slot].total_count >= 99) {\n"
                  "                    return 1;\n"
                  "                }\n"
                  "            } else {\n"
                  "                s32 dup = 0;\n"
                  "                for (k = 0; k < needed; k++) {\n"
                  "                    if (missing_ids[k] == equipment) { dup = 1; break; }\n"
                  "                }\n"
                  "                if (!dup) missing_ids[needed++] = equipment;\n"
                  "            }\n"
                  "        }\n"
                  "    }\n"
                  "    if (needed > 0) {\n"
                  "        for (index = 0; index < " + eqCapStr + "; index++) {\n"
                  "            if (g_equipment_inventory[index].equipment_id == 0) {\n"
                  "                free_slots++;\n"
                  "                if (free_slots >= needed) break;\n"
                  "            }\n"
                  "        }\n"
                  "        if (free_slots < needed) return 1;\n"
                  "    }\n"
                  "    return 0;"}});
            // 1-2. inventory_and_roster.c: guard 0x1FF misses in inventory_recount_equipped & character_delete_record.
            addRuleTransform(
                composer, "builtin:equip_inv_cap:recount_guard",
                "src/engine/inventory_and_roster.c", "inventory_recount_equipped",
                {{"equipment[index].equipped_count = g_equipment_inventory[index].equipped_count + 1;",
                  "if (index < EQUIPMENT_INVENTORY_CAPACITY) equipment[index].equipped_count = g_equipment_inventory[index].equipped_count + 1;",
                  true}});
            addRuleTransform(
                composer, "builtin:equip_inv_cap:delete_char_guard",
                "src/engine/inventory_and_roster.c", "character_delete_record",
                {{"            if (equipment_id != 0) {\n"
                  "                inventory_index = find_entry(inventory, equipment_id, EQUIPMENT_INVENTORY_CAPACITY);\n"
                  "                inventory[inventory_index].equipped_count =\n"
                  "                    g_equipment_inventory[inventory_index].equipped_count - 1;\n"
                  "            }",
                  "            if (equipment_id != 0) {\n"
                  "                inventory_index = find_entry(inventory, equipment_id, EQUIPMENT_INVENTORY_CAPACITY);\n"
                  "                if (inventory_index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                  "                    inventory[inventory_index].equipped_count =\n"
                  "                        g_equipment_inventory[inventory_index].equipped_count - 1;\n"
                  "                }\n"
                  "            }"},
                 {"                if (equipment_get_rank(equipment_id) == 0) {\n"
                  "                    inventory[inventory_index].total_count =\n"
                  "                        g_equipment_inventory[inventory_index].total_count - 1;\n"
                  "                }\n"
                  "                inventory[inventory_index].equipped_count =\n"
                  "                    g_equipment_inventory[inventory_index].equipped_count - 1;\n"
                  "                if (g_equipment_inventory[inventory_index].total_count == 0) {\n"
                  "                    g_equipment_inventory[inventory_index].equipment_id = 0;\n"
                  "                }",
                  "                if (inventory_index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                  "                    if (equipment_get_rank(equipment_id) == 0) {\n"
                  "                        inventory[inventory_index].total_count =\n"
                  "                            g_equipment_inventory[inventory_index].total_count - 1;\n"
                  "                    }\n"
                  "                    inventory[inventory_index].equipped_count =\n"
                  "                        g_equipment_inventory[inventory_index].equipped_count - 1;\n"
                  "                    if (g_equipment_inventory[inventory_index].total_count == 0) {\n"
                  "                        g_equipment_inventory[inventory_index].equipment_id = 0;\n"
                  "                    }\n"
                  "                }"}});

            // 3. story_event_dispatch_and_army_actions.c: guard remove_equipped & change_default (BF 1.12 already guards both).
            if (!bf112) {
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:story_default_guard",
                    "src/engine/story_event_dispatch_and_army_actions.c", {},
                    {{"static inline void remove_equipped(u16 item)\n"
                      "{\n"
                      "    g_equipment_inventory[(u16)inventory_find_equipment_index(item)].equipped_count--;\n"
                      "}",
                      "static inline void remove_equipped(u16 item)\n"
                      "{\n"
                      "    u16 lc_i = (u16)inventory_find_equipment_index(item);\n"
                      "    if (lc_i < EQUIPMENT_INVENTORY_CAPACITY)\n"
                      "        g_equipment_inventory[lc_i].equipped_count--;\n"
                      "}"},
                     {"    entry = &g_equipment_inventory[index];\n"
                      "    /*\n"
                      "     * A stack already at 99 still gains an assignment, so available stock may\n"
                      "     * decrease.\n"
                      "     */\n"
                      "    if (entry->total_count < 99) ++entry->total_count;\n"
                      "    ++entry->equipped_count;",
                      "    if (index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                      "        entry = &g_equipment_inventory[index];\n"
                      "        if (entry->total_count < 99) ++entry->total_count;\n"
                      "        ++entry->equipped_count;\n"
                      "    }"}});
            }

            // 4. campaign_class_default_equipment.c: guard 0x1FF and lift 0x116.
            {
                QVector<ShiftableAnchoredEdit> edits{
                    {"static inline void remove_equipped(u16 item)\n"
                     "{\n"
                     "    g_equipment_inventory[(u16)inventory_find_equipment_index(item)].equipped_count--;\n"
                     "}",
                     "static inline void remove_equipped(u16 item)\n"
                     "{\n"
                     "    u16 lc_i = (u16)inventory_find_equipment_index(item);\n"
                     "    if (lc_i < EQUIPMENT_INVENTORY_CAPACITY)\n"
                     "        g_equipment_inventory[lc_i].equipped_count--;\n"
                     "}"},
                    {"    entry = &g_equipment_inventory[index];\n"
                     "    /* Even at the stack limit of 99 the next assignment still increments equipped_count. */\n"
                     "    if (entry->total_count < 99) {\n"
                     "        ++entry->total_count;\n"
                     "    }\n"
                     "    ++entry->equipped_count;",
                     "    if (index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                     "        entry = &g_equipment_inventory[index];\n"
                     "        if (entry->total_count < 99) {\n"
                     "            ++entry->total_count;\n"
                     "        }\n"
                     "        ++entry->equipped_count;\n"
                     "    }"}};
                if (eqCap > 278) {
                    edits.append(ShiftableAnchoredEdit{"for (slot = 0; slot < 0x116; ++slot) {",
                                                       "for (slot = 0; slot < " + eqCapStr + "; ++slot) {"});
                }
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:campaign_default_guard",
                    "src/lib/loader_00079730/campaign_class_default_equipment.c", {},
                    std::move(edits));
            }

            // 5. inventory_add_and_equip_equipment.c: guard full-table index == capacity.
            addRuleTransform(
                composer, "builtin:equip_inv_cap:add_and_equip_guard",
                "src/overlays/descriptor_07/inventory_add_and_equip_equipment.c",
                "inventory_add_and_equip_equipment",
                {{"        if (g_equipment_inventory[index].total_count >= EQUIPMENT_INVENTORY_STACK_LIMIT) {\n"
                  "            g_equipment_inventory[index].total_count = EQUIPMENT_INVENTORY_MAX_STACK;\n"
                  "        }\n"
                  "        if (g_equipment_inventory[index].equipped_count >= EQUIPMENT_INVENTORY_STACK_LIMIT) {\n"
                  "            g_equipment_inventory[index].equipped_count = EQUIPMENT_INVENTORY_MAX_STACK;\n"
                  "        }",
                  "        if (index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                  "            if (g_equipment_inventory[index].total_count >= EQUIPMENT_INVENTORY_STACK_LIMIT) {\n"
                  "                g_equipment_inventory[index].total_count = EQUIPMENT_INVENTORY_MAX_STACK;\n"
                  "            }\n"
                  "            if (g_equipment_inventory[index].equipped_count >= EQUIPMENT_INVENTORY_STACK_LIMIT) {\n"
                  "                g_equipment_inventory[index].equipped_count = EQUIPMENT_INVENTORY_MAX_STACK;\n"
                  "            }\n"
                  "        }"}});

            // 6. campaign_menu_army_presets.c: guard 0x1FF slot write (+ lift 0x458 / 0x116 when eqCap > 278).
            {
                QVector<ShiftableAnchoredEdit> presetEdits{
                    {"            /* There is no second check for 0x1FF or cap on either byte increment. */\n"
                     "            g_equipment_inventory[slot].equipment_id = id;\n"
                     "            g_equipment_inventory[slot].equipped_count++;\n"
                     "            g_equipment_inventory[slot].total_count++;",
                     "            if (slot < " + eqCapStr + ") {\n"
                     "                g_equipment_inventory[slot].equipment_id = id;\n"
                     "                g_equipment_inventory[slot].equipped_count++;\n"
                     "                g_equipment_inventory[slot].total_count++;\n"
                     "            }"}};
                if (eqCap > 278) {
                    presetEdits.append(ShiftableAnchoredEdit{"for (i = 0; i < 0x116; i++) {",
                                                             "for (i = 0; i < " + eqCapStr + "; i++) {"});
                }
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:preset_guard",
                    "src/overlays/descriptor_17/campaign_menu_army_presets.c", {},
                    std::move(presetEdits));
                if (eqCap > 278) {
                    addRuleTransform(
                        composer, "builtin:equip_inv_cap:preset_clear",
                        "src/overlays/descriptor_17/campaign_menu_army_presets.c",
                        "campaign_menu_reset_army_and_campaign_data",
                        {{"bzero(g_equipment_inventory, 0x458);",
                          "bzero(g_equipment_inventory, " + eqBytesStr + ");"}});
                }
            }

            // 7. scenario_item_use_and_map_rewards.c: guard full-table index & lift 278.
            {
                QVector<ShiftableAnchoredEdit> pickupEdits{
                    {"if (g_equipment_inventory[i].field03 >= 100) g_equipment_inventory[i].field03 = 99;",
                     "if (i < " + eqCapStr + " && g_equipment_inventory[i].field03 >= 100) g_equipment_inventory[i].field03 = 99;"}};
                if (eqCap > 278) {
                    pickupEdits.append(ShiftableAnchoredEdit{"for (i = 0; i < 278; i++) {",
                                                             "for (i = 0; i < " + eqCapStr + "; i++) {"});
                }
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:map_pickup_equip",
                    "src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c",
                    "scenario_grant_map_pickup_and_start_camera",
                    std::move(pickupEdits));
            }

            // 8. scenario_end_results_and_transformations.c: guard unequip_item (+ lift BF 5.10 0x116).
            addRuleTransform(
                composer, "builtin:equip_inv_cap:scenario_end_unequip",
                "src/overlays/scenario/loader_001b2670/scenario_end_results_and_transformations.c", {},
                {{"        u16 index = inventory_find_equipment_index(item_id);\n"
                  "        g_equipment_inventory[index].equipped_count--;\n"
                  "        if (!equipment_get_rank(item_id))\n"
                  "            g_equipment_inventory[index].total_count--;",
                  "        u16 index = inventory_find_equipment_index(item_id);\n"
                  "        if (index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                  "            g_equipment_inventory[index].equipped_count--;\n"
                  "            if (!equipment_get_rank(item_id))\n"
                  "                g_equipment_inventory[index].total_count--;\n"
                  "        }"}});
            if (eqCap > 278 && bf510) {
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:bf510_angel_knight",
                    "src/overlays/scenario/loader_001b2670/scenario_end_results_and_transformations.c",
                    "scenario_end_has_spare_angel_knight_equipment",
                    {{"if (inventory_index >= 0x116 ||",
                      "if (inventory_index >= " + eqCapStr + " ||"}});
            }

            // 9. army_org_class_change_and_selection_rules.c: guard 0x1FF (when !bf115) & lift 0x116.
            if (!bf115) {
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:class_avail_guard",
                    "src/ui/dma_00087200/army_org_class_change_and_selection_rules.c",
                    "army_org_count_class_change_availability",
                    {{"            u8 inventory_index = inventory_find_equipment_index(item);\n"
                      "            /* The difference is stored unsigned. Equipped counts above total would wrap. */\n"
                      "            u32 count = g_equipment_inventory[inventory_index].total_count\n"
                      "                      - g_equipment_inventory[inventory_index].equipped_count;",
                      "            u16 inventory_index = (u16)inventory_find_equipment_index(item);\n"
                      "            u32 count = (inventory_index < EQUIPMENT_INVENTORY_CAPACITY &&\n"
                      "                g_equipment_inventory[inventory_index].total_count >\n"
                      "                g_equipment_inventory[inventory_index].equipped_count)\n"
                      "                ? (u32)(g_equipment_inventory[inventory_index].total_count -\n"
                      "                        g_equipment_inventory[inventory_index].equipped_count)\n"
                      "                : 0U;"}});
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:set_limit_guard",
                    "src/ui/dma_00087200/army_org_class_change_and_selection_rules.c",
                    "army_org_get_class_equipment_set_purchase_limit",
                    {{"            room = EQUIPMENT_INVENTORY_MAX_STACK -\n"
                      "                stock[(u16)inventory_find_equipment_index(equipment)].total_count;",
                      "            {\n"
                      "                u16 lc_i = (u16)inventory_find_equipment_index(equipment);\n"
                      "                room = EQUIPMENT_INVENTORY_MAX_STACK -\n"
                      "                    (lc_i < EQUIPMENT_INVENTORY_CAPACITY ? stock[lc_i].total_count : 0);\n"
                      "            }"}});
            }
            if (eqCap > 278) {
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:find_empty_slot",
                    "src/ui/dma_00087200/army_org_class_change_and_selection_rules.c",
                    "army_org_find_empty_equipment_inventory_slot",
                    {{"} while (count < 0x116);",
                      "} while (count < " + eqCapStr + ");"}});
            }

            // 10. army_org_member_rename_and_equipment.c: guard 0x1FF on outgoing override release.
            addRuleTransform(
                composer, "builtin:equip_inv_cap:rename_equip_guard",
                "src/ui/dma_00087200/army_org_member_rename_and_equipment.c", {},
                {{"                if (default_item != current_item) {\n"
                  "                    g_equipment_inventory[index].equipped_count--;\n"
                  "                }",
                  "                if (default_item != current_item && index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                  "                    g_equipment_inventory[index].equipped_count--;\n"
                  "                }"}});

            // 11. army_org_roster_and_equipment.c: guard 0x1FF on both unequip decrements.
            addRuleTransform(
                composer, "builtin:equip_inv_cap:roster_equip_guard",
                "src/ui/dma_00087200/army_org_roster_and_equipment.c", {},
                {{"        if (id != 0) {\n"
                  "            g_equipment_inventory[(u16)inventory_find_equipment_index(id)].equipped_count--;\n"
                  "        }",
                  "        if (id != 0) {\n"
                  "            u16 lc_i = (u16)inventory_find_equipment_index(id);\n"
                  "            if (lc_i < EQUIPMENT_INVENTORY_CAPACITY)\n"
                  "                g_equipment_inventory[lc_i].equipped_count--;\n"
                  "        }"},
                 {"                        g_equipment_inventory[(u16)inventory_find_equipment_index(selected)].equipped_count--;",
                  "                        {\n"
                  "                            u16 lc_i = (u16)inventory_find_equipment_index(selected);\n"
                  "                            if (lc_i < EQUIPMENT_INVENTORY_CAPACITY)\n"
                  "                                g_equipment_inventory[lc_i].equipped_count--;\n"
                  "                        }"}});

            // 12. army_org_update_class_change_menu.c: guard 0x1FF and full-table slot allocation.
            addRuleTransform(
                composer, "builtin:equip_inv_cap:class_change_menu_guard",
                "src/lib/army_org_update_class_change_menu.c", {},
                {{"                if (item) {\n"
                  "                    inventory_index = inventory_find_equipment_index(item);\n"
                  "                    g_equipment_inventory[inventory_index].equipped_count--;\n"
                  "                }",
                  "                if (item) {\n"
                  "                    inventory_index = inventory_find_equipment_index(item);\n"
                  "                    if (inventory_index < EQUIPMENT_INVENTORY_CAPACITY)\n"
                  "                        g_equipment_inventory[inventory_index].equipped_count--;\n"
                  "                }",
                  true},
                 {"                    if (inventory_index == EQUIPMENT_INVENTORY_NOT_FOUND) {\n"
                  "                        inventory_index = army_org_find_empty_equipment_inventory_slot();\n"
                  "                        entry = &g_equipment_inventory[inventory_index];\n"
                  "                        entry->equipment_id = item;\n"
                  "                        entry->equipped_count = 0;\n"
                  "                        entry->total_count = 0;\n"
                  "                    }\n"
                  "                    entry = &g_equipment_inventory[inventory_index];\n"
                  "                    if (entry->equipped_count < entry->total_count) {\n"
                  "                        entry->equipped_count++;\n"
                  "                    } else {\n"
                  "                        entry->equipped_count++;\n"
                  "                        entry->total_count++;\n"
                  "                    }",
                  "                    if (inventory_index == EQUIPMENT_INVENTORY_NOT_FOUND) {\n"
                  "                        inventory_index = army_org_find_empty_equipment_inventory_slot();\n"
                  "                        if (inventory_index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                  "                            entry = &g_equipment_inventory[inventory_index];\n"
                  "                            entry->equipment_id = item;\n"
                  "                            entry->equipped_count = 0;\n"
                  "                            entry->total_count = 0;\n"
                  "                        }\n"
                  "                    }\n"
                  "                    if (inventory_index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                  "                        entry = &g_equipment_inventory[inventory_index];\n"
                  "                        if (entry->equipped_count < entry->total_count) {\n"
                  "                            entry->equipped_count++;\n"
                  "                        } else {\n"
                  "                            entry->equipped_count++;\n"
                  "                            entry->total_count++;\n"
                  "                        }\n"
                  "                    }"}});

            // 13. army_org_buy_class_equipment_sets.c: guard full-table slot allocation.
            addRuleTransform(
                composer, "builtin:equip_inv_cap:buy_sets_guard",
                "src/lib/army_org_buy_class_equipment_sets.c", {},
                {{"                        if (index == missing) {\n"
                  "                            index = army_org_find_empty_equipment_inventory_slot();\n"
                  "                            entry = inventory_entry(inventory, index);\n"
                  "                            entry->equipment_id = item;\n"
                  "                            entry->equipped_count = 0;\n"
                  "                            entry->total_count = 0;\n"
                  "                        }\n"
                  "                        entry = inventory_entry(inventory, index);\n"
                  "                        entry->total_count += amount;",
                  "                        if (index == missing) {\n"
                  "                            index = army_org_find_empty_equipment_inventory_slot();\n"
                  "                            if (index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                  "                                entry = inventory_entry(inventory, index);\n"
                  "                                entry->equipment_id = item;\n"
                  "                                entry->equipped_count = 0;\n"
                  "                                entry->total_count = 0;\n"
                  "                            }\n"
                  "                        }\n"
                  "                        if (index < EQUIPMENT_INVENTORY_CAPACITY) {\n"
                  "                            entry = inventory_entry(inventory, index);\n"
                  "                            entry->total_count += amount;\n"
                  "                        }"}});
        }

        if (eqCap > 278) {
            // 14-16. Lift bzero(g_equipment_inventory, 0x458) across campaign init, start menu, and stage setup.
            addRuleTransform(
                composer, "builtin:equip_inv_cap:init_defaults_clear",
                "src/lib/campaign_initialize_army_defaults.c", "func_0005ac70",
                {{"bzero(g_equipment_inventory, 0x458);",
                  "bzero(g_equipment_inventory, " + eqBytesStr + ");"}});
            addRuleTransform(
                composer, "builtin:equip_inv_cap:start_menu_clear",
                "src/overlays/descriptor_15/campaign_start_menu_and_scene_resources.c",
                "func_001D207C",
                {{"bzero(g_equipment_inventory, 0x458);",
                  "bzero(g_equipment_inventory, " + eqBytesStr + ");"}});
            addRuleTransform(
                composer, "builtin:equip_inv_cap:stage_setup_clear",
                "src/overlays/scenario/loader_00195410/scenario_stage_setup.c",
                "func_001960A8",
                {{"bzero((void *)((u32)g_equipment_inventory), 0x458);",
                  "bzero((void *)((u32)g_equipment_inventory), " + eqBytesStr + ");"}});

            // 17-20. Lift hardcoded 0x116 / 278 / 0x117 limits in template creation, stage grant, shop add, battle recruitment & transfer.
            addRuleTransform(
                composer, "builtin:equip_inv_cap:template_member",
                "src/lib/army_create_template_member.c", {},
                {{"0x116", eqCapStr, true}});
            addRuleTransform(
                composer, "builtin:equip_inv_cap:stage_grant",
                "src/overlays/descriptor_07/stage_unit_and_site_services.c",
                "func_00130E60",
                {{"0x116", eqCapStr, true}});
            addRuleTransform(
                composer, "builtin:equip_inv_cap:shop_add",
                "src/lib/shop_add_purchased_stock.c", "func_0019B4C4",
                {{"for (index = 0; index < 278; index++) {",
                  "for (index = 0; index < " + eqCapStr + "; index++) {"}});
            addRuleTransform(
                composer, "builtin:equip_inv_cap:battle_recruit",
                "src/battle/loader_00213b10/battle_phases_menu_and_recruitment.c", {},
                {{"INVENTORY_CAPACITY = 0x116,",
                  "INVENTORY_CAPACITY = " + eqCapStr + ","},
                 {"if (s >= 0x117) {",
                  "if (s >= " + eqCapStr + ") {"}});
            addRuleTransform(
                composer, "builtin:equip_inv_cap:scenario_transfer",
                "src/lib/scenario_transfer_squad_by_class_to_player.c", {},
                {{"INVENTORY_CAPACITY = 0x116,",
                  "INVENTORY_CAPACITY = " + eqCapStr + ","}});

            // 21-22b. Recompile TUs referencing EQUIPMENT_INVENTORY_CAPACITY/CHECK_LIMIT from header override.
            addUnitAppendix(
                composer, "builtin:equip_inv_cap:battle_targets_recompile",
                "src/battle/loader_0022a280/battle_action_targets_and_effects.c",
                "/* Expanded equipment inventory capacity recompile */");
            addUnitAppendix(
                composer, "builtin:equip_inv_cap:post_battle_promo_recompile",
                "src/lib/battle_find_post_battle_class_change.c",
                "/* Expanded equipment inventory capacity recompile */");
            addUnitAppendix(
                composer, "builtin:equip_inv_cap:army_ctrl_recompile",
                "src/ui/dma_00087200/army_org_menu_controller.c",
                "/* Expanded equipment inventory capacity recompile */");

            // 23. ArmyOrgWorkspace list_entries[255] overflow guard (prevents stomping list_count_1DEC/field_1DED).
            addRuleTransform(
                composer, "builtin:equip_inv_cap:army_filtered_cap",
                "src/ui/dma_00087200/army_org_lists_and_squad_properties.c",
                "army_org_build_filtered_inventory_list",
                {{"        if (include_entry) {\n"
                  "            /* KMC keeps the output cursor and count together in this block. */",
                  "        if (include_entry && count < 254) {\n"
                  "            /* KMC keeps the output cursor and count together in this block. */"}});
            addRuleTransform(
                composer, "builtin:equip_inv_cap:army_matching_cap",
                "src/ui/dma_00087200/army_org_lists_and_squad_properties.c",
                "army_org_build_matching_equipment_list",
                {{"equipment_get_category(g_equipment_inventory[slot].equipment_id) == category) {",
                  "equipment_get_category(g_equipment_inventory[slot].equipment_id) == category && count < 254) {"}});

            // 24. Widen u8 previous_index / previous_row in Army Org inventory menus (BF 4.10 already widens these).
            if (!bf410) {
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:army_unequip_u16",
                    "src/ui/dma_00087200/army_org_menu_input_and_inventory.c",
                    "army_org_update_inventory_unequip_menu",
                    {{"    u8 previous_category, previous_index;",
                      "    u8 previous_category;\n    u16 previous_index;"},
                     {"        previous_index = (u8)ROW_INDEX(menu, SELECTION(menu));",
                      "        previous_index = ROW_INDEX(menu, SELECTION(menu));"}});
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:army_swap_u16",
                    "src/ui/dma_00087200/army_org_menu_input_and_inventory.c",
                    "army_org_update_inventory_swap_menu",
                    {{"    u8 previous_category, previous_index;",
                      "    u8 previous_category;\n    u16 previous_index;"},
                     {"        previous_index = (u8)ROW_INDEX(menu, SELECTION(menu));",
                      "        previous_index = ROW_INDEX(menu, SELECTION(menu));"}});
                addRuleTransform(
                    composer, "builtin:equip_inv_cap:army_sale_u16",
                    "src/ui/dma_00087200/army_org_menu_input_and_inventory.c",
                    "army_org_update_inventory_sale_menu",
                    {{"    u8 category, previous_row;",
                      "    u8 category;\n    u16 previous_row;"}});
            }
        }
        if (options.relocateItems) {
            // CRIT-C2: Relocated equipment sort-name resource (0x1DC7AAC) + direct string comparator
            // in army_org_sort_inventory_entries (exact second - first sign, supports all 510 items).
            addRuleTransform(
                composer, "builtin:items:sort_names_decl",
                "src/ui/dma_00087200/army_org_menu_input_and_inventory.c", {},
                {{"#include \"common/bcopy.h\"",
                  "extern unsigned char lc_equipment_sort_names_key[];\n#include \"common/bcopy.h\""}});
            addRuleTransform(
                composer, "builtin:items:sort_names_key",
                "src/ui/dma_00087200/army_org_menu_input_and_inventory.c",
                "army_org_update_inventory_sort_menu",
                {{"allocation->resources[0] = resource_load_decompressed(0x1DC7AAC);",
                  "allocation->resources[0] = resource_load_decompressed((u32)lc_equipment_sort_names_key);"}});
            addRuleTransform(
                composer, "builtin:items:sort_cmp_helper",
                "src/ui/dma_00087200/army_org_menu_sort_and_preview.c", {},
                {{"void army_org_sort_inventory_entries(void)",
                  "static s32 lc_compare_equip_names(u16 second_id, u16 first_id)\n"
                  "{\n"
                  "    const u8 *a = (const u8 *)equipment_get_name((s32)second_id);\n"
                  "    const u8 *b = (const u8 *)equipment_get_name((s32)first_id);\n"
                  "    if (a && b) {\n"
                  "        for (;;) {\n"
                  "            u8 ca, cb;\n"
                  "            while (*a && *a < 0x20U) a++;\n"
                  "            while (*b && *b < 0x20U) b++;\n"
                  "            ca = *a; cb = *b;\n"
                  "            if (ca >= 'a' && ca <= 'z') ca = (u8)(ca - 32);\n"
                  "            if (cb >= 'a' && cb <= 'z') cb = (u8)(cb - 32);\n"
                  "            if (ca != cb) return (s32)ca - (s32)cb;\n"
                  "            if (!ca) break;\n"
                  "            a++; b++;\n"
                  "        }\n"
                  "    }\n"
                  "    return (s32)second_id - (s32)first_id;\n"
                  "}\n"
                  "void army_org_sort_inventory_entries(void)"}});
            addRuleTransform(
                composer, "builtin:items:sort_cmp_key5",
                "src/ui/dma_00087200/army_org_menu_sort_and_preview.c",
                "army_org_sort_inventory_entries",
                {{"                        comparison = MENU_ASSETS->sort_names->equipment[second_id].key -\n"
                  "                                     MENU_ASSETS->sort_names->equipment[first_id].key;",
                  "                        comparison = lc_compare_equip_names(second_id, first_id);"}});
            // HIGH-C6: Widen u8 equipment[4] -> u16 equipment[4] in Class Demo so IDs >= 256 aren't truncated.
            addRuleTransform(
                composer, "builtin:items:class_demo_u16_equip",
                "src/lib/loader_0023b220/class_demo_attack_sequence.c", "func_0023BFE4",
                {{"    u8 equipment[4];", "    u16 equipment[4];"}});
        }
    }

    // When both Shops and relocated consumables / expanded bag are active, bring the 3 shop C
    // owners that read D_8018E6D2 / D_80193AC2 into ShiftableComposer so Wave A composes them
    // natively instead of colliding with Wave C shop owner patches.
    if (options.relocateShops && (options.relocateConsumables || options.bagCapacity > 40)) {
        addUnitAppendix(composer, "builtin:shops:consumable_compose_purchase",
                        "src/lib/shop_update_purchase_menu.c",
                        "/* Shiftable shop composition for relocated consumables/bag */");
        addUnitAppendix(composer, "builtin:shops:consumable_compose_stock",
                        "src/lib/shop_draw_stock_list.c",
                        "/* Shiftable shop stock-list composition for relocated consumables */");
        addUnitAppendix(composer, "builtin:shops:consumable_compose_totals",
                        "src/lib/shop_draw_purchase_totals.c",
                        "/* Shiftable shop totals composition for relocated consumables/bag */");
    }

    // 13. Wave A Ground-Projected Cursor Boundaries (0 B permanent RAM, zero Wave C ROM hooks).
    if (!options.cursorBoundaryKeys.isEmpty()) {
        QByteArray keyMask(256, 0);
        for (const int key : options.cursorBoundaryKeys) {
            if (key <= 0 || key >= MissionTables::keyCount || key == 39)
                throw Error("Invalid edited battlefield cursor key");
            keyMask[key] = 1;
        }
        manifest.cursorBoundaryKeys = options.cursorBoundaryKeys;
        const QString cursorUnit = "src/overlays/descriptor_07/stage_map_cursor_and_camera_controls.c";
        addRuleTransform(
            composer, "builtin:cursor_boundary:decls", cursorUnit, {},
            {{"void func_000f6b10(void *, float *, float *, float *);",
              "void func_000f6b10(void *, float *, float *, float *);\n"
              "int lc_cursor_ground(int selector, void *camera, float x, float y, float *point);\n"
              "void lc_cursor_plane_checked(CamF63 *camera, float x, float y, float *point);"}});
        addRuleTransform(
            composer, "builtin:cursor_boundary:input_plane", cursorUnit,
            "stage_map_update_cursor_input",
            {{"    if (!use_map) {\n"
              "        func_000f7b70(D_8018F58C, next_x, next_y, point);",
              "    if (!use_map) {\n"
              "        lc_cursor_plane_checked(D_8018F58C, next_x, next_y, point);"}});
        addRuleTransform(
            composer, "builtin:cursor_boundary:pan_plane", cursorUnit,
            "stage_map_pan_camera_from_cursor",
            {{"        if (!use_map) {\n"
              "            func_000f7b70(D_8018F58C, D_801AB850->x, D_801AB850->y, point);",
              "        if (!use_map) {\n"
              "            lc_cursor_plane_checked(D_8018F58C, D_801AB850->x, D_801AB850->y, point);"}});
        addUnitAppendix(
            composer, "builtin:cursor_boundary:impl", cursorUnit,
            "extern u8 D_800E7AB9;\n"
            "extern float D_801F0DC8[];\n"
            "extern float func_000F315C(int, float, float);\n"
            "static const u8 lc_cursor_boundary_keys[256] = {\n" +
            formatCBytes(keyMask) +
            "\n};\n"
            "int lc_cursor_ground(int selector, void *camera, float x, float y, float *point)\n"
            "{\n"
            "    int result = func_000f7604(selector, camera, x, y, point);\n"
            "    float px = point[0], pz = point[2];\n"
            "    if (!lc_cursor_boundary_keys[D_8018F481]) return result;\n"
            "    if (px < D_801F0DB8) px = D_801F0DB8;\n"
            "    if (px > D_801F0DC0) px = D_801F0DC0;\n"
            "    if (pz < D_801F0DBC) pz = D_801F0DBC;\n"
            "    if (pz > D_801F0DC4) pz = D_801F0DC4;\n"
            "    if (px == point[0] && pz == point[2]) return result;\n"
            "    point[0] = px;\n"
            "    point[2] = pz;\n"
            "    point[1] = func_000F315C(selector, px, pz);\n"
            "    func_000f6b10(camera, point, &D_801AB850->x, &D_801AB850->y);\n"
            "    func_000f7b70((CamF63 *)camera, D_801AB850->x, D_801AB850->y, D_801F0DC8 + 3);\n"
            "    return result;\n"
            "}\n"
            "void lc_cursor_plane_checked(CamF63 *camera, float x, float y, float *point)\n"
            "{\n"
            "    if (lc_cursor_boundary_keys[D_8018F481])\n"
            "        lc_cursor_ground((int)D_800E7AB9, (void *)camera, x, y, point);\n"
            "    else\n"
            "        func_000f7b70(camera, x, y, point);\n"
            "}\n");
        const QString updateUnit = "src/lib/stage_map_update_and_exit.c";
        addRuleTransform(
            composer, "builtin:cursor_boundary:ground_decl", updateUnit, {},
            {{"void func_00105A6C(void);",
              "void func_00105A6C(void);\n"
              "extern int lc_cursor_ground(int selector, void *camera, float x, float y, float *point);"}});
        addRuleTransform(
            composer, "builtin:cursor_boundary:ground_call", updateUnit, "func_00102FA0",
            {{"        func_000f7604(*record_index, D_8018F58C, map_state_b->field_08, map_state_b->field_0C, vector_view);",
              "        lc_cursor_ground(*record_index, D_8018F58C, map_state_b->field_08, map_state_b->field_0C, vector_view);"}});
    }

    // 14. Custom Movement Types (Wave A Shiftable C, zero Wave C binary hooks).
    //     Data tables + policy/save-cache/setup helpers live in compact MovementDataRuntime
    //     (~8 KiB permanent RAM), while all game callers compose directly in Shiftable C.
    if (options.movementActive) {
        manifest.movementTypes = project.movementTypes().json();
        const QByteArray moveCountStr = QByteArray::number(options.movementCount);
        const QByteArray moveRowsStr = QByteArray::number(options.movementRows);

        // 14.1 class_table_queries.c: class_get_movement_type maps raw custom ID to canonical 1..7 kind.
        addRuleTransform(
            composer, "builtin:movement:class_query",
            "src/engine/class_table_queries.c", {},
            {{"#include \"game/resident_names.h\"",
              "#include \"game/resident_names.h\"\n"
              "extern int lc_movement_kind(unsigned int);\n"
              "extern unsigned char lc_movement_raw(int, int);"}});
        addRuleTransform(
            composer, "builtin:movement:class_query_body",
            "src/engine/class_table_queries.c", "class_get_movement_type",
            {{"RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, movement_type);",
              "return lc_movement_kind(lc_movement_raw(primary_class_id, secondary_class_id));"}});

        // 14.2 army_org_lists_and_squad_properties.c: preserve raw custom movement IDs for priority resolution.
        addRuleTransform(
            composer, "builtin:movement:army_org_decl",
            "src/ui/dma_00087200/army_org_lists_and_squad_properties.c", {},
            {{"void bzero(void *dest, s32 bytes);",
              "void bzero(void *dest, s32 bytes);\n"
              "extern unsigned char lc_movement_raw(int, int);"}});
        addRuleTransform(
            composer, "builtin:movement:army_org_body",
            "src/ui/dma_00087200/army_org_lists_and_squad_properties.c",
            "army_org_get_squad_movement_type",
            {{"            result = class_get_movement_type(character->record.primary_class_id,\n"
              "                                   character->record.secondary_class_id);",
              "            result = lc_movement_raw(character->record.primary_class_id,\n"
              "                                   character->record.secondary_class_id);"}});

        // 14.3 save_roster_and_probe_bits.c: rebuild wide movement caches after 3-bit save decode.
        addRuleTransform(
            composer, "builtin:movement:save_decode_decl",
            "src/engine/save_roster_and_probe_bits.c", {},
            {{"static u32 s_padding_80187658[2] = { 0 };",
              "static u32 s_padding_80187658[2] = { 0 };\n"
              "extern void lc_movement_refresh_saved(void);"}});
        addRuleTransform(
            composer, "builtin:movement:save_decode_body",
            "src/engine/save_roster_and_probe_bits.c", "func_00042dc4",
            {{"    inventory_recount_equipped();\n"
              "    legion_adjust_field_0a_for_save(1);\n"
              "    func_00042b2c(&D_80196A28);",
              "    inventory_recount_equipped();\n"
              "    legion_adjust_field_0a_for_save(1);\n"
              "    func_00042b2c(&D_80196A28);\n"
              "    lc_movement_refresh_saved();"}});

        // 14.4 army_progress_and_movement.c: variable-length priority table lookup.
        addRuleTransform(
            composer, "builtin:movement:priority_decl",
            "src/engine/army_progress_and_movement.c", {},
            {{"static const u8 D_80186FBC[8] = { 7, 2, 6, 3, 5, 4, 1, 0 };",
              "static const u8 D_80186FBC[8] = { 7, 2, 6, 3, 5, 4, 1, 0 };\n"
              "extern u8 lc_movement_priority[];"}});
        addRuleTransform(
            composer, "builtin:movement:priority_body",
            "src/engine/army_progress_and_movement.c", "army_resolve_squad_movement_type",
            {{"    for (order_index = 0; order_index < 7; order_index++) {",
              "    for (order_index = 0; order_index < " + moveCountStr + "; order_index++) {"},
             {"            if (value == D_80186FBC[order_index]) {",
              "            if (value == lc_movement_priority[order_index]) {"}});

        // 14.5 stage_map_initialize_and_resume.c: copy extended initial cost table and apply storm lock.
        addRuleTransform(
            composer, "builtin:movement:stage_init_decl",
            "src/lib/stage_map_initialize_and_resume.c", {},
            {{"extern u8 D_801F0BA0, D_801F0BA1, D_801F0BA2, D_801F0BA3;",
              "extern u8 D_801F0BA0, D_801F0BA1, D_801F0BA2, D_801F0BA3;\n"
              "extern void lc_movement_setup(void);"}});
        addRuleTransform(
            composer, "builtin:movement:stage_init_body",
            "src/lib/stage_map_initialize_and_resume.c", "func_00101DDC",
            {{"    bcopy(D_801EB318, D_801F36D8, 0x200);\n"
              "    if (D_8018F481 == 0xD) {\n"
              "        if (func_0005c110(0xE)) {\n"
              "            for (index = 7; index >= 0; --index)\n"
              "                D_801F3706[index][0] = 0xFFFF;\n"
              "        }\n"
              "    } else if (D_8018F481 == 0x11) {\n"
              "        if (func_0005c110(0xF)) {\n"
              "            for (index = 7; index >= 0; --index)\n"
              "                D_801F3706[index][0] = 0xFFFF;\n"
              "        }\n"
              "    }",
              "    lc_movement_setup();"}});

        // 14.6 stage_map_selection_and_event_handlers.c: mid-stage storm tile 0x17 block + mapFlight rule.
        addRuleTransform(
            composer, "builtin:movement:tile17_decl",
            "src/overlays/descriptor_07/stage_map_selection_and_event_handlers.c", {},
            {{"extern void stage_map_clear_all_unit_paths(void);",
              "extern void stage_map_clear_all_unit_paths(void);\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:tile17_body",
            "src/overlays/descriptor_07/stage_map_selection_and_event_handlers.c",
            "stage_map_shift_units_on_tile_0x17",
            {{"        if (unit->unit_kind == 1) {",
              "        if (lc_movement_rule(unit->unit_kind, 1)) {"},
             {"            for (i = 0; i < 8; i++) {\n"
              "                D_801F3706[i].field_00 = 0xFFFF;\n"
              "            }",
              "            for (i = 0; i < " + moveRowsStr + "; i++) {\n"
              "                D_801F3706[i].field_00 = 0xFFFF;\n"
              "            }"}});

        // 14.7 stage_map_dispatch_unit_updates.c: canMove (0) and mapFlight (1) rules.
        addRuleTransform(
            composer, "builtin:movement:dispatch_decl",
            "src/lib/stage_map_dispatch_unit_updates.c", {},
            {{"void os_inval_dcache(void *, s32);",
              "void os_inval_dcache(void *, s32);\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:dispatch_body",
            "src/lib/stage_map_dispatch_unit_updates.c", "func_00105CC0",
            {{"} else if ((unitFlags & 0x02000000) && unit->unit_kind != 7) {",
              "} else if ((unitFlags & 0x02000000) && lc_movement_rule(unit->unit_kind, 0)) {"},
             {"if (unit->squad_index >= 0x1EU && unit->unit_kind == 7) {",
              "if (unit->squad_index >= 0x1EU && !lc_movement_rule(unit->unit_kind, 0)) {"},
             {"D_801969BA[func_0012E968(unit) * 0xB + 7] != 7) {",
              "lc_movement_rule(D_801969BA[func_0012E968(unit) * 0xB + 7], 0)) {"},
             {"if (spawnUnit->unit_kind == 1) {",
              "if (lc_movement_rule(spawnUnit->unit_kind, 1)) {"}});

        // 14.8 stage_map_squad_routes_and_pursuit.c: terrain curve table + canMove (0) rule.
        addRuleTransform(
            composer, "builtin:movement:routes_decl",
            "src/lib/stage_map_squad_routes_and_pursuit.c", {},
            {{"extern void func_0011B344(RuntimeUnit *owner);",
              "extern void func_0011B344(RuntimeUnit *owner);\n"
              "extern f32 lc_movement_curve[];\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:routes_curve",
            "src/lib/stage_map_squad_routes_and_pursuit.c", "func_00106E48",
            {{"        result = D_801E862C[value];",
              "        result = lc_movement_curve[value];"}});
        addRuleTransform(
            composer, "builtin:movement:routes_immobile",
            "src/lib/stage_map_squad_routes_and_pursuit.c", "func_0010756C",
            {{"                    if (unit->unit_kind == 7)",
              "                    if (!lc_movement_rule(unit->unit_kind, 0))"}});

        // 14.9 eset_unit_orders_and_supplies.c: mapFlight (1) on section 2 node height lookups.
        addRuleTransform(
            composer, "builtin:movement:eset_decl",
            "src/overlays/descriptor_07/eset_unit_orders_and_supplies.c", {},
            {{"static void eset_apply_section2_node(RuntimeUnit *unit, WakeRecord18 *record);",
              "extern int lc_movement_rule(unsigned int, unsigned int);\n"
              "static void eset_apply_section2_node(RuntimeUnit *unit, WakeRecord18 *record);"}});
        addRuleTransform(
            composer, "builtin:movement:eset_flight",
            "src/overlays/descriptor_07/eset_unit_orders_and_supplies.c",
            "eset_apply_section2_node",
            {{"if (((MapUnit *)unit)->unit_kind == 1)",
              "if (lc_movement_rule(((MapUnit *)unit)->unit_kind, 1))", true}});

        // 14.10 squad_supply_end.c: crossRegions (2) rule.
        addRuleTransform(
            composer, "builtin:movement:supply_decl",
            "src/lib/squad_supply_end.c", {},
            {{"#include \"game/unit_record_lookup.h\"",
              "#include \"game/unit_record_lookup.h\"\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:supply_body",
            "src/lib/squad_supply_end.c", "func_0012469C",
            {{"                if (kind == 1)",
              "                if (lc_movement_rule(kind, 2))", true}});

        // 14.11 stage_map_route_search_and_movement.c: mapFlight (1) + custom baseSpeed factor & cap.
        addRuleTransform(
            composer, "builtin:movement:route_step_decl",
            "src/lib/stage_map_route_search_and_movement.c", {},
            {{"extern void func_00131828(RuntimeUnit *unit);",
              "extern void func_00131828(RuntimeUnit *unit);\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);\n"
              "extern float lc_movement_factor(unsigned int, float, int);"}});
        addRuleTransform(
            composer, "builtin:movement:route_step_body",
            "src/lib/stage_map_route_search_and_movement.c", "func_00125460",
            {{"if (movement->unit_kind == 1)",
              "if (lc_movement_rule(movement->unit_kind, 1))", true},
             {"progress = record->field1C + record->field18 * (35.0f - stepPenalty) / 100.0f;",
              "progress = record->field1C + record->field18 * lc_movement_factor(movement->unit_kind, stepPenalty, 0) / 100.0f;"},
             {"factor = ((step / distance) * (35.0f - stepPenalty)) / 100.0f;",
              "factor = ((step / distance) * lc_movement_factor(movement->unit_kind, stepPenalty, 0)) / 100.0f;\n"
              "            if (factor > 1.0f) factor = 1.0f;"}});

        // 14.12 map_unit_displacement.c: forcedPlain (4) + mapFlight (1) rules.
        addRuleTransform(
            composer, "builtin:movement:displacement_decl",
            "src/overlays/descriptor_07/map_unit_displacement.c", {},
            {{"extern f32 func_0002d3e0(f32, f32);",
              "extern f32 func_0002d3e0(f32, f32);\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"},
             {"    if (type == 1)\n"
              "        return D_801F3758;\n"
              "    if (type == 7)\n"
              "        return D_801F3758;",
              "    if (lc_movement_rule(type, 4))\n"
              "        return D_801F3758;"}});
        addRuleTransform(
            composer, "builtin:movement:displacement_flight",
            "src/overlays/descriptor_07/map_unit_displacement.c",
            "map_unit_step_displacement",
            {{"            if (unit->unit_kind == 1)",
              "            if (lc_movement_rule(unit->unit_kind, 1))"}});

        // 14.13 map_unit_avoidance_and_idle_pursuit.c: avoidance step speed factor & mapFlight height.
        addRuleTransform(
            composer, "builtin:movement:avoidance_decl",
            "src/overlays/descriptor_07/map_unit_avoidance_and_idle_pursuit.c", {},
            {{"extern void func_00106CE0(f32 *angle, f32 *field94, f32 step);",
              "extern void func_00106CE0(f32 *angle, f32 *field94, f32 step);\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);\n"
              "extern float lc_movement_factor(unsigned int, float, int);"}});
        addRuleTransform(
            composer, "builtin:movement:avoidance_speed",
            "src/overlays/descriptor_07/map_unit_avoidance_and_idle_pursuit.c",
            "func_001284C4",
            {{"step_x = sine_x * ((19.0f - query) * numeric_value / (f32)(adjustment + 17));",
              "step_x = sine_x * (lc_movement_factor((u32)unit->unit_kind, query + 16.0f, 0) * numeric_value / (f32)(adjustment + 17));"}});
        addRuleTransform(
            composer, "builtin:movement:avoidance_flight",
            "src/overlays/descriptor_07/map_unit_avoidance_and_idle_pursuit.c",
            "func_001289BC",
            {{"        if (unit_kind == 1) {",
              "        if (lc_movement_rule(unit_kind, 1)) {"}});

        // 14.14 map_unit_legion_movement.c: legion step speed factor & cap (+ Bugfix 2.21 flight rule).
        addRuleTransform(
            composer, "builtin:movement:legion_decl",
            "src/overlays/descriptor_07/map_unit_legion_movement.c", {},
            {{"extern u16 D_801F36D8[];",
              "extern u16 D_801F36D8[];\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);\n"
              "extern float lc_movement_factor(unsigned int, float, int);"}});
        addRuleTransform(
            composer, "builtin:movement:legion_speed",
            "src/overlays/descriptor_07/map_unit_legion_movement.c", "func_0012C788",
            {{"        if (30.0f < amount)\n"
              "            amount = 30.0f;\n"
              "        /*\n"
              "         * The route builder sets field18 to (0.01 / d) * 45 / 3840,\n"
              "         * where d is the XZ distance from the start to the 0.01 sample.\n"
              "         */\n"
              "        record->field1C += record->field18 * (35.0f - amount) / 100.0f;",
              "        record->field1C += record->field18 * lc_movement_factor(MAP_UNIT(unit)->unit_kind, amount, mode == 0) / 100.0f;"},
             {"        if (30.0f < amount)\n"
              "            amount = 30.0f;\n"
              "        if (minimumStep < distance) {\n"
              "            f32 step = (minimumStep / distance) * (35.0f - amount) / 100.0f;",
              "        if (minimumStep < distance) {\n"
              "            f32 step = (minimumStep / distance) * lc_movement_factor(MAP_UNIT(unit)->unit_kind, amount, mode == 0) / 100.0f;\n"
              "            if (step > 1.0f) step = 1.0f;"}});
        if (tools.bugfixes().isEnabled("legion_move_type_flight_passability_regroup")) {
            addRuleTransform(
                composer, "builtin:movement:legion_flight_221_helper",
                "src/overlays/descriptor_07/map_unit_legion_movement.c", {},
                {{"return move_type == 1 ? func_000F3428(map, x, z) : func_000F315C(map, x, z);",
                  "return lc_movement_rule(move_type, 1) ? func_000F3428(map, x, z) : func_000F315C(map, x, z);"}});
            addRuleTransform(
                composer, "builtin:movement:legion_flight_221_step",
                "src/overlays/descriptor_07/map_unit_legion_movement.c",
                "map_unit_step_toward_target",
                {{"selector == 1 ? func_000F3428(",
                  "lc_movement_rule(selector, 1) ? func_000F3428(", true}});
        }

        // 14.15 stage_unit_fatigue_and_recovery.c: per-type fatigue & recovery rates (composes cleanly with fatigueRate/recoveryRate).
        addRuleTransform(
            composer, "builtin:movement:cycles_decl",
            "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c", {},
            {{"static s32 stage_unit_tick_rest_recovery(u8 *u);",
              "extern int lc_movement_rule(unsigned int, unsigned int);\n"
              "static s32 stage_unit_tick_rest_recovery(u8 *u);"}});
        addRuleTransform(
            composer, "builtin:movement:cycles_rest",
            "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c",
            "stage_unit_tick_rest_recovery",
            {{"        step = 3;\n"
              "        if (map_unit_squad_has_item(u, 0x1B) != 0) {\n"
              "            step = 6;\n"
              "        }",
              "        step = (u8)lc_movement_rule(((MapUnit *)u)->unit_kind, 9);\n"
              "        if (map_unit_squad_has_item(u, 0x1B) != 0) {\n"
              "            step *= 2;\n"
              "        }"},
             {"        if ((u32)(gStageMapClock.hour.value - 6) >= 12) {\n"
              "            if (((MapUnit *)u)->half_b6 >= 2) {\n"
              "                ((MapUnit *)u)->half_b6 -= 2;",
              "        if ((u32)(gStageMapClock.hour.value - 6) >= 12) {\n"
              "            u8 lc_nstep = (u8)lc_movement_rule(((MapUnit *)u)->unit_kind, 10);\n"
              "            if (((MapUnit *)u)->half_b6 >= lc_nstep) {\n"
              "                ((MapUnit *)u)->half_b6 -= lc_nstep;"}});
        addRuleTransform(
            composer, "builtin:movement:cycles_fatigue",
            "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c",
            "stage_unit_tick_fatigue",
            {{"    step = 2;\n"
              "    if (!(flags & MAP_UNIT_FLAG_LEGION_FOLLOWER))\n"
              "        step = record->unit_kind == 1 ? 3 : 2;",
              "    step = (u32)lc_movement_rule(record->unit_kind, (flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) ? 7 : 6);"},
             {"    if (gStageMapClock.hour.value < 6 || gStageMapClock.hour.value >= 18) {\n"
              "        ++record->half_b6;",
              "    if (gStageMapClock.hour.value < 6 || gStageMapClock.hour.value >= 18) {\n"
              "        record->half_b6 += (u16)lc_movement_rule(record->unit_kind, 8);"}});

        // 14.16 stage_map_marker_animation.c & stage_map_marker_state_handlers.c (ovl_08): mapFlight (1) rule.
        addRuleTransform(
            composer, "builtin:movement:marker_anim_decl",
            "src/overlays/descriptor_08/stage_map_marker_animation.c", {},
            {{"void func_0014B8D0(struct MapOverlaySprite *sprite);",
              "void func_0014B8D0(struct MapOverlaySprite *sprite);\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:marker_anim_body",
            "src/overlays/descriptor_08/stage_map_marker_animation.c", "func_00146094",
            {{"    if (((MapUnit *)record)->unit_kind == 1) {",
              "    if (lc_movement_rule(((MapUnit *)record)->unit_kind, 1)) {"}});
        addRuleTransform(
            composer, "builtin:movement:marker_anim_750c",
            "src/overlays/descriptor_08/stage_map_marker_animation.c", "func_0014750C",
            {{"        if (marker->unit->unit_kind == 1) {",
              "        if (lc_movement_rule(marker->unit->unit_kind, 1)) {"}});
        addRuleTransform(
            composer, "builtin:movement:marker_anim_7720",
            "src/overlays/descriptor_08/stage_map_marker_animation.c", "func_00147720",
            {{"    if (marker->unit->unit_kind == 1) {",
              "    if (lc_movement_rule(marker->unit->unit_kind, 1)) {"}});
        addRuleTransform(
            composer, "builtin:movement:marker_anim_79d0",
            "src/overlays/descriptor_08/stage_map_marker_animation.c", "func_001479D0",
            {{"    if (unit->unit_kind == 1) {",
              "    if (lc_movement_rule(unit->unit_kind, 1)) {"}});
        addRuleTransform(
            composer, "builtin:movement:marker_state_decl",
            "src/overlays/descriptor_08/stage_map_marker_state_handlers.c", {},
            {{"void func_00147FA8(void);",
              "void func_00147FA8(void);\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:marker_state_9a10",
            "src/overlays/descriptor_08/stage_map_marker_state_handlers.c", "func_00149A10",
            {{"        if (marker->unit->unit_kind == 1) {",
              "        if (lc_movement_rule(marker->unit->unit_kind, 1)) {"}});

        // 14.17 scenario_stage_setup.c: mapFlight (1) initial placement height.
        addRuleTransform(
            composer, "builtin:movement:stage_setup_decl",
            "src/overlays/scenario/loader_00195410/scenario_stage_setup.c", {},
            {{"void stage_rebuild_character_recovery_exclusions(void);",
              "void stage_rebuild_character_recovery_exclusions(void);\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:stage_setup_body",
            "src/overlays/scenario/loader_00195410/scenario_stage_setup.c", "func_001960A8",
            {{"                        if (PLACED_UNIT->unit_kind == 1) {",
              "                        if (lc_movement_rule(PLACED_UNIT->unit_kind, 1)) {"}});

        // 14.18 battle_child_approach_motion.c & battle_child_return_motion.c: battle flight profile selector.
        addRuleTransform(
            composer, "builtin:movement:battle_approach_decl",
            "src/battle/battle_child_approach_motion.c", {},
            {{"extern float D_801E5D64[3];",
              "extern float D_801E5D64[3];\n"
              "extern int lc_movement_profile_selector(unsigned int, int);\n"
              "extern unsigned char lc_movement_raw(int, int);"}});
        addRuleTransform(
            composer, "builtin:movement:battle_approach_body",
            "src/battle/battle_child_approach_motion.c", "func_0021D7F0",
            {{"        selector = state->actor->secondary_class_id.word;",
              "        selector = lc_movement_profile_selector(lc_movement_raw(state->actor->primary_class_id.word, state->actor->secondary_class_id.word), state->actor->secondary_class_id.word);"}});
        addRuleTransform(
            composer, "builtin:movement:battle_return_decl",
            "src/battle/battle_child_return_motion.c", {},
            {{"extern float D_801E5E00[4];",
              "extern float D_801E5E00[4];\n"
              "extern int lc_movement_profile_selector(unsigned int, int);\n"
              "extern unsigned char lc_movement_raw(int, int);"}});
        addRuleTransform(
            composer, "builtin:movement:battle_return_body",
            "src/battle/battle_child_return_motion.c", "func_0021E50C",
            {{"        selector = state->actor->secondary_class_id.word;",
              "        selector = lc_movement_profile_selector(lc_movement_raw(state->actor->primary_class_id.word, state->actor->secondary_class_id.word), state->actor->secondary_class_id.word);"}});

        // 14.19 stage_map_cursor_hits_contacts_and_event_checks.c (ovl_07):
        //       D_801EB2F0 is a fixed 8-float detection-radius table (0..7); indices 10+ hold
        //       0xFFFFFFFF (NaN) from D_801EB318 and trigger a VR4300 Exc=15 FPE crash on any
        //       custom movement type >= 8. Map nonzero IDs via lc_movement_kind() and wire
        //       mapFlight height in func_00108C1C.
        addRuleTransform(
            composer, "builtin:movement:cursor_hits_decl",
            "src/lib/stage_map_cursor_hits_contacts_and_event_checks.c", {},
            {{"extern f32 D_801EB2F0[];",
              "extern f32 D_801EB2F0[];\n"
              "extern int lc_movement_kind(unsigned int);\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:cursor_hits_height",
            "src/lib/stage_map_cursor_hits_contacts_and_event_checks.c", "func_00108C1C",
            {{"if ((*member_slot)->field_70 == 1) {",
              "if (lc_movement_rule((*member_slot)->field_70, 1)) {"}});
        addRuleTransform(
            composer, "builtin:movement:cursor_hits_radius_94bc",
            "src/lib/stage_map_cursor_hits_contacts_and_event_checks.c", "func_001094BC",
            {{"radius = D_801F3A38 * D_801EB2F0[unit->field_70];",
              "radius = D_801F3A38 * D_801EB2F0[(unit->field_70 == 0) ? 0 : lc_movement_kind(unit->field_70)];"}});
        addRuleTransform(
            composer, "builtin:movement:cursor_hits_radius_a128",
            "src/lib/stage_map_cursor_hits_contacts_and_event_checks.c", "func_0010A128",
            {{"radius = D_801F3A38 * D_801EB2F0[unit->field_70];",
              "radius = D_801F3A38 * D_801EB2F0[(unit->field_70 == 0) ? 0 : lc_movement_kind(unit->field_70)];"}});

        // 14.20 func_00113C8C.c (ovl_07): selected-unit detection ring scale (D_801EB2F0[unit_kind]).
        //       Composes with bugfix `stage_map_ui_sparkle_and_fog_visuals` which fixes `selected->unit_kind` to `(unit)->unit_kind`.
        {
            const bool ringFix = tools.bugfixes().isEnabled("stage_map_ui_sparkle_and_fog_visuals");
            const QByteArray kindExpr = ringFix ? QByteArray("(unit)->unit_kind") : QByteArray("selected->unit_kind");
            addRuleTransform(
                composer, "builtin:movement:ring_radius",
                "src/overlays/descriptor_07/func_00113C8C.c", {},
                {{"extern float D_801F39A4, D_801F3A38, D_801EAC58, D_801EB2F0[];",
                  "extern float D_801F39A4, D_801F3A38, D_801EAC58, D_801EB2F0[];\n"
                  "extern int lc_movement_kind(unsigned int);"},
                 {"scale = D_801F3A38 * D_801EB2F0[" + kindExpr + "] / D_801F39A4 * (D_801F39A4 / 1.45f);",
                  "scale = D_801F3A38 * D_801EB2F0[(" + kindExpr + " == 0) ? 0 : lc_movement_kind(" + kindExpr + ")] / D_801F39A4 * (D_801F39A4 / 1.45f);"}});
        }

        // 14.21 stage_map_squad_summary.c (ovl_09): normalize custom movement IDs onto the 7-icon sheet.
        addRuleTransform(
            composer, "builtin:movement:stage_icon_decl",
            "src/overlays/descriptor_09/stage_map_squad_summary.c", {},
            {{"#include \"game/unit_record_lookup.h\"",
              "#include \"game/unit_record_lookup.h\"\n"
              "extern int lc_movement_kind(unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:stage_icon_body",
            "src/overlays/descriptor_09/stage_map_squad_summary.c", "stage_map_draw_movement_type",
            {{"        row = movement / 3U;",
              "        movement = (u8)(lc_movement_kind((u32)movement + 1U) - 1);\n"
              "        row = movement / 3U;"}});

        // 14.22 army_org_roster_rows_and_panel_widgets.c (dma_00087200): normalize custom IDs onto 7-icon sheet.
        addRuleTransform(
            composer, "builtin:movement:army_org_icon_decl",
            "src/ui/dma_00087200/army_org_roster_rows_and_panel_widgets.c", {},
            {{"#include \"game/scenario_item_views.h\"",
              "#include \"game/scenario_item_views.h\"\n"
              "extern int lc_movement_kind(unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:army_org_icon_body",
            "src/ui/dma_00087200/army_org_roster_rows_and_panel_widgets.c",
            "army_org_draw_movement_type_icon",
            {{"    s32 frame = index - 1;",
              "    s32 frame = (index != 0 && index != 0xFF) ? (lc_movement_kind(index) - 1) : ((s32)index - 1);"}});

        // 14.23 stage_map_command_handlers.c (ovl_07): canMove (0) rule for waypoint & facing commands.
        addRuleTransform(
            composer, "builtin:movement:cmd_handlers_decl",
            "src/overlays/descriptor_07/stage_map_command_handlers.c", {},
            {{"#include \"game/unit_record_lookup.h\"",
              "#include \"game/unit_record_lookup.h\"\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:cmd_handlers_immobile",
            "src/overlays/descriptor_07/stage_map_command_handlers.c",
            "stage_map_cmd_begin_waypoint_edit",
            {{"    } else if (unit->unit_kind == 7) {",
              "    } else if (!lc_movement_rule(unit->unit_kind, 0)) {"}});
        if (tools.bugfixes().isEnabled("stage_and_world_map_rule_leaks")) {
            addRuleTransform(
                composer, "builtin:movement:cmd_handlers_facing_immobile",
                "src/overlays/descriptor_07/stage_map_command_handlers.c",
                "stage_map_cmd_begin_facing_selection",
                {{"    } else if (unit->unit_kind == 7) {",
                  "    } else if (!lc_movement_rule(unit->unit_kind, 0)) {"}});
        }

        // 14.24 stage_map_hit_tests_and_passability.c (ovl_07): mapFlight (1) & crossRegions (2) rules.
        //       Composes with bugfix `legion_move_type_flight_passability_regroup` which rewrites `unit->unit_kind != 1` to `raw_kind != 1`.
        addRuleTransform(
            composer, "builtin:movement:passability_decl",
            "src/overlays/descriptor_07/stage_map_hit_tests_and_passability.c", {},
            {{"extern u8 D_800E7AC5;",
              "extern u8 D_800E7AC5;\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        {
            const bool legFix = tools.bugfixes().isEnabled("legion_move_type_flight_passability_regroup");
            const QByteArray crossExpr = legFix ? QByteArray("raw_kind") : QByteArray("unit->unit_kind");
            addRuleTransform(
                composer, "builtin:movement:passability_body",
                "src/overlays/descriptor_07/stage_map_hit_tests_and_passability.c",
                "stage_map_check_cell_passable",
                {{"    if (kind == 1)\n"
                  "        kind = 2;",
                  "    if (lc_movement_rule(kind, 1))\n"
                  "        kind = 2;"},
                 {"    if (D_801F361C && " + crossExpr + " != 1) {",
                  "    if (D_801F361C && !lc_movement_rule(" + crossExpr + ", 2)) {"}});
        }

        // 14.25 stage_map_update_waypoint_labels.c (loader_00165fc0): mapFlight (1) height label check.
        addRuleTransform(
            composer, "builtin:movement:waypoint_labels_decl",
            "src/lib/stage_map_update_waypoint_labels.c", {},
            {{"extern u8 D_800E7AB9[];",
              "extern u8 D_800E7AB9[];\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:waypoint_labels_flight",
            "src/lib/stage_map_update_waypoint_labels.c", "func_00165FC0",
            {{"if (selected_unit->unit_kind == 1 &&",
              "if (lc_movement_rule(selected_unit->unit_kind, 1) &&"}});

        // 14.26 stage_map_unit_facing_selection.c (loader_00165fc0): canMove (0) facing guard.
        addRuleTransform(
            composer, "builtin:movement:facing_decl",
            "src/overlays/scenario/loader_00165fc0/stage_map_unit_facing_selection.c", {},
            {{"#include \"game/unit_record_lookup.h\"",
              "#include \"game/unit_record_lookup.h\"\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:facing_immobile",
            "src/overlays/scenario/loader_00165fc0/stage_map_unit_facing_selection.c", "func_0016E868",
            {{"if (func_0012DA10(unit) && unit->unit_kind != 7) {",
              "if (func_0012DA10(unit) && lc_movement_rule(unit->unit_kind, 0)) {"}});

        // 14.27 stage_map_clash_preview.c (loader_0017f9c0): mapFlight (1) portrait mode.
        addRuleTransform(
            composer, "builtin:movement:clash_preview_decl",
            "src/overlays/scenario/loader_0017f9c0/stage_map_clash_preview.c", {},
            {{"extern u8 D_80214A68;",
              "extern u8 D_80214A68;\n"
              "extern int lc_movement_rule(unsigned int, unsigned int);"}});
        addRuleTransform(
            composer, "builtin:movement:clash_preview_flight",
            "src/overlays/scenario/loader_0017f9c0/stage_map_clash_preview.c",
            "stage_map_load_clash_leader_portraits",
            {{"mode = unit->unit_kind == 1 && !(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER);",
              "mode = lc_movement_rule(unit->unit_kind, 1) && !(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER);", true}});

        // 14.28 Preserve raw custom movement IDs in squad-movement resolvers so custom types >= 8
        //       are not collapsed back to 1..7 by class_get_movement_type().
        addRuleTransform(
            composer, "builtin:movement:preview_stats_decl",
            "src/lib/army_org_preview_squad_edit_stats.c", {},
            {{"s32 army_resolve_squad_movement_type(u8 first, u8 second, u8 third, u8 fourth, u8 fifth);",
              "s32 army_resolve_squad_movement_type(u8 first, u8 second, u8 third, u8 fourth, u8 fifth);\n"
              "extern unsigned char lc_movement_raw(int, int);"}});
        addRuleTransform(
            composer, "builtin:movement:preview_stats_body",
            "src/lib/army_org_preview_squad_edit_stats.c", "func_000C0EDC",
            {{"class_get_movement_type(record->primary_class_id, record->secondary_class_id);",
              "lc_movement_raw(record->primary_class_id, record->secondary_class_id);"},
             {"movement_type = class_get_movement_type(primary, secondary);",
              "movement_type = lc_movement_raw(primary, secondary);"}});
        addRuleTransform(
            composer, "builtin:movement:template_move_decl",
            "src/lib/army_resolve_template_squad_movement.c", {},
            {{"unsigned char class_get_movement_type(int, int);",
              "unsigned char class_get_movement_type(int, int);\n"
              "extern unsigned char lc_movement_raw(int, int);"}});
        addRuleTransform(
            composer, "builtin:movement:template_move_body",
            "src/lib/army_resolve_template_squad_movement.c", "func_002487E0",
            {{"v[i] = class_get_movement_type(record->primary_class_id, record->secondary_class_id);",
              "v[i] = lc_movement_raw(record->primary_class_id, record->secondary_class_id);"}});
        addRuleTransform(
            composer, "builtin:movement:campaign_presets_decl",
            "src/overlays/descriptor_17/campaign_menu_army_presets.c", {},
            {{"#include \"game/class_field_lookups.h\"",
              "#include \"game/class_field_lookups.h\"\n"
              "extern unsigned char lc_movement_raw(int, int);"}});
        addRuleTransform(
            composer, "builtin:movement:campaign_presets_body",
            "src/overlays/descriptor_17/campaign_menu_army_presets.c", "campaign_menu_init_squads",
            {{"movement[slot] = class_get_movement_type(character->primary_class_id, character->secondary_class_id);",
              "movement[slot] = lc_movement_raw(character->primary_class_id, character->secondary_class_id);"}});
        addRuleTransform(
            composer, "builtin:movement:squad_creation_decl",
            "src/ui/dma_00087200/army_org_squad_formation_menus.c", {},
            {{"#include \"game/class_field_lookups.h\"",
              "#include \"game/class_field_lookups.h\"\n"
              "extern unsigned char lc_movement_raw(int, int);"}});
        addRuleTransform(
            composer, "builtin:movement:squad_creation_body",
            "src/ui/dma_00087200/army_org_squad_formation_menus.c",
            "army_org_update_squad_creation_menu",
            {{"squad->field_1D = class_get_movement_type(character->record.primary_class_id,\n"
              "                    character->record.secondary_class_id);",
              "squad->field_1D = lc_movement_raw(character->record.primary_class_id,\n"
              "                    character->record.secondary_class_id);"}});
    }

    // 15. Body & Sprite Wave A systems (body-height, body-markers, pose-runtime, body-selection,
    //     body-visual-policy, animation-routes, direct-descriptors). Zero Wave C .text writes!
    const bool needPoseWide = options.poseWide;
    const bool needPoseDuration = options.poseDuration || options.poseWide;
    bool needPoseFixed = false;
    for (int at = 0; at < options.poseMappings.size(); at += 8) {
        const auto src = u8(options.poseMappings, at);
        needPoseFixed |= (src == 135 || src == 136 || src == 161 || qint16(u16(options.poseMappings, at + 4)) == -1);
    }
    const bool needPoseRuntime =
        needPoseWide || needPoseDuration || needPoseFixed || options.bodyConstructionPolicies ||
        !options.poseMappings.isEmpty();

    if (options.bodyHeightWide) {
        manifest.bodyHeightWide = true;
        addRuleTransform(
            composer, "builtin:body:height_wide_decl",
            "src/overlays/descriptor_10/battle_roster_setup.c", {},
            {{"int battle_actor_get_pose_y_offset(",
              "extern const u8 *func_00204EE0(u32 handle, u32 index);\n"
              "extern const u8 D_801CEEE0[];\n"
              "int battle_actor_get_pose_y_offset("}});
        addRuleTransform(
            composer, "builtin:body:height_wide",
            "src/overlays/descriptor_10/battle_roster_setup.c", "battle_actor_get_pose_y_offset",
            {{"    unsigned char output;\n"
              "    u32 index = 0;\n"
              "    u32 result;\n"
              "    if (record->field_48 == 0x101) return 0x26;\n"
              "    for (;;) {\n"
              "        result = func_00204F34(record->field_48, record->field_4C,\n"
              "                              bounds_flag(record, 10), bounds_flag(record, 8),\n"
              "                              0, index, &output, 0, 0);\n"
              "        if ((unsigned char)result == 1) break;\n"
              "        index++;\n"
              "    }\n"
              "    bounds = func_00205378(record->resource, output);\n"
              "    return (int)(0u - (u32)bounds.low08);",
              "    const u8 *program;\n"
              "    int count, opcode, token;\n"
              "    if (record->field_48 == 0x101) return 0x26;\n"
              "    program = func_00204EE0(\n"
              "        (u32)func_002015C8(record->field_48, record->field_4C,\n"
              "                           bounds_flag(record, 10), bounds_flag(record, 8)),\n"
              "        0);\n"
              "    if (program == 0) return 0;\n"
              "    count = *program++;\n"
              "    while (count--) {\n"
              "        opcode = *program;\n"
              "        if (opcode == 1 || opcode == 21) {\n"
              "            token = program[1];\n"
              "            if (opcode == 21) token += (int)program[2] << 8;\n"
              "            bounds = func_00205378(record->resource, token);\n"
              "            return (int)(0u - (u32)bounds.low08);\n"
              "        }\n"
              "        program += D_801CEEE0[opcode];\n"
              "    }\n"
              "    return 0;"}});
    }

    if (options.bodyMarkersWide) {
        manifest.bodyMarkersWide = true;
        addRuleTransform(
            composer, "builtin:body:markers_wide",
            "src/overlays/descriptor_10/battle_pose_resources_and_image_masks.c", "func_00205C88",
            {{"    directory = record->field_44;\n"
              "    cursor = (u8 *)directory + directory[0x98 / 4];\n"
              "    count = *cursor++;\n"
              "    record->field_AC = 0xFFFF;\n"
              "    record->field_AE = 0xFFFF;\n"
              "    record->field_A8 = 0xFFFF;\n"
              "    record->field_AA = 0xFFFF;\n"
              "    for (index = 0; index < count; index++) {\n"
              "        if (*cursor == 1) {\n"
              "            record->field_AA = record->field_A8;\n"
              "            record->field_A8 = cursor[1];\n"
              "        }\n"
              "        cursor += RECORD_BYTES(*cursor);\n"
              "    }\n"
              "    if (record->field_4C >= 0x58) {\n"
              "        cursor = (u8 *)directory + directory[0x160 / 4];\n"
              "        count = *cursor++;\n"
              "        for (index = 0; index < count; index++) {\n"
              "            if (*cursor == 1) {\n"
              "                record->field_AE = record->field_AC;\n"
              "                record->field_AC = cursor[1];\n"
              "            }\n"
              "            cursor += RECORD_BYTES(*cursor);\n"
              "        }\n"
              "    }",
              "    directory = record->field_44;\n"
              "    record->field_A8 = record->field_AA = record->field_AC = record->field_AE = 0xFFFF;\n"
              "    {\n"
              "        u16 *markers = &record->field_A8;\n"
              "        position = 38;\n"
              "        while (record->field_4C > position) {\n"
              "            cursor = (u8 *)directory + directory[position];\n"
              "            count = *cursor++;\n"
              "            while (count--) {\n"
              "                if (*cursor == 1 || *cursor == 21) {\n"
              "                    markers[1] = markers[0];\n"
              "                    markers[0] = cursor[1] | (*cursor == 21 ? cursor[2] << 8 : 0);\n"
              "                }\n"
              "                cursor += RECORD_BYTES(*cursor);\n"
              "            }\n"
              "            if (position == 88) break;\n"
              "            position = 88;\n"
              "            markers += 2;\n"
              "        }\n"
              "    }"}});
    }

    const int policyBack = 512 + int(options.poseMappings.size());
    const QByteArray visualPolicyHelper = QString(
        "extern u8 *D_801D0690;\n"
        "static __inline__ unsigned int lc_visual_policy(int id) {\n"
        "    if ((unsigned int)id >= 256U) return 511U;\n"
        "    return ((const u16 *)(D_801D0690 - %1))[id];\n"
        "}\n").arg(policyBack).toLatin1();

    if (options.bodyVisualPolicies) {
        manifest.bodyVisualPolicies = true;
        manifest.bodyConstructionPolicies = options.bodyConstructionPolicies;
        if (!options.visualPoliciesSha256.isEmpty())
            manifest.visualPoliciesSha256 = options.visualPoliciesSha256;
        const QString maskUnit = "src/overlays/descriptor_10/battle_pose_resources_and_image_masks.c";
        addRuleTransform(
            composer, "builtin:body:visual_policy_helper", maskUnit, {},
            {{"#include \"game/combat_draw.h\"",
              "#include \"game/combat_draw.h\"\n" + visualPolicyHelper},
             {"static __inline__ int resolve_variant(int a, int variant)\n"
              "{\n"
              "    switch (a) {\n"
              "    case 0x3B: return 11;\n"
              "    case 0x3C: return 13;\n"
              "    case 0x3D: return 15;\n"
              "    case 0x3E: return 18;\n"
              "    case 0x39:\n"
              "    case 0x3F:\n"
              "    case 0x40: return 2;\n"
              "    case 0x41: return 3;\n"
              "    case 0x42: return 4;\n"
              "    case 0x43: return 5;\n"
              "    case 0x44: return 6;\n"
              "    case 0x3A:\n"
              "    case 0x46: return 8;\n"
              "    }\n"
              "    return variant;\n"
              "}",
              "static __inline__ int resolve_variant(int a, int variant)\n"
              "{\n"
              "    unsigned int lc_eq = lc_visual_policy(a) & 511U;\n"
              "    return lc_eq != 511U ? (int)lc_eq : variant;\n"
              "}"}});
        addRuleTransform(
            composer, "builtin:body:visual_policy_00205C88", maskUnit, "func_00205C88",
            {{"    switch (key) {\n"
              "    case 0x3B: variant = 11; break;\n"
              "    case 0x3C: variant = 13; break;\n"
              "    case 0x3D: variant = 15; break;\n"
              "    case 0x3E: variant = 18; break;\n"
              "    case 0x39:\n"
              "    case 0x3F:\n"
              "    case 0x40: variant = 2; break;\n"
              "    case 0x41: variant = 3; break;\n"
              "    case 0x42: variant = 4; break;\n"
              "    case 0x43: variant = 5; break;\n"
              "    case 0x44: variant = 6; break;\n"
              "    case 0x3A:\n"
              "    case 0x46: variant = 8; break;\n"
              "    }",
              "    {\n"
              "        unsigned int lc_eq = lc_visual_policy(key) & 511U;\n"
              "        if (lc_eq != 511U) variant = (int)lc_eq;\n"
              "    }"}});
        const QByteArray retailResolvedSwitch =
            "    switch (key) {\n"
            "    case 0x3B: resolvedVariant = 11; break;\n"
            "    case 0x3C: resolvedVariant = 13; break;\n"
            "    case 0x3D: resolvedVariant = 15; break;\n"
            "    case 0x3E: resolvedVariant = 18; break;\n"
            "    case 0x39:\n"
            "    case 0x3F:\n"
            "    case 0x40: resolvedVariant = 2; break;\n"
            "    case 0x41: resolvedVariant = 3; break;\n"
            "    case 0x42: resolvedVariant = 4; break;\n"
            "    case 0x43: resolvedVariant = 5; break;\n"
            "    case 0x44: resolvedVariant = 6; break;\n"
            "    case 0x3A:\n"
            "    case 0x46: resolvedVariant = 8; break;\n"
            "    default: resolvedVariant = variant; break;\n"
            "    }";
        const QByteArray waveAResolvedSwitch =
            "    {\n"
            "        unsigned int lc_eq = lc_visual_policy(key) & 511U;\n"
            "        resolvedVariant = lc_eq != 511U ? (int)lc_eq : variant;\n"
            "    }";
        addRuleTransform(
            composer, "builtin:body:visual_policy_00206340", maskUnit, "func_00206340",
            {{retailResolvedSwitch, waveAResolvedSwitch},
             {"        if ((key == 0x39 || key == 0x3F) && kind == 2)",
              "        if ((lc_visual_policy(key) & 512U) && kind == 2)"}});
        addRuleTransform(
            composer, "builtin:body:visual_policy_00206BE0", maskUnit, "func_00206BE0",
            {{retailResolvedSwitch, waveAResolvedSwitch},
             {"        if ((key == 0x39 || key == 0x3F) && kind == 2)",
              "        if ((lc_visual_policy(key) & 512U) && kind == 2)"}});
        addRuleTransform(
            composer, "builtin:body:visual_policy_00207E30", maskUnit, "func_00207E30",
            {{"    switch (key) {\n"
              "    case 0x3B: resolvedVariant = 11; break;\n"
              "    case 0x3C: resolvedVariant = 13; break;\n"
              "    case 0x3D: resolvedVariant = 15; break;\n"
              "    case 0x3E: resolvedVariant = 18; break;\n"
              "    case 0x39: case 0x3F: case 0x40: resolvedVariant = 2; break;\n"
              "    case 0x41: resolvedVariant = 3; break;\n"
              "    case 0x42: resolvedVariant = 4; break;\n"
              "    case 0x43: resolvedVariant = 5; break;\n"
              "    case 0x44: resolvedVariant = 6; break;\n"
              "    case 0x3A: case 0x46: resolvedVariant = 8; break;\n"
              "    default: resolvedVariant = variant; break;\n"
              "    }",
              waveAResolvedSwitch}});
        addRuleTransform(
            composer, "builtin:body:visual_policy_00208900", maskUnit, "func_00208900",
            {{"    switch (key) {\n"
              "    case 0x3B: resolved = 11; break;\n"
              "    case 0x3C: resolved = 13; break;\n"
              "    case 0x3D: resolved = 15; break;\n"
              "    case 0x3E: resolved = 18; break;\n"
              "    case 0x39: case 0x3F: case 0x40: resolved = 2; break;\n"
              "    case 0x41: resolved = 3; break;\n"
              "    case 0x42: resolved = 4; break;\n"
              "    case 0x43: resolved = 5; break;\n"
              "    case 0x44: resolved = 6; break;\n"
              "    case 0x3A: case 0x46: resolved = 8; break;\n"
              "    default: resolved = selected; break;\n"
              "    }",
              "    {\n"
              "        unsigned int lc_eq = lc_visual_policy(key) & 511U;\n"
              "        resolved = lc_eq != 511U ? (int)lc_eq : selected;\n"
              "    }"}});
        if (options.bodyConstructionPolicies) {
            const QString rosterDrawUnit = "src/lib/dispatcher_002a8d20/cutscene_battle_roster_and_draw.c";
            addRuleTransform(
                composer, "builtin:body:construction_helper", rosterDrawUnit, {},
                {{"#include \"game/actor_queries.h\"",
                  "#include \"game/actor_queries.h\"\n" + visualPolicyHelper}});
            addRuleTransform(
                composer, "builtin:body:construction_002AAC60", rosterDrawUnit,
                "cutscene_start_roster_entry_motion",
                {{"        } else if (unit->primary_class_id.word == 0x87) {\n"
                  "            states[i] = 4;\n"
                  "            continue;\n"
                  "        } else if (unit->primary_class_id.word == 0xA1) {\n"
                  "            states[i] = 4;\n"
                  "            continue;\n"
                  "        } else if (unit->primary_class_id.word == 0x88) {\n"
                  "            states[i] = 4;\n"
                  "            continue;\n"
                  "        }",
                  "        } else if (lc_visual_policy(unit->primary_class_id.word) & 0x1800U) {\n"
                  "            states[i] = 4;\n"
                  "            continue;\n"
                  "        }"},
                 {"        if (unit->primary_class_id.word == 0x87) seenLeader = 1;",
                  "        if (lc_visual_policy(unit->primary_class_id.word) & 0x800U) seenLeader = 1;"}});
            addRuleTransform(
                composer, "builtin:body:construction_002AB810", rosterDrawUnit,
                "cutscene_create_roster_actor_bodies",
                {{"    } else if (primary_class_id == 0x87) {\n"
                  "        if (seen_leader == 1) kind = 4;\n"
                  "    } else if (primary_class_id == 0xA1) {\n"
                  "        kind = 2;\n"
                  "    } else if (primary_class_id == 0x88) {\n"
                  "        kind = 2;\n"
                  "    }",
                  "    } else {\n"
                  "        kind = (lc_visual_policy(primary_class_id) >> 11) & 3;\n"
                  "        if (kind == 1) kind = seen_leader == 1 ? 4 : 0;\n"
                  "    }"}});
            addRuleTransform(
                composer, "builtin:body:construction_002ABB3C", rosterDrawUnit,
                "cutscene_place_filtered_battle_roster",
                {{"        if (actor->primary_class_id.word == 0x87) {\n"
                  "            seen_leader = 1;\n"
                  "        }",
                  "        seen_leader |= (lc_visual_policy(actor->primary_class_id.word) >> 11) & 1;"}});
        }
    }

    if (needPoseRuntime || options.bodyHeightWide) {
        addRuleTransform(
            composer, "builtin:pose:reader_null_guard",
            "src/lib/combat_pose_metadata.c", "func_00204F34",
            {{"    if (directory != 0) {\n"
              "        record = (u8 *)(directory[directoryIndex] + (u32)directory);\n"
              "    } else {\n"
              "        record = 0;\n"
              "    }",
              "    if (directory == 0) return 0;\n"
              "    record = (u8 *)(directory[directoryIndex] + (u32)directory);"}});
    }

    if (needPoseRuntime) {
        manifest.poseBattleWide = needPoseWide;
        manifest.poseBattleDuration = needPoseDuration;
        manifest.posePrivateCount = int(options.poseMappings.size() / 8);
        manifest.poseBodyPolicies = options.bodyConstructionPolicies;
        if (!options.poseMappings.isEmpty())
            manifest.poseMappingsSha256 = QByteArray::fromHex(sha256(options.poseMappings));

        if (needPoseWide) {
            addRuleTransform(
                composer, "builtin:pose:battle_wide",
                "src/overlays/descriptor_10/battle_scene_state.c", "battle_pose_advance_script",
                {{"            /* Dispatch only the low opcode byte. Operands arrive in byte0, byte1 and byte2. */\n"
                  "            switch (code & 0xFF) {",
                  "            if ((code & 0xFF) == 22) {\n"
                  "                state->field04 = byte0 | (byte1 << 8);\n"
                  "                state->field06 = -1;\n"
                  "                continue;\n"
                  "            }\n"
                  "            /* Dispatch only the low opcode byte. Operands arrive in byte0, byte1 and byte2. */\n"
                  "            switch (code & 0xFF) {"}});
            addRuleTransform(
                composer, "builtin:pose:widths",
                "src/overlays/descriptor_10/battle_pose_resources_and_image_masks.c", {},
                {{"    4, 3, 3, 2, 3, 3, 3, 3, 3, 4, 0, 0,",
                  "    4, 3, 3, 2, 3, 3, 3, 3, 3, 4, 3, 0,"}});
        }
        if (needPoseDuration) {
            addRuleTransform(
                composer, "builtin:pose:battle_duration",
                "src/overlays/descriptor_10/battle_scene_state.c", "func_001F197C",
                {{"    u8 *cursor;\n",
                  "    u8 *cursor;\n    u16 visited[16];\n    int visited_count;\n    int code;\n"},
                 {"    if ((s16)((s16)state->field04 % 50) != 0) {\n        do {",
                  "    visited_count = 0;\n"
                  "    if (state->field04 != 0 && state->field04 != 50) {\n"
                  "        visited[visited_count++] = state->field04;\n"
                  "        do {"},
                 {"            switch (func_00204F34(((BattleRosterRecord *)object)->primary_class_id.word,\n"
                  "                                  ((BattleRosterRecord *)object)->secondary_class_id.word, mode,\n"
                  "                                  battle_actor_is_side_one(object), (s16)state->field04,\n"
                  "                                  state->field06, &byte0, &byte1, &byte2) & 255) {",
                  "            code = func_00204F34(((BattleRosterRecord *)object)->primary_class_id.word,\n"
                  "                                 ((BattleRosterRecord *)object)->secondary_class_id.word, mode,\n"
                  "                                 battle_actor_is_side_one(object), (s16)state->field04,\n"
                  "                                 state->field06, &byte0, &byte1, &byte2) & 255;\n"
                  "            if (code == 5 || code == 22) {\n"
                  "                u16 target = (code == 22) ? (u16)(byte0 | (byte1 << 8)) : (u16)byte0;\n"
                  "                u16 *vp = visited;\n"
                  "                u16 *ve = visited + visited_count;\n"
                  "                while (vp < ve && *vp != target) ++vp;\n"
                  "                state->field06 = -1;\n"
                  "                state->field46 = 0;\n"
                  "                state->field47 = 0;\n"
                  "                if (vp < ve || visited_count >= 16) {\n"
                  "                    state->field04 = 0;\n"
                  "                } else {\n"
                  "                    *ve = target;\n"
                  "                    ++visited_count;\n"
                  "                    state->field04 = target;\n"
                  "                }\n"
                  "                continue;\n"
                  "            }\n"
                  "            switch (code) {"},
                 {"            case 5: {\n"
                  "                u8 first = byte0;\n"
                  "                state->field06 = -1;\n"
                  "                state->field08 = 0;\n"
                  "                state->field10 = 0;\n"
                  "                state->field0E = 0;\n"
                  "                state->field0C = 0;\n"
                  "                state->field46 = 0;\n"
                  "                state->field47 = 0;\n"
                  "                state->field04 = first;\n"
                  "                func_0002CD70(state->field12, 255, 16);\n"
                  "                bzero(state->field22, 16);\n"
                  "                break;\n"
                  "            }\n",
                  ""},
                 {"state->field04 = (s16)((s16)state->field04 / 50) * 50;",
                  "state->field04 = (state->field04 >= 50 && state->field04 < 100) ? 50 : 0;"},
                 {"} while ((s16)((s16)state->field04 % 50) != 0);",
                  "} while (state->field04 != 0 && state->field04 != 50);"}});
        }
        if (needPoseWide || needPoseFixed || options.bodyConstructionPolicies) {
            QVector<ShiftableAnchoredEdit> cutsceneEdits;
            if (needPoseFixed || options.bodyConstructionPolicies) {
                const int mapCount = int(options.poseMappings.size() / 8);
                cutsceneEdits.append(ShiftableAnchoredEdit{
                    "#include \"game/cutscene_panels.h\"",
                    "#include \"game/cutscene_panels.h\"\n" +
                        (options.bodyConstructionPolicies ? visualPolicyHelper
                                                          : QByteArray("extern u8 *D_801D0690;\n"))});
                const QByteArray clampBody = QString(
                    "                testArt = actor->sourceArt;\n"
                    "                {\n"
                    "                    s16 lc_src = (s16)testArt;\n"
                    "                    int lc_fixed = %1;\n"
                    "                    if (lc_fixed) {\n"
                    "                        int lc_reg = 0;\n"
                    "                        if (%2 > 0 && (u32)(actor->sourceArt | actor->ownerContext | (actor->selector * 2 + actor->field13A)) <= 255U) {\n"
                    "                            const u32 *lc_end = (const u32 *)D_801D0690;\n"
                    "                            const u32 *lc_row = lc_end - (%2 * 2);\n"
                    "                            u32 lc_key = ((u32)actor->sourceArt << 16) | ((u32)actor->ownerContext << 8) | (u32)(actor->selector * 2 + actor->field13A);\n"
                    "                            u16 lc_st = (u16)actor->sequence;\n"
                    "                            while (lc_row != lc_end) {\n"
                    "                                u32 lc_entry = lc_row[0];\n"
                    "                                u16 lc_sec = (u16)(lc_row[1] >> 16);\n"
                    "                                if ((lc_entry >> 8) == lc_key && ((lc_sec != 0xFFFFU && lc_sec == lc_st) || (lc_entry & 255U) == (u32)lc_st)) {\n"
                    "                                    lc_reg = 1;\n"
                    "                                    break;\n"
                    "                                }\n"
                    "                                lc_row += 2;\n"
                    "                            }\n"
                    "                        }\n"
                    "                        if (!lc_reg) {\n"
                    "                            actor->sequence = actor->sequence >= 0x32 ? 0x32 : 0;\n"
                    "                        }\n"
                    "                    }\n"
                    "                }")
                    .arg(options.bodyConstructionPolicies
                             ? "(lc_src == -1 || (lc_visual_policy(lc_src) & 1024U))"
                             : "(lc_src == 0x87 || lc_src == 0xA1 || lc_src == 0x88 || lc_src == -1)")
                    .arg(mapCount)
                    .toLatin1();
                cutsceneEdits.append(ShiftableAnchoredEdit{
                    "                /* The explicit shared arm preserves KMC's three comparison branches. */\n"
                    "                testArt = actor->sourceArt;\n"
                    "                if (testArt == 0x87) {\n"
                    "                    goto specialArt;\n"
                    "                }\n"
                    "                if (testArt == 0xA1) {\n"
                    "                    goto specialArt;\n"
                    "                }\n"
                    "                if (testArt == 0x88) {\n"
                    "specialArt:\n"
                    "                    testArt = -1;\n"
                    "                }\n"
                    "                if (testArt == -1) {\n"
                    "                    if (actor->sequence >= 0x32) {\n"
                    "                        actor->sequence = 0x32;\n"
                    "                    } else {\n"
                    "                        actor->sequence = 0;\n"
                    "                    }\n"
                    "                }",
                    clampBody});
            }
            if (needPoseWide) {
                cutsceneEdits.append(ShiftableAnchoredEdit{
                    "            switch (code & 0xFF) {\n"
                    "            case 1: {\n"
                    "                s32 stepValue = operands.first;\n"
                    "                s32 delay = operands.second;\n"
                    "                actor->field0F8 = stepValue;",
                    "            if ((code & 0xFF) == 22) {\n"
                    "                s16 previous = actor->sequence;\n"
                    "                actor->record = -1;\n"
                    "                actor->previousSequence = previous;\n"
                    "                actor->sequence = operands.first + (operands.second << 8);\n"
                    "                continue;\n"
                    "            }\n"
                    "            switch (code & 0xFF) {\n"
                    "            case 1: {\n"
                    "                s32 stepValue = operands.first;\n"
                    "                s32 delay = operands.second;\n"
                    "                actor->field0F8 = stepValue;"});
            }
            addRuleTransform(
                composer, "builtin:pose:cutscene_playback",
                "src/lib/loader_0029a4c0/cutscene_scene_manager_and_pose_playback.c", {},
                std::move(cutsceneEdits));
        }
        if (!options.poseMappings.isEmpty()) {
            const int mapCount = int(options.poseMappings.size() / 8);
            const QByteArray privateLookupHelper = QString(
                "extern u8 *D_801D0690;\n"
                "typedef struct { u32 key; s16 secondary; s16 pad; } LcShiftedPoseMap;\n"
                "static s32 lc_private_pose(s32 source, s32 owner, s32 flags, s32 state) {\n"
                "    LcShiftedPoseMap *end = (LcShiftedPoseMap *)D_801D0690;\n"
                "    LcShiftedPoseMap *row = end - %1;\n"
                "    u32 key;\n"
                "    if ((u32)(source | owner | state | flags) > 255) return -2;\n"
                "    key = ((u32)source << 24) | ((u32)owner << 16) | ((u32)flags << 8) | (u32)state;\n"
                "    do {\n"
                "        if (row->key == key) return row->secondary;\n"
                "        ++row;\n"
                "    } while (row != end);\n"
                "    return -2;\n"
                "}\n")
                .arg(mapCount)
                .toLatin1();
            addRuleTransform(
                composer, "builtin:pose:body_selection",
                "src/lib/dispatcher_002a8d20/cutscene_battle_camera_and_actor_poses.c", {},
                {ShiftableAnchoredEdit{
                     "s32 cutscene_actor_set_battle_pose(",
                     privateLookupHelper + "s32 cutscene_actor_set_battle_pose("},
                 ShiftableAnchoredEdit{
                     "    if (kind == 2) {\n"
                     "        if (animation >= SECONDARY_ANIMATION_BASE) {\n"
                     "            return slot;\n"
                     "        }\n"
                     "        animation += SECONDARY_ANIMATION_BASE;\n"
                     "    }",
                     "    if (kind == 2) {\n"
                     "        if (animation >= SECONDARY_ANIMATION_BASE) {\n"
                     "            animation = lc_private_pose(classId, variant,\n"
                     "                (field146 == -1 ? actor->field_146 : field146) * 2 + field13A, animation);\n"
                     "            if (animation < 0) {\n"
                     "                return slot;\n"
                     "            }\n"
                     "        } else {\n"
                     "            animation += SECONDARY_ANIMATION_BASE;\n"
                     "        }\n"
                     "    }"}});
            addRuleTransform(
                composer, "builtin:pose:leader_slots",
                "src/lib/dispatcher_002a8d20/cutscene_battle_roster_and_draw.c", {},
                {ShiftableAnchoredEdit{
                     "static void func_002AB574(void)",
                     privateLookupHelper + "void func_002AB574(void)"},
                 ShiftableAnchoredEdit{
                     "        if (battle_actor_secondary_class_is_10_25_or_123(unit) == 1 && actor->animation >= 0x32) {\n"
                     "            continue;\n"
                     "        }",
                     "        if (battle_actor_secondary_class_is_10_25_or_123(unit) == 1 && actor->animation >= 0x32 &&\n"
                     "            lc_private_pose(((const SceneBody *)actor)->source, ((const SceneBody *)actor)->variant,\n"
                     "                            ((const SceneBody *)actor)->field_146 * 2 + ((const SceneBody *)actor)->field_13A,\n"
                     "                            actor->animation) < 0) {\n"
                     "            continue;\n"
                     "        }"}});
        }
    }

    if (options.relocateAnimationRoutes) {
        addRuleTransform(
            composer, "builtin:anim_routes:ovl01",
            "src/overlays/descriptor_01/character_sprite_frames_and_draw.c", {},
            {{"#include \"common/bcopy.h\"",
              "#include \"common/bcopy.h\"\nextern unsigned char lc_animation_routes_key[];"},
             {"    u16 *resource = resource_alloc(resource_read_header_size(0x315736));\n"
              "    u32 offset;\n"
              "    resource_dma_read(resource, 0x315736);\n"
              "    D_8019A798 = resource_alloc(resource[0x16 / 2]);\n"
              "    bcopy(resource, D_8019A798, resource[0x16 / 2]);",
              "    u16 *resource = resource_alloc(resource_read_header_size((u32)lc_animation_routes_key));\n"
              "    u32 offset;\n"
              "    resource_dma_read(resource, (u32)lc_animation_routes_key);\n"
              "    D_8019A798 = resource_alloc(resource[15]);\n"
              "    bcopy(resource, D_8019A798, resource[15]);"}});
        addRuleTransform(
            composer, "builtin:anim_routes:scen1b",
            "src/overlays/scenario/loader_001b2670/scenario_end_reward_sprites.c", {},
            {{"#include \"common/bcopy.h\"",
              "#include \"common/bcopy.h\"\nextern unsigned char lc_animation_routes_key[];"},
             {"    u16 size;\n} TblHdr;",
              "    u16 section11;\n    u16 section12[3];\n    u16 resident_size;\n} TblHdr;"},
             {"    TblHdr *source = resource_alloc(resource_read_header_size(0x315736));\n"
              "    void **sets;\n"
              "    s32 one = 1;\n"
              "    u32 offset;\n"
              "    resource_dma_read(source, 0x315736);\n"
              "    D_8021C9E8 = resource_alloc(source->size);\n"
              "    bcopy(source, D_8021C9E8, source->size);",
              "    TblHdr *source = resource_alloc(resource_read_header_size((u32)lc_animation_routes_key));\n"
              "    void **sets;\n"
              "    s32 one = 1;\n"
              "    u32 offset;\n"
              "    resource_dma_read(source, (u32)lc_animation_routes_key);\n"
              "    D_8021C9E8 = resource_alloc(source->resident_size);\n"
              "    bcopy(source, D_8021C9E8, source->resident_size);"}});
        addRuleTransform(
            composer, "builtin:anim_routes:ovl15",
            "src/overlays/descriptor_15/cutscene_slide_art.c", {},
            {{"#include \"common/bcopy.h\"",
              "#include \"common/bcopy.h\"\nextern unsigned char lc_animation_routes_key[];"},
             {"    u16 *header = resource_alloc(resource_read_header_size(0x315736));",
              "    u16 *header = resource_alloc(resource_read_header_size((u32)lc_animation_routes_key));"},
             {"    resource_dma_read(header, 0x315736);",
              "    resource_dma_read(header, (u32)lc_animation_routes_key);"}});
        addRuleTransform(
            composer, "builtin:anim_routes:ovl10",
            "src/overlays/descriptor_10/battle_art_tables.c", {},
            {{"#include \"common/bcopy.h\"",
              "#include \"common/bcopy.h\"\nextern unsigned char lc_animation_routes_key[];"},
             {"    source = resource_alloc_tree_scan(resource_read_header_size(0x315736));\n"
              "    resource_dma_read(source, 0x315736);",
              "    source = resource_alloc_tree_scan(resource_read_header_size((u32)lc_animation_routes_key));\n"
              "    resource_dma_read(source, (u32)lc_animation_routes_key);"}});
    }

    if (options.relocateDirectDescriptors) {
        addRuleTransform(
            composer, "builtin:direct_desc:ovl01",
            "src/overlays/descriptor_01/character_sprite_frames_and_draw.c", {},
            {{"#include \"game/ovl01_sprite.h\"",
              "#include \"game/ovl01_sprite.h\"\nextern unsigned char lc_direct_descriptors_key[];"},
             {"    handles = resource_alloc(resource_read_header_size(0x3B6CD0));\n"
              "    resource_dma_read(handles, 0x3B6CD0);",
              "    handles = resource_alloc(resource_read_header_size((u32)lc_direct_descriptors_key));\n"
              "    resource_dma_read(handles, (u32)lc_direct_descriptors_key);"}});
        addRuleTransform(
            composer, "builtin:direct_desc:scen1b",
            "src/overlays/scenario/loader_001b2670/scenario_end_reward_sprites.c", {},
            {{"#include \"game/scenario_1b_sprite.h\"",
              "#include \"game/scenario_1b_sprite.h\"\nextern unsigned char lc_direct_descriptors_key[];"},
             {"    handles = resource_alloc(resource_read_header_size(0x3B6CD0));\n"
              "    resource_dma_read(handles, 0x3B6CD0);",
              "    handles = resource_alloc(resource_read_header_size((u32)lc_direct_descriptors_key));\n"
              "    resource_dma_read(handles, (u32)lc_direct_descriptors_key);"}});
        addRuleTransform(
            composer, "builtin:direct_desc:ovl15_open",
            "src/overlays/descriptor_15/campaign_opening_load_sprite.c", {},
            {{"#include \"common/bcopy.h\"",
              "#include \"common/bcopy.h\"\nextern unsigned char lc_direct_descriptors_key[];"},
             {"    handles = resource_alloc(resource_read_header_size(0x3B6CD0));\n"
              "    resource_dma_read(handles, 0x3B6CD0);",
              "    handles = resource_alloc(resource_read_header_size((u32)lc_direct_descriptors_key));\n"
              "    resource_dma_read(handles, (u32)lc_direct_descriptors_key);"}});
        addRuleTransform(
            composer, "builtin:direct_desc:ovl15_slide",
            "src/overlays/descriptor_15/cutscene_slide_renderer.c", {},
            {{"#include \"common/bcopy.h\"",
              "#include \"common/bcopy.h\"\nextern unsigned char lc_direct_descriptors_key[];"},
             {"    handles = resource_alloc(resource_read_header_size(0x3B6CD0));\n"
              "    resource_dma_read(handles, 0x3B6CD0);",
              "    handles = resource_alloc(resource_read_header_size((u32)lc_direct_descriptors_key));\n"
              "    resource_dma_read(handles, (u32)lc_direct_descriptors_key);"}});
        addRuleTransform(
            composer, "builtin:direct_desc:ovl10_decl",
            "src/overlays/descriptor_10/battle_pose_resources_and_image_masks.c", {},
            {{"#include \"game/combat_pose_pool.h\"",
              "#include \"game/combat_pose_pool.h\"\nextern unsigned char lc_direct_descriptors_key[];"}});
        addRuleTransform(
            composer, "builtin:direct_desc:ovl10_5c88",
            "src/overlays/descriptor_10/battle_pose_resources_and_image_masks.c", "func_00205C88",
            {{"    offsets = resource_alloc_tree_scan(resource_read_header_size(0x003B6CD0));\n"
              "    resource_dma_read(offsets, 0x003B6CD0);",
              "    offsets = resource_alloc_tree_scan(resource_read_header_size((u32)lc_direct_descriptors_key));\n"
              "    resource_dma_read(offsets, (u32)lc_direct_descriptors_key);"}});
        addRuleTransform(
            composer, "builtin:direct_desc:ovl10_73cc",
            "src/overlays/descriptor_10/battle_pose_resources_and_image_masks.c", "func_002073CC",
            {{"    offsets = resource_alloc_tree_scan(resource_read_header_size(0x003B6CD0));\n"
              "    resource_dma_read(offsets, 0x003B6CD0);",
              "    offsets = resource_alloc_tree_scan(resource_read_header_size((u32)lc_direct_descriptors_key));\n"
              "    resource_dma_read(offsets, (u32)lc_direct_descriptors_key);"}});
    }

    // 15b. Wave A Custom Attacks & Effects (all 53 shiftable hooks + 3 effect-target loops).
    if (options.relocateAttacks) {
        composeWaveAAttacks(project, composer, manifest, options);
    }

    // 15c. Phase 2A Unconditional Wave A features:
    //      GameRules (all 22 shiftable rules), Experience, WeaponStatus, AutomaticPromotion,
    //      ScenarioBgm, Persuasion, CreatureRewards, EncounterRate/ScenarioRates,
    //      CustomEncounters, Shops, ItemIcons.
    composeWaveAPhase2A(project, composer, manifest, options);
    composeWaveAPhase2B(project, composer, manifest, options);
    composeWaveAPhase3(project, composer, manifest, options);
    composeWaveAPhase3C(project, composer, manifest, options);
    composeWaveAPhase4(project, composer, manifest, options);

    if (composer.touchedScopes().contains("ovl_10")) {
        const QString scene = "src/overlays/descriptor_10/battle_scene_state.c";
        addRuleTransform(composer, "builtin:labels:release", scene, "battle_scene_release_cached_resources",
            {{"while (index < 0x10);", "while (index < 0x20);"},
             {"bzero(g_battle_scene_context, 0xC0);", "bzero(g_battle_scene_context, 0x180);"}});
        addRuleTransform(composer, "builtin:labels:teardown", scene, "battle_scene_teardown",
            {{"while (cleanup_index < 0x10);", "while (cleanup_index < 0x20);"},
             {"bzero(g_battle_scene_context, 0xC0);", "bzero(g_battle_scene_context, 0x180);"}});
        addRuleTransform(composer, "builtin:labels:decode", scene, "battle_scene_get_cached_attack_label",
            {{"            output = resource_alloc(func_00201E08(0, 90, 15) + 8);",
              "            if (!source) return 0;\n"
              "            output = resource_alloc(func_00201E08(0, 90, 15) + 8);\n"
              "            if (!output) return 0;"}});
        addRuleTransform(composer, "builtin:labels:draw", scene, "func_001F265C",
            {{"    func_001F913C((Size1F *)battle_scene_get_cached_attack_label(battle_get_attack_label_index(attack)), x, y + 1);",
              "    frame = (Size1F *)battle_scene_get_cached_attack_label(battle_get_attack_label_index(attack));\n"
              "    if (frame) func_001F913C(frame, x, y + 1);"}});
        addRuleTransform(composer, "builtin:labels:log",
            "src/battle/loader_00213b10/battle_effect_pool_and_animations.c", "battle_effect_draw_attack_label",
            {{"    func_001F913C((Size1F *)battle_scene_get_cached_attack_label(battle_get_attack_label_index(state->image_key)), x, y);",
              "    {\n"
              "        Size1F *label = (Size1F *)battle_scene_get_cached_attack_label(battle_get_attack_label_index(state->image_key));\n"
              "        if (label) func_001F913C(label, x, y);\n"
              "    }"}});
    }

    // 15d. Shiftability hygiene: stage_map_dispatch_unit_updates.c uses a synthetic hi-16
    //      base symbol D_801F0000 to address ovl_07 unowned BSS symbols D_801F0E18+2 and
    //      D_801F1039. Rewrite to the real relocatable symbols whenever ovl_07 is touched.
    if (composer.touchedScopes().contains("ovl_07")) {
        ShiftableSourceContribution c;
        c.sourceId = "builtin:shiftability:ovl07_D_801F0000";
        c.unitPath = "src/lib/stage_map_dispatch_unit_updates.c";
        c.layer = ShiftableSourceContribution::Layer::Bugfix;
        c.kind = ShiftableSourceContribution::Kind::AnchoredTransform;
        c.transforms = {
            {"extern unsigned char D_801F0000[];", "extern unsigned char D_801F1039[];"},
            {"D_801F0000[siteStride + 0xE1A]", "D_801F0E18[siteStride + 2]"},
            {"D_801F0000[guardIdx + 0x1039]", "D_801F1039[guardIdx]"},
        };
        composer.add(std::move(c));
    }

    // 16. Hi-res scene & pose decode Arena 0 lifetime fixes (State 10 Quest Logo intro,
    // State 8 Chronicle, and State 20/Battle/Cutscene pose decode).
    // On Stock 4 MiB, vanilla State 10 (1,967 KiB), State 20 Recovery Shop (1,483 KiB),
    // and State 8 (1,428.6 KiB) fit natively whenever Arena 0's effective ceiling stays
    // >= 0x803C8000. Enable proactively when top-of-RAM class/capacity data or relocated
    // classes + shiftable edits can push the ceiling down (linkPatches also enforces a
    // safety-net relink if overflow alone ever crosses below 0x803C8000).
    const bool stock4mbTarget =
        tools.hardwareTarget() == HardwareTarget::Stock4MiB &&
        project.expansionPakRequirements().isEmpty();
    const bool enableArena4mbLifetime =
        stock4mbTarget &&
        (options.expandedArmies || (options.relocateClasses && !composer.empty()));
    if (enableArena4mbLifetime) {
        addArena4mbLifetimeRules(composer, manifest);
    }
}

void addArena4mbLifetimeRules(ShiftableComposer &composer, ShiftableManifest &manifest) {
    if (manifest.arena4mbLifetime.value_or(false))
        return;
    manifest.arena4mbLifetime = true;

    // 15.1 State 10 (ovl_15): campaign_intro_scene.c
    addRuleTransform(
        composer, "builtin:arena4mb:intro_decl",
        "src/overlays/descriptor_15/campaign_intro_scene.c", {},
        {{"extern u8 D_801BA6E1;",
          "extern u8 D_801BA6E1;\nextern u8 D_800AEE72;"}});
    addRuleTransform(
        composer, "builtin:arena4mb:intro_lazy_stills",
        "src/overlays/descriptor_15/campaign_intro_scene.c", "func_001D8850",
        {{"    D_801B848C->images[0] = resource_load_decompressed(0x1A90644);\n"
          "    D_801B848C->images[1] = resource_load_decompressed(0x1A933C4);",
          "    D_801B848C->images[0] = 0;\n"
          "    D_801B848C->images[1] = 0;"}});
        addRuleTransform(
            composer, "builtin:arena4mb:intro_cleanup_guards",
            "src/overlays/descriptor_15/campaign_intro_scene.c", "campaign_intro_cleanup",
            {{"    resource_free(D_801B848C->images[0]);\n"
              "    D_801B848C->images[0] = 0;\n"
              "    resource_free(D_801B848C->images[1]);\n"
              "    D_801B848C->images[1] = 0;",
              "    if (D_801B848C->images[0] != 0) {\n"
              "        resource_free(D_801B848C->images[0]);\n"
              "        D_801B848C->images[0] = 0;\n"
              "    }\n"
              "    if (D_801B848C->images[1] != 0) {\n"
              "        resource_free(D_801B848C->images[1]);\n"
              "        D_801B848C->images[1] = 0;\n"
              "    }"}});
        addRuleTransform(
            composer, "builtin:arena4mb:intro_phase_lifetimes",
            "src/overlays/descriptor_15/campaign_intro_scene.c", "campaign_intro_update",
            {{"    case 0:\n"
              "        D_801BA6E0 = 1;\n"
              "        D_801BA6F0 = 0;\n"
              "        D_801BA6EC++;\n"
              "        break;",
              "    case 0:\n"
              "        if (D_800AEE72 != 0) break;\n"
              "        if (D_801B848C->images[1] == 0)\n"
              "            D_801B848C->images[1] = resource_load_decompressed(0x1A933C4);\n"
              "        D_801BA6E0 = 1;\n"
              "        D_801BA6F0 = 0;\n"
              "        D_801BA6EC++;\n"
              "        break;"},
             {"    case 4:\n"
              "        /* Reaching zero and disabling the pass take separate calls. */\n"
              "        if (D_801B848C->field1114 == 0) {\n"
              "            D_801BA6E0 = 0;\n"
              "            D_801BA6F0 = 0;\n"
              "            D_801B848C->field1114 = 0;\n"
              "            D_801BA6EC++;\n"
              "        }",
              "    case 4:\n"
              "        /* Reaching zero and disabling the pass take separate calls. */\n"
              "        if (D_801B848C->field1114 == 0) {\n"
              "            D_801BA6E0 = 0;\n"
              "            D_801BA6F0 = 0;\n"
              "            D_801B848C->field1114 = 0;\n"
              "            if (D_801B848C->images[1] != 0) {\n"
              "                resource_free(D_801B848C->images[1]);\n"
              "                D_801B848C->images[1] = 0;\n"
              "            }\n"
              "            D_801BA6EC++;\n"
              "        }"},
             {"    case 5:\n"
              "        D_801BA70C = 1;\n"
              "        D_801BA6F0 = 0;\n"
              "        D_801BA6EC++;\n"
              "        break;",
              "    case 5:\n"
              "        if (D_801B848C->images[0] == 0)\n"
              "            D_801B848C->images[0] = resource_load_decompressed(0x1A90644);\n"
              "        D_801BA70C = 1;\n"
              "        D_801BA6F0 = 0;\n"
              "        D_801BA6EC++;\n"
              "        break;"},
             {"    case 9:\n"
              "        if (D_801B848C->field1114 == 0) {\n"
              "            D_801BA70C = 0;\n"
              "            D_801BA6F0 = 0;\n"
              "            /*\n"
              "             * The subtraction below still runs on this path, leaving 223 for the later\n"
              "             * exit fade.\n"
              "             */\n"
              "            D_801B848C->field1114 = 255;\n"
              "            D_801BA6EC++;\n"
              "        }",
              "    case 9:\n"
              "        if (D_801B848C->field1114 == 0) {\n"
              "            D_801BA70C = 0;\n"
              "            D_801BA6F0 = 0;\n"
              "            if (D_801B848C->images[0] != 0) {\n"
              "                resource_free(D_801B848C->images[0]);\n"
              "                D_801B848C->images[0] = 0;\n"
              "            }\n"
              "            if (D_801B848C->images[1] != 0) {\n"
              "                resource_free(D_801B848C->images[1]);\n"
              "                D_801B848C->images[1] = 0;\n"
              "            }\n"
              "            /*\n"
              "             * The subtraction below still runs on this path, leaving 223 for the later\n"
              "             * exit fade.\n"
              "             */\n"
              "            D_801B848C->field1114 = 255;\n"
              "            D_801BA6EC++;\n"
              "        }"}});

        // 15.2 State 10 (ovl_15): defer 600.1 KiB Z-buffer until D_801BA6E1 != 0.
        addRuleTransform(
            composer, "builtin:arena4mb:intro_defer_aux_init",
            "src/overlays/descriptor_15/campaign_start_menu_and_scene_resources.c",
            "campaign_init_double_framebuffers_with_aux_buffer",
            {{"    D_801B8090 = 1;\n"
              "    D_801B8094 = (s32)resource_alloc(0x9603F);",
              "    D_801B8090 = 1;"}});
        addRuleTransform(
            composer, "builtin:arena4mb:intro_alloc_aux_on_3d",
            "src/overlays/descriptor_15/campaign_start_menu_and_scene_resources.c",
            "campaign_prepare_aux_buffer_and_clear",
            {{"        if (g_resource_state_word == 0) {\n"
              "            g_resource_state_word = (D_801B8094 + 0x3F) & ~0x3F;\n"
              "        }",
              "        if (D_801BA6E1 != 0 && D_801B8094 == 0) {\n"
              "            D_801B8094 = (s32)resource_alloc(0x9603F);\n"
              "        }\n"
              "        if (g_resource_state_word == 0) {\n"
              "            g_resource_state_word = (D_801B8094 + 0x3F) & ~0x3F;\n"
              "        }"}});

        // 15.3 State 8 (Chronicle / People Grid): move D_800A81C0[0..1] into Secondary Arena 1.
        addRuleTransform(
            composer, "builtin:arena4mb:chronicle_decl",
            "src/engine/battle_and_cutscene_launch.c", {},
            {{"#include \"game/resource_arena.h\"",
              "#include \"game/resource_arena.h\"\n"
              "#include \"game/boot_display_frame_buffers.h\"\n"
              "extern BootFrameBuffers D_800A81C0[2];\n"
              "extern u8 D_800AEE72;"}});
        addRuleTransform(
            composer, "builtin:arena4mb:chronicle_paired_buffers",
            "src/engine/battle_and_cutscene_launch.c", "cutscene_prepare_paired_buffers",
            {{"    u16 *request = &D_8018F1A0;\n"
              "    *request = 0;\n"
              "    func_0004ec3c();\n"
              "    func_00003564(0, 8, 8, 0x80, 8, 0x80, 0x2800);\n"
              "    cutscene_dispatch_scene_request(-5, *request & 0xFFF);",
              "    u16 *request = &D_8018F1A0;\n"
              "    s32 i;\n"
              "    *request = 0;\n"
              "    func_0004ec3c();\n"
              "    func_00003564(0, 8, 8, 0x80, 8, 0x80, 0x2800);\n"
              "    D_800AEE72 = 0;\n"
              "    for (i = 0; i < 2; i++) {\n"
              "        BootFrameBuffers *fb = &D_800A81C0[i];\n"
              "        if (fb->lookat != 0) resource_free(fb->lookat);\n"
              "        fb->lookat = resource_alloc(8 << 5);\n"
              "        if (fb->hilite != 0) resource_free(fb->hilite);\n"
              "        fb->hilite = resource_alloc(8 * 0x10);\n"
              "        if (fb->matrix_slots != 0) resource_free(fb->matrix_slots);\n"
              "        fb->matrix_slots = resource_alloc(0x80 << 6);\n"
              "        if (fb->slot3 != 0) resource_free(fb->slot3);\n"
              "        fb->slot3 = resource_alloc(8 * 0x78);\n"
              "        if (fb->slot4 != 0) resource_free(fb->slot4);\n"
              "        fb->slot4 = resource_alloc(0x80 * 0x10);\n"
              "        if (fb->display_list != 0) resource_free(fb->display_list);\n"
              "        fb->display_list = resource_alloc(0x2800 * 8);\n"
              "    }\n"
              "    cutscene_dispatch_scene_request(-5, *request & 0xFFF);"}});

        // 15.4 Battle / Recovery Shop (State 20) / Cutscene pose decode lifetime:
        // func_00204A70 / func_002043E0 call func_00203664(input, ...) which allocates an
        // independent top-down copy `source` via resource_alloc_tree_scan, then never read
        // `input` again before allocating the persistent output sprite sheet (up to 312.2 KiB)
        // via best-fit resource_alloc. Vanilla callers hold `input` (~208.1 KiB) alive across
        // that allocation and free it immediately on return.
        // Option bit 0x80 transfers ownership so `input` is freed right after func_00203664,
        // cutting peak Arena 0 usage in State 20, Battles, and Cutscenes by ~208 KiB while
        // keeping callers that do not set bit 0x80 100% vanilla-compatible.
        //
        // CRITICAL DUAL-END ARENA INVARIANT: Every caller passing bit 0x80 MUST allocate
        // `input` from the bottom via resource_load_decompressed (resource_alloc), NEVER from
        // the top via func_0002e348 / resource_alloc_tree_scan. If `input` sits at the top of
        // Arena 0 above top-allocated `source`, freeing `input` while `source` is still live
        // creates a detached free hole above `source`; best-fit resource_alloc then plants the
        // persistent `result` sprite at the bottom of that detached hole, splintering Arena 0
        // into non-contiguous shards until large allocations (e.g. Cutscene 10's 150 KiB map
        // transition snapshot in func_002B3D30) fail with NULL despite >340 KiB total free RAM.
        addRuleTransform(
            composer, "builtin:arena4mb:pose_free_input_rgba16",
            "src/lib/image_decode_rgba16_with_alpha_plane.c", "func_00204A70",
            {{"    if (source == 0) return 0;",
              "    if (options & 0x80U) resource_free(input);\n"
              "    if (source == 0) return 0;"},
             {"            if (remaining & 1) {\n"
              "                *destination++ = table[*indices++];\n"
              "                remaining--;\n"
              "            }\n"
              "            if (remaining & 2) {\n"
              "                *destination++ = table[*indices++];\n"
              "                *destination++ = table[*indices++];\n"
              "                remaining -= 2;\n"
              "            }\n"
              "            while (remaining != 0) {\n"
              "                *destination++ = table[*indices++];\n"
              "                *destination++ = table[*indices++];\n"
              "                *destination++ = table[*indices++];\n"
              "                *destination++ = table[*indices++];\n"
              "                remaining -= 4;\n"
              "            }",
              "            while (remaining-- != 0) {\n"
              "                *destination++ = table[*indices++];\n"
              "            }"}});
        addRuleTransform(
            composer, "builtin:arena4mb:pose_free_input_rgba32",
            "src/lib/image_decode_rgba32.c", "func_002043E0",
            {{"    if (source == 0) return 0;",
              "    if (options & 0x80U) resource_free(input);\n"
              "    if (source == 0) return 0;"},
             {"                    for (x = 0; x < width; x += 2) {\n"
              "                        destination[x] = expand_alpha(*sourceRow++, *alphaRow++);\n"
              "                        destination[x + 1] = expand_alpha(*sourceRow++, *alphaRow++);\n"
              "                    }",
              "                    for (x = 0; x < width; x++) {\n"
              "                        destination[x] = expand_alpha(*sourceRow++, *alphaRow++);\n"
              "                    }"}});
        addRuleTransform(
            composer, "builtin:arena4mb:pose_callers_6340",
            "src/overlays/descriptor_10/battle_pose_resources_and_image_masks.c", "func_00206340",
            {{"            decoded = func_0002e348(record->field_08[originalIndex + 4]);",
              "            decoded = resource_load_decompressed(record->field_08[originalIndex + 4]);"},
             {"                result = func_00204A70(decoded, selected < decoded[2] ? selected : 0,\n"
              "                                      table, &record->field_58[originalIndex], (u8)flags);",
              "                result = func_00204A70(decoded, selected < decoded[2] ? selected : 0,\n"
              "                                      table, &record->field_58[originalIndex], (u8)flags | 0x80U);"},
             {"                result = func_002043E0(decoded, selected < decoded[2] ? selected : 0,\n"
              "                                      table, &record->field_58[originalIndex], (u8)flags);",
              "                result = func_002043E0(decoded, selected < decoded[2] ? selected : 0,\n"
              "                                      table, &record->field_58[originalIndex], (u8)flags | 0x80U);"},
             {"                result = func_00204A70(decoded, 0, table,\n"
              "                                      &record->field_58[originalIndex], (u8)flags);",
              "                result = func_00204A70(decoded, 0, table,\n"
              "                                      &record->field_58[originalIndex], (u8)flags | 0x80U);"},
             {"                result = func_002043E0(decoded, 0, table,\n"
              "                                      &record->field_58[originalIndex], (u8)flags);",
              "                result = func_002043E0(decoded, 0, table,\n"
              "                                      &record->field_58[originalIndex], (u8)flags | 0x80U);"},
             {"        resource_free(decoded);\n"
              "        return result;",
              "        return result;"}});
        addRuleTransform(
            composer, "builtin:arena4mb:pose_callers_macros",
            "src/overlays/descriptor_10/battle_pose_resources_and_image_masks.c", {},
            {{"#define RESOLVE_SLOT(slot, counter, convert) \\\n"
              "    if (record->slot[index] == 0) { \\\n"
              "        decoded = resource_load_decompressed(record->field_08[originalIndex + 4]); \\\n"
              "        if (*(u16 *)decoded == 0x5554) { \\\n"
              "            record->slot[index] = convert(decoded, \\\n"
              "                selected < decoded[2] ? selected : 0, \\\n"
              "                (u16 *)record->field_6C + (record->field_5C[originalIndex] << 8), \\\n"
              "                &record->field_58[originalIndex], (u8)flags); \\\n"
              "            resource_free(decoded); \\\n"
              "        } else if (*(u16 *)decoded == 0x3634) { \\\n"
              "            record->slot[index] = decoded; \\\n"
              "        } \\\n"
              "    } \\",
              "#define RESOLVE_SLOT(slot, counter, convert) \\\n"
              "    if (record->slot[index] == 0) { \\\n"
              "        decoded = resource_load_decompressed(record->field_08[originalIndex + 4]); \\\n"
              "        if (*(u16 *)decoded == 0x5554) { \\\n"
              "            record->slot[index] = convert(decoded, \\\n"
              "                selected < decoded[2] ? selected : 0, \\\n"
              "                (u16 *)record->field_6C + (record->field_5C[originalIndex] << 8), \\\n"
              "                &record->field_58[originalIndex], (u8)flags | 0x80U); \\\n"
              "        } else if (*(u16 *)decoded == 0x3634) { \\\n"
              "            record->slot[index] = decoded; \\\n"
              "        } \\\n"
              "    } \\"},
             {"#define RESOLVE_SLOT(slot, counter, convert, argument, tableOffset) \\\n"
              "    if (record->slot[index] == 0) { \\\n"
              "        decoded = resource_load_decompressed(record->field_08[originalIndex + 4]); \\\n"
              "        record->slot[index] = convert(decoded, argument, \\\n"
              "            (u16 *)record->field_6C + (tableOffset), \\\n"
              "            &record->field_58[originalIndex], (u8)flags); \\\n"
              "        resource_free(decoded); \\\n"
              "    } \\",
              "#define RESOLVE_SLOT(slot, counter, convert, argument, tableOffset) \\\n"
              "    if (record->slot[index] == 0) { \\\n"
              "        decoded = resource_load_decompressed(record->field_08[originalIndex + 4]); \\\n"
              "        record->slot[index] = convert(decoded, argument, \\\n"
              "            (u16 *)record->field_6C + (tableOffset), \\\n"
              "            &record->field_58[originalIndex], (u8)flags | 0x80U); \\\n"
              "    } \\"}});
        addRuleTransform(
            composer, "builtin:arena4mb:pose_caller_cutscene",
            "src/lib/loader_0029a4c0/cutscene_pose_resource_cache.c", "func_002A2718",
            {{"    u8 *raw;\n"
              "    u8 *image;\n"
              "    u8 *palette;\n"
              "    void *result;\n"
              "    s32 flag;\n"
              "    u32 size;",
              "    u8 *image;\n"
              "    u8 *palette;\n"
              "    void *result;\n"
              "    s32 flag;"},
             {"            raw = resource_alloc_tree_scan(resource_read_header_size(entry->resources[index + 4]));\n"
              "            resource_dma_read(raw, entry->resources[index + 4]);\n"
              "            image = resource_alloc_tree_scan(func_0000ABE0(raw));\n"
              "            boot_lzss_decompress(image, raw);\n"
              "            resource_free(raw);",
              "            image = resource_load_decompressed(entry->resources[index + 4]);"},
             {"                result = func_00204A70(image, kind < image[2] ? kind : 0, (u16 *)palette,\n"
              "                                        entry->palette_indices + index, flag);\n"
              "                resource_free(image);",
              "                result = func_00204A70(image, kind < image[2] ? kind : 0, (u16 *)palette,\n"
              "                                        entry->palette_indices + index, flag | 0x80);"},
             {"            } else if (((SingleImageHeader *)(result = image))->magic == 0x3634) {\n"
              "                SingleImageHeader *header = result;\n"
              "                size = func_00201E38(header->size_code, header->width) * header->height + sizeof(*header);\n"
              "                result = resource_alloc(size);\n"
              "                memcpy_aligned(result, image, size);\n"
              "            } else {\n"
              "                goto done;\n"
              "            }",
              "            } else if (((SingleImageHeader *)(result = image))->magic == 0x3634) {\n"
              "                result = image;\n"
              "            } else {\n"
              "                resource_free(image);\n"
              "                goto done;\n"
              "            }"}});
}

QString waveARuleScope(const QString &name) {
    if (name == "clock" || name == "inventory")
        return QStringLiteral("slab:cold-boot-loader-00040e80");
    if (name == "fallenTransform")
        return QStringLiteral("slab:scenario-loader-001b2670");
    if (name == "fatigue" || name == "recovery" || name == "restHealing" ||
        name == "goth" || name == "reserve" || name == "soldierPopulation" || name == "soldierMinimum" ||
        name.startsWith("deployment"))
        return QStringLiteral("ovl_07");
    if (name == "tactics" || name == "elements" || name == "weapons" ||
        name == "resistance" || name == "alignmentCap" ||
        name == "statusSleep" || name == "statusParalysis" || name == "statusWake" ||
        name == "statusPetrification")
        return QStringLiteral("slab:resource-loader-0022a280");
    if (name == "trainingXp" || name == "statusPoison" ||
        name == "statusPowerUp" || name == "statusPowerDown" || name == "statusAttributes")
        return QStringLiteral("slab:resource-loader-00213b10");
    return {};
}

} // namespace lordly
