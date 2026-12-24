#include "app/attack_controls.h"
#include "app/attack_editor.h"
#include "app/attack_targeting_presenter.h"
#include "app/bugfix_note.h"
#include <QCheckBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QVBoxLayout>
namespace lordly {
using namespace attack_controls;
namespace {
QString nativeSideName(const Attack &a) {
    if (!u8(a.data, 2))
        return "No targets";
    if (u8(a.data, 0) > 5)
        return QString("Unknown target side (execution ID %1)").arg(u8(a.data, 0));
    // Native target builder 00238D94 uses 0020C364's spell-index predicate,
    // not D3. Changing a spell's main effect alone does not change its side.
    const int index = EffectPlayer::retailEffect(a.animation);
    return u8(a.data, 0) >= 2 && ((index >= 32 && index <= 35) || index == 103)
               ? "Allies (including user)"
               : "Opponents";
}
QString nativePatternName(int pattern) {
    switch (pattern) {
    case 0:
        return "No targets";
    case 1:
    case 8:
        return "One target";
    case 2:
    case 3:
    case 4:
    case 7:
        return "Cross through target";
    case 5:
    case 6:
    case 11:
        return "3 × 3 area around target";
    case 9:
    case 10:
        return "Six strikes (game-selected targets)";
    case 12:
        return "User's opposing column (eligible targets)";
    case 14:
        return "One opponent";
    default:
        return QString("Unknown pattern ID %1").arg(pattern);
    }
}
QString nativePatternDetail(int pattern) {
    switch (pattern) {
    case 0:
        return "This entry has no direct targets.";
    case 1:
    case 8:
    case 14:
        return "The game chooses one eligible target.";
    case 2:
    case 3:
    case 4:
    case 7:
        return "Affects the chosen position and its four adjacent positions. "
               "The original calculation gives the outer positions reduced amounts.";
    case 5:
    case 6:
        return "Affects the chosen position and its eight surrounding positions. "
               "The original calculation gives the outer positions reduced amounts.";
    case 11:
        return "Affects the chosen position and its eight surrounding positions, "
               "using the same calculation rule at each position.";
    case 9:
    case 10:
        return "Selects six strikes from eligible targets around the chosen position. "
               "The same unit can be hit more than once. The diagram shows the possible area, "
               "not six fixed targets.";
    case 12:
        return "Selects eligible opponents in the user's column. The diagram assumes the user "
               "is in the center column; the game's eligibility checks still apply.";
    default:
        return QString("Pattern ID %1 is preserved; its area is not identified.").arg(pattern);
    }
}
QPair<QString, QString> nativeStatusRule(const Attack &a) {
    const int kind = u8(a.data, 6), effect = u8(a.data, 7), activation = u8(a.data, 9);
    if (kind == 12)
        return {"From equipped weapon",
                "Uses the equipped weapon's on-hit effect and activation rule. "
                "An additional effect selected here is separate from the weapon's effect."};
    if (kind == 0 || kind == 255 || kind == 11)
        return {"None", "No additional status effect is built into this attack. "
                        "Weapon on-hit effects remain separate."};
    if (kind != 8)
        return {QString("Unknown secondary rule ID %1").arg(kind),
                "This unidentified rule is preserved. Raw field IDs are available in Advanced."};
    const auto name =
        effect == 7
            ? QString("Banish eligible undead")
            : AttackData::statuses().value(effect, QString("Unknown effect ID %1").arg(effect));
    QString condition;
    switch (activation) {
    case 2:
        condition = "After each target attempt; no extra chance roll.";
        break;
    case 4:
        condition = "After a successful hit; chance is half the calculated hit chance, "
                    "rounded down (80% hit chance → 40% effect chance).";
        break;
    case 5:
        condition = "After a successful hit; no extra chance roll (100% of eligible hits).";
        break;
    case 6:
        condition = "After a successful hit whose calculated amount is at least the target's "
                    "remaining HP; no extra chance roll.";
        break;
    case 11:
        condition = "After a successful hit; chance is one quarter of the calculated hit chance, "
                    "rounded down (80% hit chance → 20% effect chance).";
        break;
    default:
        condition = QString("Unknown activation rule ID %1 (preserved).").arg(activation);
        break;
    }
    return {name, condition + " Target eligibility and immunity still apply."};
}
QPair<QString, QString> nativeAfterRule(const Attack &a) {
    const int kind = u8(a.data, 6), effect = u8(a.data, 7), calculation = u8(a.data, 8);
    if (kind == 0 || kind == 255 || kind == 8 || kind == 12)
        return {"None", "This attack has no built-in drain or recoil."};
    if (kind != 11)
        return {QString("Unknown secondary rule ID %1").arg(kind),
                "The original rule is preserved."};
    const auto name = effect == 1   ? QString("Damage the attacker (recoil)")
                      : effect == 2 ? QString("Heal the attacker (drain)")
                                    : QString("Unknown after-effect ID %1").arg(effect);
    const auto amount =
        calculation == 6
            ? QString("Last target's calculated amount, including any failed-hit reduction; "
                      "not total HP lost or damage capped to remaining HP")
        : calculation == 5
            ? QString("Attacker's alternate physical power / 6")
            : AttackData::calculations().value(
                  calculation, QString("Unknown calculation ID %1").arg(calculation));
    return {name, amount + ". Applied once after the target loop. " +
                      (effect == 2   ? "Healing is capped by the attacker's missing HP."
                       : effect == 1 ? "Recoil can defeat the attacker."
                                     : "")};
}

} // namespace
void AttackEditor::buildRules(QVBoxLayout *right) {
    auto behavior = new QGroupBox("What this attack does");
    effectPanel_ = behavior;
    auto behaviorLayout = new QVBoxLayout(behavior);
    auto basic = new QFormLayout;
    type_ = choices(AttackData::executionFamilies(), "attackType");
    auto elements = AttackData::elements();
    elements.remove(8);
    elements.remove(255);
    element_ = choices(elements, "attackElement");
    effect_ = choices(AttackData::effects(), "attackEffect");
    basic->addRow("Attack type", type_);
    basic->addRow("Element", element_);
    basic->addRow("Main effect", effect_);
    behaviorLayout->addLayout(basic);
    typeHelp_ = note({}, behaviorLayout);
    typeHelp_->setObjectName("attackTypeHelp");
    elementHelp_ = note({}, behaviorLayout);
    amountPanel_ = new QWidget;
    auto amountLayout = new QFormLayout(amountPanel_);
    amountLayout->setContentsMargins(0, 0, 0, 0);
    scaling_ = choices(AttackData::scalings(), "attackScaling");
    auto calculations = AttackData::calculations();
    calculations.remove(6); // Supplied amount belongs to native secondary rules.
    calculation_ = choices(calculations, "attackCalculation");
    power_ = number("attackPower", 0, 1000, 100);
    power_->setSuffix(" %");
    amountLayout->addRow("Stat scaling", scaling_);
    amountLayout->addRow("Calculation", calculation_);
    amountLayout->addRow("Incoming power", power_);
    amountLayout->addRow(note("Stat scaling sets which attacker stats and target defense (PDef vs. "
                              "MDef) compute damage or healing, independently of attack type. "
                              "100% keeps incoming power unchanged; 200% doubles power before "
                              "defense and resistance. HP-based rules ignore power and scaling."));
    healingBugfixNote_ = new QLabel;
    healingBugfixNote_->setObjectName("attackHealingBugfixNote");
    healingBugfixNote_->setWordWrap(true);
    healingBugfixNote_->hide();
    amountLayout->addRow(healingBugfixNote_);
    behaviorLayout->addWidget(amountPanel_);
    right->addWidget(behavior);
    auto targeting = new QGroupBox("Who it affects");
    auto targetLayout = new QVBoxLayout(targeting);
    auto targetForm = new QFormLayout;
    side_ = choices({{0, "Original target side"},
                     {1, "Opponents"},
                     {2, "Allies (including user)"},
                     {3, "User only"}},
                    "attackSide");
    pattern_ = choices({{0, "Original target pattern"},
                        {1, "One target"},
                        {2, "All occupied positions"},
                        {3, "Front row"},
                        {4, "Middle row"},
                        {5, "Rear row"},
                        {6, "Target's column"},
                        {7, "Target's row"},
                        {8, "Cross through target"},
                        {9, "User only"},
                        {10, "3 × 3 area around target"},
                        {11, "Repeated strikes near target (Pedra)"},
                        {12, "Custom positions…"}},
                       "attackPattern");
    targetForm->addRow("Target side", side_);
    targetForm->addRow("Pattern", pattern_);
    strikePanel_ = new QWidget;
    auto strikeForm = new QFormLayout(strikePanel_);
    strikeForm->setContentsMargins(0, 0, 0, 0);
    strikeCount_ = number("attackStrikeCount", 1, AttackData::maximumStrikes, 6);
    strikeForm->addRow("Number of strikes", strikeCount_);
    targetForm->addRow(strikePanel_);
    auto targetingRow = new QHBoxLayout;
    targetingRow->addLayout(targetForm, 1);
    targetLayout->addLayout(targetingRow);
    auto grid = new QGridLayout;
    for (int row = 0; row < 3; ++row) {
        grid->addWidget(new QLabel(QStringList{"Front", "Middle", "Rear"}[row]), row, 0);
        for (int col = 0; col < 3; ++col) {
            auto cell = new QCheckBox;
            cell->setObjectName(QString("attackCell%1").arg(row * 3 + col));
            cell->setText(QString::number(col + 1));
            cell->setMinimumSize(64, 34);
            grid->addWidget(cell, row, col + 1);
            cells_ << cell;
            connect(cell, &QCheckBox::clicked, this, [this] {
                int mask = 0;
                for (int i = 0; i < cells_.size(); ++i)
                    if (cells_[i]->isChecked())
                        mask |= 1 << i;
                if (!mask) {
                    showAttack();
                    return;
                }
                edit("Change target positions", [mask](Attack &a) {
                    a.targetPattern = 12;
                    a.targetMask = mask;
                });
            });
        }
    }
    targetingRow->addSpacing(16);
    targetingRow->addLayout(grid);
    targetHelp_ = note({}, targetLayout);
    targetHelp_->setObjectName("attackTargetHelp");
    playbackMode_ = choices(
        {{0, "Strike each target separately"}, {1, "One strike · hit all targets together"}},
        "attackPlaybackMode");
    auto playbackForm = new QFormLayout;
    playbackForm->addRow("Attack playback", playbackMode_);
    targetLayout->addLayout(playbackForm);
    playback_ = note({}, targetLayout);
    playback_->setObjectName("attackPlayback");
    right->addWidget(targeting);
    auto secondary = new QGroupBox("Additional status effect");
    auto secondaryLayout = new QVBoxLayout(secondary);
    auto statusForm = new QFormLayout;
    auto statuses = AttackData::statuses();
    statuses[-1] = "Original additional effect";
    status_ = choices(statuses, "attackStatus");
    statusForm->addRow("Effect", status_);
    secondaryLayout->addLayout(statusForm);
    conditionPanel_ = new QWidget;
    auto conditionLayout = new QFormLayout(conditionPanel_);
    conditionLayout->setContentsMargins(0, 0, 0, 0);
    condition_ = choices({{0, "After each target attempt"},
                          {1, "After a successful hit"},
                          {2, "On a successful killing blow"}},
                         "attackCondition");
    chance_ = number("attackChance", 0, 100, 100);
    chance_->setSuffix(" %");
    conditionLayout->addRow("Apply when", condition_);
    conditionLayout->addRow("Chance per eligible target", chance_);
    secondaryLayout->addWidget(conditionPanel_);
    nativeStatus_ = note({}, secondaryLayout);
    nativeStatus_->setObjectName("attackNativeStatus");
    right->addWidget(secondary);
    auto aftermath = new QGroupBox("Drain and recoil");
    auto afterLayout = new QVBoxLayout(aftermath);
    auto afterForm = new QFormLayout;
    after_ = choices({{-1, "Original drain / recoil"},
                      {0, "None"},
                      {1, "Heal the attacker (drain)"},
                      {2, "Damage the attacker (recoil)"}},
                     "attackAfter");
    afterForm->addRow("After the attack", after_);
    afterLayout->addLayout(afterForm);
    afterPanel_ = new QWidget;
    auto basisLayout = new QFormLayout(afterPanel_);
    basisLayout->setContentsMargins(0, 0, 0, 0);
    basis_ = choices({{0, "Total HP lost by all main-effect targets"},
                      {1, "Last target's calculated amount"},
                      {2, "Attacker HP before this attack"},
                      {3, "Attacker maximum HP"}},
                     "attackAfterBasis");
    afterPercent_ = number("attackAfterPercent", 0, 1000, 100);
    afterPercent_->setSuffix(" %");
    basisLayout->addRow("Amount based on", basis_);
    basisLayout->addRow("Share of that amount", afterPercent_);
    afterLayout->addWidget(afterPanel_);
    nativeAfter_ = note({}, afterLayout);
    nativeAfter_->setObjectName("attackNativeAfter");
    right->addWidget(aftermath);
    const auto field = [this](QComboBox *box, int offset, const QString &title) {
        connect(box, &QComboBox::activated, this, [this, box, offset, title] {
            int n = box->currentData().toInt();
            edit(title, [=](Attack &a) {
                put8(a.data, offset, n);
                if (offset == 3) {
                    put8(a.data, 5, n == 2 ? 9 : 1);
                    if (n && !u8(a.data, 2))
                        put8(a.data, 2, 1);
                }
            });
        });
    };
    connect(type_, &QComboBox::activated, this, [this] {
        const int family = type_->currentData().toInt();
        edit("Change attack type", [family](Attack &a) { AttackData::setExecutionFamily(a, family); });
    });
    field(element_, 1, "Change attack element");
    field(effect_, 3, "Change attack effect");
    field(calculation_, 4, "Change attack calculation");
    connect(playbackMode_, &QComboBox::activated, this, [this] {
        const int mode = playbackMode_->currentData().toInt();
        edit("Change attack playback", [mode](Attack &a) { a.playback = mode; });
    });
    connect(side_, &QComboBox::activated, this, [this] {
        const int n = side_->currentData().toInt();
        edit("Change target side", [=](Attack &a) {
            a.targetSide = n;
            if (n && !a.targetPattern)
                a.targetPattern = 1;
        });
    });
    connect(pattern_, &QComboBox::activated, this, [this] {
        const int n = pattern_->currentData().toInt();
        edit("Change target pattern", [=](Attack &a) {
            // Self is implied by pattern 9. Do not persist that implication as
            // a side override; clear the old UI's redundant override on exit.
            if (a.targetPattern == 9 && a.targetSide == 3 && n != 9)
                a.targetSide = 0;
            a.targetPattern = n;
            if (n == 12 && !a.targetMask)
                a.targetMask = 16;
        });
    });
    connect(strikeCount_, &QSpinBox::editingFinished, this, [this] {
        if (refreshing_ || selected() < 1)
            return;
        const int count = strikeCount_->value();
        const auto &attack = project_->attacks()->entry(selected());
        if (count == (attack.targetPattern == 0 ? 6 : attack.strikeCount))
            return;
        edit("Change number of strikes", [count](Attack &a) {
            a.targetPattern = 11;
            a.strikeCount = count;
        });
    });
    const auto choice = [this](QComboBox *box, int Attack::*member, const QString &title) {
        connect(box, &QComboBox::activated, this, [this, box, member, title] {
            const int n = box->currentData().toInt();
            edit(title, [=](Attack &a) { a.*member = n; });
        });
    };
    connect(status_, &QComboBox::activated, this, [this] {
        const int value = status_->currentData().toInt();
        edit("Change additional effect", [=](Attack &a) {
            const int prevStatus = a.status;
            if (prevStatus == 7 && value != 7)
                a.condition = 1;
            a.status = value;
            if (value == 7) {
                a.condition = 2;
            } else if (value == 11 && u8(a.data, 3) == 2) {
                // Healing attacks roll caster accuracy vs. ally evasion for On-hit effects,
                // which can let agile Poisoned allies dodge the cure.
                a.condition = 0;
            }
            if (prevStatus < 0 && value > 0 && value != 11 && a.chance == 100 &&
                u8(a.data, 6) == 8) {
                const int activation = u8(a.data, 9);
                if (activation == 4)
                    a.chance = 50;
                else if (activation == 11)
                    a.chance = 25;
            }
        });
    });
    choice(scaling_, &Attack::scaling, "Change stat scaling");
    choice(condition_, &Attack::condition, "Change effect condition");
    choice(after_, &Attack::afterEffect, "Change drain / recoil");
    choice(basis_, &Attack::afterBasis, "Change after-effect basis");
    const auto scalar = [this](QSpinBox *box, int Attack::*member, const QString &title) {
        connect(box, &QSpinBox::editingFinished, this, [this, box, member, title] {
            const int n = box->value();
            edit(title, [=](Attack &a) { a.*member = n; });
        });
    };
    scalar(power_, &Attack::powerPercent, "Change incoming power");
    scalar(chance_, &Attack::chance, "Change status chance");
    scalar(afterPercent_, &Attack::afterPercent, "Change after-effect amount");
}
void AttackEditor::showRules(const Attack &a) {
    const bool templ = AttackData::isTemplate(a.behavior);
    effectPanel_->setEnabled(!templ);
    const int d0 = u8(a.data, 0);
    choose(type_, d0);
    typeHelp_->setText(
        templ ? "Resolved spells determine the attack type and delivery behavior."
        : d0 == 0
            ? "Melee physical: approaches the target, prioritizes front-row foes, gets +5% Front / "
              "-5% Back row bonus, and can miss or land 2x critical hits."
        : d0 == 1
            ? "Ranged physical: fires a projectile at any row (ignoring front-row block), gets "
              "+5% Back / -5% Front row bonus, and can miss or land 2x critical hits."
        : d0 == 3
            ? "Magic spell: ranged banner and spell effect, gets +5% Back / -5% Front row bonus. "
              "Switching from Physical assigns a default visual effect that you can change under "
              "Visual effect & sound."
        : d0 == 4
            ? "Special ability (ranged): plays its attack banner and effect without stepping "
              "forward, gets +5% Back / -5% Front row bonus, and defaults to DEX + VIT vs. PDef."
        : d0 == 5
            ? "Special ability (front-step): steps forward before playing its effect, gets "
              "+5% Front / -5% Back row bonus, and defaults to DEX + VIT vs. PDef."
            : QString("Custom execution family ID %1 (preserved).").arg(d0));
    const QString defaultScaling =
        d0 == 3 ? "Default (Magic · INT vs. MDef)"
        : (d0 == 4 || d0 == 5) ? "Default (Special · DEX + VIT vs. PDef)"
                               : "Default (Physical · STR + weapon vs. PDef)";
    scaling_->setItemText(scaling_->findData(0), defaultScaling);
    choose(scaling_, a.scaling);
    if (u8(a.data, 1) != 8 && element_->findData(8) >= 0)
        element_->removeItem(element_->findData(8));
    if (u8(a.data, 1) == 8 && element_->findData(8) < 0)
        element_->addItem("Resolved by spell template", 8);
    choose(element_, u8(a.data, 1) == 255 ? 15 : u8(a.data, 1));
    choose(effect_, u8(a.data, 3));
    choose(calculation_, u8(a.data, 4));
    power_->setValue(a.powerPercent);
    const int rule = u8(a.data, 4);
    const bool usesPower = rule != 3 && rule != 4 && rule != 6 && rule != 9;
    power_->setEnabled(usesPower);
    scaling_->setEnabled(usesPower);
    const int effect = u8(a.data, 3);
    amountPanel_->setVisible(effect == 1 || effect == 2);
    if (healingBugfixNote_) {
        QStringList notes;
        const bool avail = bugfixAvailable(project_);
        if (avail) {
            if (effect == 2) {
                const bool fix31 = bugfixOn(project_, "fix_healing_defense_and_luck_subtraction");
                notes << (fix31
                              ? QString("%1 active: Healing spells no longer subtract target MDef or Luck from the heal amount.")
                                    .arg(bugfixLink("fix_healing_defense_and_luck_subtraction", "Bugfix 3.1"))
                              : QString("Vanilla note: Healing spells mistakenly subtract target defense and Luck from healing. Enable Bugfix 3.1 in %1 to fix.")
                                    .arg(bugfixLink("fix_healing_defense_and_luck_subtraction")));
            }
            const int elem = u8(a.data, 1);
            if (elem >= 9 && elem <= 14) {
                const bool fix24 = bugfixOn(project_, "combined_magic_power_sort_and_pair_reduction");
                notes << (fix24
                              ? QString("%1 active: 3-caster unity magic power sort and pair reduction work cleanly.")
                                    .arg(bugfixLink("combined_magic_power_sort_and_pair_reduction", "Bugfix 2.4"))
                              : QString("Vanilla note: 3-caster combined magic has power-sort and pair-reduction bugs unless %1 is enabled.")
                                    .arg(bugfixLink("combined_magic_power_sort_and_pair_reduction", "Bugfix 2.4")));
            }
            const int secKind = u8(a.data, 6), secEff = u8(a.data, 7);
            if (effect == 3 || (secKind == 8 && secEff == 1) || a.status == 1) {
                const bool fix26 = bugfixOn(project_, "combined_poison_stat_penalty");
                notes << (fix26
                              ? QString("%1 active: combined poison spells immediately apply the -10% stat penalty.")
                                    .arg(bugfixLink("combined_poison_stat_penalty", "Bugfix 2.6"))
                              : QString("Vanilla note: combined poison spells skip the immediate -10% stat penalty unless %1 is enabled.")
                                    .arg(bugfixLink("combined_poison_stat_penalty", "Bugfix 2.6")));
            }
            if (secKind == 12) {
                const bool fix27 = bugfixOn(project_, "status_weapon_poison_overwrite_refresh");
                notes << (fix27
                              ? QString("%1 active: status weapons overwriting Poison refresh stats cleanly.")
                                    .arg(bugfixLink("status_weapon_poison_overwrite_refresh", "Bugfix 2.7"))
                              : QString("Vanilla note: status weapons overwriting Poison leave stale stat penalties unless %1 is enabled.")
                                    .arg(bugfixLink("status_weapon_poison_overwrite_refresh", "Bugfix 2.7")));
            }
            const int pat = a.targetPattern ? a.targetPattern : retailTargetPattern(project_->rom(), a);
            if (effect == 1 && (pat == 2 || pat == 3 || pat == 4 || pat == 7)) {
                const bool fix213 = bugfixOn(project_, "single_caster_splash_minimum_damage");
                notes << (fix213
                              ? QString("%1 active: single-caster 5-tile splash attacks enforce the minimum 1 HP damage floor.")
                                    .arg(bugfixLink("single_caster_splash_minimum_damage", "Bugfix 2.13"))
                              : QString("Vanilla note: single-caster 5-tile splash spells can deal 0 damage instead of 1 HP minimum unless %1 is enabled.")
                                    .arg(bugfixLink("single_caster_splash_minimum_damage", "Bugfix 2.13")));
            }
            if (effect == 1 && a.powerPercent >= 150) {
                const bool fix214 = bugfixOn(project_, "critical_hit_damage_cap_and_digit_clamp");
                notes << (fix214
                              ? QString("%1 active: high critical damage clamps safely to 9,999 with clean popup digits.")
                                    .arg(bugfixLink("critical_hit_damage_cap_and_digit_clamp", "Bugfix 2.14"))
                              : QString("Vanilla note: critical hits above 9,999 can corrupt popup digits unless %1 is enabled.")
                                    .arg(bugfixLink("critical_hit_damage_cap_and_digit_clamp", "Bugfix 2.14")));
            }
        }
        if (!notes.isEmpty()) {
            const bool allActive = std::all_of(notes.cbegin(), notes.cend(), [](const QString &s) {
                return s.contains("active:");
            });
            setBugfixNote(healingBugfixNote_, allActive, notes.join("<br>"), notes.join("<br>"));
            healingBugfixNote_->show();
        } else {
            healingBugfixNote_->clear();
            healingBugfixNote_->hide();
        }
    }
    elementHelp_->setText(
        u8(a.data, 1) == 15 || u8(a.data, 1) == 255
            ? (u8(a.data, 0) == 3
                   ? "Element comes from the first equipped spellbook; no matching book gives "
                     "Physical."
                   : "Element comes from the first equipped weapon; no weapon gives Physical.")
        : u8(a.data, 1) == 8
            ? "Existing template setting: resolves from a spellbook, weapon or the character's "
              "element. Select the resolved spell above to edit its element."
            : "Element changes resistance and elemental bonuses. It keeps the assigned animation "
              "and physical / magic calculation family.");
    const int element = u8(a.data, 1);
    if (element >= 9 && element <= 14) {
        const int reduced[] = {1, 2, 3, 4, 1, 2};
        elementHelp_->setText(QString("This combined element uses %1 resistance and bonuses. It "
                                      "keeps the assigned animation.")
                                  .arg(AttackData::elements().value(reduced[element - 9])));
    }
    const int originalPattern = retailTargetPattern(project_->rom(), a);
    const QString automaticSide = effect == 2 || effect == 5 || effect == 6 || effect == 11
                                      ? "Allies (including user)"
                                      : "Opponents";
    side_->setItemText(side_->findData(0), templ ? "From resolved spell"
                                           : a.targetPattern || a.targetSide
                                               ? automaticSide + " (from main effect)"
                                               : nativeSideName(a) + " (game rule)");
    pattern_->setItemText(pattern_->findData(0),
                          templ          ? "From resolved spell"
                          : a.targetSide ? "One target (chosen side)"
                                         : nativePatternName(originalPattern) + " (game rule)");
    choose(side_, a.targetPattern == 9 ? 3 : a.targetSide);
    choose(pattern_, a.targetPattern);
    side_->setEnabled(!templ && a.targetPattern != 9);
    pattern_->setEnabled(!templ);
    const bool retailStrikes = usesRetailSixStrikes(a, originalPattern);
    strikePanel_->setVisible(!templ && (retailStrikes || a.targetPattern == 11));
    strikeCount_->setValue(retailStrikes ? 6 : a.strikeCount);
    const int mask = AttackTargetingPresenter::mask(a, originalPattern);
    for (int i = 0; i < 9; ++i) {
        cells_[i]->setChecked(mask & (1 << i));
        cells_[i]->setEnabled(!templ && a.targetPattern == 12);
    }
    QString targetText =
        templ ? "Select a resolved spell above to see its targets and effects."
        : a.targetPattern == 0 && !a.targetSide
            ? nativePatternDetail(originalPattern) +
                  " The diagram assumes a center target. Selecting another pattern replaces this "
                  "game rule."
        : a.targetPattern == 10
            ? "Affects the target and adjacent positions, including diagonals. "
              "The area stops at the formation's edge. Each target uses the selected calculation."
        : a.targetPattern == 11
            ? QString(
                  "Selects %1 strikes from the target and adjacent positions, including diagonals. "
                  "The primary target is favored; the same unit can be hit more than once. "
                  "Empty positions are skipped. The diagram shows possible targets, not guaranteed "
                  "hits. "
                  "Spell and Pedra effects show each strike and apply its result at impact. "
                  "Supports 1 to %2 strikes; retail uses 6.")
                  .arg(a.strikeCount)
                  .arg(AttackData::maximumStrikes)
        : a.targetPattern == 12 ? "Checked positions are fixed in the chosen side's formation. "
                                  "Empty cells are skipped. Front is nearest the opposing squad."
                                : "Diagram uses a center target. Row, column and cross patterns "
                                  "follow the selected target. Empty positions are skipped.";
    bool redundantSplashOverride = false;
    if (!templ && a.targetPattern != 0 && (originalPattern >= 2 && originalPattern <= 7)) {
        const bool sameCross = (originalPattern == 2 || originalPattern == 3 ||
                                originalPattern == 4 || originalPattern == 7) &&
                               a.targetPattern == 8;
        const bool sameArea = (originalPattern == 5 || originalPattern == 6) &&
                              (a.targetPattern == 2 || a.targetPattern == 10);
        if (sameCross || sameArea) {
            redundantSplashOverride = true;
            targetText += "\nWarning: This attack already uses this area natively. Overriding "
                          "with a custom pattern removes the original center-vs-outer splash "
                          "falloff (all hit cells get full power; multi-caster power scaling is "
                          "preserved). Select 'Original target pattern' to keep native splash falloff.";
        } else {
            targetText += "\nNote: Custom target patterns apply uniform power to every hit cell "
                          "instead of the native pattern's center-vs-outer falloff (multi-caster "
                          "combined power scaling is preserved).";
        }
    }
    targetHelp_->setText(targetText);
    targetHelp_->setStyleSheet(redundantSplashOverride ? "color: #8c5300; font-weight: 600;"
                                                       : QString());
    const bool physical = !templ && u8(a.data, 0) < 2;
    playbackMode_->setEnabled(physical);
    playbackMode_->setItemText(0, physical                ? "Strike each target separately"
                                  : a.targetPattern == 11 ? "One effect impact per strike"
                                                          : "Shared spell sequence (game rule)");
    choose(playbackMode_, physical ? a.playback : 0);
    playback_->setText(
        templ ? "<b>Animation playback:</b> Uses the resolved spell's animation and targeting."
        : physical && a.playback == 1
            ? "<b>One strike, simultaneous targets.</b> Melee attacks strike the closest affected "
              "unit; "
              "ranged attacks use the first selected target. All selected units receive their own "
              "hit or miss reaction at the shared impact. "
              "Accuracy, damage and additional effects are calculated separately for each unit, "
              "using one attack count."
        : u8(a.data, 0) < 2 ? "<b>Animation playback: one strike per target.</b> The class attack "
                              "animation repeats for each "
                              "selected unit. A column of three occupied positions means three "
                              "strikes, using one attack count. "
                              "An added visual effect plays afterward over the target selection."
        : a.targetPattern == 11 ? "<b>Animation playback: one effect impact per strike.</b> "
                                  "Summons enter once, deliver the strikes, "
                                  "then leave. Other spell effects play once per strike. Each hit "
                                  "or miss resolves at its impact; "
                                  "this still uses one class attack count. Hits aimed at a unit "
                                  "already defeated by this attack are skipped."
                                : "<b>Animation playback: one sequence for the target "
                                  "selection.</b> The class animation is "
                                  "shared across the targets. The visual effect controls whether "
                                  "its artwork repeats over each "
                                  "unit or covers the squad; changing the target pattern does not "
                                  "duplicate the class animation.");
    const auto originalStatus = nativeStatusRule(a);
    status_->setItemText(status_->findData(-1),
                         templ ? "From resolved spell" : originalStatus.first + " (game rule)");
    choose(status_, a.status);
    choose(condition_, a.condition);
    condition_->setEnabled(a.status != 7);
    chance_->setValue(a.chance);
    conditionPanel_->setVisible(a.status > 0);
    status_->setEnabled(!templ);
    QString statusNoteText =
        templ           ? "The resolved spell supplies its additional effect and activation rule."
        : a.status == 7 ? "Permanently removes an eligible Zombie, Skeleton or Ghost after a "
                          "successful killing blow. "
                          "Works with any element. Chance is rolled for each killing blow; the "
                          "game's scripted-death and training rules remain."
        : a.status < 0
            ? originalStatus.second
            : "Weapon on-hit effects remain separate. Chance is rolled separately for each "
              "eligible target. Immunity and existing ailment "
              "restrictions still apply. Status strength and natural recovery use Rules and "
              "Balance → Status "
              "effects; effects without a recovery timer keep that behavior.";
    const bool healingOnHitWarn = !templ && effect == 2 && a.status > 0 && a.condition == 1;
    if (healingOnHitWarn) {
        statusNoteText +=
            "\nWarning: Healing attacks with 'After a successful hit' roll caster accuracy "
            "against ally evasion, so agile allies can dodge this effect. Switch Condition to "
            "'After each target attempt' for guaranteed curing or buffs.";
    }
    if (!templ && a.status > 0 && u8(a.data, 6) == 8) {
        const int activation = u8(a.data, 9);
        if (activation == 4 || activation == 11) {
            statusNoteText +=
                QString("\nNote: This replaces the attack's original %1 of hit chance roll with "
                        "a flat %2% chance.")
                    .arg(activation == 4 ? "50%" : "25%")
                    .arg(a.chance);
        }
    }
    nativeStatus_->setText(statusNoteText);
    nativeStatus_->setStyleSheet(healingOnHitWarn ? "color: #8c5300; font-weight: 600;"
                                                  : QString());
    const auto originalAfter = nativeAfterRule(a);
    after_->setItemText(after_->findData(-1),
                        templ ? "From resolved spell" : originalAfter.first + " (game rule)");
    choose(after_, a.afterEffect);
    choose(basis_, a.afterBasis);
    afterPercent_->setValue(a.afterPercent);
    afterPanel_->setVisible(a.afterEffect > 0);
    after_->setEnabled(!templ);
    nativeAfter_->setText(
        templ ? "The resolved spell supplies its drain or recoil rule."
        : a.afterEffect < 0
            ? originalAfter.second
            : "Applied once after all targets. Drain is capped by missing HP; recoil "
              "can defeat the attacker. Total HP lost counts the main effect only, "
              "before additional status effects.");
    if (a.afterEffect > 0)
        nativeAfter_->setText(nativeAfter_->text() +
                              " Combined spells use their first caster. Pedra items have no acting "
                              "character, so they do not apply drain or recoil.");
    advanced_->setText(QString("D0 execution family: %1 · D2 native target selector: %2 · D5 "
                               "condition ID: %3\nD6/D7/D8/D9 native secondary IDs: %4 / %5 / %6 / "
                               "%7\nD10: %8 · D11: %9 (unidentified, preserved)\nBehavior origin: "
                               "%10 · Animation origin: %11\nRaw D0 to D11: %12")
                           .arg(u8(a.data, 0))
                           .arg(u8(a.data, 2))
                           .arg(u8(a.data, 5))
                           .arg(u8(a.data, 6))
                           .arg(u8(a.data, 7))
                           .arg(u8(a.data, 8))
                           .arg(u8(a.data, 9))
                           .arg(u8(a.data, 10))
                           .arg(u8(a.data, 11))
                           .arg(a.behavior)
                           .arg(a.animation)
                           .arg(QString::fromLatin1(a.data.toHex(' '))));
}
} // namespace lordly
