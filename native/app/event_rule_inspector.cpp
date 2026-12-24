#include "app/event_rule_inspector.h"
#include "app/bugfix_note.h"
#include "app/event_flag_links.h"
#include "app/event_flow_editor.h"
#include "app/event_rule_edit_service.h"
#include "app/event_step_inspector_box.h"
#include "app/event_tree_dialog.h"
#include "app/scenario_flowchart_model.h"
#include "engine/event_authoring.h"
#include "engine/event_helper_names.h"
#include "engine/event_lifter.h"
#include "engine/event_tree.h"
#include "engine/retail_event_gate.h"
#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSet>
#include <QSpinBox>
#include <QSplitter>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {
QLabel *label(const QString &text) {
    auto result = new QLabel(text);
    result->setWordWrap(true);
    return result;
}

QLabel *mutedNote(const QString &text) {
    auto *l = new QLabel(text);
    l->setWordWrap(true);
    l->setStyleSheet("QLabel { color:#6b553b; font-size:11px; }");
    return l;
}

QLabel *stepSummaryLabel(const QString &text) {
    auto *l = new QLabel(text);
    l->setObjectName("storySelectedStepSummary");
    l->setWordWrap(true);
    l->setStyleSheet("QLabel { font-weight:600; color:#2a1a08; }");
    return l;
}

// Creates a vertical splitter holding the Rule Steps tree on top and a framed
// Selected Step box (styled like the Trigger box) pinned below it.
struct SplitFlowUi {
    QSplitter *splitter = nullptr;
    QGroupBox *stepBox = nullptr;
    QScrollArea *stepScroll = nullptr;
};

SplitFlowUi makeFlowSplitter(QWidget *treeWidget) {
    SplitFlowUi ui;
    ui.splitter = new QSplitter(Qt::Vertical);
    ui.splitter->setObjectName("storyRuleFlowSplit");
    ui.splitter->setChildrenCollapsible(false);
    ui.splitter->setMinimumHeight(340);

    ui.splitter->addWidget(treeWidget);

    ui.stepBox = new QGroupBox("Selected Step");
    ui.stepBox->setObjectName("storySelectedStepBox");
    auto *boxLayout = new QVBoxLayout(ui.stepBox);
    boxLayout->setContentsMargins(6, 2, 6, 4);
    ui.stepScroll = new QScrollArea(ui.stepBox);
    ui.stepScroll->setWidgetResizable(true);
    ui.stepScroll->setFrameShape(QFrame::NoFrame);
    ui.stepScroll->viewport()->setAutoFillBackground(false);
    boxLayout->addWidget(ui.stepScroll, 1);

    ui.splitter->addWidget(ui.stepBox);
    ui.splitter->setStretchFactor(0, 5);
    ui.splitter->setStretchFactor(1, 5);
    ui.splitter->setSizes({215, 255});
    return ui;
}

QWidget *resetStepBoxContent(QScrollArea *stepScroll, const QString &objectName = {}) {
    if (auto *old = stepScroll->takeWidget()) {
        old->hide();
        old->deleteLater();
    }
    auto *inner = new QWidget;
    inner->setAutoFillBackground(false);
    if (!objectName.isEmpty()) inner->setObjectName(objectName);
    stepScroll->setWidget(inner);
    return inner;
}

void addButtonsGrid(QFormLayout *form, const QVector<QPushButton *> &buttons) {
    if (buttons.isEmpty()) return;
    auto *grid = new QGridLayout;
    grid->setContentsMargins(0, 2, 0, 0);
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(4);
    for (int i = 0; i < buttons.size(); ++i)
        grid->addWidget(buttons[i], i / 2, i % 2);
    form->addRow(grid);
}

void addEventStepBugfixNotes(QFormLayout *form, const Project *project, const QString &text) {
    if (!form || !project || !bugfixAvailable(project))
        return;
    const QString lower = text.toLower();
    if (lower.contains("promote")) {
        auto *note = new QLabel;
        note->setObjectName("storyStepBugfix112Note");
        note->setWordWrap(true);
        const bool active = bugfixOn(project, "story_promotion_equipment_stock_fix");
        const QString link = bugfixLink("story_promotion_equipment_stock_fix");
        setBugfixNote(
            note, active,
            QString("Bugfix 1.12 active (%1): story class promotions accurately update equipment stock.")
                .arg(link),
            QString("Vanilla note: story class promotion can corrupt equipment stock counts if defaults overlap. Enable Bugfix 1.12 in %1 to fix.")
                .arg(link));
        form->addRow(note);
    }
    if ((lower.contains("remove") && (lower.contains("character") || lower.contains("army") || lower.contains("roster"))) ||
        lower.contains("leaves the army") || lower.contains("dismiss")) {
        auto *note = new QLabel;
        note->setObjectName("storyStepBugfix55Note");
        note->setWordWrap(true);
        const bool active = bugfixOn(project, "story_remove_unassigned_character_squad0_guard");
        const QString link = bugfixLink("story_remove_unassigned_character_squad0_guard");
        setBugfixNote(
            note, active,
            QString("Bugfix 5.5 active (%1): removing an unassigned character safely skips Squad 0 / Legion cleanup.")
                .arg(link),
            QString("Vanilla note: removing a character who is unassigned in reserve can corrupt Squad 0 / Legion state. Enable Bugfix 5.5 in %1 to fix.")
                .arg(link));
        form->addRow(note);
    }
}

EventHelperNames::Kind helperKindForEvent(const StoryEvent &event, const QByteArray &program) {
    const auto &bodies = EventHelperNames::bodies();
    for (int n = 0; n < int(bodies.size()); ++n) {
        if (event.entry >= 0 && event.entry + bodies[n].size() <= program.size() &&
            program.mid(event.entry, bodies[n].size()) == bodies[n])
            return static_cast<EventHelperNames::Kind>(n + 1);
    }
    if (event.title == EventHelperNames::name(EventHelperNames::Kind::IdentityFamily))
        return EventHelperNames::Kind::IdentityFamily;
    if (event.title == EventHelperNames::name(EventHelperNames::Kind::AngelUndeadClass))
        return EventHelperNames::Kind::AngelUndeadClass;
    if (event.title == EventHelperNames::name(EventHelperNames::Kind::LichVampireClass))
        return EventHelperNames::Kind::LichVampireClass;
    return EventHelperNames::Kind::Unknown;
}
} // namespace

QString EventRuleInspector::destination(int offset) const {
    QSet<int> seen;
    QString fallback;
    while (!seen.contains(offset)) {
        seen.insert(offset);
        const StoryAction *matched = nullptr;
        for (const auto &event : events_) {
            if (event.triggerInstructions.contains(offset)) return event.title;
            for (const auto &condition : event.requirements)
                if (condition.instructions.contains(offset))
                    return condition.condition.operation.isEmpty() ? condition.title
                                                                   : storyConditionText(condition.condition);
            for (const auto &action : event.actions)
                if (action.instructions.contains(offset)) {
                    matched = &action;
                    break;
                }
            if (matched) break;
            if (event.entry == offset) return event.title;
        }
        if (!matched) break;
        fallback = matched->title;
        // Skip only proven unconditional local jumps. Calls keep their own
        // semantic title; named shared routes retain their helper summary too.
        const int last = matched->instructions.isEmpty() ? -1 : matched->instructions.last();
        const bool genericRoute = matched->title == "Continue at another step" ||
                                  matched->title == "Continue in shared event logic";
        if (matched->kind == "route" && genericRoute && matched->target >= 0 && last >= 0 &&
            last < program_.size() && (u8(program_, last) == 1 || u8(program_, last) == 2) &&
            !seen.contains(matched->target)) {
            offset = matched->target;
            continue;
        }
        return matched->condition.operation.isEmpty() ? matched->title
                                                      : storyConditionText(matched->condition);
    }
    return fallback.isEmpty() ? QString("Event step (see raw instructions)") : fallback;
}

void EventRuleInspector::addField(QFormLayout *form, StoryField field, const RetailGateInfo &gate,
                                  int flagStateValue, bool disabled) {
    if (field.kind == "scenario-site" || field.kind == "scenario-squad") {
        field.choices = eventTargets(project_, selection_.row, field.kind == "scenario-site" ? 2 : 3);
        field.choices.remove(-1);
    }
    const bool isFlagField = (field.kind == "flag" || field.label == "Flag");
    const bool allowCustomFlagsViaGate =
        isFlagField && gate.pc >= 0 && project_->sceneEvents() && !chartDraft_;
    if (allowCustomFlagsViaGate) {
        const auto allFlags = project_->sceneEvents()->flagChoices(selection_.row);
        for (auto it = allFlags.cbegin(); it != allFlags.cend(); ++it)
            if (it.key() >= SceneEvents::firstCustomFlag)
                field.choices[it.key()] = it.value();
        field.maximum = std::max(field.maximum,
                                 SceneEvents::firstCustomFlag + SceneEvents::customFlagCapacity - 1);
    }
    if (field.key == "comparison" && field.kind != "named-state") {
        field.kind = "named-state";
        field.choices = {{10, "Equals"},    {11, "Does not equal"}, {12, "Greater than"},
                         {13, "Less than"}, {14, "At least"},       {15, "At most"}};
    }
    if (field.kind == "identity-class" || field.kind == "equipment" || field.kind == "consumable") {
        const auto table = field.kind == "identity-class" ? Table::Classes
                           : field.kind == "equipment"    ? Table::Items
                                                          : Table::Consumables;
        field.choices.clear();
        for (const auto &r : project_->records(table))
            if (r.id >= field.minimum && r.id <= field.maximum) field.choices[r.id] = r.name;
    }
    if (field.key == "destination") {
        QMap<int, QString> starts;
        for (const auto &event : events_) {
            starts[event.entry] = event.title;
            for (const auto &requirement : event.requirements)
                if (!requirement.instructions.isEmpty())
                    starts[requirement.instructions.first()] = event.title;
            for (const auto &action : event.actions)
                if (!action.instructions.isEmpty()) starts[action.instructions.first()] = event.title;
        }
        for (auto i = field.choices.begin(); i != field.choices.end();) {
            if (!starts.contains(i.key()))
                i = field.choices.erase(i);
            else {
                i.value() = destination(i.key());
                ++i;
            }
        }
        if (!starts.contains(field.value))
            field.choices[field.value] = QString("Inside %1 (existing target)").arg(destination(field.value));
        else if (!field.choices.contains(field.value))
            field.choices[field.value] = destination(field.value);
        QMap<QString, int> counts;
        for (const auto &name : field.choices)
            ++counts[name];
        for (auto i = field.choices.begin(); i != field.choices.end(); ++i)
            if (counts[i.value()] > 1 && starts.value(i.key()) != i.value())
                i.value() += " · " + starts.value(i.key());
        counts.clear();
        for (const auto &name : field.choices)
            ++counts[name];
        for (auto i = field.choices.begin(); i != field.choices.end(); ++i)
            if (counts[i.value()] > 1) i.value() += QString(" [raw offset %1]").arg(i.key());
    }
    const auto object =
        QString("storyValue_%1_%2").arg(field.offset).arg(field.key.isEmpty() ? "state" : field.key) +
        (field.mode == StoryField::SquadState ? QString("_bit%1").arg(field.mask) : QString{});
    if (field.choices.isEmpty()) {
        auto spin = new QSpinBox;
        spin->setObjectName(object);
        spin->setRange(field.minimum, field.maximum);
        spin->setValue(field.value);
        spin->setKeyboardTracking(false);
        spin->setEnabled(!disabled);
        form->addRow(field.label, spin);
        connect(spin, &QSpinBox::valueChanged, this, [this, field](int value) { change(field, value); });
    } else {
        auto combo = new QComboBox;
        combo->setObjectName(object);
        combo->setEditable(true);
        combo->setInsertPolicy(QComboBox::NoInsert);
        combo->setMaxVisibleItems(16);
        combo->setMinimumContentsLength(16);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        const bool namedOnly =
            field.kind == "named-state" || field.kind == "dialogue-answer" || field.key == "destination";
        for (auto i = field.choices.begin(); i != field.choices.end(); ++i)
            if (i.key() >= field.minimum && i.key() <= field.maximum)
                combo->addItem(i.value() + (namedOnly ? QString{} : QString(" [%1]").arg(i.key())), i.key());
        if (combo->findData(field.value) < 0)
            combo->addItem(field.key == "destination"
                               ? field.choices.value(field.value, destination(field.value))
                               : QString("Existing ID %1").arg(field.value),
                           field.value);
        combo->setCurrentIndex(combo->findData(field.value));
        combo->lineEdit()->setCursorPosition(0);
        combo->completer()->setFilterMode(Qt::MatchContains);
        combo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        combo->setEnabled(!disabled);
        if (isFlagField || field.kind == "world-location" || field.kind == "named-state") {
            if (combo->view()) {
                combo->view()->setMinimumWidth(isFlagField ? 560 : 380);
                combo->view()->setTextElideMode(Qt::ElideNone);
            }
            combo->setToolTip(combo->currentText());
            connect(combo, &QComboBox::currentTextChanged, combo,
                    [combo](const QString &t) { combo->setToolTip(t); });
        }
        form->addRow(field.label, combo);
        connect(combo, &QComboBox::activated, this,
                [this, field, combo, allowCustomFlagsViaGate, gate, flagStateValue](int index) {
                    const int val = combo->itemData(index).toInt();
                    if (allowCustomFlagsViaGate && val >= SceneEvents::firstCustomFlag) {
                        const int row = selection_.row;
                        const bool wantOn = (flagStateValue != 0);
                        QTimer::singleShot(0, this, [this, row, gate, val, wantOn] {
                            try {
                                auto next = *project_->sceneEvents();
                                QJsonObject cond{
                                    {"type", "flag"}, {"flag", val}, {"value", wantOn ? 1 : 0}};
                                QJsonObject gateObj{{"mode", "if"},
                                                    {"condition", cond},
                                                    {"yes", gate.reversed ? "no" : "yes"},
                                                    {"no", gate.reversed ? "yes" : "no"}};
                                next.setRetailGate(row, gate.pc, gateObj,
                                                   *project_->scenePrograms());
                                edits_.commit(next, "Use custom flag in retail IF condition");
                            } catch (const std::exception &e) {
                                edits_.error(QString::fromUtf8(e.what()));
                            }
                        });
                        return;
                    }
                    change(field, val);
                });
        if (isFlagField && !allowCustomFlagsViaGate && !chartDraft_ && project_->sceneEvents() &&
            project_->sceneEvents()->hasCustomFlags()) {
            form->addRow(mutedNote(
                "Built-in Set/Clear Flag steps use Flags 0-255. To set or clear a Custom Flag (256+), "
                "use Make editable / Replace with custom rule or add a custom rule before this one."));
        }
    }
}

void EventRuleInspector::addCondition(QFormLayout *form, const StoryCondition &condition,
                                      const RetailGateInfo &gate) {
    if (condition.operation == "all" || condition.operation == "any" || condition.operation == "not") {
        const auto title = condition.operation == "all"   ? "ALL OF (AND)"
                           : condition.operation == "any" ? "ANY OF (OR)"
                                                          : "NOT";
        auto group = new QGroupBox(title);
        auto nested = new QFormLayout(group);
        group->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        for (const auto &child : condition.children) {
            if (child.operation == condition.operation && condition.operation != "not")
                for (const auto &part : child.children) {
                    if (part.operation != "all" && part.operation != "any" && part.operation != "not" &&
                        !part.title.isEmpty())
                        nested->addRow(label(part.title));
                    addCondition(nested, part);
                }
            else {
                if (child.operation != "all" && child.operation != "any" && child.operation != "not" &&
                    !child.title.isEmpty())
                    nested->addRow(label(child.title));
                addCondition(nested, child);
            }
        }
        form->addRow(group);
    } else {
        int stateVal = -1;
        for (const auto &f : condition.fields)
            if (f.label == "State" || f.mode == StoryField::FlagValue)
                if (f.label == "State") stateVal = f.value;
        for (const auto &field : condition.fields) {
            addField(form, field, gate, stateVal);
            if (field.key == "destination") {
                auto open = new QPushButton("Open shared check");
                open->setObjectName(QString("storyOpenCheck_%1").arg(field.value));
                form->addRow(open);
                connect(open, &QPushButton::clicked, this,
                        [this, at = field.value] { host_.selectOffset(at); });
            }
        }
        for (const auto &field : condition.fields)
            if (field.kind == "flag" || field.label == "Flag")
                form->addRow(eventFlagLinks(project_, selection_.row, field.value, [this](int row, int at) {
                    if (host_.openEventInstruction)
                        host_.openEventInstruction(row, at);
                    else if (row == selection_.row)
                        host_.selectOffset(at);
                }));
    }
}

EventRuleInspector::EventRuleInspector(EventFlowEditor &host, Project *project, EventRuleEditService &edits)
    : QScrollArea(&host), host_(host), project_(project), edits_(edits) {
    setObjectName("storyEventDetails");
    setWidgetResizable(true);
}

void EventRuleInspector::display(const EventSelection &selection, const QVector<StoryEvent> &events,
                                 const EventRulePresentation *rule, const QByteArray &program,
                                 bool hasDecisions) {
    selection_ = selection;
    events_ = events;
    program_ = program;
    hasDecisions_ = hasDecisions;
    if (auto old = takeWidget()) {
        for (auto *t : old->findChildren<QTreeWidget *>()) t->blockSignals(true);
        old->hide();
        old->deleteLater();
    }
    auto content = new QWidget;
    auto layout = new QVBoxLayout(content);
    layout->setSpacing(6);
    setWidget(content);
    if (!rule) {
        layout->addWidget(label("Select an event."));
        layout->addStretch();
        return;
    }
    const auto &event = events_.at(rule->summary.eventIndex);
    const bool liftable =
        EventRuleEditService::canChangeTrigger(selection_.row, event) && !event.disabled &&
        selection_.row != 1 && EventLifter::lift(program_, selection_.row, event.group, event.entry).ok;

    auto heading = label(event.simpleVisit ? event.trigger + " · " + event.title : event.title);
    auto font = heading->font();
    font.setBold(true);
    font.setPointSize(font.pointSize() + 1);
    heading->setFont(font);
    layout->addWidget(heading);

    if (event.group < 0 && event.trigger == "Shared event logic") {
        auto *infoBox = new QGroupBox("Internal Retail Helper Subroutine (read-only)");
        infoBox->setObjectName("storyHelperInfoBox");
        auto *infoLay = new QVBoxLayout(infoBox);
        infoLay->setSpacing(6);
        infoLay->addWidget(label(
            "This is a shared read-only subroutine inside the retail event bytecode. "
            "It does not fire on its own and cannot be disabled; other rules call it and read its "
            "true/false return value in register R0."));
        const auto kind = helperKindForEvent(event, program_);
        if (kind != EventHelperNames::Kind::Unknown) {
            infoLay->addWidget(label(EventHelperNames::detail(kind)));
            auto classLabel = [&](int id) {
                const auto &entries = project_->classData().entries();
                return (id > 0 && id < entries.size())
                    ? QString("%1 [%2]").arg(decodeText(entries[id].name)).arg(id)
                    : QString("Class %1").arg(id);
            };
            QStringList decoded;
            if (kind == EventHelperNames::Kind::IdentityFamily) {
                decoded << ("• Family 1: " + classLabel(81) + ", " + classLabel(82) + ", " + classLabel(83))
                        << ("• Family 2: " + classLabel(84) + ", " + classLabel(85))
                        << ("• Family 3: " + classLabel(86) + ", " + classLabel(87))
                        << ("• Family 4: " + classLabel(95) + ", " + classLabel(96))
                        << ("• Family 5: " + classLabel(99) + ", " + classLabel(100));
            } else if (kind == EventHelperNames::Kind::AngelUndeadClass) {
                for (int id : {0x24, 0x25, 0x2D, 0x2E, 0x2F, 0x30})
                    decoded << ("• " + classLabel(id));
            } else if (kind == EventHelperNames::Kind::LichVampireClass) {
                for (int id : {0x26, 0x2B, 0x2C})
                    decoded << ("• " + classLabel(id));
            }
            if (!decoded.isEmpty()) {
                auto *listLbl = label("Checked classes in this ROM:\n" + decoded.join("\n"));
                listLbl->setTextFormat(Qt::PlainText);
                infoLay->addWidget(listLbl);
            }
        }
        layout->addWidget(infoBox);

        // Scan other rules in this row to show every caller of this subroutine.
        auto *callersBox = new QGroupBox("Called by rules in this scenario");
        callersBox->setObjectName("storyHelperCallersBox");
        auto *callersLay = new QVBoxLayout(callersBox);
        callersLay->setSpacing(4);
        int callerCount = 0;
        const QString helperNeedle =
            kind == EventHelperNames::Kind::IdentityFamily ? QStringLiteral("equivalent class variants")
            : kind == EventHelperNames::Kind::AngelUndeadClass ? QStringLiteral("Angel Knight, Seraph, Zombie")
            : kind == EventHelperNames::Kind::LichVampireClass ? QStringLiteral("Lich or Vampire")
                                                               : QString{};
        for (const auto &other : events_) {
            if (other.entry == event.entry || other.group < 0)
                continue;
            bool calls = false;
            for (const auto &step : other.requirements + other.actions) {
                if (step.target == event.entry || step.otherwise == event.entry) {
                    calls = true;
                    break;
                }
                for (const auto &f : step.fields) {
                    if (f.key == "destination" && f.value == event.entry) {
                        calls = true;
                        break;
                    }
                }
                if (!calls && !helperNeedle.isEmpty() &&
                    (step.title.contains(helperNeedle, Qt::CaseInsensitive) ||
                     step.detail.contains(helperNeedle, Qt::CaseInsensitive) ||
                     storyConditionText(step.condition).contains(helperNeedle, Qt::CaseInsensitive))) {
                    calls = true;
                }
                if (calls) break;
            }
            if (!calls) continue;
            ++callerCount;
            auto *btn = new QPushButton(QString("%1 · %2").arg(other.trigger, other.title));
            btn->setStyleSheet("QPushButton { text-align:left; padding:4px 8px; }");
            connect(btn, &QPushButton::clicked, this, [this, at = other.entry] { host_.selectOffset(at); });
            callersLay->addWidget(btn);
        }
        if (callerCount == 0) {
            callersLay->addWidget(mutedNote(
                "No active rule in this scenario currently calls this helper (it may remain in the retail "
                "bytecode as an unused shared template routine)."));
        }
        layout->addWidget(callersBox);

        auto *rawBtn = new QPushButton("View raw VM instructions…");
        rawBtn->setObjectName("storyRawInstructionsAction");
        connect(rawBtn, &QPushButton::clicked, this, [this, at = event.entry] {
            if (host_.rawInstructions) host_.rawInstructions(at);
        });
        layout->addWidget(rawBtn, 0, Qt::AlignLeft);
        layout->addStretch(1);
        return;
    }

    if (event.group == 5) showMissionEnd(layout);

    // Unified Trigger (WHEN) box across Retail, Gated Retail, and Custom rules.
    auto when = new QGroupBox("Trigger");
    when->setObjectName("storyTriggerBox");
    auto triggerForm = new QFormLayout(when);
    triggerForm->setContentsMargins(8, 6, 8, 6);
    triggerForm->setVerticalSpacing(4);
    QString trigger = event.trigger;
    if (event.disabled)
        trigger += " · Disabled (skipped during gameplay)";
    else if (event.ruleIndex >= 0) {
        const auto count = std::count_if(events_.cbegin(), events_.cend(), [&](const auto &other) {
            return other.group == event.group && other.ruleIndex >= 0;
        });
        trigger += QString(" · Rule %1 of %2").arg(event.ruleIndex + 1).arg(count);
    }
    triggerForm->addRow(label(trigger));

    if (event.group == 4 &&
        ((selection_.row >= 4 && selection_.row <= 61) || EventAuthoring::newMissionSlot(selection_.row)))
        triggerForm->addRow(mutedNote("Runs after shared Row 65 (Magnus or Deneb defeat reaction)."));

    if (!event.authoredId.isEmpty() && !rule->summary.targetLabel.isEmpty())
        triggerForm->addRow(label(rule->summary.targetLabel));

    if (!event.authoredId.isEmpty() && EventAuthoring::supported(selection_.row) &&
        selection_.row != 0 && selection_.row != 70) {
        const auto tree = rule->tree;
        auto *orderBox = new QComboBox;
        orderBox->setObjectName("storyRuleOrder");
        orderBox->setMinimumContentsLength(18);
        orderBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        struct OrderChoice {
            QJsonValue relativeTo;
            bool after = false;
        };
        QVector<OrderChoice> orderChoices;
        auto addOrder = [&](const QString &text, QJsonValue rel, bool after) {
            orderBox->addItem(text, orderChoices.size());
            orderChoices.append({std::move(rel), after});
        };
        addOrder("Run before built-in rules (default)", QJsonValue(), false);
        addOrder("Run after built-in rules", QJsonValue(), true);
        for (const auto &other : events_) {
            if (other.group != event.group || other.authoredId == event.authoredId)
                continue;
            const QJsonValue rel = other.authoredId.isEmpty() ? QJsonValue(other.entry)
                                                              : QJsonValue(other.authoredId);
            const QString tag = other.authoredId.isEmpty() ? other.title : (other.title + " (custom)");
            addOrder("Run before: " + tag, rel, false);
            addOrder("Run after: " + tag, rel, true);
        }
        const QJsonValue curRel = tree.contains("relativeTo") ? tree["relativeTo"] : QJsonValue();
        const bool curAfter = tree["after"].toBool(false);
        int selectedOrder = 0;
        for (int i = 0; i < orderChoices.size(); ++i) {
            if (orderChoices[i].relativeTo == curRel && orderChoices[i].after == curAfter) {
                selectedOrder = i;
                break;
            }
        }
        orderBox->setCurrentIndex(selectedOrder);
        triggerForm->addRow("Order", orderBox);
        connect(orderBox, &QComboBox::activated, this,
                [this, id = event.authoredId, row = selection_.row, orderChoices, orderBox](int idx) {
                    if (idx < 0 || idx >= orderChoices.size()) return;
                    const auto &choice = orderChoices[idx];
                    QTimer::singleShot(0, this, [this, id, row, choice] {
                        try {
                            auto events = *project_->sceneEvents();
                            auto trees =
                                events.flagEdits()[QString::number(row)].toObject()["trees"].toArray();
                            for (int i = 0; i < trees.size(); ++i) {
                                auto t = trees[i].toObject();
                                if (t["id"].toString() != id) continue;
                                if (choice.relativeTo.isUndefined() || choice.relativeTo.isNull())
                                    t.remove("relativeTo");
                                else
                                    t["relativeTo"] = choice.relativeTo;
                                if (choice.after)
                                    t["after"] = true;
                                else
                                    t.remove("after");
                                trees[i] = t;
                                events.setTrees(row, trees, *project_->scenePrograms());
                                edits_.commit(events, "Change custom rule execution order");
                                return;
                            }
                        } catch (const std::exception &e) {
                            edits_.error(QString::fromUtf8(e.what()));
                        }
                    });
                });
    }

    if (EventRuleEditService::canEditTrigger(selection_.row, event)) {
        auto change = new QPushButton("Change WHEN…");
        change->setObjectName("storyChangeWhen");
        triggerForm->addRow(change);
        connect(change, &QPushButton::clicked, this,
                [this, event] { edits_.editWhen(selection_.row, event); });
    }
    if (event.authoredId.isEmpty()) {
        for (const auto &f : event.triggerFields)
            addField(triggerForm, f);
    }
    when->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    layout->addWidget(when);

    if (!event.authoredId.isEmpty()) {
        showAuthored(layout, event, *rule);
        return;
    }
    if (showGatedRule(layout, event, liftable)) return;
    showRetail(layout, event, liftable);
}

void EventRuleInspector::showMissionEnd(QVBoxLayout *layout) {
    auto *container = new QWidget;
    auto *outer = new QVBoxLayout(container);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(4);
    auto *toggle = new QPushButton("▸ Standard scenario closing logic · game-run");
    toggle->setObjectName("storyMissionEndToggle");
    toggle->setCheckable(true);
    toggle->setChecked(false);
    toggle->setStyleSheet(
        "QPushButton { text-align: left; font-weight: bold; color: #852c24; "
        "background: #efe3c8; border: 1px solid #b69a64; border-radius: 4px; padding: 5px 8px; }"
        "QPushButton:checked { background: #e8d6b2; color: #852c24; border-color: #9a7a3e; }");
    outer->addWidget(toggle);

    auto *body = new QFrame;
    body->setFrameShape(QFrame::StyledPanel);
    auto *box = new QVBoxLayout(body);
    box->setContentsMargins(6, 6, 6, 6);
    auto outline = new QTreeWidget;
    outline->setObjectName("storyMissionEndTree");
    outline->setHeaderHidden(true);
    outline->setWordWrap(true);
    outline->setTextElideMode(Qt::ElideNone);
    outline->setIndentation(16);
    outline->setMinimumHeight(220);
    outline->setMaximumHeight(340);
    box->addWidget(outline);
    auto detail = label({});
    detail->setObjectName("storyMissionEndDetail");
    box->addWidget(detail);
    const auto graph = missionEndFlow(*project_);
    QMap<int, QTreeWidgetItem *> first;
    int firstStep = 0, lastStep = graph.steps.size();
    std::function<void(int, QTreeWidgetItem *)> show = [&](int at, QTreeWidgetItem *parent) {
        const auto &step = graph.steps[at];
        const bool again = first.contains(at) || at < firstStep || at >= lastStep;
        auto item = new QTreeWidgetItem(parent, {(again           ? "Continue → "
                                                  : step.decision ? "IF  "
                                                                  : "") +
                                                 step.title});
        item->setData(0, Qt::UserRole, at);
        item->setData(0, Qt::UserRole + 1, again);
        item->setToolTip(0, step.detail);
        if (again) return;
        first[at] = item;
        for (const auto &edge : graph.edges)
            if (edge.from == at) {
                auto branch = edge.label.isEmpty()
                                  ? parent
                                  : new QTreeWidgetItem(item, {edge.label == "Yes"  ? "THEN"
                                                               : edge.label == "No" ? "ELSE"
                                                                                    : edge.label});
                show(edge.to, branch);
            }
    };
    if (graph.sections.isEmpty()) {
        if (!graph.steps.isEmpty()) show(0, outline->invisibleRootItem());
    } else
        for (int part = 0; part < graph.sections.size(); ++part) {
            firstStep = graph.sections[part].second;
            lastStep =
                part + 1 < graph.sections.size() ? graph.sections[part + 1].second : graph.steps.size();
            auto section = new QTreeWidgetItem(outline, {graph.sections[part].first});
            auto sectionFont = section->font(0);
            sectionFont.setBold(true);
            section->setFont(0, sectionFont);
            show(firstStep, section);
        }
    outline->expandAll();
    connect(outline, &QTreeWidget::currentItemChanged, body, [detail, graph](QTreeWidgetItem *item) {
        if (!item || !item->data(0, Qt::UserRole).isValid()) {
            detail->clear();
            return;
        }
        const int at = item->data(0, Qt::UserRole).toInt();
        detail->setText(graph.steps[at].detail);
    });
    connect(outline, &QTreeWidget::itemDoubleClicked, body, [outline, first](QTreeWidgetItem *item) {
        if (!item || !item->data(0, Qt::UserRole + 1).toBool()) return;
        auto destination = first.value(item->data(0, Qt::UserRole).toInt());
        if (!destination) return;
        for (auto parent = destination->parent(); parent; parent = parent->parent())
            parent->setExpanded(true);
        outline->setCurrentItem(destination);
        outline->scrollToItem(destination);
    });
    body->hide();
    connect(toggle, &QPushButton::toggled, container, [toggle, body](bool open) {
        toggle->setText(open ? "▾ Standard scenario closing logic · game-run"
                             : "▸ Standard scenario closing logic · game-run");
        body->setVisible(open);
    });
    outer->addWidget(body);
    layout->addWidget(container);
}

void EventRuleInspector::addRetailRuleBar(QVBoxLayout *layout, const StoryEvent &event, bool liftable) {
    const bool canManage =
        EventRuleEditService::canChangeTrigger(selection_.row, event) &&
        (EventAuthoring::newMissionSlot(selection_.row) || selection_.row < 2 ||
         event.entry < SceneEvents::retailRow(project_->rom(), selection_.row).size());

    if (canManage && event.disabled)
        layout->addWidget(mutedNote("This built-in game rule is disabled and will be skipped during gameplay."));

    auto *row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);

    if (canManage) {
        if (selection_.row != 1) {
            if (liftable) {
                auto *convert = new QPushButton("Make editable");
                convert->setObjectName("storyConvertRetailRule");
                convert->setToolTip("Convert this built-in rule into an editable custom rule while keeping its logic");
                connect(convert, &QPushButton::clicked, this,
                        [this, event] { edits_.convertRetailRule(selection_.row, event); });
                row->addWidget(convert);
            } else {
                auto *replace = new QPushButton("Replace with custom rule…");
                replace->setObjectName("storyReplaceRetailRule");
                connect(replace, &QPushButton::clicked, this,
                        [this, event] { edits_.replaceRetailRule(selection_.row, event); });
                row->addWidget(replace);
            }
        }
        auto *toggle = new QPushButton(event.disabled ? "Enable rule" : "Disable rule");
        toggle->setObjectName("storyToggleRetailRule");
        connect(toggle, &QPushButton::clicked, this,
                [this, event] { edits_.toggleRetailRule(selection_.row, event); });
        row->addWidget(toggle);
    }

    row->addStretch(1);

    auto *moreBtn = new QPushButton("More");
    moreBtn->setObjectName("storyRuleMoreActions");
    auto *menu = new QMenu(moreBtn);
    if (canManage && selection_.row != 1) {
        const int target = event.triggerFields.isEmpty() ? -1 : event.triggerFields.first().value;
        if (liftable) {
            auto *replaceAct = menu->addAction("Replace from scratch with custom rule…");
            replaceAct->setObjectName("storyReplaceRetailRule");
            connect(replaceAct, &QAction::triggered, this,
                    [this, event] { edits_.replaceRetailRule(selection_.row, event); });
        }
        auto *beforeAct = menu->addAction("Add new rule before this one…");
        beforeAct->setObjectName("storyAddBeforeRule");
        connect(beforeAct, &QAction::triggered, this, [this, event, target] {
            host_.editTree(
                {}, {}, -1,
                {{"group", event.group}, {"relativeTo", event.entry}, {"after", false}, {"target", target}});
        });
        auto *afterAct = menu->addAction("Add new rule after this one…");
        afterAct->setObjectName("storyAddAfterRule");
        connect(afterAct, &QAction::triggered, this, [this, event, target] {
            host_.editTree(
                {}, {}, -1,
                {{"group", event.group}, {"relativeTo", event.entry}, {"after", true}, {"target", target}});
        });
        menu->addSeparator();
    }
    auto *rawAct = menu->addAction("View raw VM instructions…");
    rawAct->setObjectName("storyRawInstructionsAction");
    connect(rawAct, &QAction::triggered, this, [this, at = event.entry] {
        if (host_.rawInstructions) host_.rawInstructions(at);
    });
    moreBtn->setMenu(menu);
    row->addWidget(moreBtn);

    layout->addLayout(row);
}

void EventRuleInspector::addRetailStructuralActions(QFormLayout *form, const StoryEvent &event,
                                                    bool liftable, const QString &actionVerb) {
    const bool canManage =
        EventRuleEditService::canChangeTrigger(selection_.row, event) && selection_.row != 1 &&
        (EventAuthoring::newMissionSlot(selection_.row) || selection_.row < 2 ||
         event.entry < SceneEvents::retailRow(project_->rom(), selection_.row).size());
    if (!canManage) return;

    const int target = event.triggerFields.isEmpty() ? -1 : event.triggerFields.first().value;
    if (liftable) {
        form->addRow(mutedNote(
            "Built-in game rules have fixed steps. Convert this rule to editable blocks to replace, add, or remove steps while keeping its existing logic."));
        auto *convert = new QPushButton(QString("Convert rule to %1…").arg(actionVerb));
        convert->setObjectName("storyChangeStep");
        connect(convert, &QPushButton::clicked, this,
                [this, event] { edits_.convertRetailRule(selection_.row, event); });
        form->addRow(convert);
    } else {
        form->addRow(mutedNote(
            "This built-in game rule uses specialized engine logic with fixed steps. Replace it with a custom rule to change what happens, or add a custom rule before or after it."));
        auto *replace = new QPushButton("Replace with custom rule…");
        replace->setObjectName("storyChangeStep");
        connect(replace, &QPushButton::clicked, this,
                [this, event] { edits_.replaceRetailRule(selection_.row, event); });
        form->addRow(replace);

        auto *before = new QPushButton("Add custom rule before…");
        connect(before, &QPushButton::clicked, this, [this, event, target] {
            host_.editTree(
                {}, {}, -1,
                {{"group", event.group}, {"relativeTo", event.entry}, {"after", false}, {"target", target}});
        });
        auto *after = new QPushButton("Add custom rule after…");
        connect(after, &QPushButton::clicked, this, [this, event, target] {
            host_.editTree(
                {}, {}, -1,
                {{"group", event.group}, {"relativeTo", event.entry}, {"after", true}, {"target", target}});
        });
        addButtonsGrid(form, {before, after});
    }
}

bool EventRuleInspector::showGatedRule(QVBoxLayout *layout, const StoryEvent &event, bool liftable) {
    const auto gates =
        project_->sceneEvents()->flagEdits()[QString::number(selection_.row)].toObject()["gates"].toObject();
    bool gated = false;
    for (auto gate = gates.begin(); gate != gates.end(); ++gate) {
        const int pc = gate.key().toInt();
        gated |= event.triggerInstructions.contains(pc);
        for (const auto &action : event.requirements + event.actions)
            gated |= action.instructions.contains(pc);
    }
    if (!gated) return false;

    const auto charts = scenarioChart(*project_, {{"Mission", {selection_.row, event.entry, {}}}});
    const auto graph = std::find_if(charts.cbegin(), charts.cend(),
                                    [&](const auto &g) { return g.address.offset == event.entry; });
    if (graph == charts.cend()) return false;

    addRetailRuleBar(layout, event, liftable);

    auto *outline = new QTreeWidget;
    outline->setHeaderHidden(true);
    outline->setObjectName("storyCompactTree");
    outline->setWordWrap(true);
    outline->setTextElideMode(Qt::ElideNone);
    outline->setIndentation(16);

    auto splitUi = makeFlowSplitter(outline);
    layout->addWidget(splitUi.splitter, 1);

    struct GatedEntry {
        int stepIndex = -1;
        QString branchContext;
        bool isBranchHeader = false;
        QString branchLabel;
        QTreeWidgetItem *parentIfItem = nullptr;
    };
    QVector<GatedEntry> entries;
    QSet<int> visited;
    QTreeWidgetItem *focused = nullptr;

    std::function<void(int, QTreeWidgetItem *, const QString &)> buildTree =
        [&](int step, QTreeWidgetItem *parent, const QString &branchCtx) {
            if (step < 0 || step >= graph->steps.size()) return;
            const auto &s = graph->steps[step];
            const bool again = visited.contains(step);
            auto *item = new QTreeWidgetItem(
                parent, {(again ? "Continue → " : s.decision ? "IF  " : "") + s.title});
            item->setData(0, Qt::UserRole, entries.size());
            entries << GatedEntry{step, branchCtx, false, {}, nullptr};
            if (again) return;
            visited.insert(step);
            if (!focused && (s.address.offset == selection_.instruction ||
                             s.instructions.contains(selection_.instruction)))
                focused = item;
            for (const auto &edge : graph->edges)
                if (edge.from == step) {
                    if (edge.label.isEmpty()) {
                        buildTree(edge.to, parent, branchCtx);
                    } else {
                        const QString lbl =
                            edge.label == "Yes" ? "THEN" : edge.label == "No" ? "ELSE" : edge.label;
                        auto *branch = new QTreeWidgetItem(item, {lbl});
                        branch->setData(0, Qt::UserRole, entries.size());
                        entries << GatedEntry{-1, lbl, true, lbl, item};
                        buildTree(edge.to, branch, lbl);
                    }
                }
        };
    if (!graph->steps.isEmpty()) buildTree(0, outline->invisibleRootItem(), {});
    outline->expandAll();

    const auto native =
        EventFlow::read(project_->rom(), *project_->sceneEvents(), *project_->scenePrograms(),
                        selection_.row, project_->runtimeRom().isVanillaRetail(), false,
                        &*project_->campaignMap(), &*project_->dialogues());

    auto inspect = [this, outline, stepBox = splitUi.stepBox, stepScroll = splitUi.stepScroll,
                    entries, graph = *graph, native, event, liftable](QTreeWidgetItem *item) {
        if (!item || !item->data(0, Qt::UserRole).isValid()) return;
        const auto &entry = entries[item->data(0, Qt::UserRole).toInt()];
        auto *inner = resetStepBoxContent(stepScroll);
        auto *form = new QFormLayout(inner);
        form->setContentsMargins(2, 2, 2, 2);
        form->setVerticalSpacing(4);

        if (entry.isBranchHeader) {
            stepBox->setTitle(entry.branchLabel + " Branch");
            form->addRow(stepSummaryLabel(
                entry.branchLabel == "THEN"
                    ? "Steps inside this branch run when the IF condition above is TRUE."
                    : "Steps inside this branch run when the IF condition above is FALSE."));
            if (entry.parentIfItem) {
                auto *selIf = new QPushButton("Select parent IF");
                connect(selIf, &QPushButton::clicked, outline,
                        [outline, parent = entry.parentIfItem] { outline->setCurrentItem(parent); });
                form->addRow(selIf);
            }
            addRetailStructuralActions(form, event, liftable, "add or change " + entry.branchLabel + " steps");
            return;
        }

        const auto &step = graph.steps[entry.stepIndex];
        const auto address = step.address;
        if (address.offset >= 0) inner->setObjectName(QString("storyAction_%1").arg(address.offset));

        if (address.gateControl) {
            stepBox->setTitle("IF Condition (Edited)");
            const auto old = project_->sceneEvents()
                                 ->flagEdits()[QString::number(selection_.row)]
                                 .toObject()["gates"]
                                 .toObject()[QString::number(address.gate)]
                                 .toObject();
            const bool isKeep = old["mode"] == "keep";
            form->addRow(stepSummaryLabel(
                isKeep ? QString("Bypassed condition: %1.").arg(step.title)
                       : QString("Edited IF condition: %1.").arg(step.title)));
            addRetailModeControl(form, address.gate, address.gateReversed, old);
            const auto condObj = old["condition"].toObject();
            if (!isKeep && old["mode"] == "if" && condObj["type"].toString() == "flag") {
                const int curFlag = condObj["flag"].toInt(0);
                const bool curOn = condObj["value"].toInt(1) != 0;
                auto *flagBox = new QComboBox;
                flagBox->setObjectName(QString("storyGateFlag_%1").arg(address.gate));
                flagBox->setEditable(true);
                flagBox->setInsertPolicy(QComboBox::NoInsert);
                flagBox->setMaxVisibleItems(16);
                flagBox->setMinimumContentsLength(16);
                flagBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
                const auto allFlags = project_->sceneEvents()->flagChoices(selection_.row);
                for (auto it = allFlags.cbegin(); it != allFlags.cend(); ++it)
                    flagBox->addItem(QString("%1 [%2]").arg(it.value()).arg(it.key()), it.key());
                if (flagBox->findData(curFlag) < 0)
                    flagBox->addItem(QString("Flag %1 [%1]").arg(curFlag), curFlag);
                flagBox->setCurrentIndex(flagBox->findData(curFlag));
                flagBox->lineEdit()->setCursorPosition(0);
                flagBox->completer()->setFilterMode(Qt::MatchContains);
                flagBox->completer()->setCaseSensitivity(Qt::CaseInsensitive);
                if (flagBox->view()) {
                    flagBox->view()->setMinimumWidth(560);
                    flagBox->view()->setTextElideMode(Qt::ElideNone);
                }
                flagBox->setToolTip(flagBox->currentText());
                connect(flagBox, &QComboBox::currentTextChanged, flagBox,
                        [flagBox](const QString &t) { flagBox->setToolTip(t); });
                form->addRow("Flag", flagBox);

                auto *stateBox = new QComboBox;
                stateBox->setObjectName(QString("storyGateState_%1").arg(address.gate));
                stateBox->addItem("ON", 1);
                stateBox->addItem("OFF", 0);
                stateBox->setCurrentIndex(curOn ? 0 : 1);
                form->addRow("State", stateBox);

                auto applyFlagGate = [this, address, old](int nextFlag, int nextOn) {
                    const int row = selection_.row;
                    QTimer::singleShot(0, this, [this, row, address, old, nextFlag, nextOn] {
                        try {
                            auto next = *project_->sceneEvents();
                            auto updated = old;
                            auto c = updated["condition"].toObject();
                            c["flag"] = nextFlag;
                            c["value"] = nextOn;
                            updated["condition"] = c;
                            next.setRetailGate(row, address.gate, updated,
                                               *project_->scenePrograms());
                            edits_.commit(next, "Update IF condition flag");
                        } catch (const std::exception &e) {
                            edits_.error(QString::fromUtf8(e.what()));
                        }
                    });
                };
                connect(flagBox, &QComboBox::activated, this,
                        [flagBox, stateBox, applyFlagGate](int idx) {
                            applyFlagGate(flagBox->itemData(idx).toInt(),
                                          stateBox->currentData().toInt());
                        });
                connect(stateBox, &QComboBox::activated, this,
                        [flagBox, stateBox, applyFlagGate](int idx) {
                            applyFlagGate(flagBox->currentData().toInt(),
                                          stateBox->itemData(idx).toInt());
                        });
            }
            QVector<QPushButton *> btns;
            if (!isKeep) {
                auto *edit = new QPushButton("Combine / replace condition…");
                edit->setObjectName("storyEditRetailCondition");
                edit->setToolTip(
                    "Combine with AND/OR conditions, check Chaos Frame or party members, or pick another condition type.");
                btns << edit;
                connect(edit, &QPushButton::clicked, this, [this, address, old, group = event.group] {
                    try {
                        auto next = *project_->sceneEvents();
                        QJsonObject gate, flags;
                        auto translate = [&](QJsonObject value) {
                            if (address.gateReversed)
                                for (const QString key : {"yes", "no"}) {
                                    if (value[key] == "yes")
                                        value[key] = "no";
                                    else if (value[key] == "no")
                                        value[key] = "yes";
                                }
                            return value;
                        };
                        auto result = editRetailCondition(project_, selection_.row, group,
                                                          translate(old), this, &flags);
                        if (!result) return;
                        gate = translate(*result);
                        next.apply(flags, *project_->scenePrograms());
                        next.setRetailGate(selection_.row, address.gate, gate,
                                           *project_->scenePrograms());
                        edits_.commit(next);
                    } catch (const std::exception &e) {
                        edits_.error(QString::fromUtf8(e.what()));
                    }
                });
            }
            auto *restore = new QPushButton("Restore original IF");
            restore->setObjectName("storyRestoreRetailCondition");
            btns << restore;
            connect(restore, &QPushButton::clicked, this, [this, address] {
                try {
                    auto next = *project_->sceneEvents();
                    next.setRetailGate(selection_.row, address.gate, {}, *project_->scenePrograms());
                    edits_.commit(next);
                } catch (const std::exception &e) {
                    edits_.error(QString::fromUtf8(e.what()));
                }
            });
            addButtonsGrid(form, btns);
        } else {
            const QString roleTitle =
                step.decision ? QString("IF Condition")
                              : (entry.branchContext.isEmpty() ? QString("Action")
                                                               : entry.branchContext + " Action");
            stepBox->setTitle(roleTitle);
            bool foundNative = false;
            for (const auto &e : native) {
                if (e.triggerInstructions.contains(address.offset)) {
                    form->addRow(stepSummaryLabel(step.title));
                    for (const auto &f : e.triggerFields)
                        addField(form, f);
                    foundNative = true;
                    break;
                }
                for (const auto &a : e.requirements + e.actions) {
                    if (!a.instructions.contains(address.offset)) continue;
                    const auto gateInfo = retailGateForAction(a);
                    const auto existingGate =
                        gateInfo.pc >= 0
                            ? project_->sceneEvents()
                                  ->flagEdits()[QString::number(selection_.row)]
                                  .toObject()["gates"]
                                  .toObject()[QString::number(gateInfo.pc)]
                                  .toObject()
                            : QJsonObject{};
                    form->addRow(stepSummaryLabel(
                        describeRetailStep(a, a.condition, step.decision, a.kind == "requirement", false, {})));
                    if (gateInfo.pc >= 0)
                        addRetailModeControl(form, gateInfo.pc, gateInfo.reversed, existingGate);
                    const bool stepSkipped = addRetailSkipControl(form, a);
                    if (!a.condition.operation.isEmpty()) addCondition(form, a.condition, gateInfo);
                    if (!a.worldChains.isEmpty()) {
                        addWorldChainsUi(form, a);
                    } else {
                        int fieldState = -1;
                        for (const auto &f : a.fields)
                            if (f.label == "State") fieldState = f.value;
                        bool battleReadyWarn = false;
                        for (const auto &f : a.fields) {
                            addField(form, f, gateInfo, fieldState, stepSkipped);
                            if (!stepSkipped &&
                                ((f.label == "Location state" && f.value == 2) ||
                                 (f.label == "Scenario marker" && f.value == 1)))
                                battleReadyWarn = true;
                        }
                        if (battleReadyWarn)
                            form->addRow(mutedNote(
                                "Note: Sets this location's icon or marker to battle-ready even if it was already cleared."));
                    }
                    if (!a.detail.isEmpty()) form->addRow(mutedNote(a.detail));
                    addEventStepBugfixNotes(form, project_, a.title + " " + a.detail);
                    QVector<QPushButton *> btns = gateControls(a, event.group);
                    btns += worldEntryButtons(a);
                    if (a.scene >= 0 && (host_.editCutscene || host_.editCutsceneWithRule)) {
                        auto *edit = new QPushButton("Edit cutscene…");
                        edit->setObjectName("storyEditCutscene");
                        btns << edit;
                        connect(edit, &QPushButton::clicked, this, [this, id = a.scene, at = a.requestOffset] {
                            if (host_.editCutsceneWithRule)
                                host_.editCutsceneWithRule(id, selection_.row, at, {});
                            else if (host_.editCutscene)
                                host_.editCutscene(id, selection_.row, at);
                        });
                    }
                    addButtonsGrid(form, btns);
                    if (!step.decision)
                        addRetailStructuralActions(
                            form, event, liftable,
                            entry.branchContext.isEmpty() ? "change action"
                                                          : "change " + entry.branchContext);
                    foundNative = true;
                    break;
                }
                if (foundNative) break;
            }
            if (!foundNative) {
                form->addRow(stepSummaryLabel(step.title.isEmpty() ? "Built-in event step." : step.title + "."));
                if (!step.decision)
                    addRetailStructuralActions(
                        form, event, liftable,
                        entry.branchContext.isEmpty() ? "change action" : "change " + entry.branchContext);
            }
        }
        for (const auto &flag : step.flags)
            form->addRow(eventFlagLinks(project_, selection_.row, flag.id, [this](int row, int at) {
                if (host_.openEventInstruction) host_.openEventInstruction(row, at);
            }));
    };

    outline->setCurrentItem(focused ? focused : outline->topLevelItem(0));
    inspect(outline->currentItem());
    connect(outline, &QTreeWidget::currentItemChanged, this,
            [this, inspect, entries, steps = graph->steps](QTreeWidgetItem *item) {
                if (!item) return;
                if (item->data(0, Qt::UserRole).isValid()) {
                    const auto &entry = entries[item->data(0, Qt::UserRole).toInt()];
                    if (!entry.isBranchHeader && entry.stepIndex >= 0 && entry.stepIndex < steps.size()) {
                        const auto address = steps[entry.stepIndex].address;
                        if (address.offset >= 0) {
                            selection_.instruction = address.offset;
                            focusStep(address.offset, {});
                        }
                    }
                }
                inspect(item);
            });
    return true;
}

void EventRuleInspector::showAuthored(QVBoxLayout *layout, const StoryEvent &event,
                                      const EventRulePresentation &rule) {
    const auto tree = rule.tree;

    // Compact 1-row Rule bar matching the Retail Rule bar.
    auto *controls = new QHBoxLayout;
    controls->setContentsMargins(0, 0, 0, 0);
    controls->setSpacing(6);
    auto *edit = new QPushButton("Edit full rule…");
    edit->setObjectName("storyEditFullRule");
    auto *copy = new QPushButton("Duplicate");
    copy->setObjectName("storyDuplicateRule");
    auto *remove = new QPushButton("Delete");
    remove->setObjectName("storyDeleteRule");
    controls->addWidget(edit);
    controls->addWidget(copy);
    controls->addWidget(remove);
    controls->addStretch(1);

    auto *moreBtn = new QPushButton("More");
    moreBtn->setObjectName("storyRuleMoreActions");
    auto *menu = new QMenu(moreBtn);
    auto *rawAct = menu->addAction("View raw VM instructions…");
    rawAct->setObjectName("storyRawInstructionsAction");
    connect(rawAct, &QAction::triggered, this, [this, at = event.entry] {
        if (host_.rawInstructions) host_.rawInstructions(at);
    });
    moreBtn->setMenu(menu);
    controls->addWidget(moreBtn);
    layout->addLayout(controls);

    connect(edit, &QPushButton::clicked, this, [this, id = event.authoredId] { host_.editTree(id); });
    connect(copy, &QPushButton::clicked, this, [this, tree] {
        auto draft = tree;
        draft.remove("id");
        draft["name"] = tree["name"].toString() + " copy";
        host_.editTree({}, {}, -1, draft);
    });
    connect(remove, &QPushButton::clicked, this,
            [this, id = event.authoredId, row = selection_.row] { edits_.removeRule(row, id); });

    const bool hasSceneButtons =
        (host_.editCutscene || host_.editCutsceneWithRule) &&
        std::any_of(rule.outline.cbegin(), rule.outline.cend(),
                    [](const EventOutlineItem &n) { return n.scene >= 0; });
    auto *preview = new QTreeWidget;
    preview->setObjectName("storyAuthoredTree");
    preview->setColumnCount(hasSceneButtons ? 2 : 1);
    preview->setHeaderHidden(true);
    preview->setWordWrap(true);
    preview->setTextElideMode(Qt::ElideNone);
    preview->setIndentation(16);
    preview->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    if (hasSceneButtons) preview->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    auto splitUi = makeFlowSplitter(preview);
    layout->addWidget(splitUi.splitter, 1);

    QMap<QVector<int>, QTreeWidgetItem *> items;
    QMap<QVector<int>, EventOutlineItem> outlineByPath;
    items.insert({}, preview->invisibleRootItem());
    for (const auto &node : rule.outline) {
        auto parent = node.path;
        parent.removeLast();
        auto *item = new QTreeWidgetItem(items.value(parent),
                                         {node.reachable ? node.label : "Unreachable · " + node.label});
        items.insert(node.path, item);
        outlineByPath.insert(node.path, node);
        item->setData(0, Qt::UserRole, QVariant::fromValue(node.path));
        item->setData(0, Qt::UserRole + 1, rule.stepOffsets.value(node.path, event.entry));
        if (hasSceneButtons && node.scene >= 0) {
            auto *open = new QPushButton("Edit cutscene…");
            preview->setItemWidget(item, 1, open);
            connect(open, &QPushButton::clicked, this, [this, node, id = event.authoredId] {
                if (host_.editCutsceneWithRule)
                    host_.editCutsceneWithRule(node.scene, selection_.row, node.request, id);
                else if (host_.editCutscene)
                    host_.editCutscene(node.scene, selection_.row, node.request);
            });
        }
    }
    preview->expandAll();
    if (rule.fallsThrough)
        layout->addWidget(mutedNote("When these steps finish, the next rule for this trigger runs."));

    auto inspect = [this, stepBox = splitUi.stepBox, stepScroll = splitUi.stepScroll, tree,
                    outlineByPath, event](QTreeWidgetItem *item) {
        auto *inner = resetStepBoxContent(stepScroll);
        auto *form = new QFormLayout(inner);
        form->setContentsMargins(2, 2, 2, 2);
        form->setVerticalSpacing(4);

        if (!item) {
            stepBox->setTitle("Rule Steps");
            form->addRow(stepSummaryLabel("This custom rule has no steps yet."));
            auto *addAction = new QPushButton("+ Add THEN action…");
            addAction->setObjectName("storyAddStepAfter");
            connect(addAction, &QPushButton::clicked, this, [this, event] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, {}, ChartTreeEdit::AddAction);
            });
            auto *addIf = new QPushButton("+ Add IF condition…");
            addIf->setObjectName("storyAddIfHere");
            connect(addIf, &QPushButton::clicked, this, [this, event] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, {}, ChartTreeEdit::AddDecision);
            });
            addButtonsGrid(form, {addAction, addIf});
            return;
        }

        const auto path = item->data(0, Qt::UserRole).value<QVector<int>>();
        const auto outlineNode = outlineByPath.value(path);
        const auto info = describeAuthoredStep(tree, path, outlineNode.label, selection_.row, project_);

        stepBox->setTitle(info.boxTitle.isEmpty() ? "Selected Step" : info.boxTitle);
        form->addRow(stepSummaryLabel(info.description.isEmpty() ? outlineNode.label : info.description));
        addEventStepBugfixNotes(form, project_, outlineNode.label + " " + info.description);
        if (!outlineNode.reachable)
            form->addRow(mutedNote("Note: Earlier steps end this rule before reaching this line."));

        if (info.flagId >= 0) {
            form->addRow(eventFlagLinks(project_, selection_.row, info.flagId, [this](int row, int at) {
                if (host_.openEventInstruction)
                    host_.openEventInstruction(row, at);
                else if (row == selection_.row)
                    host_.selectOffset(at);
            }));
        }

        if (info.kind == AuthoredStepInfo::DecisionIf || info.kind == AuthoredStepInfo::ConditionLeaf) {
            auto *changeIf = new QPushButton(info.changeLabel);
            changeIf->setObjectName("storyChangeStep");
            connect(changeIf, &QPushButton::clicked, this, [this, event, targetPath = info.editPath] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, targetPath, ChartTreeEdit::Edit);
            });
            form->addRow(changeIf);

            auto *addThen = new QPushButton("+ Add THEN step…");
            addThen->setObjectName("storyAddThenStep");
            connect(addThen, &QPushButton::clicked, this, [this, event, p = info.ifPath + QVector<int>{1}] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, p, ChartTreeEdit::AddAction);
            });
            auto *addElse = new QPushButton("+ Add ELSE step…");
            addElse->setObjectName("storyAddElseStep");
            connect(addElse, &QPushButton::clicked, this, [this, event, p = info.ifPath + QVector<int>{2}] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, p, ChartTreeEdit::AddAction);
            });
            auto *removeIf = new QPushButton("Remove IF…");
            removeIf->setObjectName("storyRemoveStep");
            connect(removeIf, &QPushButton::clicked, this, [this, event, p = info.ifPath] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, p, ChartTreeEdit::Remove);
            });
            addButtonsGrid(form, {addThen, addElse, removeIf});
        } else if (info.kind == AuthoredStepInfo::BranchFolder) {
            const QString lbl = info.branchContext.isEmpty() ? QString("branch") : info.branchContext;
            auto *addAction = new QPushButton(QString("+ Add %1 action…").arg(lbl));
            addAction->setObjectName("storyAddStepAfter");
            connect(addAction, &QPushButton::clicked, this, [this, event, p = info.branchPath] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, p, ChartTreeEdit::AddAction);
            });
            auto *addIf = new QPushButton(QString("+ Add IF inside %1…").arg(lbl));
            addIf->setObjectName("storyAddIfHere");
            connect(addIf, &QPushButton::clicked, this, [this, event, p = info.branchPath] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, p, ChartTreeEdit::AddDecision);
            });
            addButtonsGrid(form, {addAction, addIf});
        } else if (info.kind == AuthoredStepInfo::Action) {
            auto *changeAction = new QPushButton(info.changeLabel);
            changeAction->setObjectName("storyChangeStep");
            connect(changeAction, &QPushButton::clicked, this, [this, event, targetPath = info.editPath] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, targetPath, ChartTreeEdit::Edit);
            });
            form->addRow(changeAction);

            QVector<QPushButton *> secondary;
            if (info.node["type"] == "worldLocationState" && host_.openWorldEntryRules) {
                const int loc = info.node["location"].toInt(-1);
                if (loc >= 1 && loc <= 40) {
                    const QString locName =
                        project_->campaignMap() ? project_->campaignMap()->displayName(loc)
                                                : QString("Location %1").arg(loc);
                    auto *openEntry = new QPushButton(QString("Open %1 entry rules →").arg(locName));
                    openEntry->setObjectName(QString("storyOpenWorldEntry_%1").arg(loc));
                    connect(openEntry, &QPushButton::clicked, this,
                            [this, loc] { host_.openWorldEntryRules(loc); });
                    secondary << openEntry;
                }
            }
            if (outlineNode.scene >= 0 && (host_.editCutscene || host_.editCutsceneWithRule)) {
                auto *editScene = new QPushButton("Edit cutscene…");
                editScene->setObjectName("storyEditCutscene");
                connect(editScene, &QPushButton::clicked, this, [this, outlineNode, id = event.authoredId] {
                    if (host_.editCutsceneWithRule)
                        host_.editCutsceneWithRule(outlineNode.scene, selection_.row, outlineNode.request, id);
                    else if (host_.editCutscene)
                        host_.editCutscene(outlineNode.scene, selection_.row, outlineNode.request);
                });
                secondary << editScene;
            }
            auto *addAfter = new QPushButton("+ Add step after…");
            addAfter->setObjectName("storyAddStepAfter");
            connect(addAfter, &QPushButton::clicked, this, [this, event, targetPath = info.editPath] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, targetPath,
                                    ChartTreeEdit::AddAction);
            });
            secondary << addAfter;

            auto *addIf = new QPushButton("+ Add IF here…");
            addIf->setObjectName("storyAddIfHere");
            connect(addIf, &QPushButton::clicked, this, [this, event, targetPath = info.editPath] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, targetPath,
                                    ChartTreeEdit::AddDecision);
            });
            secondary << addIf;

            auto *removeStep = new QPushButton("Remove step");
            removeStep->setObjectName("storyRemoveStep");
            connect(removeStep, &QPushButton::clicked, this, [this, event, targetPath = info.editPath] {
                edits_.editTreeStep(selection_.row, event, event.authoredId, targetPath,
                                    ChartTreeEdit::Remove);
            });
            secondary << removeStep;

            addButtonsGrid(form, secondary);
        }
    };

    QTreeWidgetItem *initial =
        !selection_.nodePath.isEmpty() ? items.value(selection_.nodePath) : preview->topLevelItem(0);
    if (initial) preview->setCurrentItem(initial);
    inspect(preview->currentItem());

    connect(preview, &QTreeWidget::currentItemChanged, this,
            [this, inspect](QTreeWidgetItem *item) {
                if (!item) return;
                selection_.nodePath = item->data(0, Qt::UserRole).value<QVector<int>>();
                selection_.instruction = item->data(0, Qt::UserRole + 1).toInt();
                focusStep(selection_.instruction, selection_.nodePath);
                inspect(item);
            });
    connect(preview, &QTreeWidget::itemDoubleClicked, this,
            [this, event, tree, outlineByPath](QTreeWidgetItem *item) {
                if (!item) return;
                const auto path = item->data(0, Qt::UserRole).value<QVector<int>>();
                const auto info =
                    describeAuthoredStep(tree, path, outlineByPath.value(path).label, selection_.row, project_);
                if (info.kind == AuthoredStepInfo::BranchFolder)
                    edits_.editTreeStep(selection_.row, event, event.authoredId, info.branchPath,
                                        ChartTreeEdit::AddAction);
                else if (!info.editPath.isEmpty())
                    edits_.editTreeStep(selection_.row, event, event.authoredId, info.editPath,
                                        ChartTreeEdit::Edit);
                else
                    host_.editTree(event.authoredId, path);
            });
}

void EventRuleInspector::showRetail(QVBoxLayout *layout, const StoryEvent &event, bool liftable) {
    addRetailRuleBar(layout, event, liftable);
    if (event.simpleVisit) layout->addWidget(mutedNote("After the cutscene, return to gameplay."));

    auto *outline = new QTreeWidget;
    outline->setObjectName("storyCompactTree");
    outline->setHeaderHidden(true);
    outline->setWordWrap(true);
    outline->setTextElideMode(Qt::ElideNone);
    outline->setIndentation(16);

    auto splitUi = makeFlowSplitter(outline);
    layout->addWidget(splitUi.splitter, 1);

    struct Step {
        StoryAction action;
        StoryCondition predicate;
        int offset = -1;
        bool reference = false;
        bool isDecision = false;
        bool isRequirement = false;
        bool isBranchHeader = false;
        QString branchContext;
        QString branchLabel;
        QTreeWidgetItem *parentIfItem = nullptr;
    };
    QVector<Step> steps;
    QTreeWidgetItem *selected = nullptr;
    auto add = [&](QTreeWidgetItem *parent, QString text, Step step) {
        auto *item = new QTreeWidgetItem(parent, {text});
        item->setData(0, Qt::UserRole, steps.size());
        if (!step.isBranchHeader &&
            (!selected || step.action.instructions.contains(selection_.instruction)))
            selected = item;
        steps << std::move(step);
        return item;
    };

    auto *root = outline->invisibleRootItem();
    auto *bodyRoot = root;
    QString currentBranch;
    for (const auto &a : event.requirements) {
        Step reqStep;
        reqStep.action = a;
        reqStep.predicate = a.condition;
        reqStep.offset = a.instructions.first();
        reqStep.isDecision = true;
        reqStep.isRequirement = true;
        reqStep.branchContext = currentBranch;
        auto *predicate = add(bodyRoot, "IF  " + storyConditionText(a.condition), std::move(reqStep));

        Step thenHeader;
        thenHeader.isBranchHeader = true;
        thenHeader.branchLabel = "THEN";
        thenHeader.parentIfItem = predicate;
        bodyRoot = add(predicate, "THEN", std::move(thenHeader));
        currentBranch = "THEN";

        Step skipBranch;
        skipBranch.isBranchHeader = true;
        skipBranch.branchLabel = "ELSE";
        skipBranch.parentIfItem = predicate;
        add(predicate, "ELSE  Skip this event", std::move(skipBranch));
    }

    auto tree = storyTree(event, program_);
    auto containsFocus = [&](auto &&self, const QVector<StoryTreeNode> &nodes) -> bool {
        for (const auto &n : nodes)
            if (n.kind != StoryTreeNode::Reference &&
                (event.actions[n.action].instructions.contains(selection_.instruction) ||
                 self(self, n.thenBranch) || self(self, n.elseBranch)))
                return true;
        return false;
    };
    if (selection_.instruction >= 0 && !containsFocus(containsFocus, tree.nodes)) {
        for (int i = 0; i < event.actions.size(); ++i)
            if (event.actions[i].instructions.contains(selection_.instruction)) {
                tree = storyTree(event, program_, selection_.instruction);
                if (!containsFocus(containsFocus, tree.nodes)) {
                    StoryTreeNode omitted;
                    omitted.action = i;
                    omitted.offset = event.actions[i].instructions.first();
                    tree.nodes.prepend(omitted);
                }
                break;
            }
    }

    std::function<void(QTreeWidgetItem *, const QVector<StoryTreeNode> &, const QString &)> render;
    render = [&](QTreeWidgetItem *parent, const QVector<StoryTreeNode> &nodes, const QString &branchCtx) {
        for (const auto &n : nodes) {
            if (n.kind == StoryTreeNode::Reference) {
                Step ref;
                ref.offset = n.offset;
                ref.reference = true;
                ref.branchContext = branchCtx;
                add(parent, n.referenceLabel + " → " + destination(n.offset), std::move(ref));
                continue;
            }
            const auto &a = event.actions[n.action];
            const bool decision = n.kind == StoryTreeNode::Decision;
            const bool req = a.kind == "requirement";
            auto condition = decision ? n.condition : a.condition;
            Step step;
            step.action = a;
            step.predicate = condition;
            step.offset = n.offset;
            step.isDecision = decision || req || !condition.operation.isEmpty();
            step.isRequirement = req;
            step.branchContext = branchCtx;
            auto *item = add(parent,
                             (decision || req ? "IF  " : "") +
                                 (condition.operation.isEmpty() ? a.title : storyConditionText(condition)),
                             std::move(step));
            if (a.skipped) item->setForeground(0, QColor(0x7a, 0x67, 0x52));
            if (decision) {
                for (auto branch :
                     {qMakePair(QString("THEN"), &n.thenBranch), qMakePair(QString("ELSE"), &n.elseBranch)}) {
                    if (branch.second->isEmpty()) continue;
                    Step hdr;
                    hdr.isBranchHeader = true;
                    hdr.branchLabel = branch.first;
                    hdr.parentIfItem = item;
                    auto *group = add(item, branch.first, std::move(hdr));
                    render(group, *branch.second, branch.first);
                }
            }
        }
    };
    render(bodyRoot, tree.nodes, currentBranch);
    outline->expandAll();
    outline->setVisible(!steps.isEmpty());

    auto inspect = [this, outline, steps, stepBox = splitUi.stepBox, stepScroll = splitUi.stepScroll,
                    event, liftable](QTreeWidgetItem *item) {
        if (!item || !item->data(0, Qt::UserRole).isValid()) {
            stepBox->setTitle("Selected Step");
            auto *inner = resetStepBoxContent(stepScroll);
            auto *form = new QFormLayout(inner);
            form->addRow(stepSummaryLabel("Select any line above to inspect or change what it does."));
            return;
        }
        const auto &step = steps[item->data(0, Qt::UserRole).toInt()];
        const auto &a = step.action;
        auto *inner = resetStepBoxContent(
            stepScroll, step.offset >= 0 ? QString("storyAction_%1").arg(step.offset) : QString{});
        auto *form = new QFormLayout(inner);
        form->setContentsMargins(2, 2, 2, 2);
        form->setVerticalSpacing(4);

        if (step.isBranchHeader) {
            stepBox->setTitle(step.branchLabel + " Branch");
            form->addRow(stepSummaryLabel(
                step.branchLabel == "THEN"
                    ? "Steps inside this branch run when the IF condition above is TRUE."
                    : "Steps inside this branch run when the IF condition above is FALSE."));
            if (step.parentIfItem) {
                auto *selIf = new QPushButton("Select parent IF");
                connect(selIf, &QPushButton::clicked, outline,
                        [outline, parent = step.parentIfItem] { outline->setCurrentItem(parent); });
                form->addRow(selIf);
            }
            addRetailStructuralActions(form, event, liftable, "add or change " + step.branchLabel + " steps");
            return;
        }

        if (step.reference) {
            const QString destName = destination(step.offset);
            stepBox->setTitle(step.branchContext.isEmpty() ? "Jump"
                                                           : QString("Jump (%1)").arg(step.branchContext));
            form->addRow(stepSummaryLabel(describeRetailStep({}, {}, false, false, true, destName)));
            auto *open = new QPushButton("Jump to target step");
            form->addRow(open);
            connect(open, &QPushButton::clicked, this, [this, at = step.offset] { host_.selectOffset(at); });
            return;
        }

        // Dynamic box title clearly distinguishing IF Condition vs THEN / ELSE Action.
        if (step.isDecision) {
            stepBox->setTitle("IF Condition");
        } else {
            stepBox->setTitle(step.branchContext.isEmpty() ? "Action"
                                                           : QString("%1 Action").arg(step.branchContext));
        }

        const auto gateInfo = retailGateForAction(a);
        const auto existingGate =
            gateInfo.pc >= 0
                ? project_->sceneEvents()
                      ->flagEdits()[QString::number(selection_.row)]
                      .toObject()["gates"]
                      .toObject()[QString::number(gateInfo.pc)]
                      .toObject()
                : QJsonObject{};

        form->addRow(stepSummaryLabel(
            describeRetailStep(a, step.predicate, step.isDecision, step.isRequirement, false, {})));

        if (gateInfo.pc >= 0)
            addRetailModeControl(form, gateInfo.pc, gateInfo.reversed, existingGate);

        const bool stepSkipped = addRetailSkipControl(form, a);

        if (!step.predicate.operation.isEmpty()) addCondition(form, step.predicate, gateInfo);
        if (!a.worldChains.isEmpty()) {
            addWorldChainsUi(form, a);
        } else {
            int fieldState = -1;
            for (const auto &f : a.fields)
                if (f.label == "State") fieldState = f.value;
            bool battleReadyWarn = false;
            for (const auto &f : a.fields) {
                addField(form, f, gateInfo, fieldState, stepSkipped);
                if (!stepSkipped &&
                    ((f.label == "Location state" && f.value == 2) ||
                     (f.label == "Scenario marker" && f.value == 1)))
                    battleReadyWarn = true;
                if (f.kind == "flag" || f.label == "Flag")
                    form->addRow(eventFlagLinks(project_, selection_.row, f.value, [this](int row, int at) {
                        if (host_.openEventInstruction)
                            host_.openEventInstruction(row, at);
                        else if (row == selection_.row)
                            host_.selectOffset(at);
                    }));
            }
            if (battleReadyWarn)
                form->addRow(mutedNote(
                    "Note: Sets this location's icon or marker to battle-ready even if it was already cleared."));
        }
        if (!a.detail.isEmpty() && a.detail != describeRetailStep(a, step.predicate, step.isDecision,
                                                                   step.isRequirement, false, {})) {
            form->addRow(mutedNote(a.detail));
        }
        addEventStepBugfixNotes(form, project_, a.title + " " + a.detail);

        auto controlButtons = gateControls(a, event.group);
        controlButtons += worldEntryButtons(a);
        if (a.answerScene >= 0 && hasDecisions_) {
            auto *decide = new QPushButton("Swap / inspect answers…");
            decide->setObjectName("storyInspectDecision");
            controlButtons << decide;
            connect(decide, &QPushButton::clicked, this, [this] { showDecisions(); });
        }
        if (a.kind == "program" && !a.fields.isEmpty() && host_.openEventProgram) {
            auto *open = new QPushButton("Open related events");
            open->setObjectName(QString("storyOpenProgram_%1").arg(a.fields.first().offset));
            controlButtons << open;
            connect(open, &QPushButton::clicked, this,
                    [this, row = a.fields.first().value] { host_.openEventProgram(row); });
        }
        if (a.scene >= 0 && (host_.editCutscene || host_.editCutsceneWithRule)) {
            auto *open = new QPushButton("Edit cutscene…");
            open->setObjectName("storyEditCutscene");
            controlButtons << open;
            connect(open, &QPushButton::clicked, this,
                    [this, id = a.scene, at = a.requestOffset, authoredId = event.authoredId] {
                        if (host_.editCutsceneWithRule)
                            host_.editCutsceneWithRule(id, selection_.row, at, authoredId);
                        else if (host_.editCutscene)
                            host_.editCutscene(id, selection_.row, at);
                    });
        }
        if (a.target >= 0 && step.predicate.operation.isEmpty()) {
            auto link = [&](QString prefix, int at) {
                auto *open = new QPushButton(prefix + destination(at));
                controlButtons << open;
                connect(open, &QPushButton::clicked, this, [this, at] { host_.selectOffset(at); });
            };
            link(a.otherwise >= 0 ? "THEN → " : "Go to → ", a.target);
            if (a.otherwise >= 0) link("ELSE → ", a.otherwise);
        }
        addButtonsGrid(form, controlButtons);

        // Always show a clear path to structurally change THEN/ELSE actions (or non-gateable IFs).
        if (!step.isDecision) {
            const QString verb =
                step.branchContext.isEmpty() ? "change this action" : "change " + step.branchContext;
            addRetailStructuralActions(form, event, liftable, verb);
        } else if (controlButtons.isEmpty()) {
            addRetailStructuralActions(form, event, liftable, "change this IF condition");
        }
    };

    outline->setCurrentItem(selected);
    if (selected) outline->scrollToItem(selected);
    inspect(selected);

    connect(outline, &QTreeWidget::currentItemChanged, this,
            [this, inspect, steps](QTreeWidgetItem *item) {
                if (!item) return;
                if (item->data(0, Qt::UserRole).isValid()) {
                    const auto &step = steps[item->data(0, Qt::UserRole).toInt()];
                    if (!step.reference && !step.isBranchHeader && step.offset >= 0) {
                        selection_.instruction = step.offset;
                        focusStep(step.offset, {});
                    }
                }
                inspect(item);
            });
    connect(outline, &QTreeWidget::itemActivated, this, [this, steps](QTreeWidgetItem *item) {
        if (!item || !item->data(0, Qt::UserRole).isValid()) return;
        const auto &s = steps[item->data(0, Qt::UserRole).toInt()];
        if (s.reference) host_.selectOffset(s.offset);
    });

    if (selection_.instruction >= 0 && selection_.instruction != event.entry) {
        auto *back = new QPushButton("Back to event start");
        layout->addWidget(back);
        connect(back, &QPushButton::clicked, this, [this] { host_.selectOffset(selection_.entryOffset); });
    }
    if (!tree.otherEntries.isEmpty()) {
        auto *other = new QHBoxLayout;
        auto *choices = new QComboBox;
        choices->setObjectName("storyOtherPaths");
        choices->setMaxVisibleItems(16);
        choices->setMinimumContentsLength(16);
        choices->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        for (int at : tree.otherEntries)
            choices->addItem(destination(at), at);
        auto *open = new QPushButton("Open path");
        other->addWidget(new QLabel("Other event paths"));
        other->addWidget(choices, 1);
        other->addWidget(open);
        connect(open, &QPushButton::clicked, this,
                [this, choices] { host_.selectOffset(choices->currentData().toInt()); });
        layout->addLayout(other);
    }
}

EventRuleInspector::RetailGateInfo EventRuleInspector::retailGateForAction(const StoryAction &a) const {
    const auto retailBytes = selection_.row >= 4 && !EventAuthoring::newMissionSlot(selection_.row)
                                 ? SceneEvents::retailRow(project_->rom(), selection_.row)
                                 : QByteArray{};
    if (retailBytes.isEmpty() || a.instructions.isEmpty())
        return {};
    const int last = a.instructions.last();
    if (a.target >= 0 && a.otherwise >= 0 && last < retailBytes.size() &&
        RetailEventGate::supports(retailBytes, selection_.row, last)) {
        const int taken = last + 2 + qint8(u8(retailBytes, last + 1)) * 2;
        const int fallthrough = last + 2;
        if ((a.target == taken && a.otherwise == fallthrough) ||
            (a.target == fallthrough && a.otherwise == taken)) {
            return {last, a.target != taken};
        }
    }
    if ((a.kind == "requirement" || a.kind == "trigger") && last < retailBytes.size() &&
        u8(retailBytes, last) == 0x2f) {
        int comparisons = 0, pc = -1;
        for (int at : a.instructions) {
            if (RetailEventGate::supports(retailBytes, selection_.row, at)) {
                ++comparisons;
                pc = at;
            }
        }
        if (comparisons == 1 && pc == last - 2 && qint8(u8(retailBytes, pc + 1)) == 1)
            return {pc, false};
    }
    for (int pc : a.instructions) {
        if (RetailEventGate::supports(retailBytes, selection_.row, pc))
            return {pc, false};
    }
    return {};
}

void EventRuleInspector::addRetailModeControl(QFormLayout *form, int gatePc, bool reversed,
                                              const QJsonObject &existingGate) {
    if (gatePc < 0)
        return;
    auto *modeBox = new QComboBox;
    modeBox->setObjectName("storyRetailConditionMode");
    modeBox->addItem("Check condition", 0);
    modeBox->addItem("Always run THEN (skip check)", 1);
    modeBox->addItem("Always run ELSE (skip check)", 2);
    int curMode = 0;
    if (existingGate["mode"] == "keep") {
        const bool semanticYes = (existingGate["outcome"] == "yes") != reversed;
        curMode = semanticYes ? 1 : 2;
    }
    modeBox->setCurrentIndex(curMode);
    modeBox->setToolTip(
        "Bypass this IF check directly to always run the THEN or ELSE branch without changing any story flags.");
    form->addRow("Mode", modeBox);
    connect(modeBox, &QComboBox::activated, this, [this, gatePc, reversed, modeBox](int idx) {
        const int mode = modeBox->itemData(idx).toInt();
        const int row = selection_.row;
        QTimer::singleShot(0, this, [this, row, gatePc, reversed, mode] {
            try {
                auto next = *project_->sceneEvents();
                if (mode == 0) {
                    next.setRetailGate(row, gatePc, {}, *project_->scenePrograms());
                } else {
                    const bool wantThen = (mode == 1);
                    const QString rawOutcome = (wantThen != reversed) ? "yes" : "no";
                    next.setRetailGate(row, gatePc, {{"mode", "keep"}, {"outcome", rawOutcome}},
                                       *project_->scenePrograms());
                }
                edits_.commit(next, mode == 0 ? "Restore IF condition"
                                    : mode == 1 ? "Bypass IF: always run THEN"
                                                : "Bypass IF: always run ELSE");
            } catch (const std::exception &e) {
                edits_.error(QString::fromUtf8(e.what()));
            }
        });
    });
}

bool EventRuleInspector::addRetailSkipControl(QFormLayout *form, const StoryAction &a) {
    if (!a.skippable || a.skipAnchor < 0 || a.skipOffsets.isEmpty() || chartDraft_ ||
        !project_->sceneEvents())
        return false;
    const int row = selection_.row;
    const auto skips =
        project_->sceneEvents()->flagEdits()[QString::number(row)].toObject()["skips"].toObject();
    const bool isSkipped = skips.contains(QString::number(a.skipAnchor));
    auto *box = new QCheckBox("Skip this step (do not run)");
    box->setObjectName(QString("storySkipRetailStep_%1").arg(a.skipAnchor));
    box->setChecked(isSkipped);
    box->setToolTip(
        "Replaces this built-in action with a safe no-op without changing surrounding steps or registers. Uncheck to restore.");
    form->addRow(box);
    connect(box, &QCheckBox::toggled, this,
            [this, row, anchor = a.skipAnchor, offsets = a.skipOffsets](bool checked) {
                QTimer::singleShot(0, this, [this, row, anchor, offsets, checked] {
                    try {
                        auto next = *project_->sceneEvents();
                        next.setRetailSkip(row, anchor, checked ? offsets : QVector<int>{},
                                           *project_->scenePrograms());
                        edits_.commit(next, checked ? "Skip built-in event step"
                                                    : "Restore built-in event step");
                    } catch (const std::exception &e) {
                        edits_.error(QString::fromUtf8(e.what()));
                    }
                });
            });
    return isSkipped;
}

void EventRuleInspector::addWorldChainsUi(QFormLayout *form, const StoryAction &a) {
    const int row = selection_.row;
    const bool canSkip = row >= 4 && !EventAuthoring::newMissionSlot(row) &&
                         EventAuthoring::supported(row) && !chartDraft_ && project_->sceneEvents();
    const auto skips = project_->sceneEvents()
                           ? project_->sceneEvents()->flagEdits()[QString::number(row)].toObject()["skips"].toObject()
                           : QJsonObject{};
    QSet<int> coveredFields;
    for (const auto &chain : a.worldChains) {
        const bool chainSkipped = canSkip && skips.contains(QString::number(chain.anchorOffset));
        auto *group = new QGroupBox(chainSkipped ? "[Skipped] " + chain.title : chain.title);
        group->setObjectName(QString("storyWorldChainBox_%1").arg(chain.anchorOffset));
        auto *chainForm = new QFormLayout(group);
        chainForm->setContentsMargins(6, 4, 6, 4);
        chainForm->setVerticalSpacing(3);
        if (canSkip && chain.anchorOffset >= 0 && !chain.offsets.isEmpty()) {
            auto *skipBox = new QCheckBox("Skip this update");
            skipBox->setObjectName(QString("storySkipWorldChain_%1").arg(chain.anchorOffset));
            skipBox->setChecked(chainSkipped);
            skipBox->setToolTip(
                "Removes this world-map reveal or hide entry cleanly without affecting other roads in this list.");
            chainForm->addRow(skipBox);
            connect(skipBox, &QCheckBox::toggled, this,
                    [this, row, anchor = chain.anchorOffset, offsets = chain.offsets](bool checked) {
                        QTimer::singleShot(0, this, [this, row, anchor, offsets, checked] {
                            try {
                                auto next = *project_->sceneEvents();
                                next.setRetailSkip(row, anchor, checked ? offsets : QVector<int>{},
                                                   *project_->scenePrograms());
                                edits_.commit(next, checked ? "Skip world map update"
                                                            : "Restore world map update");
                            } catch (const std::exception &e) {
                                edits_.error(QString::fromUtf8(e.what()));
                            }
                        });
                    });
        }
        bool setsBattleReady = false;
        for (int idx : chain.fieldIndices) {
            if (idx < 0 || idx >= a.fields.size()) continue;
            coveredFields.insert(idx);
            const auto &f = a.fields[idx];
            addField(chainForm, f, {}, -1, chainSkipped);
            if (!chainSkipped && f.kind == "named-state" && (f.value == 2 || f.value == 6))
                setsBattleReady = true;
        }
        if (setsBattleReady) {
            chainForm->addRow(mutedNote(
                "Note: Sets this location's icon or marker to battle-ready even if it was already cleared."));
        }
        form->addRow(group);
    }
    for (int i = 0; i < a.fields.size(); ++i)
        if (!coveredFields.contains(i)) addField(form, a.fields[i]);
}

QVector<QPushButton *> EventRuleInspector::worldEntryButtons(const StoryAction &a) {
    QVector<QPushButton *> buttons;
    if (!host_.openWorldEntryRules) return buttons;
    QVector<int> locs;
    auto addLoc = [&](int id) {
        if (id >= 1 && id <= 40 && !locs.contains(id)) locs << id;
    };
    for (const auto &c : a.worldChains)
        for (int id : c.locationIds) addLoc(id);
    for (const auto &f : a.fields)
        if (f.kind == "world-location") addLoc(f.value);
    const int limit = qMin(4, int(locs.size()));
    for (int i = 0; i < limit; ++i) {
        const int node = locs[i];
        const QString name = project_->campaignMap() ? project_->campaignMap()->displayName(node)
                                                     : QString("Location %1").arg(node);
        auto *btn = new QPushButton(QString("Open %1 entry rules →").arg(name));
        btn->setObjectName(QString("storyOpenWorldEntry_%1").arg(node));
        connect(btn, &QPushButton::clicked, this, [this, node] { host_.openWorldEntryRules(node); });
        buttons << btn;
    }
    return buttons;
}

QVector<QPushButton *> EventRuleInspector::gateControls(const StoryAction &a, int group) {
    QVector<QPushButton *> controlButtons;
    const auto info = retailGateForAction(a);
    if (info.pc < 0)
        return controlButtons;
    const int pc = info.pc;
    const bool reversed = info.reversed;
    const auto gate = project_->sceneEvents()
                          ->flagEdits()[QString::number(selection_.row)]
                          .toObject()["gates"]
                          .toObject()[QString::number(pc)]
                          .toObject();
    auto translate = [reversed](QJsonObject value) {
        if (reversed)
            for (const QString key : {"yes", "no"}) {
                if (value[key] == "yes")
                    value[key] = "no";
                else if (value[key] == "no")
                    value[key] = "yes";
            }
        return value;
    };
    if (!gate.isEmpty()) {
        if (gate["mode"] == "if") {
            auto *edit = new QPushButton("Combine / replace condition…");
            edit->setObjectName("storyEditRetailCondition");
            edit->setToolTip(
                "Combine with AND/OR conditions, check Chaos Frame or party members, or pick another condition type.");
            controlButtons << edit;
            connect(edit, &QPushButton::clicked, this, [this, pc, gate, group, translate] {
                try {
                    auto next = *project_->sceneEvents();
                    QJsonObject flags;
                    auto result = editRetailCondition(project_, selection_.row, group,
                                                      translate(gate), this, &flags);
                    if (!result) return;
                    next.apply(flags, *project_->scenePrograms());
                    next.setRetailGate(selection_.row, pc, translate(*result),
                                       *project_->scenePrograms());
                    edits_.commit(next);
                } catch (const std::exception &e) {
                    edits_.error(QString::fromUtf8(e.what()));
                }
            });
        }
        auto *restore = new QPushButton("Restore original IF");
        restore->setObjectName("storyRestoreRetailCondition");
        controlButtons << restore;
        connect(restore, &QPushButton::clicked, this, [this, pc] {
            try {
                auto next = *project_->sceneEvents();
                next.setRetailGate(selection_.row, pc, {}, *project_->scenePrograms());
                edits_.commit(next);
            } catch (const std::exception &e) {
                edits_.error(QString::fromUtf8(e.what()));
            }
        });
    } else {
        auto *addCond = new QPushButton("Combine / replace condition…");
        addCond->setObjectName("storyAddRetailCondition");
        addCond->setToolTip(
            "Combine with AND/OR conditions, check Chaos Frame or party members, or pick another condition type.");
        controlButtons << addCond;
        connect(addCond, &QPushButton::clicked, this, [this, pc, group, translate] {
            try {
                auto next = *project_->sceneEvents();
                QJsonObject flags;
                auto result =
                    editRetailCondition(project_, selection_.row, group, {}, this, &flags);
                if (!result) return;
                next.apply(flags, *project_->scenePrograms());
                next.setRetailGate(selection_.row, pc, translate(*result),
                                   *project_->scenePrograms());
                edits_.commit(next);
            } catch (const std::exception &e) {
                edits_.error(QString::fromUtf8(e.what()));
            }
        });
    }
    return controlButtons;
}

void EventRuleInspector::change(StoryField field, int value) {
    if (chartDraft_) {
        try {
            EventFlow::set(*chartDraft_, *project_->scenePrograms(), selection_.row, field, value);
        } catch (const std::exception &e) {
            QMessageBox::warning(QApplication::activeModalWidget(), "Edit event step",
                                 QString::fromUtf8(e.what()));
        }
        return;
    }
    const int row = selection_.row;
    QTimer::singleShot(0, this, [this, row, field, value] {
        try {
            auto next = *project_->sceneEvents();
            EventFlow::set(next, *project_->scenePrograms(), row, field, value);
            edits_.commit(next);
        } catch (const std::exception &e) {
            edits_.error(QString::fromUtf8(e.what()));
        }
    });
}

void EventRuleInspector::editChartStep(int row, int offset, QWidget *owner) {
    const auto native = EventFlow::read(project_->rom(), *project_->sceneEvents(), *project_->scenePrograms(),
                                        row, project_->runtimeRom().isVanillaRetail(), false,
                                        &*project_->campaignMap(), &*project_->dialogues());
    QDialog dialog(owner);
    dialog.setWindowTitle("Edit event step");
    dialog.setMinimumWidth(560);
    auto layout = new QFormLayout(&dialog);
    bool found = false;
    for (const auto &event : native) {
        if (event.triggerInstructions.contains(offset)) {
            layout->addRow(label(event.trigger));
            for (const auto &f : event.triggerFields)
                addField(layout, f);
            found = true;
            break;
        }
        for (const auto &step : event.requirements + event.actions) {
            if (!step.instructions.contains(offset)) continue;
            if (!step.condition.operation.isEmpty())
                addCondition(layout, step.condition);
            else
                layout->addRow(label(step.title));
            for (const auto &field : step.fields)
                addField(layout, field);
            if (!step.detail.isEmpty()) layout->addRow(label(step.detail));
            found = true;
            break;
        }
        if (found) break;
    }
    if (!found) return;
    auto draft = *project_->sceneEvents();
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    const QScopedValueRollback<SceneEvents *> guard(chartDraft_, &draft);
    if (dialog.exec() == QDialog::Accepted && draft.json() != project_->sceneEvents()->json()) {
        edits_.commit(draft);
    }
}
} // namespace lordly
