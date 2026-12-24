#include "app/persuasion_editor.h"
#include "app/content_refresh.h"
#include "app/encounter_labels.h"
#include "app/notice_banner.h"
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace lordly {
namespace {
QLabel *text(const QString &value) {
    auto label = new QLabel(value);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    return label;
}
class ScoreDelegate final : public QStyledItemDelegate {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &, const QModelIndex &) const override {
        auto spin = new QSpinBox(parent);
        spin->setRange(0, 100);
        spin->setKeyboardTracking(false);
        connect(spin, &QSpinBox::valueChanged, spin, [spin] { spin->setProperty("scoreEdited", true); });
        connect(spin->findChild<QLineEdit *>(), &QLineEdit::textEdited, spin,
                [spin] { spin->setProperty("scoreEdited", true); });
        return spin;
    }
    void setEditorData(QWidget *editor, const QModelIndex &index) const override {
        auto spin = static_cast<QSpinBox *>(editor);
        spin->setValue(index.data(Qt::EditRole).toInt());
        if (index.data(Qt::EditRole).toString() == "Mixed")
            spin->clear();
        spin->setProperty("scoreEdited", false);
    }
    void setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const override {
        auto spin = static_cast<QSpinBox *>(editor);
        if (index.data(Qt::EditRole).toString() == "Mixed" && !spin->property("scoreEdited").toBool())
            return;
        if (!spin->text().trimmed().isEmpty())
            model->setData(index, spin->value(), Qt::EditRole);
    }
};
QString className(Project *p, int id) {
    const auto &rows = p->records(Table::Classes);
    return id > 0 && id < rows.size() ? rows[id].name.simplified() : QString("Class %1").arg(id);
}
int secondaryClassId(Project *p, int id) {
    const auto &rows = p->records(Table::Classes);
    if (id <= 0 || id >= rows.size() || rows[id].bytes.size() <= 69)
        return id;
    const int link = u8(rows[id].bytes, 69);
    return link ? link : id;
}
QString groupName(Project *p, const PersuasionGroup &group) {
    if (group.members.size() == 1 &&
        (group.name == QString("Class %1").arg(group.members[0], 2, 16, QChar('0')) ||
         group.name == QString("Class %1").arg(group.members[0])))
        return className(p, group.members[0]);
    return group.name;
}
QString wrapped(const QString &name) {
    QStringList lines;
    QString line;
    for (const auto &word : name.split(' ', Qt::SkipEmptyParts)) {
        if (!line.isEmpty() && line.size() + word.size() > 19) {
            lines << line;
            line.clear();
        }
        if (!line.isEmpty())
            line += ' ';
        line += word;
    }
    if (!line.isEmpty())
        lines << line;
    return lines.join('\n');
}
QString membersText(Project *project, const QVector<int> &members) {
    QStringList names;
    for (int id : members)
        names << QString("%1 (%2)").arg(className(project, id)).arg(id);
    return names.isEmpty() ? "No classes assigned" : names.join(", ");
}
QColor heatmapColor(bool mixed, int score) {
    if (mixed)
        return QColor("#e2dcf0");
    if (score <= 0)
        return QColor("#e8e3d8");
    if (score < 40)
        return QColor("#f5e1b8");
    if (score < 70)
        return QColor("#cfe8e4");
    return QColor("#d1ebd0");
}
} // namespace

PersuasionEditor::PersuasionEditor(Project *project, QUndoStack *undo,
                                   std::function<void(const Encounters &, const QString &)> onCommit)
    : project_(project), commit_(std::move(onCommit)) {
    setObjectName("persuasionEditor");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto mainSplit = new QSplitter(Qt::Vertical);
    mainSplit->setObjectName("persuasionMainSplit");
    layout->addWidget(mainSplit, 1);

    // Top section: Table 1 Affinity Heatmap
    auto matrixWidget = new QWidget;
    auto matrixLayout = new QVBoxLayout(matrixWidget);
    matrixLayout->setContentsMargins(0, 0, 0, 4);
    matrixLayout->setSpacing(6);

    auto actions = new QHBoxLayout;
    addLeader_ = new QPushButton("Add leader group...");
    addLeader_->setObjectName("persuasionAddLeader");
    editLeader_ = new QPushButton("Edit leader group...");
    editLeader_->setObjectName("persuasionEditLeader");
    addTarget_ = new QPushButton("Add target group...");
    addTarget_->setObjectName("persuasionCreateGroup");
    editTarget_ = new QPushButton("Edit target group...");
    editTarget_->setObjectName("persuasionEditGroup");
    fixVanillaFallback_ = new QPushButton("Fix vanilla Other x Other (80% -> 30%)");
    fixVanillaFallback_->setObjectName("persuasionFixVanillaFallback");
    fixVanillaFallback_->setToolTip(
        "In vanilla OB64, unlisted leader classes vs. unlisted targets both read sentinel 0xFF "
        "and match (80% base affinity instead of 30%). Click to set Other leaders x Other classes to 30%.");
    actions->addWidget(addLeader_);
    actions->addWidget(editLeader_);
    actions->addSpacing(12);
    actions->addWidget(addTarget_);
    actions->addWidget(editTarget_);
    actions->addStretch();
    actions->addWidget(fixVanillaFallback_);
    matrixLayout->addLayout(actions);

    matrixLayout->addWidget(text(
        "Table 1: Base Talk affinity (0-100) by leader secondary class (rows) and wild target secondary class (columns). "
        "Edit any cell directly; color tint shows low (amber), medium (teal), or high (green) affinity."));

    table_ = new QTableWidget;
    table_->setObjectName("persuasionTable");
    table_->setItemDelegate(new ScoreDelegate(table_));
    table_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::SelectedClicked |
                            QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->horizontalHeader()->setDefaultSectionSize(145);
    table_->horizontalHeader()->setMinimumSectionSize(110);
    table_->horizontalHeader()->setFixedHeight(74);
    table_->verticalHeader()->setDefaultSectionSize(34);
    table_->verticalHeader()->setMinimumSectionSize(30);
    table_->verticalHeader()->setMinimumWidth(220);
    table_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    matrixLayout->addWidget(table_, 1);

    members_ = new QPlainTextEdit;
    members_->setObjectName("persuasionMembers");
    members_->setReadOnly(true);
    members_->setFixedHeight(72);
    matrixLayout->addWidget(members_);
    mainSplit->addWidget(matrixWidget);

    // Bottom section: Table 2 Per-Class Behavior (left) + Live Talk Odds Simulator (right)
    auto bottomSplit = new QSplitter(Qt::Horizontal);
    bottomSplit->setObjectName("persuasionBottomSplit");

    auto t2Group = new QGroupBox("Table 2: Per-class HP preference, auto-flee and counterattack");
    auto t2Layout = new QVBoxLayout(t2Group);
    t2Layout->setSpacing(6);
    auto t2Help = text(
        "Controls wild target HP bonus direction, turn auto-flee HP threshold, and counterattack % "
        "on failed Talk (indexed by primary class). Unlisted classes use safe defaults (Weaken, 30% flee, 30% counter).");
    t2Layout->addWidget(t2Help);
    auto t2Buttons = new QHBoxLayout;
    t2Add_ = new QPushButton("+ Add class...");
    t2Add_->setObjectName("persuasionT2Add");
    t2AddOgre_ = new QPushButton("+ Add Giant / Ogre (77)");
    t2AddOgre_->setObjectName("persuasionT2AddOgre");
    t2AddOgre_->setToolTip("Ogre (Class 77) is missing from retail Table 2. Add an editable row for it.");
    t2Remove_ = new QPushButton("Remove row");
    t2Remove_->setObjectName("persuasionT2Remove");
    t2Restore_ = new QPushButton("Restore Table 2 defaults");
    t2Restore_->setObjectName("persuasionT2Restore");
    t2Buttons->addWidget(t2Add_);
    t2Buttons->addWidget(t2AddOgre_);
    t2Buttons->addWidget(t2Remove_);
    t2Buttons->addStretch();
    t2Buttons->addWidget(t2Restore_);
    t2Layout->addLayout(t2Buttons);

    table2_ = new QTableWidget(0, 4);
    table2_->setObjectName("persuasionTable2");
    table2_->setHorizontalHeaderLabels({"Class", "HP preference", "Auto-flee <= HP%", "Counter on fail %"});
    table2_->verticalHeader()->hide();
    table2_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table2_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table2_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table2_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    table2_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table2_->setSelectionMode(QAbstractItemView::SingleSelection);
    table2_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t2Layout->addWidget(table2_, 1);
    bottomSplit->addWidget(t2Group);

    auto simGroup = new QGroupBox("Live Talk odds simulator");
    simGroup->setObjectName("persuasionSimulator");
    auto simLayout = new QVBoxLayout(simGroup);
    simLayout->setSpacing(8);
    auto simForm = new QFormLayout;
    auto makeClassCombo = [](const QString &name) {
        auto *cb = new QComboBox;
        cb->setObjectName(name);
        cb->setEditable(true);
        cb->setInsertPolicy(QComboBox::NoInsert);
        cb->completer()->setCompletionMode(QCompleter::PopupCompletion);
        cb->completer()->setFilterMode(Qt::MatchContains);
        cb->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        return cb;
    };
    simLeader_ = makeClassCombo("persuasionSimLeader");
    simTarget_ = makeClassCombo("persuasionSimTarget");
    simForm->addRow("Player leader", simLeader_);
    simForm->addRow("Wild target", simTarget_);
    auto hpRow = new QHBoxLayout;
    simHp_ = new QSlider(Qt::Horizontal);
    simHp_->setObjectName("persuasionSimHp");
    simHp_->setRange(1, 100);
    simHp_->setValue(25);
    simHpValue_ = new QLabel("25%");
    simHpValue_->setObjectName("persuasionSimHpValue");
    simHpValue_->setMinimumWidth(42);
    hpRow->addWidget(simHp_, 1);
    hpRow->addWidget(simHpValue_);
    simForm->addRow("Target HP", hpRow);
    simLayout->addLayout(simForm);

    simResult_ = new QLabel;
    simResult_->setObjectName("persuasionSimResult");
    simResult_->setWordWrap(true);
    simResult_->setTextFormat(Qt::RichText);
    simResult_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    simResult_->setStyleSheet(
        "QLabel { background: #f6efe0; border: 1px solid #cbb790; border-radius: 4px; "
        "color: #231c13; padding: 8px 10px; }");
    simLayout->addWidget(simResult_);
    simLayout->addWidget(text(
        "Formula: Recruit % = Base Affinity + |HP Target - (HP / MaxHP)| x 50. "
        "On failed Talk, Counterattack rolls first; otherwise the creature flees. "
        "Custom squads with fixed Talk chance use their own settings."));
    simLayout->addStretch();
    bottomSplit->addWidget(simGroup);
    bottomSplit->setSizes({640, 420});
    mainSplit->addWidget(bottomSplit);
    mainSplit->setSizes({420, 290});

    notice_ = text({});
    notice_->setObjectName("persuasionNotice");
    layout->addWidget(notice_);

    connect(addLeader_, &QPushButton::clicked, this, [this] { editGroup(true, true); });
    connect(editLeader_, &QPushButton::clicked, this, [this] { editGroup(true, false); });
    connect(addTarget_, &QPushButton::clicked, this, [this] { editGroup(false, true); });
    connect(editTarget_, &QPushButton::clicked, this, [this] { editGroup(false, false); });
    connect(fixVanillaFallback_, &QPushButton::clicked, this, [this] {
        try {
            auto next = project_->encounters()->persuasion();
            next.setScore(-1, 0, 30);
            commit(next, "Fix vanilla Other leaders x Other classes affinity");
        } catch (const Error &e) {
            setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
        }
    });
    connect(t2Add_, &QPushButton::clicked, this, [this] { addTable2Class(-1); });
    connect(t2AddOgre_, &QPushButton::clicked, this, [this] { addTable2Class(77); });
    connect(t2Remove_, &QPushButton::clicked, this, [this] { removeTable2Class(); });
    connect(t2Restore_, &QPushButton::clicked, this, [this] { restoreTable2Defaults(); });
    connect(table2_, &QTableWidget::currentCellChanged, this, [this] {
        t2Remove_->setEnabled(table2_->currentRow() >= 0);
    });
    connect(simLeader_, &QComboBox::currentIndexChanged, this, [this] { updateSimulator(); });
    connect(simTarget_, &QComboBox::currentIndexChanged, this, [this] { updateSimulator(); });
    connect(simHp_, &QSlider::valueChanged, this, [this](int val) {
        simHpValue_->setText(QString("%1%").arg(val));
        updateSimulator();
    });

    connect(table_, &QTableWidget::currentCellChanged, this, [this] { showSelection(); });
    connect(table_->horizontalHeader(), &QHeaderView::sectionClicked, this,
            [this](int column) { table_->setCurrentCell(std::max(0, table_->currentRow()), column); });
    connect(table_->verticalHeader(), &QHeaderView::sectionClicked, this,
            [this](int row) { table_->setCurrentCell(row, std::max(0, table_->currentColumn())); });
    connect(table_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        bool ok = false;
        const int value = item->data(Qt::EditRole).toInt(&ok);
        const int column = item->column(), row = item->row();
        if (!ok) {
            refresh();
            return;
        }
        const int leader = table_->verticalHeaderItem(row)->data(Qt::UserRole).toInt();
        try {
            auto next = project_->encounters()->persuasion();
            next.setGroupScore(leader, column, value);
            commit(next, "Change persuasion affinity");
        } catch (const Error &e) {
            refresh();
            setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
        }
    });
    watchProjectChanges(undo, this, Domain::Encounters | Domain::Classes | Domain::Names,
                        [this](const ProjectChangeSet &) { refresh(); });
    refresh();
}
int PersuasionEditor::selectedLeader() const {
    const auto item = table_->verticalHeaderItem(table_->currentRow());
    return item ? item->data(Qt::UserRole).toInt() : -1;
}
void PersuasionEditor::refresh() {
    const auto &affinity = project_->encounters()->persuasion();
    const auto leaders = affinity.leaderGroups();
    const int row = table_->currentRow(), column = table_->currentColumn();
    const int scroll = table_->horizontalScrollBar()->value();
    const int verticalScroll = table_->verticalScrollBar()->value();
    const bool enabled = affinity.unavailable().isEmpty() && !affinity.groups().isEmpty();
    {
        const QSignalBlocker block(table_);
        table_->setUpdatesEnabled(false);
        table_->setColumnCount(affinity.groups().size());
        table_->setRowCount(enabled ? leaders.size() + 1 : 0);
        for (int target = 0; target < affinity.groups().size(); ++target) {
            auto label = new QTableWidgetItem(wrapped(affinity.groups()[target].name));
            label->setToolTip(affinity.groups()[target].name);
            table_->setHorizontalHeaderItem(target, label);
        }
        const QColor ink("#231c13");
        for (int col = 0; col < table_->rowCount(); ++col) {
            const int group = col < leaders.size() ? col : -1;
            const QString name = group < 0 ? "Other leaders" : groupName(project_, leaders[group]);
            auto label = new QTableWidgetItem(name);
            label->setData(Qt::UserRole, group);
            label->setToolTip(group < 0 ? "Classes without an explicit leader entry"
                                        : membersText(project_, leaders[group].members));
            table_->setVerticalHeaderItem(col, label);
            for (int target = 0; target < affinity.groups().size(); ++target) {
                const auto ids = group < 0 ? QVector<int>{-1} : leaders[group].members;
                const int value = affinity.score(ids.first(), target);
                bool mixed = false;
                QStringList details;
                for (int id : ids) {
                    const int current = affinity.score(id, target);
                    mixed |= current != value;
                    details << (id < 0 ? "Other leaders" : className(project_, id)) + ": " +
                                   QString::number(current);
                }
                auto item = new QTableWidgetItem;
                item->setData(Qt::EditRole, mixed ? QVariant("Mixed") : QVariant(value));
                item->setTextAlignment(Qt::AlignCenter);
                item->setBackground(heatmapColor(mixed, value));
                item->setForeground(ink);
                item->setToolTip(details.join('\n'));
                table_->setItem(col, target, item);
            }
        }
        table_->setEnabled(enabled);
        table_->setUpdatesEnabled(true);
        if (enabled)
            table_->setCurrentCell(qBound(0, row, table_->rowCount() - 1),
                                   qBound(0, column < 0 ? affinity.groupFor(69) : column,
                                          table_->columnCount() - 1));
    }
    table_->horizontalScrollBar()->setValue(scroll);
    table_->verticalScrollBar()->setValue(verticalScroll);
    addLeader_->setEnabled(enabled);
    addTarget_->setEnabled(enabled && affinity.groups().size() < 32);
    const bool hasVanillaFallbackBug = enabled && affinity.score(-1, 0) == 80;
    fixVanillaFallback_->setVisible(hasVanillaFallbackBug);
    fixVanillaFallback_->setEnabled(hasVanillaFallbackBug);
    if (affinity.unavailable().isEmpty()) {
        clearNotice(notice_);
        notice_->hide();
    } else {
        setNotice(notice_, NoticeSeverity::Warning, affinity.unavailable());
    }
    showSelection();
    refreshTable2();

    // Populate simulator combos while preserving current selections.
    const int curLeader = simLeader_->currentIndex() >= 0 ? simLeader_->currentData().toInt() : 24;
    const int curTarget = simTarget_->currentIndex() >= 0 ? simTarget_->currentData().toInt() : 69;
    {
        const QSignalBlocker b1(simLeader_), b2(simTarget_);
        simLeader_->clear();
        simTarget_->clear();
        for (int id = 1; id < project_->records(Table::Classes).size() && id <= 255; ++id) {
            if (project_->contentDeleted("classes", id))
                continue;
            const QString label = QString("%1 · %2").arg(id).arg(className(project_, id));
            simLeader_->addItem(label, id);
            simTarget_->addItem(label, id);
        }
        const int li = simLeader_->findData(curLeader);
        const int ti = simTarget_->findData(curTarget);
        simLeader_->setCurrentIndex(li >= 0 ? li : 0);
        simTarget_->setCurrentIndex(ti >= 0 ? ti : 0);
    }
    updateSimulator();
}
void PersuasionEditor::refreshTable2() {
    if (!table2_)
        return;
    const auto &affinity = project_->encounters()->persuasion();
    const bool enabled = affinity.unavailable().isEmpty();
    const int prevClass = table2_->currentRow() >= 0 && table2_->item(table2_->currentRow(), 0)
                              ? table2_->item(table2_->currentRow(), 0)->data(Qt::UserRole).toInt()
                              : -1;
    updatingTable2_ = true;
    const QSignalBlocker block(table2_);
    table2_->setUpdatesEnabled(false);
    table2_->clearContents();
    const auto &rows = affinity.classBehaviors();
    table2_->setRowCount(int(rows.size()));
    int r = 0;
    int restoreRow = -1;
    for (auto it = rows.cbegin(); it != rows.cend(); ++it, ++r) {
        const int classId = it.key();
        const auto &beh = it.value();
        if (classId == prevClass)
            restoreRow = r;
        auto *clsItem = new QTableWidgetItem(QString("%1 · %2").arg(classId).arg(className(project_, classId)));
        clsItem->setData(Qt::UserRole, classId);
        clsItem->setIcon(QIcon(encounterClassPixmap(project_, classId, 24)));
        table2_->setItem(r, 0, clsItem);

        auto *hpCombo = new QComboBox;
        hpCombo->setObjectName(QString("persuasionT2Hp_%1").arg(classId));
        hpCombo->addItem("Weaken (low HP)", 1);
        hpCombo->addItem("Healthy (high HP)", 0);
        hpCombo->setCurrentIndex(hpCombo->findData(beh.hpTarget));
        table2_->setCellWidget(r, 1, hpCombo);

        auto *fleeSpin = new QSpinBox;
        fleeSpin->setObjectName(QString("persuasionT2Flee_%1").arg(classId));
        fleeSpin->setRange(0, 100);
        fleeSpin->setSuffix("%");
        fleeSpin->setSpecialValueText("Never");
        fleeSpin->setValue(beh.fleeHpPct);
        table2_->setCellWidget(r, 2, fleeSpin);

        auto *counterSpin = new QSpinBox;
        counterSpin->setObjectName(QString("persuasionT2Counter_%1").arg(classId));
        counterSpin->setRange(0, 100);
        counterSpin->setSuffix("%");
        counterSpin->setValue(beh.counterattackPct);
        table2_->setCellWidget(r, 3, counterSpin);

        table2_->setRowHeight(r, 34);

        auto applyRow = [this, classId, hpCombo, fleeSpin, counterSpin]() {
            if (updatingTable2_)
                return;
            try {
                auto next = project_->encounters()->persuasion();
                next.setClassBehavior(classId, PersuasionClassBehavior{
                                                   hpCombo->currentData().toInt(),
                                                   fleeSpin->value(), counterSpin->value()});
                commit(next, "Edit persuasion class behavior");
            } catch (const Error &e) {
                setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
            }
        };
        connect(hpCombo, &QComboBox::currentIndexChanged, this, applyRow);
        connect(fleeSpin, &QSpinBox::valueChanged, this, applyRow);
        connect(counterSpin, &QSpinBox::valueChanged, this, applyRow);
    }
    table2_->setEnabled(enabled);
    table2_->setUpdatesEnabled(true);
    updatingTable2_ = false;
    if (restoreRow >= 0)
        table2_->setCurrentCell(restoreRow, 0);
    else if (table2_->rowCount() > 0)
        table2_->setCurrentCell(0, 0);
    t2Add_->setEnabled(enabled);
    const bool showOgre = enabled && !affinity.hasClassBehavior(77) &&
                          project_->records(Table::Classes).size() > 77;
    t2AddOgre_->setVisible(showOgre);
    t2AddOgre_->setEnabled(showOgre);
    t2Remove_->setEnabled(enabled && table2_->currentRow() >= 0);
    t2Restore_->setEnabled(enabled && affinity.table2Modified());
}
void PersuasionEditor::addTable2Class(int presetClassId) {
    const auto current = project_->encounters()->persuasion();
    int chosenClass = presetClassId;
    if (chosenClass < 1) {
        QDialog dialog(this);
        dialog.setObjectName("persuasionT2AddDialog");
        dialog.setWindowTitle("Add class to Persuasion Table 2");
        dialog.resize(460, 480);
        auto *layout = new QVBoxLayout(&dialog);
        auto *search = new QLineEdit;
        search->setPlaceholderText("Find class by name or ID...");
        layout->addWidget(search);
        auto *list = new QListWidget;
        list->setObjectName("persuasionT2AddList");
        for (int id = 1; id < project_->records(Table::Classes).size() && id <= 254; ++id) {
            if (project_->contentDeleted("classes", id) || current.hasClassBehavior(id))
                continue;
            auto *item = new QListWidgetItem(QString("%1 · %2").arg(id).arg(className(project_, id)), list);
            item->setData(Qt::UserRole, id);
            item->setIcon(QIcon(encounterClassPixmap(project_, id, 24)));
        }
        layout->addWidget(list, 1);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(search, &QLineEdit::textChanged, &dialog, [list](const QString &q) {
            for (int i = 0; i < list->count(); ++i)
                list->item(i)->setHidden(!list->item(i)->text().contains(q.trimmed(), Qt::CaseInsensitive));
        });
        connect(list, &QListWidget::itemDoubleClicked, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted || !list->currentItem())
            return;
        chosenClass = list->currentItem()->data(Qt::UserRole).toInt();
    }
    try {
        auto next = current;
        next.setClassBehavior(chosenClass, PersuasionClassBehavior{1, 30, 30});
        commit(next, QString("Add %1 to persuasion Table 2").arg(className(project_, chosenClass)));
        for (int r = 0; r < table2_->rowCount(); ++r) {
            if (table2_->item(r, 0)->data(Qt::UserRole).toInt() == chosenClass) {
                table2_->setCurrentCell(r, 0);
                table2_->scrollToItem(table2_->item(r, 0));
                break;
            }
        }
    } catch (const Error &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
void PersuasionEditor::removeTable2Class() {
    const int r = table2_->currentRow();
    if (r < 0 || !table2_->item(r, 0))
        return;
    const int classId = table2_->item(r, 0)->data(Qt::UserRole).toInt();
    try {
        auto next = project_->encounters()->persuasion();
        next.removeClassBehavior(classId);
        commit(next, QString("Remove %1 from persuasion Table 2").arg(className(project_, classId)));
    } catch (const Error &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
void PersuasionEditor::restoreTable2Defaults() {
    try {
        auto next = project_->encounters()->persuasion();
        const auto vanilla = Persuasion::load(project_->rom());
        for (int id : next.classBehaviors().keys())
            next.removeClassBehavior(id);
        for (auto it = vanilla.classBehaviors().cbegin(); it != vanilla.classBehaviors().cend(); ++it)
            next.setClassBehavior(it.key(), it.value());
        commit(next, "Restore persuasion Table 2 defaults");
    } catch (const Error &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
void PersuasionEditor::updateSimulator() {
    if (!simResult_ || !simLeader_ || !simTarget_ || !simHp_)
        return;
    const auto &affinity = project_->encounters()->persuasion();
    if (!affinity.unavailable().isEmpty() || affinity.groups().isEmpty()) {
        simResult_->setText("Persuasion table unavailable.");
        return;
    }
    const int leaderId = simLeader_->currentData().toInt();
    const int targetId = simTarget_->currentData().toInt();
    if (leaderId <= 0 || targetId <= 0)
        return;
    const int leaderSec = secondaryClassId(project_, leaderId);
    const int targetSec = secondaryClassId(project_, targetId);
    const int targetGroup = affinity.groupFor(targetSec);
    const int baseScore = affinity.score(leaderSec, targetGroup);
    const bool hasRow = affinity.hasClassBehavior(targetId);
    const auto beh = affinity.classBehavior(targetId);
    const int hpPct = simHp_->value();
    const double hpBonus = std::fabs(double(beh.hpTarget) - double(hpPct) / 100.0) * 50.0;
    const double recruitPct = std::clamp(double(baseScore) + hpBonus, 0.0, 100.0);
    const double failPct = 100.0 - recruitPct;
    const double counterPct = failPct * (double(beh.counterattackPct) / 100.0);
    const double fleePct = failPct - counterPct;
    const bool autoFlee = (beh.fleeHpPct > 0 && hpPct <= beh.fleeHpPct);

    QString html = QString(
                       "<b>Recruit: %1%</b> (base %2 + HP bonus %3)<br>"
                       "On fail: <b>Counterattack %4%</b> · <b>Flee %5%</b>")
                       .arg(recruitPct, 0, 'f', 1)
                       .arg(baseScore)
                       .arg(hpBonus, 0, 'f', 1)
                       .arg(counterPct, 0, 'f', 1)
                       .arg(fleePct, 0, 'f', 1);
    if (autoFlee) {
        html += QString("<br><span style='color:#9b2226;font-weight:bold;'>"
                        "Auto-Flee active at &lt;= %1% HP on target's turn!</span>")
                    .arg(beh.fleeHpPct);
    } else if (beh.fleeHpPct > 0) {
        html += QString("<br>Turn Auto-Flee triggers at &lt;= %1% HP.").arg(beh.fleeHpPct);
    } else {
        html += QString("<br>Turn Auto-Flee disabled (0%).");
    }
    if (!hasRow) {
        html += QString("<br><span style='color:#7d5000;'>Note: Class %1 is not in Table 2 "
                        "(using fallback: Weaken, 30% flee, 30% counter).</span>")
                    .arg(targetId);
    }
    if (leaderSec != leaderId || targetSec != targetId) {
        html += QString("<br>Table 1 uses secondary classes: Leader %1 (%2), Target %3 (%4).")
                    .arg(className(project_, leaderSec))
                    .arg(leaderSec)
                    .arg(className(project_, targetSec))
                    .arg(targetSec);
    }
    simResult_->setText(html);
}
void PersuasionEditor::showSelection() {
    const auto &affinity = project_->encounters()->persuasion();
    const auto leaders = affinity.leaderGroups();
    const int leader = selectedLeader(), target = table_->currentColumn();
    const bool enabled = affinity.unavailable().isEmpty() && target >= 0;
    editLeader_->setEnabled(enabled && leader >= 0);
    editTarget_->setEnabled(enabled && target > 0);
    if (!enabled) {
        members_->clear();
        return;
    }
    QVector<int> targets, fallback;
    const auto explicitLeaders = affinity.leaders();
    for (int id = 1; id < project_->records(Table::Classes).size() && id <= 255; ++id) {
        if (project_->contentDeleted("classes", id))
            continue;
        if (affinity.groupFor(id) == target)
            targets << id;
        if (!explicitLeaders.contains(id))
            fallback << id;
    }
    members_->setPlainText(
        "Leaders (" + (leader < 0 ? QString("Other leaders") : groupName(project_, leaders[leader])) +
        "): " + membersText(project_, leader < 0 ? fallback : leaders[leader].members) +
        "\nTargets (" + affinity.groups()[target].name + "): " + membersText(project_, targets));
}
void PersuasionEditor::commit(const Persuasion &value, const QString &label) {
    auto next = *project_->encounters();
    next.setPersuasion(value.json(), project_->records(Table::Classes).size());
    if (next.json() != project_->encounters()->json()) {
        commit_(next, label);
        if (!isVisible())
            flushPendingProjectRefresh(this);
    } else {
        refresh();
    }
}
void PersuasionEditor::editGroup(bool leader, bool create) {
    const auto current = project_->encounters()->persuasion();
    const auto groups = leader ? current.leaderGroups() : current.groups();
    const int selected = leader ? selectedLeader() : table_->currentColumn();
    if (!create && (selected < 0 || (!leader && selected == 0)))
        return;
    QDialog dialog(this);
    dialog.setObjectName("persuasionGroupDialog");
    dialog.setWindowTitle(
        QString(create ? "Add %1 group" : "Edit %1 group").arg(leader ? "leader" : "target"));
    dialog.resize(560, 650);
    auto layout = new QVBoxLayout(&dialog);
    auto form = new QFormLayout;
    auto name = new QLineEdit(create ? QString() : groups[selected].name);
    name->setObjectName("persuasionGroupName");
    name->setMaxLength(80);
    form->addRow("Group name", name);
    auto copy = new QComboBox(&dialog);
    copy->setObjectName("persuasionCopyGroup");
    for (const auto &g : current.groups())
        copy->addItem(g.name);
    copy->setCurrentIndex(std::max(0, table_->currentColumn()));
    if (create && !leader)
        form->addRow("Copy starting scores from", copy);
    else
        copy->hide();
    layout->addLayout(form);
    layout->addWidget(text(
        leader
            ? "Select the classes in this leader group. Existing scores are kept; new leaders start "
              "with Other leaders scores. Selected classes move out of their previous leader group. "
              "Removed classes keep their scores in individual rows. This does not change target "
              "groups or grant the ability to lead."
            : "Select the target classes in this group. Selected classes move out of their previous "
              "target group; removed classes return to Other classes. Leader groups and class "
              "families are unchanged."));
    auto search = new QLineEdit;
    search->setPlaceholderText("Find classes by name or ID...");
    layout->addWidget(search);
    auto list = new QListWidget;
    list->setObjectName("persuasionGroupMembers");
    layout->addWidget(list, 1);
    for (int id = 1; id < project_->records(Table::Classes).size() && id <= 255; ++id) {
        if (project_->contentDeleted("classes", id))
            continue;
        auto item =
            new QListWidgetItem(QString("%1 (%2)").arg(className(project_, id)).arg(id), list);
        item->setData(Qt::UserRole, id);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(!create && groups[selected].members.contains(id) ? Qt::Checked
                                                                             : Qt::Unchecked);
    }
    connect(search, &QLineEdit::textChanged, &dialog, [list](const QString &query) {
        for (int row = 0; row < list->count(); ++row)
            list->item(row)->setHidden(
                !list->item(row)->text().contains(query.trimmed(), Qt::CaseInsensitive));
    });
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    auto validate = [=] {
        bool hasMember = false;
        for (int row = 0; row < list->count(); ++row)
            hasMember |= list->item(row)->checkState() == Qt::Checked;
        buttons->button(QDialogButtonBox::Ok)
            ->setEnabled(!name->text().trimmed().isEmpty() && (!leader || hasMember));
    };
    connect(name, &QLineEdit::textChanged, &dialog, validate);
    connect(list, &QListWidget::itemChanged, &dialog, validate);
    validate();
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QVector<int> members;
    for (int row = 0; row < list->count(); ++row)
        if (list->item(row)->checkState() == Qt::Checked)
            members << list->item(row)->data(Qt::UserRole).toInt();
    try {
        auto next = current;
        const int count = project_->records(Table::Classes).size();
        if (leader)
            next.editLeaderGroup(create ? -1 : selected, name->text(), members, count);
        else if (create)
            next.addGroup(name->text(), members, copy->currentIndex(), count);
        else
            next.editGroup(selected, name->text(), members, count);
        commit(next, QString(create ? "Add persuasion %1 group" : "Edit persuasion %1 group")
                         .arg(leader ? "leader" : "target"));
        if (leader) {
            const auto updated = next.leaderGroups();
            for (int col = 0; col < updated.size(); ++col)
                if (updated[col].members.contains(members.first())) {
                    table_->setCurrentCell(col, std::max(0, table_->currentColumn()));
                    break;
                }
        } else {
            table_->setCurrentCell(std::max(0, table_->currentRow()),
                                   create ? next.groups().size() - 1 : selected);
        }
    } catch (const Error &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
} // namespace lordly
