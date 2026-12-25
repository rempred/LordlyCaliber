#include "app/game_rules_editor.h"
#include "app/bugfix_note.h"
#include "app/content_refresh.h"
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>
#include <cmath>
#include <algorithm>
namespace lordly {
namespace {
class RuleCommand final : public GameRuleUndoCommand {
  public:
    RuleCommand(Project *p, const QString &key, int value, const QString &label)
      : GameRuleUndoCommand("Change " + label), p_(p), before_(p->tools()->json()), after_(before_) {
        auto rules=after_["gameRules"].toObject(); rules[key]=value; after_["gameRules"]=rules;
    }
    void undo() override { p_->setTools(before_); }
    void redo() override { p_->setTools(after_); }
  private:
    Project *p_; QJsonObject before_,after_;
};
}
GameRulesEditor::GameRulesEditor(Project *p,QUndoStack *undo,std::function<void()> changed,
                               const QStringList &groups,QWidget *parent):QWidget(parent),project_(p) {
    project_->loadTools();
    auto layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);
    const QMap<QString,QString> titles{{"deployment","Mission deployment"},{"inventory","Consumable bag capacity"},{"reserve","Reserve experience — Expansion Pak required (8 MiB RAM)"},{"trainingXp","Training experience"},{"clock","Day and night length — all missions"},{"fatigue","Fatigue while moving"},
        {"recovery","Recovery while resting"},{"tactics","Battle tactic alignment"},
        {"goth","Mission completion — Goth"},{"soldierPopulation","Mission completion — Soldier rewards"},{"soldierMinimum","Soldier minimum"},
        {"fallenTransform","Mission completion: Fallen unit transformations"},
        {"elements","Character elemental affinity"},{"weapons","Weapon bonus to spells"},{"resistance","Resistance effects"},
        {"statusPoison","Poison"},{"statusPowerUp","Power Up"},{"statusPowerDown","Power Down"},
        {"statusSleep","Sleep"},{"statusParalysis","Paralysis"},{"statusPetrification","Petrification"},
        {"bgmVolume","Music volume"}};
    for(const auto &group:groups) {
        auto box=new QGroupBox(titles.value(group,group));box->setObjectName("ruleGroup_"+group);auto form=new QFormLayout(box);
        auto help=new QLabel(group=="tactics"
            ? "Each credited kill combines the selected tactic's amount with the character and enemy alignment/level terms. The maximum below limits the total gain or loss. Training keeps its existing exclusion."
            : group=="statusPoison" ? "Lowers STR, VIT, INT, MEN, AGI, DEX and Luck by a percentage of their baseline values. Repeated Poison does not stack, and it does not drain HP. There is no natural recovery timer; cure effects and the existing end-of-battle cleanup remain."
            : group=="statusPowerUp" || group=="statusPowerDown" ? "Changes baseline STR, VIT, INT, MEN, AGI, DEX and Luck with each application. Repeated applications stack, and opposite Power effects offset each other. HP and permanent stats are unchanged. There is no natural recovery timer; the effect lasts for this battle."
            : group=="statusSleep" ? "The character loses actions while asleep. Choose Luck-based (retail), or a fixed recovery chance from 0% to 100%. This applies at each lost action and when an eligible sleeping character survives a physical hit. Waking during an action still spends that action. A Sleep weapon can put them back to sleep after the hit."
            : group=="statusParalysis" ? "The character loses actions while paralyzed. Choose Luck-based (retail), or a fixed recovery chance from 0% to 100% at each lost action. Recovery still spends that action. Physical hits do not cure Paralysis."
            : group=="statusPetrification" ? "Turns the character to stone and prevents actions. Retail has no natural recovery, persists after battle, and takes 100% incoming damage. Customize per-action recovery, post-battle clearing, and incoming damage scaling below."
            : group=="deployment" ? "Choose a limit from 1 to 20 newly deployed player squads. Every squad in a Legion uses a slot, so a Legion must fit as a whole. Already deployed squads stay on the map if you lower the limit."
            : group=="inventory" ? "Choose how many distinct consumable stacks the army bag can hold (40 to 254, retail 40). Custom consumables and expanded bags work on stock 4 MiB N64 hardware and persist across battery saves, quick-saves, and Controller Pak notes."
            : group=="reserve" ? "Once per completed mission, unassigned reserve characters gain the XP below. Assigned squad members, fallen or petrified characters, Soldiers and level-99 characters are excluded. 0 keeps retail behavior."
            : group=="trainingXp" ? "Adds a configurable bonus to the usual defeated-enemy XP after winning training. Fallen, petrified, Soldier and level-99 members keep their normal exclusions. Losses give no XP."
            : group=="goth" ? "Base mission Goth + captured population × distance from 50 Chaos Frame ÷ divisor. Smaller divisors give larger bonuses. Wallet limit stays 9,999,999."
            : group=="soldierPopulation" ? "Each captured town contributes population × morale ÷ 10,000, scaled here, with the minimum below. Objective towns use morale 50. To disable these rewards, set both contribution and minimum to 0."
            : group=="soldierMinimum" ? "The game adds town contributions, wraps totals at 256, then fills the Soldier reserve up to 200. Keep large population and minimum settings in mind when tuning this formula."
            : group=="fallenTransform" ? "Controls the automatic Angel Knight and Zombie rolls that run for eligible fallen non-leader characters when a mission ends. Angel Knight stat and alignment thresholds can be edited under Classes -> Angel Knight -> Promotion."
            : group=="elements" ? "Applies to elemental weapon hits and spells. Compares the attack's element with the character's own element: matching adds points; opposed subtracts them; other pairings add 0. Opposed pairs: Wind / Earth and Flame / Water. Virtue/Bane keep their alignment-based rules."
            : group=="weapons" ? "Applies when casting a spell with an elemental weapon equipped. Works with swords, spears and other weapons as well as staves. Compares the spell's element with the weapon's element: matching adds points to the magic attack factor; opposed subtracts them. Normal weapon hits get no bonus from this setting."
            : group=="recovery" ? "Rest recovery controls how often both fatigue and HP recover: 200% gives roughly twice as many cycles; 50% gives half as many. Each cycle removes up to 2 fatigue and restores the HP amount below. Night and Healing Censer bonuses remain. Living, non-petrified characters heal up to maximum HP; Soldier groups keep their native recovery stages."
            : group=="resistance" ? "Controls how much physical and elemental resistance reduces incoming damage. Higher values make resistance more protective; lower values make attacks hurt more. 100% keeps retail strength; 0% removes this reduction. The character's listed resistance does not change."
            : group=="clock" ? "100% keeps retail timing. 200% lasts twice as long; 50% lasts half as long. These settings affect every mission."
            : group=="bgmVolume" ? "Sets the master volume for background music relative to retail. At 0%, background music is muted while sound effects continue playing normally. Sound Test always plays at full volume."
            : "100% keeps retail timing. 200% gives roughly twice as many cycles; 50% gives half as many. Existing eligibility and maximums remain.");
        help->setWordWrap(true);form->addRow(help);
        for(const auto &rule:GameRules::definitions()) if(rule.group==group ||
            (group=="tactics" && rule.group=="alignmentCap") ||
            (group=="recovery" && rule.group=="restHealing")) {
            auto row=new QWidget;auto horizontal=new QHBoxLayout(row);horizontal->setContentsMargins(0,0,0,0);
            if (rule.key == "petrificationPostBattle") {
                auto combo = new QComboBox;
                combo->setObjectName("rule_" + rule.key);
                combo->setToolTip(rule.help);
                combo->addItem("Persists after battle (retail)", 0);
                combo->addItem("Clears on surviving squads", 1);
                combo->addItem("Always clears after battle", 2);
                horizontal->addWidget(combo, 1);
                combos_[rule.key] = combo;
                auto reset = new QPushButton("Retail");
                reset->setObjectName("ruleReset_" + rule.key);
                reset->setToolTip("Reset this setting to retail");
                horizontal->addWidget(reset);
                form->addRow(rule.label, row);
                const auto unavailable = project_->tools()->gameRules().unavailable(rule.group);
                if (!unavailable.isEmpty()) {
                    combo->setEnabled(false);
                    reset->setEnabled(false);
                    row->setToolTip(unavailable);
                }
                connect(reset, &QPushButton::clicked, combo, [combo, rule] {
                    combo->setCurrentIndex(combo->findData(rule.retail));
                });
                connect(combo, &QComboBox::currentIndexChanged, this, [this, undo, combo, rule] {
                    const int value = combo->currentData().toInt();
                    if (value == project_->tools()->gameRules().value(rule.key))
                        return;
                    auto check = project_->tools()->gameRules();
                    auto settings = check.json();
                    settings[rule.key] = value;
                    try {
                        check.apply(settings);
                    } catch (const Error &e) {
                        QMessageBox::warning(this, "Game rules", e.what());
                        refresh();
                        return;
                    }
                    undo->push(new RuleCommand(project_, rule.key, value, rule.label));
                });
                continue;
            }
            auto spin=new QSpinBox;spin->setObjectName("rule_"+rule.key);spin->setRange(rule.minimum,rule.maximum);
            spin->setSingleStep(rule.step);spin->setKeyboardTracking(false);spin->setToolTip(rule.help);
            if(rule.percent) spin->setSuffix(" %");
            if(rule.key=="sleepRecoveryChance" || rule.key=="paralysisRecoveryChance")
                spin->setSpecialValueText("Luck-based (retail)");
            else if(rule.key=="petrificationRecoveryChance")
                spin->setSpecialValueText("Luck-based");
            else if(rule.key=="angelKnightDivisor")
                spin->setSpecialValueText("Disabled (0)");
            else if(rule.key=="restHealing") spin->setSuffix(" HP");
            else if(rule.key=="consumableBagCapacity") spin->setSuffix(" slots");
            else if(rule.group=="elements" || rule.group=="weapons" || rule.group=="alignmentCap") spin->setSuffix(" points");
            horizontal->addWidget(spin,1);fields_[rule.key]=spin;
            if(rule.key=="deploymentLimit") {
                auto fix=new QPushButton("Use 20");fix->setObjectName("ruleFix_deploymentLimit");
                horizontal->addWidget(fix);
                connect(fix,&QPushButton::clicked,this,[this,undo,rule]{
                    undo->push(new RuleCommand(project_,rule.key,20,rule.label));
                });
            }
            auto reset=new QPushButton("Retail");reset->setObjectName("ruleReset_"+rule.key);reset->setToolTip("Reset this setting to retail");
            horizontal->addWidget(reset);form->addRow(rule.label,row);
            const auto unavailable=project_->tools()->gameRules().unavailable(rule.group);
            if(!unavailable.isEmpty()) {spin->setEnabled(false);reset->setEnabled(false);row->setToolTip(unavailable);}
            connect(reset,&QPushButton::clicked,spin,[spin,rule]{spin->setValue(rule.retail);});
            connect(spin,&QSpinBox::valueChanged,this,[this,undo,spin,rule](int value){
                const int rounded=rule.minimum+int(std::round(double(value-rule.minimum)/rule.step))*rule.step;
                if(value!=rounded) {const QSignalBlocker block(spin);spin->setValue(rounded);}
                if(rounded==project_->tools()->gameRules().value(rule.key)) return;
                auto check=project_->tools()->gameRules();auto settings=check.json();settings[rule.key]=rounded;
                try {check.apply(settings);} catch(const Error &e) {QMessageBox::warning(this,"Game rules",e.what());refresh();return;}
                undo->push(new RuleCommand(project_,rule.key,rounded,rule.label));
            });
        }
        if(group=="tactics" || group=="elements" || group=="weapons" || group=="recovery" || group=="resistance" ||
            group=="bgmVolume" || group=="fallenTransform" || group=="inventory" || group.startsWith("status")) {
            auto example=new QLabel;example->setObjectName("ruleExample_"+group);
            example->setWordWrap(true);example->setTextInteractionFlags(Qt::TextSelectableByMouse);
            form->addRow(example);
        }
        if(group=="statusPetrification") {
            auto bfNote=new QLabel;bfNote->setObjectName("statusPetrificationBugfixNote");bfNote->setWordWrap(true);
            form->addRow(bfNote);
        }
        if(group=="fallenTransform") {
            auto bfNote=new QLabel;bfNote->setObjectName("fallenTransformBugfixNote");bfNote->setWordWrap(true);
            form->addRow(bfNote);
        }
        if(group=="deployment") {
            auto notice=new QLabel;notice->setObjectName("expandedArmyLimit");notice->setWordWrap(true);
            form->addRow(notice);
        }
        const auto problem=project_->tools()->gameRules().unavailable(group);
        if(!problem.isEmpty()) {auto notice=new QLabel(problem);notice->setWordWrap(true);form->addRow(notice);box->setEnabled(false);}
        layout->addWidget(box);
    }
    connect(undo,&QUndoStack::indexChanged,this,[this,changed]{refresh();changed();});
    refresh();
}
void GameRulesEditor::refresh() {
    const auto &rules=project_->tools()->gameRules();
    for(auto it=fields_.begin();it!=fields_.end();++it) {
        const QSignalBlocker block(it.value());
        if(it.key()=="deploymentLimit") {
            const bool unsupported=rules.value(it.key())>20;
            // Show the real imported value, but only allow correction rather
            // than new edits above the supported limit.
            it.value()->setMaximum(std::max(20,rules.value(it.key())));
            it.value()->setEnabled(!unsupported && rules.unavailable("deployment").isEmpty());
            if(auto fix=findChild<QPushButton *>("ruleFix_deploymentLimit")) {
                fix->setVisible(unsupported);fix->setEnabled(rules.unavailable("deployment").isEmpty());
            }
        }
        it.value()->setValue(rules.value(it.key()));
    }
    for(auto it=combos_.begin();it!=combos_.end();++it) {
        const QSignalBlocker block(it.value());
        const int idx = it.value()->findData(rules.value(it.key()));
        if (idx >= 0) it.value()->setCurrentIndex(idx);
    }
    if(auto notice=findChild<QLabel *>("expandedArmyLimit")) {
        notice->setText("All 30 organized player squads, the 99-member roster and reserves remain saved."
            +(rules.value("deploymentLimit")>20
                ?QString(" This ROM or project has a limit of %1, above the supported maximum. Export is blocked. Choose Use 20 or Retail to correct it.").arg(rules.value("deploymentLimit"))
                :QString()));
    }
    auto example=[this](const QString &group,const QString &text) {
        if(auto label=findChild<QLabel *>("ruleExample_"+group)) label->setText(text);
    };
    const int poison=rules.value("poisonStrength"),up=rules.value("powerUpStrength"),down=rules.value("powerDownStrength");
    example("statusPoison",QString("At %1%, a baseline stat of 200 becomes about %2 while poisoned. "
        "0% removes the attribute penalty but keeps the Poison condition. There is no effect on maximum or current HP.")
        .arg(poison).arg(200-2*poison));
    example("statusPowerUp",QString("At %1% per application, a baseline stat of 200 becomes about %2, then %3. "
        "Attributes cap at 999 and Luck at 100. 0% gives no attribute gain.").arg(up).arg(200+2*up).arg(200+4*up));
    example("statusPowerDown",QString("At %1% per application, a baseline stat of 200 becomes about %2, then %3. "
        "Attributes cannot fall below 0. 0% gives no attribute loss.").arg(down).arg(std::max(0,200-2*down)).arg(std::max(0,200-4*down)));
    for(const auto &group:{QString("statusSleep"),QString("statusParalysis")}) {
        const auto chance=rules.value(group=="statusSleep"?"sleepRecoveryChance":"paralysisRecoveryChance");
        example(group,chance<0 ? "Retail uses Luck + 1, capped at 100%: Luck 0 gives 1%, Luck 50 gives 51%, and Luck 99 gives 100%."
            : QString("Current chance: %1% per recovery check, independent of Luck. 0% means no natural recovery; "
                      "100% means recovery at the next eligible check. Cure effects still work.").arg(chance));
    }
    const int petRec = rules.value("petrificationRecoveryChance");
    const int petPost = rules.value("petrificationPostBattle");
    const int petDmg = rules.value("petrifiedDamagePercent");
    const QString petRecText =
        petRec < 0 ? QString("Natural recovery: Luck-based (Luck + 1%, capped at 100%).")
        : petRec == 0 ? QString("Natural recovery: Disabled (retail; cures still work).")
                      : QString("Natural recovery: %1% chance per lost action.").arg(petRec);
    const QString petPostText =
        petPost == 0 ? QString("After battle: Persists (retail).")
        : petPost == 1 ? QString("After battle: Clears on surviving squads (preserves all-petrified defeat/withdrawal).")
                       : QString("After battle: Always clears on both sides.");
    const QString petDmgText =
        petDmg == 100 ? QString("Incoming damage while petrified: 100% (retail).")
                      : QString("Incoming damage while petrified: %1% (a 100-damage hit deals %2).").arg(petDmg).arg(petDmg);
    example("statusPetrification", petRecText + " " + petPostText + " " + petDmgText);
    if (auto *bf = findChild<QLabel *>("statusPetrificationBugfixNote")) {
        const bool f11 = bugfixOn(project_, "petrified_withdraw_softlock");
        const bool f15 = bugfixOn(project_, "manual_camp_petrified_wakeup_lock");
        const bool f29 = bugfixOn(project_, "cockatrice_petrify_and_melee_golem_transform");
        const bool f33 = bugfixOn(project_, "fix_leader_affinity_fallthrough_and_petrify");
        const QString l11 = bugfixLink("petrified_withdraw_softlock", "Bugfix 1.1");
        const QString l15 = bugfixLink("manual_camp_petrified_wakeup_lock", "Bugfix 1.5");
        const QString l29 = bugfixLink("cockatrice_petrify_and_melee_golem_transform", "Bugfix 2.9");
        const QString l33 = bugfixLink("fix_leader_affinity_fallthrough_and_petrify", "Bugfix 3.3");
        setBugfixNote(
            bf, f11 && f15 && f29 && f33,
            QString("Related petrification fixes active: %1, %2, %3, and %4.").arg(l11, l15, l29, l33),
            QString("Related retail petrification bugfixes available: %1 (withdraw softlock), %2 (camp wake-up lock), %3 (Cockatrice/Golem), %4 (petrified leader aura).")
                .arg(l11, l15, l29, l33));
    }
    const int cap=rules.value("alignmentCap");
    example("tactics",cap ? QString("Current limit: −%1 to +%1 points per kill. A calculated +8 becomes +%2; −8 becomes −%2. Alignment always stays within 0–100.").arg(cap).arg(std::min(8,cap))
                          : "Kill-based alignment changes are disabled. Items and other alignment effects keep their existing rules.");
    const int affinity=rules.value("elementAffinity"), weapon=rules.value("weaponAffinity");
    example("elements",QString("Flame sword example: a Flame character's normal Flame sword hit gets +%1 points to its attack factor (100% → %2%). A Water character using that sword gets −%1 (100% → %3%).\n\n"
        "The incoming attack is also compared with the defender's element to adjust defense and resistance: +%1 matching resistance points or −%1 opposed points, within 0–100. These modify the calculation, not final damage directly.")
        .arg(affinity).arg(100+affinity).arg(100-affinity));
    example("weapons",QString("At %1 points: a matching weapon changes a neutral 100% magic attack factor to %2%; an opposed weapon changes it to %3%. Opposed pairs: Wind / Earth, Flame / Water, Virtue / Bane. Non-elemental and unrelated pairings add 0.\n\n"
        "Together: a Flame character holding a Flame sword or staff casts a Flame spell: +%4 character affinity +%1 weapon bonus = +%5 points (100% → %6% before other modifiers). A normal sword hit uses only Character elemental affinity. Final damage also depends on the target's defense and resistance.")
        .arg(weapon).arg(100+weapon).arg(100-weapon).arg(affinity).arg(affinity+weapon).arg(100+affinity+weapon));
    const int resistance=rules.value("resistanceStrength");
    example("resistance",QString("Example: a hit worth 100 damage before resistance, against 40 resistance. At 50% strength it deals 80 damage; at retail 100%, 60 damage; at 200%, 20 damage.\n\n"
        "Current setting (%1%): about %2 damage in this example. Other modifiers and random variation are held fixed. Damage stays at least 1; healing and fixed-damage attacks keep their own rules.")
        .arg(resistance).arg(std::max(1,100-40*resistance/100)));
    const int hp=rules.value("restHealing"), rate=rules.value("recoveryRate");
    example("recovery",hp ? QString("Current settings: %1 HP per eligible member per cycle at %2% cycle speed — about %3× retail HP healing over the same resting time, until the native HP limits are reached.")
        .arg(hp).arg(rate).arg(QString::number(double(hp)*rate/100.,'g',4))
        : "HP healing is disabled. Fatigue still recovers at the selected cycle rate.");
    const int bagCap = rules.value("consumableBagCapacity");
    example("inventory",
            bagCap == 40
                ? "Retail bag capacity (40 distinct consumable stacks; up to 99 per stack)."
                : QString("Expanded bag capacity (%1 distinct consumable stacks; up to 99 per stack). "
                          "Uses LC10 SRAM saves and LZSS-framed Controller Pak notes, compatible with stock 4 MiB N64 hardware.")
                      .arg(bagCap));
    const int bgm=rules.value("bgmVolume");
    example("bgmVolume",bgm==0 ? "Music is muted (0%). Sound effects and Sound Test play at full volume."
        : bgm==100 ? "Retail music volume (100%)."
        : QString("Music plays at %1% of retail volume. Sound effects and Sound Test play at full volume.").arg(bgm));
    const int zChance = rules.value("zombieChance");
    const int akDiv = rules.value("angelKnightDivisor");
    const QString akSummary = akDiv == 0
        ? QString("Angel Knight transformations are disabled (0).")
        : QString("At Luck 40, an eligible fallen female character has roughly a %1% chance to become an Angel Knight (Luck / %2).")
              .arg(QString::number(std::min(100.0, 4000.0 / akDiv), 'f', 1))
              .arg(akDiv);
    const QString zSummary = zChance == 0
        ? QString("Zombie transformations are disabled (0%).")
        : QString("Eligible fallen non-leaders roll a %1% chance to become a Zombie (blocked by Mastaba's Barrier).")
              .arg(zChance);
    example("fallenTransform", akSummary + " " + zSummary);
    if (auto *bf = findChild<QLabel *>("fallenTransformBugfixNote")) {
        const bool barrierFix = bugfixOn(project_, "mastabas_barrier_bitmask_shift");
        const bool rewardsFix = bugfixOn(project_, "victory_rewards_and_heal_preview");
        const QString barrierLink = bugfixLink("mastabas_barrier_bitmask_shift", "Bugfix 1.13");
        const QString rewardsLink = bugfixLink("victory_rewards_and_heal_preview", "Bugfix 1.15");
        const QString akLink = appRouteLink("promotion:36", "Classes -> Angel Knight -> Promotion");
        setBugfixNote(
            bf, barrierFix && rewardsFix,
            QString("Teardown notes: %1 (exact 64-bit Mastaba's Barrier mask) and %2 (mission rewards & Soldier heal fixes) are active. Edit Angel Knight stat thresholds in %3.")
                .arg(barrierLink, rewardsLink, akLink),
            QString("Vanilla note: Mastaba's Barrier aliases roster slots 32+ (%1), and Soldier reward display/healing has retail quirks (%2). Edit Angel Knight stat thresholds in %3.")
                .arg(barrierLink, rewardsLink, akLink));
    }
    if(!rules.unavailable("alignmentCap").isEmpty())
        example("tactics","The final cap is unavailable for this ROM: "+rules.unavailable("alignmentCap"));
    if(!rules.unavailable("restHealing").isEmpty())
        example("recovery","The healing amount is unavailable for this ROM: "+rules.unavailable("restHealing"));
}
}
