#include "app/squad_members_editor.h"
#include "app/notice_banner.h"
#include "app/formation_board.h"
#include <QComboBox>
#include <QCompleter>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QTableWidget>
#include <QVBoxLayout>

namespace lordly {
static QComboBox *choice(const QString &name) {
    auto box = new QComboBox;
    box->setObjectName(name);
    box->setEditable(true);
    box->setInsertPolicy(QComboBox::NoInsert);
    box->setMinimumContentsLength(10);
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->completer()->setCompletionMode(QCompleter::PopupCompletion);
    box->completer()->setFilterMode(Qt::MatchContains);
    box->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    return box;
}
static int selected(QComboBox *box) {
    if (box->currentIndex() < 0 || box->currentText() != box->itemText(box->currentIndex()))
        throw Error("Choose a listed value or finish the search before applying");
    return box->currentData().toInt();
}

SquadMembersEditor::SquadMembersEditor(Project *project, const QString &prefix,
                                       int minimumMembers, int minimumClass, QWidget *parent,
                                       bool playerFormation)
    : QWidget(parent), project_(project), minimumMembers_(minimumMembers),
      minimumClass_(minimumClass) {
    auto outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(12);

    board_ = new FormationBoard(project, prefix + "Cell_", playerFormation);
    outer->addWidget(board_, 0, Qt::AlignTop);

    auto rightCol = new QVBoxLayout;
    rightCol->setContentsMargins(0, 0, 0, 0);
    rightCol->setSpacing(6);
    outer->addLayout(rightCol, 1);

    auto countRow = new QHBoxLayout;
    count_ = new QSpinBox;
    count_->setObjectName(prefix + "MemberCount");
    count_->setRange(minimumMembers, 5);
    count_->setMinimumWidth(56);
    count_->setToolTip("Number of members in this squad (up to 5 formation slots; large units use 2 slots).");
    countRow->addWidget(new QLabel("Members"));
    countRow->addWidget(count_);
    addBtn_ = new QPushButton("+ Add member");
    addBtn_->setObjectName(prefix + "AddMember");
    addBtn_->setToolTip("Add another member to this squad (up to 5 members).");
    removeBtn_ = new QPushButton("Remove selected");
    removeBtn_->setObjectName(prefix + "RemoveMember");
    removeBtn_->setToolTip("Remove the selected follower row (rows 2 to 5).");
    countRow->addWidget(addBtn_);
    countRow->addWidget(removeBtn_);
    countRow->addStretch();
    rightCol->addLayout(countRow);

    notice_ = new QLabel;
    notice_->setObjectName(prefix + "FormationNotice");
    notice_->setWordWrap(true);
    rightCol->addWidget(notice_);

    table_ = new QTableWidget(5, 4);
    table_->setObjectName(prefix + "Members");
    table_->setHorizontalHeaderLabels({"Class", "Level offset", "Equipment 1", "Equipment 2"});
    if (auto *h0 = table_->horizontalHeaderItem(0))
        h0->setToolTip("Unit class for this squad member.");
    if (auto *h1 = table_->horizontalHeaderItem(1))
        h1->setToolTip("Level adjustment relative to the squad's recruitment level.");
    if (auto *h2 = table_->horizontalHeaderItem(2))
        h2->setToolTip("Optional weapon or gear override. Leave 'None' to keep the class default.");
    if (auto *h3 = table_->horizontalHeaderItem(3))
        h3->setToolTip("Optional armor or accessory override. Leave 'None' to keep the class default.");
    table_->setVerticalHeaderLabels({"Leader", "2", "3", "4", "5"});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    rightCol->addWidget(table_);

    for (int i = 0; i < 5; ++i) {
        table_->setRowHeight(i, 36);
        auto cls = choice(prefix + QString("Class_%1").arg(i));
        classes_ << cls;
        table_->setCellWidget(i, 0, cls);
        auto level = new QSpinBox;
        level->setObjectName(prefix + QString("Level_%1").arg(i));
        level->setRange(-128, 127);
        level->setMinimumWidth(84);
        level->setToolTip("Signed level offset added to the squad's recruitment level.");
        levels_ << level;
        table_->setCellWidget(i, 1, level);
        positions_ << 8 - i * 2;
        for (int e = 0; e < 2; ++e) {
            auto item = choice(prefix + QString("Equipment_%1_%2").arg(i).arg(e));
            equipment_ << item;
            table_->setCellWidget(i, e + 2, item);
            connect(item, &QComboBox::currentIndexChanged, this, [this, i] {
                if (!loading_) {
                    table_->setCurrentCell(i, 0);
                    preview();
                    emit edited();
                }
            });
            connect(item, &QComboBox::editTextChanged, this, [this] {
                if (!loading_)
                    preview();
            });
        }
        connect(cls, &QComboBox::currentIndexChanged, this, [this, i] {
            if (loading_)
                return;
            table_->setCurrentCell(i, 0);
            equipmentChoices(
                i, {equipment_[i * 2]->currentData().toInt(), equipment_[i * 2 + 1]->currentData().toInt()});
            preview();
            emit edited();
        });
        connect(cls, &QComboBox::editTextChanged, this, [this] {
            if (!loading_)
                preview();
        });
        connect(level, &QSpinBox::valueChanged, this, [this, i] {
            if (!loading_) {
                updateLevelAffixes();
                table_->setCurrentCell(i, 0);
                preview();
                emit edited();
            }
        });
    }

    auto hint = new QLabel(
        "Click a unit on the 3×3 board to select it, click an empty cell to place the selected member there, or drag any unit to move/swap. "
        "Large units use two slots and need adjacent cells clear.");
    hint->setWordWrap(true);
    rightCol->addWidget(hint);
    rightCol->addStretch();

    for (int cell = 0; cell < 9; ++cell) {
        connect(board_->cell(cell), &QPushButton::clicked, this, [this, cell] {
            moveSelectedMemberToCell(cell);
        });
    }
    connect(board_, &FormationBoard::cellPressed, this, [this](int cell) {
        for (int i = 0; i < count_->value(); ++i)
            if (positions_[i] == cell) {
                table_->setCurrentCell(i, 0);
                break;
            }
    });
    connect(board_, &FormationBoard::cellMoved, this, [this](int from, int to) {
        for (int i = 0; i < count_->value(); ++i)
            if (positions_[i] == from) {
                moveMember(i, to);
                break;
            }
    });

    connect(addBtn_, &QPushButton::clicked, this, [this] {
        if (count_->value() < 5)
            count_->setValue(count_->value() + 1);
    });
    connect(removeBtn_, &QPushButton::clicked, this, [this] {
        if (count_->value() <= minimumMembers_)
            return;
        const int target = qBound(0, table_->currentRow(), count_->value() - 1);
        if (target == 0 && minimumMembers_ >= 1) {
            notice_->setText("Select a follower row (2–5) to remove, or edit the Leader's class directly.");
            return;
        }
        auto cur = members();
        if (target >= 0 && target < cur.size()) {
            cur.removeAt(target);
            setMembers(cur);
            if (target - 1 >= 0)
                table_->setCurrentCell(std::min(target, int(cur.size()) - 1), 0);
            emit edited();
        }
    });
    connect(count_, &QSpinBox::valueChanged, this, [this] { changeCount(); });
    connect(table_, &QTableWidget::currentCellChanged, this, [this] {
        if (!loading_)
            preview();
    });
}

void SquadMembersEditor::setBoardScale(int scale) {
    if (board_)
        board_->setPixelScale(scale);
}

void SquadMembersEditor::setBaseLevel(int baseLevel) {
    baseLevel_ = baseLevel;
    updateLevelAffixes();
}

void SquadMembersEditor::setExternalBoard(FormationBoard *board) {
    externalBoard_ = board;
    board_->setVisible(!externalBoard_);
    preview();
}

QWidget *SquadMembersEditor::selectEquipment(const QString &field) {
    const auto parts = field.split(':');
    if (parts.size() != 3 || parts[0] != "equipment")
        return nullptr;
    const int member = parts[1].toInt(), slot = parts[2].toInt();
    if (member < 0 || member >= memberCount() || slot < 0 || slot >= 2)
        return nullptr;
    table_->setCurrentCell(member, slot + 2);
    return equipment_[member * 2 + slot];
}

void SquadMembersEditor::selectMemberRow(int member) {
    if (member >= 0 && member < count_->value())
        table_->setCurrentCell(member, 0);
}

int SquadMembersEditor::selectedMemberRow() const {
    return qBound(0, table_->currentRow(), std::max(0, count_->value() - 1));
}

int SquadMembersEditor::memberCount() const { return count_->value(); }

int SquadMembersEditor::cellForMember(int member) const {
    return (member >= 0 && member < count_->value()) ? positions_[member] : -1;
}

void SquadMembersEditor::moveSelectedMemberToCell(int cell) {
    for (int i = 0; i < count_->value(); ++i) {
        if (positions_[i] == cell) {
            table_->setCurrentCell(i, 0);
            preview();
            return;
        }
    }
    moveMember(qBound(0, table_->currentRow(), count_->value() - 1), cell);
}

void SquadMembersEditor::updateLevelAffixes() {
    for (int i = 0; i < levels_.size(); ++i) {
        const QSignalBlocker block(levels_[i]);
        const int v = levels_[i]->value();
        levels_[i]->setPrefix(v > 0 ? "+" : "");
        if (baseLevel_ > 0)
            levels_[i]->setSuffix(QString(" (Lv %1)").arg(baseLevel_ + v));
        else
            levels_[i]->setSuffix({});
    }
}

QVector<CustomMember> SquadMembersEditor::members() const {
    QVector<CustomMember> result;
    for (int i = 0; i < count_->value(); ++i)
        result << CustomMember{selected(classes_[i]),
                               levels_[i]->value(),
                               positions_[i],
                               {selected(equipment_[i * 2]), selected(equipment_[i * 2 + 1])}};
    return result;
}

void SquadMembersEditor::setMembers(const QVector<CustomMember> &values) {
    loading_ = true;
    count_->setValue(int(values.size()));
    shownCount_ = count_->value();
    QVector<QPair<int, QString>> choices;
    for (const auto &record : project_->records(Table::Classes))
        if (record.id >= minimumClass_ && !project_->contentDeleted("classes", record.id))
            choices << qMakePair(record.id,
                                 QString("%1 · %2").arg(record.id).arg(record.name.simplified()));
    for (int i = 0; i < 5; ++i) {
        const auto m = i < values.size() ? values[i] : CustomMember{5, 0, 8 - i * 2, {0, 0}};
        auto box = classes_[i];
        if (classChoices_ != choices) {
            const QSignalBlocker b(box);
            auto *model = new QStandardItemModel(int(choices.size()), 1, box);
            for (int row = 0; row < choices.size(); ++row) {
                auto *item = new QStandardItem(choices[row].second);
                item->setData(choices[row].first, Qt::UserRole);
                model->setItem(row, 0, item);
            }
            box->setModel(model);
        }
        if (box->findData(m.classId) < 0)
            box->addItem(QString("Original class %1").arg(m.classId), m.classId);
        box->setCurrentIndex(box->findData(m.classId));
        levels_[i]->setValue(m.levelOffset);
        levels_[i]->setEnabled(true);
        positions_[i] = m.cell;
        equipmentChoices(i, m.equipment);
    }
    classChoices_ = choices;
    updateLevelAffixes();
    const int prevRow = std::clamp(table_->currentRow(), 0, std::max(0, int(values.size()) - 1));
    table_->setCurrentCell(prevRow, 0);
    loading_ = false;
    preview();
}

void SquadMembersEditor::setLevelEditable(int member, bool enabled) {
    if (member >= 0 && member < levels_.size())
        levels_[member]->setEnabled(enabled);
}

void SquadMembersEditor::equipmentChoices(int member, const std::array<int, 2> &values) {
    const int cls = classes_[member]->currentData().toInt();
    const auto types = squadEquipmentTypes(*project_, cls);
    QVector<QPair<int, QString>> compatible;
    compatible.reserve(64);
    compatible.append({0, QStringLiteral("None — keep class default")});
    for (const auto &item : project_->records(Table::Items))
        if (!project_->contentDeleted("items", item.id))
            if (item.id && types.contains(u8(item.bytes, 4)))
                compatible.append(
                    {item.id, QString("%1 · %2").arg(item.id).arg(item.name.simplified())});
    const bool baseChanged = equipChoices_[member] != compatible;
    if (baseChanged)
        equipChoices_[member] = compatible;
    for (int e = 0; e < 2; ++e) {
        const int slot = member * 2 + e;
        auto box = equipment_[slot];
        int selectedIdx = -1;
        for (int row = 0; row < compatible.size(); ++row)
            if (compatible[row].first == values[e]) {
                selectedIdx = row;
                break;
            }
        const int extraId = selectedIdx < 0 ? values[e] : -1;
        QSignalBlocker block(box);
        if (baseChanged || equipExtra_[slot] != extraId || box->count() == 0) {
            equipExtra_[slot] = extraId;
            auto *model = new QStandardItemModel(int(compatible.size()), 1, box);
            for (int row = 0; row < compatible.size(); ++row) {
                auto *item = new QStandardItem(compatible[row].second);
                item->setData(compatible[row].first, Qt::UserRole);
                model->setItem(row, 0, item);
            }
            if (selectedIdx < 0) {
                const auto label =
                    values[e] > 0 && values[e] < project_->records(Table::Items).size()
                        ? project_->record(Table::Items, values[e]).name.simplified()
                        : QString("Unknown item");
                auto *extra = new QStandardItem(
                    QString("%1 · %2 — incompatible assignment").arg(values[e]).arg(label));
                extra->setData(values[e], Qt::UserRole);
                extra->setEnabled(false);
                model->appendRow(extra);
                selectedIdx = model->rowCount() - 1;
            }
            box->setModel(model);
        } else if (selectedIdx < 0) {
            selectedIdx = box->count() - 1;
        }
        box->setCurrentIndex(selectedIdx);
    }
}

void SquadMembersEditor::moveMember(int member, int cell) {
    if (loading_ || member < 0 || member >= count_->value())
        return;
    const auto before = positions_;
    for (int i = 0; i < count_->value(); ++i)
        if (i != member && positions_[i] == cell)
            positions_[i] = before[member];
    positions_[member] = cell;
    try {
        validateSquadFormation(members(), project_->classData());
        table_->setCurrentCell(member, 0);
        preview();
        emit edited();
    } catch (const Error &e) {
        positions_ = before;
        preview();
        const auto msg = QString::fromUtf8(e.what());
        setNotice(notice_, NoticeSeverity::Error, msg);
        emit validationError(msg);
    }
}

void SquadMembersEditor::changeCount() {
    if (loading_)
        return;
    const auto before = positions_;
    try {
        for (int i = shownCount_; i < count_->value(); ++i) {
            bool placed = false;
            for (int cell = 8; cell >= 0; --cell) {
                positions_[i] = cell;
                auto value = members();
                value.resize(i + 1);
                try {
                    validateSquadFormation(value, project_->classData());
                    placed = true;
                    break;
                } catch (const Error &) {
                }
            }
            if (!placed)
                throw Error(
                    "No valid free formation cell. Move members or use fewer large classes first.");
        }
        shownCount_ = count_->value();
        preview();
        emit edited();
    } catch (const Error &e) {
        positions_ = before;
        QSignalBlocker block(count_);
        count_->setValue(shownCount_);
        preview();
        const auto msg = QString::fromUtf8(e.what());
        setNotice(notice_, NoticeSeverity::Error, msg);
        emit validationError(msg);
    }
}

void SquadMembersEditor::preview() {
    if (loading_)
        return;
    if (addBtn_)
        addBtn_->setEnabled(count_->value() < 5);
    if (removeBtn_)
        removeBtn_->setEnabled(count_->value() > minimumMembers_ && table_->currentRow() > 0);
    for (int i = 0; i < 5; ++i)
        table_->setRowHidden(i, i >= count_->value());
    table_->setFixedHeight(table_->horizontalHeader()->height() + count_->value() * 36 +
                           2 * table_->frameWidth());
    auto *activeBoard = externalBoard_ ? externalBoard_ : board_;
    activeBoard->clearUnits();
    try {
        const auto value = members();
        int cost = 0;
        for (int i = 0; i < value.size(); ++i) {
            const auto &m = value[i];
            const auto name =
                QString(project_->record(Table::Classes, m.classId).name).replace('\n', ' ');
            activeBoard->setUnit(
                m.cell, m.classId,
                QString("%1 · %2%3").arg(i + 1).arg(name).arg(i ? "" : " (Leader)"),
                table_->currentRow() == i);
            const int size = u8(project_->record(Table::Classes, m.classId).bytes, 4);
            cost += size == 2 ? 2 : 1;
            if (size == 2)
                for (int cell = 0; cell < 9; ++cell)
                    if (std::abs(cell / 3 - m.cell / 3) <= 1 &&
                        std::abs(cell % 3 - m.cell % 3) <= 1 && cell != m.cell)
                        activeBoard->setCellHint(cell, "Keep clear for the adjacent large member");
        }
        validateSquadFormation(value, project_->classData());
        setNotice(notice_, NoticeSeverity::Info,
                  QString("%1 of 5 formation slots used. Front row is nearest you on the board.")
                      .arg(cost));
        emit validationError({});
    } catch (const std::exception &e) {
        const auto msg = QString::fromUtf8(e.what());
        setNotice(notice_, NoticeSeverity::Error, msg);
        emit validationError(msg);
    }
    activeBoard->finishUpdate();
}
} // namespace lordly
