#include "engine/automatic_promotion.h"
#include "engine/creature_rewards.h"
#include "engine/custom_runtime.h"
#include "engine/encounter_rate.h"
#include "engine/encounters.h"
#include "engine/game_rules.h"
#include "engine/icon_artwork.h"
#include "engine/persuasion.h"
#include "engine/project.h"
#include "engine/scenario_rates.h"
#include "engine/scenarios.h"
#include "engine/shops.h"
#include "engine/tool_settings.h"
#include "engine/weapon_status.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/shiftable_wave_a.h"
#include <QJsonArray>
#include <QJsonObject>
#include <cmath>

namespace lordly {

namespace {

void addTransform(ShiftableComposer &composer, const QString &sourceId, const QString &unitPath,
                  const QString &symbol, QVector<ShiftableAnchoredEdit> transforms) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.symbol = symbol;
    c.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
    c.kind = ShiftableSourceContribution::Kind::AnchoredTransform;
    c.transforms = std::move(transforms);
    composer.add(std::move(c));
}

void addBodyReplace(ShiftableComposer &composer, const QString &sourceId, const QString &unitPath,
                    const QString &symbol, QByteArray body, bool clobber = false) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.symbol = symbol;
    c.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
    c.kind = ShiftableSourceContribution::Kind::BodyReplace;
    c.replacement = std::move(body);
    c.allowClobberLowerLayers = clobber;
    composer.add(std::move(c));
}

int ruleCycle(int percent) {
    return int(std::round(18000.0 / percent));
}

QByteArray formatMatchupRows(int width, int amount) {
    QByteArray out = "{\n";
    for (int r = 0; r < width; ++r) {
        out += "    { ";
        for (int c = 0; c < width; ++c) {
            int v = 0;
            if (r > 0 && r == c)
                v = amount;
            else if ((r == 1 && c == 3) || (r == 3 && c == 1) ||
                     (r == 2 && c == 4) || (r == 4 && c == 2) ||
                     (r == 5 && c == 6) || (r == 6 && c == 5))
                v = -amount;
            if (c)
                out += ", ";
            out += QByteArray::number(v);
        }
        out += " },\n";
    }
    out += "}";
    return out;
}

const QByteArray &customStateTypeDecls() {
    static const QByteArray decls =
        "typedef struct {\n"
        "    u8 class_id;\n"
        "    s8 level_offset;\n"
        "    u8 cell, reserved;\n"
        "    u16 equipment_a, equipment_b;\n"
        "} LcCustomMember;\n"
        "typedef struct { u8 class_id, bonus; } LcLeaderBonus;\n"
        "typedef struct { u16 item, weight; } LcCustomReward;\n"
        "typedef struct {\n"
        "    u8 enabled, member_count, persuasion, chance;\n"
        "    u8 retreat_hp, runtime_key, terrain_slot, reserved;\n"
        "    LcCustomMember member[5];\n"
        "    LcLeaderBonus bonus[3];\n"
        "    u16 reserved54;\n"
        "    LcCustomReward reward[3];\n"
        "    u8 message[40];\n"
        "    u8 reserved108[20];\n"
        "} LcCustomProfile;\n"
        "typedef struct {\n"
        "    u32 pending, active, persuaded;\n"
        "    void *talk_record;\n"
        "    LcCustomProfile profile;\n"
        "} LcCustomState;\n"
        "extern LcCustomState lc_custom_state;\n";
    return decls;
}

} // namespace

void composeWaveAPhase2A(const Project &project, ShiftableComposer &composer,
                         ShiftableManifest &manifest, const BuiltinShiftableOptions &options) {
    if (project.rom().revision() != 0)
        return;

    const auto tools = project.tools() ? *project.tools() : ToolSettings::load(project.rom());
    const auto &rules = tools.gameRules();
    auto ruleChanged = [&](const QString &key, int retail) { return rules.value(key) != retail; };

    // -------------------------------------------------------------------------
    // 1. Automatic Promotion (Angel Knight, Evolution table D_801E5B98, Attack table D_801F6A78)
    // -------------------------------------------------------------------------
    {
        const auto autoPromo =
            project.promotion() ? project.promotion()->automatic : AutomaticPromotion::load(project.rom());
        if (autoPromo.angelDiffersFromRetail()) {
            const int minInt = autoPromo.value(AutomaticPromotion::angelRoute, 2);
            const int minMen = autoPromo.value(AutomaticPromotion::angelRoute, 3);
            const int minDex = autoPromo.value(AutomaticPromotion::angelRoute, 5);
            const int minAli = autoPromo.value(AutomaticPromotion::angelRoute, 6);
            const int maxAli = autoPromo.value(AutomaticPromotion::angelRoute, 7);
            const int span = maxAli - minAli + 1;
            addTransform(
                composer, "builtin:rule:angel_knight_thresholds",
                "src/overlays/scenario/loader_001b2670/scenario_end_results_and_transformations.c", {},
                {{"#define ANGEL_KNIGHT_MIN_INTELLIGENCE 60\n"
                  "#define ANGEL_KNIGHT_MIN_MENTALITY    61\n"
                  "#define ANGEL_KNIGHT_MIN_DEXTERITY    57\n"
                  "#define ANGEL_KNIGHT_MIN_ALIGNMENT    50\n"
                  "#define ANGEL_KNIGHT_ALIGNMENT_SPAN   51 /* Alignment 50..100 inclusive */",
                  QString("#define ANGEL_KNIGHT_MIN_INTELLIGENCE %1\n"
                          "#define ANGEL_KNIGHT_MIN_MENTALITY    %2\n"
                          "#define ANGEL_KNIGHT_MIN_DEXTERITY    %3\n"
                          "#define ANGEL_KNIGHT_MIN_ALIGNMENT    %4\n"
                          "#define ANGEL_KNIGHT_ALIGNMENT_SPAN   %5")
                      .arg(minInt)
                      .arg(minMen)
                      .arg(minDex)
                      .arg(minAli)
                      .arg(span)
                      .toLatin1()}});
            manifest.angelPromotion = QJsonObject{
                {"minInt", minInt}, {"minMen", minMen}, {"minDex", minDex},
                {"minAli", minAli}, {"maxAli", maxAli},
            };
        }
        if (autoPromo.evolutionDiffersFromRetail()) {
            const QByteArray retailEvo = acceptedRomBytes(AutomaticPromotion::evolutionOffset, 16 * 11);
            const QByteArray evo = autoPromo.evolutionBytes();
            auto formatEvo = [](const QByteArray &bytes) {
                QByteArray out = "ClassReq213 D_801E5B98[16] = {\n";
                for (int r = 0; r < 16; ++r) {
                    out += "    { ";
                    for (int c = 0; c < 11; ++c) {
                        if (c)
                            out += ", ";
                        out += QByteArray::number(int(u8(bytes, r * 11 + c)));
                    }
                    out += " },\n";
                }
                out += "};";
                return out;
            };
            addTransform(composer, "builtin:auto_promo:evolution",
                         "src/battle/loader_00213b10/battle_phases_menu_and_recruitment.c", {},
                         {{formatEvo(retailEvo), formatEvo(evo)}});
            manifest.autoPromotionEvolution = evo;
        }
        if (autoPromo.attacksDiffersFromRetail()) {
            const QByteArray retailAtk = acceptedRomBytes(AutomaticPromotion::attackOffset, 5 * 5);
            const QByteArray atk = autoPromo.attacksBytes();
            auto formatAtk = [](const QByteArray &bytes) {
                QByteArray out = "static ClassChange22 D_801F6A78[] = {\n";
                for (int r = 0; r < 5; ++r) {
                    out += "    { ";
                    for (int c = 0; c < 5; ++c) {
                        if (c)
                            out += ", ";
                        out += QByteArray::number(int(u8(bytes, r * 5 + c)));
                    }
                    out += " },\n";
                }
                out += "};";
                return out;
            };
            addTransform(composer, "builtin:auto_promo:attacks",
                         "src/battle/loader_0022a280/battle_action_targets_and_effects.c", {},
                         {{formatAtk(retailAtk), formatAtk(atk)}});
            manifest.autoPromotionAttacks = atk;
        }
    }

    // -------------------------------------------------------------------------
    // 2. Game Rules (ALL 22 shiftable rules -> unconditional Wave A; bgmVolume stays early-boot)
    // -------------------------------------------------------------------------
    if (rules.unavailable("clock").isEmpty() &&
        (ruleChanged("dayLength", 100) || ruleChanged("nightLength", 100))) {
        const int day = rules.value("dayLength") * 60 / 100;
        const int night = rules.value("nightLength") * 60 / 100;
        addTransform(
            composer, "builtin:rule:clock_decl", "src/engine/calendar_and_play_time.c", {},
            {{"void calendar_step_stage_clock(void)",
              "u8 lc_clock_phase = 0;\n"
              "void calendar_step_stage_clock(void)"}});
        addBodyReplace(
            composer, "builtin:rule:clock", "src/engine/calendar_and_play_time.c",
            "calendar_step_stage_clock",
            QString("{\n"
                    "    u8 *ticks = &D_80196A35;\n"
                    "    unsigned int credit, length;\n"
                    "    if (++*ticks < D_80196A34)\n"
                    "        return;\n"
                    "    *ticks = 0;\n"
                    "    if (g_stage_clock_hour.seconds >= 60)\n"
                    "        g_stage_clock_hour.seconds = 0;\n"
                    "    credit = lc_clock_phase + 60U;\n"
                    "    length = ((unsigned int)(g_stage_clock_hour.hours - 6) < 12U) ? %1U : %2U;\n"
                    "    while (credit >= length) {\n"
                    "        credit -= length;\n"
                    "        if (calendar_increment_clock_second(&g_stage_clock_hour, 1) == 1) {\n"
                    "            calendar_increment_day(&g_calendar_date);\n"
                    "        }\n"
                    "    }\n"
                    "    lc_clock_phase = (u8)credit;\n"
                    "}\n")
                .arg(day)
                .arg(night)
                .toLatin1());
        manifest.gameRules["dayLength"] = rules.value("dayLength");
        manifest.gameRules["nightLength"] = rules.value("nightLength");
    }

    if (rules.unavailable("fatigue").isEmpty() && ruleChanged("fatigueRate", 100)) {
        const int period = ruleCycle(rules.value("fatigueRate"));
        addTransform(
            composer, "builtin:rule:fatigue",
            "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c",
            "stage_unit_tick_fatigue",
            {{"if (record->half_b6 > 180) {\n        record->half_b6 -= 180;",
              QString("if (record->half_b6 > %1) {\n        record->half_b6 -= %1;").arg(period).toLatin1(),
              true},
             {"if (record->half_b6 > 180) {\n            record->half_b6 -= 180;",
              QString("if (record->half_b6 > %1) {\n            record->half_b6 -= %1;").arg(period).toLatin1(),
              true}});
        manifest.gameRules["fatigueRate"] = rules.value("fatigueRate");
    }
    if (rules.unavailable("recovery").isEmpty() && ruleChanged("recoveryRate", 100)) {
        const int period = ruleCycle(rules.value("recoveryRate"));
        addTransform(
            composer, "builtin:rule:recovery",
            "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c",
            "stage_unit_tick_rest_recovery",
            {{"((MapUnit *)u)->half_b6 = 180;",
              QString("((MapUnit *)u)->half_b6 = %1;").arg(period).toLatin1(),
              true}});
        manifest.gameRules["recoveryRate"] = rules.value("recoveryRate");
    }
    if (rules.unavailable("restHealing").isEmpty() && ruleChanged("restHealing", 1)) {
        const int heal = rules.value("restHealing");
        addTransform(
            composer, "builtin:rule:restHealing",
            "src/overlays/descriptor_07/stage_unit_fatigue_and_recovery.c",
            "stage_unit_recover_fatigue_and_hp",
            {{"            if (t >= v) {\n"
              "                *p = v + 1;\n"
              "                if (t < *p) {\n"
              "                    *p = t;\n"
              "                }\n"
              "            } else {\n"
              "                s32 t2 = t * 2;\n"
              "                if (t2 >= v) {\n"
              "                    *p = v + 1;\n"
              "                    if (t2 < *p) {\n"
              "                        *p = t2;\n"
              "                    }\n"
              "                } else if (m >= v) {\n"
              "                    *p = v + 1;\n"
              "                    if (*cap < *p) {\n"
              "                        *p = *cap;\n"
              "                    }\n"
              "                } else {\n"
              "                    /* Bring an overfull soldier back to the pool maximum. */\n"
              "                    *p = m;\n"
              "                }\n"
              "            }",
              QString("            if (t >= v) {\n"
                      "                u32 lc_h = (u32)v + %1U;\n"
                      "                *p = lc_h > (u32)t ? t : (u16)lc_h;\n"
                      "            } else {\n"
                      "                u32 t2 = (u32)t * 2U;\n"
                      "                if (t2 >= (u32)v) {\n"
                      "                    u32 lc_h = (u32)v + %1U;\n"
                      "                    *p = lc_h > t2 ? (u16)t2 : (u16)lc_h;\n"
                      "                } else if (m >= v) {\n"
                      "                    u32 lc_h = (u32)v + %1U;\n"
                      "                    *p = lc_h > (u32)m ? m : (u16)lc_h;\n"
                      "                } else {\n"
                      "                    *p = m;\n"
                      "                }\n"
                      "            }")
                  .arg(heal)
                  .toLatin1()},
             {"        if (*p < *cap) {\n            *p += 1;\n            if (*cap < *p) {\n                *p = *cap;\n            }\n        }",
              QString("        if (*p < *cap) {\n            u32 healed = (u32)*p + %1U;\n            *p = healed > (u32)*cap ? *cap : (u16)healed;\n        }").arg(heal).toLatin1()}});
        manifest.gameRules["restHealing"] = heal;
    }
    if (rules.unavailable("deployment").isEmpty() && ruleChanged("deploymentLimit", 10)) {
        const int limit = rules.value("deploymentLimit");
        addTransform(
            composer, "builtin:rule:deployment",
            "src/overlays/descriptor_07/stage_map_command_handlers.c",
            "stage_map_count_free_deployment_slots",
            {{"limit = unit_limit();", QString("limit = %1;").arg(limit).toLatin1()}});
        addTransform(
            composer, "builtin:rule:deploymentMenu",
            "src/overlays/descriptor_07/stage_map_command_handlers.c",
            "stage_map_open_deployment_list",
            {{"if (func_00131984()) limit = 10;\n        else limit = 10;",
              QString("if (func_00131984()) limit = %1;\n        else limit = %1;").arg(limit).toLatin1()}});
        addTransform(
            composer, "builtin:rule:deploymentMessage",
            "src/overlays/descriptor_07/stage_map_selection_and_event_handlers.c",
            "stage_map_handle_deployment_selection",
            {{"stage_map_format_two_digit_count(10 - available, text + 8);",
              QString("stage_map_format_two_digit_count(%1 - available, text + 8);").arg(limit).toLatin1()}});
        manifest.gameRules["deploymentLimit"] = limit;
    }
    if ((rules.unavailable("soldierPopulation").isEmpty() && ruleChanged("soldierPopulationScale", 100)) ||
        (rules.unavailable("soldierMinimum").isEmpty() && ruleChanged("soldierMinimum", 1))) {
        const int scale = rules.value("soldierPopulationScale");
        const int minSol = rules.value("soldierMinimum");
        QVector<ShiftableAnchoredEdit> edits;
        if (rules.unavailable("soldierPopulation").isEmpty() && scale != 100) {
            edits.append(ShiftableAnchoredEdit{
                "amount = (s32)(fraction * D_801EE7F0);",
                QString("amount = (s32)(fraction * (%1 / 10000.0));").arg(scale).toLatin1()});
            manifest.gameRules["soldierPopulationScale"] = scale;
        }
        if (rules.unavailable("soldierMinimum").isEmpty() && minSol != 1) {
            edits.append(ShiftableAnchoredEdit{
                "if (amount == 0) {\n                amount = 1;\n            }",
                QString("if (amount < %1) {\n                amount = %1;\n            }").arg(minSol).toLatin1()});
            manifest.gameRules["soldierMinimum"] = minSol;
        }
        if (!edits.isEmpty()) {
            addTransform(composer, "builtin:rule:soldiers",
                         "src/overlays/descriptor_07/stage_site_records_and_unit_pursuit.c",
                         "stage_site_calc_bonus_soldiers", std::move(edits));
        }
    }
    if (rules.unavailable("goth").isEmpty() &&
        (ruleChanged("gothLowDivisor", 25) || ruleChanged("gothHighDivisor", 50))) {
        const int low = rules.value("gothLowDivisor");
        const int high = rules.value("gothHighDivisor");
        QVector<ShiftableAnchoredEdit> edits;
        if (low != 25) {
            edits.append(ShiftableAnchoredEdit{"* amount / 25) + base_value;",
                                               QString("* amount / %1) + base_value;").arg(low).toLatin1()});
        }
        if (high != 50) {
            edits.append(ShiftableAnchoredEdit{"* amount / 50) + base_value;",
                                               QString("* amount / %1) + base_value;").arg(high).toLatin1()});
        }
        if (!edits.isEmpty()) {
            addTransform(composer, "builtin:rule:goth_divisors",
                         "src/overlays/descriptor_07/stage_map_events_and_outcomes.c",
                         "func_001390F0", std::move(edits));
            manifest.gameRules["gothLowDivisor"] = low;
            manifest.gameRules["gothHighDivisor"] = high;
        }
    }

    // Battle XP + Training XP bonus
    {
        const int expPct = tools.available() ? tools.experiencePercent() : 100;
        const int trainBonus = rules.unavailable("trainingXp").isEmpty() ? rules.value("trainingBonus") : 0;
        if (expPct != 100 || trainBonus != 0) {
            QVector<ShiftableAnchoredEdit> edits;
            if (trainBonus != 0) {
                edits.append(ShiftableAnchoredEdit{
                    "if (battle_get_clash_flag_08() || battle_get_session_flags())\n            base_xp = 0;",
                    QString("if (battle_get_clash_flag_08())\n"
                            "            base_xp = %1;\n"
                            "        else if (battle_get_session_flags())\n"
                            "            base_xp = 0;").arg(trainBonus).toLatin1()});
                manifest.gameRules["trainingBonus"] = trainBonus;
            }
            if (expPct != 100) {
                edits.append(ShiftableAnchoredEdit{
                    "if (xp != 0.0f)\n            xp = CLAMP_XP(xp);",
                    QString("xp = xp * (%1.0f / 100.0f);\n"
                            "        if (xp != 0.0f)\n            xp = CLAMP_XP(xp);")
                        .arg(expPct)
                        .toLatin1()});
            }
            addTransform(composer, "builtin:rule:experience",
                         "src/lib/func_002190AC.c", "func_002190AC", std::move(edits));
            manifest.experiencePercent = expPct;
        }
    }

    // Status strength (Poison / Power Up / Power Down + 32-bit clamping)
    {
        const int poison = rules.unavailable("statusPoison").isEmpty() ? rules.value("poisonStrength") : 10;
        const int powerUp = rules.unavailable("statusPowerUp").isEmpty() ? rules.value("powerUpStrength") : 10;
        const int powerDown = rules.unavailable("statusPowerDown").isEmpty() ? rules.value("powerDownStrength") : 10;
        if (poison != 10 || powerUp != 10 || powerDown != 10) {
            if (poison != 10) {
                addTransform(
                    composer, "builtin:rule:statusPoison",
                    "src/battle/loader_00213b10/battle_effect_pool_and_animations.c", {},
                    {{"const double float_00229ef8 = 0.1;",
                      QString("const double float_00229ef8 = %1 / 100.0;").arg(poison).toLatin1()}});
                manifest.gameRules["poisonStrength"] = poison;
            }
            if (powerUp != 10) {
                addTransform(
                    composer, "builtin:rule:statusPowerUp",
                    "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c",
                    "battle_actor_increase_stat_modifier",
                    {{"battle_actor_apply_stat_modifier(record, 0.1f);",
                      QString("battle_actor_apply_stat_modifier(record, %1.0f / 100.0f);").arg(powerUp).toLatin1()}});
                manifest.gameRules["powerUpStrength"] = powerUp;
            }
            if (powerDown != 10) {
                addTransform(
                    composer, "builtin:rule:statusPowerDown",
                    "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c",
                    "battle_actor_decrease_stat_modifier",
                    {{"battle_actor_apply_stat_modifier(record, -0.1f);",
                      QString("battle_actor_apply_stat_modifier(record, -%1.0f / 100.0f);").arg(powerDown).toLatin1()}});
                manifest.gameRules["powerDownStrength"] = powerDown;
            }
            addTransform(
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
        }
    }

    // Combat math & status recovery (0022a280)
    if (rules.unavailable("alignmentCap").isEmpty() && ruleChanged("alignmentCap", 5)) {
        const int cap = rules.value("alignmentCap");
        addTransform(
            composer, "builtin:rule:alignmentCap",
            "src/battle/loader_0022a280/battle_roster_rules_and_modifiers.c",
            "battle_compute_alignment_delta",
            {{"if (da > 5) {\n        da = 5;\n    }\n    if (da < -5) {\n        da = -5;\n    }",
              QString("if (da > %1) {\n        da = %1;\n    }\n    if (da < -%1) {\n        da = -%1;\n    }")
                  .arg(cap)
                  .toLatin1()}});
        manifest.gameRules["alignmentCap"] = cap;
    }
    if (rules.unavailable("resistance").isEmpty() && ruleChanged("resistanceStrength", 100)) {
        const int resPct = rules.value("resistanceStrength");
        const QByteArray expr =
            resPct == 0
                ? QByteArray("amount = (power - defense + luck_difference) * variation;")
                : QString("{\n"
                          "        const float lc_div = 10000.0f / %1.0f;\n"
                          "        amount = (power - defense + luck_difference) * (lc_div - resistance) / lc_div * variation;\n"
                          "    }")
                      .arg(resPct)
                      .toLatin1();
        addTransform(
            composer, "builtin:rule:resistance",
            "src/battle/loader_0022a280/battle_attack_amount.c",
            "battle_compute_attack_amount",
            {{"amount = (power - defense + luck_difference) * (100.0f - resistance) / 100.0f * variation;",
              expr}});
        manifest.gameRules["resistanceStrength"] = resPct;
    }
    if (rules.unavailable("tactics").isEmpty() &&
        (ruleChanged("tacticAuto", -1) || ruleChanged("tacticStrong", 0) ||
         ruleChanged("tacticLeader", 1) || ruleChanged("tacticWeak", 0))) {
        addTransform(
            composer, "builtin:rule:tactics",
            "src/battle/loader_0022a280/battle_action_targets_and_effects.c", {},
            {{"s8 D_801F6A00[4] = { -1, 0, 1, 0 };",
              QString("s8 D_801F6A00[4] = { %1, %2, %3, %4 };")
                  .arg(rules.value("tacticAuto"))
                  .arg(rules.value("tacticStrong"))
                  .arg(rules.value("tacticLeader"))
                  .arg(rules.value("tacticWeak"))
                  .toLatin1()}});
        manifest.gameRules["tacticAuto"] = rules.value("tacticAuto");
        manifest.gameRules["tacticStrong"] = rules.value("tacticStrong");
        manifest.gameRules["tacticLeader"] = rules.value("tacticLeader");
        manifest.gameRules["tacticWeak"] = rules.value("tacticWeak");
    }
    if (rules.unavailable("elements").isEmpty() && ruleChanged("elementAffinity", 4)) {
        const int amt = rules.value("elementAffinity");
        addTransform(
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
        manifest.gameRules["elementAffinity"] = amt;
    }
    if (rules.unavailable("weapons").isEmpty() && ruleChanged("weaponAffinity", 2)) {
        const int amt = rules.value("weaponAffinity");
        addTransform(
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
        manifest.gameRules["weaponAffinity"] = amt;
    }
    if (rules.unavailable("statusParalysis").isEmpty() && ruleChanged("paralysisRecoveryChance", -1)) {
        const int chance = rules.value("paralysisRecoveryChance");
        addTransform(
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
        manifest.gameRules["paralysisRecoveryChance"] = chance;
    }
    if (rules.unavailable("statusSleep").isEmpty() && ruleChanged("sleepRecoveryChance", -1)) {
        const int chance = rules.value("sleepRecoveryChance");
        addTransform(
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
        addTransform(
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
        manifest.gameRules["sleepRecoveryChance"] = chance;
    }

    // -------------------------------------------------------------------------
    // 3. Weapon Status (Poison / Power Up / Power Down on physical hit -> Wave A)
    // -------------------------------------------------------------------------
    {
        bool needsWeaponStatus = false;
        for (const auto &item : project.records(Table::Items)) {
            if (WeaponStatus::isWeapon(item.bytes) &&
                (u8(item.bytes, WeaponStatus::offset) & WeaponStatus::extensionMask)) {
                needsWeaponStatus = true;
                break;
            }
        }
        if (needsWeaponStatus) {
            addTransform(
                composer, "builtin:rule:weaponStatus_decl",
                "src/battle/loader_0022a280/battle_turn_resolution.c", {},
                {{"static void func_0022A964(",
                  "static void func_0022B06C(void *record, u8 *state);\n"
                  "static void func_0022A964("}});
            addTransform(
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
            manifest.weaponStatus = true;
        }
    }

    // -------------------------------------------------------------------------
    // 4. Scenario Stage Map BGM (D_801E7E10[67] in ovl_07 when mission tables aren't relocated)
    // -------------------------------------------------------------------------
    if (!options.relocateMissionTables) {
        const QByteArray retailWorld = acceptedRomBytes(0x13c550, 67 * 12);
        QMap<int, int> bgmOverrides;
        if (const auto &sc = project.scenarios()) {
            for (auto it = sc->entries().cbegin(); it != sc->entries().cend(); ++it) {
                const int k = it.key();
                if (k < 0 || k >= 67 || it->bgmTrack < 0)
                    continue;
                if (it->bgmTrack != int(u8(retailWorld, k * 12 + 7)))
                    bgmOverrides[k] = it->bgmTrack;
            }
        } else if (const auto prior = ShiftableManifest::read(project.rom())) {
            for (auto it = prior->scenarioBgmTracks.cbegin(); it != prior->scenarioBgmTracks.cend(); ++it) {
                const int k = it.key();
                if (k >= 0 && k < 67 && it.value() != int(u8(retailWorld, k * 12 + 7)))
                    bgmOverrides[k] = it.value();
            }
        }
        if (!bgmOverrides.isEmpty()) {
            auto formatTable = [&](bool applyOverrides) {
                QByteArray out = "StageMapParameters D_801E7E10[67] = {\n";
                for (int k = 0; k < 67; ++k) {
                    const int off = k * 12;
                    const int b7 = (applyOverrides && bgmOverrides.contains(k))
                                       ? bgmOverrides.value(k)
                                       : int(u8(retailWorld, off + 7));
                    out += QString("    { { %1, %2, %3 }, { %4, %5 }, %6, %7, %8, %9, %10, %11 },\n")
                               .arg(u8(retailWorld, off + 0))
                               .arg(u8(retailWorld, off + 1))
                               .arg(u8(retailWorld, off + 2))
                               .arg(u8(retailWorld, off + 3))
                               .arg(u8(retailWorld, off + 4))
                               .arg(u8(retailWorld, off + 5))
                               .arg(u8(retailWorld, off + 6))
                               .arg(b7)
                               .arg(u8(retailWorld, off + 8))
                               .arg(u8(retailWorld, off + 9))
                               .arg(u16(retailWorld, off + 10))
                               .toLatin1();
                }
                out += "};";
                return out;
            };
            addTransform(composer, "builtin:scenario_bgm",
                         "src/overlays/descriptor_07/stage_map_commands_and_routes.c", {},
                         {{formatTable(false), formatTable(true)}});
            manifest.scenarioBgmTracks = bgmOverrides;
        }
    }

    // -------------------------------------------------------------------------
    // 5. Persuasion Table 1 (func_00214750 in 00213b10 -> unconditional Wave A)
    // -------------------------------------------------------------------------
    const QString phasesUnit = "src/battle/loader_00213b10/battle_phases_menu_and_recruitment.c";
    if (options.relocatePersuasion) {
        addBodyReplace(
            composer, "builtin:encounters:persuasion_table1", phasesUnit, "func_00214750",
            "{\n"
            "    extern u8 lc_persuasion_key[];\n"
            "    u8 *data;\n"
            "    int group;\n"
            "    int row;\n"
            "    int score;\n"
            "\n"
            "    if (!first_class || (u32)first_class >= 256U || (u32)second_class >= 256U) {\n"
            "        return 0;\n"
            "    }\n"
            "    data = (u8 *)resource_dma_read(0, (u32)lc_persuasion_key);\n"
            "    if (!data) {\n"
            "        return 0;\n"
            "    }\n"
            "    group = data[16 + second_class];\n"
            "    row = ((const u16 *)(data + 272))[first_class];\n"
            "    score = data[row + group];\n"
            "    resource_free(data);\n"
            "    return score;\n"
            "}\n");
    }

    // -------------------------------------------------------------------------
    // 6. Creature Rewards (func_00101DDC in ovl_07 -> unconditional Wave A)
    // -------------------------------------------------------------------------
    if (options.rewardsActive || options.customSquads) {
        const QString rewardUnit = "src/lib/stage_map_initialize_and_resume.c";
        QByteArray decls =
            "typedef struct { u16 item[3], weight[3]; u32 reserved; } LcRewardRow;\n"
            "extern u8 lc_reward_rows[];\n"
            "extern void func_0002de50(u32 rom, void *destination, u32 size);\n";
        if (options.customSquads) {
            decls += customStateTypeDecls();
            decls +=
                "static void lc_read_rewards(u32 rom, LcRewardRow *row, u32 size)\n"
                "{\n"
                "    LcCustomState *state = &lc_custom_state;\n"
                "    unsigned int i;\n"
                "    if (!state->active) {\n"
                "        func_0002de50(rom, row, size);\n"
                "        return;\n"
                "    }\n"
                "    for (i = 0; i < 3; ++i) {\n"
                "        row->item[i] = state->profile.reward[i].item;\n"
                "        row->weight[i] = state->profile.reward[i].weight;\n"
                "    }\n"
                "    if (state->persuaded || !(row->weight[0] | row->weight[1] | row->weight[2])) {\n"
                "        row->item[0] = 0;\n"
                "        row->weight[0] = 1;\n"
                "    }\n"
                "}\n"
                "static u32 lc_roll_reward(void)\n"
                "{\n"
                "    LcCustomState *state = &lc_custom_state;\n"
                "    int skip;\n"
                "    if (!state->active) return func_00022e60();\n"
                "    skip = state->persuaded || !(state->profile.reward[0].weight |\n"
                "           state->profile.reward[1].weight | state->profile.reward[2].weight);\n"
                "    state->pending = 0;\n"
                "    state->active = 0;\n"
                "    state->persuaded = 0;\n"
                "    state->talk_record = 0;\n"
                "    return skip ? 0 : func_00022e60();\n"
                "}\n";
        } else {
            decls +=
                "static void lc_read_rewards(u32 rom, LcRewardRow *row, u32 size) { func_0002de50(rom, row, size); }\n"
                "static u32 lc_roll_reward(void) { return func_00022e60(); }\n";
        }
        addTransform(composer, "builtin:encounters:rewards_decl", rewardUnit, {},
                     {{"void func_00101DDC(void)", decls + "void func_00101DDC(void)"}});
        addTransform(
            composer, "builtin:encounters:rewards_roll", rewardUnit, "func_00101DDC",
            {{"                const u16 *row = D_801EDB18[0];\n"
              "                u16 value;\n"
              "                index = 0;\n"
              "                if (*row != 0) {\n"
              "                    /* KMC barrier: preserves loop weighting and read/compare backedge codegen. */\n"
              "                    /* The original has a separate first comparison read. */\n"
              "                    value = *(volatile u16 *)row;\n"
              "                    do {\n"
              "                        if (value != source_index) {\n"
              "                            row += 4;\n"
              "                            value = *row;\n"
              "                            ++index;\n"
              "                        } else {\n"
              "                            break;\n"
              "                        }\n"
              "                    } while (value != 0);\n"
              "                }\n"
              "                code = ((const u16 *)D_801EDB18 + 1)[index * 4 + (s32)func_00022e60() % 3];",
              "                LcRewardRow lc_reward;\n"
              "                u32 lc_first, lc_second, lc_total, lc_roll;\n"
              "                lc_read_rewards((u32)lc_reward_rows + (u32)source_index * 16U, &lc_reward, 16U);\n"
              "                lc_roll = lc_roll_reward();\n"
              "                lc_first = lc_reward.weight[0];\n"
              "                lc_second = lc_first + lc_reward.weight[1];\n"
              "                lc_total = lc_second + lc_reward.weight[2];\n"
              "                lc_roll %= lc_total;\n"
              "                code = lc_reward.item[lc_roll < lc_first ? 0 : lc_roll < lc_second ? 1 : 2];"}});
    }

    // -------------------------------------------------------------------------
    // 7. Encounter Tables (D_801ED740 + D_801ED760) + Encounter Rate + Scenario Rates + Custom Encounters (100% Wave A)
    // -------------------------------------------------------------------------
    {
        const QByteArray retailRates = acceptedRomBytes(Encounters::rateOffset, Encounters::terrainCount);
        const QByteArray retailSlots = acceptedRomBytes(Encounters::slotOffset, Encounters::terrainCount);
        const QByteArray retailPools = acceptedRomBytes(Encounters::poolOffset, Encounters::poolCount * Encounters::slotCount * 2);
        QByteArray curRates = retailRates, curSlots = retailSlots, curPools = retailPools;
        if (project.encounters()) {
            curRates = project.encounters()->rateBytes();
            curSlots = project.encounters()->slotBytes();
            curPools = project.encounters()->retailPoolBytes();
        } else if (const auto prior = ShiftableManifest::read(project.rom());
                   prior && prior->shiftedScopes.contains("ovl_07")) {
            if (prior->encounterRates.size() == Encounters::terrainCount) curRates = prior->encounterRates;
            if (prior->encounterSlots.size() == Encounters::terrainCount) curSlots = prior->encounterSlots;
            if (prior->encounterPools.size() == Encounters::poolCount * Encounters::slotCount * 2) curPools = prior->encounterPools;
        } else {
            curRates = project.rom().bytes().mid(Encounters::rateOffset, Encounters::terrainCount);
            curSlots = project.rom().bytes().mid(Encounters::slotOffset, Encounters::terrainCount);
            curPools = project.rom().bytes().mid(Encounters::poolOffset, Encounters::poolCount * Encounters::slotCount * 2);
        }
        if (curRates != retailRates || curSlots != retailSlots || curPools != retailPools) {
            auto fmtRates = [](const QByteArray &rates) {
                QByteArray out = "const u8 D_801ED740[32] = {\n";
                for (int row = 0; row < 2; ++row) {
                    out += "   ";
                    for (int col = 0; col < 16; ++col) {
                        const int idx = row * 16 + col;
                        const int v = idx < rates.size() ? int(u8(rates, idx)) : 0;
                        out += " " + QByteArray::number(v) + ",";
                    }
                    out += "\n";
                }
                out += "};";
                return out;
            };
            auto fmtChoices = [](const QByteArray &terrainSlots, const QByteArray &pools) {
                QByteArray raw(952, 0);
                raw.replace(0, 30, terrainSlots);
                raw.replace(52, 900, pools);
                QByteArray out = "const StageMapEncounterChoices D_801ED760 = {\n    {";
                for (int i = 0; i < 30; ++i)
                    out += (i ? ", " : " ") + QByteArray::number(int(u8(raw, i)));
                out += " },\n    {\n";
                for (int r = 0; r < 46; ++r) {
                    out += "        {";
                    for (int c = 0; c < 20; ++c)
                        out += (c ? ", " : " ") + QByteArray::number(int(u8(raw, 30 + r * 20 + c)));
                    out += " },\n";
                }
                out += "    },\n    { " + QByteArray::number(int(u8(raw, 950))) + ", " +
                       QByteArray::number(int(u8(raw, 951))) + " },\n};";
                return out;
            };
            QVector<ShiftableAnchoredEdit> tableEdits;
            if (curRates != retailRates)
                tableEdits.append(ShiftableAnchoredEdit{fmtRates(retailRates), fmtRates(curRates)});
            if (curSlots != retailSlots || curPools != retailPools)
                tableEdits.append(ShiftableAnchoredEdit{fmtChoices(retailSlots, retailPools), fmtChoices(curSlots, curPools)});
            addTransform(composer, "builtin:encounters:tables",
                         "src/overlays/descriptor_07/stage_map_events_and_outcomes.c", {},
                         std::move(tableEdits));
            if (curRates != retailRates) manifest.encounterRates = curRates;
            if (curSlots != retailSlots) manifest.encounterSlots = curSlots;
            if (curPools != retailPools) manifest.encounterPools = curPools;
        }
    }
    {
        const auto globalRate = project.encounters() ? project.encounters()->globalRate()
                                                     : EncounterRate::load(project.rom());
        const bool globalDiffers =
            globalRate.divisor() != 72000U || globalRate.normalPassCount() != 51U ||
            globalRate.alternatePassCount() != 11U;
        const bool hasScenarioRates =
            project.encounters() ? project.encounters()->scenarioRates().hasOverrides()
                                 : ScenarioRates::placement(project.rom()).has_value();

        if (globalDiffers || hasScenarioRates || options.customSquads) {
            const QString encUnit = "src/lib/stage_map_select_random_encounter.c";
            QByteArray decls =
                "extern void func_0002de50(u32 rom, void *destination, u32 size);\n"
                "typedef struct { u32 divisor, pass_count; } LcEncounterRoll;\n"
                "typedef struct { LcEncounterRoll branch[2]; } LcEncounterRates;\n";
            if (hasScenarioRates)
                decls += "extern u8 lc_scenario_rates_rom[];\n";
            if (options.customSquads) {
                decls += customStateTypeDecls();
                decls += "extern u8 lc_custom_index[];\n";
                if (options.customPoolSlots > 10)
                    decls += "extern u8 lc_custom_pairs_rom[];\n";
                if (options.expandedArmies) {
                    decls += "extern u8 lc_enemy_types[];\n";
                } else {
                    decls +=
                        "typedef struct { u8 pad0[0x11]; u8 primary_class_id; u8 pad1[0x22]; } LcScenChar;\n"
                        "typedef struct { u8 number; u8 flags; u8 pad[0x17]; } LcSquadRec;\n"
                        "extern LcScenChar g_scenario_character_records[];\n"
                        "extern LcSquadRec g_squad_records[];\n";
                }
                const int poolSlots = options.customPoolSlots;
                QByteArray sel;
                sel += "u32 lc_custom_select(u32 retail_class, u32 pool, u32 pair_index)\n{\n";
                sel += "    u32 slot, source, key, id, available;\n";
                sel += "    LcCustomState *state = &lc_custom_state;\n";
                sel += "    state->pending = 0; state->active = 0; state->persuaded = 0; state->talk_record = 0;\n";
                sel += "    if (pool < 1 || pool > 45) return retail_class;\n";
                sel += QString("    if (pair_index >= %1U) return retail_class;\n").arg(poolSlots * 2).toLatin1();
                sel += "    slot = pair_index / 2;\n";
                if (poolSlots > 10) {
                    sel += QString("    {\n"
                                   "        u32 address = (u32)lc_custom_pairs_rom + (pool - 1U) * %1U + pair_index;\n"
                                   "        u32 word;\n"
                                   "        func_0002de50(address & ~3U, &word, 4);\n"
                                   "        retail_class = (word >> ((3U - (address & 3U)) * 8U)) & 255U;\n"
                                   "    }\n")
                               .arg(poolSlots * 2)
                               .toLatin1();
                }
                sel += "    key = D_8018F481;\n";
                sel += QString("    func_0002de50((u32)lc_custom_index + (key * %1U + slot) * 4U, &source, 4);\n")
                           .arg(poolSlots)
                           .toLatin1();
                sel += "    if (source == 0) return retail_class;\n";
                sel += "    func_0002de50(source, &state->profile, sizeof(LcCustomProfile));\n";
                sel += "    if (state->profile.enabled != 1 || state->profile.member_count < 2 ||\n"
                       "        state->profile.member_count > 5 || state->profile.runtime_key != key ||\n"
                       "        state->profile.terrain_slot != slot || state->profile.member[0].class_id < 2)\n"
                       "        return retail_class;\n";
                sel += "    available = 0;\n";
                if (options.expandedArmies) {
                    sel += "    for (id = 1; id < 255U && available < state->profile.member_count; ++id)\n"
                           "        if (lc_enemy_types[id] == 0) ++available;\n";
                } else {
                    sel += "    for (id = 1; id < 99U && available < state->profile.member_count; ++id)\n"
                           "        if (!g_scenario_character_records[id].primary_class_id) ++available;\n";
                }
                sel += "    if (available < state->profile.member_count) return 0;\n";
                if (!options.expandedArmies) {
                    sel += "    for (id = 30; id < 50; ++id)\n"
                           "        if (!(g_squad_records[id].flags & 1)) break;\n"
                           "    if (id == 50) return 0;\n";
                }
                sel += "    state->pending = 1; state->active = 1;\n";
                sel += "    return state->profile.member[0].class_id;\n";
                sel += "}\n";
                decls += sel;
            }
            addTransform(composer, "builtin:encounters:dispatcher_decls", encUnit, {},
                         {{"extern s32 map_unit_squad_has_equipment(void *, u16);",
                           "extern s32 map_unit_squad_has_equipment(void *, u16);\n" + decls}});

            QByteArray body;
            body += "{\n"
                    "    u8 candidates[30];\n"
                    "    LcEncounterRates rates;\n"
                    "    const LcEncounterRates *active;\n"
                    "    const LcEncounterRoll *roll;\n"
                    "    s32 index, remaining, selected, weight;\n"
                    "    MapUnit *unit;\n"
                    "    u32 row;\n"
                    "\n"
                    "    row = D_801E7E10[D_8018F481].encounter_index;\n"
                    "    if (row < 3) return;\n"
                    "    if (stage_is_id_3f_to_42() && D_8018F481 == 0x3F && D_802305CD) {\n"
                    "        MapUnit *early_unit;\n"
                    "        s32 early_value, early_index;\n"
                    "        void *early_parameter;\n"
                    "        s32 early_code;\n"
                    "        D_801F0E00 = D_802305CC;\n"
                    "        early_index = D_801F0E00;\n"
                    "        early_value = D_802305C0;\n"
                    "        early_parameter = D_8018F58C;\n"
                    "        early_unit = g_map_unit_ptrs[early_index];\n"
                    "        early_value += 0x100;\n"
                    "        early_code = 0x2E;\n"
                    "        D_801F0E04 = early_value;\n"
                    "        stage_map_begin_camera_action(early_unit->pos[0], early_unit->pos[1],\n"
                    "                                      early_unit->pos[2], early_parameter, early_code);\n"
                    "        return;\n"
                    "    }\n"
                    "    if (D_801F0DE0 || D_801F0DFC || D_801F3610 ||\n"
                    "        (D_801F365D & 2) || (D_801976BA & 1) || D_801968BD) {\n"
                    "        return;\n"
                    "    }\n";
            if (hasScenarioRates) {
                body += "    func_0002de50((u32)lc_scenario_rates_rom + (u32)D_8018F481 * sizeof(rates), &rates, sizeof(rates));\n"
                        "    active = &rates;\n";
            } else {
                body += QString("    rates.branch[0].divisor = %1U;\n"
                                "    rates.branch[0].pass_count = %2U;\n"
                                "    rates.branch[1].divisor = %1U;\n"
                                "    rates.branch[1].pass_count = %3U;\n"
                                "    active = &rates;\n")
                            .arg(globalRate.divisor())
                            .arg(globalRate.alternatePassCount())
                            .arg(globalRate.normalPassCount())
                            .toLatin1();
            }
            body += "    roll = &active->branch[func_0005c110(0x11) != 0];\n"
                    "    if (func_00022e60() % roll->divisor >= roll->pass_count) return;\n"
                    "    for (index = 0; index < 30; ++index) candidates[index] = index;\n"
                    "    for (remaining = 30; remaining; --remaining) {\n"
                    "        index = (s32)(func_00022e60() % (u32)remaining);\n"
                    "        selected = candidates[index];\n"
                    "        unit = g_map_unit_ptrs[selected];\n"
                    "        if ((unit->flags & (MAP_UNIT_FLAG_MOVING | MAP_UNIT_FLAG_CLASH_ALT |\n"
                    "                            MAP_UNIT_FLAG_ACTIVE | MAP_UNIT_FLAG_WAKEABLE)) ==\n"
                    "            (MAP_UNIT_FLAG_MOVING | MAP_UNIT_FLAG_ACTIVE | MAP_UNIT_FLAG_WAKEABLE) &&\n"
                    "            !unit->word_78 && !func_0012DA9C(unit) && func_0012DA10(unit)) {\n"
                    "            u8 terrain = ((u8 **)g_scenario_resource_containers)[D_800E7AC3][unit->map_cell];\n"
                    "            weight = D_801ED740[terrain];\n"
                    "            if (map_unit_squad_has_equipment(unit, 0xF2)) weight *= 2;\n"
                    "            if ((s32)(func_00022e60() % 100U) < weight) {\n"
                    "                u32 kind = D_801ED760.kind[terrain];\n"
                    "                if (kind) {\n"
                    "                    u32 pool = row - 3U;\n"
                    "                    u32 pair = (kind - 1U) * 2U + (func_00022e60() & 1U);\n"
                    "                    u32 value = pair < 20U\n"
                    "                        ? ((const u8 *)D_801ED760.choices + 2)[pool * 20U + pair]\n"
                    "                        : 0U;\n";
            if (options.customSquads)
                body += "                    value = lc_custom_select(value, pool, pair);\n";
            body += "                    if (value) {\n"
                    "                        D_801F0E04 = (s32)(value + 0x100U);\n"
                    "                        D_801F0E00 = selected;\n"
                    "                        stage_map_begin_camera_action(unit->pos[0], unit->pos[1], unit->pos[2],\n"
                    "                                                      D_8018F58C, 0x2E);\n"
                    "                        return;\n"
                    "                    }\n"
                    "                }\n"
                    "            }\n"
                    "        }\n"
                    "        for (; index + 1 < remaining; ++index) candidates[index] = candidates[index + 1];\n"
                    "    }\n"
                    "}\n";
            addBodyReplace(composer, "builtin:encounters:dispatcher", encUnit, "func_0013C060",
                           std::move(body));
            if (!hasScenarioRates && globalDiffers)
                manifest.encounterRate = globalRate.json();
        }
    }

    if (options.customSquads) {
        const bool bugfix211 = tools.bugfixes().isEnabled("wild_monster_talk_table_and_target_fixes");

        // 7a. ovl_07/stage_map_camera_actions.c: lc_card_message
        {
            const QString camUnit = "src/overlays/descriptor_07/stage_map_camera_actions.c";
            QByteArray helper = customStateTypeDecls() +
                "static void lc_card_message(int window, int text, int x, int y, int tx, int ty, int packed, int a, int b)\n"
                "{\n"
                "    func_000ec838((u8)window, (u16)((lc_custom_state.pending && lc_custom_state.active) ? 15 : text),\n"
                "                  (u16)x, (u16)y, (u16)tx, (u16)ty, (s16)packed, (u8)a, (u8)b);\n"
                "}\n";
            addTransform(composer, "builtin:encounters:card_message_decl", camUnit, {},
                         {{"s32 func_0010DDB4(", helper + "s32 func_0010DDB4("}});
            addTransform(
                composer, "builtin:encounters:card_message", camUnit, "func_0010DDB4",
                {{"                D_801F36D0 = 0x1B9U;\n"
                  "                stage_map_clear_all_unit_paths();\n"
                  "                func_000ec838(",
                  "                D_801F36D0 = 0x1B9U;\n"
                  "                stage_map_clear_all_unit_paths();\n"
                  "                lc_card_message("}});
        }

        // 7b. ovl_02/dialogue_window_and_text_playback.c: lc_card_text
        {
            const QString dlgUnit = "src/overlays/descriptor_02/dialogue_window_and_text_playback.c";
            QByteArray helper = customStateTypeDecls() +
                "static u8 *lc_card_text(u8 *archive, u32 index)\n"
                "{\n"
                "    if (index == 15U && lc_custom_state.pending && lc_custom_state.active)\n"
                "        return lc_custom_state.profile.message;\n"
                "    return archive + ((const u32 *)archive)[index];\n"
                "}\n";
            addTransform(composer, "builtin:encounters:card_text_decl", dlgUnit, {},
                         {{"void func_000E5968(s16 windowId)", helper + "void func_000E5968(s16 windowId)"}});
            addTransform(
                composer, "builtin:encounters:card_text", dlgUnit, "func_000E5968",
                {{"        u8 *text = archive + ((u32 *)archive)[\n"
                  "            ((D_800E7A58.command & 0x3F) << 8) | D_800E7A58.textIndex];",
                  "        u8 *text = lc_card_text(archive,\n"
                  "            ((D_800E7A58.command & 0x3F) << 8) | D_800E7A58.textIndex);"}});
        }

        // 7c. 0023a3a0/battle_scenario_squad_setup.c: func_0023B048 materializer
        {
            const QString matUnit = "src/lib/loader_0023a3a0/battle_scenario_squad_setup.c";
            if (options.expandedArmies) {
                addBodyReplace(
                    composer, "builtin:encounters:capacity_materializer", matUnit, "func_0023B048",
                    "{\n"
                    "    extern void lc_capacity_neutral_construct(void);\n"
                    "    lc_capacity_neutral_construct();\n"
                    "}\n");
            } else {
                QByteArray helper = customStateTypeDecls() +
                    "static int lc_custom_materialize(SquadRecord *source, int base_level)\n"
                    "{\n"
                    "    LcCustomState *state = &lc_custom_state;\n"
                    "    u32 available, id, member, count, free_id[5];\n"
                    "    CharacterRecord *record;\n"
                    "    const LcCustomMember *spec;\n"
                    "    if (!state->pending || !state->active) return 0;\n"
                    "    state->pending = 0;\n"
                    "    count = state->profile.member_count;\n"
                    "    if (count < 2 || count > 5) { state->active = 0; return 0; }\n"
                    "    available = 0;\n"
                    "    for (id = 1; id < 99U && available < count; ++id)\n"
                    "        if (!g_scenario_character_records[id].primary_class_id) free_id[available++] = id;\n"
                    "    if (available < count) { state->active = 0; return 0; }\n"
                    "    for (member = 0; member < count; ++member) {\n"
                    "        int lvl;\n"
                    "        id = free_id[member];\n"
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
                addTransform(composer, "builtin:encounters:custom_materializer_decl", matUnit, {},
                             {{"void func_0023B048(void)", helper + "void func_0023B048(void)"}});
                addTransform(
                    composer, "builtin:encounters:custom_materializer", matUnit, "func_0023B048",
                    {{"    squad->flags = 0x81;",
                      "    squad->flags = 0x81;\n"
                      "    if (lc_custom_materialize(squad, level)) return;"}});
            }
        }

        // 7d. 00213b10/battle_phases_menu_and_recruitment.c: all custom encounter battle helpers
        {
            const bool zeroSmcHighAttack = tools.highAttack().enabled();
            QByteArray helpers = customStateTypeDecls();
            if (options.expandedArmies) {
                helpers += "extern void *lc_capacity_talk_target(void);\n";
                helpers += "extern u8 lc_enemy_types[];\n";
            }
            helpers +=
                "static int lc_custom_battle_active(void)\n"
                "{\n"
                "    LcCustomState *state = &lc_custom_state;\n"
                "    if (!state->active) return 0;\n"
                "    if (!(g_battle_clash_descriptor.flags & 0x40)) {\n"
                "        state->pending = 0; state->active = 0; state->persuaded = 0; state->talk_record = 0;\n"
                "        return 0;\n"
                "    }\n"
                "    return 1;\n"
                "}\n"
                "static int lc_free_player_slot(void)\n"
                "{\n"
                "    int slot;\n"
                "    for (slot = 1; slot < PLAYER_CHARACTER_TABLE_COUNT; ++slot)\n"
                "        if (!g_player_character_records[slot].record.primary_class_id) return slot;\n"
                "    return 0;\n"
                "}\n"
                "static int lc_talk_result(int result)\n"
                "{\n"
                "    if (result || lc_free_player_slot()) return result;\n"
                "    lc_custom_state.persuaded = 0;\n"
                "    return 2;\n"
                "}\n"
                "void *lc_talk_target(void)\n"
                "{\n"
                "    if (lc_custom_battle_active() && lc_custom_state.talk_record)\n"
                "        return lc_custom_state.talk_record;\n"
                "    return battle_roster_find_first_side_one();\n"
                "}\n"
                "static s32 lc_custom_persuade(BattleRosterRecord *target, u32 index, const BattleRosterRecord *leader)\n"
                "{\n"
                "    LcCustomState *state = &lc_custom_state;\n"
                "    u32 chance, i;\n"
                "    BattleRosterRecord *actor;\n"
                "    if (!lc_custom_battle_active() || !state->profile.persuasion) return -1;\n"
                "    state->persuaded = 0;\n"
                "    state->talk_record = target;\n"
                "    for (i = index + 1; i < 20; ++i) {\n"
                "        actor = battle_roster_lookup_actor((s32)i);\n"
                "        if (actor && !battle_actor_is_absent_or_has_flag_0(actor) && !battle_actor_has_flag_1(actor) &&\n"
                "            !battle_actor_has_flag_3(actor) && !battle_actor_has_flag_2(actor) &&\n"
                "            battle_actor_is_side_one(actor)) return 2;\n"
                "    }\n"
                "    chance = state->profile.chance;\n"
                "    if (leader) {\n"
                "        for (i = 0; i < 3; ++i) {\n"
                "            if (state->profile.bonus[i].class_id == leader->primary_class_id.bytes.low) {\n"
                "                chance += state->profile.bonus[i].bonus;\n"
                "                break;\n"
                "            }\n"
                "        }\n"
                "    }\n"
                "    if (chance > 100) chance = 100;\n"
                "    if (!chance || (chance < 100 && (u32)(rand() % 100) >= chance)) return 2;\n"
                "    state->persuaded = 1;\n"
                "    return 0;\n"
                "}\n"
                "static s32 lc_custom_retreat(const BattleRosterRecord *actor)\n"
                "{\n"
                "    u32 hp, maximum, threshold;\n"
                "    if (!lc_custom_battle_active()) return -1;\n"
                "    threshold = lc_custom_state.profile.retreat_hp;\n"
                "    hp = actor->hp;\n"
                "    maximum = actor->max_hp;\n"
                "    return threshold && maximum && hp * 100 / maximum <= threshold;\n"
                "}\n"
                "static void lc_action_budget(BattleSceneContext *scene, int cost)\n"
                "{\n"
                "    if (lc_custom_battle_active()) {\n"
                "        if (scene->field_01B0 > 0) scene->field_01B0 = 2;\n"
                "    } else {\n"
                "        scene->field_01B0 -= cost;\n"
                "    }\n"
                "    if (scene->field_01AC == 260.0f) scene->field_01AC = 0;\n"
                "}\n"
                "static u32 lc_menu_iterator(u32 cursor)\n"
                "{\n"
                "    u32 next = battle_command_next_offset(cursor);\n"
                "    BattleCommandStream *stream = g_battle_command_stream;\n"
                "    u32 cap;\n"
                "    if (next != cursor) return next;\n"
                "    if (!stream || stream->length <= 0) return (u32)-1;\n";
            if (zeroSmcHighAttack) {
                helpers += "    cap = ((u32)stream >= 0x80400000U) ? 0xEF9CU : (u32)sizeof(stream->commands);\n";
            } else {
                helpers += "    cap = (u32)sizeof(stream->commands);\n";
            }
            helpers +=
                "    while (++next < (u32)stream->length && next < cap) {\n"
                "        u8 command = stream->commands[next];\n"
                "        if (command != 0 && command != 255) return next;\n"
                "    }\n"
                "    return (u32)-1;\n"
                "}\n";

            addTransform(composer, "builtin:encounters:phases_decls", phasesUnit, {},
                         {{"int battle_is_special_encounter(void)",
                           helpers + "int battle_is_special_encounter(void)"}});

            QVector<ShiftableAnchoredEdit> recruitEdits;
            recruitEdits.append(ShiftableAnchoredEdit{
                "    destination_index = find_empty_player_character_slot();",
                "    destination_index = lc_free_player_slot();\n    if (!destination_index) return;"});
            QByteArray actorGuard;
            if (options.expandedArmies) {
                if (bugfix211) {
                    actorGuard =
                        "    { BattleRosterRecord *lc_t = (BattleRosterRecord *)lc_talk_target();\n"
                        "      if (lc_t && lc_t != (BattleRosterRecord *)battle_roster_find_first_side_one()) actor = lc_t; }\n"
                        "    if (!destination_index || !actor || lc_enemy_types[actor->member_index] != 1) return;\n"
                        "    destination = &g_player_character_records[destination_index];";
                } else {
                    actorGuard =
                        "    { BattleRosterRecord *lc_t = (BattleRosterRecord *)lc_talk_target();\n"
                        "      actor = (lc_t && lc_t != (BattleRosterRecord *)battle_roster_find_first_side_one())\n"
                        "          ? lc_t : (BattleRosterRecord *)lc_capacity_talk_target(); }\n"
                        "    if (!destination_index || !actor || lc_enemy_types[actor->member_index] != 1) return;\n"
                        "    destination = &g_player_character_records[destination_index];";
                }
            } else {
                if (bugfix211) {
                    actorGuard =
                        "    { BattleRosterRecord *lc_t = (BattleRosterRecord *)lc_talk_target();\n"
                        "      if (lc_t && lc_t != (BattleRosterRecord *)battle_roster_find_first_side_one()) actor = lc_t; }\n"
                        "    destination = &g_player_character_records[destination_index];";
                } else {
                    actorGuard =
                        "    actor = (BattleRosterRecord *)lc_talk_target();\n"
                        "    destination = &g_player_character_records[destination_index];";
                }
            }
            recruitEdits.append(ShiftableAnchoredEdit{
                "    destination = &g_player_character_records[destination_index];",
                actorGuard});
            addTransform(composer, "builtin:encounters:recruit", phasesUnit,
                         "battle_recruit_side_one_member", std::move(recruitEdits));

            addTransform(
                composer, "builtin:encounters:persuade", phasesUnit,
                "battle_roll_persuasion_outcome",
                {{"    u8 hp_target, chance;", "    u8 hp_target, chance;\n    int result;"},
                 {"        /* A missing leader",
                  "        result = lc_custom_persuade(actor, index, leader);\n"
                  "        if (result >= 0) return lc_talk_result(result);\n"
                  "        /* A missing leader"},
                 {"return 0;", "return lc_talk_result(0);", true}});
            addTransform(
                composer, "builtin:encounters:retreat", phasesUnit,
                "battle_actor_can_trigger_persuasion",
                {{"    u8 threshold;", "    u8 threshold;\n    int result;"},
                 {"    lookup_class_values(actor->primary_class_id.bytes.low, 0, &threshold, 0);",
                  "    result = lc_custom_retreat(actor);\n"
                  "    if (result >= 0) return result;\n"
                  "    lookup_class_values(actor->primary_class_id.bytes.low, 0, &threshold, 0);"}});
            addTransform(
                composer, "builtin:encounters:menu_iterator", phasesUnit, "func_002159D0",
                {{"cmd_offset = (s32)battle_command_next_offset((u32)cmd_offset))",
                  "cmd_offset = (s32)lc_menu_iterator((u32)cmd_offset))"}});
            addTransform(
                composer, "builtin:encounters:action_budget", phasesUnit, "func_00215CF0",
                {{"                    g_battle_scene_context->field_01B0--;\n"
                  "                    if ((f64)g_battle_scene_context->field_01AC == D_801E66A8) {\n"
                  "                        g_battle_scene_context->field_01AC = 0.0f;\n"
                  "                    }",
                  "                    lc_action_budget(g_battle_scene_context, 1);"},
                 {"                    g_battle_scene_context->field_01B0 -= 2;\n"
                  "                    if ((f64)g_battle_scene_context->field_01AC == D_801E66B0) {\n"
                  "                        g_battle_scene_context->field_01AC = 0.0f;\n"
                  "                    }",
                  "                    lc_action_budget(g_battle_scene_context, 2);"},
                 {"                g_battle_scene_context->field_01B0--;\n"
                  "                if ((f64)g_battle_scene_context->field_01AC == D_801E66B8) {\n"
                  "                    g_battle_scene_context->field_01AC = 0.0f;\n"
                  "                }",
                  "                lc_action_budget(g_battle_scene_context, 1);"}});
        }

        // 7e. 00213b10/battle_update_persuasion_sequence.c: calls lc_talk_target (same scope!)
        {
            const QString talkSeqUnit = "src/battle/battle_update_persuasion_sequence.c";
            QByteArray decls = "extern void *lc_talk_target(void);\n";
            if (options.expandedArmies) {
                decls += "extern s32 lc_capacity_persuasion(void);\n";
                decls += "extern void *lc_capacity_talk_target(void);\n";
            }
            addTransform(composer, "builtin:encounters:talk_seq_decls", talkSeqUnit, {},
                         {{"extern s32 battle_roll_persuasion_outcome(void);",
                           "extern s32 battle_roll_persuasion_outcome(void);\n" + decls}});
            QVector<ShiftableAnchoredEdit> talkEdits;
            if (options.expandedArmies) {
                talkEdits.append(ShiftableAnchoredEdit{"battle_roll_persuasion_outcome()", "lc_capacity_persuasion()"});
            }
            if (bugfix211) {
                if (options.expandedArmies) {
                    talkEdits.append(ShiftableAnchoredEdit{
                        "persuasion_actor = (BattleRosterRecord *)battle_roster_find_first_side_one();",
                        "persuasion_actor = (BattleRosterRecord *)lc_capacity_talk_target();"});
                }
                talkEdits.append(ShiftableAnchoredEdit{
                    "    switch (g_battle_scene_context->phase_timer) {",
                    "    { BattleRosterRecord *lc_t = (BattleRosterRecord *)lc_talk_target();\n"
                    "      if (lc_t && lc_t != (BattleRosterRecord *)battle_roster_find_first_side_one()) persuasion_actor = lc_t; }\n"
                    "    switch (g_battle_scene_context->phase_timer) {"});
            } else if (options.expandedArmies) {
                talkEdits.append(ShiftableAnchoredEdit{
                    "(BattleRosterRecord *)battle_roster_find_first_side_one()",
                    "({ BattleRosterRecord *lc_t = (BattleRosterRecord *)lc_talk_target(); (lc_t && lc_t != (BattleRosterRecord *)battle_roster_find_first_side_one()) ? lc_t : (BattleRosterRecord *)lc_capacity_talk_target(); })",
                    true});
            } else {
                talkEdits.append(ShiftableAnchoredEdit{
                    "(BattleRosterRecord *)battle_roster_find_first_side_one()",
                    "(BattleRosterRecord *)lc_talk_target()", true});
            }
            addTransform(composer, "builtin:encounters:talk_seq", talkSeqUnit,
                         "battle_update_persuasion_sequence", std::move(talkEdits));
        }

        // 7f. 00213b10/battle_command_playback.c: inline lc_round_mode
        {
            const QString playbackUnit = "src/battle/battle_command_playback.c";
            QByteArray helper = customStateTypeDecls() +
                "static int lc_round_mode(void)\n"
                "{\n"
                "    int mode = battle_get_session_flags();\n"
                "    if (mode) return mode;\n"
                "    if (!lc_custom_state.active) return 0;\n"
                "    if (!(g_battle_clash_descriptor.flags & 0x40)) {\n"
                "        lc_custom_state.pending = 0; lc_custom_state.active = 0;\n"
                "        lc_custom_state.persuaded = 0; lc_custom_state.talk_record = 0;\n"
                "        return 0;\n"
                "    }\n"
                "    return 1;\n"
                "}\n";
            addTransform(
                composer, "builtin:encounters:playback_custom_proto", playbackUnit, {},
                {{"extern int battle_get_clash_flag_08(void), battle_get_session_flags(void), func_0020BFE4(void);",
                  "extern int battle_get_clash_flag_08(void), battle_get_session_flags(void), func_0020BFE4(void);\n" +
                      helper}});
            addTransform(
                composer, "builtin:encounters:playback_round", playbackUnit, "func_0021EBBC",
                {{"if ((battle_get_clash_flag_08() != 0 || battle_get_session_flags() != 0)",
                  "if ((battle_get_clash_flag_08() != 0 || lc_round_mode() != 0)"}});
        }
    }

    // -------------------------------------------------------------------------
    // 8. Shops (all 5 TUs in slab:scenario-loader-001977e0 -> unconditional Wave A)
    // -------------------------------------------------------------------------
    if (options.relocateShops) {
        const int shopCount = options.shopCount > 0 ? options.shopCount : 36;
        // 8a. shop_build_stronghold_stock.c (func_0019BE40)
        {
            const QString stockUnit = "src/lib/shop_build_stronghold_stock.c";
            addTransform(
                composer, "builtin:shops:stock_decls", stockUnit, {},
                {{"extern void *resource_alloc(u32 size);",
                  "extern void *resource_alloc(u32 size);\n"
                  "typedef struct { u16 items[88]; } LcShopStock;\n"
                  "extern const LcShopStock lc_shop_rows[];\n"
                  "extern void func_0002de50(u32, void *, u32);"}});
            addBodyReplace(
                composer, "builtin:shops:stock_body", stockUnit, "func_0019BE40",
                QString("{\n"
                        "    u8 *sites, *strongholds;\n"
                        "    u16 stronghold;\n"
                        "    u32 shop;\n"
                        "    u16 *temporary_list = resource_alloc(0x200);\n"
                        "    D_80219F20 = temporary_list;\n"
                        "    if (!temporary_list) return;\n"
                        "    bzero(temporary_list, 0x200);\n"
                        "    sites = boot_command_stream_dispatch(0x021AF9F8, 2, -3,\n"
                        "                                         D_801E7E10[D_8018F481].site_descriptor);\n"
                        "    strongholds = boot_command_stream_dispatch(0x021AF9F8, 2, -3, 0);\n"
                        "    ++sites;\n"
                        "    stronghold = (u16)(((u16)sites[4 * site_index] << 8) + sites[4 * site_index + 1] - 1);\n"
                        "    shop = strongholds[28 * stronghold + 27];\n"
                        "    if (shop >= %1U)\n"
                        "        shop = 0;\n"
                        "    func_0002de50((u32)&lc_shop_rows[shop], D_80219F20, sizeof(LcShopStock));\n"
                        "    boot_command_stream_resource_node_dispatch(0x021AF9F8, 2, -17);\n"
                        "}\n")
                    .arg(shopCount)
                    .toLatin1());
        }
        // 8b. shop_update_purchase_menu.c (inline lc_shop_can_buy + u16 consumables[30])
        {
            const QString shopMenuUnit = "src/lib/shop_update_purchase_menu.c";
            addTransform(
                composer, "builtin:shops:purchase_menu_decls", shopMenuUnit, {},
                {{"    u32 consumables[15];",
                  "    u16 consumables[30];"},
                 {"extern u32 D_8021A0D8[15];",
                  "extern u16 D_8021A0D8[30];\n"
                  "static unsigned int lc_shop_can_buy(unsigned int pressed, unsigned int category)\n"
                  "{\n"
                  "    const ShopCategoryRow *row;\n"
                  "    if (!pressed || !D_80219F00.category_rows || category >= 7U) return 0;\n"
                  "    row = &D_80219F00.category_rows[category];\n"
                  "    return row->last_index >= 0 && row->first_index >= 0 && row->first_index <= row->last_index;\n"
                  "}"}});
            addTransform(
                composer, "builtin:shops:purchase_menu_body", shopMenuUnit, "func_001977E0",
                {{"        u32 *consumable_base = D_8021A0D8;",
                  "        u16 *consumable_base = D_8021A0D8;"},
                 {"        u32 *consumable_cursor;",
                  "        u16 *consumable_cursor;"},
                 {"        if (D_8021A0D8[0] != 0) {",
                  "        /* Keep the final consumable category even when empty. */\n        {"},
                 {"        if (input_mask & input_words[0]) {",
                  "        if (lc_shop_can_buy(input_mask & input_words[0], category)) {"}});
        }
        // 8c. shop_draw_stock_list.c
        {
            const QString shopStockUnit = "src/lib/shop_draw_stock_list.c";
            addTransform(
                composer, "builtin:shops:stock_list_decls", shopStockUnit, {},
                {{"extern u32 D_8021A0D8[], D_8021A010[];",
                  "extern u16 D_8021A0D8[];\nextern u32 D_8021A010[];"}});
            addTransform(
                composer, "builtin:shops:stock_list_body", shopStockUnit, "func_001989C4",
                {{"        u32 *equipment_items, *consumable_items;",
                  "        u16 *equipment_items;\n        u32 *consumable_items;"}});
        }
        // 8d. shop_draw_item_and_equipment_details.c
        {
            const QString shopDetailsUnit = "src/lib/shop_draw_item_and_equipment_details.c";
            addTransform(
                composer, "builtin:shops:details_decls", shopDetailsUnit, {},
                {{"extern u32 D_8021A0D8[], D_8021A010[];",
                  "extern u16 D_8021A0D8[];\nextern u32 D_8021A010[];"}});
        }
        // 8e. shop_draw_purchase_totals.c
        {
            const QString shopTotalsUnit = "src/lib/shop_draw_purchase_totals.c";
            addTransform(
                composer, "builtin:shops:purchase_totals_decls", shopTotalsUnit, {},
                {{"extern u32 D_8021A0D8[], D_8021A010[];",
                  "extern u16 D_8021A0D8[];\nextern u32 D_8021A010[];"}});
        }
    }

    // -------------------------------------------------------------------------
    // 9. Item Icons (all 8 TUs across 7 scopes -> unconditional Wave A)
    // -------------------------------------------------------------------------
    if (options.relocateIcons) {
        struct IconTu {
            const char *unit;
            const char *incAnchor;
            bool hasEq;
            bool hasCon;
        };
        static constexpr IconTu iconTus[] = {
            {"src/ui/dma_00087200/army_org_menu_controller.c", "#include \"common/bcopy.h\"", true, true},
            {"src/overlays/descriptor_07/stage_map_timed_indicator_and_item_panel.c", "#include \"common/bcopy.h\"", true, false},
            {"src/lib/stage_map_initialize_and_resume.c", "#include \"game/ovl09_draw.h\"", false, true},
            {"src/lib/shop_load_icons_and_class_sprite.c", "#include \"common/bcopy.h\"", true, false},
            {"src/overlays/scenario/loader_001a9290/scenario_item_use_and_map_rewards.c", "#include \"common/bcopy.h\"", false, true},
            {"src/overlays/scenario/loader_001b2670/scenario_end_results_and_transformations.c", "#include \"common/bcopy.h\"", true, false},
            {"src/battle/loader_00213b10/battle_phases_menu_and_recruitment.c", "#include \"common/bcopy.h\"", false, true},
            {"src/lib/loader_0029a4c0/cutscene_opening_choices_and_equipment.c", "#include \"common/bcopy.h\"", true, true},
        };
        for (const auto &tu : iconTus) {
            const QString unit = QString::fromLatin1(tu.unit);
            if (options.expandedClasses && unit.endsWith("army_org_menu_controller.c"))
                continue;
            QByteArray decls;
            if (tu.hasEq)
                decls += "extern unsigned char lc_equipment_icon_key[];\n";
            if (tu.hasCon)
                decls += "extern unsigned char lc_consumable_icon_key[];\n";
            QVector<ShiftableAnchoredEdit> edits;
            edits.push_back(ShiftableAnchoredEdit{QByteArray(tu.incAnchor), decls + QByteArray(tu.incAnchor)});
            if (tu.hasEq) {
                if (unit.endsWith("army_org_menu_controller.c"))
                    edits.push_back(ShiftableAnchoredEdit{"0x01DEE82CU", "(u32)lc_equipment_icon_key"});
                else if (unit.endsWith("cutscene_opening_choices_and_equipment.c")) {
                    edits.push_back(ShiftableAnchoredEdit{"0x01DEE82C", "(u32)lc_equipment_icon_key", true});
                    edits.push_back(ShiftableAnchoredEdit{"0x1DEE82C", "(u32)lc_equipment_icon_key", true});
                } else if (unit.endsWith("scenario_end_results_and_transformations.c"))
                    edits.push_back(ShiftableAnchoredEdit{"0x1DEE82C", "(u32)lc_equipment_icon_key"});
                else
                    edits.push_back(ShiftableAnchoredEdit{"0x01DEE82C", "(u32)lc_equipment_icon_key"});
            }
            if (tu.hasCon) {
                if (unit.endsWith("army_org_menu_controller.c"))
                    edits.push_back(ShiftableAnchoredEdit{"0x01DF7BF8U", "(u32)lc_consumable_icon_key"});
                else if (unit.endsWith("cutscene_opening_choices_and_equipment.c")) {
                    edits.push_back(ShiftableAnchoredEdit{"0x01DF7BF8", "(u32)lc_consumable_icon_key", true});
                    edits.push_back(ShiftableAnchoredEdit{"0x1DF7BF8", "(u32)lc_consumable_icon_key", true});
                } else if (unit.endsWith("stage_map_initialize_and_resume.c"))
                    edits.push_back(ShiftableAnchoredEdit{"0x01DF7BF8", "(u32)lc_consumable_icon_key"});
                else
                    edits.push_back(ShiftableAnchoredEdit{"0x1DF7BF8", "(u32)lc_consumable_icon_key"});
            }
            addTransform(composer, "builtin:icons:" + unit, unit, {}, std::move(edits));
        }
    }
}

} // namespace lordly
