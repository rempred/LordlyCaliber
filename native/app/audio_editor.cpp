#include "app/audio_editor.h"
#include "app/bugfix_note.h"
#include "app/content_refresh.h"
#include "app/game_rules_editor.h"
#include "app/sound_output.h"
#include "app/view_position.h"
#include "engine/audio_export.h"
#include "engine/custom_music.h"
#include "engine/midi_to_libmus.h"
#include "engine/sound_preview.h"
#include "engine/vadpcm_encoder.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHideEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QtConcurrent>
#include <algorithm>

namespace lordly {
namespace {

struct BattleSlotMeta {
    const char *key;
    const char *label;
    int BattleBgmSettings::*member;
    int retailDefault;
};

constexpr BattleSlotMeta kBattleSlots[6]{
    {"normal", "Normal battle", &BattleBgmSettings::normal, BattleBgmSettings::defaultNormal},
    {"legion", "Legion battle", &BattleBgmSettings::legion, BattleBgmSettings::defaultLegion},
    {"bossFallback", "Boss battle (default)", &BattleBgmSettings::bossFallback, BattleBgmSettings::defaultBossFallback},
    {"bossGroupA", "Boss battle (group A)", &BattleBgmSettings::bossGroupA, BattleBgmSettings::defaultBossGroupA},
    {"bossGroupB", "Boss battle (group B)", &BattleBgmSettings::bossGroupB, BattleBgmSettings::defaultBossGroupB},
    {"finalBoss", "Final boss battle", &BattleBgmSettings::finalBoss, BattleBgmSettings::defaultFinalBoss},
};

struct SituationSlotMeta {
    const char *key;
    const char *label;
    int group; // 0 = Title & Menus, 1 = Stage Outcomes, 2 = Battle Outcomes
    int SituationBgmSettings::*member;
    int retailDefault;
};

constexpr SituationSlotMeta kSituationSlots[14]{
    {"introLogo", "Intro logo chime", 0, &SituationBgmSettings::introLogo, SituationBgmSettings::defaultIntroLogo},
    {"titleScreen", "Title screen", 0, &SituationBgmSettings::titleScreen, SituationBgmSettings::defaultTitleScreen},
    {"prologue", "Opening prologue", 0, &SituationBgmSettings::prologue, SituationBgmSettings::defaultPrologue},
    {"newGameMenu", "New game / questions menu", 0, &SituationBgmSettings::newGameMenu, SituationBgmSettings::defaultNewGameMenu},
    {"saveLoadMenu", "Save / load menu", 0, &SituationBgmSettings::saveLoadMenu, SituationBgmSettings::defaultSaveLoadMenu},
    {"worldMap", "World map", 0, &SituationBgmSettings::worldMap, SituationBgmSettings::defaultWorldMap},
    {"organizeAndReport", "Organize and Warren Report", 0, &SituationBgmSettings::organizeAndReport, SituationBgmSettings::defaultOrganizeAndReport},
    {"shopAndChurch", "Town shop and Church", 0, &SituationBgmSettings::shopAndChurch, SituationBgmSettings::defaultShopAndChurch},
    {"classDemo", "Class introduction demo", 0, &SituationBgmSettings::classDemo, SituationBgmSettings::defaultClassDemo},
    {"chapterCard", "Chapter title card", 0, &SituationBgmSettings::chapterCard, SituationBgmSettings::defaultChapterCard},
    {"stageVictory", "Stage victory", 1, &SituationBgmSettings::stageVictory, SituationBgmSettings::defaultStageVictory},
    {"stageDefeat", "Stage defeat / Game Over", 1, &SituationBgmSettings::stageDefeat, SituationBgmSettings::defaultStageDefeat},
    {"battleVictory", "Battle victory", 2, &SituationBgmSettings::battleVictory, SituationBgmSettings::defaultBattleVictory},
    {"battleDefeat", "Battle defeat / draw", 2, &SituationBgmSettings::battleDefeat, SituationBgmSettings::defaultBattleDefeat},
};

class BattleBgmUndoCommand final : public GameRuleUndoCommand {
  public:
    BattleBgmUndoCommand(Project *project, const BattleBgmSettings &next)
        : GameRuleUndoCommand("Change battle music"), project_(project),
          before_(project->tools()->battleBgm()), after_(next) {}
    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

  private:
    void apply(const BattleBgmSettings &v) {
        auto s = project_->tools()->json();
        s["battleBgm"] = v.json();
        project_->setTools(s);
    }
    Project *project_;
    BattleBgmSettings before_, after_;
};

class SituationBgmUndoCommand final : public GameRuleUndoCommand {
  public:
    SituationBgmUndoCommand(Project *project, const SituationBgmSettings &next)
        : GameRuleUndoCommand("Change global music assignment"), project_(project),
          before_(project->tools()->situationBgm()), after_(next) {}
    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

  private:
    void apply(const SituationBgmSettings &v) {
        auto s = project_->tools()->json();
        s["situationBgm"] = v.json();
        project_->setTools(s);
    }
    Project *project_;
    SituationBgmSettings before_, after_;
};

class CustomMusicUndoCommand final : public DomainUndoCommand {
  public:
    CustomMusicUndoCommand(Project *project, const QJsonObject &before, const QJsonObject &after,
                           const QString &label)
        : DomainUndoCommand(label, Domain::GameRules | Domain::Scenarios), project_(project),
          before_(before), after_(after) {}
    void undo() override { project_->setCustomMusic(before_); }
    void redo() override { project_->setCustomMusic(after_); }

  private:
    Project *project_;
    QJsonObject before_, after_;
};

class ScenarioBgmUndoCommand final : public DomainUndoCommand {
  public:
    ScenarioBgmUndoCommand(Project *project, const QString &label, const QJsonObject &before,
                           const QJsonObject &after)
        : DomainUndoCommand(label, Domain::Scenarios), project_(project),
          before_(before), after_(after) {}
    void undo() override { project_->setScenarios(before_); }
    void redo() override { project_->setScenarios(after_); }

  private:
    Project *project_;
    QJsonObject before_, after_;
};

QString formatDuration(int ms) {
    const int sec = std::max(0, ms / 1000);
    return QString("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0'));
}

QString formatSize(quint64 bytes) {
    if (bytes >= 1024ULL * 1024ULL)
        return QString("%1 MiB").arg(double(bytes) / (1024.0 * 1024.0), 0, 'f', 2);
    if (bytes >= 1024ULL)
        return QString("%1 KiB").arg((bytes + 1023ULL) / 1024ULL);
    return QString("%1 B").arg(bytes);
}

bool askWavExportOptions(QWidget *parent, const QString &title, WavExportOptions &opts) {
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setMinimumWidth(420);
    auto *layout = new QVBoxLayout(&dlg);
    auto *help = new QLabel(
        "Exports lossless 16-bit signed stereo PCM WAV audio rendered directly through OB64's "
        "native audio engine. Looping tracks run for the chosen loop count plus a smooth fade-out; "
        "one-shot fanfares stop cleanly at their natural tail.");
    help->setWordWrap(true);
    layout->addWidget(help);

    auto *form = new QFormLayout;
    auto *rateBox = new QComboBox;
    rateBox->addItem("32,000 Hz (Native N64 lossless)", 32000);
    rateBox->addItem("44,100 Hz (CD standard)", 44100);
    rateBox->addItem("48,000 Hz (Studio / video)", 48000);
    rateBox->setCurrentIndex(std::max(0, rateBox->findData(opts.sampleRate)));
    form->addRow("Sample rate", rateBox);

    auto *loopsSpin = new QSpinBox;
    loopsSpin->setRange(1, 5);
    loopsSpin->setValue(opts.loops);
    form->addRow("Loop count (looping tracks)", loopsSpin);

    auto *fadeSpin = new QSpinBox;
    fadeSpin->setRange(0, 15);
    fadeSpin->setSuffix(" s");
    fadeSpin->setValue(opts.fadeSeconds);
    form->addRow("Fade-out duration", fadeSpin);
    layout->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Export WAV");
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);

    if (dlg.exec() != QDialog::Accepted)
        return false;
    opts.sampleRate = rateBox->currentData().toInt();
    opts.loops = loopsSpin->value();
    opts.fadeSeconds = fadeSpin->value();
    return true;
}

} // namespace

AudioEditor::AudioEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                         std::function<void(const EditLocation &)> navigate, QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)),
      navigate_(std::move(navigate)) {
    setObjectName("audioEditor");
    project_->loadTools();
    project_->loadCustomMusic();
    project_->loadScenarios();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(6);

    // Top bar: Master Music Volume + Live Audition Transport
    auto *topRow = new QHBoxLayout;
    bgmVolumeRules_ = new GameRulesEditor(project_, undo_, changed_, {"bgmVolume"});
    bgmVolumeRules_->setObjectName("audioVolumeRules");
    topRow->addWidget(bgmVolumeRules_, 1);

    auto *transportBox = new QGroupBox("Audition player");
    auto *transportLayout = new QVBoxLayout(transportBox);
    auto *transportControls = new QHBoxLayout;
    nowPlayingLabel_ = new QLabel("Stopped");
    nowPlayingLabel_->setObjectName("audioNowPlaying");
    nowPlayingLabel_->setMinimumWidth(220);
    elapsedLabel_ = new QLabel("0:00");
    elapsedLabel_->setObjectName("audioElapsed");
    transportPlayStop_ = new QPushButton("Stop");
    transportPlayStop_->setObjectName("audioTransportStop");
    transportPlayStop_->setEnabled(false);
    auditionVolume_ = new QSlider(Qt::Horizontal);
    auditionVolume_->setObjectName("audioAuditionVolume");
    auditionVolume_->setRange(0, 100);
    auditionVolume_->setValue(80);
    auditionVolume_->setFixedWidth(96);
    transportControls->addWidget(nowPlayingLabel_, 1);
    transportControls->addWidget(elapsedLabel_);
    transportControls->addWidget(transportPlayStop_);
    transportControls->addWidget(new QLabel("Vol"));
    transportControls->addWidget(auditionVolume_);
    transportLayout->addLayout(transportControls);

    romBudgetLabel_ = new QLabel;
    romBudgetLabel_->setObjectName("audioRomBudget");
    romBudgetLabel_->setStyleSheet("color: #6b5b45;");
    transportLayout->addWidget(romBudgetLabel_);
    topRow->addWidget(transportBox, 1);
    root->addLayout(topRow);

    connect(transportPlayStop_, &QPushButton::clicked, this, [this] { stopAudition(); });
    connect(auditionVolume_, &QSlider::valueChanged, this, [this](int v) {
        if (soundOutput_)
            soundOutput_->setVolume(double(v) / 100.0);
    });
    elapsedTimer_ = new QTimer(this);
    elapsedTimer_->setInterval(250);
    connect(elapsedTimer_, &QTimer::timeout, this, &AudioEditor::updateTransportUi);

    tabs_ = new QTabWidget;
    tabs_->setObjectName("audioWorkspaceTabs");
    root->addWidget(tabs_, 1);

    // === Tab 1: Track Library & Export ===
    auto *libPage = new QWidget;
    auto *libLayout = new QVBoxLayout(libPage);
    auto *libBar = new QHBoxLayout;
    trackSearch_ = new QLineEdit;
    trackSearch_->setObjectName("audioTrackSearch");
    trackSearch_->setPlaceholderText("Filter tracks by ID, name, source, or usage...");
    trackSearch_->setClearButtonEnabled(true);
    auto *uploadWavBtn = new QPushButton("+ Add Track (WAV)...");
    uploadWavBtn->setObjectName("audioUploadWav");
    uploadWavBtn->setToolTip("Add a new custom WAV track (up to 62 extra slots, 66 to 127) or replace a retail track.");
    auto *uploadMidiBtn = new QPushButton("+ Add Track (MIDI)...");
    uploadMidiBtn->setObjectName("audioUploadMidi");
    uploadMidiBtn->setToolTip("Add a new custom MIDI track (up to 62 extra slots, 66 to 127) or replace a retail track.");
    auto *exportAllBtn = new QPushButton("Export All WAV...");
    exportAllBtn->setObjectName("audioExportAllWav");
    libBar->addWidget(trackSearch_, 1);
    libBar->addWidget(uploadWavBtn);
    libBar->addWidget(uploadMidiBtn);
    libBar->addWidget(exportAllBtn);
    libLayout->addLayout(libBar);

    auto *libSplit = new QSplitter;
    trackTable_ = new QTableWidget(0, 5);
    trackTable_->setObjectName("audioTrackTable");
    trackTable_->setHorizontalHeaderLabels({"ID", "Track", "Source", "Details", "Context"});
    trackTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    trackTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    trackTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    trackTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    trackTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    trackTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    trackTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    trackTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    trackTable_->verticalHeader()->setVisible(false);
    libSplit->addWidget(trackTable_);

    auto *detailPane = new QWidget;
    detailPane->setMinimumWidth(340);
    auto *detailLayout = new QVBoxLayout(detailPane);
    trackTitle_ = new QLabel("Select a track");
    auto titleFont = trackTitle_->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 1);
    trackTitle_->setFont(titleFont);
    trackTitle_->setWordWrap(true);
    detailLayout->addWidget(trackTitle_);

    trackMeta_ = new QLabel;
    trackMeta_->setWordWrap(true);
    trackMeta_->setStyleSheet("color: #6b5b45;");
    detailLayout->addWidget(trackMeta_);

    auto *actRow1 = new QHBoxLayout;
    trackPlayBtn_ = new QPushButton("Play");
    trackPlayBtn_->setObjectName("audioTrackPlay");
    trackExportBtn_ = new QPushButton("Export WAV...");
    trackExportBtn_->setObjectName("audioTrackExportWav");
    actRow1->addWidget(trackPlayBtn_);
    actRow1->addWidget(trackExportBtn_);
    detailLayout->addLayout(actRow1);

    auto *actRow2 = new QHBoxLayout;
    trackReplaceWavBtn_ = new QPushButton("Replace with WAV...");
    trackReplaceWavBtn_->setObjectName("audioTrackReplaceWav");
    trackReplaceMidiBtn_ = new QPushButton("Replace with MIDI...");
    trackReplaceMidiBtn_->setObjectName("audioTrackReplaceMidi");
    actRow2->addWidget(trackReplaceWavBtn_);
    actRow2->addWidget(trackReplaceMidiBtn_);
    detailLayout->addLayout(actRow2);

    trackRemoveCustomBtn_ = new QPushButton("Restore retail track");
    trackRemoveCustomBtn_->setObjectName("audioTrackRemoveCustom");
    detailLayout->addWidget(trackRemoveCustomBtn_);

    customPropsBox_ = new QGroupBox("Custom track settings");
    auto *cpForm = new QFormLayout(customPropsBox_);
    customNameEdit_ = new QLineEdit;
    customNameEdit_->setObjectName("audioCustomName");
    customNameEdit_->setMaxLength(64);
    customVolumeSpin_ = new QSpinBox;
    customVolumeSpin_->setObjectName("audioCustomVolume");
    customVolumeSpin_->setRange(0, 150);
    customVolumeSpin_->setSuffix(" %");
    customApplyBtn_ = new QPushButton("Apply settings");
    customApplyBtn_->setObjectName("audioCustomApply");
    cpForm->addRow("Track name", customNameEdit_);
    cpForm->addRow("Volume", customVolumeSpin_);
    cpForm->addRow(customApplyBtn_);
    customPropsBox_->hide();
    detailLayout->addWidget(customPropsBox_);

    auto *usageBox = new QGroupBox("Where used (double-click to open)");
    auto *usageLayout = new QVBoxLayout(usageBox);
    usageList_ = new QListWidget;
    usageList_->setObjectName("audioTrackUsage");
    usageLayout->addWidget(usageList_);
    detailLayout->addWidget(usageBox, 1);

    libSplit->addWidget(detailPane);
    libSplit->setSizes({760, 400});
    libLayout->addWidget(libSplit, 1);
    tabs_->addTab(libPage, "Track Library and Export");

    // === Tab 2: Music by Situation ===
    auto *sitScroll = new QScrollArea;
    sitScroll->setObjectName("audioSituationsTab");
    sitScroll->setWidgetResizable(true);
    auto *sitContent = new QWidget;
    auto *sitLayout = new QVBoxLayout(sitContent);

    auto *sitHelp = new QLabel(
        "Assign any retail track (0 to 65) or uploaded custom track (66 to 127) to every major "
        "game situation. All assignments compile into shifted C and remain 4 MiB Stock N64 compatible.");
    sitHelp->setWordWrap(true);
    sitLayout->addWidget(sitHelp);

    QGroupBox *sitGroups[3]{
        new QGroupBox("Title, Menus, and World Map"),
        new QGroupBox("Stage Outcomes"),
        new QGroupBox("Battles and Battle Outcomes"),
    };
    sitGroups[2]->setObjectName("battleBgmGroup");
    QFormLayout *sitForms[3]{
        new QFormLayout(sitGroups[0]),
        new QFormLayout(sitGroups[1]),
        new QFormLayout(sitGroups[2]),
    };

    for (int i = 0; i < 14; ++i) {
        const auto &meta = kSituationSlots[i];
        auto *row = new QWidget;
        auto *rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        situationBoxes_[i] = new QComboBox;
        situationBoxes_[i]->setObjectName(QString("situationBgm_%1").arg(meta.key));
        situationPlayBtns_[i] = new QPushButton("Play");
        situationPlayBtns_[i]->setObjectName(QString("situationBgmPlay_%1").arg(meta.key));
        auto *resetBtn = new QPushButton("Reset");
        rl->addWidget(situationBoxes_[i], 1);
        rl->addWidget(situationPlayBtns_[i]);
        rl->addWidget(resetBtn);
        sitForms[meta.group]->addRow(meta.label, row);

        connect(situationBoxes_[i], &QComboBox::currentIndexChanged, this, [this, i] {
            if (loading_ || !project_->tools()->situationBgmAvailable())
                return;
            auto next = project_->tools()->situationBgm();
            next.*(kSituationSlots[i].member) = situationBoxes_[i]->currentData().toInt();
            setSituationBgm(next);
        });
        connect(situationPlayBtns_[i], &QPushButton::clicked, this, [this, i] {
            toggleTrackAudition(situationBoxes_[i]->currentData().toInt());
        });
        connect(resetBtn, &QPushButton::clicked, this, [this, i] {
            if (!project_->tools()->situationBgmAvailable())
                return;
            auto next = project_->tools()->situationBgm();
            next.*(kSituationSlots[i].member) = kSituationSlots[i].retailDefault;
            setSituationBgm(next);
        });
    }

    for (int i = 0; i < 6; ++i) {
        const auto &meta = kBattleSlots[i];
        auto *row = new QWidget;
        auto *rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        battleBoxes_[i] = new QComboBox;
        battleBoxes_[i]->setObjectName(QString("battleBgm_%1").arg(meta.key));
        battlePlayBtns_[i] = new QPushButton("Play");
        battlePlayBtns_[i]->setObjectName(QString("battleBgmPlay_%1").arg(meta.key));
        auto *resetBtn = new QPushButton("Reset");
        rl->addWidget(battleBoxes_[i], 1);
        rl->addWidget(battlePlayBtns_[i]);
        rl->addWidget(resetBtn);
        // Insert the 6 battle categories at top of the Battles group (before battleVictory / battleDefeat).
        sitForms[2]->insertRow(i, meta.label, row);

        connect(battleBoxes_[i], &QComboBox::currentIndexChanged, this, [this, i] {
            if (loading_ || !project_->tools()->battleBgmAvailable())
                return;
            auto next = project_->tools()->battleBgm();
            next.*(kBattleSlots[i].member) = battleBoxes_[i]->currentData().toInt();
            setBattleBgm(next);
        });
        connect(battlePlayBtns_[i], &QPushButton::clicked, this, [this, i] {
            toggleTrackAudition(battleBoxes_[i]->currentData().toInt());
        });
        connect(resetBtn, &QPushButton::clicked, this, [this, i] {
            if (!project_->tools()->battleBgmAvailable())
                return;
            auto next = project_->tools()->battleBgm();
            next.*(kBattleSlots[i].member) = kBattleSlots[i].retailDefault;
            setBattleBgm(next);
        });
    }

    battleBugfixNote_ = new QLabel;
    battleBugfixNote_->setObjectName("battleBgmBugfixNote");
    battleBugfixNote_->setWordWrap(true);
    sitForms[2]->addRow(battleBugfixNote_);

    for (int g = 0; g < 3; ++g)
        sitLayout->addWidget(sitGroups[g]);

    auto *sitButtons = new QHBoxLayout;
    situationsRestoreBtn_ = new QPushButton("Restore loaded assignments");
    situationsRestoreBtn_->setObjectName("battleBgmRestore");
    situationsRetailBtn_ = new QPushButton("Reset all 20 situations to retail");
    situationsRetailBtn_->setObjectName("battleBgmRetail");
    sitButtons->addWidget(situationsRestoreBtn_);
    sitButtons->addWidget(situationsRetailBtn_);
    sitButtons->addStretch();
    sitLayout->addLayout(sitButtons);

    situationsNotice_ = new QLabel;
    situationsNotice_->setObjectName("battleBgmNotice");
    situationsNotice_->setWordWrap(true);
    sitLayout->addWidget(situationsNotice_);
    sitLayout->addStretch();

    sitScroll->setWidget(sitContent);
    tabs_->addTab(sitScroll, "Music by Situation");

    // === Tab 3: Scenario Stage Music ===
    auto *scenPage = new QWidget;
    auto *scenLayout = new QVBoxLayout(scenPage);
    auto *scenBar = new QHBoxLayout;
    scenarioSearch_ = new QLineEdit;
    scenarioSearch_->setObjectName("audioScenarioSearch");
    scenarioSearch_->setPlaceholderText("Filter scenarios by key or name...");
    scenarioSearch_->setClearButtonEnabled(true);
    auto *resetAllScenBtn = new QPushButton("Reset all scenarios to retail");
    resetAllScenBtn->setObjectName("audioScenariosResetAll");
    scenBar->addWidget(scenarioSearch_, 1);
    scenBar->addWidget(resetAllScenBtn);
    scenLayout->addLayout(scenBar);

    scenarioTable_ = new QTableWidget(0, 5);
    scenarioTable_->setObjectName("audioScenarioTable");
    scenarioTable_->setHorizontalHeaderLabels({"Key", "Scenario", "Stage Music Track", "Audition", "Actions"});
    scenarioTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    scenarioTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    scenarioTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    scenarioTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    scenarioTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    scenarioTable_->verticalHeader()->setVisible(false);
    scenarioTable_->setSelectionMode(QAbstractItemView::NoSelection);
    scenLayout->addWidget(scenarioTable_, 1);
    tabs_->addTab(scenPage, "Scenario Stage Music");

    // Signal wiring
    connect(trackSearch_, &QLineEdit::textChanged, this, [this] { refreshTrackTable(); });
    connect(trackTable_, &QTableWidget::currentCellChanged, this, [this] { refreshTrackDetails(); });
    connect(trackTable_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (auto *item = trackTable_->item(row, 0))
            toggleTrackAudition(item->data(Qt::UserRole).toInt());
    });
    connect(trackPlayBtn_, &QPushButton::clicked, this, [this] {
        const int id = selectedTrackId();
        if (id >= 0) toggleTrackAudition(id);
    });
    connect(trackExportBtn_, &QPushButton::clicked, this, [this] {
        const int id = selectedTrackId();
        if (id >= 0) openExportSingleDialog(id);
    });
    connect(exportAllBtn, &QPushButton::clicked, this, [this] { openExportAllDialog(); });
    connect(uploadWavBtn, &QPushButton::clicked, this, [this] { openUploadWavDialog(-1); });
    connect(uploadMidiBtn, &QPushButton::clicked, this, [this] { openUploadMidiDialog(-1); });
    connect(trackReplaceWavBtn_, &QPushButton::clicked, this, [this] {
        const int id = selectedTrackId();
        if (id >= 0) openUploadWavDialog(id);
    });
    connect(trackReplaceMidiBtn_, &QPushButton::clicked, this, [this] {
        const int id = selectedTrackId();
        if (id >= 0) openUploadMidiDialog(id);
    });
    connect(trackRemoveCustomBtn_, &QPushButton::clicked, this, [this] {
        const int id = selectedTrackId();
        if (id >= 0) removeCustomTrack(id);
    });
    connect(customApplyBtn_, &QPushButton::clicked, this, [this] {
        const int id = selectedTrackId();
        if (id < 0 || !project_->customMusic() || !project_->customMusic()->contains(id))
            return;
        auto next = *project_->customMusic();
        auto entry = *next.track(id);
        entry.name = customNameEdit_->text().trimmed();
        if (entry.name.isEmpty())
            entry.name = QString("Custom Track %1").arg(id);
        entry.volume = customVolumeSpin_->value();
        next.setTrack(entry);
        setCustomMusic(next, "Edit custom track settings");
    });
    connect(usageList_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (!item) return;
        const QString kind = item->data(Qt::UserRole).toString();
        const int targetId = item->data(Qt::UserRole + 1).toInt();
        if (kind == "situation") {
            tabs_->setCurrentIndex(1);
        } else if (kind == "scenario" && navigate_) {
            navigate_({"scenarios", targetId});
        } else if (kind == "scene" && navigate_) {
            navigate_({"scene", targetId});
        }
    });
    connect(situationsRestoreBtn_, &QPushButton::clicked, this, [this] {
        if (!project_->tools()->battleBgmAvailable()) return;
        undo_->beginMacro("Restore loaded music assignments");
        setBattleBgm(project_->tools()->loadedBattleBgm());
        setSituationBgm(project_->tools()->loadedSituationBgm());
        undo_->endMacro();
    });
    connect(situationsRetailBtn_, &QPushButton::clicked, this, [this] {
        if (!project_->tools()->battleBgmAvailable()) return;
        undo_->beginMacro("Reset all music assignments to retail");
        setBattleBgm(BattleBgmSettings{});
        setSituationBgm(SituationBgmSettings{});
        undo_->endMacro();
    });
    connect(scenarioSearch_, &QLineEdit::textChanged, this, [this] { refreshScenarios(); });
    connect(resetAllScenBtn, &QPushButton::clicked, this, [this] {
        if (!project_->scenarios() || project_->rom().revision() != 0)
            return;
        auto next = *project_->scenarios();
        bool any = false;
        for (const auto &s : project_->scenarios()->entries()) {
            const int orig = project_->scenarios()->original(s.key).bgmTrack;
            if (orig >= 0 && s.bgmTrack != orig) {
                next.setBgmTrack(s.key, orig);
                any = true;
            }
        }
        if (any) {
            undo_->push(new ScenarioBgmUndoCommand(
                project_, "Reset all scenario stage music to retail",
                project_->scenarios()->json(), next.json()));
        }
    });

    watchProjectChanges(undo_, this, Domain::GameRules | Domain::Scenarios | Domain::Scenes,
                        [this](const ProjectChangeSet &) {
                            refresh();
                            if (changed_) changed_();
                        });
    refresh();
}

AudioEditor::~AudioEditor() {
    stopAudition();
}

void AudioEditor::hideEvent(QHideEvent *event) {
    stopAudition();
    QWidget::hideEvent(event);
}

QWidget *AudioEditor::ruleField(const QString &key) const {
    return bgmVolumeRules_ ? bgmVolumeRules_->field(key) : nullptr;
}

void AudioEditor::selectTrack(int songId) {
    tabs_->setCurrentIndex(0);
    for (int r = 0; r < trackTable_->rowCount(); ++r) {
        if (trackTable_->item(r, 0)->data(Qt::UserRole).toInt() == songId) {
            trackTable_->setCurrentCell(r, 0);
            trackTable_->scrollToItem(trackTable_->item(r, 0));
            return;
        }
    }
}

int AudioEditor::selectedTrackId() const {
    const int row = trackTable_->currentRow();
    if (row < 0 || !trackTable_->item(row, 0))
        return -1;
    return trackTable_->item(row, 0)->data(Qt::UserRole).toInt();
}

void AudioEditor::populateTrackCombo(QComboBox *box, int selectedTrack) const {
    const QSignalBlocker block(box);
    box->clear();
    const auto *cm = project_->customMusic() ? &*project_->customMusic() : nullptr;
    for (const auto &song : songCatalog()) {
        if (cm && cm->contains(song.id)) {
            const auto *e = cm->track(song.id);
            box->addItem(QString("%1. %2 (Custom)").arg(song.id).arg(e->name), song.id);
        } else {
            const QString text = song.empty
                                     ? QString("%1. %2 (empty)").arg(song.id).arg(song.name)
                                     : QString("%1. %2").arg(song.id).arg(song.name);
            box->addItem(text, song.id);
        }
    }
    if (cm) {
        for (auto it = cm->tracks().cbegin(); it != cm->tracks().cend(); ++it) {
            if (it.key() >= CustomMusicLibrary::firstAddedSlot) {
                box->addItem(QString("%1. %2 (Custom)").arg(it.key()).arg(it.value().name), it.key());
            }
        }
    }
    int idx = box->findData(selectedTrack);
    if (idx < 0 && selectedTrack >= 0) {
        box->addItem(QString("%1. Track %1").arg(selectedTrack), selectedTrack);
        idx = box->count() - 1;
    }
    if (idx >= 0)
        box->setCurrentIndex(idx);
}

void AudioEditor::refresh() {
    const ViewPosition keep(this);
    loading_ = true;
    const quint64 customBytes = project_->customMusic() ? project_->customMusic()->totalPayloadBytes() : 0;
    const int customCount = project_->customMusic() ? int(project_->customMusic()->tracks().size()) : 0;
    int addedSlotCount = 0;
    if (project_->customMusic()) {
        for (auto it = project_->customMusic()->tracks().cbegin(); it != project_->customMusic()->tracks().cend(); ++it)
            if (it.key() >= CustomMusicLibrary::firstAddedSlot)
                ++addedSlotCount;
    }
    const int maxAddedSlots = CustomMusicLibrary::maxSlots - CustomMusicLibrary::firstAddedSlot;
    const quint64 romBudget = 24ULL * 1024ULL * 1024ULL; // 40 MiB retail -> 64 MiB max N64 cart
    romBudgetLabel_->setText(
        customCount == 0
            ? QString("Custom audio: none · %1 new track slots (66 to 127) available + 66 replaceable retail slots (4 MiB Stock N64 compatible)")
                  .arg(maxAddedSlots)
            : QString("Custom audio: %1 track(s) (%2/%3 new slots 66 to 127 used), %4 of ~%5 MiB tail (4 MiB Stock N64 compatible)")
                  .arg(customCount)
                  .arg(addedSlotCount)
                  .arg(maxAddedSlots)
                  .arg(formatSize(customBytes))
                  .arg(romBudget / (1024ULL * 1024ULL)));

    refreshTrackTable();
    refreshSituations();
    refreshScenarios();
    loading_ = false;
    refreshTrackDetails();
    updateTransportUi();
}

void AudioEditor::refreshTrackTable() {
    const int prevId = selectedTrackId();
    const QString filter = trackSearch_ ? trackSearch_->text().trimmed() : QString();
    const auto *cm = project_->customMusic() ? &*project_->customMusic() : nullptr;

    struct RowData {
        int id = 0;
        QString name;
        QString source;
        QString details;
        QString context;
    };
    QVector<RowData> rows;
    for (const auto &s : songCatalog()) {
        RowData r;
        r.id = s.id;
        r.context = s.context;
        if (cm && cm->contains(s.id)) {
            const auto *e = cm->track(s.id);
            r.name = e->name;
            r.source = e->kind == CustomTrackKind::VadpcmStream ? "Replaced (WAV)" : "Replaced (MIDI)";
            r.details = QString("%1, %2").arg(formatDuration(e->durationMs), formatSize(quint64(e->payload.size())));
        } else {
            r.name = s.name;
            r.source = s.empty ? "Empty" : "Retail";
            r.details = s.empty ? "Unused slot" : "Native libmus";
        }
        if (filter.isEmpty() || QString::number(r.id).contains(filter, Qt::CaseInsensitive) ||
            r.name.contains(filter, Qt::CaseInsensitive) || r.source.contains(filter, Qt::CaseInsensitive) ||
            r.context.contains(filter, Qt::CaseInsensitive))
            rows.append(r);
    }
    if (cm) {
        for (auto it = cm->tracks().cbegin(); it != cm->tracks().cend(); ++it) {
            if (it.key() < CustomMusicLibrary::firstAddedSlot)
                continue;
            const auto &e = it.value();
            RowData r;
            r.id = e.slot;
            r.name = e.name;
            r.source = e.kind == CustomTrackKind::VadpcmStream ? "Custom WAV" : "Custom MIDI";
            r.details = QString("%1, %2").arg(formatDuration(e.durationMs), formatSize(quint64(e.payload.size())));
            r.context = e.kind == CustomTrackKind::VadpcmStream
                            ? QString("%1 Hz %2%3")
                                  .arg(e.sampleRate)
                                  .arg(e.stereo ? "Stereo" : "Mono")
                                  .arg(e.loop ? ", Loop" : ", One-shot")
                            : QString("Native OB64 Bank%1").arg(e.loop ? ", Loop" : ", One-shot");
            if (filter.isEmpty() || QString::number(r.id).contains(filter, Qt::CaseInsensitive) ||
                r.name.contains(filter, Qt::CaseInsensitive) || r.source.contains(filter, Qt::CaseInsensitive) ||
                r.context.contains(filter, Qt::CaseInsensitive))
                rows.append(r);
        }
    }

    const QSignalBlocker block(trackTable_);
    trackTable_->setRowCount(rows.size());
    int selectRow = 0;
    for (int i = 0; i < rows.size(); ++i) {
        const auto &r = rows[i];
        auto *idItem = new QTableWidgetItem(QString("%1").arg(r.id, 2, 10, QChar('0')));
        idItem->setData(Qt::UserRole, r.id);
        trackTable_->setItem(i, 0, idItem);
        trackTable_->setItem(i, 1, new QTableWidgetItem(r.name));
        trackTable_->setItem(i, 2, new QTableWidgetItem(r.source));
        trackTable_->setItem(i, 3, new QTableWidgetItem(r.details));
        trackTable_->setItem(i, 4, new QTableWidgetItem(r.context));
        if (r.id == prevId)
            selectRow = i;
    }
    if (trackTable_->rowCount() > 0)
        trackTable_->setCurrentCell(selectRow, 0);
}

void AudioEditor::refreshTrackDetails() {
    const int id = selectedTrackId();
    const bool rev0 = project_->rom().revision() == 0;
    if (id < 0) {
        trackTitle_->setText("Select a track");
        trackMeta_->clear();
        trackPlayBtn_->setEnabled(false);
        trackExportBtn_->setEnabled(false);
        trackReplaceWavBtn_->setEnabled(false);
        trackReplaceMidiBtn_->setEnabled(false);
        trackRemoveCustomBtn_->setEnabled(false);
        customPropsBox_->hide();
        usageList_->clear();
        return;
    }

    const auto *cm = project_->customMusic() ? &*project_->customMusic() : nullptr;
    const auto *custom = cm ? cm->track(id) : nullptr;
    const auto &cat = songCatalog();
    const bool isRetailSlot = (id >= 0 && id < cat.size());
    const bool playable = custom != nullptr || (isRetailSlot && !cat[id].empty);

    if (custom) {
        trackTitle_->setText(QString("Track %1: %2").arg(id, 2, 10, QChar('0')).arg(custom->name));
        const QString kindStr = custom->kind == CustomTrackKind::VadpcmStream
                                    ? QString("VADPCM Cartridge Stream (%1 Hz, %2, %3)")
                                          .arg(custom->sampleRate)
                                          .arg(custom->stereo ? "Stereo" : "Mono")
                                          .arg(custom->loop ? "Looping" : "One-shot")
                                    : QString("Native libmus v2.15 MIDI (%1)")
                                          .arg(custom->loop ? "Looping" : "One-shot");
        trackMeta_->setText(QString("%1\nDuration: %2 | Payload: %3 | Slot: %4")
                                .arg(kindStr, formatDuration(custom->durationMs),
                                     formatSize(quint64(custom->payload.size())),
                                     isRetailSlot ? "Replaces retail slot" : "Added custom slot"));
        customPropsBox_->show();
        const QSignalBlocker bn(customNameEdit_), bv(customVolumeSpin_);
        customNameEdit_->setText(custom->name);
        customVolumeSpin_->setValue(custom->volume);
    } else if (isRetailSlot) {
        trackTitle_->setText(QString("Track %1: %2").arg(id, 2, 10, QChar('0')).arg(cat[id].name));
        trackMeta_->setText(cat[id].empty
                                ? "Empty retail ROM slot. You can fill this slot with a custom WAV or MIDI track."
                                : QString("Retail OB64 libmus track | Context: %1").arg(cat[id].context));
        customPropsBox_->hide();
    }

    trackPlayBtn_->setEnabled(rev0 && playable);
    trackPlayBtn_->setText(playingSongId_ == id ? "Stop" : "Play");
    trackExportBtn_->setEnabled(rev0 && playable);
    trackReplaceWavBtn_->setEnabled(rev0);
    trackReplaceMidiBtn_->setEnabled(rev0);
    trackRemoveCustomBtn_->setEnabled(rev0 && custom != nullptr);
    trackRemoveCustomBtn_->setText(isRetailSlot ? "Restore retail track" : "Remove custom track");

    refreshUsageList(id);
}

void AudioEditor::refreshUsageList(int songId) {
    usageList_->clear();
    if (project_->tools()) {
        const auto &b = project_->tools()->battleBgm();
        for (const auto &m : kBattleSlots) {
            if (b.*(m.member) == songId) {
                auto *it = new QListWidgetItem(QString("Situation: %1").arg(m.label), usageList_);
                it->setData(Qt::UserRole, "situation");
            }
        }
        const auto &s = project_->tools()->situationBgm();
        for (const auto &m : kSituationSlots) {
            if (s.*(m.member) == songId) {
                auto *it = new QListWidgetItem(QString("Situation: %1").arg(m.label), usageList_);
                it->setData(Qt::UserRole, "situation");
            }
        }
    }
    if (project_->scenarios()) {
        for (const auto &sc : project_->scenarios()->entries()) {
            if (sc.bgmTrack == songId) {
                auto *it = new QListWidgetItem(
                    QString("Scenario %1: %2").arg(sc.key).arg(sc.name), usageList_);
                it->setData(Qt::UserRole, "scenario");
                it->setData(Qt::UserRole + 1, sc.key);
            }
        }
    }
    if (project_->scenePrograms()) {
        const auto &progs = *project_->scenePrograms();
        for (const auto &sid : progs.scenes()) {
            const auto prog = progs.program(sid);
            bool uses = false;
            for (const auto &cmd : prog.commands) {
                if (cmd.opcode == 0x6e && cmd.operands.size() >= 3) {
                    const quint32 ctx = cmd.operands[0], mode = cmd.operands[1], trk = cmd.operands[2];
                    if ((ctx == 0 || ctx == 1) && mode == 0 && int(trk) == songId) {
                        uses = true;
                        break;
                    }
                }
            }
            if (uses) {
                const auto &res = progs.resource(sid);
                const int sel = res.selectors.isEmpty() ? -1 : res.selectors.first();
                auto *it = new QListWidgetItem(
                    QString("Cutscene: %1").arg(progs.displayName(sid)), usageList_);
                it->setData(Qt::UserRole, "scene");
                it->setData(Qt::UserRole + 1, sel);
            }
        }
    }
    if (usageList_->count() == 0)
        usageList_->addItem("Not directly assigned to any situation, scenario, or loaded cutscene.");
}

void AudioEditor::refreshSituations() {
    const auto &settings = *project_->tools();
    const bool avail = settings.battleBgmAvailable();
    const auto &battle = settings.battleBgm();
    const auto &sit = settings.situationBgm();

    for (int i = 0; i < 6; ++i) {
        populateTrackCombo(battleBoxes_[i], battle.*(kBattleSlots[i].member));
        battleBoxes_[i]->setEnabled(avail);
        battlePlayBtns_[i]->setEnabled(avail);
    }
    for (int i = 0; i < 14; ++i) {
        populateTrackCombo(situationBoxes_[i], sit.*(kSituationSlots[i].member));
        situationBoxes_[i]->setEnabled(avail);
        situationPlayBtns_[i]->setEnabled(avail);
    }

    const bool changedFromLoaded =
        (battle != settings.loadedBattleBgm() || sit != settings.loadedSituationBgm());
    const bool changedFromRetail = (!battle.isDefault() || !sit.isDefault());
    situationsRestoreBtn_->setEnabled(avail && changedFromLoaded);
    situationsRetailBtn_->setEnabled(avail && changedFromRetail);
    situationsNotice_->setText(
        avail ? "Tracks marked (empty) are silent unused slots in the retail ROM unless replaced with custom music."
              : "Global music assignment requires US revision zero.");

    const bool fix415 = avail && settings.bugfixes().isEnabled("boss_bgm_table_pair_bounds");
    battleBugfixNote_->setVisible(avail);
    setBugfixNote(
        battleBugfixNote_, fix415,
        "Bugfix 4.15 active: Boss Group B plays for all intended mid-boss classes.",
        QString("Vanilla note: Boss Group B omits several intended boss classes due to a retail "
                "dispatch bug. Enable Bugfix 4.15 in %1 to fix.")
            .arg(bugfixLink("boss_bgm_table_pair_bounds")));
}

void AudioEditor::refreshScenarios() {
    scenarioTable_->setRowCount(0);
    if (!project_->scenarios())
        return;
    const QString filter = scenarioSearch_ ? scenarioSearch_->text().trimmed() : QString();
    const bool rev0 = project_->rom().revision() == 0;

    QVector<Scenario> list;
    for (const auto &s : project_->scenarios()->entries()) {
        if (s.bgmTrack < 0)
            continue;
        if (filter.isEmpty() || QString::number(s.key).contains(filter, Qt::CaseInsensitive) ||
            s.name.contains(filter, Qt::CaseInsensitive))
            list.append(s);
    }

    scenarioTable_->setRowCount(list.size());
    for (int r = 0; r < list.size(); ++r) {
        const auto &s = list[r];
        const int key = s.key;
        const int origTrack = project_->scenarios()->original(key).bgmTrack;

        scenarioTable_->setItem(r, 0, new QTableWidgetItem(QString::number(key)));
        scenarioTable_->setItem(r, 1, new QTableWidgetItem(s.name));

        auto *combo = new QComboBox;
        populateTrackCombo(combo, s.bgmTrack);
        combo->setEnabled(rev0);
        connect(combo, &QComboBox::currentIndexChanged, this, [this, key, combo] {
            if (loading_ || !project_->scenarios()) return;
            const int track = combo->currentData().toInt();
            if (track == project_->scenarios()->scenario(key).bgmTrack) return;
            setScenarioBgm(key, track, "Change stage map music");
        });
        scenarioTable_->setCellWidget(r, 2, combo);

        auto *playBtn = new QPushButton("Play");
        playBtn->setEnabled(rev0);
        connect(playBtn, &QPushButton::clicked, this, [this, combo] {
            toggleTrackAudition(combo->currentData().toInt());
        });
        scenarioTable_->setCellWidget(r, 3, playBtn);

        auto *actions = new QWidget;
        auto *al = new QHBoxLayout(actions);
        al->setContentsMargins(2, 2, 2, 2);
        auto *resetBtn = new QPushButton("Reset");
        resetBtn->setEnabled(rev0 && origTrack >= 0 && s.bgmTrack != origTrack);
        connect(resetBtn, &QPushButton::clicked, this, [this, key, origTrack] {
            setScenarioBgm(key, origTrack, "Restore stage map music");
        });
        auto *openBtn = new QPushButton("Open");
        openBtn->setEnabled(bool(navigate_));
        connect(openBtn, &QPushButton::clicked, this, [this, key] {
            if (navigate_) navigate_({"scenarios", key});
        });
        al->addWidget(resetBtn);
        al->addWidget(openBtn);
        scenarioTable_->setCellWidget(r, 4, actions);
    }
    scenarioTable_->resizeRowsToContents();
}

void AudioEditor::stopAudition() {
    if (elapsedTimer_) elapsedTimer_->stop();
    if (soundOutput_) soundOutput_->stop();
    if (audioSession_) audioSession_->stopAll();
    playingSongId_ = -1;
    updateTransportUi();
    refreshTrackDetails();
}

void AudioEditor::startAudition(int songId) {
    stopAudition();
    if (project_->rom().revision() != 0)
        return;
    try {
        if (!soundOutput_)
            soundOutput_ = std::make_unique<SoundOutput>(this);
        soundOutput_->setVolume(double(auditionVolume_->value()) / 100.0);
        const auto *cm = project_->customMusic() ? &*project_->customMusic() : nullptr;
        audioSession_ = std::make_shared<LibmusAudioSession>(project_->rom(), cm);
        audioSession_->playSong(songId, 0);
        if (audioSession_->currentSongId() < 0) {
            stopAudition();
            return;
        }
        playingSongId_ = songId;
        playStartMs_ = QDateTime::currentMSecsSinceEpoch();
        auto session = audioSession_;
        soundOutput_->startStream([session](int ticks) { return session->stepTicks(ticks); }, 3);
        elapsedTimer_->start();
        updateTransportUi();
        refreshTrackDetails();
    } catch (const std::exception &e) {
        stopAudition();
        QMessageBox::warning(this, "Audio audition", QString::fromUtf8(e.what()));
    }
}

void AudioEditor::toggleTrackAudition(int songId) {
    if (playingSongId_ == songId)
        stopAudition();
    else
        startAudition(songId);
}

void AudioEditor::updateTransportUi() {
    if (playingSongId_ < 0) {
        nowPlayingLabel_->setText("Stopped");
        elapsedLabel_->setText("0:00");
        transportPlayStop_->setEnabled(false);
    } else {
        const auto *cm = project_->customMusic() ? &*project_->customMusic() : nullptr;
        nowPlayingLabel_->setText("Playing: " + songLabel(playingSongId_, cm));
        const int elapsedMs = int(std::max<qint64>(0, QDateTime::currentMSecsSinceEpoch() - playStartMs_));
        elapsedLabel_->setText(formatDuration(elapsedMs));
        transportPlayStop_->setEnabled(true);
    }
}

void AudioEditor::setBattleBgm(const BattleBgmSettings &next) {
    if (!project_->tools()->battleBgmAvailable() || project_->tools()->battleBgm() == next)
        return;
    undo_->push(new BattleBgmUndoCommand(project_, next));
}

void AudioEditor::setSituationBgm(const SituationBgmSettings &next) {
    if (!project_->tools()->situationBgmAvailable() || project_->tools()->situationBgm() == next)
        return;
    undo_->push(new SituationBgmUndoCommand(project_, next));
}

void AudioEditor::setCustomMusic(const CustomMusicLibrary &next, const QString &label) {
    project_->loadCustomMusic();
    const auto before = project_->customMusic()->json();
    const auto after = next.json();
    if (before != after) {
        stopAudition();
        undo_->push(new CustomMusicUndoCommand(project_, before, after, label));
    }
}

void AudioEditor::setScenarioBgm(int key, int track, const QString &label) {
    if (!project_->scenarios()) return;
    try {
        const auto before = project_->scenarios()->json();
        auto next = *project_->scenarios();
        next.setBgmTrack(key, track);
        const auto after = next.json();
        if (before != after)
            undo_->push(new ScenarioBgmUndoCommand(project_, label, before, after));
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Stage map music", QString::fromUtf8(e.what()));
    }
}

void AudioEditor::openExportSingleDialog(int songId) {
    if (project_->rom().revision() != 0)
        return;
    WavExportOptions opts;
    const auto *cm = project_->customMusic() ? &*project_->customMusic() : nullptr;
    const QString label = songLabel(songId, cm);
    if (!askWavExportOptions(this, "Export Lossless WAV: " + label, opts))
        return;

    const auto &cat = songCatalog();
    const QString trackName = (cm && cm->contains(songId))
                                  ? cm->track(songId)->name
                                  : (songId >= 0 && songId < cat.size() ? cat[songId].name : QString("Track %1").arg(songId));
    const QString defaultFile = sanitizeTrackFilename(songId, trackName);
    const QString dest = QFileDialog::getSaveFileName(this, "Save Lossless WAV", defaultFile, "WAV Audio (*.wav)");
    if (dest.isEmpty())
        return;

    auto cancel = std::make_shared<std::atomic_bool>(false);
    QProgressDialog prog("Rendering " + label + " to lossless WAV...", "Cancel", 0, 100, this);
    prog.setWindowModality(Qt::WindowModal);
    prog.setMinimumDuration(0);
    connect(&prog, &QProgressDialog::canceled, this, [cancel] { cancel->store(true); });

    const Rom romCopy = project_->rom();
    const std::optional<CustomMusicLibrary> cmCopy = project_->customMusic();
    QString err;
    WavExportResult rendered;
    auto future = QtConcurrent::run([&] {
        try {
            rendered = renderTrackToWav(
                romCopy, songId, opts, cmCopy ? &*cmCopy : nullptr, cancel,
                [&](int cur, int est) {
                    const int pct = est > 0 ? std::clamp(cur * 100 / est, 0, 99) : 0;
                    QMetaObject::invokeMethod(&prog, "setValue", Qt::QueuedConnection, Q_ARG(int, pct));
                });
        } catch (const std::exception &e) {
            err = QString::fromUtf8(e.what());
        }
    });
    while (!future.isFinished()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 30);
    }
    prog.close();

    if (cancel->load())
        return;
    if (!err.isEmpty()) {
        QMessageBox::warning(this, "Export WAV failed", err);
        return;
    }
    QFile f(dest);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
        f.write(rendered.wavBytes) != rendered.wavBytes.size()) {
        QMessageBox::warning(this, "Export WAV failed", "Could not write " + dest);
        return;
    }
    QMessageBox::information(
        this, "WAV Export Complete",
        QString("Saved %1 (%2, %3 Hz 16-bit Stereo PCM, %4).")
            .arg(QFileInfo(dest).fileName(), formatDuration(rendered.durationMs))
            .arg(rendered.sampleRate)
            .arg(formatSize(quint64(rendered.wavBytes.size()))));
}

void AudioEditor::openExportAllDialog() {
    if (project_->rom().revision() != 0)
        return;
    WavExportOptions opts;
    if (!askWavExportOptions(this, "Export All Tracks as Lossless WAV", opts))
        return;
    const QString folder = QFileDialog::getExistingDirectory(this, "Choose Output Folder for Soundtrack WAVs");
    if (folder.isEmpty())
        return;

    auto cancel = std::make_shared<std::atomic_bool>(false);
    QProgressDialog prog("Exporting soundtrack...", "Cancel", 0, 64, this);
    prog.setWindowModality(Qt::WindowModal);
    prog.setMinimumDuration(0);
    connect(&prog, &QProgressDialog::canceled, this, [cancel] { cancel->store(true); });

    const Rom romCopy = project_->rom();
    const std::optional<CustomMusicLibrary> cmCopy = project_->customMusic();
    QString err;
    int written = 0;
    auto future = QtConcurrent::run([&] {
        try {
            written = exportAllTracksToFolder(
                romCopy, folder, opts, cmCopy ? &*cmCopy : nullptr, cancel,
                [&](int done, int total, const QString &lbl) {
                    QMetaObject::invokeMethod(&prog, [&, done, total, lbl] {
                        prog.setMaximum(total);
                        prog.setValue(done);
                        if (!lbl.isEmpty())
                            prog.setLabelText(QString("Rendering (%1 / %2): %3").arg(done + 1).arg(total).arg(lbl));
                    }, Qt::QueuedConnection);
                });
        } catch (const std::exception &e) {
            err = QString::fromUtf8(e.what());
        }
    });
    while (!future.isFinished()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 30);
    }
    prog.close();

    if (!err.isEmpty()) {
        QMessageBox::warning(this, "Batch WAV Export Failed", err);
        return;
    }
    QMessageBox::information(
        this, "Batch WAV Export Complete",
        QString("Exported %1 lossless WAV file(s) into:\n%2").arg(written).arg(folder));
}

void AudioEditor::openUploadWavDialog(int targetSlot) {
    if (project_->rom().revision() != 0)
        return;
    const QString file = QFileDialog::getOpenFileName(
        this, "Choose WAV Audio File", QString(), "WAV Audio (*.wav)");
    if (file.isEmpty())
        return;
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "Upload WAV", "Could not read " + file);
        return;
    }
    const QByteArray wavBytes = f.readAll();
    f.close();

    DecodedWavAudio probe;
    try {
        probe = loadWavForN64(wavBytes, 22050, true);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Unsupported WAV File", QString::fromUtf8(e.what()));
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle("Upload Custom WAV Track (N64 Cartridge Stream)");
    dlg.setMinimumWidth(480);
    auto *layout = new QVBoxLayout(&dlg);
    auto *info = new QLabel(
        "Streams directly from the N64 cartridge using native VADPCM compression "
        "(0 bytes of extra N64 RAM; compatible with stock 4 MiB N64 consoles and flash carts).");
    info->setWordWrap(true);
    layout->addWidget(info);

    auto *form = new QFormLayout;
    auto *slotBox = new QComboBox;
    const int nextFree = project_->customMusic()->nextAvailableSlot();
    if (targetSlot >= 0) {
        slotBox->addItem(QString("Slot %1 (%2)").arg(targetSlot, 2, 10, QChar('0')).arg(songLabel(targetSlot, &*project_->customMusic())), targetSlot);
        slotBox->setEnabled(false);
    } else {
        if (nextFree >= 0)
            slotBox->addItem(QString("Add as new slot %1 (Recommended)").arg(nextFree), nextFree);
        for (const auto &s : songCatalog())
            slotBox->addItem(QString("Replace slot %1: %2").arg(s.id, 2, 10, QChar('0')).arg(s.name), s.id);
    }
    form->addRow("Destination slot", slotBox);

    auto *nameEdit = new QLineEdit(QFileInfo(file).completeBaseName());
    nameEdit->setMaxLength(64);
    form->addRow("Track name", nameEdit);

    auto *qualityBox = new QComboBox;
    qualityBox->addItem("Standard Stereo 22,050 Hz (Recommended)", 0);
    qualityBox->addItem("Compact Mono 22,050 Hz (Half ROM size)", 1);
    qualityBox->addItem("Hi-Fi Stereo 32,000 Hz (Native N64 DAC rate)", 2);
    qualityBox->addItem("Compact Stereo 16,000 Hz", 3);
    form->addRow("Streaming quality", qualityBox);

    auto *volSpin = new QSpinBox;
    volSpin->setRange(0, 150);
    volSpin->setValue(100);
    volSpin->setSuffix(" %");
    form->addRow("Playback volume", volSpin);

    auto *loopCheck = new QCheckBox("Loop track continuously");
    loopCheck->setChecked(true);
    form->addRow(loopCheck);

    auto *loopStartSpin = new QSpinBox;
    loopStartSpin->setRange(0, std::max(0, probe.durationMs - 100));
    loopStartSpin->setSuffix(" ms");
    loopStartSpin->setValue(probe.hasSmplLoop ? probe.smplLoopStartMs : 0);
    form->addRow("Loop start", loopStartSpin);

    auto *loopEndSpin = new QSpinBox;
    loopEndSpin->setRange(0, probe.durationMs);
    loopEndSpin->setSuffix(" ms");
    loopEndSpin->setValue(probe.hasSmplLoop ? probe.smplLoopEndMs : probe.durationMs);
    form->addRow("Loop end", loopEndSpin);

    auto *estLabel = new QLabel;
    auto updateEst = [&] {
        const int mode = qualityBox->currentData().toInt();
        const int rate = (mode == 2) ? 32000 : (mode == 3) ? 16000 : 22050;
        const int ch = (mode == 1) ? 1 : 2;
        const quint64 estBytes = quint64(std::ceil(double(probe.durationMs) / 1000.0 * rate / 16.0)) * 9ULL * ch + 512ULL;
        estLabel->setText(QString("Duration: %1 | Estimated ROM size: %2 (0 extra N64 RAM)")
                              .arg(formatDuration(probe.durationMs), formatSize(estBytes)));
    };
    connect(qualityBox, &QComboBox::currentIndexChanged, &dlg, updateEst);
    connect(loopCheck, &QCheckBox::toggled, &dlg, [&](bool on) {
        loopStartSpin->setEnabled(on);
        loopEndSpin->setEnabled(on);
    });
    updateEst();
    form->addRow(estLabel);
    layout->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Encode and Import");
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);

    if (dlg.exec() != QDialog::Accepted)
        return;

    const int slot = slotBox->currentData().toInt();
    const int mode = qualityBox->currentData().toInt();
    const int rate = (mode == 2) ? 32000 : (mode == 3) ? 16000 : 22050;
    const bool stereo = (mode != 1);

    try {
        QProgressDialog busy("Encoding WAV to N64 VADPCM stream...", QString(), 0, 0, this);
        busy.setWindowModality(Qt::WindowModal);
        busy.show();
        QCoreApplication::processEvents();
        const auto entry = CustomMusicLibrary::importWav(
            slot, nameEdit->text().trimmed(), wavBytes, rate, stereo, loopCheck->isChecked(),
            loopStartSpin->value(), loopEndSpin->value(), volSpin->value());
        busy.close();

        auto next = *project_->customMusic();
        next.setTrack(entry);
        setCustomMusic(next, QString("Import custom WAV track (%1)").arg(entry.name));
        selectTrack(slot);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "WAV Import Failed", QString::fromUtf8(e.what()));
    }
}

void AudioEditor::openUploadMidiDialog(int targetSlot) {
    if (project_->rom().revision() != 0)
        return;
    const QString file = QFileDialog::getOpenFileName(
        this, "Choose Standard MIDI File", QString(), "MIDI Files (*.mid *.midi)");
    if (file.isEmpty())
        return;
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "Upload MIDI", "Could not read " + file);
        return;
    }
    const QByteArray midiBytes = f.readAll();
    f.close();

    QVector<MidiChannelSummary> channels;
    try {
        channels = inspectMidiChannels(midiBytes);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Unsupported MIDI File", QString::fromUtf8(e.what()));
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle("Upload Custom MIDI Track (Native OB64 Synth)");
    dlg.setMinimumSize(580, 480);
    auto *layout = new QVBoxLayout(&dlg);
    auto *info = new QLabel(
        "Compiles your Standard MIDI file into OB64's native 48-PPQN libmus format using the game's "
        "built-in 124-instrument orchestral bank (~5 to 25 KiB, 4 MiB N64 compatible). Multi-sampled "
        "families marked (auto-zone) automatically switch octave zones per note so high melodies never mute.");
    info->setWordWrap(true);
    layout->addWidget(info);

    auto *form = new QFormLayout;
    auto *slotBox = new QComboBox;
    const int nextFree = project_->customMusic()->nextAvailableSlot();
    if (targetSlot >= 0) {
        slotBox->addItem(QString("Slot %1 (%2)").arg(targetSlot, 2, 10, QChar('0')).arg(songLabel(targetSlot, &*project_->customMusic())), targetSlot);
        slotBox->setEnabled(false);
    } else {
        if (nextFree >= 0)
            slotBox->addItem(QString("Add as new slot %1 (Recommended)").arg(nextFree), nextFree);
        for (const auto &s : songCatalog())
            slotBox->addItem(QString("Replace slot %1: %2").arg(s.id, 2, 10, QChar('0')).arg(s.name), s.id);
    }
    form->addRow("Destination slot", slotBox);

    auto *nameEdit = new QLineEdit(QFileInfo(file).completeBaseName());
    nameEdit->setMaxLength(64);
    form->addRow("Track name", nameEdit);

    auto *volSpin = new QSpinBox;
    volSpin->setRange(0, 150);
    volSpin->setValue(100);
    volSpin->setSuffix(" %");
    form->addRow("Playback volume", volSpin);

    auto *loopCheck = new QCheckBox("Loop track continuously");
    loopCheck->setChecked(true);
    form->addRow(loopCheck);
    layout->addLayout(form);

    layout->addWidget(new QLabel("MIDI Channel to OB64 Instrument Mapping:"));
    auto *chTable = new QTableWidget(channels.size(), 4);
    chTable->setHorizontalHeaderLabels({"Ch", "GM Program", "Notes", "OB64 Instrument"});
    chTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    chTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    chTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    chTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    chTable->verticalHeader()->setVisible(false);

    QVector<QComboBox *> instCombos;
    for (int i = 0; i < channels.size(); ++i) {
        const auto &ch = channels[i];
        chTable->setItem(i, 0, new QTableWidgetItem(QString::number(ch.midiChannel + 1)));
        chTable->setItem(i, 1, new QTableWidgetItem(QString("%1 (%2)").arg(ch.gmProgram).arg(ch.gmName)));
        chTable->setItem(i, 2, new QTableWidgetItem(QString::number(ch.noteCount)));
        auto *instBox = new QComboBox;
        for (int inst = 0; inst < 124; ++inst)
            instBox->addItem(ob64InstrumentName(inst), inst);
        instBox->setCurrentIndex(ch.ob64Instrument);
        chTable->setCellWidget(i, 3, instBox);
        instCombos.append(instBox);
    }
    layout->addWidget(chTable, 1);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Compile and Import");
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);

    if (dlg.exec() != QDialog::Accepted)
        return;

    MidiCompileOptions opts;
    opts.loop = loopCheck->isChecked();
    for (int i = 0; i < channels.size(); ++i)
        opts.channelInstrumentOverrides[channels[i].midiChannel] = instCombos[i]->currentData().toInt();

    try {
        const auto compiled = compileMidiToLibmus(midiBytes, opts);
        const int slot = slotBox->currentData().toInt();
        const auto entry = CustomMusicLibrary::importCompiledMidi(
            slot, nameEdit->text().trimmed(), compiled.libmusSong, compiled.durationMs,
            opts.loop, volSpin->value());
        auto next = *project_->customMusic();
        next.setTrack(entry);
        setCustomMusic(next, QString("Import custom MIDI track (%1)").arg(entry.name));
        selectTrack(slot);
        if (!compiled.warnings.isEmpty())
            QMessageBox::information(this, "MIDI Import Notes", compiled.warnings.join("\n"));
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "MIDI Import Failed", QString::fromUtf8(e.what()));
    }
}

void AudioEditor::removeCustomTrack(int slot) {
    if (!project_->customMusic() || !project_->customMusic()->contains(slot))
        return;
    auto next = *project_->customMusic();
    next.removeTrack(slot);
    setCustomMusic(next, slot < CustomMusicLibrary::firstAddedSlot
                             ? QString("Restore retail track %1").arg(slot)
                             : QString("Remove custom track %1").arg(slot));
}

} // namespace lordly
