#include "app/event_simulator_panel.h"
#include "app/event_tree_dialog.h"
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
    modeCombo_->addItem("Whole trigger group", "group");
    modeCombo_->addItem("Selected rule only", "single");
    form->addRow("Scope:", modeCombo_);

    targetLabel_ = new QLabel("Target Town / Squad:", this);
    targetSpin_ = new QSpinBox(this);
    targetSpin_->setObjectName("eventSimTarget");
    targetSpin_->setRange(0, 255);
    targetSpin_->setValue(1);
    form->addRow(targetLabel_, targetSpin_);

    auto *chaosRow = new QHBoxLayout;
    chaosSlider_ = new QSlider(Qt::Horizontal, this);
    chaosSlider_->setRange(0, 100);
    chaosSlider_->setValue(50);
    chaosValLabel_ = new QLabel("50", this);
    chaosValLabel_->setFixedWidth(28);
    connect(chaosSlider_, &QSlider::valueChanged, this,
            [this](int v) { chaosValLabel_->setText(QString::number(v)); });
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
            const QString lbl =
                project_ && project_->sceneEvents()
                    ? QString("F%1 · %2").arg(f).arg(project_->sceneEvents()->flagName(f, context_.row))
                    : QString("Flag %1").arg(f);
            auto *cb = new QCheckBox(lbl, flagsBox_);
            connect(cb, &QCheckBox::toggled, this, [this] { invalidate(); });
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

    banner_ = new QLabel(this);
    banner_->setObjectName("eventSimScope");
    banner_->setWordWrap(true);
    banner_->setTextFormat(Qt::PlainText);
    root->addWidget(banner_);
    auto dirty = [this] { invalidate(); };
    connect(modeCombo_, &QComboBox::currentIndexChanged, this, dirty);
    connect(targetSpin_, &QSpinBox::valueChanged, this, dirty);
    connect(chaosSlider_, &QSlider::valueChanged, this, dirty);
    connect(gothSpin_, &QSpinBox::valueChanged, this, dirty);
    connect(answerCombo_, &QComboBox::currentIndexChanged, this, dirty);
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

void EventSimulatorPanel::setContext(const EventSelection &context, const EventRuleSummary &rule) {
    const bool groupChanged = context.row != context_.row || context.triggerGroup != context_.triggerGroup;
    const bool changed = groupChanged || context.entryOffset != context_.entryOffset ||
                         context.authoredId != context_.authoredId ||
                         context.worldLocation != context_.worldLocation || rule.target != rule_.target;
    context_ = context;
    rule_ = rule;
    if (!changed) return;
    invalidate();
    const bool world = EventAuthoring::isWorldMapRow(context.row);
    const bool town = context.triggerGroup == 1 || context.triggerGroup == 2;
    const bool squad = context.triggerGroup == 3 || context.triggerGroup == 4;
    modeCombo_->setEnabled(!world && context.entryOffset >= 0);
    if (!modeCombo_->isEnabled()) setScope(SimulationScope::WholeTriggerGroup);
    targetLabel_->setText(world ? "Map location" : town ? "Target town" : "Target squad");
    targetLabel_->setVisible(world || town || squad);
    targetSpin_->setVisible(world || town || squad);
    targetSpin_->setRange(world || town ? 1 : 0, world ? 53 : 255);
    if (world && context.worldLocation > 0)
        targetSpin_->setValue(context.worldLocation);
    else if (rule.target >= 0)
        targetSpin_->setValue(rule.target);
    if (groupChanged) rebuildFlagToggles();
}

void EventSimulatorPanel::setScope(SimulationScope scope) {
    modeCombo_->setCurrentIndex(
        modeCombo_->findData(scope == SimulationScope::SingleRule ? "single" : "group"));
}

void EventSimulatorPanel::invalidate(bool revision) {
    if (hasResult_) {
        hasResult_ = false;
        resultsList_->clear();
        banner_->clear();
        statusLabel_->setText("Run simulation to see results for the current inputs.");
        emit invalidated();
    }
    if (revision) rebuildFlagToggles();
}

EventSimulationRequest EventSimulatorPanel::request() const {
    const auto scope = modeCombo_->currentData() == "single" ? SimulationScope::SingleRule
                                                             : SimulationScope::WholeTriggerGroup;
    return {context_.row,
            context_.triggerGroup,
            scope,
            context_.authoredId,
            context_.entryOffset,
            EventAuthoring::isWorldMapRow(context_.row) ? targetSpin_->value() : -1,
            collectState()};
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
    if (project_ && project_->sceneEvents() && context_.row >= 0) {
        const auto bytes = project_->sceneEvents()->program(context_.row);
        auto flags =
            EventSimulator::referencedFlags(
                bytes, context_.row, EventAuthoring::isWorldMapRow(context_.row) ? -1 : context_.triggerGroup)
                .values();
        std::sort(flags.begin(), flags.end());
        int shown = 0;
        for (int f : flags) {
            if (++shown > 24) break;
            const auto label =
                QString("F%1 · %2").arg(f).arg(project_->sceneEvents()->flagName(f, context_.row));
            auto *cb = new QCheckBox(label, flagsBox_);
            cb->setChecked(prev.value(f, false));
            connect(cb, &QCheckBox::toggled, this, [this] { invalidate(); });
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
    if (context_.triggerGroup == 1 || context_.triggerGroup == 2)
        s.targetTown = std::max(1, targetSpin_->value());
    else
        s.targetSquad = targetSpin_->value();
    return s;
}

void EventSimulatorPanel::runSimulation() {
    if (!project_ || !project_->sceneEvents() || context_.row < 0) return;
    const auto run = request();
    const bool single = run.scope == SimulationScope::SingleRule;
    invalidate();
    if (single && run.entryOffset < 0) return;
    EventSimulationResult res;
    QStringList scope{QString("Row %1").arg(run.row)};
    try {
        if (run.worldLocation >= 0) {
            scope << (run.row == 0 ? "World arrival" : "Area investigation")
                  << QString("Location %1").arg(run.worldLocation);
            res = EventSimulator::simulateWorldLocation(project_->rom(), *project_->sceneEvents(), run.row,
                                                        run.worldLocation, run.inputs);
        } else {
            scope << (rule_.trigger.isEmpty() ? EventAuthoring::triggers().value(run.trigger)
                                              : rule_.trigger);
            if (run.trigger >= 1 && run.trigger <= 4) {
                const int target = run.trigger <= 2 ? run.inputs.targetTown : run.inputs.targetSquad;
                scope << eventTargets(project_, run.row, run.trigger)
                             .value(target, QString("Target %1").arg(target));
            }
            if (single) scope << rule_.title;
            res = EventSimulator::simulateGroup(project_->rom(), *project_->sceneEvents(), run.row,
                                                run.trigger, run.inputs, single ? run.entryOffset : -1);
            if (single && (res.handlers.size() != 1 || res.handlers.first().authoredId != run.authoredId))
                throw Error("This rule has changed. Select it again.");
        }
    } catch (const std::exception &error) {
        statusLabel_->setText(QString::fromUtf8(error.what()));
        return;
    }
    scope << (single ? "Selected rule only" : "Whole trigger group");
    hasResult_ = true;
    banner_->setText(scope.join(" · "));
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

    for (const auto &handler : res.handlers) {
        const auto title = handler.title.isEmpty() ? QString("Entry %1").arg(handler.entry) : handler.title;
        addLine(handler.outcome() + " · " + title +
                (handler.skipReason.isEmpty() ? QString{} : " · " + handler.skipReason));
    }
    for (int entry : res.notReached)
        addLine(QString("Not reached · Entry %1").arg(entry));
    if (res.handlers.isEmpty() && res.status != "completed") addLine("Unsupported · " + res.status);
    if (res.matchedArrivalRule >= 0)
        addLine(QString("Matched · Arrival rule %1").arg(res.matchedArrivalRule + 1));
    if (res.switchedToRow >= 0) {
        addLine(QString("→ Load Event Row %1 (clear flags %2..%3)")
                    .arg(res.switchedToRow)
                    .arg(res.clearedFlagFrom)
                    .arg(res.clearedFlagTo));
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
                    .arg(project_->sceneEvents()->flagName(it.key(), context_.row)));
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
        addLine(QString("⚑ Town %1 Owner: %2")
                    .arg(it.key() + 1)
                    .arg(it.value() == 2   ? "Player"
                         : it.value() == 4 ? "Enemy"
                                           : "Neutral"));
    if (res.transitionToken >= 0)
        addLine(QString("■ Transition request %1 · %2")
                    .arg(res.transitionToken)
                    .arg(EventScript::request(res.transitionToken).name));

    if (resultsList_->count() == 0) addLine("No side effects occurred under this mock state.");

    emit simulationCompleted(res);
}

} // namespace lordly
