#include "app/event_flow_editor.h"
#include "app/content_refresh.h"
#include "app/event_flag_links.h"
#include "app/event_rule_inspector.h"
#include "app/event_simulator_panel.h"
#include "app/event_tree_dialog.h"
#include "app/event_trigger_board.h"
#include "app/player_decision_dialog.h"
#include "app/scenario_flowchart_model.h"
#include "app/world_arrival_board.h"
#include "engine/event_authoring.h"
#include "engine/event_lifter.h"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace lordly {
namespace {
QLabel *label(const QString &text) {
    auto result = new QLabel(text);
    result->setWordWrap(true);
    return result;
}
} // namespace

EventFlowEditor::EventFlowEditor(Project *p, QUndoStack *undo, std::function<void()> changed, QWidget *parent)
    : QWidget(parent), project_(p), edits_(p, undo, this, std::move(changed)) {
    setObjectName("storyEventsView");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto split = new QSplitter;
    layout->addWidget(split, 1);
    auto browser = new QWidget;
    browser_ = new QVBoxLayout(browser);
    browser_->setContentsMargins(0, 0, 0, 0);
    browser->setMaximumWidth(315);
    split->addWidget(browser);
    auto left = new QWidget;
    auto leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    browser_->addWidget(new QLabel("Trigger"));
    triggerFilter_ = new QComboBox;
    triggerFilter_->setObjectName("storyTriggerFilter");
    triggerFilter_->setAccessibleName("Trigger");
    browser_->addWidget(triggerFilter_);
    sharedRuleBar_ = new QWidget;
    sharedRuleBar_->setObjectName("storySharedPreRules");
    sharedRuleBar_->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    auto sharedLayout = new QVBoxLayout(sharedRuleBar_);
    sharedLayout->setContentsMargins(2, 2, 2, 2);
    sharedRuleLabel_ = label({});
    sharedLayout->addWidget(sharedRuleLabel_);
    sharedRuleButton_ = new QPushButton("Shared rule…");
    sharedRuleButton_->setObjectName("storyOpenSharedPreRule");
    sharedLayout->addWidget(sharedRuleButton_);
    sharedRuleBar_->hide();

    connect(sharedRuleButton_, &QPushButton::clicked, this, [this] {
        if (selection().row == 65 && returnMissionRow_ >= 0) {
            const int back = returnMissionRow_;
            returnMissionRow_ = -1;
            if (openEventProgram)
                openEventProgram(back);
            else
                setRow(back);
        } else if ((selection().row >= 4 && selection().row <= 61) || EventAuthoring::newMissionSlot(selection().row)) {
            returnMissionRow_ = selection().row;
            if (openEventProgram)
                openEventProgram(65);
            else
                setRow(65);
        }
    });
    auto choices = new QPushButton("Player decisions…");
    choices->setObjectName("storyPlayerDecisions");
    browser_->addWidget(choices);
    choices->hide();
    connect(choices, &QPushButton::clicked, this, &EventFlowEditor::showDecisions);
    search_ = new QLineEdit;
    search_->setObjectName("storyEventSearch");
    search_->setPlaceholderText("Find a rule, place or character…");
    list_ = new QListWidget;
    list_->setObjectName("storyEventList");
    list_->setWordWrap(true);
    list_->setTextElideMode(Qt::ElideNone);
    auto *compactPage = new QWidget;
    auto *compactLay = new QVBoxLayout(compactPage);
    compactLay->setContentsMargins(0, 0, 0, 0);
    compactLay->setSpacing(4);
    compactLay->addWidget(search_);
    compactLay->addWidget(list_, 1);

    triggerBoard_ = new EventTriggerBoard(this);
    worldBoard_ = new WorldArrivalBoard(project_, this);

    auto *modeBar = new QHBoxLayout;
    modeBar->setContentsMargins(0, 0, 0, 0);
    modeBar->setSpacing(4);
    boardModeBtn_ = new QPushButton("Compact list", this);
    boardModeBtn_->setObjectName("storyToggleBoardList");
    boardModeBtn_->setCheckable(true);
    modeBar->addWidget(boardModeBtn_);
    simToggleBtn_ = new QPushButton("Simulate…", this);
    simToggleBtn_->setObjectName("storyToggleSimulator");
    simToggleBtn_->setCheckable(true);
    modeBar->addWidget(simToggleBtn_);
    modeBar->addStretch(1);
    leftLayout->addLayout(modeBar);

    leftStack_ = new QStackedWidget(this);
    leftStack_->addWidget(triggerBoard_); // 0: 6-swimlane Trigger Board
    leftStack_->addWidget(worldBoard_);   // 1: World Arrival Priority Stack
    leftStack_->addWidget(compactPage);   // 2: Compact flat list
    leftLayout->addWidget(leftStack_, 1);
    split->addWidget(left);

    connect(boardModeBtn_, &QPushButton::toggled, this, [this](bool checked) {
        listMode_ = checked;
        boardModeBtn_->setText(checked ? "Trigger board" : "Compact list");
        setSecondaryView(nullptr);
    });
    connect(triggerBoard_, &EventTriggerBoard::ruleSelected, this, [this](int idx) { selection_.select(idx); });
    connect(triggerBoard_, &EventTriggerBoard::addRuleRequested, this, [this](int grp) {
        QJsonObject draft{{"name", "New rule"}, {"group", grp}, {"nodes", QJsonArray{}}};
        editTree({}, {}, -1, draft);
    });
    connect(triggerBoard_, &EventTriggerBoard::editRuleRequested, this, [this](int idx) {
        if (idx >= 0 && idx < events_.size() && !events_[idx].authoredId.isEmpty()) {
            const auto id = events_[idx].authoredId;
            selection_.select(idx);
            editTree(id);
        }
    });
    connect(triggerBoard_, &EventTriggerBoard::convertRuleRequested, this, [this](int idx) {
        if (idx >= 0 && idx < events_.size()) {
            const auto event = events_[idx];
            edits_.convertRetailRule(selection().row, event);
        }
    });
    connect(triggerBoard_, &EventTriggerBoard::toggleDisabledRequested, this, [this](int idx) {
        if (idx >= 0 && idx < events_.size()) edits_.toggleRetailRule(selection().row, events_[idx]);
    });
    connect(triggerBoard_, &EventTriggerBoard::moveRuleRequested, this, [this](int idx, int delta) {
        if (idx >= 0 && idx < events_.size()) edits_.moveCustomRule(selection().row, events_, events_[idx], delta);
    });
    connect(triggerBoard_, &EventTriggerBoard::testRuleRequested, this, [this](int idx) {
        if (idx >= 0 && idx < events_.size()) openSimulatorFor(events_[idx].group, events_[idx].entry, -1);
    });
    connect(triggerBoard_, &EventTriggerBoard::flagClicked, this, [this](int flagId) {
        QDialog dlg(this);
        dlg.setWindowTitle(QString("Flag %1 References").arg(flagId));
        dlg.resize(560, 420);
        auto *lay = new QVBoxLayout(&dlg);
        auto *w = eventFlagLinks(
            project_, selection().row, flagId,
            [this, &dlg](int r, int off) {
                dlg.accept();
                if (openEventInstruction) openEventInstruction(r, off);
            },
            &dlg);
        if (w) lay->addWidget(w, 1);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
        connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        lay->addWidget(bb);
        dlg.exec();
    });
    connect(triggerBoard_, &EventTriggerBoard::sceneClicked, this, [this](int sel, int off) {
        if (off >= 0) selectOffset(off);
        const auto current = selection();
        if (editCutsceneWithRule)
            editCutsceneWithRule(sel, current.row, off, current.authoredId);
        else if (editCutscene)
            editCutscene(sel, current.row, off);
    });
    connect(worldBoard_, &WorldArrivalBoard::ruleSelected, this, [this](int index) {
        for (const auto &event : events_)
            for (const auto &action : event.actions)
                for (const auto &field : action.fields)
                    if (field.mode == StoryField::WorldRule && field.location == selection().worldLocation &&
                        field.rule == index) {
                        const int offset = field.offset;
                        selectOffset(offset);
                        return;
                    }
    });
    connect(worldBoard_, &WorldArrivalBoard::rulesChanged, this, [this](int loc, const QJsonArray &rules) {
        try {
            auto next = *project_->sceneEvents();
            next.setWorldRules(loc, rules);
            edits_.commit(next);
            if (selection().row == 0) worldBoard_->setLocation(0, loc);
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(worldBoard_, &WorldArrivalBoard::openTargetMission, this, [this](int targetRow) {
        if (openEventProgram) openEventProgram(targetRow);
    });
    connect(worldBoard_, &WorldArrivalBoard::testLocationRequested, this, [this](int r, int loc) {
        openSimulatorFor(-1, -1, loc);
        Q_UNUSED(r);
    });
    auto addRow = new QVBoxLayout;
    addRow->setContentsMargins(0, 0, 0, 0);
    addRow->setSpacing(4);
    auto add = new QPushButton("Add rule…");
    add->setObjectName("storyCreateEvent");
    add->setEnabled(false);
    addRow->addWidget(add);
    connect(add, &QPushButton::clicked, this, [this] { editTree(); });
    auto addCutscene = new QPushButton("+ Cutscene rule…");
    addCutscene->setObjectName("storyQuickCutsceneRule");
    addCutscene->setEnabled(false);
    addCutscene->setToolTip("Add a rule that plays an existing or newly created cutscene at this trigger.");
    addRow->addWidget(addCutscene);
    connect(addCutscene, &QPushButton::clicked, this, [this] {
        QJsonObject draft;
        int grp = selection().row == 1 ? 0 : 5;
        if (selection_.index() >= 0 && selection_.index() < events_.size()) {
            const auto &sel = events_[selection_.index()];
            grp = sel.group;
            if (sel.ruleIndex >= 0) {
                draft["relativeTo"] = sel.authoredId.isEmpty() ? QJsonValue(sel.entry) : QJsonValue(sel.authoredId);
                draft["after"] = true;
            }
            draft["target"] = model_.at(selection_.index()).summary.target;
        }
        draft["name"] = "New cutscene rule";
        draft["group"] = grp;
        const int selScene = preferredEventSceneSelector(project_, selection().row, grp);
        draft["nodes"] = QJsonArray{QJsonObject{{"type", "scene"}, {"scene", selScene}}};
        editTree({}, {0}, -1, draft);
    });
    browser_->addLayout(addRow);
    auto flags = new QPushButton("Flags…");
    flags->setObjectName("storyFlags");
    browser_->addWidget(flags);
    browser_->addWidget(sharedRuleBar_);
    browser_->addStretch();
    connect(flags, &QPushButton::clicked, this, [this] { edits_.editFlags(); });

    auto *rightSplit = new QSplitter(Qt::Vertical);
    rightSplit->setMinimumWidth(285);
    inspector_ = new EventRuleInspector(*this, project_, edits_);
    inspector_->showDecisions = [this] { showDecisions(); };
    inspector_->focusStep = [this](int offset, QVector<int> path) {
        QScopedValueRollback<bool> guard(inspecting_, true);
        selection_.select(selection_.index(), offset, std::move(path));
    };
    rightSplit->addWidget(inspector_);
    simPanel_ = new EventSimulatorPanel(project_, this);
    simPanel_->hide();
    rightSplit->addWidget(simPanel_);
    rightSplit->setStretchFactor(0, 2);
    rightSplit->setStretchFactor(1, 1);
    split->addWidget(rightSplit);
    split->setStretchFactor(1, 2);
    split->setStretchFactor(2, 1);
    split->setSizes({303, 620, 450});
    connect(simToggleBtn_, &QPushButton::toggled, this, [this](bool checked) { selection_.setSimulatorOpen(checked); });
    connect(simPanel_, &EventSimulatorPanel::invalidated, this, [this] {
        triggerBoard_->clearSimulation();
        worldBoard_->clearSimulation();
        if (simulationCleared) simulationCleared();
    });
    watchProjectChanges(undo, this, Domain::All, [this](const ProjectChangeSet &changes) {
        simPanel_->invalidate(changes.domains.testFlag(Domain::Events));
    });
    connect(simPanel_, &EventSimulatorPanel::simulationCompleted, this, [this](const EventSimulationResult &res) {
        triggerBoard_->applySimulation(res);
        if (EventAuthoring::isWorldMapRow(selection().row) && selection().worldLocation > 0)
            worldBoard_->applySimulation(res);
        if (simulationFinished) simulationFinished(res);
    });
    connect(simPanel_, &EventSimulatorPanel::openSceneRequested, this, [this](int sel, int off) {
        if (off >= 0) selectOffset(off);
        const auto current = selection();
        if (editCutsceneWithRule)
            editCutsceneWithRule(sel, current.row, off, current.authoredId);
        else if (editCutscene)
            editCutscene(sel, current.row, off);
    });
    notice_ = label({});
    notice_->setObjectName("storyEventNotice");
    layout->addWidget(notice_);
    connect(search_, &QLineEdit::textChanged, this, [this] { filter(); });
    connect(triggerFilter_, &QComboBox::currentIndexChanged, this, [this] {
        filter();
        triggerBoard_->setTriggerFilter(triggerFilter_->currentData().toString());
    });

    connect(list_, &QListWidget::currentRowChanged, this, [this](int index) { selection_.select(index); });
    selection_.changed = [this] { renderSelection(); };
    edits_.selectAuthoredRule = [this](QString id) { selectAuthoredRule(id); };
    edits_.selectOffset = [this](int offset) { selectOffset(offset); };
    edits_.error = [this](QString error) { notice_->setText(error); };
}

void EventFlowEditor::setBrowser(QWidget *widget) {
    browser_->insertWidget(0, widget);
}

void EventFlowEditor::setSecondaryView(QWidget *view) {
    secondary_ = view;
    boardModeBtn_->setVisible(!view);
    if (view) {
        if (leftStack_->indexOf(view) < 0) leftStack_->addWidget(view);
        leftStack_->setCurrentWidget(view);
    } else {
        const auto &current = selection();
        const bool world = EventAuthoring::isWorldMapRow(current.row) && current.worldLocation > 0;
        leftStack_->setCurrentIndex(listMode_ ? 2 : world ? 1 : 0);
    }
}

void EventFlowEditor::openSimulatorFor(int group, int entry, int worldLocation) {
    if (entry >= 0) {
        for (int i = 0; i < events_.size(); ++i)
            if (events_[i].entry == entry && events_[i].group == group) {
                selection_.select(i);
                break;
            }
        if (selection().entryOffset != entry || selection().triggerGroup != group) return;
    }
    if (entry < 0 && group >= 0 && selection().triggerGroup != group) {
        for (int i = 0; i < events_.size(); ++i)
            if (events_[i].group == group) {
                selection_.select(i);
                break;
            }
        if (selection().triggerGroup != group) return;
    }
    if (worldLocation > 0 && worldLocation != selection().worldLocation) setRow(selection().row, -1, worldLocation);
    if (entry >= 0 && EventAuthoring::isWorldMapRow(selection().row)) return;
    selection_.setSimulatorOpen(true);
    simPanel_->setScope(entry >= 0 ? SimulationScope::SingleRule : SimulationScope::WholeTriggerGroup);
    simPanel_->runSimulation();
}

void EventFlowEditor::setRow(int row, int entryFilter, int worldLocation) {
    const QString previousTrigger = row == selection().row ? triggerFilter_->currentData().toString() : QString{};
    const QSignalBlocker blockTrigger(triggerFilter_), blockList(list_);
    triggerFilter_->clear();
    triggerFilter_->addItem("All triggers");
    entryFilter_ = entryFilter;
    events_.clear();
    model_ = {};
    const auto oldProgram = std::exchange(program_, QByteArray{});
    notice_->clear();
    list_->clear();
    findChild<QPushButton *>("storyCreateEvent")->setEnabled(EventAuthoring::supported(row));
    if (auto quickCut = findChild<QPushButton *>("storyQuickCutsceneRule"))
        quickCut->setEnabled(EventAuthoring::supported(row));
    decisions_.clear();
    findChild<QPushButton *>("storyPlayerDecisions")->hide();
    try {
        if (row >= 0) {
            if (row != 65 && !((row >= 4 && row <= 61) || EventAuthoring::newMissionSlot(row))) returnMissionRow_ = -1;
            program_ = project_->sceneEvents()->program(row);
            if (row == selection().row && program_ != oldProgram) simPanel_->invalidate();
            events_ = EventRowPresentationModel::readEvents(*project_, row);
            if (std::any_of(events_.cbegin(), events_.cend(), [](const auto &e) {
                    return std::any_of(e.actions.cbegin(), e.actions.cend(),
                                       [](const auto &a) { return a.answerScene >= 0; });
                })) {
                decisions_ = EventFlow::playerDecisions(
                    events_, program_, *project_->scenePrograms(), *project_->dialogues(),
                    project_->sceneEvents()->flagEdits()[QString::number(row)].toObject()["gates"].toObject(), row);
                findChild<QPushButton *>("storyPlayerDecisions")->setVisible(!decisions_.isEmpty());
            }
        }

        model_ = EventRowPresentationModel(*project_, row, events_);
        for (int n = 0; n < events_.size(); ++n) {
            const auto &event = events_[n];
            const auto &summary = model_.at(n).summary;
            if (triggerFilter_->findData(event.trigger) < 0) triggerFilter_->addItem(event.trigger, event.trigger);
            QString title = event.title;
            if (!event.authoredId.isEmpty() && !summary.targetLabel.isEmpty()) title = summary.targetLabel + " · " + title;
            if (event.simpleVisit && !event.actions.isEmpty()) title += "\n" + event.actions.first().title;
            auto item = new QListWidgetItem(list_);
            item->setData(Qt::UserRole, event.entry);
            item->setData(Qt::UserRole + 2, title);
            item->setData(Qt::UserRole + 3, event.authoredId);
            QString search = title + " " + event.trigger + " " + summary.details.join(" ");
            for (const auto &action : event.actions)
                search += " " + action.title + " " + action.detail + " " + storyConditionText(action.condition);
            for (const auto &condition : event.requirements)
                search += " " + condition.title + " " + storyConditionText(condition.condition);
            item->setData(Qt::UserRole + 1, search);
        }
        const int restore = triggerFilter_->findData(previousTrigger);
        if (restore > 0 && entryFilter_ < 0) triggerFilter_->setCurrentIndex(restore);
        if (EventAuthoring::isWorldMapRow(row) && worldLocation > 0) {
            worldBoard_->setLocation(row, worldLocation);
            if (entryFilter < 0 && worldLocation * 2 + 2 <= program_.size())
                entryFilter_ = u16(program_, worldLocation * 2);
        }
        rebuildBoard(row);
        selection_.reset(row, entryFilter_, worldLocation);
    } catch (const std::exception &e) {
        events_.clear();
        model_ = {};
        list_->clear();
        triggerBoard_->setRules(row, false, false, {});
        selection_.reset(row, -1, worldLocation);
        notice_->setText(QString::fromUtf8(e.what()));
    }
    setSecondaryView(secondary_);
}

void EventFlowEditor::rebuildBoard(int row) {
    QVector<EventRuleCard::Info> cards;
    for (int n = 0; n < model_.size(); ++n) {
        auto info = model_.at(n).summary;
        if (info.isRetail && !info.disabled && EventRuleEditService::canChangeTrigger(row, events_[n]))
            info.liftable = EventLifter::lift(program_, row, info.group, info.entry).ok;
        cards << info;
    }
    triggerBoard_->setRules(row, EventAuthoring::supported(row), program_.size() >= 2 && u16(program_, 0) == 2, cards);
}

void EventFlowEditor::renderSelection() {
    const auto current = selection();
    const int index = selection_.index();
    const auto *rule = index < 0 ? nullptr : &model_.at(index);
    {
        const QSignalBlocker listBlock(list_), triggerBlock(triggerFilter_), searchBlock(search_), simBlock(simToggleBtn_);
        if (rule && triggerFilter_->currentIndex() > 0 && triggerFilter_->currentData() != rule->summary.trigger)
            triggerFilter_->setCurrentIndex(0);
        if (rule && !list_->item(index)->data(Qt::UserRole + 1).toString().contains(search_->text(), Qt::CaseInsensitive))
            search_->clear();
        filter(false);
        list_->setCurrentRow(index);
        simToggleBtn_->setChecked(selection_.simulatorOpen());
    }
    triggerBoard_->setTriggerFilter(triggerFilter_->currentData().toString());
    triggerBoard_->selectEventIndex(index);
    if (current.row == 0 && index >= 0) {
        int arrival = -1;
        for (const auto &action : events_[index].actions) {
            if (action.instructions.isEmpty() || action.instructions.last() < current.instruction) continue;
            if (!action.fields.isEmpty() && action.fields.first().mode == StoryField::WorldRule) {
                arrival = action.fields.first().rule;
                break;
            }
        }
        worldBoard_->selectRule(arrival);
    }
    if (!inspecting_) inspector_->display(current, events_, rule, program_, !decisions_.isEmpty());
    simPanel_->setContext(current, rule ? rule->summary : EventRuleSummary{});
    simPanel_->setVisible(selection_.simulatorOpen());
    if (!selection_.simulatorOpen()) simPanel_->invalidate();
    if (selectionChanged) selectionChanged(current);
}

void EventFlowEditor::updateSharedRuleBar() {
    const bool isMission =
        (selection().row >= 4 && selection().row <= 61) || EventAuthoring::newMissionSlot(selection().row);
    if (selection().row == 65 && returnMissionRow_ >= 0) {
        sharedRuleLabel_->setText("Shared pre-scenario rules (Row 65 · runs before every scenario)");
        sharedRuleButton_->setText("Back to scenario");
        sharedRuleBar_->setVisible(true);
    } else if (isMission) {
        const QString trigger = triggerFilter_->currentData().toString();
        sharedRuleLabel_->setText("Phase 0: Shared defeat rule (Row 65) runs before Scenario rules");
        sharedRuleButton_->setText("Shared rule…");
        sharedRuleBar_->setVisible(trigger.isEmpty() || trigger == "Character defeated");
    } else {
        sharedRuleBar_->setVisible(false);
    }
}
void EventFlowEditor::filter(bool selectFirst) {
    updateSharedRuleBar();
    int first = -1;
    const QString trigger = triggerFilter_->currentData().toString();
    for (int n = 0; n < list_->count(); ++n) {
        const auto &event = events_[n];
        auto item = list_->item(n);
        const bool hidden = (entryFilter_ >= 0 && event.entry != entryFilter_ && event.entry != selection().entryOffset) ||
                            (!trigger.isEmpty() && event.trigger != trigger) ||
                            !item->data(Qt::UserRole + 1).toString().contains(search_->text(), Qt::CaseInsensitive);
        item->setHidden(hidden);
        QString title = item->data(Qt::UserRole + 2).toString();
        if (event.disabled)
            title = "[Disabled] " + title;
        else if (event.ruleIndex >= 0)
            title = QString("%1. %2").arg(event.ruleIndex + 1).arg(title);
        auto font = item->font();
        font.setItalic(event.disabled);
        item->setFont(font);
        item->setText(trigger.isEmpty() ? event.trigger + "\n" + title : title);
        if (!hidden && first < 0) first = n;
    }
    if (selectFirst && (selection_.index() < 0 || list_->item(selection_.index())->isHidden())) selection_.select(first);
}

int EventFlowEditor::selectedOffset() const {
    return selection().instruction;
}
void EventFlowEditor::selectOffset(int offset) {
    selection_.selectOffset(offset);
}
void EventFlowEditor::selectAuthoredRule(QString id, QVector<int> path) {
    selection_.selectAuthored(std::move(id), std::move(path));
}
void EventFlowEditor::editChartStep(int row, int offset, QWidget *owner) {
    if (row != selection().row) setRow(row);
    selectOffset(offset);
    inspector_->editChartStep(row, offset, owner);
}
void EventFlowEditor::editTree(QString id, QVector<int> path, int offset, QJsonObject draft) {
    edits_.openScene = {};
    if (editCutscene || editCutsceneWithRule)
        edits_.openScene = [this](int scene, int row, QString id) {
            if (editCutsceneWithRule)
                editCutsceneWithRule(scene, row, -1, id);
            else if (editCutscene)
                editCutscene(scene, row, -1);
        };
    edits_.editTree(selection().row, events_.value(selection_.index()), id, path, offset, draft);
}
void EventFlowEditor::showDecisions() {
    showPlayerDecisions(this, project_, edits_, selection().row, selection().entryOffset, decisions_, events_,
                        editCutscene, [this](QJsonObject draft) { editTree({}, {}, -1, draft); });
}
} // namespace lordly
