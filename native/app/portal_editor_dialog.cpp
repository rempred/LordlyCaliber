#include "app/portal_editor_dialog.h"
#include "app/squad_members_editor.h"
#include "engine/event_script.h"
#include "engine/scene_events.h"
#include "engine/squad_members.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {

QComboBox *makeSearchableCombo(const QString &objectName) {
    auto *box = new QComboBox;
    box->setObjectName(objectName);
    box->setEditable(true);
    box->setInsertPolicy(QComboBox::NoInsert);
    if (auto *c = box->completer()) {
        c->setCompletionMode(QCompleter::PopupCompletion);
        c->setFilterMode(Qt::MatchContains);
        c->setCaseSensitivity(Qt::CaseInsensitive);
    }
    return box;
}

void selectComboValue(QComboBox *box, int value, const QString &fallbackLabel = {}) {
    int idx = box->findData(value);
    if (idx < 0) {
        box->addItem(fallbackLabel.isEmpty() ? QString("Value %1").arg(value) : fallbackLabel, value);
        idx = box->count() - 1;
    }
    box->setCurrentIndex(idx);
}

} // namespace

PortalEditorDialog::PortalEditorDialog(Project *project, int scenarioKey,
                                       const ScenarioPortal &portal, bool editableMap,
                                       bool sharedMap, QWidget *parent)
    : QDialog(parent), project_(project), scenarioKey_(scenarioKey), editableMap_(editableMap),
      draft_(portal) {
    setObjectName("portalEditorDialog");
    setWindowTitle(portal.name.isEmpty() ? "Edit Portal Spawner"
                                         : QString("Edit Portal: %1").arg(portal.name));
    resize(780, 720);

    if (draft_.waves.isEmpty()) {
        auto def = PortalSpawner::defaultPortal(scenarioKey, draft_.mapX, draft_.mapZ);
        draft_.waves = def.waves;
    }

    auto *outer = new QVBoxLayout(this);
    tabs_ = new QTabWidget;
    tabs_->setObjectName("portalEditorTabs");
    outer->addWidget(tabs_, 1);

    // Tab 1: General, Trigger Schedule, Conditions, and Route
    auto *generalScroll = new QScrollArea;
    generalScroll->setWidgetResizable(true);
    generalScroll->setFrameShape(QFrame::NoFrame);
    auto *generalBody = new QWidget;
    auto *generalLayout = new QVBoxLayout(generalBody);

    auto *identityBox = new QGroupBox("Portal Identity and Placement");
    auto *identityForm = new QFormLayout(identityBox);
    name_ = new QLineEdit(draft_.name);
    name_->setObjectName("portalName");
    name_->setPlaceholderText("e.g. Northern Rift or Danika West Portal");
    identityForm->addRow("Portal name", name_);

    auto *posRow = new QHBoxLayout;
    mapX_ = new QSpinBox;
    mapX_->setObjectName("portalMapX");
    mapX_->setRange(1, 255);
    mapX_->setValue(std::clamp(int(draft_.mapX), 1, 255));
    mapZ_ = new QSpinBox;
    mapZ_->setObjectName("portalMapZ");
    mapZ_->setRange(1, 255);
    mapZ_->setValue(std::clamp(int(draft_.mapZ), 1, 255));
    facing_ = new QSpinBox;
    facing_->setObjectName("portalFacing");
    facing_->setRange(1, 8);
    facing_->setValue(std::clamp(int(draft_.facing), 1, 8));
    posRow->addWidget(new QLabel("X:"));
    posRow->addWidget(mapX_);
    posRow->addWidget(new QLabel("Z:"));
    posRow->addWidget(mapZ_);
    posRow->addSpacing(12);
    posRow->addWidget(new QLabel("Facing (1-8):"));
    posRow->addWidget(facing_);
    posRow->addStretch();
    identityForm->addRow("Spawn coordinates", posRow);

    place3d_ = new QCheckBox("Place 3D Danika portal visual on battlefield");
    place3d_->setObjectName("portalPlace3d");
    place3d_->setChecked(editableMap_ && draft_.place3dPortal);
    place3d_->setEnabled(editableMap_);
    identityForm->addRow(place3d_);
    if (!editableMap_) {
        auto *no3d = new QLabel(
            scenarioKey_ == 54
                ? "Mount Keryoleth Phase 2 already includes its built-in 3D Danika portal in the map geometry."
                : "This battlefield's 3D geometry is not editable; squads will still spawn at these coordinates.");
        no3d->setWordWrap(true);
        identityForm->addRow(no3d);
    } else if (sharedMap) {
        auto *sharedNote = new QLabel(
            "Note: This battlefield map is shared by multiple scenarios. Placing the 3D portal "
            "visual adds the crimson rift model to the shared battlefield geometry.");
        sharedNote->setWordWrap(true);
        identityForm->addRow(sharedNote);
    }

    warpEffect_ = new QCheckBox("Play warp-in flash effect on spawn");
    warpEffect_->setObjectName("portalWarpEffect");
    warpEffect_->setChecked(draft_.warpEffect);
    identityForm->addRow(warpEffect_);
    generalLayout->addWidget(identityBox);

    auto *scheduleBox = new QGroupBox("Spawn Schedule (24-Hour Clock) and Caps");
    auto *scheduleLayout = new QVBoxLayout(scheduleBox);
    auto *hoursHint = new QLabel("Select any hours (00:00 to 23:00) when this portal should spawn a wave:");
    hoursHint->setWordWrap(true);
    scheduleLayout->addWidget(hoursHint);

    auto *hoursGrid = new QGridLayout;
    hoursGrid->setHorizontalSpacing(4);
    hoursGrid->setVerticalSpacing(4);
    const QString hourBtnStyle =
        "QPushButton { padding: 3px 4px; min-width: 34px; font-weight: normal; }"
        "QPushButton:checked { background-color: #7c2424; color: #fdf7ea; border: 1px solid #4e1414; font-weight: bold; }";
    for (int h = 0; h < 24; ++h) {
        auto *btn = new QPushButton(QString("%1").arg(h, 2, 10, QChar('0')));
        btn->setObjectName(QString("portalHour_%1").arg(h));
        btn->setCheckable(true);
        btn->setChecked(draft_.triggersAtHour(h));
        btn->setToolTip(QString("Trigger spawn at %1:00").arg(h, 2, 10, QChar('0')));
        btn->setStyleSheet(hourBtnStyle);
        hourButtons_[h] = btn;
        hoursGrid->addWidget(btn, h / 12, h % 12);
    }
    scheduleLayout->addLayout(hoursGrid);

    auto *presetsRow = new QHBoxLayout;
    presetsRow->addWidget(new QLabel("Presets:"));
    auto *preset6 = new QPushButton("Every 6h");
    preset6->setObjectName("portalPreset6h");
    auto *preset4 = new QPushButton("Every 4h");
    preset4->setObjectName("portalPreset4h");
    auto *preset12 = new QPushButton("Every 12h");
    preset12->setObjectName("portalPreset12h");
    auto *presetNight = new QPushButton("Night");
    presetNight->setObjectName("portalPresetNight");
    auto *presetAll = new QPushButton("All 24h");
    presetAll->setObjectName("portalPresetAll24h");
    auto *presetClear = new QPushButton("Clear");
    presetClear->setObjectName("portalPresetClear");
    presetsRow->addWidget(preset6);
    presetsRow->addWidget(preset4);
    presetsRow->addWidget(preset12);
    presetsRow->addWidget(presetNight);
    presetsRow->addWidget(presetAll);
    presetsRow->addWidget(presetClear);
    presetsRow->addStretch();
    scheduleLayout->addLayout(presetsRow);

    auto applyMask = [this](quint32 mask) {
        for (int h = 0; h < 24; ++h)
            hourButtons_[h]->setChecked(((mask >> h) & 1U) != 0U);
    };
    connect(preset6, &QPushButton::clicked, this, [applyMask] {
        applyMask(ScenarioPortal::hoursMask({3, 9, 15, 21}));
    });
    connect(preset4, &QPushButton::clicked, this, [applyMask] {
        applyMask(ScenarioPortal::hoursMask({0, 4, 8, 12, 16, 20}));
    });
    connect(preset12, &QPushButton::clicked, this, [applyMask] {
        applyMask(ScenarioPortal::hoursMask({6, 18}));
    });
    connect(presetNight, &QPushButton::clicked, this, [applyMask] {
        applyMask(ScenarioPortal::hoursMask({18, 21, 0, 3}));
    });
    connect(presetAll, &QPushButton::clicked, this, [applyMask] { applyMask(0x00FFFFFFU); });
    connect(presetClear, &QPushButton::clicked, this, [applyMask] { applyMask(0U); });

    auto *capsForm = new QFormLayout;
    maxActive_ = new QSpinBox;
    maxActive_->setObjectName("portalMaxActive");
    maxActive_->setRange(1, 30);
    maxActive_->setValue(std::clamp(int(draft_.maxActiveEnemies), 1, 30));
    maxActive_->setToolTip("Portal skips spawning when this many enemy squads are already active on the stage.");
    capsForm->addRow("Max active enemies on stage", maxActive_);

    maxTotal_ = new QSpinBox;
    maxTotal_->setObjectName("portalMaxTotal");
    maxTotal_->setRange(0, 255);
    maxTotal_->setSpecialValueText("Unlimited");
    maxTotal_->setValue(int(draft_.maxTotalSpawns));
    maxTotal_->setToolTip("Total squads this portal may spawn in one mission (0 = Unlimited).");
    capsForm->addRow("Max total spawns per mission", maxTotal_);
    scheduleLayout->addLayout(capsForm);
    generalLayout->addWidget(scheduleBox);

    auto *condBox = new QGroupBox("Start and Stop Conditions");
    auto *condForm = new QFormLayout(condBox);
    startCond_ = new QComboBox;
    startCond_->setObjectName("portalStartCondition");
    startCond_->addItem("Immediately (no start condition)", int(PortalStartCondition::None));
    startCond_->addItem("After story flag is ON", int(PortalStartCondition::StoryFlagSet));
    selectComboValue(startCond_, int(draft_.startCondition));
    condForm->addRow("Start spawning", startCond_);

    startParam_ = makeSearchableCombo("portalStartParam");
    populateFlags(startParam_, draft_.startParam);
    condForm->addRow("Start story flag", startParam_);

    stopCond_ = new QComboBox;
    stopCond_->setObjectName("portalStopCondition");
    stopCond_->addItem("Never (until mission ends)", int(PortalStopCondition::None));
    stopCond_->addItem("When story flag is ON", int(PortalStopCondition::StoryFlagSet));
    stopCond_->addItem("When stronghold is liberated", int(PortalStopCondition::SiteLiberated));
    stopCond_->addItem("When enemy squad is defeated", int(PortalStopCondition::UnitDefeated));
    selectComboValue(stopCond_, int(draft_.stopCondition));
    condForm->addRow("Stop spawning", stopCond_);

    stopParam_ = makeSearchableCombo("portalStopParam");
    condForm->addRow("Stop target", stopParam_);
    generalLayout->addWidget(condBox);

    auto *routeBox = new QGroupBox("Spawned Squad Route and Orders");
    auto *routeForm = new QFormLayout(routeBox);
    routeMode_ = new QComboBox;
    routeMode_->setObjectName("portalRouteMode");
    routeMode_->addItem("March to Player HQ", int(PortalRouteMode::PlayerHq));
    routeMode_->addItem("March to Stronghold", int(PortalRouteMode::Site));
    routeMode_->addItem("March to Map Coordinates", int(PortalRouteMode::Coordinates));
    routeMode_->addItem("Follow ESET Route Node (advanced)", int(PortalRouteMode::EsetNode));
    selectComboValue(routeMode_, int(draft_.routeMode));
    routeForm->addRow("Destination mode", routeMode_);

    targetSite_ = new QComboBox;
    targetSite_->setObjectName("portalTargetSite");
    if (project_->world() && scenarioKey_ > 0) {
        const auto &world = *project_->world();
        const int count = world.siteCount(scenarioKey_);
        const auto &sc = world.scenario(scenarioKey_);
        for (int i = 0; i < count; ++i) {
            const int townId = u16(sc.sites, 1 + i * 4);
            targetSite_->addItem(QString("Site %1 · %2").arg(i + 1).arg(world.townName(townId)), i);
        }
    }
    if (targetSite_->count() == 0)
        targetSite_->addItem("Site 1", 0);
    selectComboValue(targetSite_, draft_.targetSite, QString("Site %1").arg(draft_.targetSite + 1));
    routeForm->addRow("Target stronghold", targetSite_);

    auto *targetCoordRow = new QWidget;
    auto *targetCoordLayout = new QHBoxLayout(targetCoordRow);
    targetCoordLayout->setContentsMargins(0, 0, 0, 0);
    targetX_ = new QSpinBox;
    targetX_->setObjectName("portalTargetX");
    targetX_->setRange(0, 255);
    targetX_->setValue(draft_.targetX);
    targetZ_ = new QSpinBox;
    targetZ_->setObjectName("portalTargetZ");
    targetZ_->setRange(0, 255);
    targetZ_->setValue(draft_.targetZ);
    targetCoordLayout->addWidget(new QLabel("X:"));
    targetCoordLayout->addWidget(targetX_);
    targetCoordLayout->addWidget(new QLabel("Z:"));
    targetCoordLayout->addWidget(targetZ_);
    targetCoordLayout->addStretch();
    routeForm->addRow("Target coordinates", targetCoordRow);

    routeEsetNode_ = new QSpinBox;
    routeEsetNode_->setObjectName("portalRouteEsetNode");
    routeEsetNode_->setRange(1, 255);
    routeEsetNode_->setValue(std::clamp(int(draft_.routeEsetNode), 1, 255));
    routeForm->addRow("Default ESET route node", routeEsetNode_);

    moveMode_ = new QComboBox;
    moveMode_->setObjectName("portalMoveMode");
    moveMode_->addItem("Standard march", 0);
    moveMode_->addItem("Pursuit (chase player squads)", 1);
    moveMode_->addItem("Avoid (evade player squads)", 2);
    selectComboValue(moveMode_, draft_.moveMode);
    routeForm->addRow("Movement behavior", moveMode_);

    idleMode_ = new QComboBox;
    idleMode_->setObjectName("portalIdleMode");
    idleMode_->addItem("Guard destination", 0);
    idleMode_->addItem("Intercept nearby squads", 1);
    idleMode_->addItem("Hold destination position", 2);
    selectComboValue(idleMode_, draft_.idleMode);
    routeForm->addRow("Arrival behavior", idleMode_);

    generalLayout->addWidget(routeBox);
    generalLayout->addStretch();
    generalScroll->setWidget(generalBody);
    tabs_->addTab(generalScroll, "Portal && Trigger Rules");

    // Tab 2: Cycling Squad Waves (unlimited, ROM-streamed per stage)
    auto *wavesScroll = new QScrollArea;
    wavesScroll->setWidgetResizable(true);
    wavesScroll->setFrameShape(QFrame::NoFrame);
    auto *wavesBody = new QWidget;
    auto *wavesLayout = new QVBoxLayout(wavesBody);

    auto *waveIntro = new QLabel(
        "Each time this portal triggers, it spawns the next wave in rotation (Wave 1, Wave 2, ... "
        "wrapping back to Wave 1). Add as many waves as you need; wave data streams from ROM on demand.");
    waveIntro->setWordWrap(true);
    wavesLayout->addWidget(waveIntro);

    auto *waveBar = new QHBoxLayout;
    waveBar->addWidget(new QLabel("Editing wave:"));
    waveSelector_ = new QComboBox;
    waveSelector_->setObjectName("portalWaveSelector");
    waveBar->addWidget(waveSelector_, 1);
    addWave_ = new QPushButton("+ Add wave");
    addWave_->setObjectName("portalWaveAdd");
    removeWave_ = new QPushButton("Remove wave");
    removeWave_->setObjectName("portalWaveRemove");
    waveBar->addWidget(addWave_);
    waveBar->addWidget(removeWave_);
    wavesLayout->addLayout(waveBar);

    auto *membersBox = new QGroupBox("Squad Members and Formation");
    auto *membersLayout = new QVBoxLayout(membersBox);
    members_ = new SquadMembersEditor(project_, "portalWave", 1, 1, membersBox);
    if (project_->scenarios() && project_->scenarios()->entries().contains(scenarioKey_))
        members_->setBaseLevel(project_->scenarios()->scenario(scenarioKey_).layout.baseLevel());
    membersLayout->addWidget(members_);
    wavesLayout->addWidget(membersBox);

    auto *waveOptsBox = new QGroupBox("Wave Tactics and Drop");
    auto *waveOptsForm = new QFormLayout(waveOptsBox);
    waveDrop_ = makeSearchableCombo("portalWaveDrop");
    waveDrop_->addItem("None", 0);
    for (const auto kind : {Table::Consumables, Table::Items}) {
        for (const auto &r : project_->records(kind)) {
            if (r.id == 0)
                continue;
            const int encoded = r.id | (kind == Table::Items ? 0x8000 : 0);
            waveDrop_->addItem(
                QString("%1 %2 · %3")
                    .arg(kind == Table::Items ? "Equipment" : "Consumable")
                    .arg(r.id)
                    .arg(r.name.simplified()),
                encoded);
        }
    }
    waveOptsForm->addRow("Victory item drop", waveDrop_);

    waveStrategy_ = new QComboBox;
    waveStrategy_->setObjectName("portalWaveStrategy");
    waveStrategy_->addItem("Attack Leader (0)", 0);
    waveStrategy_->addItem("Attack Weakest (1)", 1);
    waveStrategy_->addItem("Attack Strongest (2)", 2);
    waveStrategy_->addItem("Attack Best (3)", 3);
    waveOptsForm->addRow("Battle strategy", waveStrategy_);

    waveAlignment_ = new QSpinBox;
    waveAlignment_->setObjectName("portalWaveAlignment");
    waveAlignment_->setRange(0, 100);
    waveOptsForm->addRow("Squad alignment (0-100)", waveAlignment_);

    waveSupply_ = new QSpinBox;
    waveSupply_->setObjectName("portalWaveSupply");
    waveSupply_->setRange(0, 255);
    waveSupply_->setToolTip("Supply / dispatch policy byte (retail default: 4).");
    waveOptsForm->addRow("Supply policy", waveSupply_);

    waveEsetNode_ = new QSpinBox;
    waveEsetNode_->setObjectName("portalWaveEsetNode");
    waveEsetNode_->setRange(1, 255);
    waveEsetLabel_ = new QLabel("Wave ESET route node");
    waveOptsForm->addRow(waveEsetLabel_, waveEsetNode_);
    wavesLayout->addWidget(waveOptsBox);
    wavesLayout->addStretch();
    wavesScroll->setWidget(wavesBody);
    tabs_->addTab(wavesScroll, QString("Cycling Waves (%1)").arg(draft_.waves.size()));

    notice_ = new QLabel;
    notice_->setObjectName("portalDialogNotice");
    notice_->setWordWrap(true);
    notice_->setStyleSheet("QLabel { color: #8c2323; font-weight: bold; }");
    outer->addWidget(notice_);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setObjectName("portalDialogOk");
    buttons->button(QDialogButtonBox::Cancel)->setObjectName("portalDialogCancel");
    outer->addWidget(buttons);

    connect(startCond_, &QComboBox::currentIndexChanged, this,
            [this] { updateConditionVisibility(); });
    connect(stopCond_, &QComboBox::currentIndexChanged, this, [this] {
        populateStopParams();
        updateConditionVisibility();
    });
    connect(routeMode_, &QComboBox::currentIndexChanged, this,
            [this] { updateRouteVisibility(); });
    connect(waveSelector_, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (loading_ || idx < 0 || idx >= draft_.waves.size())
            return;
        saveUiToCurrentWave();
        loadWaveToUi(idx);
    });
    connect(addWave_, &QPushButton::clicked, this, [this] {
        saveUiToCurrentWave();
        PortalWave copy = draft_.waves.value(currentWave_);
        draft_.waves.append(copy);
        refreshWaveSelector();
        loadWaveToUi(int(draft_.waves.size()) - 1);
    });
    connect(removeWave_, &QPushButton::clicked, this, [this] {
        if (draft_.waves.size() <= 1)
            return;
        draft_.waves.removeAt(currentWave_);
        const int nextIdx = std::clamp(currentWave_, 0, int(draft_.waves.size()) - 1);
        refreshWaveSelector();
        loadWaveToUi(nextIdx);
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &PortalEditorDialog::acceptEdits);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    populateStopParams();
    updateConditionVisibility();
    updateRouteVisibility();
    refreshWaveSelector();
    loadWaveToUi(0);
}

void PortalEditorDialog::populateFlags(QComboBox *box, int selectedValue) {
    const QSignalBlocker block(box);
    box->clear();
    if (project_->sceneEvents()) {
        const auto choices = project_->sceneEvents()->flagChoices();
        for (auto it = choices.cbegin(); it != choices.cend(); ++it)
            box->addItem(QString("%1 [%2]").arg(it.value()).arg(it.key()), it.key());
    } else {
        for (int id = 0; id < 256; ++id)
            box->addItem(QString("%1 [%2]").arg(EventScript::flagName(id)).arg(id), id);
    }
    selectComboValue(box, selectedValue, QString("Flag %1").arg(selectedValue));
}

void PortalEditorDialog::populateStopParams() {
    const auto cond = PortalStopCondition(stopCond_->currentData().toInt());
    const int targetVal =
        (cond == draft_.stopCondition) ? int(draft_.stopParam) : 0;
    const QSignalBlocker block(stopParam_);
    stopParam_->clear();
    if (cond == PortalStopCondition::StoryFlagSet) {
        populateFlags(stopParam_, targetVal);
    } else if (cond == PortalStopCondition::SiteLiberated) {
        if (project_->world() && scenarioKey_ > 0) {
            const auto &world = *project_->world();
            const int count = world.siteCount(scenarioKey_);
            const auto &sc = world.scenario(scenarioKey_);
            for (int i = 0; i < count; ++i) {
                const int townId = u16(sc.sites, 1 + i * 4);
                stopParam_->addItem(QString("Site %1 · %2").arg(i + 1).arg(world.townName(townId)),
                                    i);
            }
        }
        if (stopParam_->count() == 0)
            stopParam_->addItem("Site 1", 0);
        selectComboValue(stopParam_, targetVal, QString("Site %1").arg(targetVal + 1));
    } else if (cond == PortalStopCondition::UnitDefeated) {
        if (project_->scenarios() && project_->scenarios()->entries().contains(scenarioKey_)) {
            const auto &sc = project_->scenarios()->scenario(scenarioKey_);
            for (int i = 0; i < sc.layout.deployments.size(); ++i) {
                const int slotId = u8(sc.layout.deployments[i], 0) & 127;
                const int cls = u8(sc.squads[i], 0);
                const QString clsName =
                    cls < project_->records(Table::Classes).size()
                        ? project_->record(Table::Classes, cls).name.simplified()
                        : QString("Class %1").arg(cls);
                stopParam_->addItem(QString("Squad %1 · %2").arg(slotId).arg(clsName), slotId);
            }
        }
        if (stopParam_->count() == 0) {
            for (int slot = 30; slot < 60; ++slot)
                stopParam_->addItem(QString("Squad %1").arg(slot), slot);
        }
        selectComboValue(stopParam_, targetVal ? targetVal : 30,
                         QString("Squad %1").arg(targetVal ? targetVal : 30));
    } else {
        stopParam_->addItem("Not used", 0);
    }
}

void PortalEditorDialog::updateConditionVisibility() {
    const bool needStart = startCond_->currentData().toInt() != int(PortalStartCondition::None);
    startParam_->setEnabled(needStart);
    const bool needStop = stopCond_->currentData().toInt() != int(PortalStopCondition::None);
    stopParam_->setEnabled(needStop);
}

void PortalEditorDialog::updateRouteVisibility() {
    const auto mode = PortalRouteMode(routeMode_->currentData().toInt());
    targetSite_->setEnabled(mode == PortalRouteMode::Site);
    targetX_->setEnabled(mode == PortalRouteMode::Coordinates);
    targetZ_->setEnabled(mode == PortalRouteMode::Coordinates);
    routeEsetNode_->setEnabled(mode == PortalRouteMode::EsetNode);
    const bool nonEset = mode != PortalRouteMode::EsetNode;
    moveMode_->setEnabled(nonEset);
    idleMode_->setEnabled(nonEset);
    if (waveEsetNode_)
        waveEsetNode_->setEnabled(mode == PortalRouteMode::EsetNode);
    if (waveEsetLabel_)
        waveEsetLabel_->setEnabled(mode == PortalRouteMode::EsetNode);
}

void PortalEditorDialog::refreshWaveSelector() {
    const QSignalBlocker block(waveSelector_);
    waveSelector_->clear();
    for (int i = 0; i < draft_.waves.size(); ++i) {
        const auto &w = draft_.waves[i];
        const int leaderId = w.squad.size() >= 1 ? u8(w.squad, 0) : 1;
        const QString leaderName =
            leaderId < project_->records(Table::Classes).size()
                ? project_->record(Table::Classes, leaderId).name.simplified()
                : QString("Class %1").arg(leaderId);
        waveSelector_->addItem(
            QString("Wave %1 of %2 · %3").arg(i + 1).arg(draft_.waves.size()).arg(leaderName), i);
    }
    addWave_->setEnabled(true);
    removeWave_->setEnabled(draft_.waves.size() > 1);
    tabs_->setTabText(1, QString("Cycling Waves (%1)").arg(draft_.waves.size()));
}

void PortalEditorDialog::loadWaveToUi(int waveIndex) {
    loading_ = true;
    currentWave_ = std::clamp(waveIndex, 0, int(draft_.waves.size()) - 1);
    {
        const QSignalBlocker block(waveSelector_);
        waveSelector_->setCurrentIndex(currentWave_);
    }
    const auto &w = draft_.waves[currentWave_];
    members_->setMembers(squadMembers(w.squad));
    {
        const QSignalBlocker block(waveDrop_);
        selectComboValue(waveDrop_, w.dropItemId, QString("Item 0x%1").arg(w.dropItemId, 4, 16, QChar('0')));
    }
    {
        const QSignalBlocker block(waveStrategy_);
        selectComboValue(waveStrategy_, w.strategy);
    }
    waveAlignment_->setValue(std::clamp(int(w.alignment), 0, 100));
    waveSupply_->setValue(int(w.supplyPolicy));
    waveEsetNode_->setValue(std::clamp(int(w.esetNodeId), 1, 255));
    loading_ = false;
}

void PortalEditorDialog::saveUiToCurrentWave() {
    if (currentWave_ < 0 || currentWave_ >= draft_.waves.size())
        return;
    auto &w = draft_.waves[currentWave_];
    w.squad = editSquadMembers(w.squad, members_->members());
    if (waveDrop_->currentIndex() >= 0)
        w.dropItemId = quint16(waveDrop_->currentData().toInt());
    w.strategy = quint8(std::clamp(waveStrategy_->currentData().toInt(), 0, 3));
    w.alignment = quint8(waveAlignment_->value());
    w.supplyPolicy = quint8(waveSupply_->value());
    w.esetNodeId = quint8(waveEsetNode_->value());
    refreshWaveSelector();
    const QSignalBlocker block(waveSelector_);
    waveSelector_->setCurrentIndex(currentWave_);
}

void PortalEditorDialog::saveGeneralToDraft() {
    draft_.name = name_->text().trimmed();
    draft_.mapX = quint8(mapX_->value());
    draft_.mapZ = quint8(mapZ_->value());
    draft_.facing = quint8(facing_->value());
    quint32 hourMask = 0;
    for (int h = 0; h < 24; ++h)
        if (hourButtons_[h]->isChecked())
            hourMask |= (1U << h);
    draft_.triggerHourMask = hourMask;
    draft_.maxActiveEnemies = quint8(maxActive_->value());
    draft_.maxTotalSpawns = quint8(maxTotal_->value());
    draft_.place3dPortal = editableMap_ && place3d_->isChecked();
    draft_.warpEffect = warpEffect_->isChecked();
    draft_.startCondition = PortalStartCondition(startCond_->currentData().toInt());
    draft_.startParam = startParam_->currentIndex() >= 0
                            ? quint16(startParam_->currentData().toInt())
                            : 0;
    draft_.stopCondition = PortalStopCondition(stopCond_->currentData().toInt());
    draft_.stopParam = stopParam_->currentIndex() >= 0
                           ? quint16(stopParam_->currentData().toInt())
                           : 0;
    draft_.routeMode = PortalRouteMode(routeMode_->currentData().toInt());
    draft_.targetSite = quint8(targetSite_->currentData().toInt());
    draft_.targetX = quint8(targetX_->value());
    draft_.targetZ = quint8(targetZ_->value());
    draft_.routeEsetNode = quint8(routeEsetNode_->value());
    draft_.moveMode = quint8(moveMode_->currentData().toInt());
    draft_.idleMode = quint8(idleMode_->currentData().toInt());
}

void PortalEditorDialog::acceptEdits() {
    try {
        saveUiToCurrentWave();
        saveGeneralToDraft();
        PortalSpawner::validatePortal(draft_, project_->classData());
        notice_->clear();
        accept();
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

} // namespace lordly
