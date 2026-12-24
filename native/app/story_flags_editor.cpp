#include "app/pending_edits.h"
#include "app/story_edit_command.h"
#include "app/story_flags_editor.h"
#include "app/content_refresh.h"
#include "app/event_flag_links.h"
#include "engine/event_flag_links.h"
#include "engine/event_script.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QShowEvent>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTableWidget>
#include <QUndoStack>
#include <QVBoxLayout>
namespace lordly {
namespace {
EditLocation locationFromItem(const QListWidgetItem *item) {
    if (!item)
        return {};
    return {item->data(Qt::UserRole).toString(), item->data(Qt::UserRole + 1).toInt(),
            item->data(Qt::UserRole + 2).toInt(), item->data(Qt::UserRole + 3).toString()};
}
} // namespace

StoryFlagsEditor::StoryFlagsEditor(Project *project, QUndoStack *undo,
                                   std::function<void()> changed,
                                   std::function<void(const EditLocation &)> navigate,
                                   QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)),
      navigate_(std::move(navigate)) {
    setObjectName("storyFlagsEditor");
    auto *outer = new QVBoxLayout(this);
    auto *intro = new QLabel(
        "Create and name persistent custom story flags (256–767), annotate retail flags (0–255), "
        "and jump directly to every Cutscene, Event Row, and World Branch that sets or checks them.");
    intro->setWordWrap(true);
    outer->addWidget(intro);

    auto *split = new QSplitter(Qt::Horizontal);
    split->setChildrenCollapsible(false);
    outer->addWidget(split, 1);

    auto *left = new QWidget;
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    auto *filterRow = new QHBoxLayout;
    filter_ = new QComboBox;
    filter_->setObjectName("storyFlagsFilter");
    filter_->addItem("All flags", 0);
    filter_->addItem("Custom flags (256+)", 1);
    filter_->addItem("Custom and annotated flags", 2);
    filter_->addItem("Persistent retail (0–255)", 3);
    filter_->addItem("Event-local retail (170–173, 200–254)", 4);
    filterRow->addWidget(filter_);
    search_ = new QLineEdit;
    search_->setObjectName("storyFlagsSearch");
    search_->setPlaceholderText("Search flag ID, name, or note…");
    search_->setClearButtonEnabled(true);
    filterRow->addWidget(search_, 1);
    leftLayout->addLayout(filterRow);

    table_ = new QTableWidget(0, 3);
    table_->setObjectName("storyFlagsTable");
    table_->setHorizontalHeaderLabels({"ID", "Name / Note", "Scope"});
    table_->verticalHeader()->hide();
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    table_->setColumnWidth(0, 56);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    leftLayout->addWidget(table_, 1);

    auto *leftButtons = new QHBoxLayout;
    createBtn_ = new QPushButton("+ Create Custom Flag…");
    createBtn_->setObjectName("storyFlagsCreate");
    deleteBtn_ = new QPushButton("Delete Custom Flag");
    deleteBtn_->setObjectName("storyFlagsDelete");
    deleteBtn_->setEnabled(false);
    leftButtons->addWidget(createBtn_);
    leftButtons->addWidget(deleteBtn_);
    leftButtons->addStretch();
    leftLayout->addLayout(leftButtons);
    split->addWidget(left);

    auto *right = new QWidget;
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(6, 0, 0, 0);
    titleLabel_ = new QLabel("Select a flag");
    titleLabel_->setObjectName("storyFlagsTitle");
    auto bold = titleLabel_->font();
    bold.setBold(true);
    bold.setPointSize(bold.pointSize() + 2);
    titleLabel_->setFont(bold);
    titleLabel_->setWordWrap(true);
    rightLayout->addWidget(titleLabel_);

    scopeLabel_ = new QLabel;
    scopeLabel_->setObjectName("storyFlagsScopeInfo");
    scopeLabel_->setWordWrap(true);
    rightLayout->addWidget(scopeLabel_);

    auto *nameBox = new QWidget;
    auto *nameLayout = new QHBoxLayout(nameBox);
    nameLayout->setContentsMargins(0, 2, 0, 2);
    nameFieldLabel_ = new QLabel("Name");
    nameEdit_ = new QLineEdit;
    nameEdit_->setObjectName("storyFlagsNameEdit");
    nameEdit_->setMaxLength(120);
    applyNameBtn_ = new QPushButton("Save name");
    applyNameBtn_->setObjectName("storyFlagsApplyName");
    nameLayout->addWidget(nameFieldLabel_);
    nameLayout->addWidget(nameEdit_, 1);
    nameLayout->addWidget(applyNameBtn_);
    rightLayout->addWidget(nameBox);

    startsOnCheck_ = new QCheckBox("Starts ON at New Game");
    startsOnCheck_->setObjectName("storyFlagsStartsOn");
    startsOnCheck_->setToolTip(
        "When checked, this custom flag begins ON on a New Game or fresh save instead of OFF.");
    startsOnCheck_->hide();
    rightLayout->addWidget(startsOnCheck_);

    auto *prodGroup = new QGroupBox("Where set ON / cleared / toggled (Cutscenes and Event Rows)");
    auto *prodLayout = new QVBoxLayout(prodGroup);
    producers_ = new QListWidget;
    producers_->setObjectName("storyFlagsProducers");
    producers_->setWordWrap(true);
    prodLayout->addWidget(producers_, 1);
    auto *prodBtnRow = new QHBoxLayout;
    openProducerBtn_ = new QPushButton("Open selected producer →");
    openProducerBtn_->setObjectName("storyFlagsOpenProducer");
    openProducerBtn_->setEnabled(false);
    prodBtnRow->addWidget(openProducerBtn_);
    prodBtnRow->addStretch();
    prodLayout->addLayout(prodBtnRow);
    rightLayout->addWidget(prodGroup, 1);

    auto *consGroup =
        new QGroupBox("Where checked (Cutscenes, Event Rows and World Map Story Branches)");
    auto *consLayout = new QVBoxLayout(consGroup);
    consumers_ = new QListWidget;
    consumers_->setObjectName("storyFlagsConsumers");
    consumers_->setWordWrap(true);
    consLayout->addWidget(consumers_, 1);
    auto *consBtnRow = new QHBoxLayout;
    openConsumerBtn_ = new QPushButton("Open selected consumer →");
    openConsumerBtn_->setObjectName("storyFlagsOpenConsumer");
    openConsumerBtn_->setEnabled(false);
    consBtnRow->addWidget(openConsumerBtn_);
    consBtnRow->addStretch();
    consLayout->addLayout(consBtnRow);
    rightLayout->addWidget(consGroup, 1);

    auto *actionRow = new QHBoxLayout;
    useInEventBtn_ = new QPushButton("+ Use Flag in Event Row / World Branch…");
    useInEventBtn_->setObjectName("storyFlagsUseInEvent");
    useInEventBtn_->setEnabled(false);
    actionRow->addWidget(useInEventBtn_);
    actionRow->addStretch();
    rightLayout->addLayout(actionRow);

    statusLabel_ = new QLabel;
    statusLabel_->setObjectName("storyFlagsStatus");
    statusLabel_->setWordWrap(true);
    rightLayout->addWidget(statusLabel_);

    split->addWidget(right);
    split->setSizes({420, 620});

    connect(filter_, &QComboBox::currentIndexChanged, this, &StoryFlagsEditor::applyFilter);
    connect(search_, &QLineEdit::textChanged, this, &StoryFlagsEditor::applyFilter);
    connect(table_, &QTableWidget::itemSelectionChanged, this, &StoryFlagsEditor::inspectSelected);
    connect(createBtn_, &QPushButton::clicked, this, &StoryFlagsEditor::createCustomFlag);
    connect(deleteBtn_, &QPushButton::clicked, this, &StoryFlagsEditor::deleteCustomFlag);
    connect(applyNameBtn_, &QPushButton::clicked, this, &StoryFlagsEditor::applyNameOrNote);
    connect(nameEdit_, &QLineEdit::returnPressed, this, &StoryFlagsEditor::applyNameOrNote);
    connect(startsOnCheck_, &QCheckBox::toggled, this, [this](bool checked) {
        if (refreshing_)
            return;
        const int id = selectedFlag();
        if (id < SceneEvents::firstCustomFlag)
            return;
        try {
            auto next = *project_->sceneEvents();
            if (next.flagInitialValue(id) == checked)
                return;
            next.setFlagInitialValue(id, checked);
            commitEvents(next, checked ? "Set custom story flag to start ON"
                                       : "Set custom story flag to start OFF");
            statusLabel_->setText(
                QString("%1 will start %2 at New Game.").arg(next.flagName(id), checked ? "ON" : "OFF"));
            reloadCatalog(id);
        } catch (const std::exception &e) {
            QMessageBox::warning(this, "Story flag", QString::fromUtf8(e.what()));
        }
    });
    connect(producers_, &QListWidget::currentRowChanged, this, [this](int r) {
        openProducerBtn_->setEnabled(r >= 0 && !locationFromItem(producers_->item(r)).editor.isEmpty());
    });
    connect(consumers_, &QListWidget::currentRowChanged, this, [this](int r) {
        openConsumerBtn_->setEnabled(r >= 0 && !locationFromItem(consumers_->item(r)).editor.isEmpty());
    });
    auto jumpFromList = [this](QListWidget *list) {
        const auto loc = locationFromItem(list->currentItem());
        if (!loc.editor.isEmpty() && navigate_)
            navigate_(loc);
    };
    connect(openProducerBtn_, &QPushButton::clicked, this,
            [this, jumpFromList] { jumpFromList(producers_); });
    connect(producers_, &QListWidget::itemDoubleClicked, this,
            [jumpFromList, this](QListWidgetItem *) { jumpFromList(producers_); });
    connect(openConsumerBtn_, &QPushButton::clicked, this,
            [this, jumpFromList] { jumpFromList(consumers_); });
    connect(consumers_, &QListWidget::itemDoubleClicked, this,
            [jumpFromList, this](QListWidgetItem *) { jumpFromList(consumers_); });
    connect(useInEventBtn_, &QPushButton::clicked, this, [this] {
        const int fid = selectedFlag();
        if (fid < 0)
            return;
        promptUseFlagInEventRow(project_, undo_, fid, this, navigate_, changed_);
    });

    pending_ = new PendingEdits(this);
    connect(nameEdit_, &QLineEdit::textChanged, this, [this](const QString &text) {
        const int id = selectedFlag();
        if (id < 0 || refreshing_)
            return;
        if (text == savedName(id))
            drafts_.remove(id);
        else
            drafts_[id] = text;
        pending_->notify();
    });
    pending_->entries = [this] {
        QVector<EditStatusEntry> entries;
        for (int id : drafts_.keys())
            entries.append({QString("Story flag %1").arg(id), {"story-flag", id},
                            EditStatusKind::Pending,
                            id >= SceneEvents::firstCustomFlag ? "Flag name" : "Project note",
                            "Save or discard the edited text.", nameEdit_});
        return entries;
    };
    pending_->validate = [this] {
        draftCandidate();
        return QString{};
    };
    pending_->apply = [this] {
        commitEvents(draftCandidate(), "Apply story flag names and notes");
        drafts_.clear();
        reloadCatalog(selectedFlag());
        pending_->notify();
        return true;
    };
    pending_->discard = [this] {
        drafts_.clear();
        inspectSelected();
        pending_->notify();
    };
    watchProjectChanges(undo_, this, Domain::Events | Domain::Scenes | Domain::Scenarios |
                                     Domain::WorldMap | Domain::Names,
                        [this](const ProjectChangeSet &) {
        if (!refreshing_)
            reloadCatalog(selectedFlag());
    });
}

void StoryFlagsEditor::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (!table_->rowCount())
        reloadCatalog();
}

int StoryFlagsEditor::selectedFlag() const {
    const int row = table_->currentRow();
    if (row < 0 || !table_->item(row, 0))
        return -1;
    return table_->item(row, 0)->data(Qt::UserRole).toInt();
}

void StoryFlagsEditor::selectFlag(int id) {
    if (filter_->currentIndex() != 0)
        filter_->setCurrentIndex(0);
    search_->clear();
    reloadCatalog(id);
}

void StoryFlagsEditor::setScenarioFilter(int row, const QSet<int> &usedFlags, bool selectFilter) {
    scenarioFilterRow_ = row;
    scenarioFlags_ = usedFlags;
    const QSignalBlocker block(filter_);
    int existing = filter_->findData(5);
    if (row >= 0) {
        const QString label = QString("Used in this scenario (%1)").arg(usedFlags.size());
        if (existing < 0) {
            filter_->insertItem(1, label, 5);
            existing = 1;
        } else {
            filter_->setItemText(existing, label);
        }
        if (selectFilter && !usedFlags.isEmpty())
            filter_->setCurrentIndex(existing);
    } else if (existing >= 0) {
        if (filter_->currentIndex() == existing)
            filter_->setCurrentIndex(0);
        filter_->removeItem(existing);
    }
    if (table_->rowCount() > 0)
        applyFilter();
}

void StoryFlagsEditor::reloadCatalog(int preferredFlag) {
    if (!project_)
        return;
    refreshing_ = true;
    try {
        project_->loadSceneEvents();
        project_->loadScenePrograms();
        const auto &events = *project_->sceneEvents();
        const QSignalBlocker block(table_);
        table_->setRowCount(0);

        auto appendRow = [&](int id, const QString &display, const QString &scope, bool isCustom,
                             bool hasNote) {
            const int r = table_->rowCount();
            table_->insertRow(r);
            auto *idItem = new QTableWidgetItem(QString::number(id));
            idItem->setData(Qt::UserRole, id);
            idItem->setData(Qt::UserRole + 1, isCustom);
            idItem->setData(Qt::UserRole + 2, hasNote);
            table_->setItem(r, 0, idItem);
            table_->setItem(r, 1, new QTableWidgetItem(display));
            table_->setItem(r, 2, new QTableWidgetItem(scope));
        };

        for (const auto &v : events.customFlags()) {
            const auto o = v.toObject();
            if (o["deleted"].toBool())
                continue;
            const int id = o["id"].toInt();
            appendRow(id, o["name"].toString(),
                      o["initialValue"].toBool() ? "Custom · Persistent (Starts ON)"
                                                 : "Custom · Persistent",
                      true, true);
        }
        for (int id = 0; id < SceneEvents::firstCustomFlag; ++id) {
            const bool local = EventFlagLinks::programScoped(id);
            const auto note = events.flagNote(id);
            auto label = EventScript::flagName(id);
            const auto prefix = QString("Flag %1").arg(id);
            if (label == prefix)
                label = note.isEmpty() ? QString("(Unlabeled retail flag)") : note;
            else if (label.startsWith(prefix + " · "))
                label = label.mid(prefix.size() + 3) +
                        (note.isEmpty() ? QString{} : QString(" [%1]").arg(note));
            else if (!note.isEmpty())
                label += QString(" [%1]").arg(note);
            appendRow(id, label, local ? "Retail · Event-local" : "Retail · Persistent", false,
                      !note.isEmpty());
        }

        applyFilter();
        int targetRow = -1;
        if (preferredFlag >= 0) {
            for (int r = 0; r < table_->rowCount(); ++r)
                if (!table_->isRowHidden(r) &&
                    table_->item(r, 0)->data(Qt::UserRole).toInt() == preferredFlag) {
                    targetRow = r;
                    break;
                }
        }
        if (targetRow < 0) {
            for (int r = 0; r < table_->rowCount(); ++r)
                if (!table_->isRowHidden(r)) {
                    targetRow = r;
                    break;
                }
        }
        if (targetRow >= 0) {
            table_->setCurrentCell(targetRow, 0);
            table_->scrollToItem(table_->item(targetRow, 0));
        }
    } catch (const std::exception &e) {
        statusLabel_->setText(QString::fromUtf8(e.what()));
    }
    refreshing_ = false;
    inspectSelected();
}

void StoryFlagsEditor::applyFilter() {
    const int mode = filter_->currentData().toInt();
    const auto q = search_->text().trimmed();
    int firstVisible = -1;
    for (int r = 0; r < table_->rowCount(); ++r) {
        const int id = table_->item(r, 0)->data(Qt::UserRole).toInt();
        const bool isCustom = table_->item(r, 0)->data(Qt::UserRole + 1).toBool();
        const bool hasNote = table_->item(r, 0)->data(Qt::UserRole + 2).toBool();
        const bool isLocal = !isCustom && EventFlagLinks::programScoped(id);
        bool show = true;
        if (mode == 1 && !isCustom)
            show = false;
        else if (mode == 2 && !isCustom && !hasNote)
            show = false;
        else if (mode == 3 && (isCustom || isLocal))
            show = false;
        else if (mode == 4 && !isLocal)
            show = false;
        else if (mode == 5 && !scenarioFlags_.contains(id))
            show = false;
        if (show && !q.isEmpty()) {
            const auto combined = table_->item(r, 0)->text() + " " + table_->item(r, 1)->text() +
                                  " " + table_->item(r, 2)->text();
            if (!combined.contains(q, Qt::CaseInsensitive))
                show = false;
        }
        table_->setRowHidden(r, !show);
        if (show && firstVisible < 0)
            firstVisible = r;
    }
    if ((table_->currentRow() < 0 || table_->isRowHidden(table_->currentRow())) &&
        firstVisible >= 0) {
        table_->setCurrentCell(firstVisible, 0);
    } else if (firstVisible < 0) {
        table_->setCurrentCell(-1, -1);
    }
}

void StoryFlagsEditor::inspectSelected() {
    producers_->clear();
    consumers_->clear();
    openProducerBtn_->setEnabled(false);
    openConsumerBtn_->setEnabled(false);
    const int id = selectedFlag();
    if (!project_ || id < 0) {
        titleLabel_->setText("Select a flag");
        scopeLabel_->clear();
        nameEdit_->clear();
        nameEdit_->setEnabled(false);
        applyNameBtn_->setEnabled(false);
        deleteBtn_->setEnabled(false);
        useInEventBtn_->setEnabled(false);
        startsOnCheck_->hide();
        return;
    }
    const auto &events = *project_->sceneEvents();
    const bool isCustom = id >= SceneEvents::firstCustomFlag;
    const bool isLocal = !isCustom && EventFlagLinks::programScoped(id);
    titleLabel_->setText(events.flagName(id));
    scopeLabel_->setText(
        isCustom
            ? "Custom persistent story flag (saved in battery/Controller Pak saves; readable across "
              "all Cutscenes, Scenario Event Rows, and World Map Story Branches)."
        : isLocal
            ? "Event-local retail flag (170-173, 200-254). Cleared automatically when switching "
              "between scenario event rows; use a Custom Flag (256+) for cross-scenario state."
            : "Persistent retail flag (0-255). Shared with original game story scripts; check "
              "producers and consumers below before repurposing.");
    nameFieldLabel_->setText(isCustom ? "Flag name" : "Project note");
    applyNameBtn_->setText(isCustom ? "Rename flag" : "Save note");
    nameEdit_->setEnabled(true);
    applyNameBtn_->setEnabled(true);
    deleteBtn_->setEnabled(isCustom);
    useInEventBtn_->setEnabled(!isLocal);
    {
        const QSignalBlocker block(startsOnCheck_);
        startsOnCheck_->setVisible(isCustom);
        startsOnCheck_->setEnabled(isCustom);
        startsOnCheck_->setChecked(isCustom && events.flagInitialValue(id));
    }

    {
        const QSignalBlocker block(nameEdit_);
        nameEdit_->setText(drafts_.value(id, savedName(id)));
    }

    if (isLocal) {
        producers_->addItem("Event-local flag: open a specific Scenario in Event rows to inspect "
                            "its per-row writers.");
        consumers_->addItem("Event-local flag: open a specific Scenario in Event rows to inspect "
                            "its per-row readers.");
        return;
    }

    try {
        const auto writers = EventFlagLinks::writers(project_->rom(), events,
                                                     *project_->scenePrograms(), -1, id, false);
        for (const auto &w : writers) {
            const auto scope =
                w.isCutscene ? QString("Cutscene") : EventScript::rowName(w.row);
            const auto action = w.state == 1 ? QString("Sets ON")
                                : w.state == 0 ? QString("Clears OFF")
                                               : QString("Sets / toggles");
            auto *item = new QListWidgetItem(
                QString("%1\n%2 · %3%4")
                    .arg(w.title, scope, action,
                         w.detail.isEmpty() ? QString{} : QString(" — %1").arg(w.detail)),
                producers_);
            item->setData(Qt::UserRole, w.location.editor);
            item->setData(Qt::UserRole + 1, w.location.id);
            item->setData(Qt::UserRole + 2, w.location.child);
            item->setData(Qt::UserRole + 3, w.location.key);
        }
        if (producers_->count() == 0)
            producers_->addItem("Not set or cleared anywhere yet.");
        else
            producers_->setCurrentRow(0);

        const auto refs = EventFlagLinks::references(project_->rom(), events,
                                                     *project_->scenePrograms(), -1, id);
        for (const auto &r : refs) {
            if (!r.read)
                continue;
            const auto scope =
                r.isCutscene ? QString("Cutscene")
                             : (r.row == 0 ? QString("World Map Branches (Program 0)")
                                           : EventScript::rowName(r.row));
            auto *item = new QListWidgetItem(
                QString("%1\n%2%3")
                    .arg(r.title, scope,
                         r.detail.isEmpty() ? QString{} : QString(" — %1").arg(r.detail)),
                consumers_);
            item->setData(Qt::UserRole, r.location.editor);
            item->setData(Qt::UserRole + 1, r.location.id);
            item->setData(Qt::UserRole + 2, r.location.child);
            item->setData(Qt::UserRole + 3, r.location.key);
        }
        if (consumers_->count() == 0)
            consumers_->addItem("Not checked anywhere yet.");
        else
            consumers_->setCurrentRow(0);
        const int writeCount = writers.size();
        int readCount = 0;
        for (const auto &r : refs)
            if (r.read) ++readCount;
        if (writeCount > 0 && readCount == 0)
            statusLabel_->setText("Warning: This flag is written, but nothing checks it yet.");
        else if (readCount > 0 && writeCount == 0 && isCustom && events.flagInitialValue(id))
            statusLabel_->setText(
                QString("Starts ON at New Game · Checked in %1 place(s).").arg(readCount));
        else if (readCount > 0 && writeCount == 0)
            statusLabel_->setText("Warning: This flag is checked, but nothing sets or clears it yet.");
        else if (writeCount > 0 && readCount > 0)
            statusLabel_->setText(QString("Connected across campaign: %1 writer(s), %2 reader(s).").arg(writeCount).arg(readCount));
        else
            statusLabel_->clear();
    } catch (const std::exception &e) {
        statusLabel_->setText(QString::fromUtf8(e.what()));
    }
}

void StoryFlagsEditor::createCustomFlag() {
    bool ok = false;
    const auto name = QInputDialog::getText(this, "Create custom story flag", "Flag name",
                                            QLineEdit::Normal, {}, &ok);
    if (!ok)
        return;
    try {
        auto next = *project_->sceneEvents();
        const int id = next.createFlag(name);
        commitEvents(next, "Create custom story flag");
        statusLabel_->setText(QString("Created %1.").arg(next.flagName(id)));
        selectFlag(id);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Create custom story flag", QString::fromUtf8(e.what()));
    }
}

QString StoryFlagsEditor::savedName(int id) const {
    const auto &events = *project_->sceneEvents();
    if (id < SceneEvents::firstCustomFlag)
        return events.flagNote(id);
    for (const auto &flag : events.customFlags())
        if (flag.toObject()["id"].toInt() == id)
            return flag.toObject()["name"].toString();
    return {};
}

SceneEvents StoryFlagsEditor::draftCandidate() const {
    auto next = *project_->sceneEvents();
    for (auto it = drafts_.cbegin(); it != drafts_.cend(); ++it) {
        if (it.key() >= SceneEvents::firstCustomFlag)
            next.renameFlag(it.key(), it.value());
        else
            next.setFlagNote(it.key(), it.value());
    }
    next.validate(*project_->scenePrograms());
    return next;
}

void StoryFlagsEditor::applyNameOrNote() {
    const int id = selectedFlag();
    if (id < 0)
        return;
    try {
        auto next = *project_->sceneEvents();
        if (id >= SceneEvents::firstCustomFlag) {
            next.renameFlag(id, nameEdit_->text());
            commitEvents(next, "Rename custom story flag");
        } else {
            next.setFlagNote(id, nameEdit_->text());
            commitEvents(next, "Update story flag note");
        }
        drafts_.remove(id);
        pending_->notify();
        statusLabel_->setText(QString("Saved %1.").arg(next.flagName(id)));
        reloadCatalog(id);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Story flag", QString::fromUtf8(e.what()));
    }
}

void StoryFlagsEditor::deleteCustomFlag() {
    const int id = selectedFlag();
    if (id < SceneEvents::firstCustomFlag)
        return;
    try {
        auto next = *project_->sceneEvents();
        next.removeFlag(id, project_->scenePrograms() ? &*project_->scenePrograms() : nullptr);
        commitEvents(next, "Delete custom story flag");
        drafts_.remove(id);
        pending_->notify();
        statusLabel_->setText(QString("Deleted custom flag %1.").arg(id));
        reloadCatalog(-1);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Delete custom story flag", QString::fromUtf8(e.what()));
    }
}

void StoryFlagsEditor::commitEvents(const SceneEvents &next, const QString &label) {
    if (next.json() == project_->sceneEvents()->json())
        return;
    QScopedValueRollback guard(refreshing_, true);
    StoryEditCommand::commit(project_, undo_, next, label);
    if (changed_)
        changed_();
}
} // namespace lordly
