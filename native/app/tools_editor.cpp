#include "app/view_position.h"
#include "app/tools_editor.h"
#include "app/agents_page.h"
#include "app/bugfix_editor.h"
#include "app/movement_types_editor.h"
#include "app/game_rules_editor.h"
#include "app/training_editor.h"
#include "app/names_text_editor.h"
#include "app/sound_output.h"
#include "engine/sound_preview.h"
#include <QTabWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QMessageBox>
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
class BattleBgmCommand final : public QUndoCommand {
  public:
    BattleBgmCommand(Project *project, const BattleBgmSettings &value)
        : QUndoCommand("Change battle music tracks"), project_(project),
          before_(project->tools()->battleBgm()), after_(value) {}
    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

  private:
    void apply(const BattleBgmSettings &value) {
        auto settings = project_->tools()->json();
        settings["battleBgm"] = value.json();
        project_->setTools(settings);
    }
    Project *project_;
    BattleBgmSettings before_, after_;
};
struct BattleBgmSlotMeta {
    const char *key;
    const char *label;
    int BattleBgmSettings::*member;
};
constexpr BattleBgmSlotMeta kBattleBgmSlots[6] = {
    {"normal", "Normal battle", &BattleBgmSettings::normal},
    {"legion", "Legion battle", &BattleBgmSettings::legion},
    {"bossFallback", "Boss battle (fallback)", &BattleBgmSettings::bossFallback},
    {"bossGroupA", "Boss battle (group A)", &BattleBgmSettings::bossGroupA},
    {"bossGroupB", "Boss battle (group B)", &BattleBgmSettings::bossGroupB},
    {"finalBoss", "Final boss battle", &BattleBgmSettings::finalBoss},
};
void populateSongCombo(QComboBox *box) {
    box->clear();
    for (const auto &song : songCatalog()) {
        const QString text = song.empty
            ? QString("%1. %2 (empty)").arg(song.id).arg(song.name)
            : QString("%1. %2").arg(song.id).arg(song.name);
        box->addItem(text, song.id);
    }
}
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
    rewards->addWidget(rules({"goth","soldierPopulation","soldierMinimum","reserve"}));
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
    fatigueTierRestore_ = new QPushButton("Restore loaded setting");
    fatigueTierRestore_->setObjectName("fatigueTierRestore");
    fatigueLayout->addWidget(fatigueTierHud_);
    fatigueLayout->addWidget(fatigueTierNotice_);
    fatigueLayout->addWidget(fatigueTierRestore_, 0, Qt::AlignLeft);
    extras->addWidget(fatigueBox);
    connect(fatigueTierHud_, &QCheckBox::toggled, this, &ToolsEditor::setFatigueTierHud);
    connect(fatigueTierRestore_, &QPushButton::clicked, this,
            [this] { setFatigueTierHud(project_->tools()->loadedFatigueTierHud()); });

    extras->addWidget(rules({"bgmVolume"}));

    auto battleBgmBox = new QGroupBox("Battle music");
    battleBgmBox->setObjectName("battleBgmGroup");
    auto battleBgmLayout = new QVBoxLayout(battleBgmBox);
    auto battleBgmHelp = new QLabel(
        "Choose which background music track plays for each battle category. "
        "Click Play to audition tracks using the game's native audio engine.");
    battleBgmHelp->setWordWrap(true);
    battleBgmLayout->addWidget(battleBgmHelp);
    auto battleBgmForm = new QFormLayout;
    for (int i = 0; i < 6; ++i) {
        auto row = new QWidget;
        auto rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        battleBgmBoxes_[i] = new QComboBox;
        battleBgmBoxes_[i]->setObjectName(QString("battleBgm_%1").arg(kBattleBgmSlots[i].key));
        populateSongCombo(battleBgmBoxes_[i]);
        battleBgmPlay_[i] = new QPushButton("Play");
        battleBgmPlay_[i]->setObjectName(QString("battleBgmPlay_%1").arg(kBattleBgmSlots[i].key));
        rowLayout->addWidget(battleBgmBoxes_[i], 1);
        rowLayout->addWidget(battleBgmPlay_[i]);
        battleBgmForm->addRow(kBattleBgmSlots[i].label, row);
        connect(battleBgmBoxes_[i], &QComboBox::currentIndexChanged, this, [this, i] {
            if (!project_->tools()->battleBgmAvailable()) return;
            auto next = project_->tools()->battleBgm();
            next.*(kBattleBgmSlots[i].member) = battleBgmBoxes_[i]->currentData().toInt();
            setBattleBgm(next);
        });
        connect(battleBgmPlay_[i], &QPushButton::clicked, this,
                [this, i] { toggleBattleBgmAudition(i); });
    }
    battleBgmLayout->addLayout(battleBgmForm);
    auto battleBgmButtons = new QHBoxLayout;
    battleBgmRestore_ = new QPushButton("Restore loaded tracks");
    battleBgmRestore_->setObjectName("battleBgmRestore");
    battleBgmRetail_ = new QPushButton("Reset all to retail");
    battleBgmRetail_->setObjectName("battleBgmRetail");
    battleBgmButtons->addWidget(battleBgmRestore_);
    battleBgmButtons->addWidget(battleBgmRetail_);
    battleBgmButtons->addStretch();
    battleBgmLayout->addLayout(battleBgmButtons);
    battleBgmNotice_ = new QLabel;
    battleBgmNotice_->setObjectName("battleBgmNotice");
    battleBgmNotice_->setWordWrap(true);
    battleBgmLayout->addWidget(battleBgmNotice_);
    battleBgmBugfixNote_ = new QLabel;
    battleBgmBugfixNote_->setObjectName("battleBgmBugfixNote");
    battleBgmBugfixNote_->setWordWrap(true);
    battleBgmLayout->addWidget(battleBgmBugfixNote_);
    extras->addWidget(battleBgmBox);
    connect(battleBgmRestore_, &QPushButton::clicked, this,
            [this] { setBattleBgm(project_->tools()->loadedBattleBgm()); });
    connect(battleBgmRetail_, &QPushButton::clicked, this,
            [this] { setBattleBgm(BattleBgmSettings{}); });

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
ToolsEditor::~ToolsEditor() {
    stopBattleBgmAudition();
}
void ToolsEditor::hideEvent(QHideEvent *event) {
    stopBattleBgmAudition();
    QWidget::hideEvent(event);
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
    }
    {
        const bool avail = settings.battleBgmAvailable();
        const auto &bgm = settings.battleBgm();
        for (int i = 0; i < 6; ++i) {
            const QSignalBlocker b(battleBgmBoxes_[i]);
            const int track = bgm.*(kBattleBgmSlots[i].member);
            const int idx = battleBgmBoxes_[i]->findData(track);
            if (idx >= 0) battleBgmBoxes_[i]->setCurrentIndex(idx);
            battleBgmBoxes_[i]->setEnabled(avail);
            battleBgmPlay_[i]->setEnabled(avail);
        }
        battleBgmRestore_->setEnabled(avail && bgm != settings.loadedBattleBgm());
        battleBgmRetail_->setEnabled(avail && !bgm.isDefault());
        battleBgmNotice_->setText(
            avail ? "Changes the track played by battle_play_bgm for each battle category. "
                    "Tracks marked (empty) are unused slots in the retail ROM."
                  : "Requires US revision zero.");
        if (battleBgmBugfixNote_) {
            const bool fix415 =
                avail && settings.bugfixes().isEnabled("boss_bgm_table_pair_bounds");
            battleBgmBugfixNote_->setVisible(avail);
            battleBgmBugfixNote_->setStyleSheet(fix415 ? "QLabel { color: #2f6b2f; }" : QString{});
            battleBgmBugfixNote_->setText(
                fix415 ? "Bugfix 4.15 active: Boss Group B plays for all intended mid-boss classes "
                         "(fixing the missing vanilla roster checks)."
                       : "Vanilla note: Boss Group B omits several intended boss classes due to a "
                         "retail dispatch bug. Enable Bugfix 4.15 in Tools -> Bugfixes to fix.");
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
void ToolsEditor::setBattleBgm(const BattleBgmSettings &next) {
    if (!project_->tools()->battleBgmAvailable() || project_->tools()->battleBgm() == next)
        return;
    undo_->push(new BattleBgmCommand(project_, next));
}
void ToolsEditor::stopBattleBgmAudition() {
    if (bgmOutput_) bgmOutput_->stop();
    if (bgmSession_) bgmSession_->stopAll();
    if (playingBattleSlot_ >= 0 && playingBattleSlot_ < 6 && battleBgmPlay_[playingBattleSlot_])
        battleBgmPlay_[playingBattleSlot_]->setText("Play");
    playingBattleSlot_ = -1;
}
void ToolsEditor::toggleBattleBgmAudition(int slot) {
    if (slot < 0 || slot >= 6) return;
    if (playingBattleSlot_ == slot) {
        stopBattleBgmAudition();
        return;
    }
    stopBattleBgmAudition();
    const int songId = battleBgmBoxes_[slot]->currentData().toInt();
    try {
        if (!bgmOutput_) bgmOutput_ = std::make_unique<SoundOutput>(this);
        if (!bgmSession_) bgmSession_ = std::make_shared<LibmusAudioSession>(project_->rom());
        bgmSession_->stopAll();
        bgmSession_->playSong(songId);
        playingBattleSlot_ = slot;
        battleBgmPlay_[slot]->setText("Stop");
        auto session = bgmSession_;
        bgmOutput_->startStream([session](int ticks) { return session->stepTicks(ticks); }, 3);
    } catch (const Error &e) {
        stopBattleBgmAudition();
        QMessageBox::warning(this, "Battle music audition", QString::fromUtf8(e.what()));
    }
}
} // namespace lordly
