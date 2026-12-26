#include "app/event_flow_editor.h"
#include "app/content_refresh.h"
#include "app/event_flag_links.h"
#include "app/event_rule_inspector.h"
#include "app/event_tree_dialog.h"
#include "app/event_trigger_board.h"
#include "app/player_decision_dialog.h"
#include "app/scenario_flowchart_model.h"
#include "app/world_arrival_board.h"
#include "engine/event_authoring.h"
#include "engine/event_context.h"
#include "engine/event_lifter.h"
#include "engine/event_script.h"
#include "engine/event_templates.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCursor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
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
    layout->setSpacing(4);
    split_ = new QSplitter;
    split_->setObjectName("eventFlowSplitter");
    split_->setHandleWidth(6);
    split_->setChildrenCollapsible(false);
    layout->addWidget(split_, 1);

    // Zone 2: Framed left navigation & filter sidebar
    navPanel_ = new QFrame;
    navPanel_->setObjectName("eventNavPanel");
    navPanel_->setStyleSheet(
        "QFrame#eventNavPanel { background: #e9d7b1; border: 1px solid #bfa46f; border-radius: 5px; }");
    navPanel_->setMinimumWidth(268);
    navPanel_->setMaximumWidth(320);
    browser_ = new QVBoxLayout(navPanel_);
    browser_->setContentsMargins(8, 8, 8, 8);
    browser_->setSpacing(8);

    auto *toolsGroup = new QGroupBox("Filter && Tools");
    toolsGroup->setObjectName("eventFilterToolsGroup");
    auto *toolsLay = new QVBoxLayout(toolsGroup);
    toolsLay->setContentsMargins(8, 8, 8, 8);
    toolsLay->setSpacing(6);
    toolsLay->addWidget(new QLabel("Trigger"));
    triggerFilter_ = new QComboBox;
    triggerFilter_->setObjectName("storyTriggerFilter");
    triggerFilter_->setAccessibleName("Trigger");
    toolsLay->addWidget(triggerFilter_);
    auto choices = new QPushButton("Player decisions…");
    choices->setObjectName("storyPlayerDecisions");
    toolsLay->addWidget(choices);
    choices->hide();
    connect(choices, &QPushButton::clicked, this, &EventFlowEditor::showDecisions);
    auto flags = new QPushButton("Flags…");
    flags->setObjectName("storyFlags");
    toolsLay->addWidget(flags);
    connect(flags, &QPushButton::clicked, this, [this] {
        QSet<int> used;
        for (int n = 0; n < model_.size(); ++n) {
            const auto &s = model_.at(n).summary;
            for (const auto &f : s.flagsRead) used.insert(f.first);
            for (const auto &f : s.flagsWritten) used.insert(f.first);
        }
        edits_.editFlags(selection().row, used);
    });
    browser_->addWidget(toolsGroup);

    sharedRuleBar_ = new QFrame;
    sharedRuleBar_->setObjectName("storySharedPreRules");
    sharedRuleBar_->setStyleSheet(
        "QFrame#storySharedPreRules { background: #f8efe0; border: 1px dashed #b98a60; border-radius: 5px; }");
    sharedRuleBar_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto sharedLayout = new QVBoxLayout(sharedRuleBar_);
    sharedLayout->setContentsMargins(8, 6, 8, 6);
    sharedLayout->setSpacing(4);
    sharedRuleLabel_ = label({});
    sharedRuleLabel_->setStyleSheet("QLabel { font-size: 11px; color: #3b2816; background: transparent; border: none; }");
    sharedLayout->addWidget(sharedRuleLabel_);
    sharedRuleButton_ = new QPushButton("Shared rule…");
    sharedRuleButton_->setObjectName("storyOpenSharedPreRule");
    sharedLayout->addWidget(sharedRuleButton_);
    sharedRuleBar_->hide();
    browser_->addWidget(sharedRuleBar_);
    browser_->addStretch();
    split_->addWidget(navPanel_);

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

    // Zone 3: Framed center rules panel with unified action bar
    auto *rulesPanel = new QFrame;
    rulesPanel->setObjectName("eventRulesPanel");
    rulesPanel->setStyleSheet(
        "QFrame#eventRulesPanel { background: #f3e6ca; border: 1px solid #bfa46f; border-radius: 5px; }");
    auto leftLayout = new QVBoxLayout(rulesPanel);
    leftLayout->setContentsMargins(8, 8, 8, 8);
    leftLayout->setSpacing(6);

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
    triggerBoard_->setProject(project_);
    worldBoard_ = new WorldArrivalBoard(project_, this);

    rulesActionBar_ = new QWidget;
    rulesActionBar_->setObjectName("eventRulesActionBar");
    auto *modeBar = new QHBoxLayout(rulesActionBar_);
    modeBar->setContentsMargins(0, 0, 0, 0);
    modeBar->setSpacing(6);

    addRuleBtn_ = new QPushButton("+ Add rule…", rulesActionBar_);
    addRuleBtn_->setObjectName("storyCreateEvent");
    addRuleBtn_->setEnabled(false);
    addRuleBtn_->setToolTip("Add a new custom rule to this event row.");
    modeBar->addWidget(addRuleBtn_);
    connect(addRuleBtn_, &QPushButton::clicked, this, [this] { editTree(); });

    addCutsceneBtn_ = new QPushButton("+ Cutscene rule…", rulesActionBar_);
    addCutsceneBtn_->setObjectName("storyQuickCutsceneRule");
    addCutsceneBtn_->setEnabled(false);
    addCutsceneBtn_->setToolTip("Add a rule that plays an existing or newly created cutscene at this trigger.");
    modeBar->addWidget(addCutsceneBtn_);
    connect(addCutsceneBtn_, &QPushButton::clicked, this, [this] {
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

    templatesBtn_ = new QPushButton("Templates…", rulesActionBar_);
    templatesBtn_->setObjectName("storyTemplatesButton");
    templatesBtn_->setToolTip("Insert a standard Opening, Town, Encounter, Defeat, or Victory event template.");
    templatesBtn_->setEnabled(false);
    modeBar->addWidget(templatesBtn_);

    copyScenarioBtn_ = new QPushButton("Copy from scenario…", rulesActionBar_);
    copyScenarioBtn_->setObjectName("storyCopyFromScenarioButton");
    copyScenarioBtn_->setToolTip("Copy rules from another scenario into this one with automatic battlefield and location remapping.");
    copyScenarioBtn_->setEnabled(false);
    modeBar->addWidget(copyScenarioBtn_);

    modeBar->addStretch(1);

    boardModeBtn_ = new QPushButton("Compact list", rulesActionBar_);
    boardModeBtn_->setObjectName("storyToggleBoardList");
    boardModeBtn_->setCheckable(true);
    boardModeBtn_->setToolTip("Switch between grouped rule cards and a compact flat list.");
    modeBar->addWidget(boardModeBtn_);

    leftLayout->addWidget(rulesActionBar_);

    auto *divider = new QFrame;
    divider->setFrameShape(QFrame::HLine);
    divider->setFixedHeight(1);
    divider->setStyleSheet("QFrame { background: #d5c199; border: none; }");
    rulesDivider_ = divider;
    leftLayout->addWidget(rulesDivider_);

    connect(templatesBtn_, &QPushButton::clicked, this, &EventFlowEditor::showTemplatesDialog);
    connect(copyScenarioBtn_, &QPushButton::clicked, this, &EventFlowEditor::showCopyFromScenarioDialog);

    leftStack_ = new QStackedWidget(this);
    leftStack_->addWidget(triggerBoard_); // 0: 6-swimlane rules view
    leftStack_->addWidget(worldBoard_);   // 1: World Arrival Priority Stack
    leftStack_->addWidget(compactPage);   // 2: Compact flat list
    leftLayout->addWidget(leftStack_, 1);
    split_->addWidget(rulesPanel);

    connect(boardModeBtn_, &QPushButton::toggled, this, [this](bool checked) {
        listMode_ = checked;
        boardModeBtn_->setText(checked ? "Card view" : "Compact list");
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
    connect(triggerBoard_, &EventTriggerBoard::copyRuleRequested, this,
            &EventFlowEditor::showCopyRuleMenu);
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
    connect(triggerBoard_, &EventTriggerBoard::openSharedDefeatRequested, this, [this] {
        if ((selection().row >= 4 && selection().row <= 61) || EventAuthoring::newMissionSlot(selection().row)) {
            returnMissionRow_ = selection().row;
            if (openEventProgram)
                openEventProgram(65);
            else
                setRow(65);
        }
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
    watchProjectChanges(undo, this, Domain::GameRules | Domain::Classes, [this](const ProjectChangeSet &) {
        if (selection().row >= 0)
            rebuildBoard(selection().row);
    });

    // Zone 4: Framed right rule inspector
    inspector_ = new EventRuleInspector(*this, project_, edits_);
    inspector_->setMinimumWidth(260);
    inspector_->showDecisions = [this] { showDecisions(); };
    inspector_->focusStep = [this](int offset, QVector<int> path) {
        QScopedValueRollback<bool> guard(inspecting_, true);
        selection_.select(selection_.index(), offset, std::move(path));
    };
    split_->addWidget(inspector_);
    split_->setStretchFactor(0, 0);
    split_->setStretchFactor(1, 2);
    split_->setStretchFactor(2, 1);
    split_->setSizes({272, 565, 415});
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
    edits_.selectAuthoredRuleAt = [this](QString id, QVector<int> path) { selectAuthoredRule(std::move(id), std::move(path)); };
    edits_.selectOffset = [this](int offset) { selectOffset(offset); };
    edits_.error = [this](QString error) { notice_->setText(error); };
    edits_.openScene = [this](int scene, int row, QString id) {
        if (editCutsceneWithRule)
            editCutsceneWithRule(scene, row, -1, id);
        else if (editCutscene)
            editCutscene(scene, row, -1);
    };
}

void EventFlowEditor::setBrowser(QWidget *widget) {
    browser_->insertWidget(0, widget);
}

void EventFlowEditor::setSingleScenarioMode(bool single) {
    singleScenarioMode_ = single;
    if (navPanel_) {
        navPanel_->setMinimumWidth(268);
        navPanel_->setMaximumWidth(320);
    }
    if (split_)
        split_->setSizes(single ? QList<int>{268, 520, 385} : QList<int>{272, 565, 415});
}

void EventFlowEditor::setSecondaryView(QWidget *view) {
    secondary_ = view;
    const bool showBar = !view;
    if (rulesActionBar_) rulesActionBar_->setVisible(showBar);
    if (rulesDivider_) rulesDivider_->setVisible(showBar);
    if (boardModeBtn_) boardModeBtn_->setVisible(showBar);
    if (view) {
        if (leftStack_->indexOf(view) < 0) leftStack_->addWidget(view);
        leftStack_->setCurrentWidget(view);
    } else {
        const auto &current = selection();
        const bool world = EventAuthoring::isWorldMapRow(current.row) && current.worldLocation > 0;
        leftStack_->setCurrentIndex(listMode_ ? 2 : world ? 1 : 0);
    }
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
    const bool isWorld = EventAuthoring::isWorldMapRow(row);
    const bool canAuthor = EventAuthoring::supported(row);
    const bool canAuthorScenario = canAuthor && !isWorld;
    if (addRuleBtn_) {
        addRuleBtn_->setEnabled(canAuthor);
        addRuleBtn_->setVisible(!isWorld);
    }
    if (addCutsceneBtn_) {
        addCutsceneBtn_->setEnabled(canAuthor);
        addCutsceneBtn_->setVisible(!isWorld);
    }
    if (templatesBtn_) {
        templatesBtn_->setEnabled(canAuthorScenario);
        templatesBtn_->setVisible(!isWorld);
    }
    if (copyScenarioBtn_) {
        copyScenarioBtn_->setEnabled(canAuthorScenario);
        copyScenarioBtn_->setVisible(!isWorld);
    }
    decisions_.clear();
    findChild<QPushButton *>("storyPlayerDecisions")->hide();
    try {
        if (row >= 0) {
            if (row != 65 && !((row >= 4 && row <= 61) || EventAuthoring::newMissionSlot(row))) returnMissionRow_ = -1;
            program_ = project_->sceneEvents()->program(row);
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
        const QSignalBlocker listBlock(list_), triggerBlock(triggerFilter_), searchBlock(search_);
        if (rule && triggerFilter_->currentIndex() > 0 && triggerFilter_->currentData() != rule->summary.trigger)
            triggerFilter_->setCurrentIndex(0);
        if (rule && !list_->item(index)->data(Qt::UserRole + 1).toString().contains(search_->text(), Qt::CaseInsensitive))
            search_->clear();
        filter(false);
        list_->setCurrentRow(index);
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

int EventFlowEditor::resolveScenarioBattlefield(int row) const {
    if (!project_ || !project_->sceneEvents())
        return 1;
    const EventContexts contexts(project_->rom(), *project_->sceneEvents());
    const auto keys = contexts.scenarioKeys(row);
    return keys.isEmpty() ? 1 : keys.first();
}

int EventFlowEditor::resolveScenarioLocation(int row) const {
    if (!project_ || !project_->sceneEvents())
        return 1;
    const EventContexts contexts(project_->rom(), *project_->sceneEvents());
    for (int loc = 1; loc <= 40; ++loc) {
        for (const auto &phase : contexts.location(loc).phases[1]) {
            if (phase.row == row)
                return loc;
        }
    }
    return 1;
}

QVector<QPair<int, QString>> EventFlowEditor::supportedScenarioChoices() const {
    QVector<QPair<int, QString>> out;
    if (!project_ || !project_->sceneEvents())
        return out;
    const auto &events = *project_->sceneEvents();
    for (int r = 4; r < SceneEvents::rowCapacity; ++r) {
        if (!EventAuthoring::supported(r) || EventAuthoring::isWorldMapRow(r) ||
            EventAuthoring::isCampaignGlobalRow(r))
            continue;
        if (EventAuthoring::newMissionSlot(r) && events.missionName(r).isEmpty())
            continue;
        const QString customName = events.missionName(r);
        const QString label = customName.isEmpty() ? EventScript::rowName(r) : customName;
        out.append({r, QString("Row %1 · %2").arg(r).arg(label)});
    }
    return out;
}

void EventFlowEditor::showTemplatesDialog() {
    const int row = selection().row;
    if (!EventAuthoring::supported(row) || EventAuthoring::isWorldMapRow(row))
        return;
    QDialog dlg(this);
    dlg.setObjectName("storyTemplatesDialog");
    dlg.setWindowTitle("Insert Event Template");
    dlg.resize(620, 440);
    auto *lay = new QVBoxLayout(&dlg);
    auto *intro = label(
        "Choose a standard scenario rule template. Battlefield, World Map location, and completion flag "
        "are pre-filled for this scenario.");
    lay->addWidget(intro);

    auto *filter = new QComboBox(&dlg);
    filter->addItem("All categories", "");
    filter->addItem("Opening (Lane 0)", "Opening");
    filter->addItem("Town & Liberation (Lanes 1 & 2)", "Town & Liberation");
    filter->addItem("Encounters (Lane 3)", "Encounters");
    filter->addItem("Unit Defeats (Lane 4)", "Unit Defeats");
    filter->addItem("Scenario Victory (Lane 5)", "Scenario Victory");
    lay->addWidget(filter);

    auto *list = new QListWidget(&dlg);
    list->setObjectName("storyTemplatesList");
    lay->addWidget(list, 1);

    auto *desc = label({});
    desc->setObjectName("storyTemplatesDescription");
    desc->setStyleSheet("QLabel { color:#4a3721; padding:4px 2px; }");
    lay->addWidget(desc);

    auto *optionsRow = new QHBoxLayout;
    optionsRow->setContentsMargins(0, 0, 0, 0);
    auto *giftTypeLabel = new QLabel("Gift inventory:", &dlg);
    auto *giftTypeCombo = new QComboBox(&dlg);
    giftTypeCombo->setObjectName("storyTemplatesGiftInventory");
    giftTypeCombo->addItem("Consumable item", "consumable");
    giftTypeCombo->addItem("Equipment (weapon / armor / accessory)", "equipment");
    auto *saveMenuCheck = new QCheckBox("Open post-mission / chapter-end Save Menu (token 27)", &dlg);
    saveMenuCheck->setObjectName("storyTemplatesSaveMenu");
    optionsRow->addWidget(giftTypeLabel);
    optionsRow->addWidget(giftTypeCombo);
    optionsRow->addWidget(saveMenuCheck);
    optionsRow->addStretch(1);
    lay->addLayout(optionsRow);

    const auto templates = standardEventTemplates();
    auto updateOptionVisibility = [list, giftTypeLabel, giftTypeCombo, saveMenuCheck] {
        const QString id = list->currentItem() ? list->currentItem()->data(Qt::UserRole).toString() : QString{};
        const int g = list->currentItem() ? list->currentItem()->data(Qt::UserRole + 2).toInt() : -1;
        const bool isGift = (id == "town-gift");
        const bool isVictoryOpt = (g == 5 && id != "victory-chapter-save");
        giftTypeLabel->setVisible(isGift);
        giftTypeCombo->setVisible(isGift);
        saveMenuCheck->setVisible(isVictoryOpt);
    };
    auto populate = [&] {
        list->clear();
        const QString cat = filter->currentData().toString();
        for (const auto &t : templates) {
            if (!cat.isEmpty() && t.category != cat)
                continue;
            auto *item = new QListWidgetItem(
                QString("[%1]  %2").arg(t.category, t.name), list);
            item->setData(Qt::UserRole, t.id);
            item->setData(Qt::UserRole + 1, t.description);
            item->setData(Qt::UserRole + 2, t.group);
        }
        if (list->count() > 0)
            list->setCurrentRow(0);
        updateOptionVisibility();
    };
    connect(filter, &QComboBox::currentIndexChanged, &dlg, populate);
    connect(list, &QListWidget::currentItemChanged, &dlg, [desc, updateOptionVisibility](QListWidgetItem *cur) {
        desc->setText(cur ? cur->data(Qt::UserRole + 1).toString() : QString{});
        updateOptionVisibility();
    });
    populate();

    auto *btnRow = new QHBoxLayout;
    auto *insertDirect = new QPushButton("Insert Rule", &dlg);
    insertDirect->setObjectName("storyTemplatesInsert");
    auto *insertCustomize = new QPushButton("Insert & Customize…", &dlg);
    insertCustomize->setObjectName("storyTemplatesCustomize");
    auto *cancel = new QPushButton("Cancel", &dlg);
    btnRow->addStretch(1);
    btnRow->addWidget(insertDirect);
    btnRow->addWidget(insertCustomize);
    btnRow->addWidget(cancel);
    lay->addLayout(btnRow);

    int actionChoice = 0; // 1 = direct, 2 = customize
    connect(insertDirect, &QPushButton::clicked, &dlg, [&] {
        if (list->currentItem()) {
            actionChoice = 1;
            dlg.accept();
        }
    });
    connect(insertCustomize, &QPushButton::clicked, &dlg, [&] {
        if (list->currentItem()) {
            actionChoice = 2;
            dlg.accept();
        }
    });
    connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(list, &QListWidget::itemDoubleClicked, &dlg, [&] {
        actionChoice = 2;
        dlg.accept();
    });

    if (dlg.exec() != QDialog::Accepted || !list->currentItem() || actionChoice == 0)
        return;

    const QString tplId = list->currentItem()->data(Qt::UserRole).toString();
    const int grp = list->currentItem()->data(Qt::UserRole + 2).toInt();
    const auto trees =
        project_->sceneEvents()->flagEdits()[QString::number(row)].toObject()["trees"].toArray();
    QSet<QString> existingIds;
    for (const auto &v : trees)
        existingIds.insert(v.toObject()["id"].toString());

    EventTemplateParams params;
    params.battlefield = resolveScenarioBattlefield(row);
    params.location = resolveScenarioLocation(row);
    const int compFlag = findCompletionFlagInTrees(trees);
    params.completionFlag = compFlag >= 0 ? compFlag : 200;
    params.flagId = 200;
    params.sceneId = preferredEventSceneSelector(project_, row, grp);
    params.altSceneId = params.sceneId;
    params.giftInventory = giftTypeCombo->currentData().toString();
    params.saveMenu = saveMenuCheck->isVisible() && saveMenuCheck->isChecked();

    const QJsonObject draft = instantiateEventTemplate(tplId, params, existingIds);
    if (draft.isEmpty())
        return;
    if (actionChoice == 2) {
        editTree({}, {}, -1, draft);
        return;
    }
    try {
        auto next = *project_->sceneEvents();
        auto updated = trees;
        updated.append(draft);
        next.setTrees(row, updated, *project_->scenePrograms());
        edits_.commit(next, "Insert event template");
        selectAuthoredRule(draft["id"].toString());
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void EventFlowEditor::showCopyFromScenarioDialog() {
    const int dstRow = selection().row;
    if (!EventAuthoring::supported(dstRow) || EventAuthoring::isWorldMapRow(dstRow))
        return;
    const auto choices = supportedScenarioChoices();
    if (choices.isEmpty())
        return;

    QDialog dlg(this);
    dlg.setObjectName("storyCopyScenarioDialog");
    dlg.setWindowTitle("Copy Event Logic from Scenario");
    dlg.resize(540, 380);
    auto *lay = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;
    auto *srcCombo = new QComboBox(&dlg);
    srcCombo->setObjectName("storyCopyScenarioSource");
    for (const auto &[r, name] : choices) {
        if (r != dstRow)
            srcCombo->addItem(name, r);
    }
    form->addRow("Source scenario", srcCombo);
    lay->addLayout(form);

    auto *lanesBox = new QGroupBox("Trigger lanes to copy", &dlg);
    auto *lanesLay = new QVBoxLayout(lanesBox);
    const QStringList laneNames{
        "0. Scenario Entry & Setup", "1. Town Liberation", "2. Town Visits & Shops",
        "3. Unit Encounters",        "4. Unit Defeats",    "5. Scenario Victory"};
    QVector<QCheckBox *> checks;
    for (int g = 0; g < 6; ++g) {
        auto *cb = new QCheckBox(laneNames[g], lanesBox);
        cb->setChecked(true);
        lanesLay->addWidget(cb);
        checks << cb;
    }
    lay->addWidget(lanesBox);

    auto *remapCheck = new QCheckBox(
        "Remap battlefield, World Map location, and completion flag to this scenario", &dlg);
    remapCheck->setChecked(true);
    lay->addWidget(remapCheck);

    auto *summary = label({});
    summary->setStyleSheet("QLabel { color:#5a4631; font-size:11px; }");
    lay->addWidget(summary);

    auto updateSummary = [&] {
        const int srcRow = srcCombo->currentData().isValid() ? srcCombo->currentData().toInt() : -1;
        if (srcRow < 0) {
            summary->clear();
            return;
        }
        try {
            const auto srcProg = project_->sceneEvents()->program(srcRow);
            const auto srcEvents = EventRowPresentationModel::readEvents(*project_, srcRow);
            int copyable = 0, skipped = 0;
            for (const auto &e : srcEvents) {
                if (e.group < 0 || e.group > 5 || e.disabled)
                    continue;
                if (!checks[e.group]->isChecked())
                    continue;
                if (!e.authoredId.isEmpty()) {
                    ++copyable;
                } else if (EventLifter::lift(srcProg, srcRow, e.group, e.entry, e.title).ok) {
                    ++copyable;
                } else {
                    ++skipped;
                }
            }
            summary->setText(
                QString("%1 rule(s) ready to copy%2.")
                    .arg(copyable)
                    .arg(skipped > 0
                             ? QString(" (%1 specialized retail rule(s) cannot be lifted and will be skipped)")
                                   .arg(skipped)
                             : QString{}));
        } catch (const std::exception &e) {
            summary->setText(QString::fromUtf8(e.what()));
        }
    };
    connect(srcCombo, &QComboBox::currentIndexChanged, &dlg, updateSummary);
    for (auto *cb : checks)
        connect(cb, &QCheckBox::toggled, &dlg, updateSummary);
    updateSummary();

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    bb->button(QDialogButtonBox::Ok)->setText("Copy Selected Rules");
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(bb);

    if (dlg.exec() != QDialog::Accepted)
        return;

    const int srcRow = srcCombo->currentData().isValid() ? srcCombo->currentData().toInt() : -1;
    if (srcRow < 0)
        return;
    try {
        auto next = *project_->sceneEvents();
        const auto srcProg = next.program(srcRow);
        const auto srcTrees = next.flagEdits()[QString::number(srcRow)].toObject()["trees"].toArray();
        QMap<QString, QJsonObject> srcTreeById;
        for (const auto &v : srcTrees) {
            const auto o = v.toObject();
            srcTreeById[o["id"].toString()] = o;
        }
        auto dstTrees = next.flagEdits()[QString::number(dstRow)].toObject()["trees"].toArray();
        QSet<QString> existingIds;
        for (const auto &v : dstTrees)
            existingIds.insert(v.toObject()["id"].toString());

        const int dstBf = remapCheck->isChecked() ? resolveScenarioBattlefield(dstRow) : -1;
        const int dstLoc = remapCheck->isChecked() ? resolveScenarioLocation(dstRow) : -1;
        const int srcComp = remapCheck->isChecked() ? findCompletionFlagInTrees(srcTrees) : -1;
        const int dstComp = remapCheck->isChecked() ? findCompletionFlagInTrees(dstTrees) : -1;

        const auto srcEvents = EventRowPresentationModel::readEvents(*project_, srcRow);
        int copied = 0;
        QString lastId;
        for (const auto &e : srcEvents) {
            if (e.group < 0 || e.group > 5 || e.disabled)
                continue;
            if (!checks[e.group]->isChecked())
                continue;
            QJsonObject tree;
            if (!e.authoredId.isEmpty() && srcTreeById.contains(e.authoredId)) {
                tree = srcTreeById.value(e.authoredId);
            } else if (e.authoredId.isEmpty()) {
                const auto lifted = EventLifter::lift(srcProg, srcRow, e.group, e.entry, e.title);
                if (!lifted.ok)
                    continue;
                tree = lifted.tree;
            } else {
                continue;
            }
            QJsonObject remapped =
                remapCopiedRule(tree, dstBf, dstLoc, dstComp, srcComp, existingIds, true);
            existingIds.insert(remapped["id"].toString());
            dstTrees.append(remapped);
            lastId = remapped["id"].toString();
            ++copied;
        }
        if (copied == 0) {
            notice_->setText("No liftable or custom rules matched the selected lanes.");
            return;
        }
        next.setTrees(dstRow, dstTrees, *project_->scenePrograms());
        edits_.commit(next, QString("Copy %1 rule(s) from Row %2").arg(copied).arg(srcRow));
        if (!lastId.isEmpty())
            selectAuthoredRule(lastId);
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void EventFlowEditor::showCopyRuleMenu(int eventIndex) {
    if (eventIndex < 0 || eventIndex >= events_.size())
        return;
    const int srcRow = selection().row;
    const auto &ev = events_[eventIndex];
    if (ev.group < 0)
        return;

    // Resolve source tree (either existing authored rule or lifted retail rule).
    QJsonObject srcTree;
    if (!ev.authoredId.isEmpty()) {
        srcTree = model_.at(eventIndex).tree;
    } else {
        const auto lifted = EventLifter::lift(program_, srcRow, ev.group, ev.entry, ev.title);
        if (!lifted.ok) {
            notice_->setText("This retail rule uses specialized VM logic and cannot be copied directly.");
            return;
        }
        srcTree = lifted.tree;
    }
    if (srcTree.isEmpty())
        return;

    QMenu menu(this);
    auto *dupHere = menu.addAction("Duplicate in this scenario");
    auto *copyOther = menu.addAction("Copy to another scenario…");
    QAction *chosen = menu.exec(QCursor::pos());
    if (!chosen)
        return;

    if (chosen == dupHere) {
        try {
            auto next = *project_->sceneEvents();
            auto trees = next.flagEdits()[QString::number(srcRow)].toObject()["trees"].toArray();
            QSet<QString> existingIds;
            for (const auto &v : trees)
                existingIds.insert(v.toObject()["id"].toString());
            QJsonObject copy = remapCopiedRule(srcTree, -1, -1, -1, -1, existingIds, false);
            copy["name"] = copy["name"].toString("Copied rule") + " (copy)";
            trees.append(copy);
            next.setTrees(srcRow, trees, *project_->scenePrograms());
            edits_.commit(next, "Duplicate story rule");
            selectAuthoredRule(copy["id"].toString());
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
        return;
    }

    if (chosen == copyOther) {
        const auto choices = supportedScenarioChoices();
        QDialog dlg(this);
        dlg.setWindowTitle("Copy Rule to Another Scenario");
        dlg.resize(460, 180);
        auto *lay = new QVBoxLayout(&dlg);
        auto *form = new QFormLayout;
        auto *dstCombo = new QComboBox(&dlg);
        for (const auto &[r, name] : choices)
            if (r != srcRow)
                dstCombo->addItem(name, r);
        form->addRow("Destination scenario", dstCombo);
        lay->addLayout(form);
        auto *remap = new QCheckBox("Remap battlefield, location, and completion flag automatically", &dlg);
        remap->setChecked(true);
        lay->addWidget(remap);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        bb->button(QDialogButtonBox::Ok)->setText("Copy Rule");
        connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        lay->addWidget(bb);
        if (dlg.exec() != QDialog::Accepted || dstCombo->currentIndex() < 0)
            return;
        const int dstRow = dstCombo->currentData().toInt();
        try {
            auto next = *project_->sceneEvents();
            const auto srcTrees = next.flagEdits()[QString::number(srcRow)].toObject()["trees"].toArray();
            auto dstTrees = next.flagEdits()[QString::number(dstRow)].toObject()["trees"].toArray();
            QSet<QString> existingIds;
            for (const auto &v : dstTrees)
                existingIds.insert(v.toObject()["id"].toString());
            const int dstBf = remap->isChecked() ? resolveScenarioBattlefield(dstRow) : -1;
            const int dstLoc = remap->isChecked() ? resolveScenarioLocation(dstRow) : -1;
            const int srcComp = remap->isChecked() ? findCompletionFlagInTrees(srcTrees) : -1;
            const int dstComp = remap->isChecked() ? findCompletionFlagInTrees(dstTrees) : -1;
            QJsonObject copy = remapCopiedRule(srcTree, dstBf, dstLoc, dstComp, srcComp, existingIds, true);
            dstTrees.append(copy);
            next.setTrees(dstRow, dstTrees, *project_->scenePrograms());
            edits_.commit(next, QString("Copy rule to Row %1").arg(dstRow));
            notice_->setText(QString("Copied \"%1\" to %2.").arg(copy["name"].toString(), dstCombo->currentText()));
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    }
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
