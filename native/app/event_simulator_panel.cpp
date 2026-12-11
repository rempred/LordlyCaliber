#include "app/event_simulator_panel.h"
#include "engine/event_authoring.h"
#include "engine/event_script.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {

EventSimulatorPanel::EventSimulatorPanel(Project *project, QWidget *parent)
    : QWidget(parent), project_(project) {
    setObjectName("eventSimulatorPanel");
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(6);

    auto *hdr = new QHBoxLayout;
    auto *title = new QLabel("Rule Simulator (Dry-Run)", this);
    title->setStyleSheet("QLabel { font-weight:700; font-size:12px; }");
    hdr->addWidget(title, 1);

    auto *runBtn = new QPushButton("Run Simulation", this);
    runBtn->setObjectName("eventSimRun");
    connect(runBtn, &QPushButton::clicked, this, &EventSimulatorPanel::runSimulation);
    hdr->addWidget(runBtn);
    root->addLayout(hdr);

    auto *form = new QFormLayout;
    form->setSpacing(4);

    modeCombo_ = new QComboBox(this);
    modeCombo_->setObjectName("eventSimMode");
    modeCombo_->addItem("Whole Trigger Group", "group");
    modeCombo_->addItem("Selected Rule Only", "single");
    form->addRow("Scope:", modeCombo_);

    targetLabel_ = new QLabel("Target Town / Squad:", this);
    targetSpin_ = new QSpinBox(this);
    targetSpin_->setRange(0, 255);
    targetSpin_->setValue(1);
    form->addRow(targetLabel_, targetSpin_);

    auto *chaosRow = new QHBoxLayout;
    chaosSlider_ = new QSlider(Qt::Horizontal, this);
    chaosSlider_->setRange(0, 100);
    chaosSlider_->setValue(50);
    chaosValLabel_ = new QLabel("50", this);
    chaosValLabel_->setFixedWidth(28);
    connect(chaosSlider_, &QSlider::valueChanged, this, [this](int v) {
        chaosValLabel_->setText(QString::number(v));
    });
    chaosRow->addWidget(chaosSlider_, 1);
    chaosRow->addWidget(chaosValLabel_);
    form->addRow("Chaos Frame:", chaosRow);

    gothSpin_ = new QSpinBox(this);
    gothSpin_->setRange(0, 999999);
    gothSpin_->setSingleStep(500);
    gothSpin_->setValue(10000);
    form->addRow("Army Goth:", gothSpin_);

    answerCombo_ = new QComboBox(this);
    answerCombo_->addItem("First option (1)", 1);
    answerCombo_->addItem("Second option (255)", 255);
    answerCombo_->addItem("Third / neutral (2)", 2);
    form->addRow("Choice Answer:", answerCombo_);
    root->addLayout(form);

    // Flag toggles section
    auto *flagHdr = new QHBoxLayout;
    flagHdr->addWidget(new QLabel("Mock Flags:", this));
    addFlagSpin_ = new QSpinBox(this);
    addFlagSpin_->setRange(0, 767);
    addFlagSpin_->setPrefix("F");
    auto *addFlagBtn = new QPushButton("+ Flag", this);
    addFlagBtn->setFixedHeight(22);
    connect(addFlagBtn, &QPushButton::clicked, this, [this] {
        const int f = addFlagSpin_->value();
        if (!flagChecks_.contains(f)) {
            const QString lbl = project_ && project_->sceneEvents()
                                    ? QString("F%1 · %2").arg(f).arg(project_->sceneEvents()->flagName(f, row_))
                                    : QString("Flag %1").arg(f);
            auto *cb = new QCheckBox(lbl, flagsBox_);
            flagChecks_.insert(f, cb);
            flagsLayout_->insertWidget(flagsLayout_->count() - 1, cb);
        }
        flagChecks_[f]->setChecked(true);
    });
    flagHdr->addStretch(1);
    flagHdr->addWidget(addFlagSpin_);
    flagHdr->addWidget(addFlagBtn);
    root->addLayout(flagHdr);

    auto *flagScroll = new QScrollArea(this);
    flagScroll->setWidgetResizable(true);
    flagScroll->setMaximumHeight(130);
    flagsBox_ = new QWidget(flagScroll);
    flagsLayout_ = new QVBoxLayout(flagsBox_);
    flagsLayout_->setContentsMargins(4, 4, 4, 4);
    flagsLayout_->setSpacing(2);
    flagsLayout_->addStretch(1);
    flagScroll->setWidget(flagsBox_);
    root->addWidget(flagScroll);

    statusLabel_ = new QLabel("Adjust mock state above and click Run Simulation.", this);
    statusLabel_->setWordWrap(true);
    statusLabel_->setStyleSheet("QLabel { color:#1e40af; font-size:11px; }");
    root->addWidget(statusLabel_);

    resultsList_ = new QListWidget(this);
    resultsList_->setObjectName("eventSimResults");
    resultsList_->setWordWrap(true);
    connect(resultsList_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        const int sel = item->data(Qt::UserRole).toInt();
        const int off = item->data(Qt::UserRole + 1).toInt();
        if (sel >= 0) emit openSceneRequested(sel, off);
    });
    root->addWidget(resultsList_, 1);
}

void EventSimulatorPanel::setContext(int row, int group, int singleEntry, int worldLocation) {
    const bool rowOrGroupChanged = (row != row_ || group != group_);
    row_ = row;
    group_ = group;
    singleEntry_ = singleEntry;
    worldLocation_ = worldLocation;

    const bool isWorld = EventAuthoring::isWorldMapRow(row);
    modeCombo_->setEnabled(!isWorld && singleEntry >= 0);
    if (isWorld) {
        targetLabel_->setText("World Location:");
        targetSpin_->setRange(1, 53);
        if (worldLocation > 0) targetSpin_->setValue(worldLocation);
    } else if (group == 1 || group == 2) {
        targetLabel_->setText("Target Town (1+):");
        targetSpin_->setRange(1, 255);
    } else if (group == 3 || group == 4) {
        targetLabel_->setText("Target Squad (0+):");
        targetSpin_->setRange(0, 255);
    } else {
        targetLabel_->setText("Target ID:");
        targetSpin_->setRange(0, 255);
    }

    if (rowOrGroupChanged) rebuildFlagToggles();
}

void EventSimulatorPanel::rebuildFlagToggles() {
    QMap<int, bool> prev;
    for (auto it = flagChecks_.cbegin(); it != flagChecks_.cend(); ++it)
        prev[it.key()] = it.value()->isChecked();
    flagChecks_.clear();
    while (auto *item = flagsLayout_->takeAt(0)) {
        if (auto *w = item->widget()) w->deleteLater();
        delete item;
    }
    if (project_ && project_->sceneEvents() && row_ >= 0) {
        const auto bytes = project_->sceneEvents()->program(row_);
        auto flags = EventSimulator::referencedFlags(bytes, row_, EventAuthoring::isWorldMapRow(row_) ? -1 : group_).values();
        std::sort(flags.begin(), flags.end());
        int shown = 0;
        for (int f : flags) {
            if (++shown > 24) break;
            const auto label = QString("F%1 · %2").arg(f).arg(project_->sceneEvents()->flagName(f, row_));
            auto *cb = new QCheckBox(label, flagsBox_);
            cb->setChecked(prev.value(f, false));
            flagChecks_.insert(f, cb);
            flagsLayout_->addWidget(cb);
        }
    }
    flagsLayout_->addStretch(1);
}

EventSimulationState EventSimulatorPanel::collectState() const {
    EventSimulationState s;
    for (auto it = flagChecks_.cbegin(); it != flagChecks_.cend(); ++it)
        s.flags[it.key()] = it.value()->isChecked();
    s.chaosFrame = chaosSlider_->value();
    s.goth = quint32(gothSpin_->value());
    s.defaultAnswer = answerCombo_->currentData().toInt();
    if (group_ == 1 || group_ == 2) s.targetTown = std::max(1, targetSpin_->value());
    else s.targetSquad = targetSpin_->value();
    return s;
}

void EventSimulatorPanel::runSimulation() {
    if (!project_ || !project_->sceneEvents() || row_ < 0) return;
    const auto state = collectState();
    EventSimulationResult res;
    if (EventAuthoring::isWorldMapRow(row_)) {
        res = EventSimulator::simulateWorldLocation(project_->rom(), *project_->sceneEvents(),
                                                    row_, targetSpin_->value(), state);
    } else {
        const int onlyEntry = (modeCombo_->currentData().toString() == "single") ? singleEntry_ : -1;
        res = EventSimulator::simulateGroup(project_->rom(), *project_->sceneEvents(),
                                            row_, group_, state, onlyEntry);
    }

    statusLabel_->setText(QString("Status: %1 · %2 steps · %3 handlers checked")
                              .arg(res.status)
                              .arg(res.totalSteps)
                              .arg(res.handlers.size()));

    resultsList_->clear();
    auto addLine = [&](const QString &text, int sceneSel = -1, int reqOff = -1) {
        auto *item = new QListWidgetItem(text, resultsList_);
        item->setData(Qt::UserRole, sceneSel);
        item->setData(Qt::UserRole + 1, reqOff);
    };

    if (res.switchedToRow >= 0) {
        addLine(QString("→ Load Event Row %1 (clear flags %2..%3)")
                    .arg(res.switchedToRow).arg(res.clearedFlagFrom).arg(res.clearedFlagTo));
    }
    for (const auto &sc : res.scenesPlayed) {
        QString s = QString("▶ Play Cutscene %1 (double-click to open)").arg(sc.selector);
        if (sc.rewardToken) s += QString(" [reward token %1]").arg(*sc.rewardToken);
        addLine(s, sc.selector, sc.offset);
    }
    for (auto it = res.flagChanges.cbegin(); it != res.flagChanges.cend(); ++it) {
        addLine(QString("⚑ %1 Flag %2 (%3)")
                    .arg(it.value() ? "SET" : "CLEAR")
                    .arg(it.key())
                    .arg(project_->sceneEvents()->flagName(it.key(), row_)));
    }
    for (const auto &ic : res.itemChanges) {
        addLine(QString("★ %1 %2 item #%3 (new count: %4)")
                    .arg(ic.delta >= 0 ? QString("+%1").arg(ic.delta) : QString::number(ic.delta))
                    .arg(ic.inventory)
                    .arg(ic.itemId)
                    .arg(ic.newCount));
    }
    for (const auto &r : res.recruits) {
        addLine(QString("✚ Recruit template #%1 (%2)").arg(r.templateId).arg(r.mode == 0 ? "squad" : "unit"));
    }
    if (res.gothDelta != 0)
        addLine(QString("¤ Goth %1%2").arg(res.gothDelta > 0 ? "+" : "").arg(res.gothDelta));
    if (res.chaosAfter != res.chaosBefore)
        addLine(QString("⚖ Chaos Frame: %1 -> %2").arg(res.chaosBefore).arg(res.chaosAfter));
    if (res.daysDelta != 0)
        addLine(QString("☀ Calendar %1%2 days").arg(res.daysDelta > 0 ? "+" : "").arg(res.daysDelta));
    for (auto it = res.worldRoadChanges.cbegin(); it != res.worldRoadChanges.cend(); ++it)
        addLine(QString("⇢ World Road %1: %2").arg(it.key()).arg(it.value() ? "OPEN" : "CLOSED"));
    for (auto it = res.townOwnerChanges.cbegin(); it != res.townOwnerChanges.cend(); ++it)
        addLine(QString("⚑ Town %1 Owner: %2").arg(it.key() + 1).arg(it.value() == 2 ? "Player" : it.value() == 4 ? "Enemy" : "Neutral"));
    if (res.transitionToken >= 0)
        addLine(QString("■ Transition request %1 · %2").arg(res.transitionToken).arg(EventScript::request(res.transitionToken).name));

    if (resultsList_->count() == 0)
        addLine("No side effects occurred under this mock state.");

    emit simulationCompleted(res);
}

} // namespace lordly
