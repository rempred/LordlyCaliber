#include "app/view_position.h"
#include "app/tools_editor.h"
#include "app/agents_page.h"
#include "app/bugfix_editor.h"
#include "app/bugfix_note.h"
#include "app/movement_types_editor.h"
#include "app/game_rules_editor.h"
#include "app/training_editor.h"
#include "app/names_text_editor.h"
#include <QTabWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>
namespace lordly {
namespace {
class ExperienceCommand final : public QUndoCommand {
  public:
    ExperienceCommand(Project *project, int value)
        : QUndoCommand("Change experience size weight"), project_(project),
          before_(project->tools()->experiencePercent()), after_(value) {}
    void undo() override {
        apply(before_);
    }
    void redo() override {
        apply(after_);
    }

  private:
    void apply(int value) {
        auto settings = project_->tools()->json();
        settings["experienceScalePercent"] = value;
        project_->setTools(settings);
    }
    Project *project_;
    int before_, after_;
};
class ChaosCommand final : public QUndoCommand {
  public:
    ChaosCommand(Project *project, bool value)
        : QUndoCommand("Change Chaos Frame counter"), project_(project),
          before_(project->tools()->chaosCounter().enabled()), after_(value) {}
    void undo() override {
        apply(before_);
    }
    void redo() override {
        apply(after_);
    }

  private:
    void apply(bool value) {
        auto settings = project_->tools()->json();
        settings["chaosFrameCounter"] = value;
        project_->setTools(settings);
    }
    Project *project_;
    bool before_, after_;
};
class HighAttackCommand final : public QUndoCommand {
  public:
    HighAttackCommand(Project *project, bool value)
        : QUndoCommand("Change High Attack stream split"), project_(project),
          before_(project->tools()->highAttack().enabled()), after_(value) {}
    void undo() override {
        apply(before_);
    }
    void redo() override {
        apply(after_);
    }

  private:
    void apply(bool value) {
        auto settings = project_->tools()->json();
        settings["highAttackStreamSplit"] = value;
        project_->setTools(settings);
    }
    Project *project_;
    bool before_, after_;
};
class HardwareTargetCommand final : public QUndoCommand {
  public:
    HardwareTargetCommand(Project *project, HardwareTarget value)
        : QUndoCommand("Change target N64 hardware"), project_(project),
          before_(project->tools()->hardwareTarget()), after_(value) {}
    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

  private:
    void apply(HardwareTarget value) {
        auto settings = project_->tools()->json();
        settings["hardwareTarget"] = value == HardwareTarget::ExpansionPak8MiB ? "8mb" : "4mb";
        project_->setTools(settings);
    }
    Project *project_;
    HardwareTarget before_, after_;
};
class DisplayCommand final : public QUndoCommand {
  public:
    DisplayCommand(Project *project, ToolLabel kind, bool value)
        : QUndoCommand(kind == ToolLabel::Alignment ? "Change squad alignment display"
                                                    : "Change character luck display"),
          project_(project), key_(DisplayTool::definition(kind)["setting"].toString()),
          before_(project->tools()->displayTool(kind).enabled()), after_(value) {}
    void undo() override {
        apply(before_);
    }
    void redo() override {
        apply(after_);
    }

  private:
    void apply(bool value) {
        auto settings = project_->tools()->json();
        settings[key_] = value;
        project_->setTools(settings);
    }
    Project *project_;
    QString key_;
    bool before_, after_;
};
class FatigueTierHudCommand final : public QUndoCommand {
  public:
    FatigueTierHudCommand(Project *project, bool value)
        : QUndoCommand("Change stage-map fatigue tier HUD"), project_(project),
          before_(project->tools()->fatigueTierHud()), after_(value) {}
    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

  private:
    void apply(bool value) {
        auto settings = project_->tools()->json();
        settings["fatigueTierHud"] = value;
        project_->setTools(settings);
    }
    Project *project_;
    bool before_, after_;
};
} // namespace
ToolsEditor::ToolsEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                         QWidget *parent, bool standalone)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)) {
    setObjectName("toolsEditor");
    project_->loadTools();
    auto outer = new QVBoxLayout(this);
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto content = new QWidget;
    scroll->setWidget(content);
    auto pages=new QTabWidget; pages->setObjectName("toolsPages");
    outer->addWidget(pages); pages->addTab(scroll,"Battle and squads");
    auto layout = new QVBoxLayout(content);
    QStringList battleSections{"deployment", "tactics", "fatigue", "recovery", "elements", "weapons", "resistance"};
    if (!standalone)
        battleSections.insert(4, "clock");
    auto rules = [this](const QStringList &groups) {
        auto panel = new GameRulesEditor(project_, undo_, changed_, groups);
        rules_.append(panel);
        return panel;
    };
    layout->addWidget(rules(battleSections));
    auto page=[pages](const QString &name) {
        auto scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);
        auto body=new QWidget;scroll->setWidget(body);pages->addTab(scroll,name);return new QVBoxLayout(body);
    };
    auto statuses=page("Status effects");
    auto statusScope=new QLabel("These settings apply throughout the game to status effects from spells, abilities and weapon hits. "
                               "Retail restores the original value for each control.");
    statusScope->setWordWrap(true);statuses->addWidget(statusScope);
    statuses->addWidget(rules(
        {"statusPoison","statusPowerUp","statusPowerDown","statusSleep","statusParalysis","statusPetrification"}));
    statuses->addStretch();
    training_ = new TrainingEditor(project_, undo_, changed_);
    rules_.append(training_->rules());
    pages->addTab(training_, "Training");
    auto rewards=page("Mission rewards");
    missionRewardsPage_ = rewards->parentWidget();
    rewards->addWidget(rules({"goth","soldierPopulation","soldierMinimum","fallenTransform","reserve"}));
    rewards->addStretch();
    auto extras=page("Display and options");
    {
        auto hwBox = new QGroupBox("Target N64 Hardware");
        hwBox->setObjectName("hardwareTargetGroup");
        auto hwLayout = new QVBoxLayout(hwBox);
        auto hwForm = new QFormLayout;
        hardwareTarget_ = new QComboBox;
        hardwareTarget_->setObjectName("hardwareTargetCombo");
        hardwareTarget_->addItem("4 MiB Stock N64 (No Expansion Pak)", int(HardwareTarget::Stock4MiB));
        hardwareTarget_->addItem("8 MiB Expansion Pak", int(HardwareTarget::ExpansionPak8MiB));
        hwForm->addRow("Target console RAM", hardwareTarget_);
        hwLayout->addLayout(hwForm);
        hardwareTargetStatus_ = new QLabel;
        hardwareTargetStatus_->setObjectName("hardwareTargetStatus");
        hardwareTargetStatus_->setWordWrap(true);
        hwLayout->addWidget(hardwareTargetStatus_);
        hardwareTargetSwitch8mb_ = new QPushButton("Switch to 8 MiB Expansion Pak");
        hardwareTargetSwitch8mb_->setObjectName("hardwareTargetSwitch8mb");
        hardwareTargetSwitch8mb_->setVisible(false);
        hwLayout->addWidget(hardwareTargetSwitch8mb_, 0, Qt::AlignLeft);
        hardwareTargetFeatures_ = new QLabel;
        hardwareTargetFeatures_->setObjectName("hardwareTargetFeatures");
        hardwareTargetFeatures_->setTextFormat(Qt::RichText);
        hardwareTargetFeatures_->setWordWrap(true);
        hwLayout->addWidget(hardwareTargetFeatures_);
        extras->addWidget(hwBox);
        connect(hardwareTarget_, &QComboBox::currentIndexChanged, this, [this] {
            setHardwareTarget(HardwareTarget(hardwareTarget_->currentData().toInt()));
        });
        connect(hardwareTargetSwitch8mb_, &QPushButton::clicked, this, [this] {
            setHardwareTarget(HardwareTarget::ExpansionPak8MiB);
        });
    }
    bugfixes_ = new BugfixEditor(project_, undo_, changed_);
    pages->addTab(bugfixes_, "Bug Fixes");
    if (standalone) {
        pages->addTab(movement_ = new MovementTypesEditor(project_,undo_,changed_),"Movement Types");
        pages->addTab(agents_ = new AgentsPage(project_, undo_), "Agents");
        pages->addTab(names_ = new NamesTextEditor(project_,undo_,changed_),"Names and Text");
    }
    auto box = new QGroupBox("Battle experience");
    auto fields = new QVBoxLayout(box);
    auto description = new QLabel("Scale the size weight applied to every reward source. "
                                  "The baseline award, Manual of Warfare, minimum and 100 XP "
                                  "cap retain their existing behavior.");
    description->setWordWrap(true);
    fields->addWidget(description);
    auto form = new QFormLayout;
    percent_ = new QSpinBox;
    percent_->setObjectName("experienceScale");
    percent_->setRange(0, 300);
    percent_->setSuffix(" %");
    percent_->setKeyboardTracking(false);
    form->addRow("Size-weight scale", percent_);
    weights_ = new QLabel;
    weights_->setObjectName("experienceWeights");
    form->addRow("Effective weights", weights_);
    fields->addLayout(form);
    auto buttons = new QHBoxLayout;
    restore_ = new QPushButton("Restore loaded value");
    restore_->setObjectName("experienceRestore");
    retail_ = new QPushButton("Reset to retail (100%)");
    retail_->setObjectName("experienceRetail");
    buttons->addWidget(restore_);
    buttons->addWidget(retail_);
    buttons->addStretch();
    fields->addLayout(buttons);
    notice_ = new QLabel;
    notice_->setObjectName("toolsNotice");
    notice_->setWordWrap(true);
    fields->addWidget(notice_);
    layout->addWidget(box);
    auto chaosBox = new QGroupBox("Army Management");
    auto chaosLayout = new QVBoxLayout(chaosBox);
    chaos_ = new QCheckBox("Show the Chaos Frame counter");
    chaos_->setObjectName("chaosCounter");
    chaosLayout->addWidget(chaos_);
    chaosNotice_ = new QLabel;
    chaosNotice_->setObjectName("chaosNotice");
    chaosNotice_->setWordWrap(true);
    chaosLayout->addWidget(chaosNotice_);
    chaosRestore_ = new QPushButton("Restore loaded counter setting");
    chaosRestore_->setObjectName("chaosRestore");
    chaosLayout->addWidget(chaosRestore_, 0, Qt::AlignLeft);
    extras->addWidget(chaosBox);
    auto displayBox = new QGroupBox("Additional values — Expansion Pak required (8 MiB RAM)");
    auto displayLayout = new QVBoxLayout(displayBox);
    for (int i = 0; i < 2; ++i) {
        const auto kind = i ? ToolLabel::Alignment : ToolLabel::Luck;
        const QString name = i ? "alignment" : "luck";
        displayBoxes_[i] = new QCheckBox(i ? "Show average Alignment for visible squads"
                                           : "Show Luck on character cards");
        displayBoxes_[i]->setObjectName(name + "Display");
        displayNotices_[i] = new QLabel;
        displayNotices_[i]->setObjectName(name + "Notice");
        displayNotices_[i]->setWordWrap(true);
        displayRestores_[i] = new QPushButton("Restore loaded setting");
        displayRestores_[i]->setObjectName(name + "Restore");
        displayLayout->addWidget(displayBoxes_[i]);
        displayLayout->addWidget(displayNotices_[i]);
        displayLayout->addWidget(displayRestores_[i], 0, Qt::AlignLeft);
        connect(displayBoxes_[i], &QCheckBox::toggled, this,
                [this, kind](bool value) { setDisplay(kind, value); });
        connect(displayRestores_[i], &QPushButton::clicked, this, [this, kind] {
            setDisplay(kind, project_->tools()->displayTool(kind).loadedEnabled());
        });
    }
    extras->addWidget(displayBox);
    auto highBox = new QGroupBox("High Attack");
    auto highLayout = new QVBoxLayout(highBox);
    highAttack_ = new QCheckBox("Expand battle action streams");
    highAttack_->setObjectName("highAttack");
    highAttackNotice_ = new QLabel;
    highAttackNotice_->setObjectName("highAttackNotice");
    highAttackNotice_->setWordWrap(true);
    highAttackRestore_ = new QPushButton("Restore loaded setting");
    highAttackRestore_->setObjectName("highAttackRestore");
    highLayout->addWidget(highAttack_);
    highLayout->addWidget(highAttackNotice_);
    highLayout->addWidget(highAttackRestore_, 0, Qt::AlignLeft);
    extras->addWidget(highBox);
    connect(highAttack_, &QCheckBox::toggled, this, &ToolsEditor::setHighAttack);
    connect(highAttackRestore_, &QPushButton::clicked, this,
            [this] { setHighAttack(project_->tools()->highAttack().loadedEnabled()); });

    auto fatigueBox = new QGroupBox("Stage-map Fatigue HUD");
    auto fatigueLayout = new QVBoxLayout(fatigueBox);
    fatigueTierHud_ = new QCheckBox("Color-code stage-map fatigue tiers (70 / 80 / 90)");
    fatigueTierHud_->setObjectName("fatigueTierHud");
    fatigueTierNotice_ = new QLabel;
    fatigueTierNotice_->setObjectName("fatigueTierNotice");
    fatigueTierNotice_->setWordWrap(true);
    fatigueBugfixNote_ = new QLabel;
    fatigueBugfixNote_->setObjectName("fatigueBugfixNote");
    fatigueBugfixNote_->setWordWrap(true);
    fatigueTierRestore_ = new QPushButton("Restore loaded setting");
    fatigueTierRestore_->setObjectName("fatigueTierRestore");
    fatigueLayout->addWidget(fatigueTierHud_);
    fatigueLayout->addWidget(fatigueTierNotice_);
    fatigueLayout->addWidget(fatigueBugfixNote_);
    fatigueLayout->addWidget(fatigueTierRestore_, 0, Qt::AlignLeft);
    extras->addWidget(fatigueBox);
    connect(fatigueTierHud_, &QCheckBox::toggled, this, &ToolsEditor::setFatigueTierHud);
    connect(fatigueTierRestore_, &QPushButton::clicked, this,
            [this] { setFatigueTierHud(project_->tools()->loadedFatigueTierHud()); });

    layout->addStretch();
    extras->addStretch();
    connect(percent_, &QSpinBox::valueChanged, this, &ToolsEditor::setPercent);
    connect(restore_, &QPushButton::clicked, this,
            [this] { setPercent(project_->tools()->loadedExperiencePercent()); });
    connect(retail_, &QPushButton::clicked, this, [this] { setPercent(100); });
    connect(chaos_, &QCheckBox::toggled, this, &ToolsEditor::setChaos);
    connect(chaosRestore_, &QPushButton::clicked, this,
            [this] { setChaos(project_->tools()->chaosCounter().loadedEnabled()); });
    connect(undo_, &QUndoStack::indexChanged, this, [this] {
        refresh();
        changed_();
    });
    refresh();
}
void ToolsEditor::setPercent(int value) {
    if (!project_->tools()->available() || value == project_->tools()->experiencePercent())
        return;
    undo_->push(new ExperienceCommand(project_, value));
}
QWidget *ToolsEditor::ruleField(const QString &key) const {
    for (auto group : rules_)
        if (auto field = group->field(key))
            return field;
    return nullptr;
}
QWidget *ToolsEditor::settingWidget(const QString &key) const {
    if (key == "highAttack")
        return highAttack_;
    if (key == "fatigueTierHud")
        return fatigueTierHud_;
    if (key == "hardwareTarget")
        return hardwareTarget_;
    if (key == "missionRewards")
        return missionRewardsPage_;
    if (key == "chaosCounter")
        return chaos_;
    return ruleField(key);
}

void ToolsEditor::refresh() {
    const ViewPosition keepView(this);
    if (bugfixes_) bugfixes_->refresh();
    const auto &settings = *project_->tools();
    if (hardwareTarget_) {
        const QSignalBlocker hwBlock(hardwareTarget_);
        const int idx = hardwareTarget_->findData(int(settings.hardwareTarget()));
        if (idx >= 0) hardwareTarget_->setCurrentIndex(idx);
        const bool avail = settings.fatigueTierHudAvailable();
        hardwareTarget_->setEnabled(avail);
        const auto reqs = avail ? project_->expansionPakRequirements() : QStringList{};
        const bool conflict = avail && settings.hardwareTarget() == HardwareTarget::Stock4MiB && !reqs.isEmpty();
        hardwareTargetSwitch8mb_->setVisible(conflict);
        if (!avail) {
            hardwareTargetStatus_->setStyleSheet({});
            hardwareTargetStatus_->setText("Hardware target selection requires US revision zero.");
        } else if (conflict) {
            hardwareTargetStatus_->setStyleSheet("QLabel { color:#982018; font-weight:600; }");
            hardwareTargetStatus_->setText(
                QString("Export blocked for 4 MiB Stock N64: these enabled features require an 8 MiB Expansion Pak: %1. "
                        "Disable them or switch to 8 MiB Expansion Pak.")
                    .arg(reqs.join(", ")));
        } else if (settings.hardwareTarget() == HardwareTarget::Stock4MiB) {
            hardwareTargetStatus_->setStyleSheet("QLabel { color:#2f6b2f; }");
            hardwareTargetStatus_->setText(
                "Compatible with stock 4 MiB N64 hardware (flash carts and unexpanded consoles). "
                "Shifted code packs into the top of 4 MiB RAM (up to 128 KiB) and never silently requires an Expansion Pak.");
        } else {
            hardwareTargetStatus_->setStyleSheet({});
            hardwareTargetStatus_->setText(
                reqs.isEmpty()
                    ? "8 MiB Expansion Pak target selected. Shifted code links in upper 8 MiB RAM (0x80600000+), "
                      "keeping 100% of 4 MiB Arena 0 free and allowing all Expansion Pak features."
                    : QString("8 MiB Expansion Pak target active. Currently using Expansion Pak features: %1.")
                          .arg(reqs.join(", ")));
        }
        if (hardwareTargetFeatures_) {
            struct ExpFeature {
                const char *reqKey;
                const char *label;
                const char *where;
            };
            static constexpr ExpFeature kExpFeatures[] = {
                {"Chaos Frame counter", "Chaos Frame counter", "Display and options (below)"},
                {"Show Luck on character cards", "Show Luck on character cards", "Display and options (below)"},
                {"Show average Alignment for visible squads", "Show average Alignment for visible squads", "Display and options (below)"},
                {"Reserve XP", "Reserve XP", "Mission rewards tab"},
                {"Expanded Army / Enemy Capacity", "Expanded Army / Enemy Capacity", "Scenarios with more than 98 enemy members or squad ID 50+"},
                {"Animation Overrides", "Animation Overrides", "Combat Animations tab"},
                {"User Expansion Pak code patches", "User Expansion Pak code patches", "Custom 8 MiB code patches"},
            };
            QString html = "<p style='margin:6px 0 3px 0;'><b>Features that require an 8 MiB Expansion Pak:</b></p>"
                           "<ul style='margin:0 0 6px 18px; padding:0;'>";
            for (const auto &f : kExpFeatures) {
                const bool active = reqs.contains(QString::fromLatin1(f.reqKey));
                const QString badge = active
                    ? QString(" <span style='color:#982018; font-weight:600;'>[Active in this project]</span>")
                    : QString();
                html += QString("<li><b>%1</b> (%2)%3</li>")
                            .arg(QString::fromUtf8(f.label), QString::fromUtf8(f.where), badge);
            }
            html += "</ul><p style='margin:0; color:#55391a;'><b>Works on Stock 4 MiB N64:</b> "
                    "Bug Fixes, High Attack Counts (8x battle stream on 4 MiB, 30x automatically with an Expansion Pak), "
                    "Portal Spawner, Custom Consumable Effects, Fatigue Tier HUD, Terrain and Map Edits, Classes, Attacks, "
                    "Items, Shops, Audio, and Story Events (up to the 128 KiB 4 MiB shifted-code limit; if combined patches exceed 128 KiB, switch to 8 MiB).</p>";
            hardwareTargetFeatures_->setText(html);
        }
    }
    const auto &high = settings.highAttack();
    const QSignalBlocker highBlock(highAttack_);
    highAttack_->setChecked(high.enabled());
    highAttack_->setEnabled(high.available());
    highAttackRestore_->setEnabled(high.available() && high.modified());
    highAttackNotice_->setText(
        high.available()
            ? "Dynarec-safe zero-SMC battle stream layout. Expands the battle action stream 8x (16 KiB) in "
              "4 MiB Stock N64 RAM and automatically expands to 30x (60 KiB) when an 8 MiB Expansion Pak is present. "
              "Compatible with Project64's default recompiler, Interpreter cores, and real N64 hardware. "
              "Edit per-class attack counts in Classes."
            : high.unavailableReason());
    {
        const bool avail = settings.fatigueTierHudAvailable();
        const QSignalBlocker fatigueBlock(fatigueTierHud_);
        fatigueTierHud_->setChecked(settings.fatigueTierHud());
        fatigueTierHud_->setEnabled(avail);
        fatigueTierRestore_->setEnabled(avail && settings.fatigueTierHud() != settings.loadedFatigueTierHud());
        fatigueTierNotice_->setText(
            avail ? "Colors stage-map fatigue bars Yellow at 70 to 79 (-5% penalty), Orange at "
                    "80 to 89 (-18% penalty), and Red at 90 to 100 (-40% penalty) across the "
                    "squad bar, info panel, and unit window."
                  : "Requires US revision zero.");
        if (fatigueBugfixNote_) {
            fatigueBugfixNote_->setVisible(avail);
            if (avail) {
                const bool fix41 = settings.bugfixes().isEnabled("stage_map_fatigue_preview_scale");
                const bool fix15 = settings.bugfixes().isEnabled("manual_camp_petrified_wakeup_lock");
                QStringList parts;
                parts << (fix41 ? QString("Bugfix 4.1 active: Stage-map fatigue preview matches combat scaling.")
                                : QString("Vanilla note: Stage-map fatigue preview scale differs from combat. Enable %1.")
                                      .arg(bugfixLink("stage_map_fatigue_preview_scale", "Bugfix 4.1 in Rules and Balance -> Bug Fixes")));
                parts << (fix15 ? QString("Bugfix 1.5 active: Petrified members at 90+ fatigue cannot lock manual camp wake-up.")
                                : QString("Camp lock note: A petrified member at 90+ fatigue can lock manual camp wake-up unless %1 is enabled.")
                                      .arg(bugfixLink("manual_camp_petrified_wakeup_lock", "Bugfix 1.5")));
                setBugfixNote(fatigueBugfixNote_, fix41 && fix15, parts.join("<br>"), parts.join("<br>"));
            }
        }
    }
    const QSignalBlocker block(percent_);
    percent_->setValue(settings.experiencePercent());
    percent_->setEnabled(settings.available());
    restore_->setEnabled(settings.available() && settings.experienceModified());
    retail_->setEnabled(settings.available() && settings.experiencePercent() != 100);
    weights_->setText(settings.available()
                          ? QString("Size 0: %1% · Size 1/default: %2% · Size 2: %3%")
                                .arg(settings.experiencePercent() * .8, 0, 'f', 1)
                                .arg(settings.experiencePercent())
                                .arg(settings.experiencePercent() * 1.5, 0, 'f', 1)
                          : QString("Unavailable"));
    notice_->setText(settings.available() ? "100% restores the retail formula. At 0%, baseline and "
                                            "minimum awards can still give XP."
                                          : settings.unavailableReason());
    const auto &counter = settings.chaosCounter();
    const QSignalBlocker counterBlock(chaos_);
    chaos_->setChecked(counter.enabled());
    chaos_->setEnabled(counter.available());
    chaosRestore_->setEnabled(counter.available() && counter.modified());
    chaosNotice_->setText(counter.available()
                              ? "Display the current Chaos Frame on the Army roster. Requires an "
                                "Expansion Pak (8 MiB RAM). "
                                "Turning this off removes the counter."
                              : counter.unavailableReason());
    for (int i = 0; i < 2; ++i) {
        const auto &display = settings.displayTool(i ? ToolLabel::Alignment : ToolLabel::Luck);
        const QSignalBlocker guard(displayBoxes_[i]);
        displayBoxes_[i]->setChecked(display.enabled());
        displayBoxes_[i]->setEnabled(display.available());
        displayRestores_[i]->setEnabled(display.available() && display.modified());
        displayNotices_[i]->setText(
            display.available()
                ? (i ? "Displays the average of occupied squad members for up to six visible rows. "
                       "Empty squads display 50."
                     : "Displays the selected character's Luck beside the native card details.")
                : display.unavailableReason());
    }
}
void ToolsEditor::setChaos(bool enabled) {
    const auto &counter = project_->tools()->chaosCounter();
    if (!counter.available() || counter.enabled() == enabled)
        return;
    undo_->push(new ChaosCommand(project_, enabled));
}
void ToolsEditor::setHighAttack(bool enabled) {
    const auto &setting = project_->tools()->highAttack();
    if (!setting.available() || setting.enabled() == enabled)
        return;
    undo_->push(new HighAttackCommand(project_, enabled));
}
void ToolsEditor::setHardwareTarget(HardwareTarget target) {
    if (!project_->tools()->fatigueTierHudAvailable() ||
        project_->tools()->hardwareTarget() == target)
        return;
    undo_->push(new HardwareTargetCommand(project_, target));
}
void ToolsEditor::setDisplay(ToolLabel kind, bool enabled) {
    const auto &setting = project_->tools()->displayTool(kind);
    if (!setting.available() || setting.enabled() == enabled)
        return;
    undo_->push(new DisplayCommand(project_, kind, enabled));
}
void ToolsEditor::setFatigueTierHud(bool enabled) {
    if (!project_->tools()->fatigueTierHudAvailable() ||
        project_->tools()->fatigueTierHud() == enabled)
        return;
    undo_->push(new FatigueTierHudCommand(project_, enabled));
}
} // namespace lordly
