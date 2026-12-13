#include "app/event_rule_inspector.h"
#include "app/event_flag_links.h"
#include "app/event_flow_editor.h"
#include "app/event_rule_edit_service.h"
#include "app/event_tree_dialog.h"
#include "app/scenario_flowchart_model.h"
#include "engine/event_authoring.h"
#include "engine/event_tree.h"
#include "engine/retail_event_gate.h"
#include <QApplication>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSet>
#include <QSpinBox>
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
void EventRuleInspector::addField(QFormLayout *form, StoryField field) {
    if (field.kind == "scenario-site" || field.kind == "scenario-squad") {
        field.choices = eventTargets(project_, selection_.row, field.kind == "scenario-site" ? 2 : 3);
        field.choices.remove(-1);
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
        // Normal editing addresses complete semantic steps. The current native
        // target is retained even when it enters the middle of a grouped step.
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
        form->addRow(field.label, spin);
        connect(spin, &QSpinBox::valueChanged, this, [this, field](int value) { change(field, value); });
    } else {
        auto combo = new QComboBox;
        combo->setObjectName(object);
        combo->setEditable(true);
        combo->setInsertPolicy(QComboBox::NoInsert);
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
        form->addRow(field.label, combo);
        connect(combo, &QComboBox::activated, this,
                [this, field, combo](int index) { change(field, combo->itemData(index).toInt()); });
    }
}
void EventRuleInspector::addCondition(QFormLayout *form, const StoryCondition &condition) {
    if (condition.operation == "all" || condition.operation == "any" || condition.operation == "not") {
        const auto title = condition.operation == "all"   ? "ALL OF (AND)"
                           : condition.operation == "any" ? "ANY OF (OR)"
                                                          : "NOT";
        auto group = new QGroupBox(title);
        auto nested = new QFormLayout(group);
        group->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        for (const auto &child : condition.children) {
            if (child.operation == condition.operation && condition.operation != "not")
                for (const auto &part : child.children)
                    addCondition(nested, part);
            else
                addCondition(nested, child);
        }
        form->addRow(group);
    } else {
        form->addRow(label(condition.title));
        for (const auto &field : condition.fields) {
            addField(form, field);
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
        old->hide();
        old->deleteLater();
    }
    auto content = new QWidget;
    auto layout = new QVBoxLayout(content);
    layout->setSizeConstraint(QLayout::SetMinAndMaxSize);
    setWidget(content);
    if (!rule) {
        layout->addWidget(label("Select an event."));
        layout->addStretch();
        return;
    }
    const auto &event = events_.at(rule->summary.eventIndex);
    auto heading = label(event.simpleVisit ? event.trigger + " · " + event.title : event.title);
    auto font = heading->font();
    font.setBold(true);
    font.setPointSize(font.pointSize() + 2);
    heading->setFont(font);
    layout->addWidget(heading);
    if (event.group == 5) showMissionEnd(layout);
    if (event.authoredId.isEmpty() && showGatedRule(layout, event)) return;
    auto when = new QGroupBox("Trigger");
    auto triggerForm = new QFormLayout(when);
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
        triggerForm->addRow(label("Runs after shared Program 65 (Magnus or Deneb defeat reaction)."));
    if (!event.authoredId.isEmpty()) {
        if (!rule->summary.targetLabel.isEmpty()) triggerForm->addRow(label(rule->summary.targetLabel));
        layout->addWidget(when);
        showAuthored(layout, event, *rule);
        return;
    }
    if (EventRuleEditService::canChangeTrigger(selection_.row, event)) {
        auto change = new QPushButton("Change WHEN…");
        change->setObjectName("storyChangeWhen");
        triggerForm->addRow(change);
        connect(change, &QPushButton::clicked, this,
                [this, event] { edits_.editWhen(selection_.row, event); });
    }
    for (const auto &f : event.triggerFields)
        addField(triggerForm, f);
    when->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    layout->addWidget(when);
    showRetail(layout, event);
}

void EventRuleInspector::showMissionEnd(QVBoxLayout *layout) {
    auto common = new QGroupBox("Standard scenario closing logic · game-run");
    auto box = new QVBoxLayout(common);
    auto outline = new QTreeWidget;
    outline->setObjectName("storyMissionEndTree");
    outline->setHeaderHidden(true);
    outline->setWordWrap(true);
    outline->setTextElideMode(Qt::ElideNone);
    outline->setIndentation(16);
    outline->setMinimumHeight(320);
    outline->setMaximumHeight(420);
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
    connect(outline, &QTreeWidget::currentItemChanged, common, [detail, graph](QTreeWidgetItem *item) {
        if (!item || !item->data(0, Qt::UserRole).isValid()) {
            detail->clear();
            return;
        }
        const int at = item->data(0, Qt::UserRole).toInt();
        detail->setText(graph.steps[at].detail);
    });
    connect(outline, &QTreeWidget::itemDoubleClicked, common, [outline, first](QTreeWidgetItem *item) {
        if (!item || !item->data(0, Qt::UserRole + 1).toBool()) return;
        auto destination = first.value(item->data(0, Qt::UserRole).toInt());
        if (!destination) return;
        for (auto parent = destination->parent(); parent; parent = parent->parent())
            parent->setExpanded(true);
        outline->setCurrentItem(destination);
        outline->scrollToItem(destination);
    });
    common->setCheckable(true);
    common->setChecked(false);
    outline->hide();
    detail->hide();
    connect(common, &QGroupBox::toggled, outline, &QWidget::setVisible);
    connect(common, &QGroupBox::toggled, detail, &QWidget::setVisible);
    layout->addWidget(common);
}

bool EventRuleInspector::showGatedRule(QVBoxLayout *layout, const StoryEvent &event) {
    const auto gates =
        project_->sceneEvents()->flagEdits()[QString::number(selection_.row)].toObject()["gates"].toObject();
    bool gated = false;
    for (auto gate = gates.begin(); gate != gates.end(); ++gate) {
        const int pc = gate.key().toInt();
        gated |= event.triggerInstructions.contains(pc);
        for (const auto &action : event.requirements + event.actions)
            gated |= action.instructions.contains(pc);
    }
    if (gated) {
        // Both views use the same edited graph, including bypassed native guards.
        const auto charts = scenarioChart(*project_, {{"Mission", {selection_.row, event.entry, {}}}});
        const auto graph = std::find_if(charts.cbegin(), charts.cend(),
                                        [&](const auto &g) { return g.address.offset == event.entry; });
        if (graph != charts.cend()) {
            addRetailRuleControls(layout, event);
            layout->addWidget(label("WHEN · " + graph->trigger));
            auto outline = new QTreeWidget;
            outline->setHeaderHidden(true);
            outline->setObjectName("storyCompactTree");
            outline->setWordWrap(true);
            layout->addWidget(outline);
            QSet<int> visited;
            QTreeWidgetItem *focused = nullptr;
            std::function<void(int, QTreeWidgetItem *)> show = [&](int step, QTreeWidgetItem *parent) {
                if (step < 0 || step >= graph->steps.size()) return;
                const auto &s = graph->steps[step];
                auto item = new QTreeWidgetItem(parent, {(visited.contains(step) ? "Continue → "
                                                          : s.decision           ? "IF "
                                                                                 : "") +
                                                         s.title});
                item->setData(0, Qt::UserRole, step);
                if (visited.contains(step)) return;
                visited.insert(step);
                if (!focused && (s.address.offset == selection_.instruction ||
                                 s.instructions.contains(selection_.instruction)))
                    focused = item;
                for (const auto &edge : graph->edges)
                    if (edge.from == step) {
                        auto branch = edge.label.isEmpty()
                                          ? parent
                                          : new QTreeWidgetItem(item, {edge.label == "Yes"  ? "THEN"
                                                                       : edge.label == "No" ? "ELSE"
                                                                                            : edge.label});
                        show(edge.to, branch);
                    }
            };
            if (!graph->steps.isEmpty()) show(0, outline->invisibleRootItem());
            outline->expandAll();
            outline->setMinimumHeight(200);
            auto details = new QWidget;
            auto form = new QFormLayout(details);
            layout->addWidget(details);
            const auto native =
                EventFlow::read(project_->rom(), *project_->sceneEvents(), *project_->scenePrograms(),
                                selection_.row, project_->runtimeRom().isVanillaRetail(), false,
                                &*project_->campaignMap(), &*project_->dialogues());
            auto inspect = [this, form, graph = *graph, native, group = event.group](QTreeWidgetItem *item) {
                while (form->rowCount())
                    form->removeRow(0);
                if (!item || !item->data(0, Qt::UserRole).isValid()) return;
                const auto &step = graph.steps[item->data(0, Qt::UserRole).toInt()];
                const auto address = step.address;
                if (address.gateControl) {
                    const auto old = project_->sceneEvents()
                                         ->flagEdits()[QString::number(selection_.row)]
                                         .toObject()["gates"]
                                         .toObject()[QString::number(address.gate)]
                                         .toObject();
                    auto edit =
                        new QPushButton(old["mode"] == "keep" ? "Restore condition" : "Edit condition…");
                    form->addRow(edit);
                    connect(edit, &QPushButton::clicked, this, [this, address, old, group] {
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
                            if (old["mode"] == "if") {
                                auto result = editRetailCondition(project_, selection_.row, group,
                                                                  translate(old), this, &flags);
                                if (!result) return;
                                gate = translate(*result);
                                next.apply(flags, *project_->scenePrograms());
                            }
                            next.setRetailGate(selection_.row, address.gate, gate,
                                               *project_->scenePrograms());
                            edits_.commit(next);
                        } catch (const std::exception &e) {
                            edits_.error(QString::fromUtf8(e.what()));
                        }
                    });
                } else
                    for (const auto &e : native) {
                        if (e.triggerInstructions.contains(address.offset)) {
                            for (const auto &f : e.triggerFields)
                                addField(form, f);
                            break;
                        }
                        bool found = false;
                        for (const auto &a : e.requirements + e.actions)
                            if (a.instructions.contains(address.offset)) {
                                if (!a.condition.operation.isEmpty()) addCondition(form, a.condition);
                                for (const auto &f : a.fields)
                                    addField(form, f);
                                if (a.scene >= 0 && host_.editCutscene) {
                                    auto edit = new QPushButton("Edit cutscene…");
                                    form->addRow(edit);
                                    connect(edit, &QPushButton::clicked, this,
                                            [this, id = a.scene, at = a.requestOffset] {
                                                host_.editCutscene(id, selection_.row, at);
                                            });
                                }
                                found = true;
                                break;
                            }
                        if (found) break;
                    }
                for (const auto &flag : step.flags)
                    form->addRow(eventFlagLinks(project_, selection_.row, flag.id, [this](int row, int at) {
                        if (host_.openEventInstruction) host_.openEventInstruction(row, at);
                    }));
            };
            outline->setCurrentItem(focused ? focused : outline->topLevelItem(0));
            inspect(outline->currentItem());
            connect(outline, &QTreeWidget::currentItemChanged, details,
                    [this, inspect, steps = graph->steps](QTreeWidgetItem *item) {
                        if (item && item->data(0, Qt::UserRole).isValid()) {
                            const auto address = steps[item->data(0, Qt::UserRole).toInt()].address;
                            if (address.offset >= 0) {
                                selection_.instruction = address.offset;
                                focusStep(address.offset, {});
                            }
                        }
                        inspect(item);
                    });
            layout->addStretch();
            return true;
        }
    }
    return false;
}

void EventRuleInspector::showAuthored(QVBoxLayout *layout, const StoryEvent &event,
                                      const EventRulePresentation &rule) {
    const auto tree = rule.tree;
    auto controls = new QHBoxLayout;
    auto edit = new QPushButton("Edit rule…"), copy = new QPushButton("Duplicate rule…"),
         remove = new QPushButton("Delete rule");
    controls->addWidget(edit);
    controls->addWidget(copy);
    controls->addWidget(remove);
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
    auto preview = new QTreeWidget;
    preview->setObjectName("storyAuthoredTree");
    preview->setColumnCount(2);
    preview->setHeaderHidden(true);
    preview->setWordWrap(true);
    layout->addWidget(preview);
    preview->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    preview->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    QMap<QVector<int>, QTreeWidgetItem *> items;
    items.insert({}, preview->invisibleRootItem());
    for (const auto &node : rule.outline) {
        auto parent = node.path;
        parent.removeLast();
        auto item = new QTreeWidgetItem(items.value(parent),
                                        {node.reachable ? node.label : "Unreachable · " + node.label});
        items.insert(node.path, item);
        item->setData(0, Qt::UserRole, QVariant::fromValue(node.path));
        item->setData(0, Qt::UserRole + 1, rule.stepOffsets.value(node.path, event.entry));
        if (node.flag >= 0)
            preview->setItemWidget(
                item, 1, eventFlagLinks(project_, selection_.row, node.flag, [this](int row, int at) {
                    if (host_.openEventInstruction) host_.openEventInstruction(row, at);
                }));
        if (node.scene >= 0 && (host_.editCutscene || host_.editCutsceneWithRule)) {
            auto open = new QPushButton("Edit cutscene…");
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
    if (!selection_.nodePath.isEmpty()) preview->setCurrentItem(items.value(selection_.nodePath));
    if (rule.fallsThrough)
        layout->addWidget(label("When the steps finish, try the next rule for this trigger."));
    connect(preview, &QTreeWidget::currentItemChanged, preview, [this](QTreeWidgetItem *item) {
        if (!item) return;
        selection_.nodePath = item->data(0, Qt::UserRole).value<QVector<int>>();
        selection_.instruction = item->data(0, Qt::UserRole + 1).toInt();
        focusStep(selection_.instruction, selection_.nodePath);
    });
    connect(preview, &QTreeWidget::itemDoubleClicked, preview,
            [this, id = event.authoredId](QTreeWidgetItem *item) {
                host_.editTree(id, item->data(0, Qt::UserRole).value<QVector<int>>());
            });
    layout->addStretch();
}
void EventRuleInspector::showRetail(QVBoxLayout *layout, const StoryEvent &event) {
    addRetailRuleControls(layout, event);
    if (event.simpleVisit) layout->addWidget(label("After the cutscene, return to gameplay."));
    auto outline = new QTreeWidget;
    outline->setObjectName("storyCompactTree");
    outline->setHeaderHidden(true);
    outline->setWordWrap(true);
    outline->setTextElideMode(Qt::ElideNone);
    outline->setIndentation(16);
    layout->addWidget(outline);
    auto details = new QWidget;
    auto detailLayout = new QVBoxLayout(details);
    detailLayout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(details);
    struct Step {
        StoryAction action;
        StoryCondition predicate;
        int offset;
        bool reference = false;
    };
    QVector<Step> steps;
    QTreeWidgetItem *selected = nullptr;
    auto add = [&](QTreeWidgetItem *parent, QString text, Step step) {
        auto item = new QTreeWidgetItem(parent, {text});
        item->setData(0, Qt::UserRole, steps.size());
        if (!selected || step.action.instructions.contains(selection_.instruction)) selected = item;
        steps << std::move(step);
        return item;
    };
    auto root = outline->invisibleRootItem();
    auto bodyRoot = root;
    for (const auto &a : event.requirements) {
        auto predicate =
            add(bodyRoot, "IF  " + storyConditionText(a.condition), {a, a.condition, a.instructions.first()});
        bodyRoot = new QTreeWidgetItem(predicate, {"THEN"});
        bodyRoot->setFlags(bodyRoot->flags() & ~Qt::ItemIsSelectable);
        auto skip = new QTreeWidgetItem(predicate, {"ELSE  Skip this event"});
        skip->setFlags(skip->flags() & ~Qt::ItemIsSelectable);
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
    std::function<void(QTreeWidgetItem *, const QVector<StoryTreeNode> &)> render;
    render = [&](QTreeWidgetItem *parent, const QVector<StoryTreeNode> &nodes) {
        for (const auto &n : nodes) {
            if (n.kind == StoryTreeNode::Reference) {
                add(parent, n.referenceLabel + " → " + destination(n.offset), {{}, {}, n.offset, true});
                continue;
            }
            const auto &a = event.actions[n.action];
            const bool decision = n.kind == StoryTreeNode::Decision;
            auto condition = decision ? n.condition : a.condition;
            auto item = add(parent,
                            (decision || a.kind == "requirement" ? "IF  " : "") +
                                (condition.operation.isEmpty() ? a.title : storyConditionText(condition)),
                            {a, condition, n.offset});
            if (decision) {
                for (auto branch :
                     {qMakePair(QString("THEN"), &n.thenBranch), qMakePair(QString("ELSE"), &n.elseBranch)}) {
                    if (branch.second->isEmpty()) continue;
                    auto group = new QTreeWidgetItem(item, {branch.first});
                    group->setFlags(group->flags() & ~Qt::ItemIsSelectable);
                    render(group, *branch.second);
                }
            }
        }
    };
    render(bodyRoot, tree.nodes);
    outline->expandAll();
    outline->setVisible(!steps.isEmpty());
    outline->setFixedHeight(
        qBound(65, static_cast<int>(steps.size() + 2 * event.requirements.size()) * 27 + 12, 300));
    auto inspect = [this, steps, detailLayout, details, group = event.group,
                    authoredId = event.authoredId](QTreeWidgetItem *item) {
        while (auto cell = detailLayout->takeAt(0)) {
            if (auto w = cell->widget()) {
                w->hide();
                w->deleteLater();
            }
            delete cell;
        }
        if (!item || !item->data(0, Qt::UserRole).isValid()) return;
        const auto &step = steps[item->data(0, Qt::UserRole).toInt()];
        const auto &a = step.action;
        auto box = new QWidget(details);
        box->setObjectName(QString("storyAction_%1").arg(step.offset));
        detailLayout->addWidget(box);
        auto form = new QFormLayout(box);
        form->setContentsMargins(0, 2, 0, 2);
        if (step.reference) {
            auto open = new QPushButton("Open linked step");
            form->addRow(open);
            connect(open, &QPushButton::clicked, this, [this, at = step.offset] { host_.selectOffset(at); });
            return;
        }
        if (!step.predicate.operation.isEmpty()) addCondition(form, step.predicate);
        for (const auto &f : a.fields) {
            addField(form, f);
            if (f.kind == "flag" || f.label == "Flag")
                form->addRow(eventFlagLinks(project_, selection_.row, f.value, [this](int row, int at) {
                    if (host_.openEventInstruction)
                        host_.openEventInstruction(row, at);
                    else if (row == selection_.row)
                        host_.selectOffset(at);
                }));
        }
        if (!a.detail.isEmpty()) form->addRow(label(a.detail));
        auto controlButtons = gateControls(a, group);
        if (a.answerScene >= 0 && hasDecisions_) {
            auto decide = new QPushButton("Swap / inspect answers…");
            decide->setObjectName("storyInspectDecision");
            controlButtons << decide;
            connect(decide, &QPushButton::clicked, this, [this] { showDecisions(); });
        }
        if (a.kind == "program" && !a.fields.isEmpty() && host_.openEventProgram) {
            auto open = new QPushButton("Open related events");
            open->setObjectName(QString("storyOpenProgram_%1").arg(a.fields.first().offset));
            controlButtons << open;
            connect(open, &QPushButton::clicked, this,
                    [this, row = a.fields.first().value] { host_.openEventProgram(row); });
        }
        if (a.scene >= 0 && (host_.editCutscene || host_.editCutsceneWithRule)) {
            auto open = new QPushButton("Edit cutscene…");
            open->setObjectName("storyEditCutscene");
            controlButtons << open;
            connect(open, &QPushButton::clicked, this,
                    [this, id = a.scene, at = a.requestOffset, authoredId] {
                        if (host_.editCutsceneWithRule)
                            host_.editCutsceneWithRule(id, selection_.row, at, authoredId);
                        else if (host_.editCutscene)
                            host_.editCutscene(id, selection_.row, at);
                    });
        }
        if (a.target >= 0 && step.predicate.operation.isEmpty()) {
            auto link = [&](QString prefix, int at) {
                auto open = new QPushButton(prefix + destination(at));
                controlButtons << open;
                connect(open, &QPushButton::clicked, this, [this, at] { host_.selectOffset(at); });
            };
            link(a.otherwise >= 0 ? "Yes → " : "Go to → ", a.target);
            if (a.otherwise >= 0) link("No → ", a.otherwise);
        }
        if (a.advanced || !a.detail.isEmpty()) {
            auto raw = new QPushButton("Raw instructions…");
            controlButtons << raw;
            connect(raw, &QPushButton::clicked, this, [this, at = step.offset] {
                if (host_.rawInstructions) host_.rawInstructions(at);
            });
        }
        if (!controlButtons.isEmpty()) {
            auto controlsGrid = new QGridLayout;
            controlsGrid->setContentsMargins(0, 0, 0, 0);
            controlsGrid->setHorizontalSpacing(6);
            controlsGrid->setVerticalSpacing(4);
            for (int bi = 0; bi < controlButtons.size(); ++bi)
                controlsGrid->addWidget(controlButtons[bi], bi / 2, bi % 2);
            form->addRow(controlsGrid);
        }
    };
    outline->setCurrentItem(selected);
    if (selected) outline->scrollToItem(selected);
    inspect(selected);
    connect(outline, &QTreeWidget::currentItemChanged, details,
            [this, inspect, steps](QTreeWidgetItem *item) {
                if (item && item->data(0, Qt::UserRole).isValid()) {
                    const auto &step = steps[item->data(0, Qt::UserRole).toInt()];
                    if (!step.reference) {
                        selection_.instruction = step.offset;
                        focusStep(step.offset, {});
                    }
                }
                inspect(item);
            });
    connect(outline, &QTreeWidget::itemActivated, details, [this, steps](QTreeWidgetItem *item) {
        if (!item->data(0, Qt::UserRole).isValid()) return;
        const auto &s = steps[item->data(0, Qt::UserRole).toInt()];
        if (s.reference) host_.selectOffset(s.offset);
    });
    if (selection_.instruction >= 0 && selection_.instruction != event.entry) {
        auto back = new QPushButton("Back to event start");
        layout->addWidget(back);
        connect(back, &QPushButton::clicked, this, [this] { host_.selectOffset(selection_.entryOffset); });
    }
    if (!tree.otherEntries.isEmpty()) {
        auto other = new QHBoxLayout;
        auto choices = new QComboBox;
        choices->setObjectName("storyOtherPaths");
        choices->setMinimumContentsLength(16);
        choices->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        for (int at : tree.otherEntries)
            choices->addItem(destination(at), at);
        auto open = new QPushButton("Open path");
        other->addWidget(new QLabel("Other event paths"));
        other->addWidget(choices, 1);
        other->addWidget(open);
        connect(open, &QPushButton::clicked, this,
                [this, choices] { host_.selectOffset(choices->currentData().toInt()); });
        layout->addLayout(other);
    }
    auto raw = new QPushButton("View this event’s raw instructions");
    layout->addWidget(raw);
    connect(raw, &QPushButton::clicked, this, [this, at = event.entry] {
        if (host_.rawInstructions) host_.rawInstructions(at);
    });
    layout->addStretch();
}
QVector<QPushButton *> EventRuleInspector::gateControls(const StoryAction &a, int group) {
    QVector<QPushButton *> controlButtons;
    const auto retailBytes = selection_.row >= 4 && !EventAuthoring::newMissionSlot(selection_.row)
                                 ? SceneEvents::retailRow(project_->rom(), selection_.row)
                                 : QByteArray{};
    for (int pc : a.instructions) {
        const auto gate = project_->sceneEvents()
                              ->flagEdits()[QString::number(selection_.row)]
                              .toObject()["gates"]
                              .toObject()[QString::number(pc)]
                              .toObject();
        if (!gate.isEmpty()) {
            if (gate["mode"] == "if") {
                auto edit = new QPushButton("Edit condition…");
                edit->setObjectName("storyEditRetailCondition");
                controlButtons << edit;
                connect(edit, &QPushButton::clicked, this, [this, pc, gate, group] {
                    try {
                        auto next = *project_->sceneEvents();
                        QJsonObject flags;
                        auto result =
                            editRetailCondition(project_, selection_.row, group, gate, this, &flags);
                        if (!result) return;
                        next.apply(flags, *project_->scenePrograms());
                        next.setRetailGate(selection_.row, pc, *result, *project_->scenePrograms());
                        edits_.commit(next);
                    } catch (const std::exception &e) {
                        edits_.error(QString::fromUtf8(e.what()));
                    }
                });
            }
            auto restore = new QPushButton("Restore original condition");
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
        } else if (!retailBytes.isEmpty() && RetailEventGate::supports(retailBytes, selection_.row, pc)) {
            auto addCond = new QPushButton("Add / override condition…");
            addCond->setObjectName("storyAddRetailCondition");
            controlButtons << addCond;
            connect(addCond, &QPushButton::clicked, this, [this, pc, group] {
                try {
                    auto next = *project_->sceneEvents();
                    QJsonObject flags;
                    auto result = editRetailCondition(project_, selection_.row, group, {}, this, &flags);
                    if (!result) return;
                    next.apply(flags, *project_->scenePrograms());
                    next.setRetailGate(selection_.row, pc, *result, *project_->scenePrograms());
                    edits_.commit(next);
                } catch (const std::exception &e) {
                    edits_.error(QString::fromUtf8(e.what()));
                }
            });
            auto bypass = new QPushButton("Keep one branch…");
            bypass->setObjectName("storyBypassRetailCondition");
            controlButtons << bypass;
            connect(bypass, &QPushButton::clicked, this, [this, pc] {
                QMessageBox dialog(QMessageBox::Question, "Bypass condition",
                                   "Which branch should always run?", QMessageBox::Cancel, this);
                auto yes = dialog.addButton("Keep Yes", QMessageBox::ActionRole),
                     no = dialog.addButton("Keep No", QMessageBox::ActionRole);
                dialog.exec();
                if (dialog.clickedButton() != yes && dialog.clickedButton() != no) return;
                try {
                    auto next = *project_->sceneEvents();
                    next.setRetailGate(
                        selection_.row, pc,
                        {{"mode", "keep"}, {"outcome", dialog.clickedButton() == yes ? "yes" : "no"}},
                        *project_->scenePrograms());
                    edits_.commit(next);
                } catch (const std::exception &e) {
                    edits_.error(QString::fromUtf8(e.what()));
                }
            });
        }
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
void EventRuleInspector::addRetailRuleControls(QVBoxLayout *layout, const StoryEvent &event) {
    if (!EventRuleEditService::canChangeTrigger(selection_.row, event)) return;
    if (!EventAuthoring::newMissionSlot(selection_.row) && selection_.row >= 2 &&
        event.entry >= SceneEvents::retailRow(project_->rom(), selection_.row).size())
        return;
    if (event.disabled)
        layout->addWidget(label("This game rule is disabled and will be skipped during gameplay."));
    auto controlsGrid = new QGridLayout;
    controlsGrid->setContentsMargins(0, 0, 0, 0);
    controlsGrid->setHorizontalSpacing(6);
    controlsGrid->setVerticalSpacing(4);
    int colIdx = 0;
    auto addRuleBtn = [&](QPushButton *btn) {
        controlsGrid->addWidget(btn, colIdx / 2, colIdx % 2);
        ++colIdx;
    };
    if (selection_.row != 1) {
        auto replace = new QPushButton("Replace with custom rule…");
        replace->setObjectName("storyReplaceRetailRule");
        addRuleBtn(replace);
        connect(replace, &QPushButton::clicked, this,
                [this, event] { edits_.replaceRetailRule(selection_.row, event); });
    }
    auto toggle = new QPushButton(event.disabled ? "Enable rule" : "Disable rule");
    toggle->setObjectName("storyToggleRetailRule");
    addRuleBtn(toggle);
    connect(toggle, &QPushButton::clicked, this,
            [this, event] { edits_.toggleRetailRule(selection_.row, event); });
    if (selection_.row != 1) {
        const int target = event.triggerFields.isEmpty() ? -1 : event.triggerFields.first().value;
        auto gateBtn = new QPushButton("Gate rule with condition…");
        gateBtn->setObjectName("storyGateRetailRule");
        addRuleBtn(gateBtn);
        connect(gateBtn, &QPushButton::clicked, this, [this, event, target] {
            try {
                const auto retailBytes =
                    selection_.row >= 4 && !EventAuthoring::newMissionSlot(selection_.row)
                        ? SceneEvents::retailRow(project_->rom(), selection_.row)
                        : QByteArray{};
                int gatePc = -1;
                for (const auto &req : event.requirements)
                    for (int pc : req.instructions)
                        if (!retailBytes.isEmpty() &&
                            RetailEventGate::supports(retailBytes, selection_.row, pc)) {
                            gatePc = pc;
                            break;
                        }
                if (gatePc < 0) {
                    for (const auto &act : event.actions)
                        for (int pc : act.instructions)
                            if (!retailBytes.isEmpty() &&
                                RetailEventGate::supports(retailBytes, selection_.row, pc)) {
                                gatePc = pc;
                                break;
                            }
                }
                if (gatePc >= 0) {
                    auto next = *project_->sceneEvents();
                    QJsonObject flags;
                    const auto old = next.flagEdits()[QString::number(selection_.row)]
                                         .toObject()["gates"]
                                         .toObject()[QString::number(gatePc)]
                                         .toObject();
                    auto result =
                        editRetailCondition(project_, selection_.row, event.group, old, this, &flags);
                    if (!result) return;
                    next.apply(flags, *project_->scenePrograms());
                    next.setRetailGate(selection_.row, gatePc, *result, *project_->scenePrograms());
                    edits_.commit(next);
                    return;
                }
                QJsonObject guardNode{
                    {"type", "if"},
                    {"condition",
                     QJsonObject{
                         {"type", "not"},
                         {"condition",
                          QJsonObject{{"type", "flag"}, {"flag", 200}, {"value", 1}, {"comparison", 10}}}}},
                    {"then", QJsonArray{QJsonObject{{"type", "return"}}}},
                    {"else", QJsonArray{}}};
                host_.editTree({}, {}, -1,
                               {{"name", "Guard: " + event.title.left(90)},
                                {"group", event.group},
                                {"relativeTo", event.entry},
                                {"after", false},
                                {"target", target},
                                {"nodes", QJsonArray{guardNode}}});
            } catch (const std::exception &e) {
                edits_.error(QString::fromUtf8(e.what()));
            }
        });
        auto before = new QPushButton("Add rule before…");
        before->setObjectName("storyAddBeforeRule");
        addRuleBtn(before);
        connect(before, &QPushButton::clicked, this, [this, event, target] {
            host_.editTree(
                {}, {}, -1,
                {{"group", event.group}, {"relativeTo", event.entry}, {"after", false}, {"target", target}});
        });
        auto after = new QPushButton("Add rule after…");
        after->setObjectName("storyAddAfterRule");
        addRuleBtn(after);
        connect(after, &QPushButton::clicked, this, [this, event, target] {
            host_.editTree(
                {}, {}, -1,
                {{"group", event.group}, {"relativeTo", event.entry}, {"after", true}, {"target", target}});
        });
    }
    layout->addLayout(controlsGrid);
}
} // namespace lordly
