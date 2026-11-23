#include "app/combat_animation_editor.h"
#include "app/animation_sequence_editor.h"
#include "app/combat_animation_replace.h"
#include "app/combat_weapon_import.h"
#include "app/content_refresh.h"
#include "engine/actor_art.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSet>
#include <QTableWidget>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
namespace lordly {
namespace {
const auto motions = combatMotions();
const auto motionNames = combatMotionNames();
QString sequenceText(const QJsonObject &row) {
    const int sequence = row["sequence"].toInt(), program = row["program"].toInt(sequence);
    auto text = sequence == program ? QString::number(sequence)
                                    : QString("%1 (reads %2)").arg(sequence).arg(program);
    if (row.contains("companion"))
        text += " + linked " + sequenceText(row["companion"].toObject());
    return text;
}
QString formationText(const QJsonObject &row) {
    QStringList labels;
    for (const auto &value : row["formation"].toArray())
        labels << value.toString();
    return labels.join(" / ");
}
QString artworkText(const QJsonObject &row) {
    auto text = row["artwork"].toString();
    if (text.contains("ROM")) {
        const auto users = row["sourceClasses"].toArray();
        if (users.isEmpty())
            text += QString(" (bank %1)").arg(row["baseHandle"].toInt());
        else if (users.size() == 1)
            text += " (" + users.first().toString() + ")";
        else
            text += QString(" (%1 + %2 more)").arg(users.first().toString()).arg(users.size() - 1);
    }
    if (row.contains("companion"))
        text += " / linked: " + row["companion"].toObject()["artwork"].toString();
    return text;
}
QMap<int, QString> actionNames(Project *project) {
    QMap<int, QString> result;
    for (const auto &entry : AnimationOverrideImage::definition()["actions"].toArray()) {
        const auto row = entry.toObject();
        result[row["id"].toInt()] = row["name"].toString();
    }
    const auto names=project->catalog()["ACTION_NAMES"].toObject();
    for(auto it=names.begin();it!=names.end();++it) result[it.key().toInt()]=it->toString();
    return result;
}
}
void CombatAnimationEditor::selectAttack(int classId,int actionId) {
    classes_->setCurrentIndex(classes_->findData(classId));
    refresh(true);
    actions_->setCurrentIndex(actions_->findData(actionId));
    refresh(true);
}
CombatAnimationEditor::CombatAnimationEditor(Project *project, QUndoStack *undo,
                                               std::function<void()> changed, QWidget *parent)
    : QWidget(parent), project_(project) {
    setObjectName("combatAnimationEditor");
    auto layout = new QVBoxLayout(this);
    auto filters = new QGridLayout;
    const auto combo = [&](const char *name, const QString &label, int column) {
        auto value = new QComboBox; value->setObjectName(name);
        value->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        value->setMinimumContentsLength(column == 0 ? 20 : 12);
        filters->addWidget(new QLabel(label), 0, column); filters->addWidget(value, 1, column);
        return value;
    };
    classes_ = combo("combatAnimationClass", "Class", 0);
    classes_->setEditable(true); classes_->setInsertPolicy(QComboBox::NoInsert);
    classes_->completer()->setFilterMode(Qt::MatchContains);
    classes_->completer()->setCompletionMode(QCompleter::PopupCompletion);
    classes_->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    classes_->lineEdit()->setPlaceholderText("Search class name or ID…");
    classes_->lineEdit()->setClearButtonEnabled(true);
    actions_ = combo("combatAnimationAction", "Animation", 1);
    side_ = combo("combatAnimationSide", "Side", 2); side_->addItems({"Player", "Enemy"});
    mode_ = combo("combatAnimationMode", "Mode", 3);
    mode_->addItem("Normal (mode 0)", 0);
    mode_->addItem("Blocked (mode 2)", 2);
    mode_->addItem("Normal (mode 1)", 1);
    mode_->setToolTip("Preview each game mode separately. Applying a normal attack assignment "
                      "updates modes 0 and 1.");
    variant_ = combo("combatAnimationVariant", "Artwork variant", 4);
    variant_->addItems({"Game default", "Alternate"});
    variant_->setToolTip("Game default uses the artwork selected when the game creates a combat actor on this side. Alternate shows the other artwork bank.");
    layout->addLayout(filters);
    auto primary = new QHBoxLayout;
    formation_ = new QLabel;
    formation_->setObjectName("combatFormationAssignments");
    formation_->setWordWrap(true);
    primary->addWidget(formation_, 1);
    auto overview = new QPushButton("View assignments…");
    overview->setObjectName("combatAssignmentOverview");
    primary->addWidget(overview);
    connect(overview, &QPushButton::clicked, this, &CombatAnimationEditor::showAssignments);
    replace_ = new QPushButton("Replace animation…", this);
    replace_->setObjectName("combatAnimationReplace");
    ending_ = new QComboBox;
    ending_->setObjectName("combatFrameEnding");
    ending_->addItems({"Play once", "Loop frames"});
    ending_->setAccessibleName("Sequence playback");
    ending_->setToolTip("Set how the displayed frame sequence plays on this side. All uses of this sequence share the setting.");
    primary->addWidget(ending_);
    connect(ending_, &QComboBox::activated, this, [this](int index) {
        try {
            const int pose = animations_->currentData().toInt();
            auto candidate = setCombatFrameLoop(*project_, classId(), flags(), pose, index == 1);
            sequence_->applyReplacement(candidate, index == 1 ? "Loop combat sequence" : "Play combat sequence once");
            refresh(true);
        } catch (const std::exception &e) { refresh(true); notice_->setText(QString::fromUtf8(e.what())); notice_->show(); }
    });
    auto advanced = new QCheckBox("Advanced assignment");
    advanced->setObjectName("combatAnimationAdvanced");
    primary->addWidget(advanced);
    layout->addLayout(primary);
    auto assignmentPanel = new QWidget; auto assignmentLayout = new QVBoxLayout(assignmentPanel);
    assignmentPanel->setObjectName("combatAnimationOptions");
    assignmentLayout->setContentsMargins(0, 0, 0, 0);
    auto selection = new QHBoxLayout;
    selection->addWidget(new QLabel("Use an existing animation"));
    animations_ = new QComboBox; animations_->setObjectName("combatAnimationChoice");
    animations_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    animations_->setMinimumContentsLength(24); selection->addWidget(animations_, 1);
    assign_ = new QPushButton("Assign"); assign_->setObjectName("combatAnimationAssign");
    selection->addWidget(assign_);
    auto current = new QPushButton("Show assigned"); current->setObjectName("combatAnimationShowAssigned");
    selection->addWidget(current); assignmentLayout->addLayout(selection);
    layout->addWidget(assignmentPanel); assignmentPanel->hide();
    connect(advanced, &QCheckBox::toggled, this, [this, assignmentPanel](bool show) {
        assignmentPanel->setVisible(show);
        if (!show)
            refresh(true);
    });
    assignment_ = new QLabel; assignment_->setObjectName("combatAnimationAssignment");
    assignment_->setWordWrap(true); layout->addWidget(assignment_);
    notice_ = new QLabel; notice_->setObjectName("combatAnimationNotice"); notice_->setWordWrap(true);
    layout->addWidget(notice_);
    try {
        project_->loadAnimationRoutes(); project_->loadAnimationOverrides(); project_->loadCombatArtwork();
        sequence_ = new AnimationSequenceEditor(project_, undo, std::move(changed));
        sequence_->setGuided(true); layout->addWidget(sequence_, 1);
        sequence_->findChild<QHBoxLayout *>("sequenceFrameImportActions")
            ->insertWidget(0, replace_);
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what())); setEnabled(false); return;
    }
    for (auto value : {classes_, actions_, side_, mode_, variant_})
        connect(value, &QComboBox::currentIndexChanged, this, [this] { if (!refreshing_) refresh(true); });
    connect(classes_, &QComboBox::editTextChanged, this, [this] {
        if (refreshing_) return;
        const bool chosen = classes_->currentIndex() >= 0 && classes_->currentText() == classes_->itemText(classes_->currentIndex());
        setEditingEnabled(chosen);
        replace_->setEnabled(chosen);
        if (!chosen) assign_->setEnabled(false);
        else preview();
        findChild<QPushButton *>("combatAssignmentOverview")->setEnabled(chosen);
        if (!chosen) {
            ending_->hide();
            formation_->clear();
            assignment_->clear();
        }
    });
    connect(animations_, &QComboBox::currentIndexChanged, this, [this] { if (!refreshing_) preview(); });
    connect(current, &QPushButton::clicked, this, [this] { refresh(true); });
    connect(assign_, &QPushButton::clicked, this, [this] {
        try {
            sequence_->setContext(classId(), flags(), animations_->currentData().toInt());
            sequence_->assignAnimation(actions_->currentData().toInt(), mode_->currentIndex() == 1,
                                       animations_->currentData().toInt());
            refresh(true);
        } catch (const std::exception &e) { notice_->setText(QString::fromUtf8(e.what())); notice_->show(); }
    });
    auto weapons = new QPushButton("Import weapon layers…");
    weapons->setObjectName("combatWeaponLayers");
    sequence_->findChild<QHBoxLayout *>("sequenceFrameImportActions")->insertWidget(1, weapons);
    connect(weapons, &QPushButton::clicked, this, [this] {
        try {
            const CombatAnimationTarget target{classId(), flags(), actions_->currentData().toInt(),
                                               mode_->isEnabled() && mode_->currentIndex() == 1};
            const auto sequences = project_->animationSequences()->json();
            const auto overrides = project_->animationOverrides()->json();
            const auto routes = project_->animationRoutes()->json();
            const auto candidate = chooseCombatWeaponLayers(*project_, target, this);
            if (candidate && (sequences != project_->animationSequences()->json() ||
                              overrides != project_->animationOverrides()->json() ||
                              routes != project_->animationRoutes()->json()))
                throw Error("Class animations changed while importing. Reopen the dialog to use "
                            "the current artwork.");
            if (candidate) {
                sequence_->applyReplacement(*candidate, "Import combat weapon layers");
                refresh(true);
            }
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
            notice_->show();
        }
    });
    connect(replace_, &QPushButton::clicked, this, [this] {
        try {
            const CombatAnimationTarget target{classId(), flags(), actions_->currentData().toInt(), mode_->isEnabled() && mode_->currentIndex() == 1};
            const auto before = project_->animationSequences()->json(), overrides = project_->animationOverrides()->json();
            const bool create = replace_->property("createAnimation").toBool();
            const auto next = chooseCombatAnimationReplacement(*project_, target, create, this);
            if (!next) return;
            if (project_->animationSequences()->json() != before || project_->animationOverrides()->json() != overrides)
                throw Error("Animations changed while the replacement dialog was open. Reopen it to use the latest version.");
            sequence_->applyReplacement(*next); refresh(true);
        } catch (const std::exception &e) { notice_->setText(QString::fromUtf8(e.what())); notice_->show(); }
    });
    watchContentChanges(undo, this, [this] {
        mapClass_ = -1;
        refresh();
    });
    refresh(true);
}
int CombatAnimationEditor::classId() const {
    if (classes_->currentIndex() < 0 || classes_->currentText() != classes_->itemText(classes_->currentIndex()))
        throw Error("Choose a class from the search results");
    return classes_->currentData().toInt();
}
void CombatAnimationEditor::setEditingEnabled(bool enabled) {
    sequence_->setEnabled(enabled);
    findChild<QPushButton *>("sequenceExport")
        ->setEnabled(enabled && sequence_->findChild<QListWidget *>("sequenceFrames")->count() > 0);
    findChild<QPushButton *>("sequenceAnimationTools")->setEnabled(enabled);
}
int CombatAnimationEditor::owner() const {
    return project_->bodyAnimationData()->classes().initialCurrentClass(classId());
}
int CombatAnimationEditor::flags() const {
    // Retail func_0020DB10 sets both actor bits 10/8 for the enemy-facing
    // side, and clears both for the player-facing side. No class exception.
    const int side = side_->currentIndex();
    return ((variant_->currentIndex() ^ side) << 1) | side;
}
int CombatAnimationEditor::assignedPose(int mode) const {
    const int action = actions_->currentData().toInt();
    return action < 0 ? motions.value(action)
                      : project_->bodyAnimationData()->attackSelector(classId(), owner(), action, mode, flags());
}
void CombatAnimationEditor::refresh(bool assigned) {
    if (refreshing_ || !sequence_) return;
    QScopedValueRollback guard(refreshing_, true);
    ending_->hide();
    setEditingEnabled(false);
    auto overview = findChild<QPushButton *>("combatAssignmentOverview");
    overview->setEnabled(false);
    formation_->clear();
    assignment_->clear();
    try {
        notice_->clear(); notice_->hide();
        const int id = classes_->currentIndex() < 0 ? 2 : classId();
        const int previousAction = actions_->currentIndex() < 0 ? -999 : actions_->currentData().toInt();
        const int previousPose = animations_->currentData().toInt();
        // Keep the completion model alive while Qt activates a search result.
        // Rebuild only when the actual class catalog changes (for example after Undo).
        const auto catalog = project_->records(Table::Classes);
        bool changed = false;
        int index = 0;
        for (const auto &row : catalog) {
            if (!row.id) continue;
            if (classes_->itemData(index).toInt() != row.id ||
                classes_->itemText(index) != QString("%1 · %2").arg(row.id).arg(row.name)) changed = true;
            ++index;
        }
        if (changed || classes_->count() != index) {
            classes_->clear();
            for (const auto &row : catalog)
                if (row.id) classes_->addItem(QString("%1 · %2").arg(row.id).arg(row.name), row.id);
        }
        classes_->setCurrentIndex(std::max(0, classes_->findData(id)));
        actions_->clear();
        const auto names = actionNames(project_);
        const auto record = project_->record(Table::Classes, classId()).bytes;
        const auto base = project_->record(Table::Classes, owner()).bytes;
        QMap<int, QStringList> used;
        const QStringList rows{"Front", "Middle", "Rear"};
        for (int row = 0; row < 3; ++row) {
            int action = u8(record, 55 + row * 2);
            if (action == 255) action = u8(base, 55 + row * 2);
            if (action != 255) used[action] << rows[row];
        }
        for (auto it = used.cbegin(); it != used.cend(); ++it)
            actions_->addItem(names.value(it.key(), QString("Action %1").arg(it.key())) + " · " + it->join(" / "), it.key());
        actions_->insertSeparator(actions_->count());
        for (const auto &motion : combatMotionTypes()) actions_->addItem(motion.name, motion.action);
        actions_->insertSeparator(actions_->count());
        for (auto it = names.cbegin(); it != names.cend(); ++it)
            if (!used.contains(it.key())) actions_->addItem(it.value(), it.key());
        actions_->setCurrentIndex(std::max(0, actions_->findData(previousAction)));
        const int action = actions_->currentData().toInt(), route = flags();
        if (mapClass_ != classId() || mapFlags_ != route) {
            assignments_ = combatAssignments(*project_, classId(), route);
            mapClass_ = classId();
            mapFlags_ = route;
        }
        QStringList summaryRows;
        for (const auto &value : assignments_) {
            const auto row = value.toObject();
            const int formationMode = action < 0 ? 0 : mode_->currentData().toInt();
            if (row["formation"].toArray().isEmpty() || row["mode"].toInt() != formationMode)
                continue;
            summaryRows << QString("%1: %2 (#%3) - sequence %4")
                               .arg(formationText(row), row["name"].toString())
                               .arg(row["attack"].toInt())
                               .arg(sequenceText(row));
        }
        formation_->setText(summaryRows.isEmpty() ? "No formation attack assigned"
                                                  : summaryRows.join("\n"));
        overview->setEnabled(true);
        mode_->setEnabled(action >= 0);
        const int active = assignedPose(mode_->currentData().toInt());
        const auto art = ActorArt::loadBody(project_->rom(), classId(), owner(), route >> 1, route & 1, project_->bodyAnimationData());
        const auto privateData = project_->animationSequences()->find(classId(), route);
        const auto descriptor = privateData ? *privateData : AnimationDescriptor::load(project_->rom(), art.descriptorKey(), project_->combatArtwork()->previewEdits().value(art.descriptorKey()));
        const auto bank = descriptor.poses();
        QMap<int, QStringList> labels;
        for (auto it = motions.cbegin(); it != motions.cend(); ++it) labels[it.value()] << motionNames[it.key()];
        if (action >= 0) labels[active] << names.value(action, QString("Action %1").arg(action));
        auto selectors = project_->animationRoutes()->entry(classId()).selectors;
        if (u8(record, 69) != owner() || selectors.isEmpty()) selectors = project_->animationRoutes()->entry(owner()).selectors;
        const auto body = project_->bodyAnimationData();
        QSet<int> combatActions;
        for (auto it = used.cbegin(); it != used.cend(); ++it)
            combatActions.insert(it.key());
        for (int at = 0; at + 3 < selectors.size(); at += 4) {
            const int key = u8(selectors, at);
            combatActions.insert(key);
            // Keep the ROM's combat choices available after an assignment is overridden.
            for (int mode = 0; mode < 3; ++mode) {
                const int pose = u8(selectors, at + 1 + mode);
                const auto label =
                    "Base selector: " + names.value(key, QString("Action %1").arg(key)) +
                    (mode == 2 ? " (blocked)" : "");
                if (!labels[pose].contains(label)) labels[pose] << label;
            }
        }
        for (const auto &entry : project_->animationOverrides()->entries()) {
            const auto row = entry.toObject();
            if (row["classId"].toInt() == classId())
                combatActions.insert(row["actionId"].toInt());
        }
        for (int key : combatActions) {
            for (int mode = 0; mode < 3; ++mode) {
                const int pose = body->attackSelector(classId(), owner(), key, mode, route);
                const auto label = names.value(key, QString("Action %1").arg(key)) + (mode == 2 ? " (blocked)" : "");
                if (!labels[pose].contains(label)) labels[pose] << label;
            }
        }
        animations_->clear();
        for (int pose = 0; pose < bank.programs().size(); ++pose) {
            if (!labels.contains(pose)) continue;
            try { bank.validateEntry(pose); } catch (const Error &) { continue; }
            auto label = labels[pose].join(", ");
            if (pose == active) label += " — assigned";
            animations_->addItem(QString("%1 - %2").arg(pose).arg(label), pose);
        }
        int selection = animations_->findData(assigned ? active : previousPose);
        if (selection < 0) selection = animations_->findData(active);
        animations_->setCurrentIndex(selection);
        auto summary =
            QString("Assigned sequence %1 has no editable program in this bank.").arg(active);
        QString details =
            "Frame edits affect this class, side and artwork variant. Animations using the same "
            "sequence within this class share frame edits. Replace animation replaces just "
            "the selected animation. Changes are saved with your project.";
        if (action >= 0 && mode_->currentIndex() != 1 && assignedPose(0) != assignedPose(1))
            details += " The two normal modes currently differ; importing or assigning an "
                       "animation updates both.";
        if (action >= 0)
            details += " Attack assignment exports require the Expansion Pak patch.";
        assignment_->setText(summary);
        assignment_->setToolTip(details);
        const bool empty = active < 0 || active >= bank.programs().size() || bank.effective(active).records.isEmpty();
        const bool create = empty || (classId() >= ClassData::loadRetail(project_->rom()).entries().size() && !privateData);
        replace_->setProperty("createAnimation", create);
        replace_->setText(create ? "Create animation…" : "Replace animation…");
        replace_->setToolTip("Replace the whole animation with one from another class, Art Library "
                             "or files. Preview before applying.");
        replace_->setEnabled(true);
        assign_->setEnabled(selection >= 0 && (active != animations_->currentData().toInt() ||
                                               (action >= 0 && mode_->currentIndex() != 1 &&
                                                assignedPose(0) != assignedPose(1))));
        preview();
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what())); notice_->show(); assign_->setEnabled(false); replace_->setEnabled(false);
        setEditingEnabled(false);
    }
}
void CombatAnimationEditor::showAssignments() {
    if (classes_->currentIndex() < 0 || mapClass_ < 0)
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(
        QString("Combat assignments - %1 - %2 - %3")
            .arg(classes_->currentText(), side_->currentText(), variant_->currentText()));
    auto layout = new QVBoxLayout(&dialog);
    auto search = new QLineEdit;
    search->setPlaceholderText("Find an attack, motion, sequence number or import name");
    layout->addWidget(search);
    auto all = new QCheckBox("Include other attacks from the game catalog");
    layout->addWidget(all);
    auto table = new QTableWidget(0, 6);
    table->setObjectName("combatAssignmentTable");
    table->setHorizontalHeaderLabels(
        {"Used by", "Attack or motion", "Mode", "Sequence", "Sprites", "Imported from"});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->hide();
    layout->addWidget(table);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto inspect = buttons->addButton("Show in editor", QDialogButtonBox::ActionRole);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto populate = [&] {
        table->setRowCount(0);
        for (int section = 0; section < 3; ++section)
            for (const auto &value : assignments_) {
                const auto row = value.toObject();
                const bool attack = row.contains("attack");
                const auto formation = formationText(row);
                if ((formation.isEmpty() ? attack ? 1 : 2 : 0) != section)
                    continue;
                if (attack && !row["classAction"].toBool() && !all->isChecked())
                    continue;
                const int mode = row["mode"].toInt();
                const auto role = !formation.isEmpty() ? formation
                                  : attack             ? QString("No formation row")
                                                       : QString("Motion");
                const QStringList cells{
                    role,
                    row["name"].toString() +
                        (attack ? QString(" (#%1)").arg(row["attack"].toInt()) : ""),
                    attack ? (mode == 2 ? QString("Blocked (2)") : QString("Normal (%1)").arg(mode))
                           : QString(),
                    sequenceText(row),
                    artworkText(row),
                    row["importedFrom"].toString()};
                if (!cells.join(" ").contains(search->text().trimmed(), Qt::CaseInsensitive))
                    continue;
                const int i = table->rowCount();
                table->insertRow(i);
                for (int column = 0; column < cells.size(); ++column) {
                    auto cell = new QTableWidgetItem(cells[column]);
                    cell->setToolTip(row["detail"].toString(cells[column]));
                    if (column == 4 && row["artwork"].toString().contains("ROM")) {
                        QStringList users;
                        for (const auto &name : row["sourceClasses"].toArray())
                            users << name.toString();
                        cell->setToolTip(QString("Source ROM bank %1\n%2")
                                             .arg(row["baseHandle"].toInt())
                                             .arg(users.join(", ")));
                    }
                    if (column == 5 && cells[column].isEmpty())
                        cell->setToolTip("No import name recorded");
                    table->setItem(i, column, cell);
                }
                table->item(i, 0)->setData(Qt::UserRole, row);
            }
        table->resizeColumnsToContents();
        table->horizontalHeader()->setStretchLastSection(true);
        if (table->rowCount())
            table->selectRow(0);
        inspect->setEnabled(table->currentRow() >= 0);
    };
    connect(search, &QLineEdit::textChanged, &dialog, populate);
    connect(all, &QCheckBox::toggled, &dialog, populate);
    connect(inspect, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(table, &QTableWidget::cellDoubleClicked, &dialog, &QDialog::accept);
    populate();
    dialog.resize(930, 580);
    if (dialog.exec() != QDialog::Accepted || table->currentRow() < 0)
        return;
    const auto row = table->item(table->currentRow(), 0)->data(Qt::UserRole).toJsonObject();
    const int action =
        row.contains("attack") ? row["attack"].toInt() : motions.key(row["motion"].toInt());
    {
        QScopedValueRollback guard(refreshing_, true);
        actions_->setCurrentIndex(actions_->findData(action));
        mode_->setCurrentIndex(mode_->findData(row["mode"].toInt()));
    }
    refresh(true);
}
void CombatAnimationEditor::preview() {
    ending_->hide();
    try {
        if (animations_->currentIndex() < 0)
            return;
        notice_->clear();
        notice_->hide();
        const int pose = animations_->currentData().toInt();
        sequence_->setProperty("animationName", pose == assignedPose(mode_->currentData().toInt())
                                                    ? actions_->currentText()
                                                    : animations_->currentText());
        sequence_->setContext(classId(), flags(), pose);
        if (const auto loop = combatFrameLoop(*project_, classId(), flags(), pose)) {
            ending_->setCurrentIndex(*loop ? 1 : 0);
            ending_->show();
        }
        setEditingEnabled(true);
        const int active = assignedPose(mode_->currentData().toInt());
        assign_->setEnabled(pose != active ||
                            (actions_->currentData().toInt() >= 0 && mode_->currentIndex() != 1 &&
                             assignedPose(0) != assignedPose(1)));
        assign_->setToolTip({});
        const int action = actions_->currentData().toInt();
        QJsonObject info;
        for (const auto &value : assignments_) {
            const auto row = value.toObject();
            if (row["sequence"].toInt() == pose) {
                info = row;
                break;
            }
        }
        QString label =
            pose == active
                ? actions_->currentText()
                : QString("Previewing sequence %1; assigned sequence %2").arg(pose).arg(active);
        label += QString("  |  Sequence %1  |  %2")
                     .arg(info.isEmpty() ? QString::number(pose) : sequenceText(info),
                          info.isEmpty() ? QString("Preview only") : artworkText(info));
        if (!info["importedFrom"].toString().isEmpty())
            label += "  |  Imported from " + info["importedFrom"].toString();
        if (action >= 0 && mode_->currentIndex() != 1 && assignedPose(0) != assignedPose(1))
            label += QString("  |  Mode 0 uses %1, mode 1 uses %2. Applying a normal assignment "
                             "changes both.")
                         .arg(assignedPose(0))
                         .arg(assignedPose(1));
        assignment_->setText(label);
        const bool linked = owner() == 10 || owner() == 25 || owner() == 123;
        const auto pairs = project_->animationSequences()->groups().value(classId() * 4 + flags()).pairedPoses;
        if (linked && pose >= 50 && pairs.value(pose, -1) < 256) {
            assign_->setEnabled(false);
            assign_->setToolTip("This is a linked companion animation. Assign its primary animation to keep both parts together.");
        } else if (pose > 255 && actions_->currentData().toInt() >= 0) {
            assign_->setEnabled(false);
            assign_->setToolTip("Attack assignments use animation IDs 0–255. This animation can still be previewed and edited.");
        }
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
        notice_->show();
        assign_->setEnabled(false);
        setEditingEnabled(false);
    }
}
} // namespace lordly
