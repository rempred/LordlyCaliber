#include "rebuild/shiftable_wave_a.h"
#include "engine/mission_tables.h"
#include "engine/new_campaign.h"
#include "engine/project.h"
#include "engine/rom.h"
#include "engine/scene_program_resources.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/mission_runtime.h"
#include "rebuild/new_campaign_runtime.h"
#include <QJsonArray>
#include <algorithm>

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

void addAppendix(ShiftableComposer &composer, const QString &sourceId, const QString &unitPath,
                 QByteArray appendix,
                 ShiftableSourceContribution::Layer layer =
                     ShiftableSourceContribution::Layer::BuiltinFeature) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.layer = layer;
    c.kind = ShiftableSourceContribution::Kind::UnitAppendix;
    c.replacement = std::move(appendix);
    composer.add(std::move(c));
}

} // namespace

void composeWaveAPhase3(const Project &project, ShiftableComposer &composer,
                        ShiftableManifest &manifest, const BuiltinShiftableOptions &options) {

    // -------------------------------------------------------------------------
    // 1. Expanded Event Directory (LC05SCPT v8 -> 00040e80/story_event_dispatch_and_army_actions.c)
    //    Replaces all four resource_dma_read(0, 0x3A5668) directory key calls natively.
    // -------------------------------------------------------------------------
    if (options.expandedEventDirectory) {
        constexpr quint32 expandedKey = SceneProgramResources::expandedEventDirectory - 0x594280U;
        const QByteArray keyHex =
            QString("0x%1U").arg(expandedKey, 8, 16, QChar('0')).toLatin1();
        addTransform(
            composer, "builtin:event_dir:expanded_key",
            "src/engine/story_event_dispatch_and_army_actions.c", {},
            {{"resource_dma_read(0, 0x3A5668)",
              "resource_dma_read(0, " + keyHex + ")", true}});
        manifest.expandedEventDirectory = true;
    }

    // -------------------------------------------------------------------------
    // 2. Retail Event Gates (case 0x08) + New Campaign Start (case 0x09, ROM-tail streamed LCNCAMP1)
    //    Both compile directly into 00040e80/story_event_interpreter.c (story_event_run_program).
    //    Zero permanent ClassRuntime RAM used for army presets or gate frame!
    // -------------------------------------------------------------------------
    const bool hasCampaign = options.campaignStart && !options.campaignStart->settings.isEmpty();
    if (options.retailEventGates || hasCampaign) {
        const QString vmUnit = "src/engine/story_event_interpreter.c";
        QByteArray forwardDecls;
        QByteArray switchCases;
        QByteArray appendix;

        if (options.retailEventGates) {
            forwardDecls +=
                "int lc_event_gate_lookup(const u8 *handler, u16 *registers, u32 selector);\n";
            switchCases +=
                "        case 0x08: {\n"
                "            int lc_cur = lc_event_gate_lookup((const u8 *)program, frame.words,\n"
                "                                              (u8)frame.instruction.operand);\n"
                "            if (lc_cur >= 0) *programCursor = (u16)lc_cur;\n"
                "            break;\n"
                "        }\n";
            appendix +=
                "u16 lc_event_gate_frame[8];\n"
                "int lc_event_gate_lookup(const u8 *handler, u16 *registers, u32 selector)\n"
                "{\n"
                "    const u8 *program;\n"
                "    u32 table, target, mode, i, handlerOffset;\n"
                "    const u8 *directory, *entry;\n"
                "    if (D_80197B03 == 1) program = (const u8 *)D_80197B18;\n"
                "    else if (D_80197B03 == 0) program = (const u8 *)D_80197B1C;\n"
                "    else return -1;\n"
                "    if (!program || (u32)handler < (u32)program) return -1;\n"
                "    handlerOffset = (u32)handler - (u32)program;\n"
                "    table = ((u32)program[0] << 8) | program[1];\n"
                "    if (table < 1040U || handlerOffset < 12U || handlerOffset >= table - 1028U || (handlerOffset & 1U)) return -1;\n"
                "    directory = program + table - 1028U;\n"
                "    if (directory[0] != 'L' || directory[1] != 'C' ||\n"
                "        directory[2] != 'J' || directory[3] != 'G') return -1;\n"
                "    entry = directory + 4U + (selector & 255U) * 4U;\n"
                "    target = ((u32)entry[0] << 8) | entry[1];\n"
                "    mode = entry[2];\n"
                "    if (entry[3] || mode > 2U || target < 6U || target * 2U >= table - 1028U) return -1;\n"
                "    if (mode == 1U) {\n"
                "        for (i = 0; i < 8U; ++i) lc_event_gate_frame[i] = registers[i];\n"
                "    } else if (mode == 2U) {\n"
                "        for (i = 0; i < 8U; ++i) registers[i] = lc_event_gate_frame[i];\n"
                "    }\n"
                "    return (u16)(target - handlerOffset / 2U - 1U);\n"
                "}\n";
            manifest.eventGates = true;
        }

        if (hasCampaign) {
            const auto &input = *options.campaignStart;
            const auto rel = newCampaignArmyRelativeOffsets(input);
            const int startLoc = input.settings["location"].toInt();
            const int goth = input.settings["goth"].toInt();
            const int chaos = input.settings["chaos"].toInt();
            const int scrollX = qBound(0, input.location.x() - 128, 256);
            const int scrollY = qBound(0, input.location.y() - 96, 124);
            const int cursorX = input.location.x() - scrollX + 32;
            const int cursorY = input.location.y() - scrollY + 24;

            QByteArray relList;
            for (int i = 0; i < 16; ++i) {
                if (i) relList += ", ";
                relList += QByteArray::number(rel[i]) + "U";
            }
            QByteArray locList;
            const auto locs = input.settings["locations"].toArray();
            for (int id = 1; id <= 40; ++id) {
                if (id > 1) locList += ", ";
                locList += locs.contains(id) ? "1" : "0";
            }

            forwardDecls +=
                "static void lc_campaign_action(u16 *words, u32 operation);\n";
            switchCases +=
                "        case 0x09:\n"
                "            lc_campaign_action(frame.words, (u8)frame.instruction.operand);\n"
                "            break;\n";

            appendix +=
                "extern u8 lc_campaign_table_rom[];\n"
                "extern u8 lc_campaign_squads[];\n"
                "extern u8 lc_campaign_squad_order[];\n"
                "extern u8 lc_campaign_items[];\n"
                "extern u8 lc_campaign_equipment[];\n"
                "extern u8 lc_campaign_discovery[];\n"
                "extern void *resource_alloc(u32 size);\n"
                "extern void func_000509f4(u8 *bytes, u8 *output);\n";
            if (options.customStoryFlags)
                appendix += "extern u8 lc_custom_story_flags[];\n";
            appendix +=
                "static const u32 lc_campaign_army_rel[16] = { " + relList + " };\n"
                "static const u8 lc_campaign_locations[40] = { " + locList + " };\n"
                "static void lc_camp_clear(u8 *bytes, u32 length) {\n"
                "    while (length--) *bytes++ = 0;\n"
                "}\n"
                "static void lc_camp_copy(u8 *dst, const u8 *src, u32 length) {\n"
                "    u32 i;\n"
                "    for (i = 0; i < length; ++i) dst[i] = src[i];\n"
                "}\n"
                "static void lc_campaign_load_army(u32 rel) {\n"
                "    u8 *army = (u8 *)resource_alloc(8240U);\n"
                "    u32 n, i;\n"
                "    if (!army) return;\n"
                "    func_0002de50((u32)lc_campaign_table_rom + rel, army, 8240U);\n"
                "    lc_camp_copy((u8 *)0x80193bc0U, army + 0U, 5600U);\n"
                "    lc_camp_copy(lc_campaign_squads, army + 5600U, 750U);\n"
                "    lc_camp_copy(lc_campaign_squad_order, army + 6350U, 30U);\n"
                "    lc_camp_copy((u8 *)0x80197710U, army + 6380U, 100U);\n"
                "    lc_camp_copy((u8 *)0x801969b8U, army + 6480U, 110U);\n"
                "    lc_camp_copy((u8 *)0x80193ab0U, army + 6590U, 6U);\n"
                "    lc_camp_copy((u8 *)0x80190f80U, army + 6596U, 364U);\n"
                "    lc_camp_copy(lc_campaign_equipment, army + 6960U, 1112U);\n"
                "    lc_camp_copy(lc_campaign_items, army + 8072U, 160U);\n"
                "    resource_free(army);\n";
            if (options.equipmentInventoryCapacity > 278) {
                appendix += QString("    lc_camp_clear(lc_campaign_equipment + 1112U, %1U);\n")
                                .arg((std::clamp(options.equipmentInventoryCapacity, 279, 510) - 278) * 4)
                                .toLatin1();
            }
            if (options.bagCapacity > 40) {
                appendix += QString("    lc_camp_clear(lc_campaign_items + 160U, %1U);\n")
                                .arg((options.bagCapacity - 40) * 4)
                                .toLatin1();
            }
            appendix +=
                "    for (n = 1U; n < 100U; ++n) {\n"
                "        u8 *chr = (u8 *)0x80193bc0U + n * 56U;\n"
                "        u8 packed[14];\n"
                "        if (!chr[17]) continue;\n"
                "        for (i = 0; i < 13U; ++i) packed[i] = chr[i];\n"
                "        packed[13] = 255U;\n"
                "        lc_camp_clear(chr, 17U);\n"
                "        func_000509f4(packed, chr);\n"
                "    }\n";
            if (options.expandedClasses) {
                const int clsCount = std::clamp(options.classCount, 165, 255);
                appendix +=
                    "    lc_camp_clear(lc_campaign_discovery, 32U);\n"
                    "    lc_camp_copy(lc_campaign_discovery, (const u8 *)0x80196a76U, 11U);\n"
                    "    for (n = 1U; n < 100U; ++n) {\n"
                    "        u8 *chr = (u8 *)0x80193bc0U + n * 56U;\n"
                    "        u8 p = chr[17], s = chr[18];\n"
                    "        if (!p) continue;\n" +
                    QString("        if (p < %1U) lc_campaign_discovery[p >> 3] |= (u8)(1U << (p & 7U));\n"
                            "        if (s && s < %1U) lc_campaign_discovery[s >> 3] |= (u8)(1U << (s & 7U));\n")
                        .arg(clsCount)
                        .toLatin1() +
                    "    }\n"
                    "    lc_camp_copy((u8 *)0x80196a76U, lc_campaign_discovery, 11U);\n";
            }
            appendix +=
                "}\n"
                "static void lc_campaign_action(u16 *words, u32 operation) {\n"
                "    u32 i;\n"
                "    if (D_801936A8 != 1) return;\n"
                "    if (operation == 0U) {\n"
                "        u16 id = words[0];\n"
                "        if (id < 16U && lc_campaign_army_rel[id])\n"
                "            lc_campaign_load_army(lc_campaign_army_rel[id]);\n"
                "    } else if (operation == 1U) {\n"
                "        lc_camp_clear((u8 *)0x80193686U, 32U);\n";
            if (options.customStoryFlags) {
                appendix +=
                    "        for (i = 0; i < 64U; ++i)\n"
                    "            lc_custom_story_flags[i] = lc_custom_story_flags[64U + i];\n";
            }
            appendix +=
                "        lc_camp_clear((u8 *)0x80196a81U, 5U);\n"
                "        lc_camp_clear((u8 *)0x80196a86U, 13U);\n"
                "        lc_camp_clear((u8 *)0x80196a93U, 6U);\n" +
                QString("        g_player_goth = %1U;\n"
                        "        g_chaos_frame = %2;\n"
                        "        for (i = 0; i < 40U; ++i)\n"
                        "            if (lc_campaign_locations[i])\n"
                        "                ((u8 *)0x80196a86U)[i / 4U] |= (u8)(1U << (2U * (i % 4U)));\n"
                        "    } else if (operation == 2U) {\n"
                        "        D_80196A9A = (u8)(0x80U | %3U);\n"
                        "        D_801936AA = %3U;\n"
                        "        D_80197B08 = 0;\n"
                        "        D_80196A9C[0] = %4U;\n"
                        "        D_80196A9C[1] = %5U;\n"
                        "        D_80196A9C[2] = %6U;\n"
                        "        D_80196A9C[3] = %7U;\n"
                        "    }\n"
                        "}\n")
                    .arg(goth)
                    .arg(chaos)
                    .arg(startLoc)
                    .arg(scrollX)
                    .arg(scrollY)
                    .arg(cursorX)
                    .arg(cursorY)
                    .toLatin1();
            manifest.newCampaign = true;
        }

        addTransform(
            composer, "builtin:event_vm:decls", vmUnit, {},
            {{"s32 story_event_run_program(s32 program)",
              forwardDecls + "s32 story_event_run_program(s32 program)"}});
        addTransform(
            composer, "builtin:event_vm:opcodes", vmUnit, "story_event_run_program",
            {{"switch ((u8) ((volatile struct EventInstruction *)&frame.instruction)->opcode) {",
              "switch ((u8) ((volatile struct EventInstruction *)&frame.instruction)->opcode) {\n" +
                  switchCases}});
        addAppendix(composer, "builtin:event_vm:impl", vmUnit, std::move(appendix));
    }

    // -------------------------------------------------------------------------
    // 3. Scene Logic (ovl_14/cutscene_script_vm.c + 0029a4c0/cutscene_actor_draw_motion_and_dialogue.c)
    //    Compiles tagged 0x8E/0x8F story flags & sprite motion directly into ovl_14!
    //    Zero permanent 4 MiB RAM used (lc_scene_sprite_motion[30] lives in ovl_14 BSS).
    // -------------------------------------------------------------------------
    if (options.sceneLogic) {
        const QString vmUnit = "src/overlays/descriptor_14/cutscene_script_vm.c";
        const QString drawUnit = "src/lib/loader_0029a4c0/cutscene_actor_draw_motion_and_dialogue.c";

        addTransform(
            composer, "builtin:scene_logic:decls", vmUnit, {},
            {{"s32 func_00284288(void)",
              "extern int lc_scene_flag_get(int id);\n"
              "extern void lc_scene_flag_set(int id, int unused, int value);\n"
              "extern void cutscene_actor_update_all(void);\n"
              "static void lc_scene_sprite_cancel(int slot);\n"
              "static void lc_scene_sprite_command(u32 command, u32 value);\n"
              "static int lc_scene_sprite_busy(int slot);\n"
              "void lc_scene_sprites_update(void);\n"
              "s32 func_00284288(void)"}});

        addTransform(
            composer, "builtin:scene_logic:vm_hooks", vmUnit, "func_00284288",
            {{"        command_result = -0x64;\n"
              "        switch (command) {",
              "        command_result = -0x64;\n"
              "        if (command == 0x46 || (command == 0x63 && words[10] == (s32)0xffffffffU))\n"
              "            lc_scene_sprite_cancel(words[1] & 255);\n"
              "        if (command == 0x66) lc_scene_sprite_cancel(words[1]);\n"
              "        if (command == 0x7d) lc_scene_sprite_cancel(-1);\n"
              "        switch (command) {"},
             {"        case 0x8F:\n"
              "            scan_mode = 1;\n"
              "            command_result = event_flag_test(\n"
              "                (s16) (((&stream[cursor])[3]) + 0xAA));\n"
              "            break;",
              "        case 0x8F:\n"
              "            scan_mode = 1;\n"
              "            if (((u32)words[3] & 0xffff0000U) == 0x4c430000U)\n"
              "                command_result = lc_scene_flag_get(words[3] & 0xffffU);\n"
              "            else if (((u32)words[3] & 0xffff0000U) == 0x4c4d0000U)\n"
              "                command_result = lc_scene_sprite_busy(words[3] & 0xffffU);\n"
              "            else\n"
              "                command_result = event_flag_test(\n"
              "                    (s16) (((&stream[cursor])[3]) + 0xAA));\n"
              "            break;"},
             {"        case 0x8E:\n"
              "            cursor += 2;\n"
              "            break;",
              "        case 0x8E:\n"
              "            if (command == 0x8E && ((u32)words[1] & 0xffff0000U) == 0x4c430000U) {\n"
              "                u32 lc_flag = (u32)words[1] & 0xffffU;\n"
              "                u32 lc_op = (u32)words[2];\n"
              "                if (lc_flag < 768U && lc_op < 3U)\n"
              "                    lc_scene_flag_set((int)lc_flag, 0, lc_op == 2U ? !lc_scene_flag_get((int)lc_flag) : (int)lc_op);\n"
              "            }\n"
              "            if (command == 0x8E) lc_scene_sprite_command((u32)words[1], (u32)words[2]);\n"
              "            cursor += 2;\n"
              "            break;"}});

        addAppendix(
            composer, "builtin:scene_logic:sprites_impl", vmUnit,
            "typedef struct LcSceneSprite {\n"
            "    u8 pose[0x24];\n"
            "    s32 x, y;\n"
            "} LcSceneSprite;\n"
            "typedef struct LcSceneSpriteMotion {\n"
            "    CutsceneSceneManager *owner;\n"
            "    LcSceneSprite *record;\n"
            "    s32 from_x, from_y, to_x, to_y, duration, elapsed, last_x, last_y;\n"
            "} LcSceneSpriteMotion;\n"
            "static LcSceneSpriteMotion lc_scene_sprite_motion[30];\n"
            "static void lc_scene_sprite_cancel(int slot) {\n"
            "    int i;\n"
            "    for (i = 0; i < 30; ++i) if (slot < 0 || slot == i) {\n"
            "        lc_scene_sprite_motion[i].record = 0;\n"
            "        lc_scene_sprite_motion[i].duration = 0;\n"
            "    }\n"
            "}\n"
            "static LcSceneSprite *lc_scene_sprite_record(int slot) {\n"
            "    if (slot < 0 || slot >= 30 || !g_cutscene_scene_manager) return 0;\n"
            "    return (LcSceneSprite *)g_cutscene_scene_manager->edge_records[slot];\n"
            "}\n"
            "static void lc_scene_sprite_command(u32 command, u32 value) {\n"
            "    int slot = (int)(command & 0xffffU);\n"
            "    u32 kind = command & 0xffff0000U;\n"
            "    LcSceneSprite *record = lc_scene_sprite_record(slot);\n"
            "    LcSceneSpriteMotion *motion;\n"
            "    if (!record) return;\n"
            "    motion = &lc_scene_sprite_motion[slot];\n"
            "    if (kind == 0x4c500000U) {\n"
            "        lc_scene_sprite_cancel(slot);\n"
            "        record->x = (s32)value;\n"
            "    } else if (kind == 0x4c510000U) {\n"
            "        lc_scene_sprite_cancel(slot);\n"
            "        record->y = -(s32)value;\n"
            "    } else if (kind == 0x4c4d0000U) {\n"
            "        motion->owner = g_cutscene_scene_manager;\n"
            "        motion->record = record;\n"
            "        motion->to_x = (s32)value;\n"
            "        motion->duration = 0;\n"
            "    } else if (kind == 0x4c4e0000U && motion->owner == g_cutscene_scene_manager && motion->record == record) {\n"
            "        motion->to_y = -(s32)value;\n"
            "    } else if (kind == 0x4c540000U && motion->owner == g_cutscene_scene_manager && motion->record == record && value > 0U && value <= 1800U) {\n"
            "        motion->from_x = motion->last_x = record->x;\n"
            "        motion->from_y = motion->last_y = record->y;\n"
            "        motion->elapsed = 0;\n"
            "        motion->duration = (s32)value;\n"
            "    }\n"
            "}\n"
            "static int lc_scene_sprite_busy(int slot) {\n"
            "    LcSceneSprite *record = lc_scene_sprite_record(slot);\n"
            "    LcSceneSpriteMotion *motion;\n"
            "    if (!record) return 0;\n"
            "    motion = &lc_scene_sprite_motion[slot];\n"
            "    return motion->owner == g_cutscene_scene_manager && motion->record == record && motion->duration > 0;\n"
            "}\n"
            "void lc_scene_sprites_update(void) {\n"
            "    int i, x, y;\n"
            "    LcSceneSprite *record;\n"
            "    LcSceneSpriteMotion *motion;\n"
            "    cutscene_actor_update_all();\n"
            "    if (!g_cutscene_scene_manager || g_cutscene_scene_manager->field_1CB1) return;\n"
            "    for (i = 0; i < 30; ++i) {\n"
            "        motion = &lc_scene_sprite_motion[i];\n"
            "        if (!lc_scene_sprite_busy(i)) continue;\n"
            "        record = lc_scene_sprite_record(i);\n"
            "        ++motion->elapsed;\n"
            "        x = motion->from_x + (motion->to_x - motion->from_x) * motion->elapsed / motion->duration;\n"
            "        y = motion->from_y + (motion->to_y - motion->from_y) * motion->elapsed / motion->duration;\n"
            "        record->x += x - motion->last_x;\n"
            "        record->y += y - motion->last_y;\n"
            "        motion->last_x = x;\n"
            "        motion->last_y = y;\n"
            "        if (motion->elapsed >= motion->duration) motion->duration = 0;\n"
            "    }\n"
            "}\n");

        // Replace cutscene_actor_update_all() in 0029a4c0/func_002A0680 (0-byte growth!).
        addTransform(
            composer, "builtin:scene_logic:draw_decl", drawUnit, {},
            {{"void func_002A0680(void)",
              "extern void lc_scene_sprites_update(void);\n"
              "void func_002A0680(void)"}});
        addTransform(
            composer, "builtin:scene_logic:draw_hook", drawUnit, "func_002A0680",
            {{"    cutscene_actor_update_all();",
              "    lc_scene_sprites_update();"}});

        manifest.sceneLogic = true;
    }

    // -------------------------------------------------------------------------
    // 4. World Map Runtime (LCCAMPD2 -> 00040e80 + 00079730)
    //    DMA-loads LCCAMPD2 data pack to 0x801B0000 in world_map_init(), applies
    //    custom node positions/labels/names to D_801A7510[], and runs all routing,
    //    travel paging, icon selection, artwork, and resampled dot drawing in Wave A C.
    // -------------------------------------------------------------------------
    if (options.worldMapRuntime) {
        const QString evUnit = "src/engine/story_event_dispatch_and_army_actions.c";
        const QString ctrlUnit = "src/lib/loader_00079730/world_map_controller.c";
        const QString routeUnit = "src/lib/loader_00079730/world_map_routes_and_menu_helpers.c";
        const QString drawUnit = "src/lib/loader_00079730/world_map_markers_and_date.c";

        addTransform(
            composer, "builtin:world_map:event_road_set", evUnit, "world_map_set_path_flag",
            {{"    s32 index = number - 1;\n"
              "    u32 current = D_80196A81[index / 8];\n"
              "    s32 shift = index & 7;\n"
              "    s32 cleared = current & ~(1 << shift);\n"
              "\n"
              "    D_80196A81[index / 8] = cleared | (value << shift);",
              "    u32 bit = (u32)(number & 255U) - 1U;\n"
              "    if (bit < 40U) {\n"
              "        u8 *byte = &D_80196A81[bit >> 3];\n"
              "        u32 mask = 1U << (bit & 7U);\n"
              "        *byte ^= (*byte ^ (0U - (value & 1U))) & mask;\n"
              "    }"}});
        addTransform(
            composer, "builtin:world_map:event_road_get", evUnit, "world_map_test_path_flag",
            {{"    s32 bit = (u8)number - 1;\n"
              "\n"
              "    return (D_80196A81[bit / 8] >> (bit & 7)) & 1;",
              "    u32 bit = (u32)(number & 255U) - 1U;\n"
              "    if (bit < 40U) {\n"
              "        return (D_80196A81[bit >> 3] >> (bit & 7U)) & 1;\n"
              "    }\n"
              "    return 0;"}});

        addTransform(
            composer, "builtin:world_map:ctrl_decls", ctrlUnit, {},
            {{"void world_map_init(void)",
              "extern u8 lc_campaign_data_rom[];\n"
              "extern u8 lc_campaign_data_size[];\n"
              "extern void os_inval_dcache(void *, s32);\n"
              "extern void func_0002de50(u32, u8 *, u32);\n"
              "extern void lc_campaign_apply_nodes(void);\n"
              "extern void lc_campaign_prepare_road(void);\n"
              "extern int lc_campaign_more_road(void);\n"
              "void world_map_init(void)"}});

        addTransform(
            composer, "builtin:world_map:init", ctrlUnit, "world_map_init",
            {{"    D_80197AF8->buffer00 = resource_load_decompressed(0x01D91CF6);",
              "    os_inval_dcache((void *)0x801b0000U, (s32)(u32)lc_campaign_data_size);\n"
              "    func_0002de50((u32)lc_campaign_data_rom, (u8 *)0x801b0000U, (u32)lc_campaign_data_size);\n"
              "    lc_campaign_apply_nodes();\n"
              "    D_80197AF8->buffer00 = resource_load_decompressed(*(const u32 *)0x801b0014U);"}});

        addTransform(
            composer, "builtin:world_map:travel_paging", ctrlUnit, "world_map_update",
            {{"                    if (D_80197AF8->fieldE4 == 0) {\n"
              "                        /*\n"
              "                         * Build each edge once as source, nonzero x waypoints, destination and\n"
              "                         * a zero sentinel.\n"
              "                         */\n"
              "                        D_80197AF8->pathX[0] =\n"
              "                            (s16)(u16)D_801A7510[D_80197AF8->route[D_80197AF8->fieldE2] - 1].x;\n"
              "                        signedEdge = (s8)D_80197AF8->fieldE1;\n"
              "                        D_80197AF8->pathY[0] =\n"
              "                            (s16)D_801A7510[(D_80197AF8->route[D_80197AF8->fieldE2] - 1)].y;\n"
              "                        {\n"
              "                            s32 i;\n"
              "                            s16 edge;\n"
              "                            s16 px, py;\n"
              "                            /*\n"
              "                             * For a negative ID its complement is the magnitude minus one. Read\n"
              "                             * the seven x,y pairs in reverse order, skipping holes.\n"
              "                             */\n"
              "                            if (signedEdge < 0) {\n"
              "                                edge = (~signedEdge);\n"
              "                                for (i = 6; i >= 0; i--) {\n"
              "                                    px = ((u16 *)D_801A70B0)[edge * 14 + i * 2];\n"
              "                                    py = ((u16 *)D_801A70B0)[edge * 14 + i * 2 + 1];\n"
              "                                    if (((s16 *)D_801A70B0)[edge * 14 + i * 2]) {\n"
              "                                        D_80197AF8->pathX[pointCount] = px;\n"
              "                                        D_80197AF8->pathY[pointCount] = py;\n"
              "                                        pointCount++;\n"
              "                                    }\n"
              "                                }\n"
              "                                {\n"
              "                                    Loader79730State *const map = D_80197AF8;\n"
              "                                    map->pathX[pointCount] =\n"
              "                                        D_801A7510[map->route[map->fieldE2 + 1] - 1].x;\n"
              "                                    py = D_801A7510[map->route[map->fieldE2 + 1] - 1].y;\n"
              "                                    map->pathY[pointCount++] = py;\n"
              "                                }\n"
              "                            } else {\n"
              "                                /*\n"
              "                                 * Forward IDs start at one. Each table row has fourteen\n"
              "                                 * halfwords, two per point.\n"
              "                                 */\n"
              "                                edge = signedEdge - 1;\n"
              "                                for (i = 0; i < 7; i++) {\n"
              "                                    px = ((u16 *)D_801A70B0)[edge * 14 + i * 2];\n"
              "                                    py = ((u16 *)D_801A70B0)[edge * 14 + i * 2 + 1];\n"
              "                                    if (((s16 *)D_801A70B0)[edge * 14 + i * 2]) {\n"
              "                                        D_80197AF8->pathX[pointCount] = px;\n"
              "                                        D_80197AF8->pathY[pointCount] = py;\n"
              "                                        pointCount++;\n"
              "                                    }\n"
              "                                }\n"
              "                                {\n"
              "                                    Loader79730State *const map = D_80197AF8;\n"
              "                                    map->pathX[pointCount] =\n"
              "                                        D_801A7510[map->route[map->fieldE2 + 1] - 1].x;\n"
              "                                    py = D_801A7510[map->route[map->fieldE2 + 1] - 1].y;\n"
              "                                    map->pathY[pointCount++] = py;\n"
              "                                }\n"
              "                            }\n"
              "                            {\n"
              "                                Loader79730State *const sentinel = D_80197AF8;\n"
              "                                sentinel->pathX[pointCount] = 0;\n"
              "                                sentinel->pathY[pointCount] = 0;\n"
              "                            }\n"
              "                        }\n"
              "                    }",
              "                    if (D_80197AF8->fieldE4 == 0) {\n"
              "                        lc_campaign_prepare_road();\n"
              "                    }"},
             {"                    if (D_80197AF8->pathX[D_80197AF8->fieldE4 + 1] != 0) {\n"
              "                        D_80197AF8->radiusScale -= 1;\n"
              "                        break;\n"
              "                    }",
              "                    if (lc_campaign_more_road()) {\n"
              "                        D_80197AF8->radiusScale -= 1;\n"
              "                        break;\n"
              "                    }"}});

        addTransform(
            composer, "builtin:world_map:routes_decls", routeUnit, {},
            {{"static int func_0007d960(int index);",
              "int lc_campaign_road_open(int id);\n"
              "void lc_campaign_apply_nodes(void);\n"
              "void lc_campaign_prepare_road(void);\n"
              "int lc_campaign_more_road(void);\n"
              "int lc_campaign_location_icon(int id);\n"
              "int lc_campaign_icon_texture(int index, int state);\n"
              "static int func_0007d960(int index);"}});

        addTransform(
            composer, "builtin:world_map:weighted_route", routeUnit,
            "world_map_find_weighted_route",
            {{"    LoaderRouteSearch search;\n"
              "    u8 *out;\n"
              "    s32 i, j, best_distance;\n"
              "    u8 from, to;\n"
              "    s32 current;\n"
              "\n"
              "    /* 255 represents both a missing edge and an unreached node. */\n"
              "    for (i = 0; i < 40; i++) {\n"
              "        search.visited[i] = 0;\n"
              "        search.distance[i] = 255;\n"
              "        search.previous[i] = 255;\n"
              "        for (j = 39; j >= 0; j--) {\n"
              "            search.cost[i][j] = 255;\n"
              "        }\n"
              "    }\n"
              "    /* Each of the 31 rows has a source and up to four neighbors. A 0xFF ends the row. */\n"
              "    for (i = 0; i < 31; i++) {\n"
              "        const u8 *row = D_801A6890[i];\n"
              "        from = *row++;\n"
              "        if ((u8)world_map_get_node_kind(from)) {\n"
              "            for (j = 0; j < 4; j++) {\n"
              "                to = *row++;\n"
              "                if (to == 255) break;\n"
              "                /*\n"
              "                 * Both kinds must be nonzero. Each neighbor pair needs a path ID since the\n"
              "                 * bit reader subtracts one.\n"
              "                 */\n"
              "                if ((u8)world_map_get_node_kind(to) &&\n"
              "                    (u8)func_0007d960((u8)(world_map_find_signed_path(from, to) > 0 ?\n"
              "                        world_map_find_signed_path(from, to) : -world_map_find_signed_path(from, to)))) {\n"
              "                    /*\n"
              "                     * Charge 40 in both directions for an edge touching a kind 2 transit\n"
              "                     * node. Entering and leaving it can cost 80. The requested endpoints\n"
              "                     * are exempt.\n"
              "                     */\n"
              "                    if (((u8)world_map_get_node_kind(to) == 2 && ((to != start) & (to != end))) ||\n"
              "                        ((u8)world_map_get_node_kind(from) == 2 && ((from != start) & (from != end)))) {\n"
              "                        search.cost[from][to] = 40;\n"
              "                        search.cost[to][from] = 40;\n"
              "                    } else {\n"
              "                        search.cost[from][to] = 1;\n"
              "                        search.cost[to][from] = 1;\n"
              "                    }\n"
              "                }\n"
              "            }\n"
              "        }\n"
              "    }\n"
              "    /* Starting at 1 leaves room for at most 253 edge cost units below the sentinel 255. */\n"
              "    search.distance[start] = 1;\n"
              "    current = start;\n"
              "    do {\n"
              "        i = current;\n"
              "        search.visited[i] = 1;\n"
              "        best_distance = 255;\n"
              "        /* Scan in ascending order. Ties keep the first predecessor and first best index. */\n"
              "        for (j = 1; j < 40; j++) {\n"
              "            if (!search.visited[j]) {\n"
              "                if (search.cost[i][j] < 255 &&\n"
              "                    search.distance[i] + search.cost[i][j] < search.distance[j]) {\n"
              "                    search.distance[j] = search.distance[i] + search.cost[i][j];\n"
              "                    search.previous[j] = i;\n"
              "                }\n"
              "                if (search.distance[j] < best_distance) {\n"
              "                    best_distance = search.distance[j];\n"
              "                    current = j;\n"
              "                }\n"
              "            }\n"
              "        }\n"
              "    } while (best_distance < 255);\n"
              "    out = route;\n"
              "    i = 0;\n"
              "    /* Follow predecessors from end to start, then emit them in travel order. */\n"
              "    search.path[0] = end;\n"
              "    if (search.distance[end] != 255) {\n"
              "        do {\n"
              "            i++;\n"
              "            search.path[i] = search.previous[search.path[i - 1]];\n"
              "        } while (search.path[i] != start);\n"
              "        while (i >= 0) {\n"
              "            *out++ = search.path[i--];\n"
              "        }\n"
              "    }\n"
              "    *out = 0;",
              "    int distance[41], previous[41], seen[41], reverse[41];\n"
              "    int i, current, r, next, cost, best, n;\n"
              "    const u32 count = *(const u32 *)0x801b0000U;\n"
              "    const u8 (*roads)[2] = (const u8 (*)[2])0x801b0080U;\n"
              "    *route = 0;\n"
              "    if (start < 1 || start > 40 || end < 1 || end > 40 ||\n"
              "        !world_map_get_node_kind(start) || !world_map_get_node_kind(end))\n"
              "        return;\n"
              "    if (start == end) {\n"
              "        route[0] = start;\n"
              "        route[1] = 0;\n"
              "        return;\n"
              "    }\n"
              "    for (i = 0; i <= 40; ++i) {\n"
              "        distance[i] = 255;\n"
              "        previous[i] = 0;\n"
              "        seen[i] = 0;\n"
              "    }\n"
              "    distance[start] = 1;\n"
              "    for (;;) {\n"
              "        current = 0;\n"
              "        best = 255;\n"
              "        for (i = 1; i <= 40; ++i)\n"
              "            if (!seen[i] && distance[i] < best) {\n"
              "                current = i;\n"
              "                best = distance[i];\n"
              "            }\n"
              "        if (!current) break;\n"
              "        seen[current] = 1;\n"
              "        for (r = 0; r < (int)count; ++r) {\n"
              "            next = roads[r][0] == current ? roads[r][1]\n"
              "                   : roads[r][1] == current ? roads[r][0] : 0;\n"
              "            if (!next || !world_map_get_node_kind(next) || !lc_campaign_road_open(r + 1))\n"
              "                continue;\n"
              "            cost = ((current != start && current != end && world_map_get_node_kind(current) == 2) ||\n"
              "                    (next != start && next != end && world_map_get_node_kind(next) == 2)) ? 40 : 1;\n"
              "            if (distance[current] + cost < distance[next]) {\n"
              "                distance[next] = distance[current] + cost;\n"
              "                previous[next] = current;\n"
              "            }\n"
              "        }\n"
              "    }\n"
              "    if (distance[end] >= 255) return;\n"
              "    n = 0;\n"
              "    current = end;\n"
              "    while (current && n < 41) {\n"
              "        reverse[n++] = current;\n"
              "        if (current == start) break;\n"
              "        current = previous[current];\n"
              "    }\n"
              "    if (!current || n > 40) return;\n"
              "    while (n) *route++ = (u8)reverse[--n];\n"
              "    *route = 0;"}});

        addTransform(
            composer, "builtin:world_map:write_path_vis", routeUnit,
            "world_map_write_path_visibility",
            {{"    s32 index = number - 1;\n"
              "    s32 bits = D_80196A81[index / 8];\n"
              "    s32 shift = index & 7;\n"
              "    s32 cleared = bits & ~(1 << shift);\n"
              "\n"
              "    D_80196A81[index / 8] = cleared | (value << shift);",
              "    const u32 count = *(const u32 *)0x801b0000U;\n"
              "    const u8 *roadFlags = (const u8 *)0x801b001cU;\n"
              "    int flag, mask;\n"
              "    if (number < 1 || number > count) return;\n"
              "    flag = roadFlags[number - 1];\n"
              "    if (flag < 1 || flag > 40) return;\n"
              "    mask = 1 << ((flag - 1) & 7);\n"
              "    D_80196A81[(flag - 1) >> 3] = (u8)((D_80196A81[(flag - 1) >> 3] & ~mask) | (value ? mask : 0));"}});

        addTransform(
            composer, "builtin:world_map:road_open_helper", routeUnit, "func_0007d960",
            {{"    int bitIndex = (index & 0xFF) - 1;\n"
              "\n"
              "    return (D_80196A81[bitIndex / 8] >> (bitIndex & 7)) & 1;",
              "    return lc_campaign_road_open(index & 0xFF);"}});

        addTransform(
            composer, "builtin:world_map:find_signed_path", routeUnit,
            "world_map_find_signed_path",
            {{"    s32 index;\n"
              "    /* Keeping the first endpoint on a local base reproduces the two table cursors. */\n"
              "    const u8 (*pairs)[2] = D_801A6954;\n"
              "\n"
              "    for (index = 0; index < 40; index++) {\n"
              "        if (first == pairs[index][0] && second == D_801A6954[index][1]) {\n"
              "            return index + 1;\n"
              "        }\n"
              "        if (first == D_801A6954[index][1] && second == pairs[index][0]) {\n"
              "            return -(index + 1);\n"
              "        }\n"
              "    }\n"
              "    return 0;",
              "    int r;\n"
              "    const u32 count = *(const u32 *)0x801b0000U;\n"
              "    const u8 (*roads)[2] = (const u8 (*)[2])0x801b0080U;\n"
              "    if (first < 1 || first > 40 || second < 1 || second > 40 || first == second) return 0;\n"
              "    for (r = 0; r < (int)count; ++r) {\n"
              "        if (roads[r][0] == first && roads[r][1] == second) return (s8)(r + 1);\n"
              "        if (roads[r][0] == second && roads[r][1] == first) return (s8)(-(r + 1));\n"
              "    }\n"
              "    return 0;"}});

        addAppendix(
            composer, "builtin:world_map:helpers_impl", routeUnit,
            "typedef struct { s16 x, y; } LcCampPt;\n"
            "typedef struct { s16 x, y; u16 labelId, pad; } LcCampNode;\n"
            "typedef struct { u8 palette[32], pixels[128]; } LcCampIconFrame;\n"
            "typedef struct { u32 castle; const LcCampIconFrame *active, *inactive; } LcCampIcon;\n"
            "typedef struct { u8 header[48]; const LcCampIcon *icons; u8 index[40]; } LcCampArt;\n"
            "static void *lc_orig_node_text[53];\n"
            "static u8 lc_orig_node_saved;\n"
            "static const u8 lc_icon_phases[4] = { 1, 1, 2, 2 };\n"
            "void lc_campaign_apply_nodes(void) {\n"
            "    const LcCampNode *nodes = (const LcCampNode *)0x801b17d0U;\n"
            "    const u32 nameDirAddr = *(const u32 *)0x801b0010U;\n"
            "    const char *const *nameDir = nameDirAddr ? (const char *const *)nameDirAddr : (const char *const *)0;\n"
            "    int i;\n"
            "    if (!lc_orig_node_saved) {\n"
            "        for (i = 0; i < 53; ++i) lc_orig_node_text[i] = D_801A7510[i].text;\n"
            "        lc_orig_node_saved = 1;\n"
            "    }\n"
            "    for (i = 0; i < 40; ++i) {\n"
            "        D_801A7510[i].x = nodes[i].x;\n"
            "        D_801A7510[i].y = nodes[i].y;\n"
            "        if (nameDir && nameDir[i])\n"
            "            D_801A7510[i].text = (void *)nameDir[i];\n"
            "        else if (nodes[i].labelId >= 1 && nodes[i].labelId <= 53)\n"
            "            D_801A7510[i].text = lc_orig_node_text[nodes[i].labelId - 1];\n"
            "    }\n"
            "}\n"
            "int lc_campaign_road_open(int id) {\n"
            "    const u32 count = *(const u32 *)0x801b0000U;\n"
            "    const u8 *roadFlags = (const u8 *)0x801b001cU;\n"
            "    const u8 (*roads)[2] = (const u8 (*)[2])0x801b0080U;\n"
            "    int flag;\n"
            "    if (id < 1 || id > (int)count) return 0;\n"
            "    if (!roads[id - 1][0] || !roads[id - 1][1]) return 0;\n"
            "    flag = roadFlags[id - 1];\n"
            "    if (flag) return (D_80196A81[(flag - 1) >> 3] >> ((flag - 1) & 7)) & 1;\n"
            "    return world_map_get_node_kind(roads[id - 1][0]) && world_map_get_node_kind(roads[id - 1][1]);\n"
            "}\n"
            "static void lc_campaign_travel_page(Loader79730State *ctx, int first) {\n"
            "    s16 *xs = ctx->pathX, *ys = ctx->pathY;\n"
            "    int signed_road = (s8)ctx->fieldE1;\n"
            "    int road = signed_road < 0 ? -signed_road : signed_road;\n"
            "    int route = ctx->fieldE2, from, to;\n"
            "    const u32 count = *(const u32 *)0x801b0000U;\n"
            "    const LcCampPt (*waypoints)[14] = (const LcCampPt (*)[14])0x801b0140U;\n"
            "    u32 *travelNext = (u32 *)0x801b0018U;\n"
            "    u32 cursor = first ? 0U : *travelNext;\n"
            "    int n, pts = 1, bends = 0, more = 0;\n"
            "    s16 x, y;\n"
            "    if (road < 1 || road > (int)count || route > 62) {\n"
            "        xs[0] = ys[0] = 0;\n"
            "        *travelNext = 14U;\n"
            "        return;\n"
            "    }\n"
            "    from = ctx->route[route];\n"
            "    to = ctx->route[route + 1];\n"
            "    if (from < 1 || from > 40 || to < 1 || to > 40) {\n"
            "        xs[0] = ys[0] = 0;\n"
            "        *travelNext = 14U;\n"
            "        return;\n"
            "    }\n"
            "    if (first) {\n"
            "        x = D_801A7510[from - 1].x;\n"
            "        y = D_801A7510[from - 1].y;\n"
            "    } else {\n"
            "        n = ctx->fieldE4;\n"
            "        if (n > 14) n = 0;\n"
            "        x = xs[n];\n"
            "        y = ys[n];\n"
            "    }\n"
            "    for (n = 0; n < 16; ++n) xs[n] = ys[n] = 0;\n"
            "    xs[0] = x; ys[0] = y;\n"
            "    if (!first) {\n"
            "        xs[1] = x; ys[1] = y; pts = 2;\n"
            "    }\n"
            "    while (cursor < 14U && bends < 7) {\n"
            "        n = signed_road < 0 ? 13 - (int)cursor : (int)cursor;\n"
            "        ++cursor;\n"
            "        if (!waypoints[road - 1][n].x) continue;\n"
            "        xs[pts] = waypoints[road - 1][n].x;\n"
            "        ys[pts] = waypoints[road - 1][n].y;\n"
            "        ++pts; ++bends;\n"
            "    }\n"
            "    for (n = (int)cursor; n < 14; ++n) {\n"
            "        int at = signed_road < 0 ? 13 - n : n;\n"
            "        if (waypoints[road - 1][at].x) more = 1;\n"
            "    }\n"
            "    if (!more) {\n"
            "        xs[pts] = D_801A7510[to - 1].x;\n"
            "        ys[pts] = D_801A7510[to - 1].y;\n"
            "        ++pts;\n"
            "        cursor = 14U;\n"
            "    }\n"
            "    xs[pts] = ys[pts] = 0;\n"
            "    *travelNext = cursor;\n"
            "    ctx->fieldE4 = first ? 0 : 1;\n"
            "}\n"
            "void lc_campaign_prepare_road(void) {\n"
            "    lc_campaign_travel_page(D_80197AF8, 1);\n"
            "}\n"
            "int lc_campaign_more_road(void) {\n"
            "    Loader79730State *ctx = D_80197AF8;\n"
            "    u32 current = ctx->fieldE4;\n"
            "    if (current >= 15U) return 0;\n"
            "    if (ctx->pathX[current + 1]) return 1;\n"
            "    if (*(const u32 *)0x801b0018U >= 14U) return 0;\n"
            "    lc_campaign_travel_page(ctx, 0);\n"
            "    return ctx->pathX[1] != 0;\n"
            "}\n"
            "int lc_campaign_location_icon(int id) {\n"
            "    const u32 artAddr = *(const u32 *)0x801b000cU;\n"
            "    const u8 *icons = (const u8 *)0x801b0004U;\n"
            "    if (id < 1 || id > 40) return 0;\n"
            "    if (artAddr) {\n"
            "        const LcCampArt *art = (const LcCampArt *)artAddr;\n"
            "        return (int)art->icons[art->index[id - 1]].castle;\n"
            "    }\n"
            "    return (icons[(id - 1) >> 3] >> ((id - 1) & 7)) & 1;\n"
            "}\n"
            "int lc_campaign_icon_texture(int index, int state) {\n"
            "    const u32 artAddr = *(const u32 *)0x801b000cU;\n"
            "    const LcCampArt *art;\n"
            "    const LcCampIcon *entry;\n"
            "    u32 tick, frame = 0U;\n"
            "    u16 height = 16U;\n"
            "    const LcCampIconFrame *fr;\n"
            "    if (!artAddr) return 0;\n"
            "    art = (const LcCampArt *)artAddr;\n"
            "    entry = &art->icons[art->index[index]];\n"
            "    tick = D_80197AF8->frame;\n"
            "    if (!entry->castle) {\n"
            "        if (state == 1) {\n"
            "            frame = ((u32)index + tick / 6U) % 3U;\n"
            "        } else {\n"
            "            u32 phase = tick % 90U;\n"
            "            frame = phase < 4U ? lc_icon_phases[phase] : 0U;\n"
            "            height = 13U;\n"
            "        }\n"
            "    }\n"
            "    fr = (state == 1 ? entry->active : entry->inactive) + frame;\n"
            "    world_map_load_paletted_tile((void *)fr->palette, (void *)fr->pixels, 16, height, 0);\n"
            "    return 1;\n"
            "}\n");

        addTransform(
            composer, "builtin:world_map:markers_decls", drawUnit, {},
            {{"void world_map_draw_nodes_and_markers(s32 left, s32 top)",
              "extern int lc_campaign_location_icon(int id);\n"
              "extern int lc_campaign_icon_texture(int index, int state);\n"
              "extern int lc_campaign_road_open(int id);\n"
              "void world_map_draw_nodes_and_markers(s32 left, s32 top)"}});

        addTransform(
            composer, "builtin:world_map:draw_nodes", drawUnit,
            "world_map_draw_nodes_and_markers",
            {{"            listed = 0;\n"
              "            for (j = 0; j < 10; j++) {\n"
              "                if (list.values[j] - 1 == i) {\n"
              "                    listed++;\n"
              "                    break;\n"
              "                }\n"
              "            }",
              "            listed = lc_campaign_location_icon(i + 1);"},
             {"                world_map_load_paletted_tile(palette, image, 16, 16, 0);",
              "                if (!lc_campaign_icon_texture(i, 1))\n"
              "                    world_map_load_paletted_tile(palette, image, 16, 16, 0);"},
             {"                    world_map_load_paletted_tile(palette, image, 16, height, 0);",
              "                    if (!lc_campaign_icon_texture(i, 2))\n"
              "                        world_map_load_paletted_tile(palette, image, 16, height, 0);"}});

        addTransform(
            composer, "builtin:world_map:draw_paths", drawUnit, "world_map_draw_paths",
            {{"    s32 pair, i, end;\n"
              "    s32 start;\n"
              "    u16 *points;\n"
              "    world_map_load_paletted_tile(D_80197AF8->buffer04 + 0xA0, D_80197AF8->buffer04 + 0x4C0, 16, 6, 0);\n"
              "    for (pair = 0; pair < 40; pair++) {\n"
              "        Loader79730Path *path;\n"
              "        points = D_801A70B0[pair];\n"
              "        if (D_80197AF8->path.active && D_80197AF8->path.pair - 1 == pair) {\n"
              "            path = &D_80197AF8->path;\n"
              "            if (path->reverse) {\n"
              "                /*\n"
              "                 * Reverse scanning assumes a nonzero x at or below step. There is no lower\n"
              "                 * bound test.\n"
              "                 */\n"
              "                while (!points[path->step * 2]) path->step--;\n"
              "                /*\n"
              "                 * Both reverse ranges include step. Revealing keeps the high end of the\n"
              "                 * row.\n"
              "                 */\n"
              "                if (path->visible) { start = path->step; end = 6; }\n"
              "                else { start = 0; end = path->step; }\n"
              "            } else {\n"
              "                /*\n"
              "                 * Forward scanning stops at slot 6. Hiding starts just beyond the current\n"
              "                 * step.\n"
              "                 */\n"
              "                while (!points[path->step * 2] && path->step != 6) path->step++;\n"
              "                if (path->visible) { start = 0; end = path->step; }\n"
              "                else { start = path->step + 1; end = 6; }\n"
              "            }\n"
              "            i = start;\n"
              "            points += i * 2;\n"
              "            for (; i <= end; i++) {\n"
              "                s16 dx = *points++;\n"
              "                s16 dy = *points++;\n"
              "                /*\n"
              "                 * Drawing ends at the first hole in this range. Travel collects later\n"
              "                 * nonzero points too.\n"
              "                 */\n"
              "                if (!dx) break;\n"
              "                world_map_draw_tile(dx + x, dy + y, 5);\n"
              "            }\n"
              "        } else if ((D_80196A81[pair / 8] >> (pair & 7)) & 1) {\n"
              "            /* The permanent enable bit selects the full row outside its animation. */\n"
              "            for (i = 0; i < 7; i++) {\n"
              "                s16 dx = *points++;\n"
              "                s16 dy = *points++;\n"
              "                if (!dx) break;\n"
              "                world_map_draw_tile(dx + x, dy + y, 5);\n"
              "            }\n"
              "        }\n"
              "    }",
              "    const u32 count = *(const u32 *)0x801b0000U;\n"
              "    const u8 (*roads)[2] = (const u8 (*)[2])0x801b0080U;\n"
              "    const u32 *offsets = (const u32 *)0x801b1640U;\n"
              "    const s16 (*pts)[2] = (const s16 (*)[2])0x801b1910U;\n"
              "    int r, active, phase, reverse, opening;\n"
              "    u32 n, begin, end, cut;\n"
              "    active = D_80197AF8->path.active ? (u8)D_80197AF8->path.pair : 0;\n"
              "    phase = D_80197AF8->path.step;\n"
              "    if (phase < 0) phase = 0;\n"
              "    if (phase > 6) phase = 6;\n"
              "    reverse = D_80197AF8->path.reverse != 0;\n"
              "    opening = D_80197AF8->path.visible != 0;\n"
              "    world_map_load_paletted_tile(D_80197AF8->buffer04 + 0xA0, D_80197AF8->buffer04 + 0x4C0, 16, 6, 0);\n"
              "    for (r = 0; r < (int)count; ++r) {\n"
              "        if (!roads[r][0] || !roads[r][1]) continue;\n"
              "        begin = offsets[r];\n"
              "        end = offsets[r + 1];\n"
              "        if (active == r + 1) {\n"
              "            cut = begin + ((end - begin) * (u32)(phase + 1) + 6U) / 7U;\n"
              "            if (reverse && opening)\n"
              "                cut = begin + ((end - begin) * (u32)phase) / 7U;\n"
              "            if (opening != reverse) end = cut;\n"
              "            else begin = cut;\n"
              "        } else if (!lc_campaign_road_open(r + 1)) {\n"
              "            continue;\n"
              "        }\n"
              "        for (n = begin; n < end; ++n)\n"
              "            world_map_draw_tile(x + pts[n][0], y + pts[n][1], 5);\n"
              "    }"}});

        manifest.worldMapRuntime = true;
    }

    // -------------------------------------------------------------------------
    // 5. Mission Runtime (ovl_03 exit, ovl_07 victory, 00171ea0 briefing, 00286bd0 titles)
    //    Zero resident RAM used; D_801E7D62 and stage_is_boss_defeated bind symbolically!
    // -------------------------------------------------------------------------
    if (options.needsMissionRuntime) {
        const QString ctrlUnit = "src/overlays/descriptor_03/stage_map_controller_and_dialogue.c";
        addTransform(
            composer, "builtin:mission_runtime:exit_decls", ctrlUnit, {},
            {{"static inline u16 select_command(void)",
              "typedef struct LcModeFrame {\n"
              "    const struct LcModeFrame *parent;\n"
              "    u16 mode;\n"
              "} LcModeFrame;\n"
              "extern volatile u16 D_801E7D62;\n"
              "extern volatile u8 D_801936A8;\n"
              "extern volatile u16 D_8018F1A0;\n"
              "extern volatile u16 D_8018F1A2;\n"
              "extern const LcModeFrame *volatile D_800C4BBC;\n"
              "static inline u16 select_command(void)"}});
        addTransform(
            composer, "builtin:mission_runtime:exit_hook", ctrlUnit, {},
            {{"static inline u16 select_command(void)\n"
              "{\n"
              "    if (!D_800E810E) {",
              "static inline u16 select_command(void)\n"
              "{\n"
              "    if (D_801AB84C == -2 &&\n"
              "        (D_801E7D62 & 0xFF00U) == 0x0300U &&\n"
              "        !D_801936A8 && !D_8018F1A0 &&\n"
              "        D_8018F1A2 == 0x8005U) {\n"
              "        const LcModeFrame *lc_frame = D_800C4BBC;\n"
              "        if (lc_frame && lc_frame->parent && lc_frame->parent->mode == 5U)\n"
              "            return 0xFFFE;\n"
              "        return 0x8005;\n"
              "    }\n"
              "    if (!D_800E810E) {"}});
        manifest.missionRuntime = true;
    }

    if (options.customMissionVictory) {
        const auto tables = buildMissionObjectiveTables(project);
        QByteArray rulesBytes, briefBytes;
        for (int k = 0; k < tables.rules.size(); ++k) {
            if (k) { rulesBytes += ','; briefBytes += ','; }
            rulesBytes += QByteArray::number(u8(tables.rules, k));
            briefBytes += QByteArray::number(u8(tables.briefingObjectives, k));
        }

        const QString evUnit = "src/overlays/descriptor_07/stage_map_events_and_outcomes.c";
        addTransform(
            composer, "builtin:mission_runtime:victory_decl", evUnit, {},
            {{"extern f32 D_801F0D80;",
              "extern f32 D_801F0D80;\nstatic s32 lc_authored_mission_victory(void);"}});
        addTransform(
            composer, "builtin:mission_runtime:victory_call", evUnit, "func_001390F0",
            {{"event_state = stage_is_boss_defeated();",
              "event_state = lc_authored_mission_victory();"}});
        addAppendix(
            composer, "builtin:mission_runtime:victory_impl", evUnit,
            "static const u8 lc_mission_rules[" + QByteArray::number(MissionTables::keyCount) +
                "] = { " + rulesBytes + " };\n"
            "static s32 lc_authored_mission_victory(void) {\n"
            "    const u32 key = D_8018F481;\n"
            "    const u32 objective = key < sizeof(lc_mission_rules) ? lc_mission_rules[key] : 0U;\n"
            "    s32 res;\n"
            "    if (objective & 128U) {\n"
            "        D_8018F481 = (u8)(objective & 127U);\n"
            "        res = stage_is_boss_defeated();\n"
            "        D_8018F481 = (u8)key;\n"
            "        return res;\n"
            "    }\n"
            "    if (!objective) return stage_is_boss_defeated();\n"
            "    if (objective > (u32)D_801F1070) return 0;\n"
            "    return (g_stage_site_records[objective - 1U].field_06[23] & 6U) == 2U;\n"
            "}\n");

        const QString ovUnit = "src/overlays/scenario/loader_00171ea0/stage_map_site_overview.c";
        addTransform(
            composer, "builtin:mission_runtime:briefing_decl", ovUnit, {},
            {{"extern u8 D_8018F481;",
              "extern u8 D_8018F481;\n"
              "extern s32 D_801F1070;\n"
              "static s32 lc_authored_mission_briefing_site(void);"}});
        addTransform(
            composer, "builtin:mission_runtime:briefing_target", ovUnit,
            "stage_map_get_site_overview_target",
            {{"func_0012EA80(stage_site_find_boss_location(), position);",
              "func_0012EA80(lc_authored_mission_briefing_site(), position);"}});
        addTransform(
            composer, "builtin:mission_runtime:briefing_msg", ovUnit,
            "stage_map_show_site_overview_message",
            {{"    default:\n"
              "        stage_site_dispatch_with_owner_faction((u16)stage_site_find_boss_location());",
              "    default:\n"
              "        stage_site_dispatch_with_owner_faction((u16)lc_authored_mission_briefing_site());"}});
        addAppendix(
            composer, "builtin:mission_runtime:briefing_impl", ovUnit,
            "static const u8 lc_brief_rules[" + QByteArray::number(MissionTables::keyCount) +
                "] = { " + rulesBytes + " };\n"
            "static const u8 lc_brief_obj[" + QByteArray::number(MissionTables::keyCount) +
                "] = { " + briefBytes + " };\n"
            "static s32 lc_authored_mission_briefing_site(void) {\n"
            "    const u32 key = D_8018F481;\n"
            "    const u32 count = (u32)D_801F1070;\n"
            "    const MapUnit *squad = g_map_unit_ptrs[30];\n"
            "    u32 objective;\n"
            "    if (key >= sizeof(lc_brief_rules) || !lc_brief_rules[key])\n"
            "        return stage_site_find_boss_location();\n"
            "    if (squad && (squad->flags & MAP_UNIT_FLAG_WAKEABLE)) {\n"
            "        const s32 site = stage_site_find_boss_location();\n"
            "        if ((u32)site < count) return site;\n"
            "    }\n"
            "    if (!count) return -1;\n"
            "    objective = lc_brief_obj[key];\n"
            "    return (objective && objective <= count) ? (s32)(objective - 1U) : 0;\n"
            "}\n");

        const QString titleUnit = "src/lib/cutscene_load_mission_title_and_digits.c";
        addTransform(
            composer, "builtin:mission_runtime:titles_decl", titleUnit, {},
            {{"extern u8 D_801936AB;",
              "extern u8 D_801936AB;\nextern u8 lc_mission_titles_key[];"}});
        addTransform(
            composer, "builtin:mission_runtime:titles_key", titleUnit, "func_002893E4",
            {{"keys = resource_dma_read(buffer, 0x01890C90);",
              "keys = resource_dma_read(buffer, (u32)lc_mission_titles_key);"}});
    }

    // -------------------------------------------------------------------------
    // 6. Mission Tables (LCMSTBL1 v2 -> unsigned ESET selector & 133-entry model scan in ovl_03;
    //    all symbol rebinds for g_map_resources/D_801E7E10/D_801E8134/D_801E8240 run via rebindExternalSymbols)
    // -------------------------------------------------------------------------
    if (options.relocateMissionTables) {
        addTransform(
            composer, "builtin:mission_tables:unsigned_resource",
            "src/overlays/descriptor_03/stage_map_controller_and_dialogue.c", "func_000ebbb0",
            {{"image = g_map_resources[D_800E7A30.unk88].resource;",
              "image = (u8)g_map_resources[D_800E7A30.unk88].resource;"}});
        addTransform(
            composer, "builtin:mission_tables:model_scan",
            "src/overlays/descriptor_03/stage_map_scene_setup.c", "func_000ED530",
            {{"for (mapIndex = 0; mapIndex < 69; mapIndex++)",
              QString("for (mapIndex = 0; mapIndex < %1; mapIndex++)")
                  .arg(MissionTables::keyCount)
                  .toLatin1()}});
        manifest.missionTables = true;
    }

    // -------------------------------------------------------------------------
    // 7. Battlefield Loaders (LC08FLDS v4/v5 -> 5 symbolic resource root keys in ovl_03 & 002ae3c0;
    //    D_8018F810 model table rebinds cleanly via rebindExternalSymbols)
    // -------------------------------------------------------------------------
    if (options.relocatedBattlefieldRoots) {
        const QString ctrlUnit = "src/overlays/descriptor_03/stage_map_controller_and_dialogue.c";
        const QString setupUnit = "src/overlays/descriptor_03/stage_map_scene_setup.c";
        const QString updUnit = "src/overlays/descriptor_03/stage_map_scene_update_and_draw.c";
        const QString briefUnit = "src/lib/dispatcher_002ae3c0/cutscene_map_view_and_transitions.c";

        addTransform(
            composer, "builtin:bf_loaders:ctrl_decls", ctrlUnit, {},
            {{"void func_000ebbb0(int slot)",
              "extern u8 lc_bf_root_1[], lc_bf_root_2[], lc_bf_root_3[];\n"
              "void func_000ebbb0(int slot)"}});
        addTransform(
            composer, "builtin:bf_loaders:ctrl_keys", ctrlUnit, "func_000ebbb0",
            {{"0x02091E8C", "(u32)lc_bf_root_3"},
             {"0x020712EA", "(u32)lc_bf_root_1", true},
             {"0x02092506", "(u32)lc_bf_root_2"}});

        addTransform(
            composer, "builtin:bf_loaders:setup_decls", setupUnit, {},
            {{"void func_000ED530(int slot)",
              "extern u8 lc_bf_root_0[], lc_bf_root_2[];\n"
              "void func_000ED530(int slot)"}});
        addTransform(
            composer, "builtin:bf_loaders:setup_keys", setupUnit, "func_000ED530",
            {{"0x01E39DCE", "(u32)lc_bf_root_0", true},
             {"0x02092506", "(u32)lc_bf_root_2"}});

        addTransform(
            composer, "builtin:bf_loaders:exit_decls", updUnit, {},
            {{"void func_000f039c(int slot)",
              "extern u8 lc_bf_root_0[], lc_bf_root_2[];\n"
              "void func_000f039c(int slot)"}});
        addTransform(
            composer, "builtin:bf_loaders:exit_keys", updUnit, "func_000f039c",
            {{"0x1E39DCE", "(u32)lc_bf_root_0"},
             {"0x2092506", "(u32)lc_bf_root_2"}});

        addTransform(
            composer, "builtin:bf_loaders:brief_decls", briefUnit, {},
            {{"#include \"game/resource_dispatcher.h\"",
              "#include \"game/resource_dispatcher.h\"\nextern u8 lc_bf_root_4[];"}});
        addTransform(
            composer, "builtin:bf_loaders:brief_key", briefUnit, {},
            {{"cutscene_load_archive_entry(0x018BD022,",
              "cutscene_load_archive_entry((u32)lc_bf_root_4,"}});

        manifest.battlefieldLoaders = true;
    }

    // -------------------------------------------------------------------------
    // 8. Boss-less / Edited-Scenario Site Panel Safety Guard
    //    When a New Campaign or edited scenario omits or moves unit 30 off a
    //    stronghold, stage_site_find_boss_location() returns -1 (u16 0xFFFF).
    //    Retail stage_site_dispatch_with_owner_faction() reads D_801951B0[0xFFFF]
    //    OOB and retail stage_site_update_panel() marks slot 2 deleted without
    //    returning, registering orphaned panels on a freed slot (TLB crash).
    // -------------------------------------------------------------------------
    const auto priorManifest = ShiftableManifest::read(project.rom());
    if (hasCampaign || options.needsMissionRuntime || options.expandedArmies ||
        options.independentScenarioMembers ||
        (project.scenarios() && project.scenarios()->modified()) ||
        (priorManifest && priorManifest->stageSiteBounds.value_or(false))) {
        manifest.stageSiteBounds = true;
        addTransform(
            composer, "builtin:stage_site:dispatch_bounds",
            "src/overlays/descriptor_07/stage_unit_and_site_services.c",
            "stage_site_dispatch_with_owner_faction",
            {{"    scenario = D_8018F481;\n    site_id = (u16)site;",
              "    scenario = D_8018F481;\n"
              "    site_id = (u16)site;\n"
              "    if ((u32)site_id >= (u32)D_801F1070) {\n"
              "        return;\n"
              "    }"}});
        addTransform(
            composer, "builtin:stage_site:panel_uaf_guard",
            "src/overlays/scenario/loader_00171ea0/stage_site_panel.c",
            "stage_site_update_panel",
            {{"    } else {\n"
              "        D_800E7A30.flags2 |= 2;\n"
              "    }",
              "    } else {\n"
              "        if (D_8021AA70->label_panel != 0) {\n"
              "            func_00052284(D_8021AA70->label_panel);\n"
              "            func_00052284(D_8021AA70->image_panel);\n"
              "            D_8021AA70->label_panel = 0;\n"
              "            D_8021AA70->image_panel = 0;\n"
              "        }\n"
              "        func_00172364();\n"
              "        D_80214E84 = 0;\n"
              "        D_800E7A30.flags2 |= 2;\n"
              "        return;\n"
              "    }"}});
    }
}

bool syncShiftedRetailMissionTables(const QByteArray &liveImage, ShiftableComposer &composer,
                                    ShiftableManifest &manifest, bool relocateMissionTables) {
    const auto scopes = composer.touchedScopes();
    const bool shifted00040e80 = scopes.contains("slab:cold-boot-loader-00040e80");
    const bool shiftedOvl07 = scopes.contains("ovl_07");
    if (!shifted00040e80 && !shiftedOvl07)
        return false;

    bool addedTransform = false;

    if (shifted00040e80 && liveImage.size() >= 0x654a0 + 69 * 9) {
        const QByteArray retail = acceptedRomBytes(0x654a0, 69 * 9);
        const QByteArray live = liveImage.mid(0x654a0, 69 * 9);
        bool diff = false;
        for (int k = 0; k < 69; ++k) {
            const QByteArray lr = live.mid(k * 9, 9);
            if (lr != retail.mid(k * 9, 9)) {
                manifest.retailMissionTableRows.insert(QString("0:%1").arg(k), lr);
                diff = true;
            }
        }
        if (diff && !relocateMissionTables) {
            auto formatScenario = [](const QByteArray &buf) {
                QByteArray out = "MapResourceEntry g_map_resources[] = {\n";
                for (int k = 0; k < 69; ++k) {
                    const int o = k * 9;
                    out += QString("    { %1, %2, %3, %4, { %5, %6 }, %7, %8, %9 },\n")
                               .arg(int(u8(buf, o + 0)))
                               .arg(int(u8(buf, o + 1)))
                               .arg(int(u8(buf, o + 2)))
                               .arg(int(u8(buf, o + 3)))
                               .arg(int(qint8(u8(buf, o + 4))))
                               .arg(int(qint8(u8(buf, o + 5))))
                               .arg(int(qint8(u8(buf, o + 6))))
                               .arg(int(qint8(u8(buf, o + 7))))
                               .arg(int(qint8(u8(buf, o + 8))))
                               .toLatin1();
                }
                out += "};";
                return out;
            };
            addTransform(composer, "builtin:retail_mission_tables:scenario",
                         "src/engine/panel_list_wrappers_and_texture_rects.c", {},
                         {{formatScenario(retail), formatScenario(live)}});
            addedTransform = true;
        }
    }

    if (shiftedOvl07 && liveImage.size() >= 0x13c980 + 67 * 12) {
        const QByteArray retailWorld = acceptedRomBytes(0x13c550, 67 * 12);
        const QByteArray liveWorld = liveImage.mid(0x13c550, 67 * 12);
        const QByteArray retailBound = acceptedRomBytes(0x13c874, 67 * 4);
        const QByteArray liveBound = liveImage.mid(0x13c874, 67 * 4);
        const QByteArray retailCam = acceptedRomBytes(0x13c980, 67 * 12);
        const QByteArray liveCam = liveImage.mid(0x13c980, 67 * 12);
        bool diffWorld = false, diffBound = false, diffCam = false;
        for (int k = 0; k < 67; ++k) {
            if (const QByteArray r = liveWorld.mid(k * 12, 12); r != retailWorld.mid(k * 12, 12)) {
                manifest.retailMissionTableRows.insert(QString("1:%1").arg(k), r);
                diffWorld = true;
            }
            if (const QByteArray r = liveBound.mid(k * 4, 4); r != retailBound.mid(k * 4, 4)) {
                manifest.retailMissionTableRows.insert(QString("2:%1").arg(k), r);
                diffBound = true;
            }
            if (const QByteArray r = liveCam.mid(k * 12, 12); r != retailCam.mid(k * 12, 12)) {
                manifest.retailMissionTableRows.insert(QString("3:%1").arg(k), r);
                diffCam = true;
            }
        }
        if ((diffWorld || diffBound || diffCam) && !relocateMissionTables) {
            QVector<ShiftableAnchoredEdit> edits;
            if (diffWorld) {
                auto formatWorld = [](const QByteArray &buf) {
                    QByteArray out = "StageMapParameters D_801E7E10[67] = {\n";
                    for (int k = 0; k < 67; ++k) {
                        const int o = k * 12;
                        out += QString("    { { %1, %2, %3 }, { %4, %5 }, %6, %7, %8, %9, %10, %11 },\n")
                                   .arg(u8(buf, o + 0))
                                   .arg(u8(buf, o + 1))
                                   .arg(u8(buf, o + 2))
                                   .arg(u8(buf, o + 3))
                                   .arg(u8(buf, o + 4))
                                   .arg(u8(buf, o + 5))
                                   .arg(u8(buf, o + 6))
                                   .arg(u8(buf, o + 7))
                                   .arg(u8(buf, o + 8))
                                   .arg(u8(buf, o + 9))
                                   .arg(u16(buf, o + 10))
                                   .toLatin1();
                    }
                    out += "};";
                    return out;
                };
                edits.append({formatWorld(retailWorld), formatWorld(liveWorld)});
            }
            auto formatU8Array = [](const char *decl, const QByteArray &buf) {
                QByteArray out = QByteArray(decl) + " = {\n";
                for (int i = 0; i < buf.size(); i += 12) {
                    out += "    ";
                    const int end = std::min(i + 12, int(buf.size()));
                    for (int j = i; j < end; ++j) {
                        if (j > i) out += ' ';
                        out += QByteArray::number(int(u8(buf, j))) + ',';
                    }
                    out += '\n';
                }
                out += "};";
                return out;
            };
            if (diffBound)
                edits.append({formatU8Array("u8 D_801E8134[268]", retailBound),
                              formatU8Array("u8 D_801E8134[268]", liveBound)});
            if (diffCam)
                edits.append({formatU8Array("u8 D_801E8240[804]", retailCam),
                              formatU8Array("u8 D_801E8240[804]", liveCam)});
            addTransform(composer, "builtin:retail_mission_tables:ovl07",
                         "src/overlays/descriptor_07/stage_map_commands_and_routes.c", {},
                         std::move(edits));
            addedTransform = true;
        }
    }
    return addedTransform;
}

} // namespace lordly
