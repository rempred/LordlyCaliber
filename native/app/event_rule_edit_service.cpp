#include "app/event_rule_edit_service.h"
#include "app/event_tree_dialog.h"
#include "app/story_edit_command.h"
#include "engine/event_authoring.h"
#include "engine/event_lifter.h"
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
void EventRuleEditService::commit(const SceneEvents &events, const QString &label, const Project *candidate) {
    StoryEditCommand::commit(project_, undo_, events, label, candidate);
    changed_();
}
bool EventRuleEditService::canChangeTrigger(int row, const StoryEvent &event) {
    return EventAuthoring::supported(row) && row != 0 && row != 70 && event.group >= 0 && event.group <= 5 &&
           event.authoredId.isEmpty();
}
bool EventRuleEditService::canEditTrigger(int row, const StoryEvent &event) {
    return EventAuthoring::supported(row) && row != 0 && row != 70 && event.group >= 0 && event.group <= 5;
}
void EventRuleEditService::convertRetailRule(int row_, StoryEvent event) {
    if (!canChangeTrigger(row_, event)) return;
    try {
        const auto lifted = EventLifter::lift(project_->sceneEvents()->program(row_), row_, event.group,
                                              event.entry, event.title);
        if (!lifted.ok) {
            QMessageBox::information(
                owner_, "Convert to Editable Rule",
                QString(
                    "This retail rule uses specialized VM logic (%1). Opening Replacement Builder instead.")
                    .arg(lifted.reason));
            replaceRetailRule(row_, event);
            return;
        }
        auto next = *project_->sceneEvents();
        auto trigger = next.flagEdits()[QString::number(row_)]
                           .toObject()["triggers"]
                           .toObject()[QString::number(event.entry)]
                           .toObject();
        trigger["disabled"] = true;
        next.setTrigger(row_, event.entry, trigger, *project_->scenePrograms());
        auto trees = next.flagEdits()[QString::number(row_)].toObject()["trees"].toArray();
        QJsonObject tree = lifted.tree;
        QSet<QString> usedIds;
        for (const auto &v : trees)
            usedIds.insert(v.toObject()["id"].toString());
        QString id = tree["id"].toString();
        for (int suffix = 2; usedIds.contains(id); ++suffix)
            id = QString("%1-%2").arg(tree["id"].toString()).arg(suffix);
        tree["id"] = id;
        trees.append(tree);
        next.setTrees(row_, trees, *project_->scenePrograms());

        commit(next);
        selectAuthoredRule(id);
    } catch (const std::exception &e) {
        error(QString::fromUtf8(e.what()));
    }
}
void EventRuleEditService::moveCustomRule(int row_, const QVector<StoryEvent> &events_, StoryEvent event,
                                          int delta) {
    const QString id = event.authoredId;
    if (id.isEmpty() || delta == 0) return;
    try {
        QVector<StoryEvent> lane;
        for (const auto &e : events_)
            if (e.group == event.group && !e.disabled) lane << e;
        int idx = -1;
        for (int i = 0; i < lane.size(); ++i)
            if (lane[i].authoredId == id) {
                idx = i;
                break;
            }
        const int dst = idx + delta;
        if (idx < 0 || dst < 0 || dst >= lane.size()) return;
        const auto anchor = lane[dst];
        auto next = *project_->sceneEvents();
        auto trees = next.flagEdits()[QString::number(row_)].toObject()["trees"].toArray();
        for (int i = 0; i < trees.size(); ++i) {
            auto t = trees[i].toObject();
            if (t["id"].toString() != id) continue;
            t["relativeTo"] =
                anchor.authoredId.isEmpty() ? QJsonValue(anchor.entry) : QJsonValue(anchor.authoredId);
            t["after"] = (delta > 0);
            trees[i] = t;
            break;
        }
        next.setTrees(row_, trees, *project_->scenePrograms());

        commit(next);
        selectAuthoredRule(id);
    } catch (const std::exception &e) {
        error(QString::fromUtf8(e.what()));
    }
}
void EventRuleEditService::editTree(int row_, StoryEvent selected, QString id, QVector<int> path, int offset,
                                    QJsonObject draft) {
    try {
        const auto trees =
            project_->sceneEvents()->flagEdits()[QString::number(row_)].toObject()["trees"].toArray();
        for (const auto &v : trees)
            if (v.toObject()["id"] == id) draft = v.toObject();
        if (draft.isEmpty() && id.isEmpty()) {
            if (selected.ruleIndex >= 0) {
                draft["group"] = selected.group;
                draft["relativeTo"] = selected.authoredId.isEmpty() ? QJsonValue(selected.entry)
                                                                    : QJsonValue(selected.authoredId);
                draft["target"] =
                    selected.triggerFields.isEmpty() ? -1 : selected.triggerFields.first().value;
                for (const auto &v : trees)
                    if (v.toObject()["id"] == selected.authoredId) draft["target"] = v.toObject()["target"];
            }
        }
        QJsonObject flags;
        auto candidate = *project_;
        int scene = -1;
        const auto openSceneCallback = this->openScene;
        if (path.isEmpty() && !id.isEmpty() && selected.authoredId == id && offset > selected.entry)
            path = EventAuthoring::stepPath(draft, offset - selected.entry);
        if (auto result = editEventTree(&candidate, row_, draft, owner_, &flags, path, ChartTreeEdit::Edit,
                                        false, openSceneCallback ? &scene : nullptr)) {
            auto next = *candidate.sceneEvents();
            next.apply(flags, *candidate.scenePrograms());
            auto edited = trees;
            bool replaced = false;
            for (int n = 0; n < edited.size(); ++n) {
                if (!id.isEmpty() && edited[n].toObject()["id"] == id) {
                    edited[n] = *result;
                    replaced = true;
                    break;
                }
            }
            if (!replaced) edited.append(*result);
            next.setTrees(row_, edited, *candidate.scenePrograms());

            commit(next, "Edit story event", &candidate);
            selectAuthoredRule((*result)["id"].toString());
            if (scene >= 0 && openSceneCallback) openSceneCallback(scene, row_, (*result)["id"].toString());
        }
    } catch (const std::exception &e) {
        error(QString::fromUtf8(e.what()));
    }
}
void EventRuleEditService::editTreeStep(int row_, StoryEvent, QString id, QVector<int> path,
                                        ChartTreeEdit edit) {
    if (id.isEmpty()) return;
    try {
        const auto trees =
            project_->sceneEvents()->flagEdits()[QString::number(row_)].toObject()["trees"].toArray();
        QJsonObject draft;
        int index = -1;
        for (int n = 0; n < trees.size(); ++n) {
            if (trees[n].toObject()["id"] == id) {
                draft = trees[n].toObject();
                index = n;
                break;
            }
        }
        if (index < 0) return;
        QJsonObject flags;
        auto candidate = *project_;
        int scene = -1;
        const auto openSceneCallback = this->openScene;
        if (auto result = editEventTree(&candidate, row_, draft, owner_, &flags, path, edit, true,
                                        openSceneCallback ? &scene : nullptr)) {
            auto next = *candidate.sceneEvents();
            next.apply(flags, *candidate.scenePrograms());
            auto edited = trees;
            edited[index] = *result;
            next.setTrees(row_, edited, *candidate.scenePrograms());
            const QString label = edit == ChartTreeEdit::Remove       ? "Remove event step"
                                  : edit == ChartTreeEdit::AddAction  ? "Add event step"
                                  : edit == ChartTreeEdit::AddDecision ? "Add IF condition"
                                                                       : "Edit event step";
            commit(next, label, &candidate);
            const QVector<int> focusPath = edit == ChartTreeEdit::Remove ? QVector<int>{} : path;
            if (selectAuthoredRuleAt)
                selectAuthoredRuleAt((*result)["id"].toString(), focusPath);
            else if (selectAuthoredRule)
                selectAuthoredRule((*result)["id"].toString());
            if (scene >= 0 && openSceneCallback) openSceneCallback(scene, row_, (*result)["id"].toString());
        }
    } catch (const std::exception &e) {
        error(QString::fromUtf8(e.what()));
    }
}
void EventRuleEditService::toggleRetailRule(int row_, StoryEvent event) {
    if (!canChangeTrigger(row_, event)) return;
    const int entry = event.entry;
    try {
        auto events = *project_->sceneEvents();
        auto current = events.flagEdits()[QString::number(row_)]
                           .toObject()["triggers"]
                           .toObject()[QString::number(entry)]
                           .toObject();
        if (event.disabled)
            current.remove("disabled");
        else
            current["disabled"] = true;
        events.setTrigger(row_, entry, current, *project_->scenePrograms());

        commit(events);
        selectOffset(entry);
    } catch (const std::exception &e) {
        error(QString::fromUtf8(e.what()));
    }
}
void EventRuleEditService::replaceRetailRule(int row_, StoryEvent event) {
    if (!canChangeTrigger(row_, event) || row_ == 1) return;
    const int entry = event.entry;
    try {
        QString baseName = event.title;
        if (baseName.endsWith(" (edited)")) baseName.chop(9);
        if (baseName.trimmed().isEmpty()) baseName = "Replacement rule";
        QJsonArray initialNodes;
        if (event.simpleVisit && !event.actions.isEmpty() && event.actions.first().scene >= 0) {
            initialNodes.append(QJsonObject{{"type", "scene"}, {"scene", event.actions.first().scene}});
            initialNodes.append(QJsonObject{{"type", "return"}});
        } else if (event.requirements.isEmpty() &&
                   std::all_of(event.actions.cbegin(), event.actions.cend(),
                               [](const auto &a) { return a.target < 0 && a.otherwise < 0; })) {
            for (const auto &a : event.actions) {
                if (a.scene >= 0)
                    initialNodes.append(QJsonObject{{"type", "scene"}, {"scene", a.scene}});
                else if (a.title == "Return to gameplay")
                    initialNodes.append(QJsonObject{{"type", "return"}});
                else if (a.kind == "end")
                    initialNodes.append(QJsonObject{{"type", "continue"}});
            }
        }
        const int target = event.triggerFields.isEmpty() ? -1 : event.triggerFields.first().value;
        QJsonObject draft{{"name", baseName},          {"group", event.group}, {"target", target},
                          {"relativeTo", event.entry}, {"after", false},       {"nodes", initialNodes}};
        QJsonObject flags;
        auto candidate = *project_;
        if (auto result = editEventTree(&candidate, row_, draft, owner_, &flags)) {
            auto next = *candidate.sceneEvents();
            next.apply(flags, *candidate.scenePrograms());
            auto trigger = next.flagEdits()[QString::number(row_)]
                               .toObject()["triggers"]
                               .toObject()[QString::number(entry)]
                               .toObject();
            trigger["disabled"] = true;
            next.setTrigger(row_, entry, trigger, *candidate.scenePrograms());
            auto edited = next.flagEdits()[QString::number(row_)].toObject()["trees"].toArray();
            edited << *result;
            next.setTrees(row_, edited, *candidate.scenePrograms());

            commit(next, "Replace story rule", &candidate);
            selectAuthoredRule((*result)["id"].toString());
        }
    } catch (const std::exception &e) {
        error(QString::fromUtf8(e.what()));
    }
}
void EventRuleEditService::editWhen(int row_, StoryEvent event) {
    if (!canEditTrigger(row_, event)) return;
    if (!event.authoredId.isEmpty()) {
        try {
            auto events = *project_->sceneEvents();
            auto trees = events.flagEdits()[QString::number(row_)].toObject()["trees"].toArray();
            int idx = -1;
            for (int i = 0; i < trees.size(); ++i)
                if (trees[i].toObject()["id"].toString() == event.authoredId) {
                    idx = i;
                    break;
                }
            if (idx < 0) return;
            auto tree = trees[idx].toObject();
            const int oldGroup = tree["group"].toInt(event.group);
            QJsonObject current{{"group", oldGroup},
                                {"target", tree["target"].toInt(-1)},
                                {"guard", 0}};
            if (auto selected = editEventTrigger(project_, row_, current, owner_)) {
                const int nextGroup = (*selected)["group"].toInt(oldGroup);
                tree["group"] = nextGroup;
                tree["target"] = (*selected)["target"].toInt(-1);
                if (nextGroup != oldGroup) {
                    tree.remove("relativeTo");
                    tree.remove("after");
                }
                trees[idx] = tree;
                events.setTrees(row_, trees, *project_->scenePrograms());
                commit(events, "Change rule trigger");
                if (selectAuthoredRule) selectAuthoredRule(event.authoredId);
            }
        } catch (const std::exception &e) {
            error(QString::fromUtf8(e.what()));
        }
        return;
    }
    try {
        auto events = *project_->sceneEvents();
        const auto bytes = events.program(row_);
        auto current = events.flagEdits()[QString::number(row_)]
                           .toObject()["triggers"]
                           .toObject()[QString::number(event.entry)]
                           .toObject();
        const bool wasDisabled = current["disabled"].toBool();
        if (!current.contains("group")) {
            int guard = -1;
            const auto test = [&](int at) {
                return at >= 0 && at + 8 <= bytes.size() && u8(bytes, at) == 0x61 &&
                       (u8(bytes, at + 1) == 0xfd || u8(bytes, at + 1) == 0xf8) &&
                       u8(bytes, at + 2) == 0x6a && u16(bytes, at + 4) == 0xa601 &&
                       u16(bytes, at + 6) == 0x2f00;
            };
            if (test(event.entry))
                guard = event.entry;
            else if (!event.triggerInstructions.isEmpty() && test(event.triggerInstructions.first()))
                guard = event.triggerInstructions.first();
            current = {
                {"group", event.group}, {"guard", guard}, {"target", guard >= 0 ? u8(bytes, guard + 3) : -1}};
            if (wasDisabled) current["disabled"] = true;
        }
        if (auto selected = editEventTrigger(project_, row_, current, owner_)) {
            const int entry = event.entry;
            events.setTrigger(row_, entry, *selected, *project_->scenePrograms());
            commit(events);
            selectOffset(entry);
        }
    } catch (const std::exception &e) {
        error(QString::fromUtf8(e.what()));
    }
}
void EventRuleEditService::removeRule(int row, QString id) {
    try {
        auto events = *project_->sceneEvents();
        auto rules = events.flagEdits()[QString::number(row)].toObject()["trees"].toArray();
        for (int i = 0; i < rules.size(); ++i) {
            if (rules[i].toObject()["id"] != id) continue;
            rules.removeAt(i);
            events.setTrees(row, rules, *project_->scenePrograms());
            commit(events, "Delete story rule");
            return;
        }
    } catch (const std::exception &e) {
        error(QString::fromUtf8(e.what()));
    }
}

void EventRuleEditService::editFlags() {
    auto state = *project_->sceneEvents();
    QDialog dialog(owner_);
    dialog.setWindowTitle("Custom flags");
    dialog.resize(620, 450);
    auto layout = new QVBoxLayout(&dialog);
    auto list = new QListWidget;
    list->setObjectName("customFlagsList");
    layout->addWidget(list, 1);
    auto startsOn = new QCheckBox("Selected flag starts ON at New Game");
    startsOn->setObjectName("customFlagStartsOn");
    startsOn->setToolTip(
        "When checked, this custom flag begins ON on a New Game or fresh save instead of OFF.");
    startsOn->setEnabled(false);
    layout->addWidget(startsOn);
    auto buttons = new QHBoxLayout;
    layout->addLayout(buttons);
    auto create = new QPushButton("Create flag…"), rename = new QPushButton("Rename…"),
         remove = new QPushButton("Delete");
    create->setObjectName("customFlagCreate");
    rename->setObjectName("customFlagRename");
    remove->setObjectName("customFlagDelete");
    buttons->addWidget(create);
    buttons->addWidget(rename);
    buttons->addWidget(remove);
    auto message = new QLabel;
    message->setWordWrap(true);
    layout->addWidget(message);
    auto syncSelection = [&] {
        const auto *cur = list->currentItem();
        const bool has = cur != nullptr;
        rename->setEnabled(has);
        remove->setEnabled(has);
        const QSignalBlocker block(startsOn);
        startsOn->setEnabled(has);
        startsOn->setChecked(has && state.flagInitialValue(cur->data(Qt::UserRole).toInt()));
    };
    auto refresh = [&](int selected = -1) {
        list->clear();
        for (const auto &v : state.customFlags()) {
            const auto flag = v.toObject();
            if (flag["deleted"].toBool()) continue;
            const int id = flag["id"].toInt();
            const QString label =
                state.flagName(id) +
                (flag["initialValue"].toBool() ? QStringLiteral(" · Starts ON at New Game")
                                               : QString{});
            auto item = new QListWidgetItem(label, list);
            item->setData(Qt::UserRole, id);
            if (id == selected) list->setCurrentItem(item);
        }
        syncSelection();
    };
    refresh();
    QObject::connect(list, &QListWidget::currentRowChanged, &dialog, [&] { syncSelection(); });
    QObject::connect(startsOn, &QCheckBox::toggled, &dialog, [&](bool checked) {
        if (!list->currentItem()) return;
        const int id = list->currentItem()->data(Qt::UserRole).toInt();
        try {
            state.setFlagInitialValue(id, checked);
            message->clear();
            refresh(id);
        } catch (const std::exception &e) {
            message->setText(QString::fromUtf8(e.what()));
        }
    });
    auto editName = [&](bool existing) {
        try {
            const int id = existing ? list->currentItem()->data(Qt::UserRole).toInt() : -1;
            QString initial;
            for (const auto &v : state.customFlags())
                if (v.toObject()["id"].toInt() == id) initial = v.toObject()["name"].toString();
            bool ok = false;
            const auto name = QInputDialog::getText(&dialog, existing ? "Rename flag" : "Create flag", "Name",
                                                    QLineEdit::Normal, initial, &ok);
            if (!ok) return;
            int selected = id;
            if (existing)
                state.renameFlag(id, name);
            else
                selected = state.createFlag(name);
            message->clear();
            refresh(selected);
        } catch (const std::exception &e) {
            message->setText(QString::fromUtf8(e.what()));
        }
    };
    QObject::connect(create, &QPushButton::clicked, &dialog, [&] { editName(false); });
    QObject::connect(rename, &QPushButton::clicked, &dialog, [&] {
        if (list->currentItem()) editName(true);
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
        if (!list->currentItem()) return;
        try {
            state.removeFlag(list->currentItem()->data(Qt::UserRole).toInt(),
                             project_->scenePrograms() ? &*project_->scenePrograms() : nullptr);
            message->clear();
            refresh();
        } catch (const std::exception &e) {
            message->setText(QString::fromUtf8(e.what()));
        }
    });
    auto done = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(done);
    QObject::connect(done, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(done, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted && state.json() != project_->sceneEvents()->json()) {
        commit(state);
    }
}
} // namespace lordly
