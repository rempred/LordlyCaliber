#include "app/view_position.h"
#include "app/save_editor.h"
#include "app/save_extended_tabs.h"
#include "app/save_unit_editor.h"
#include "app/item_picker.h"
#include <QAbstractTableModel>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTableView>
#include <QVBoxLayout>
namespace lordly {
namespace {
enum { MinimumRole = Qt::UserRole, MaximumRole, ChoicesRole, NameLengthRole };
class SaveCommand final : public QUndoCommand {
  public:
    SaveCommand(SaveEditor *editor, SaveChange change, const QString &label)
        : QUndoCommand("Edit save " + label), editor_(editor), change_(std::move(change)) {}
    void undo() override {
        editor_->apply(change_, false);
    }
    void redo() override {
        editor_->apply(change_, true);
    }

  private:
    SaveEditor *editor_;
    SaveChange change_;
};
class SaveModel final : public QAbstractTableModel {
  public:
    SaveModel(SaveEditor *editor, SaveTable table)
        : QAbstractTableModel(editor), editor_(editor), table_(table) {
        connect(editor, &SaveEditor::refreshed, this, [this] {
            beginResetModel();
            endResetModel();
        });
    }
    int rowCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() || !editor_->document()
                   ? 0
                   : int(editor_->document()->rows(table_).size());
    }
    int columnCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() || !editor_->document()
                   ? 0
                   : int(editor_->document()->fields(table_).size()) + 1;
    }
    QVariantList choices(const SaveField &field) const {
        QVariantList result;
        if (field.key == "element") {
            for (const auto &label : {"None", "Wind", "Flame", "Earth", "Water"})
                result.append(QString::fromLatin1(label));
            return result;
        }
        if (field.key == "petrified" || field.key == "squadLeader") {
            result << "No" << "Yes";
            return result;
        }
        if (field.key == "gender") {
            for (int g = 0; g <= 7; ++g)
                result.append(g == 0 ? "Male" : g == 1 ? "Female" : g == 2 ? "Creature" : QString("Code %1").arg(g));
            return result;
        }
        std::optional<Table> catalog;
        if (field.key == "class" || field.key == "secondaryClass")
            catalog = Table::Classes;
        else if (field.key == "weapon" || field.key == "body" || field.key == "offhand" ||
                 field.key == "head" || (field.key == "id" && table_ == SaveTable::Equipment))
            catalog = Table::Items;
        else if (field.key == "id" && table_ == SaveTable::Consumables)
            catalog = Table::Consumables;
        if (catalog)
            for (const auto &record : editor_->project()->records(*catalog))
                result.append(QString("%1 — %2").arg(record.id).arg(
                    record.id ? record.name.simplified() : QString("Default / none")));
        return result;
    }
    QVariant data(const QModelIndex &index, int role) const override {
        if (!index.isValid() || !editor_->document())
            return {};
        const auto &doc = *editor_->document();
        const auto rows = doc.rows(table_);
        if (index.row() >= rows.size() || index.column() >= columnCount())
            return {};
        if (!index.column())
            return role == Qt::DisplayRole ? QVariant(rows[index.row()]) : QVariant{};
        const auto field = doc.fields(table_)[index.column() - 1];
        const auto value = doc.value(table_, rows[index.row()], field.key);
        if (role == Qt::EditRole)
            return value;
        if (role == MinimumRole)
            return field.minimum;
        if (role == MaximumRole)
            return field.maximum;
        if (role == ChoicesRole)
            return choices(field);
        if (role == NameLengthRole)
            return (field.key == "name" || field.key == "armyName") ? field.bytes - 1 : 0;
        if (role == Qt::DisplayRole) {
            const auto labels = choices(field);
            if (!labels.isEmpty())
                return value.toUInt() < quint32(labels.size())
                           ? labels[value.toInt()]
                           : QVariant(QString("Unknown (%1)").arg(value.toUInt()));
            return value;
        }
        return {};
    }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal || !editor_->document())
            return {};
        return !section ? "Record" : editor_->document()->fields(table_)[section - 1].label;
    }
    Qt::ItemFlags flags(const QModelIndex &index) const override {
        if (!index.column() || !editor_->document())
            return QAbstractTableModel::flags(index);
        const auto &fields = editor_->document()->fields(table_);
        if (table_ == SaveTable::Characters && index.column() - 1 < fields.size() &&
            fields[index.column() - 1].key == "squadLeader")
            return QAbstractTableModel::flags(index);
        return QAbstractTableModel::flags(index) | Qt::ItemIsEditable;
    }
    bool setData(const QModelIndex &index, const QVariant &value, int role) override {
        if (role != Qt::EditRole || !index.isValid() || !index.column() || !editor_->document())
            return false;
        const auto &doc = *editor_->document();
        return editor_->edit(table_, doc.rows(table_)[index.row()],
                             doc.fields(table_)[index.column() - 1].key, value);
    }

  private:
    SaveEditor *editor_;
    SaveTable table_;
};
class SaveDelegate final : public QStyledItemDelegate {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &,
                          const QModelIndex &index) const override {
        const auto choices = index.data(ChoicesRole).toList();
        if (!choices.isEmpty()) {
            auto box = new QComboBox(parent);
            for (int i = int(index.data(MinimumRole).toUInt()); i < choices.size(); ++i)
                box->addItem(choices[i].toString(), i);
            const auto value = index.data(Qt::EditRole).toUInt();
            if (box->findData(value) < 0)
                box->addItem(QString("Keep unknown (%1)").arg(value), value);
            return box;
        }
        if (index.data(NameLengthRole).toInt()) {
            auto text = new QLineEdit(parent);
            text->setMaxLength(index.data(NameLengthRole).toInt());
            return text;
        }
        auto number = new QSpinBox(parent);
        number->setRange(index.data(MinimumRole).toInt(), index.data(MaximumRole).toInt());
        number->setKeyboardTracking(false);
        return number;
    }
    void setEditorData(QWidget *editor, const QModelIndex &index) const override {
        const auto value = index.data(Qt::EditRole);
        if (auto box = qobject_cast<QComboBox *>(editor))
            box->setCurrentIndex(box->findData(value));
        else if (auto text = qobject_cast<QLineEdit *>(editor)) {
            text->setMaxLength(std::max(text->maxLength(), int(value.toString().size())));
            text->setText(value.toString());
        } else {
            auto number = qobject_cast<QSpinBox *>(editor);
            number->setRange(std::min(number->minimum(), value.toInt()),
                             std::max(number->maximum(), value.toInt()));
            number->setValue(value.toInt());
        }
    }
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override {
        QVariant value;
        if (auto box = qobject_cast<QComboBox *>(editor))
            value = box->currentData();
        else if (auto text = qobject_cast<QLineEdit *>(editor))
            value = text->text();
        else
            value = qobject_cast<QSpinBox *>(editor)->value();
        model->setData(index, value, Qt::EditRole);
    }
};
} // namespace
SaveEditor::SaveEditor(Project *project, QWidget *parent)
    : QWidget(parent), project_(project), undo_(new QUndoStack(this)) {
    setObjectName("saveEditor");
    auto layout = new QVBoxLayout(this);
    testerBanner_ = new QGroupBox;
    testerBanner_->setObjectName("saveTesterArmyBanner");
    auto bannerRow = new QHBoxLayout(testerBanner_);
    bannerRow->setContentsMargins(10, 6, 10, 6);
    cancelDefaultArmy_ = new QPushButton("< Back to Quick Playtest");
    cancelDefaultArmy_->setObjectName("saveCancelDefaultArmy");
    bannerRow->addWidget(cancelDefaultArmy_);
    testerBannerLabel_ = new QLabel(
        "<b>Editing Tester Army (Slot 1)</b> — Customize squads, leaders, and gear, then click Use as Tester Army.");
    testerBannerLabel_->setWordWrap(true);
    bannerRow->addWidget(testerBannerLabel_, 1);
    defaultArmy_ = new QPushButton("Use as Tester Army");
    defaultArmy_->setObjectName("saveDefaultArmy");
    defaultArmy_->setToolTip("Save this army for Testing, then return to the mission list. Story "
                             "progress and loose inventory are supplied by the seeder.");
    bannerRow->addWidget(defaultArmy_);
    testerBanner_->hide();
    layout->addWidget(testerBanner_);
    connect(cancelDefaultArmy_, &QPushButton::clicked, this, [this] {
        if (!confirmDiscard())
            return;
        if (defaultArmyCancel_)
            defaultArmyCancel_();
    });
    auto actions = new QHBoxLayout;
    auto open = new QPushButton("Open save…");
    open->setObjectName("openSave");
    export_ = new QPushButton("Export edited save…");
    export_->setObjectName("exportSave");
    restore_ = new QPushButton("Restore loaded save");
    restore_->setObjectName("restoreSave");
    actions->addWidget(open);
    actions->addWidget(export_);
    actions->addWidget(restore_);
    connect(defaultArmy_, &QPushButton::clicked, this, [this] {
        if (!defaultArmySink_ || !document_)
            return;
        try {
            if (pendingUnitEdits_)
                throw Error("Apply or discard pending squad changes first");
            auto prepared = *document_;
            prepared.setMovementRules(*project_);
            if (prepared.selectedSlot() != 0)
                throw Error("Edit normal slot 1 for the default army");
            const auto changes = prepared.planArmyRefresh(*project_);
            if (!changes.spans.isEmpty())
                prepared.apply(changes, true);
            prepared.validateEquipmentEdits(int(project_->records(Table::Items).size()));
            prepared.validateClassEdits(int(project_->records(Table::Classes).size()));
            prepared.validateUnitSupplyEdits(*project_);
            defaultArmySink_(prepared.serialize());
            if (!changes.spans.isEmpty())
                undo_->push(new SaveCommand(this, changes, "refresh default army"));
            undo_->setClean();
        } catch (const std::exception &e) {
            error_->setText(QString::fromUtf8(e.what()));
        }
    });
    actions->addStretch();
    undoButton_ = new QPushButton("Undo");
    redoButton_ = new QPushButton("Redo");
    undoButton_->setObjectName("saveUndo");
    redoButton_->setObjectName("saveRedo");
    connect(undoButton_, &QPushButton::clicked, this, [this] {
        if (!pendingUnitEdits_)
            undo_->undo();
    });
    connect(redoButton_, &QPushButton::clicked, this, [this] {
        if (!pendingUnitEdits_)
            undo_->redo();
    });
    actions->addWidget(undoButton_);
    actions->addWidget(redoButton_);
    layout->addLayout(actions);
    status_ = new QLabel;
    status_->setWordWrap(true);
    layout->addWidget(status_);
    slots_ = new QComboBox;
    slots_->setObjectName("saveSlot");
    layout->addWidget(slots_);
    error_ = new QLabel;
    error_->setObjectName("saveError");
    error_->setWordWrap(true);
    layout->addWidget(error_);
    tables_ = new QTabWidget;
    layout->addWidget(tables_, 1);
    for (const auto &[table, title, id] :
         {std::tuple{SaveTable::Characters, "Characters", "saveCharacters"},
          std::tuple{SaveTable::Equipment, "Equipment", "saveEquipment"},
          std::tuple{SaveTable::Consumables, "Consumables / treasure", "saveConsumables"},
          std::tuple{SaveTable::Game, "Game state", "saveGameState"}}) {
        auto page = new QWidget;
        auto inner = new QVBoxLayout(page);
        auto search = new QLineEdit;
        search->setObjectName(QString(id) + "Search");
        search->setPlaceholderText("Search records, names and values…");
        search->setClearButtonEnabled(true);
        inner->addWidget(search);
        auto model = new SaveModel(this, table);
        auto filter = new QSortFilterProxyModel(page);
        filter->setSourceModel(model);
        filter->setFilterKeyColumn(-1);
        filter->setFilterCaseSensitivity(Qt::CaseInsensitive);
        auto grid = new QTableView;
        grid->setObjectName(id);
        grid->setModel(filter);
        grid->setItemDelegate(new SaveDelegate(grid));
        grid->setAlternatingRowColors(true);
        grid->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        grid->horizontalHeader()->setStretchLastSection(true);
        inner->addWidget(grid);
        if (table == SaveTable::Characters) {
            auto buttons = new QHBoxLayout;
            auto add = new QPushButton("Add character…");
            auto remove = new QPushButton("Remove selected reserve character");
            add->setObjectName("saveAddCharacter");
            remove->setObjectName("saveRemoveCharacter");
            buttons->addWidget(add);
            buttons->addWidget(remove);
            buttons->addStretch();
            inner->addLayout(buttons);
            const auto selectedId = [grid] {
                return grid->currentIndex().isValid()
                           ? grid->model()->index(grid->currentIndex().row(), 0).data().toInt()
                           : -1;
            };
            const auto update = [this, add, remove, selectedId] {
                add->setEnabled(document_ && document_->freeCharacterSlot() >= 0);
                remove->setEnabled(document_ && document_->reserveMembers().contains(selectedId()));
            };
            connect(this, &SaveEditor::refreshed, this, update);
            connect(grid->selectionModel(), &QItemSelectionModel::currentChanged, this, update);
            connect(remove, &QPushButton::clicked, this,
                    [this, selectedId] { removeCharacter(selectedId()); });
            connect(add, &QPushButton::clicked, this, [this] {
                const int id = promptAddCharacter();
                if (id >= 0) selectCharacter(id);
            });
            update();
        }
        if (table == SaveTable::Equipment || table == SaveTable::Consumables) {
            auto add = new QPushButton(table == SaveTable::Equipment ? "Add equipment…" : "Add items…");
            add->setObjectName(table == SaveTable::Equipment ? "saveAddEquipment" : "saveAddConsumables");
            inner->addWidget(add,0,Qt::AlignLeft);
            const auto update = [this,add] {add->setEnabled(document_.has_value());};
            connect(this,&SaveEditor::refreshed,this,update); update();
            connect(add,&QPushButton::clicked,this,[this,table] {
                if (!document_) return;
                const bool equipment=table==SaveTable::Equipment;
                const int maxId = equipment ? 510 : document_->maxConsumableId();
                const int maxChoices = equipment ? 40 : document_->bagCapacity();
                const auto selected=chooseRomItems(project_,this,equipment,{},maxChoices,false,
                    {equipment ? "Add equipment to army" : "Add items to army",{},
                     [this,equipment,maxId](int id){
                         return id<=maxId && !project_->contentDeleted(equipment ? "items" : "consumables", id);
                     }});
                if (!selected.isEmpty()) addInventoryItems(table,selected);
            });
        }
        connect(search, &QLineEdit::textChanged, filter,
                &QSortFilterProxyModel::setFilterFixedString);
        tables_->addTab(page, title);
    }
    auto army = new SaveUnitEditor(this);
    tables_->insertTab(0, army, "Army Management");
    tables_->addTab(createSaveSoldiersTab(this), "Soldiers");
    tables_->addTab(createSaveFlagsTab(this), "Flags and Unlocks");
    tables_->addTab(createSaveWorldMapTab(this), "World Map State");
    tables_->addTab(createSaveOptionsTab(this), "Options and Global");
    tables_->addTab(createSaveSuspendTab(this), "Active State / Suspend");
    tables_->setCurrentWidget(army);
    auto note = new QLabel(
        "Save files have their own undo history and are exported separately from ROM projects. "
        "Character IDs, body codes, and unknown fields are preserved.");
    note->setWordWrap(true);
    layout->addWidget(note);
    connect(open, &QPushButton::clicked, this, [this] {
        if (!confirmDiscard())
            return;
        const auto path = QFileDialog::getOpenFileName(
            this, "Open save", {},
            "Save files (*.sra *.SaveRAM *.saveram *.mpk *.pak *.state* *.bin);;All files (*)");
        if (path.isEmpty())
            return;
        try {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
                throw Error(file.errorString());
            if (file.size() > 128 * 1024 * 1024)
                throw Error("Save file exceeds the supported size");
            loadBytes(file.readAll(), path);
        } catch (const Error &e) {
            error_->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(export_, &QPushButton::clicked, this, [this] {
        if (!document_)
            return;
        const QFileInfo original(sourcePath_);
        const auto suggested = original.dir().filePath(original.completeBaseName() + "-edited" +
                                                       document_->defaultExtension());
        const auto path = QFileDialog::getSaveFileName(this, "Export edited save", suggested);
        if (!path.isEmpty())
            try {
                exportFile(path);
            } catch (const Error &e) {
                error_->setText(QString::fromUtf8(e.what()));
            }
    });
    connect(restore_, &QPushButton::clicked, this, [this] { undo_->setIndex(0); });
    connect(slots_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (!document_ || index < 0)
            return;
        if (!allowImmediateEdit()) {
            const QSignalBlocker guard(slots_);
            slots_->setCurrentIndex(slots_->findData(document_->selectedSlot()));
            return;
        }
        try {
            document_->selectSlot(slots_->itemData(index).toInt());
            refresh();
        } catch (const Error &e) {
            error_->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(undo_, &QUndoStack::indexChanged, this, [this] {
        refresh();
        emit changed();
    });
    connect(undo_, &QUndoStack::cleanChanged, this, [this] {
        refresh();
        emit changed();
    });
    refresh();
}
bool SaveEditor::confirmDiscard() {
    return !modified() ||
           QMessageBox::question(this, "Unsaved save edits", "Discard edits to the loaded save?",
                                 QMessageBox::Discard | QMessageBox::Cancel,
                                 QMessageBox::Cancel) == QMessageBox::Discard;
}
SaveEditor::~SaveEditor() {
    // QWidget deletes its child stack after our document member has gone away.
    // QUndoStack destruction emits clear/index signals; do not refresh then.
    disconnect(undo_, nullptr, this, nullptr);
    // Hiding/deleting a visible table asks its model for header geometry.
    // Detach the views while the document and project are still alive.
    for (auto grid : findChildren<QTableView *>())
        grid->setModel(nullptr);
}
void SaveEditor::loadBytes(const QByteArray &bytes, const QString &sourcePath) {
    auto candidate =
        SaveDocument::open(project_->runtimeRom(), bytes, int(project_->records(Table::Classes).size()));
    candidate.setMovementRules(*project_);
    pendingUnitEdits_ = false; // The caller has already handled replacing the loaded document.
    defaultArmySink_ = {};
    defaultArmyCancel_ = {};
    testerBanner_->hide();
    undo_->clear();
    document_ = std::move(candidate);
    sourcePath_ = sourcePath;
    error_->clear();
    refresh();
    emit changed();
}
bool SaveEditor::editDefaultArmy(const QByteArray &bytes, std::function<void(const QByteArray &)> sink,
                                 std::function<void()> onCancel) {
    if (!confirmDiscard()) return false;
    loadBytes(bytes);
    document_->selectSlot(0);
    defaultArmySink_ = std::move(sink);
    defaultArmyCancel_ = std::move(onCancel);
    defaultArmy_->setText("Use as Tester Army");
    defaultArmy_->show();
    cancelDefaultArmy_->setVisible(bool(defaultArmyCancel_));
    testerBannerLabel_->setText(
        "<b>Editing Tester Army (Slot 1)</b> — Customize squads, leaders, and gear, then click Use as Tester Army.");
    testerBanner_->show();
    error_->setText("Editing the tester army. Click Use as Tester Army when finished.");
    tables_->setCurrentIndex(0);
    return true;
}
bool SaveEditor::editStartingArmy(const QByteArray &bytes, std::function<void(const QByteArray &)> sink) {
    if(!editDefaultArmy(bytes,std::move(sink)))return false;
    defaultArmy_->setText("Use starting army");
    cancelDefaultArmy_->hide();
    testerBannerLabel_->setText("<b>Editing Starting Army</b> — Configure initial squads and click Use starting army.");
    slots_->hide();export_->hide();
    for(auto widget:findChildren<QPushButton *>())if(widget->objectName()=="openSave")widget->hide();
    for(int tab=0;tab<tables_->count();++tab) {
        const auto title = tables_->tabText(tab);
        if (title == "Game state" || title == "Soldiers" || title == "Flags and Unlocks" ||
            title == "World Map State" || title == "Options and Global" || title == "Active State / Suspend")
            tables_->setTabVisible(tab, false);
    }
    defaultArmy_->setToolTip({});
    error_->clear();
    return true;
}
void SaveEditor::exportFile(const QString &path) {
    if (!document_)
        throw Error("No save loaded");
    if (pendingUnitEdits_)
        throw Error("Apply or discard the pending squad changes before exporting this save");
    if (!sourcePath_.isEmpty() &&
        QFileInfo(path).absoluteFilePath().compare(QFileInfo(sourcePath_).absoluteFilePath(),
                                                   Qt::CaseInsensitive) == 0)
        throw Error("Choose a different output file to preserve the loaded save");
    auto prepared = *document_;
    prepared.setMovementRules(*project_);
    const auto refresh = prepared.planArmyRefresh(*project_);
    if (!refresh.spans.isEmpty())
        prepared.apply(refresh, true);
    prepared.validateEquipmentEdits(int(project_->records(Table::Items).size()));
    prepared.validateClassEdits(int(project_->records(Table::Classes).size()));
    prepared.validateUnitSupplyEdits(*project_);
    const auto bytes = prepared.serialize();
    const auto reopened =
        SaveDocument::open(project_->runtimeRom(), bytes, int(project_->records(Table::Classes).size()));
    if (reopened.serialize() != bytes)
        throw Error("Edited save failed reopening");
    atomicWrite(path, bytes);
    if (!refresh.spans.isEmpty())
        undo_->push(new SaveCommand(this, refresh, "refresh squad data for current classes"));
    undo_->setClean();
    error_->setText("Exported " + QFileInfo(path).fileName());
}
bool SaveEditor::edit(SaveTable table, int row, const QString &key, const QVariant &value) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        document_->setClassCount(int(project_->records(Table::Classes).size()));
        auto change =
            table == SaveTable::Characters && (key == "class" || key == "secondaryClass")
                ? document_->planCharacterClassEdit(row, key, value, project_->classData())
                : document_->planEdit(table, row, key, value);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), key));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::addInventoryItems(SaveTable table, const QVector<quint16> &ids) {
    if (!document_ || !allowImmediateEdit() ||
        (table!=SaveTable::Equipment && table!=SaveTable::Consumables)) return false;
    try {
        auto draft=*document_;
        QVector<SaveChange> changes;
        const auto countKey=table==SaveTable::Equipment ? "owned" : "count";
        for (int id:ids) {
            if (id<=0 || id>=project_->records(table==SaveTable::Equipment ? Table::Items : Table::Consumables).size() ||
                project_->contentDeleted(table==SaveTable::Equipment ? "items" : "consumables",id))
                throw Error("Choose an available item");
            int row=-1,empty=-1;
            for (int candidate:draft.rows(table)) {
                const int stored=draft.value(table,candidate,"id").toInt();
                if (stored==id) {row=candidate;break;}
                if (!stored && empty<0) empty=candidate;
            }
            auto set=[&](const QString &key,const QVariant &value) {
                auto change=draft.planEdit(table,row,key,value);
                if (!change.spans.isEmpty()) {draft.apply(change,true);changes.append(std::move(change));}
            };
            if (row<0) {
                row=empty;
                if (row<0) throw Error("The army inventory is full");
                set("id",id);
            }
            set(countKey,draft.value(table,row,countKey).toInt()+1);
        }
        draft.serialize(); // Validate all selected items before publishing any of them.
        if (!changes.isEmpty()) {
            undo_->beginMacro("Add items to army");
            for (auto &change:changes) undo_->push(new SaveCommand(this,std::move(change),"inventory"));
            undo_->endMacro();
        }
        error_->clear(); return true;
    } catch (const Error &e) {error_->setText(QString::fromUtf8(e.what()));return false;}
}
void SaveEditor::apply(const SaveChange &change, bool forward) {
    document_->apply(change, forward);
}
bool SaveEditor::editUnitSupplies(int index, const QVector<int> &supplies) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planUnitSupplies(index, supplies, *project_);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "carried squad item"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::editUnit(int index, const QVector<int> &cells, int unity, int tactic) {
    if (!document_)
        return false;
    try {
        auto change = document_->planUnitEdit(index, cells, unity, tactic, project_->classData());
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "squad"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::createLegion(int unit) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planCreateLegion(unit, project_->classData());
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "create legion"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::joinLegion(int index, int unit) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planJoinLegion(index, unit, project_->classData());
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "join legion"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::detachLegionUnit(int index, int unit) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planDetachLegionUnit(index, unit);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "detach squad from legion"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::disbandLegion(int index) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planDisbandLegion(index);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "disband legion"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::disbandUnit(int index) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planDisbandUnit(index);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "disband squad"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::createCharacter(int classId, const QString &name, int level, std::optional<quint32> seed) {
    if (!document_ || !allowImmediateEdit()) return false;
    try {
        document_->setClassCount(int(project_->records(Table::Classes).size()));
        const auto items = project_->itemData();
        auto change=document_->planCreateCharacter(classId,name,project_->classData(),seed.value_or(QRandomGenerator::global()->generate()), level, &items);
        undo_->push(new SaveCommand(this, std::move(change), "create reserve character"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
int SaveEditor::promptAddCharacter(bool formSquad) {
    if (!document_ || !allowImmediateEdit()) return -1;
    const int id = document_->freeCharacterSlot();
    if (id < 0) { error_->setText("No free character slot is available in this save."); return -1; }
    QDialog dialog(this);
    dialog.setObjectName("saveNewCharacterDialog");
    dialog.setWindowTitle(formSquad ? "Add squad with a new leader" : "Add reserve character");
    auto layout = new QVBoxLayout(&dialog);
    auto note = new QLabel(formSquad
        ? "Recruit a leader and form a new squad in one Undo step. Stats follow the game's initialization and level growth."
        : "Recruit a reserve character using the game's starting stats and level growth, including the current project's class and default equipment bonuses.");
    note->setWordWrap(true); layout->addWidget(note);
    auto name = new QLineEdit;
    name->setObjectName("saveNewCharacterName"); name->setMaxLength(12);
    layout->addWidget(new QLabel("Name"));
    auto nameRow=new QHBoxLayout; nameRow->addWidget(name,1);
    auto reroll=new QPushButton("Reroll");reroll->setObjectName("saveNewCharacterReroll");nameRow->addWidget(reroll);layout->addLayout(nameRow);
    quint32 creationSeed=0;
    bool customName=false;
    connect(name,&QLineEdit::textEdited,&dialog,[&]{customName=true;});
    auto choices = new QComboBox;
    choices->setObjectName("saveNewCharacterClass");
    const auto classes = project_->classData();
    for (const auto &record : project_->records(Table::Classes)) if (!project_->contentDeleted("classes",record.id)) {
        if (!record.id) continue;
        if (formSquad && !classes.commandType(record.id, classes.initialCurrentClass(record.id))) continue;
        choices->addItem(QString("%1 · %2").arg(record.id).arg(record.name.simplified()), record.id);
    }
    choices->setCurrentIndex(std::max(0, choices->findData(5)));
    const auto roll=[&] {
        if(choices->currentIndex()<0)return;
        try {
            creationSeed=QRandomGenerator::global()->generate();
            project_->loadNameTables();
            name->setText(document_->randomCharacterName(project_->rom(),classes,choices->currentData().toInt(),creationSeed,name->text(),&*project_->nameTables()));
            customName=false;
        } catch(const Error &e) {note->setText(QString::fromUtf8(e.what()));}
    };
    connect(reroll,&QPushButton::clicked,&dialog,roll);
    connect(choices,&QComboBox::activated,&dialog,[&]{if(!customName)roll();});
    roll();
    layout->addWidget(new QLabel(formSquad ? "Leader class" : "Class")); layout->addWidget(choices);
    auto level = new QSpinBox;
    level->setObjectName("saveNewCharacterLevel");
    level->setRange(1, 99); level->setValue(1);
    layout->addWidget(new QLabel("Level")); layout->addWidget(level);
    auto cell = new QComboBox;
    cell->setObjectName("saveNewSquadCell");
    for (int i=0; i<9; ++i) cell->addItem(QString("Cell %1 · %2").arg(i+1).arg(i<3 ? "Rear" : i<6 ? "Middle" : "Front"),i);
    cell->setCurrentIndex(4);
    if (formSquad) {layout->addWidget(new QLabel("Starting position"));layout->addWidget(cell);}
    else cell->setParent(&dialog);
    cell->setVisible(formSquad);
    auto actions = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    actions->button(QDialogButtonBox::Ok)->setText(formSquad ? "Recruit and form squad" : "Create character");
    actions->button(QDialogButtonBox::Ok)->setEnabled(choices->count() > 0);
    if (!choices->count()) note->setText("No class in this project can lead a squad. Enable command capability in Classes first.");
    layout->addWidget(actions);
    connect(actions, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(actions, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return -1;
    const bool created = formSquad ? recruitUnit(choices->currentData().toInt(), name->text(), cell->currentData().toInt(), level->value(),creationSeed)
                                   : createCharacter(choices->currentData().toInt(), name->text(), level->value(),creationSeed);
    return created ? id : -1;
}
void SaveEditor::selectCharacter(int id) {
    if (!document_ || !allowImmediateEdit()) return;
    auto army=findChild<SaveUnitEditor *>("saveSquads");
    if (army) {tables_->setCurrentWidget(army);army->selectCharacter(id);}
}
void SaveEditor::editCharacter(int id) { selectCharacter(id); }
bool SaveEditor::recruitUnit(int classId, const QString &name, int cell, int level, std::optional<quint32> seed) {
    if (!document_ || !allowImmediateEdit()) return false;
    try {
        document_->setClassCount(int(project_->records(Table::Classes).size()));
        const auto items = project_->itemData();
        auto change = document_->planRecruitUnit(classId, name, cell, project_->classData(),
                                                  seed.value_or(QRandomGenerator::global()->generate()), level, &items);
        undo_->push(new SaveCommand(this, std::move(change), "recruit leader and form squad"));
        error_->clear();
        return true;
    } catch (const Error &e) {error_->setText(QString::fromUtf8(e.what()));return false;}
}
bool SaveEditor::removeCharacter(int id) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planRemoveCharacter(id);
        undo_->push(new SaveCommand(this, std::move(change), "remove reserve character"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::createUnit(int leader, int cell) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planCreateUnit(leader, cell, project_->classData());
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "create squad"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::changeUnitLeader(int index, int member) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planUnitLeader(index, member, project_->classData());
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "change squad leader"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::swapUnitMembers(int fromUnit, int fromMember, int toUnit, int toMember) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change =
            document_->planUnitSwap(fromUnit, fromMember, toUnit, toMember, project_->classData());
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "squad member swap"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::transferUnitMember(int fromUnit, int fromMember, int toUnit, int cell) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change =
            document_->planUnitTransfer(fromUnit, fromMember, toUnit, cell, project_->classData());
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "squad member move"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::moveToReserve(int fromUnit, int fromMember) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planToReserve(fromUnit, fromMember, project_->classData());
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "move member to reserve"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::addFromReserve(int member, int toUnit, int cell) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planFromReserve(member, toUnit, cell, project_->classData());
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "add member from reserve"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::addSoldierGroup(int toUnit, int cell) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planSoldierGroup(toUnit, cell, project_->classData());
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "create Soldier group"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setReserveSoldiers(int count, int groupMaxHp) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planSetReserveSoldiers(count, groupMaxHp);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "Soldier reserve"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setSoldierGroup(int member, int hp, int status) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planSetSoldierGroup(member, hp, status);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "Soldier group"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setEventFlag(int index, bool value) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planEventFlag(index, value);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "story flag"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setClassUnlocked(int classId, bool value) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planClassUnlocked(classId, value);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "class unlock"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setBuriedTreasure(int index, bool value) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planBuriedTreasure(index, value);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "buried treasure"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setWorldRoadUnlocked(int id, bool unlocked) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planWorldRoadUnlocked(id, unlocked);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "world road"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setWorldNodeKind(int id, int kind) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planWorldNodeKind(id, kind);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "world node kind"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setWorldMarkerFlag(int id, bool set) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planWorldMarkerFlag(id, set);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "world marker"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setWorldActiveNode(int node) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planWorldActiveNode(node);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "world active node"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setOptionsHalf(int offset, quint16 value) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planOptionsHalf(offset, value);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "options"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setOptionsByte(int offset, quint8 value) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planOptionsByte(offset, value);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "options"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::setGlobalOptions(bool soundTest, int lastSavedSlot) {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planGlobalOptions(soundTest, lastSavedSlot);
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "global options"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::clearSuspendSlot() {
    if (!document_ || !allowImmediateEdit())
        return false;
    try {
        auto change = document_->planClearSuspend();
        if (!change.spans.isEmpty())
            undo_->push(new SaveCommand(this, std::move(change), "clear Suspend slot"));
        error_->clear();
        return true;
    } catch (const Error &e) {
        error_->setText(QString::fromUtf8(e.what()));
        return false;
    }
}
bool SaveEditor::allowImmediateEdit() {
    if(document_)document_->setMovementRules(*project_);
    if (!pendingUnitEdits_)
        return true;
    error_->setText("Apply or discard the pending squad changes first");
    return false;
}
void SaveEditor::setUnitDraftPending(bool pending) {
    if (pendingUnitEdits_ == pending)
        return;
    pendingUnitEdits_ = pending;
    if (!pending)
        error_->clear();
    updateActions();
    emit changed();
}
void SaveEditor::updateActions() {
    export_->setEnabled(bool(document_) && !pendingUnitEdits_);
    restore_->setEnabled(undo_->index() > 0 && !pendingUnitEdits_);
    slots_->setEnabled(document_ && document_->battery() && !pendingUnitEdits_);
    undoButton_->setEnabled(undo_->canUndo() && !pendingUnitEdits_);
    redoButton_->setEnabled(undo_->canRedo() && !pendingUnitEdits_);
    tables_->setEnabled(bool(document_));
    for (int i = 0; i < tables_->count(); ++i)
        tables_->setTabEnabled(i, !pendingUnitEdits_ ||
                                      tables_->widget(i)->objectName() == "saveSquads");
}
void SaveEditor::refresh() {
    const ViewPosition keepView(this);
    const QSignalBlocker guard(slots_);
    slots_->clear();
    if (document_) {
        for (const auto &slot : document_->saveSlots()) {
            slots_->addItem(slot.valid ? slot.name : slot.name + " — " + slot.reason, slot.id);
            auto model = qobject_cast<QStandardItemModel *>(slots_->model());
            model->item(slots_->count() - 1)->setEnabled(slot.valid);
        }
        slots_->setCurrentIndex(slots_->findData(document_->selectedSlot()));
    }
    updateActions();
    status_->setText(
        document_
            ? QString("%1 · %2%3")
                  .arg(QFileInfo(sourcePath_).fileName(), document_->formatName(),
                       modified() ? " · Unsaved edits" : "")
            : "Open a Project64 SRAM, BizHawk SaveRAM, Controller Pak (.mpk), RetroArch state, or native RDRAM file.");
    emit refreshed();
}
} // namespace lordly
