#include "rebuild/shiftable_wave_a.h"
#include "engine/day_night_transforms.h"
#include "engine/project.h"
#include "engine/weapon_status.h"
#include <QByteArray>
#include <QStringList>
#include <cmath>

namespace lordly {
namespace {

int ruleCycle(int percent) { return int(std::round(18000.0 / percent)); }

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

} // namespace

QString waveARuleScope(const QString &name) {
    if (name == "clock")
        return QStringLiteral("slab:cold-boot-loader-00040e80");
    if (name == "fatigue" || name == "recovery" || name == "restHealing" ||
        name == "goth" || name == "soldierPopulation" || name == "soldierMinimum" ||
        name.startsWith("deployment"))
        return QStringLiteral("ovl_07");
    if (name == "tactics" || name == "elements" || name == "weapons" ||
        name == "resistance" || name == "alignmentCap" ||
        name == "statusSleep" || name == "statusParalysis" || name == "statusWake")
        return QStringLiteral("slab:resource-loader-0022a280");
    if (name == "trainingXp" || name == "statusPoison" ||
        name == "statusPowerUp" || name == "statusPowerDown" || name == "statusAttributes")
        return QStringLiteral("slab:resource-loader-00213b10");
    return {};
}

WaveACompositionPlan composeWaveAFeatures(const Project &project, ShiftableComposer &composer,
                                          ShiftableManifest &manifest, bool /*expandedArmies*/) {
    WaveACompositionPlan plan;
    if (composer.empty() || project.rom().revision() != 0)
        return plan;

    const auto activeScopes = composer.touchedScopes();
    const auto tools = project.tools() ? *project.tools() : ToolSettings::load(project.rom());
    const auto &rules = tools.gameRules();

    // 1. GameRules whose target scope overlaps a shiftable-compiled scope
    const bool ovl07Active = activeScopes.contains("ovl_07");
    const bool ovl09Active = activeScopes.contains("ovl_09");
    const bool s040e80Active = activeScopes.contains("slab:cold-boot-loader-00040e80");
    const bool s087200Active = activeScopes.contains("slab:loader-dma-00087200");
    const bool s213b10Active = activeScopes.contains("slab:resource-loader-00213b10");
    const bool s22a280Active = activeScopes.contains("slab:resource-loader-0022a280");

    // Helper: check if a rule differs from retail
    auto ruleChanged = [&](const QString &key, int retail) { return rules.value(key) != retail; };

    if (s040e80Active && (ruleChanged("dayLength", 100) || ruleChanged("nightLength", 100))) {
        const int day = rules.value("dayLength") * 60 / 100;
        const int night = rules.value("nightLength") * 60 / 100;
        addRuleTransform(
            composer, "builtin:rule:clock", "src/engine/calendar_and_play_time.c",
            "calendar_step_stage_clock",
            {{"if (++*ticks >= D_80196A34) {",
              QString("u8 lc_step = (u32)(g_stage_clock_hour.hours - 6) < 12 ? %1U : %2U;\n"
                      "    if (++*ticks >= (u32)(D_80196A34 * lc_step + 30U) / 60U) {")
                  .arg(day)
                  .arg(night)
                  .toLatin1()}});
        plan.shiftedRuleNames.insert("clock");
        manifest.gameRules["dayLength"] = rules.value("dayLength");
        manifest.gameRules["nightLength"] = rules.value("nightLength");
    }

    if (ovl07Active) {
        // Shiftability hygiene: stage_map_dispatch_unit_updates.c uses a synthetic hi-16
        // base symbol D_801F0000 to address ovl_07 unowned BSS symbols D_801F0E18+2 and
        // D_801F1039. Rewrite to the real relocatable symbols whenever ovl_07 may full-relink.
        {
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
        if (ruleChanged("fatigueRate", 100)) {
            const int period = ruleCycle(rules.value("fatigueRate"));
            addRuleTransform(
                composer, "builtin:rule:fatigue",
                "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c",
                "stage_unit_tick_fatigue",
                {{"if (record->half_b6 > 180) {\n        record->half_b6 -= 180;",
                  QString("if (record->half_b6 > %1) {\n        record->half_b6 -= %1;").arg(period).toLatin1(),
                  true}});
            plan.shiftedRuleNames.insert("fatigue");
            manifest.gameRules["fatigueRate"] = rules.value("fatigueRate");
        }
        if (ruleChanged("recoveryRate", 100)) {
            const int period = ruleCycle(rules.value("recoveryRate"));
            addRuleTransform(
                composer, "builtin:rule:recovery",
                "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c",
                "stage_unit_tick_rest_recovery",
                {{"((MapUnit *)u)->half_b6 = 180;",
                  QString("((MapUnit *)u)->half_b6 = %1;").arg(period).toLatin1(),
                  true}});
            plan.shiftedRuleNames.insert("recovery");
            manifest.gameRules["recoveryRate"] = rules.value("recoveryRate");
        }
        if (ruleChanged("restHealing", 1)) {
            const int heal = rules.value("restHealing");
            addRuleTransform(
                composer, "builtin:rule:restHealing",
                "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c",
                "stage_unit_recover_fatigue_and_hp",
                {{"*p = v + 1;", QString("*p = (u16)((u32)v + %1U);").arg(heal).toLatin1(), true},
                 {"if (*p < *cap) {\n            *p += 1;\n            if (*cap < *p) {\n                *p = *cap;\n            }\n        }",
                  QString("if (*p < *cap) {\n            u32 healed = (u32)*p + %1U;\n            *p = healed > *cap ? *cap : (u16)healed;\n        }").arg(heal).toLatin1()}});
            plan.shiftedRuleNames.insert("restHealing");
            manifest.gameRules["restHealing"] = heal;
        }
        if (ruleChanged("deploymentLimit", 10)) {
            const int limit = rules.value("deploymentLimit");
            addRuleTransform(
                composer, "builtin:rule:deployment",
                "src/overlays/descriptor_07/stage_map_command_handlers.c",
                "stage_map_count_free_deployment_slots",
                {{"limit = unit_limit();", QString("limit = %1;").arg(limit).toLatin1()}});
            addRuleTransform(
                composer, "builtin:rule:deploymentMenu",
                "src/overlays/descriptor_07/stage_map_command_handlers.c",
                "stage_map_open_deployment_list",
                {{"if (func_00131984()) limit = 10;\n        else limit = 10;",
                  QString("if (func_00131984()) limit = %1;\n        else limit = %1;").arg(limit).toLatin1()}});
            addRuleTransform(
                composer, "builtin:rule:deploymentMessage",
                "src/overlays/descriptor_07/stage_map_selection_and_event_handlers.c",
                "stage_map_handle_deployment_selection",
                {{"stage_map_format_two_digit_count(10 - available, text + 8);",
                  QString("stage_map_format_two_digit_count(%1 - available, text + 8);").arg(limit).toLatin1()}});
            plan.shiftedRuleNames.insert("deployment");
            plan.shiftedRuleNames.insert("deploymentMenu");
            plan.shiftedRuleNames.insert("deploymentMessage");
            manifest.gameRules["deploymentLimit"] = limit;
        }
        if (ruleChanged("soldierPopulationScale", 100) || ruleChanged("soldierMinimum", 1)) {
            const int scale = rules.value("soldierPopulationScale");
            const int minSol = rules.value("soldierMinimum");
            QVector<ShiftableAnchoredEdit> edits;
            if (scale != 100) {
                edits.append(ShiftableAnchoredEdit{"amount = (s32)(fraction * D_801EE7F0);",
                              QString("amount = (s32)(fraction * (%1 / 10000.0));").arg(scale).toLatin1()});
                plan.shiftedRuleNames.insert("soldierPopulation");
                manifest.gameRules["soldierPopulationScale"] = scale;
            }
            if (minSol != 1) {
                edits.append(ShiftableAnchoredEdit{"if (amount == 0) {\n                amount = 1;\n            }",
                              QString("if (amount < %1) {\n                amount = %1;\n            }").arg(minSol).toLatin1()});
                plan.shiftedRuleNames.insert("soldierMinimum");
                manifest.gameRules["soldierMinimum"] = minSol;
            }
            addRuleTransform(
                composer, "builtin:rule:soldiers",
                "src/overlays/descriptor_07/stage_site_records_and_unit_pursuit.c",
                "stage_site_calc_bonus_soldiers", std::move(edits));
        }
        if (ruleChanged("gothLowDivisor", 25) || ruleChanged("gothHighDivisor", 50) ||
            ruleChanged("reserveXp", 0)) {
            const int low = rules.value("gothLowDivisor");
            const int high = rules.value("gothHighDivisor");
            const int reserve = rules.value("reserveXp");
            QVector<ShiftableAnchoredEdit> edits;
            if (low != 25) {
                edits.append(ShiftableAnchoredEdit{"* amount / 25) + base_value;",
                              QString("* amount / %1) + base_value;").arg(low).toLatin1()});
            }
            if (high != 50) {
                edits.append(ShiftableAnchoredEdit{"* amount / 50) + base_value;",
                              QString("* amount / %1) + base_value;").arg(high).toLatin1()});
            }
            if (reserve != 0) {
                edits.append(ShiftableAnchoredEdit{"func_00130E60(D_8021C740, 0);",
                              "{\n"
                              "                os_inval_icache((void *)0x804C0000U, 4096);\n"
                              "                os_inval_dcache((void *)0x804C0000U, 4096);\n"
                              "                func_0002de50(0x027C6000U, (void *)0x804C0000U, 4096);\n"
                              "                ((s32 (*)(u16, s32))0x804C0010U)(D_8021C740, 0);\n"
                              "            }"});
                plan.shiftedReserveXpHook = true;
                manifest.gameRules["reserveXp"] = reserve;
            }
            if (!edits.isEmpty()) {
                addRuleTransform(
                    composer, "builtin:rule:goth_reserve",
                    "src/overlays/descriptor_07/stage_map_events_and_outcomes.c",
                    "func_001390F0", std::move(edits));
                plan.shiftedRuleNames.insert("goth");
                manifest.gameRules["gothLowDivisor"] = low;
                manifest.gameRules["gothHighDivisor"] = high;
            }
        }
    }

    if (s213b10Active) {
        const int expPct = tools.experiencePercent();
        const int trainBonus = rules.value("trainingBonus");
        if (expPct != 100 || trainBonus != 0) {
            QVector<ShiftableAnchoredEdit> edits;
            if (trainBonus != 0) {
                edits.append(ShiftableAnchoredEdit{"if (battle_get_clash_flag_08() || battle_get_session_flags())\n            base_xp = 0;",
                              QString("if (battle_get_clash_flag_08() || battle_get_session_flags())\n"
                                      "            base_xp = %1;").arg(trainBonus).toLatin1()});
                manifest.gameRules["trainingBonus"] = trainBonus;
                plan.shiftedRuleNames.insert("trainingXp");
            }
            if (expPct != 100) {
                edits.append(ShiftableAnchoredEdit{"if (xp != 0.0f)\n            xp = CLAMP_XP(xp);",
                              QString("xp = xp * (%1.0f / 100.0f);\n"
                                      "        if (xp != 0.0f)\n            xp = CLAMP_XP(xp);")
                                  .arg(expPct)
                                  .toLatin1()});
                manifest.experiencePercent = expPct;
            }
            addRuleTransform(composer, "builtin:rule:experience",
                             "src/lib/func_002190AC.c", "func_002190AC", std::move(edits));
            plan.shiftedExperience = true;
            if (!manifest.experiencePercent.has_value())
                manifest.experiencePercent = expPct;
        }
        const int poison = rules.value("poisonStrength");
        const int powerUp = rules.value("powerUpStrength");
        const int powerDown = rules.value("powerDownStrength");
        if (poison != 10 || powerUp != 10 || powerDown != 10) {
            if (poison != 10) {
                addRuleTransform(
                    composer, "builtin:rule:statusPoison",
                    "src/battle/loader_00213b10/battle_effect_pool_and_animations.c", {},
                    {{"const double float_00229ef8 = 0.1;",
                      QString("const double float_00229ef8 = %1 / 100.0;").arg(poison).toLatin1()}});
                plan.shiftedRuleNames.insert("statusPoison");
                manifest.gameRules["poisonStrength"] = poison;
            }
            if (powerUp != 10) {
                addRuleTransform(
                    composer, "builtin:rule:statusPowerUp",
                    "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c",
                    "battle_actor_increase_stat_modifier",
                    {{"battle_actor_apply_stat_modifier(record, 0.1f);",
                      QString("battle_actor_apply_stat_modifier(record, %1.0f / 100.0f);").arg(powerUp).toLatin1()}});
                plan.shiftedRuleNames.insert("statusPowerUp");
                manifest.gameRules["powerUpStrength"] = powerUp;
            }
            if (powerDown != 10) {
                addRuleTransform(
                    composer, "builtin:rule:statusPowerDown",
                    "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c",
                    "battle_actor_decrease_stat_modifier",
                    {{"battle_actor_apply_stat_modifier(record, -0.1f);",
                      QString("battle_actor_apply_stat_modifier(record, -%1.0f / 100.0f);").arg(powerDown).toLatin1()}});
                plan.shiftedRuleNames.insert("statusPowerDown");
                manifest.gameRules["powerDownStrength"] = powerDown;
            }
            // Widen clamp_stat/adjusted_stat so high percentages do not wrap signed 16-bit intermediates
            addRuleTransform(
                composer, "builtin:rule:statusAttributes",
                "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c", {},
                {{"static inline s16 clamp_stat(s16 value, s16 minimum, s16 maximum)",
                  "static inline s16 clamp_stat(s32 value, s32 minimum, s32 maximum)"},
                 {"static inline s16 adjusted_stat(s32 base, float adjustment, s16 maximum)\n"
                  "{\n"
                  "    s16 scaled = (s16)(s32)(base + base * adjustment);",
                  "static inline s16 adjusted_stat(s32 base, float adjustment, s16 maximum)\n"
                  "{\n"
                  "    s32 scaled = (s32)(base + base * adjustment);"}});
            plan.shiftedRuleNames.insert("statusAttributes");
        }
    }

    if (s22a280Active) {
        if (ruleChanged("alignmentCap", 5)) {
            const int cap = rules.value("alignmentCap");
            addRuleTransform(
                composer, "builtin:rule:alignmentCap",
                "src/battle/loader_0022a280/battle_roster_rules_and_modifiers.c",
                "battle_compute_alignment_delta",
                {{"if (da > 5) {\n        da = 5;\n    }\n    if (da < -5) {\n        da = -5;\n    }",
                  QString("if (da > %1) {\n        da = %1;\n    }\n    if (da < -%1) {\n        da = -%1;\n    }")
                      .arg(cap)
                      .toLatin1()}});
            plan.shiftedRuleNames.insert("alignmentCap");
            manifest.gameRules["alignmentCap"] = cap;
        }
        if (ruleChanged("resistanceStrength", 100)) {
            const int resPct = rules.value("resistanceStrength");
            const QByteArray expr =
                resPct == 0
                    ? QByteArray("amount = (power - defense + luck_difference) * variation;")
                    : QString("amount = (power - defense + luck_difference) * (100.0f - resistance * (%1.0f / 100.0f)) / 100.0f * variation;")
                          .arg(resPct)
                          .toLatin1();
            addRuleTransform(
                composer, "builtin:rule:resistance",
                "src/battle/loader_0022a280/battle_attack_amount.c",
                "battle_compute_attack_amount",
                {{"amount = (power - defense + luck_difference) * (100.0f - resistance) / 100.0f * variation;",
                  expr}});
            plan.shiftedRuleNames.insert("resistance");
            manifest.gameRules["resistanceStrength"] = resPct;
        }
        if (ruleChanged("tacticAuto", -1) || ruleChanged("tacticStrong", 0) ||
            ruleChanged("tacticLeader", 1) || ruleChanged("tacticWeak", 0)) {
            addRuleTransform(
                composer, "builtin:rule:tactics",
                "src/battle/loader_0022a280/battle_action_targets_and_effects.c", {},
                {{"s8 D_801F6A00[4] = { -1, 0, 1, 0 };",
                  QString("s8 D_801F6A00[4] = { %1, %2, %3, %4 };")
                      .arg(rules.value("tacticAuto"))
                      .arg(rules.value("tacticStrong"))
                      .arg(rules.value("tacticLeader"))
                      .arg(rules.value("tacticWeak"))
                      .toLatin1()}});
            plan.shiftedRuleNames.insert("tactics");
            manifest.gameRules["tacticAuto"] = rules.value("tacticAuto");
            manifest.gameRules["tacticStrong"] = rules.value("tacticStrong");
            manifest.gameRules["tacticLeader"] = rules.value("tacticLeader");
            manifest.gameRules["tacticWeak"] = rules.value("tacticWeak");
        }
        if (ruleChanged("elementAffinity", 4)) {
            const int amt = rules.value("elementAffinity");
            addRuleTransform(
                composer, "builtin:rule:elements",
                "src/battle/loader_0022a280/battle_action_targets_and_effects.c", {},
                {{"s8 g_battle_element_affinity_table[5][5] = {\n"
                  "    { 0, 0, 0, 0, 0 },\n"
                  "    { 0, 4, 0, -4, 0 },\n"
                  "    { 0, 0, 4, 0, -4 },\n"
                  "    { 0, -4, 0, 4, 0 },\n"
                  "    { 0, 0, -4, 0, 4 },\n"
                  "};",
                  "s8 g_battle_element_affinity_table[5][5] = " + formatMatchupRows(5, amt) + ";"}});
            plan.shiftedRuleNames.insert("elements");
            manifest.gameRules["elementAffinity"] = amt;
        }
        if (ruleChanged("weaponAffinity", 2)) {
            const int amt = rules.value("weaponAffinity");
            addRuleTransform(
                composer, "builtin:rule:weapons",
                "src/battle/loader_0022a280/battle_action_targets_and_effects.c", {},
                {{"s8 D_801F6A44[7][7] = {\n"
                  "    { 0, 0, 0, 0, 0, 0, 0 },\n"
                  "    { 0, 2, 0, -2, 0, 0, 0 },\n"
                  "    { 0, 0, 2, 0, -2, 0, 0 },\n"
                  "    { 0, -2, 0, 2, 0, 0, 0 },\n"
                  "    { 0, 0, -2, 0, 2, 0, 0 },\n"
                  "    { 0, 0, 0, 0, 0, 2, -2 },\n"
                  "    { 0, 0, 0, 0, 0, -2, 2 },\n"
                  "};",
                  "s8 D_801F6A44[7][7] = " + formatMatchupRows(7, amt) + ";"}});
            plan.shiftedRuleNames.insert("weapons");
            manifest.gameRules["weaponAffinity"] = amt;
        }
        if (ruleChanged("paralysisRecoveryChance", -1)) {
            const int chance = rules.value("paralysisRecoveryChance");
            addRuleTransform(
                composer, "builtin:rule:statusParalysis",
                "src/battle/loader_0022a280/battle_turn_resolution.c",
                "func_0022EC08",
                {{"chance = ((BattleRosterRecord *)record)->luck;\n"
                  "    ((BattleRosterRecord *)record)->actions_used += 1;\n"
                  "    random0 = rand();\n"
                  "    random1 = rand();\n"
                  "    /*\n"
                  "     * Three draws produce a residue from 0 to 99. Equality succeeds, so luck 99 always\n"
                  "     * passes this comparison.\n"
                  "     */\n"
                  "    if (chance >= ((((random0 << 18) & 0x0C000000U) |\n"
                  "                    (random1 << 15) | (u32)rand()) % 100U)) {",
                  QString("chance = %1U;\n"
                          "    ((BattleRosterRecord *)record)->actions_used += 1;\n"
                          "    random0 = rand();\n"
                          "    random1 = rand();\n"
                          "    if (chance > ((((random0 << 18) & 0x0C000000U) |\n"
                          "                    (random1 << 15) | (u32)rand()) % 100U)) {")
                      .arg(chance)
                      .toLatin1()}});
            plan.shiftedRuleNames.insert("statusParalysis");
            manifest.gameRules["paralysisRecoveryChance"] = chance;
        }
        if (ruleChanged("sleepRecoveryChance", -1)) {
            const int chance = rules.value("sleepRecoveryChance");
            addRuleTransform(
                composer, "builtin:rule:statusSleep",
                "src/battle/loader_0022a280/battle_turn_resolution.c",
                "func_0022EDD4",
                {{"chance = ((BattleRosterRecord *)record)->luck;\n"
                  "    ((BattleRosterRecord *)record)->actions_used += 1;\n"
                  "    random0 = rand();\n"
                  "    random1 = rand();\n"
                  "    if (chance >= ((((random0 << 18) & 0x0C000000U) |\n"
                  "                    (random1 << 15) | (u32)rand()) % 100U)) {",
                  QString("chance = %1U;\n"
                          "    ((BattleRosterRecord *)record)->actions_used += 1;\n"
                          "    random0 = rand();\n"
                          "    random1 = rand();\n"
                          "    if (chance > ((((random0 << 18) & 0x0C000000U) |\n"
                          "                    (random1 << 15) | (u32)rand()) % 100U)) {")
                      .arg(chance)
                      .toLatin1()}});
            addRuleTransform(
                composer, "builtin:rule:statusWake",
                "src/battle/loader_0022a280/battle_turn_resolution.c",
                "func_0022A964",
                {{"field30 = ((BattleRosterRecord *)record)->luck;\n"
                  "                    sample0 = rand();\n"
                  "                    sample1 = rand();\n"
                  "                    if (field30 >= (u32) ((((sample0 << 0x12) & 0x0C000000) | (sample1 << 0xF) | rand()) % 100)) {",
                  QString("field30 = %1U;\n"
                          "                    sample0 = rand();\n"
                          "                    sample1 = rand();\n"
                          "                    if (field30 > (u32) ((((sample0 << 0x12) & 0x0C000000) | (sample1 << 0xF) | rand()) % 100)) {")
                      .arg(chance)
                      .toLatin1()}});
            plan.shiftedRuleNames.insert("statusSleep");
            plan.shiftedRuleNames.insert("statusWake");
            manifest.gameRules["sleepRecoveryChance"] = chance;
        }
        bool needsWeaponStatus = false;
        for (const auto &item : project.records(Table::Items)) {
            if (WeaponStatus::isWeapon(item.bytes) &&
                (u8(item.bytes, WeaponStatus::offset) & WeaponStatus::extensionMask)) {
                needsWeaponStatus = true;
                break;
            }
        }
        if (needsWeaponStatus) {
            addRuleTransform(
                composer, "builtin:rule:weaponStatus",
                "src/battle/loader_0022a280/battle_turn_resolution.c",
                "func_0022A964",
                {{"            return;\n        }\n    }\n    if (battle_actor_has_flag_1(record) == 0) {",
                  "            return;\n        }\n    } else if (flags & 0xE0) {\n"
                  "        u8 lc_eff = (flags & 0x20) ? 10 : (flags & 0x40) ? 5 : (flags & 0x80) ? 6 : 0;\n"
                  "        if (lc_eff) {\n"
                  "            func_0022B06C(record, &lc_eff);\n"
                  "            if (lc_eff)\n"
                  "                battle_command_insert_1_payload_word(lc_eff == 10 ? 0x27 : lc_eff + 0x24, time, record, 0xFF);\n"
                  "        }\n"
                  "    }\n    if (battle_actor_has_flag_1(record) == 0) {"}});
            plan.shiftedWeaponStatus = true;
        }
    }

    // 2. Display tool caller hooks when their target scope (00087200 / ovl_09) is shiftable-active
    if (s087200Active && tools.displayTool(ToolLabel::Luck).enabled()) {
        addRuleTransform(
            composer, "builtin:display:luck",
            "src/ui/dma_00087200/army_org_roster_rows_and_panel_widgets.c", {},
            {{"static inline void draw_member_footer(s32 x, s32 y)",
              "static inline void lc_luck_call(const CharacterRecord *character) {\n"
              "    ((void (*)(const CharacterRecord *))0x800A4D00U)(character);\n"
              "}\n"
              "static inline void draw_member_footer(s32 x, s32 y, const CharacterRecord *character)"},
             {"    army_org_load_4bit_panel_texture(assets->palette + 0x2E0, assets->image + 0x27A8, 16, 8, 2);\n"
              "    army_org_draw_panel_icon(x, y, 0x4D);",
              "    if (character) lc_luck_call(character);\n"
              "    army_org_load_4bit_panel_texture(assets->palette + 0x2E0, assets->image + 0x27A8, 16, 8, 2);\n"
              "    army_org_draw_panel_icon(x, y, 0x4D);"},
             {"        draw_member_footer(x + 168, y + 3);",
              "        draw_member_footer(x + 168, y + 3, 0);"},
             {"    draw_member_footer(x + 168, y + 3);",
              "    draw_member_footer(x + 168, y + 3, &character->record);"},
             {"alignment / (100.0f / 7.0f)", "alignment * 7 / 100"}});
        plan.shiftedDisplayLuck = true;
        manifest.displayLuck = true;
    }

    if (ovl09Active && tools.displayTool(ToolLabel::Alignment).enabled()) {
        addRuleTransform(
            composer, "builtin:display:alignment",
            "src/overlays/descriptor_09/stage_map_unit_and_site_selection.c",
            "stage_map_draw_unit_and_site_selection",
            {{"            label_rows = display_row_count;\n        }\n        }",
              "            label_rows = display_row_count;\n        }\n        }\n"
              "        ((void (*)(const void *, u32, u32))0x800A4DC0U)(draw_work.rows, display_row_count, selected_page->indices.bytes.first_index);"},
             {"float fatigue_fraction;", "u32 fatigue_percent;"},
             {"fatigue_fraction = (float)(s32)digit_selected / 100.0f;", "fatigue_percent = digit_selected;"},
             {"fatigue_fraction >= 0.7f", "fatigue_percent >= 70"},
             {"(s32)(fatigue_fraction * 16.0f)", "fatigue_percent * 16 / 100"}});
        plan.shiftedDisplayAlignment = true;
        manifest.displayAlignment = true;
    }

    return plan;
}

} // namespace lordly
