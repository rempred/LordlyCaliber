#include "app/main_window.h"
#include "app/bugfix_note.h"
#include "app/class_day_night_widget.h"
#include "app/class_setup.h"
#include "app/consumable_editor.h"
#include "app/content_refresh.h"
#include "app/custom_content.h"
#include "app/leader_affinity_editor.h"
#include "app/movement_types_editor.h"
#include "app/personal_name_picker.h"
#include "app/promotion_editor.h"
#include "app/record_dialogs.h"
#include "app/record_model.h"
#include "app/table_transfer.h"
#include "app/text_workspace.h"
#include "app/value_editor.h"
#include "engine/consumable_data.h"
#include "engine/project.h"
#include "engine/rom.h"
#include "engine/weapon_status.h"
#include <QAbstractItemView>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QJsonObject>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMap>
#include <QModelIndex>
#include <QPoint>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStringList>
#include <QTabWidget>
#include <QTableView>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>
#include <algorithm>
#include <memory>

namespace lordly {
namespace {
class ActiveRecords final : public QSortFilterProxyModel {
  public:
    Project *project;
    Table table;
    ActiveRecords(Project *p, Table t, QObject *parent)
        : QSortFilterProxyModel(parent), project(p), table(t) {}
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override {
        return !project->contentDeleted(tableKey(table), row) &&
               QSortFilterProxyModel::filterAcceptsRow(row, parent);
    }
};
} // namespace

void MainWindow::addRecordWorkspace(Table table, const QString &title) {
    workspaces_->addTab(createRecordWorkspace(table), title);
}

QWidget *MainWindow::createRecordWorkspace(Table table) {
    auto page = new QWidget;
    auto layout = new QVBoxLayout(page);
    auto search = new QLineEdit;
    search->setPlaceholderText("Search names, IDs, and values…");
    search->setObjectName(tableKey(table) + "Search");
    search->setClearButtonEnabled(true);
    auto searchRow = new QHBoxLayout;
    searchRow->addWidget(search, 1);
    auto exportCsv = new QPushButton("Export CSV…");
    exportCsv->setObjectName(tableKey(table) + "ExportCsv");
    exportCsv->setToolTip("Export the filtered rows and visible columns in this table.");
    searchRow->addWidget(exportCsv);
    layout->addLayout(searchRow);
    auto split = new QSplitter;
    layout->addWidget(split);
    auto grid = new QTableView;
    grid->setObjectName(tableKey(table) + "Table");
    grid->setAlternatingRowColors(true);
    grid->setSelectionBehavior(QAbstractItemView::SelectItems);
    grid->setSelectionMode(QAbstractItemView::ExtendedSelection);
    grid->setSortingEnabled(true);
    grid->verticalHeader()->hide();
    auto model = new RecordModel(project_.get(), table, undo_, page);
    connect(model, &RecordModel::editRejected, this, &MainWindow::report);
    if (table == Table::Classes || table == Table::Items ||
        (table == Table::Consumables && project_->hasConsumableData()))
        grid->setItemDelegateForColumn(1, new ClassNameDelegate(grid));
    auto proxy = new ActiveRecords(project_.get(), table, page);
    proxy->setSourceModel(model);
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxy->setFilterKeyColumn(-1);
    proxy->setSortRole(Qt::EditRole);
    grid->setModel(proxy);
    installTableTransfer(*grid);
    connect(exportCsv, &QPushButton::clicked, grid, [grid] { chooseTableCsv(*grid); });
    grid->setColumnWidth(0, 55);
    grid->setColumnWidth(1, 200);
    for (int i = 2; i < model->columnCount(); ++i)
        grid->setColumnWidth(i, 130);
    if (table == Table::Items) {
        const int statusColumn = model->weaponStatusColumn();
        grid->setItemDelegateForColumn(statusColumn, new WeaponStatusDelegate(grid));
        grid->setColumnWidth(statusColumn, 180);
        grid->horizontalHeader()->moveSection(statusColumn, 2);
    }
    QCheckBox *advancedConsumables = nullptr;
    if (table == Table::Consumables) {
        advancedConsumables = new QCheckBox("Advanced");
        advancedConsumables->setObjectName("consumablesAdvanced");
        searchRow->insertWidget(1, advancedConsumables);
        grid->resizeColumnsToContents();
        auto showAdvanced = [this, grid, table](bool advanced) {
            const auto &columns = fields(table);
            for (int i = 0; i < columns.size(); ++i) {
                if (project_->hasConsumableData() && columns[i].offset < 4)
                    grid->setColumnHidden(i + 2, true);
                else if (columns[i].group == "Advanced")
                    grid->setColumnHidden(i + 2, !advanced);
            }
            grid->horizontalHeader()->setSectionResizeMode(
                1, advanced ? QHeaderView::Interactive : QHeaderView::Stretch);
            if (advanced)
                grid->resizeColumnToContents(1);
        };
        connect(advancedConsumables, &QCheckBox::toggled, grid, showAdvanced);
        showAdvanced(false);
    }
    split->addWidget(grid);
    auto inspector = new QWidget;
    inspector->setMinimumWidth(340);
    auto inspectorLayout = new QVBoxLayout(inspector);
    inspectorLayout->setContentsMargins(0, 0, 0, 0);
    auto inspectorHeader = new QHBoxLayout;
    inspectorLayout->addLayout(inspectorHeader);
    QComboBox *sections = nullptr;
    auto inspectorPages = new QStackedWidget;
    if (table == Table::Consumables) {
        inspectorHeader->addWidget(new QLabel("Effects"), 1);
    } else {
        sections = new QComboBox;
        sections->setObjectName(tableKey(table) + "InspectorSection");
        inspectorHeader->addWidget(sections, 1);
        connect(sections, &QComboBox::currentIndexChanged, inspectorPages,
                &QStackedWidget::setCurrentIndex);
    }
    inspectorLayout->addWidget(inspectorPages, 1);
    auto addInspectorPage = [sections, inspectorPages](QWidget *content, const QString &name) {
        inspectorPages->addWidget(content);
        if (sections)
            sections->addItem(name);
    };
    split->addWidget(inspector);
    split->setSizes({900, 390});
    if (table == Table::Consumables)
        split->setSizes({540, 700});
    auto selected = std::make_shared<int>(-1);
    QPushButton *editIcon = nullptr;
    QPushButton *renameConsumable = nullptr;
    if (table == Table::Consumables && project_->rom().revision() == 0 && !project_->hasConsumableData()) {
        renameConsumable = new QPushButton("Rename…");
        renameConsumable->setObjectName("consumablesRename");
        inspectorHeader->addWidget(renameConsumable);
        connect(renameConsumable, &QPushButton::clicked, page, [this, selected, model] {
            showRenameConsumableDialog(this, *project_, *model, *selected);
        });
    }
    if ((table == Table::Items || table == Table::Consumables) && project_->rom().revision() == 0) {
        editIcon = new QPushButton("Edit icon…");
        editIcon->setObjectName(tableKey(table) + "EditIcon");
        inspectorHeader->addWidget(editIcon);
        connect(editIcon, &QPushButton::clicked, page, [this, table, selected] {
            if (*selected > 0)
                navigateTo({"icon", *selected | (table == Table::Consumables ? 0x200 : 0)});
        });
    }
    ClassSetup *setup = nullptr;
    if (table == Table::Classes && project_->hasClassData()) {
        setup = new ClassSetup(project_.get(), [this](const EditLocation &location) {
            auto back = findChild<QAction *>("returnToClassSetup");
            if (!back) {
                back = new QAction("Back to class setup", this);
                back->setObjectName("returnToClassSetup");
                auto button = new QPushButton;
                button->setObjectName("returnToClassSetupButton");
                statusBar()->addWidget(button);
                connect(button, &QPushButton::clicked, back, &QAction::trigger);
                connect(back, &QAction::triggered, this, [this, back] {
                    navigateTo({"classes", back->data().toInt(), -1, "section:Overview"});
                });
            }
            back->setData(location.id);
            back->setText("Back to " + project_->record(Table::Classes, location.id).name.simplified());
            back->setVisible(true);
            auto button = findChild<QPushButton *>("returnToClassSetupButton");
            button->setText(back->text() + " setup");
            button->show();
            navigateTo(location);
        });
        auto scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setWidget(setup);
        addInspectorPage(scroll, "Overview");
        watchProjectChanges(undo_, setup,
                            Domain::Classes | Domain::Attacks | Domain::Items | Domain::Artwork |
                                Domain::Names | Domain::GameRules,
                            [setup, selected](const ProjectChangeSet &) { setup->selectClass(*selected); });
    }
    auto description = new DescriptionPanel(project_.get(), undo_, [this] { updateStatus(); });
    description->setObjectName(tableKey(table) + "DescriptionPanel");
    inspectorLayout->addWidget(description);
    auto actionDescriptions = std::make_shared<QMap<int, QPushButton *>>();
    auto actionId = [this, table, selected](int field) {
        if (*selected < 0 || *selected >= project_->records(table).size())
            return -1;
        int id = project_->value(table, *selected, field);
        if (table == Table::Classes && id == 255) {
            const int owner = u8(project_->record(table, *selected).bytes, 69);
            if (owner > 0 && owner < project_->records(table).size())
                id = project_->value(table, owner, field);
        }
        return id;
    };
    QPushButton *deleteRecord = nullptr;
    QPushButton *addClass = nullptr, *newClass = nullptr, *renameClass = nullptr,
                *addItem = nullptr, *newItem = nullptr, *renameItem = nullptr,
                *addConsumable = nullptr, *newConsumable = nullptr;
    if (table == Table::Classes && project_->hasClassData()) {
        addClass = new QPushButton("Copy class…");
        addClass->setObjectName("addClass");
        newClass = new QPushButton("New class…");
        newClass->setObjectName("newClass");
        auto actions = new QHBoxLayout;
        actions->addWidget(newClass);
        actions->addWidget(addClass);
        renameClass = new QPushButton("Rename class…");
        renameClass->setObjectName("renameClass");
        renameClass->setToolTip("Change the selected class's in-game name.");
        actions->addWidget(renameClass);
        deleteRecord = new QPushButton("Delete class");
        deleteRecord->setObjectName("deleteClass");
        actions->addWidget(deleteRecord);
        connect(deleteRecord, &QPushButton::clicked, page, [this, selected] {
            if (*selected >= 165)
                deleteCustomEntry(this, project_.get(), undo_, "classes", *selected);
        });
        actions->addStretch();
        layout->insertLayout(1, actions);
        connect(renameClass, &QPushButton::clicked, page, [this, selected, model, proxy, grid, search] {
            const int id = *selected;
            if (!showRenameClassDialog(this, *project_, *model, id))
                return;
            auto index = proxy->mapFromSource(model->index(id, 1));
            if (!index.isValid()) {
                search->clear();
                index = proxy->mapFromSource(model->index(id, 1));
            }
            grid->setCurrentIndex(index);
            grid->scrollTo(index);
        });
        connect(newClass, &QPushButton::clicked, page, [this, model, proxy, grid, search] {
            const int id = showNewClassDialog(this, *model);
            if (id >= 0) {
                search->clear();
                grid->setCurrentIndex(proxy->mapFromSource(model->index(id, 1)));
            }
        });
        connect(addClass, &QPushButton::clicked, page, [this, selected, model, proxy, grid, search] {
            const int id = showCopyClassDialog(this, *project_, *model, *selected);
            if (id >= 0) {
                search->clear();
                grid->setCurrentIndex(proxy->mapFromSource(model->index(id, 1)));
            }
        });
    }
    if (table == Table::Items && project_->hasItemData()) {
        addItem = new QPushButton("Copy item…");
        addItem->setObjectName("addItem");
        addItem->setToolTip("Create a new item ID using the selected item's stats, description and "
                            "ROM artwork as a starting point.");
        auto actions = new QHBoxLayout;
        newItem = new QPushButton("New item…");
        newItem->setObjectName("newItem");
        newItem->setToolTip("Create a blank accessory with zero stats and no artwork or effects. "
                            "Set its equipment type and other fields after creation.");
        actions->addWidget(newItem);
        actions->addWidget(addItem);
        renameItem = new QPushButton("Rename item…");
        renameItem->setObjectName("renameItem");
        renameItem->setToolTip("Change the selected item's in-game name and font.");
        actions->addWidget(renameItem);
        deleteRecord = new QPushButton("Delete item");
        deleteRecord->setObjectName("deleteItem");
        actions->addWidget(deleteRecord);
        connect(deleteRecord, &QPushButton::clicked, page, [this, selected] {
            if (*selected >= 278)
                deleteCustomEntry(this, project_.get(), undo_, "items", *selected);
        });
        connect(renameItem, &QPushButton::clicked, page, [this, selected, model, proxy, grid, search] {
            const int id = *selected;
            if (!showRenameItemDialog(this, *project_, *model, id))
                return;
            auto index = proxy->mapFromSource(model->index(id, 1));
            if (!index.isValid()) {
                search->clear();
                index = proxy->mapFromSource(model->index(id, 1));
            }
            grid->setCurrentIndex(index);
            grid->scrollTo(index);
        });
        auto createType = new QPushButton("Create weapon type…");
        createType->setObjectName("createWeaponType");
        createType->setToolTip("Create a named weapon category. Classes can equip it when their default weapon uses this type.");
        actions->addWidget(createType);
        auto deleteType = new QPushButton("Delete weapon type…");
        deleteType->setObjectName("deleteWeaponType");
        actions->addWidget(deleteType);
        connect(deleteType, &QPushButton::clicked, page, [this] {
            showCustomContent(this, project_.get(), undo_, "weaponTypes");
        });
        connect(createType, &QPushButton::clicked, page, [this, model, selected, grid, proxy] {
            const int item = *selected;
            if (showCreateWeaponTypeDialog(this, *model, item) >= 0 && item >= 1)
                grid->setCurrentIndex(proxy->mapFromSource(model->index(item, 1)));
        });
        connect(newItem, &QPushButton::clicked, page, [this, model, proxy, grid, search] {
            const int id = showNewItemDialog(this, *model);
            if (id >= 0) {
                search->clear();
                grid->setCurrentIndex(proxy->mapFromSource(model->index(id, 1)));
            }
        });
        actions->addStretch();
        layout->insertLayout(1, actions);
        connect(addItem, &QPushButton::clicked, page, [this, selected, model, proxy, grid, search] {
            const int id = showCopyItemDialog(this, *project_, *model, *selected);
            if (id >= 0) {
                search->clear();
                grid->setCurrentIndex(proxy->mapFromSource(model->index(id, 1)));
            }
        });
    }
    if (table == Table::Consumables && project_->hasConsumableData()) {
        auto actions = new QHBoxLayout;
        newConsumable = new QPushButton("New consumable…");
        newConsumable->setObjectName("newConsumable");
        newConsumable->setToolTip(
            "Create a new custom consumable (IDs 45-254) with a starter Heal 100 HP effect, "
            "100 Goth price, and Heal Leaf icon.");
        addConsumable = new QPushButton("Copy consumable…");
        addConsumable->setObjectName("addConsumable");
        addConsumable->setToolTip(
            "Create a new consumable ID copying the selected consumable's fields, effect tree, "
            "description, and icon.");
        renameConsumable = new QPushButton("Rename consumable…");
        renameConsumable->setObjectName("consumablesRename");
        renameConsumable->setToolTip("Change the selected consumable's in-game name and font.");
        deleteRecord = new QPushButton("Delete consumable");
        deleteRecord->setObjectName("deleteConsumable");
        actions->addWidget(newConsumable);
        actions->addWidget(addConsumable);
        actions->addWidget(renameConsumable);
        actions->addWidget(deleteRecord);
        actions->addStretch();
        layout->insertLayout(1, actions);
        connect(newConsumable, &QPushButton::clicked, page, [this, model, proxy, grid, search] {
            const int id = showNewConsumableDialog(this, *model);
            if (id >= 0) {
                search->clear();
                grid->setCurrentIndex(proxy->mapFromSource(model->index(id, 1)));
            }
        });
        connect(addConsumable, &QPushButton::clicked, page, [this, selected, model, proxy, grid, search] {
            const int id = showCopyConsumableDialog(this, *project_, *model, *selected);
            if (id >= 0) {
                search->clear();
                grid->setCurrentIndex(proxy->mapFromSource(model->index(id, 1)));
            }
        });
        connect(renameConsumable, &QPushButton::clicked, page, [this, selected, model, proxy, grid, search] {
            const int id = *selected;
            if (!showRenameConsumableDialog(this, *project_, *model, id))
                return;
            auto index = proxy->mapFromSource(model->index(id, 1));
            if (!index.isValid()) {
                search->clear();
                index = proxy->mapFromSource(model->index(id, 1));
            }
            grid->setCurrentIndex(index);
            grid->scrollTo(index);
        });
        connect(deleteRecord, &QPushButton::clicked, page, [this, selected] {
            if (*selected >= 45)
                deleteCustomEntry(this, project_.get(), undo_, "consumables", *selected);
        });
    }
    auto editors = std::make_shared<QVector<ValueEditor *>>();
    QLabel *datedPriceNote = nullptr;
    QLabel *zeroPriceNote = nullptr;
    QLabel *equipTypeImpactNote = nullptr;
    QLabel *multiWeaponNote = nullptr;
    QLabel *unitSizeNote = nullptr;
    QLabel *itemGrowthHpLabel = nullptr;
    QLabel *itemGrowthStrLabel = nullptr;
    QLabel *itemGrowthNote = nullptr;
    QLabel *virtueBaneNote = nullptr;
    QLabel *itemElementResCue = nullptr;
    QLabel *defaultClassHelp = nullptr;
    QLabel *classAttacksNote = nullptr;
    QLabel *classEquipmentReachNote = nullptr;
    QComboBox *equipmentLocks = nullptr;
    int equipmentLocksField = -1;
    QMap<QString, QFormLayout *> groups;
    for (int n = 0; n < fields(table).size(); ++n) {
        if (table == Table::Consumables) {
            editors->push_back(nullptr);
            continue;
        }
        const auto &f = fields(table)[n];
        if (!groups.contains(f.group)) {
            auto body = new QWidget;
            auto form = new QFormLayout(body);
            form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
            auto scroll = new QScrollArea;
            scroll->setWidgetResizable(true);
            scroll->setWidget(body);
            addInspectorPage(scroll, f.group);
            groups[f.group] = form;
        }
        if (f.offset < 4 && ((table == Table::Classes && project_->hasClassData()) ||
                             (table == Table::Items && project_->hasItemData()))) {
            if (!f.offset)
                groups[f.group]->addRow("Name address", new QLabel("Automatic — allocated during ROM export"));
            grid->setColumnHidden(n + 2, true);
            editors->push_back(nullptr);
            continue;
        }
        if (f.key == "fixedEquipment") {
            equipmentLocksField = n;
            equipmentLocks = new QComboBox;
            equipmentLocks->setObjectName("fixedEquipmentLocks");
            equipmentLocks->setMinimumContentsLength(18);
            equipmentLocks->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            const QStringList slotNames{"Weapon", "Body armor", "Off-hand", "Head / accessory"};
            for (int mask = 0; mask < 16; ++mask) {
                QStringList locked;
                for (int slot = 0; slot < slotNames.size(); ++slot)
                    if (mask & (1 << slot))
                        locked << slotNames[slot];
                equipmentLocks->addItem(
                    mask == 0 ? "No slots locked" : mask == 15 ? "All slots locked" : locked.join(" + "),
                    mask);
            }
            groups[f.group]->addRow("Locked equipment slots", equipmentLocks);
            auto help = new QLabel("The player cannot replace the standard equipment in these slots. "
                                   "For example, Soldier locks Weapon + Body armor, keeping its Short Spear "
                                   "and Half Armor. Equipment type restrictions still apply to unlocked slots.");
            help->setWordWrap(true);
            groups[f.group]->addRow(help);
            connect(equipmentLocks, &QComboBox::activated, page, [selected, model, n, equipmentLocks] {
                if (*selected < 0)
                    return;
                const int before = model->index(*selected, n + 2).data(Qt::EditRole).toInt();
                // The control changes only the four known slot bits.
                model->setData(model->index(*selected, n + 2),
                               (before & ~15) | equipmentLocks->currentData().toInt(), Qt::EditRole);
            });
            editors->push_back(nullptr);
            continue;
        }
        auto editor = new ValueEditor(f, project_->catalog(), [model, selected, n](int value) {
            if (*selected >= 0)
                model->setData(model->index(*selected, n + 2), value, Qt::EditRole);
        });
        if (table == Table::Classes && f.key == "moveType" && !project_->rom().revision()) {
            editor->setObjectName("classMovementType");
            editor->setCreateChoice("New movement type…", [this, model, selected, page] {
                if (*selected < 0)
                    return;
                const int copyFrom = u8(project_->record(Table::Classes, *selected).bytes, 44);
                if (auto request = requestMovementType(page, *project_, copyFrom))
                    model->createMovementType(request->name, request->copyFrom, request->baseSpeed, *selected);
            });
        }
        editor->setEnabled(false);
        if (table == Table::Items && f.key == "combatLuck")
            editor->setToolTip("Combat-only LCK modifier (adds to battle damage and hit chance; does not change stat-screen LCK).");
        editors->push_back(editor);
        if (table == Table::Items && (f.key == "growthHpStr" || f.key == "growthUnknown")) {
            auto *lbl = new QLabel(f.label);
            if (f.key == "growthHpStr") {
                itemGrowthHpLabel = lbl;
                lbl->setObjectName("itemGrowthHpLabel");
            } else {
                itemGrowthStrLabel = lbl;
                lbl->setObjectName("itemGrowthStrLabel");
            }
            groups[f.group]->addRow(lbl, editor);
        } else {
            groups[f.group]->addRow(f.label, editor);
        }
        if (table == Table::Items && f.key == "equipType") {
            auto info = new QLabel;
            equipTypeImpactNote = info;
            info->setObjectName("itemEquipTypeImpactNote");
            info->setWordWrap(true);
            info->hide();
            groups[f.group]->addRow(info);
        }
        if (table == Table::Items && f.key == "price") {
            auto info = new QLabel("Annihilation’s shop price depends on the campaign date. Check it in Shops → Purchase preview.");
            datedPriceNote = info;
            info->setObjectName("datedShopPriceNote");
            info->setWordWrap(true);
            groups[f.group]->addRow(info);
            auto zero = new QLabel("Warning: 0 Goth items crash the game if stocked in a shop (divide by zero).");
            zeroPriceNote = zero;
            zero->setObjectName("zeroShopPriceWarning");
            zero->setWordWrap(true);
            zero->setStyleSheet("color: #c62828; font-weight: 600;");
            zero->hide();
            groups[f.group]->addRow(zero);
        }
        if (table == Table::Classes && f.key == "unitSize") {
            auto info = new QLabel;
            unitSizeNote = info;
            info->setObjectName("classUnitSizeNote");
            info->setWordWrap(true);
            info->hide();
            groups[f.group]->addRow(info);
        }
        if (table == Table::Classes && f.key == "equipment3") {
            auto info = new QLabel;
            multiWeaponNote = info;
            info->setObjectName("classMultiWeaponNote");
            info->setWordWrap(true);
            info->setStyleSheet("color: #b45309; font-weight: 600;");
            info->hide();
            groups[f.group]->addRow(info);
        }
        if (table == Table::Items && f.key == "grade") {
            auto help = new QLabel(
                "0 blocks selection in the Equip menu (used by special default gear). "
                "Retail examples: Sonic Blade 0, Short Sword 1, Ji'ylga's Bow 10. "
                "Positive values appear to behave alike; new items default to 1.");
            help->setWordWrap(true);
            groups[f.group]->addRow(help);
        }
        if (f.key == "classCopyMatch") {
            auto help = new QLabel;
            defaultClassHelp = help;
            help->setObjectName("defaultCurrentClassHelp");
            help->setTextFormat(Qt::RichText);
            help->setWordWrap(true);
            help->setTextInteractionFlags(Qt::TextSelectableByMouse);
            groups[f.group]->addRow(help);
        }
        if (f.choices == "ACTION_NAMES") {
            auto edit = new QPushButton("Description…");
            edit->setObjectName(f.key + "Description");
            editor->layout()->addWidget(edit);
            actionDescriptions->insert(n, edit);
            connect(edit, &QPushButton::clicked, page, [this, page, actionId, n] {
                editDescription(page, project_.get(), undo_, "actions", actionId(n),
                                [this] { updateStatus(); });
            });
        }
    }
    QComboBox *weaponStatus = nullptr;
    QLabel *weaponStatusHelp = nullptr;
    if (table == Table::Items) {
        weaponStatus = new QComboBox;
        weaponStatus->setObjectName("weaponStatusOnHit");
        for (int value : {0, WeaponStatus::poison, 2, 4, 8, WeaponStatus::powerUp, WeaponStatus::powerDown})
            weaponStatus->addItem(WeaponStatus::name(value), value);
        weaponStatusHelp = new QLabel;
        weaponStatusHelp->setObjectName("weaponStatusHelp");
        weaponStatusHelp->setWordWrap(true);
        groups["Stats"]->insertRow(0, "Status effect on hit", weaponStatus);
        groups["Stats"]->insertRow(1, weaponStatusHelp);
        connect(weaponStatus, &QComboBox::activated, page, [model, selected, weaponStatus] {
            if (*selected < 1)
                return;
            model->setData(model->index(*selected, model->weaponStatusColumn()),
                           weaponStatus->currentData(), Qt::EditRole);
        });
        if (groups.contains("Growth")) {
            itemGrowthNote = new QLabel;
            itemGrowthNote->setObjectName("itemGrowthBugfixNote");
            itemGrowthNote->setWordWrap(true);
            groups["Growth"]->addRow(itemGrowthNote);
        }
        if (groups.contains("Resistance")) {
            virtueBaneNote = new QLabel;
            virtueBaneNote->setObjectName("itemVirtueBaneNote");
            virtueBaneNote->setWordWrap(true);
            virtueBaneNote->hide();
            groups["Resistance"]->insertRow(0, virtueBaneNote);
            itemElementResCue = new QLabel;
            itemElementResCue->setObjectName("itemElementResCue");
            itemElementResCue->setWordWrap(true);
            itemElementResCue->hide();
            groups["Resistance"]->insertRow(1, itemElementResCue);
        }
    }
    QLabel *classIdentityBugfixNote = nullptr;
    if (table == Table::Classes && groups.contains("Equipment")) {
        classEquipmentReachNote = new QLabel;
        classEquipmentReachNote->setObjectName("classEquipmentReachNote");
        classEquipmentReachNote->setWordWrap(true);
        classEquipmentReachNote->hide();
        groups["Equipment"]->addRow(classEquipmentReachNote);
    }
    if (table == Table::Classes && groups.contains("Attacks")) {
        classAttacksNote = new QLabel;
        classAttacksNote->setObjectName("classAttacksBugfixNote");
        classAttacksNote->setWordWrap(true);
        groups["Attacks"]->addRow(classAttacksNote);
    }
    if (table == Table::Classes && groups.contains("Identity")) {
        classIdentityBugfixNote = new QLabel;
        classIdentityBugfixNote->setObjectName("classIdentityBugfixNote");
        classIdentityBugfixNote->setWordWrap(true);
        classIdentityBugfixNote->hide();
        groups["Identity"]->addRow(classIdentityBugfixNote);
    }
    LeaderAffinityEditor *leaderAffinity = nullptr;
    if (table == Table::Classes && groups.contains("Combat")) {
        leaderAffinity = new LeaderAffinityEditor(project_.get(), undo_, [this] { updateStatus(); });
        groups["Combat"]->addRow(leaderAffinity);
    }
    ClassDayNightWidget *classDayNight = nullptr;
    if (table == Table::Classes && project_->capabilities().fullRebuild && groups.contains("Identity")) {
        classDayNight = new ClassDayNightWidget(
            project_.get(), undo_, [this] { updateStatus(); },
            [this](int targetClassId) {
                navigateTo({"classes", targetClassId, -1, "section:Identity"});
            });
        groups["Identity"]->addRow(classDayNight);
    }
    QLabel *uniqueName = nullptr;
    QPushButton *choosePersonalName = nullptr;
    if (table == Table::Classes && project_->hasClassData()) {
        uniqueName = new QLabel;
        uniqueName->setObjectName("classUniqueName");
        auto row = new QWidget;
        auto line = new QHBoxLayout(row);
        line->setContentsMargins(0, 0, 0, 0);
        line->addWidget(uniqueName, 1);
        choosePersonalName = new QPushButton("Choose…");
        choosePersonalName->setObjectName("choosePersonalName");
        line->addWidget(choosePersonalName);
        groups["Identity"]->insertRow(0, "Unique Name", row);
        auto help = new QLabel("Sets the personal name given to newly created characters using this identity class.");
        help->setWordWrap(true);
        groups["Identity"]->insertRow(1, help);
        connect(choosePersonalName, &QPushButton::clicked, page, [this, page, selected, model] {
            if (*selected < 0)
                return;
            if (const auto choice = pickPersonalName(page, *project_, *selected))
                model->setPersonalName(*selected, choice->id, choice->newName);
        });
    }
    PromotionEditor *promotion = nullptr;
    ConsumableEditor *effects = nullptr;
    if (table == Table::Consumables) {
        if (project_->consumableEffects()) {
            effects = new ConsumableEditor(project_.get(), undo_, [this] { updateStatus(); });
            connect(advancedConsumables, &QCheckBox::toggled, effects, &ConsumableEditor::setAdvancedVisible);
            auto scroll = new QScrollArea;
            scroll->setWidgetResizable(true);
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setWidget(effects);
            addInspectorPage(scroll, "Effects");
        } else {
            auto unavailable = new QLabel("Effect editing is unavailable for this ROM.");
            unavailable->setWordWrap(true);
            unavailable->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            addInspectorPage(unavailable, "Effects");
        }
    }
    if (table == Table::Classes) {
        promotion = new PromotionEditor(project_.get(), undo_, [this] { updateStatus(); }, nullptr, true);
        connect(promotion, &PromotionEditor::promotionClassRequested, this, [this, promotion](int id) {
            navigateTo({"classes", id, -1, "section:Promotion"});
            promotion->showOwnEntry();
        });
        connect(promotion, &PromotionEditor::editFamilyIconRequested, this,
                [this](int family, int icon, bool create) {
                    navigateTo({"categoryIcon", icon, family, create ? "create" : "family"});
                });
        auto scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setWidget(promotion);
        addInspectorPage(scroll, "Promotion");
    }
    auto refresh = [this, table, selected, editors, datedPriceNote, zeroPriceNote, equipTypeImpactNote,
                    multiWeaponNote, unitSizeNote, itemGrowthHpLabel, itemGrowthStrLabel, itemGrowthNote,
                    virtueBaneNote, itemElementResCue, defaultClassHelp, classAttacksNote,
                    classEquipmentReachNote, classIdentityBugfixNote, promotion,
                    effects, model, addClass, newClass, addItem, newItem, renameClass, renameItem,
                    addConsumable, newConsumable,
                    renameConsumable, description, actionDescriptions, actionId, setup, weaponStatus,
                    weaponStatusHelp, equipmentLocks, equipmentLocksField, leaderAffinity, classDayNight,
                    uniqueName, choosePersonalName, deleteRecord, editIcon] {
        if (itemGrowthHpLabel && itemGrowthStrLabel) {
            const bool fix21 = bugfixOn(project_.get(), "equipment_str_growth_bonus");
            itemGrowthHpLabel->setText(fix21 ? "HP growth" : "HP and STR growth (vanilla bug)");
            itemGrowthStrLabel->setText(fix21 ? "STR growth" : "STR growth (unused in vanilla)");
            if (itemGrowthNote) {
                setBugfixNote(
                    itemGrowthNote, fix21,
                    QString("%1 active: HP growth (byte 0x10) and STR growth (byte 0x11) apply independently on level-up.")
                        .arg(bugfixLink("equipment_str_growth_bonus", "Bugfix 2.1")),
                    QString("Vanilla bug: byte 0x10 (HP growth) adds to BOTH HP and STR on level-up, "
                            "while byte 0x11 (STR growth) is ignored. Enable Bugfix 2.1 in %1 to split them cleanly.")
                        .arg(bugfixLink("equipment_str_growth_bonus")));
            }
        }
        if (virtueBaneNote) {
            const bool affectedItem = (*selected == 268 || *selected == 270 || *selected == 271) &&
                                      *selected < project_->records(Table::Items).size();
            if (affectedItem) {
                const bool fix35 = bugfixOn(project_.get(), "fix_class_accessory_virtue_bane_resists");
                const auto &rec = project_->record(Table::Items, *selected);
                const int curV = u8(rec.bytes, 17), curB = u8(rec.bytes, 18);
                const bool editedVB =
                    rec.original.size() > 18 &&
                    (curV != u8(rec.original, 17) || curB != u8(rec.original, 18));
                if (fix35 && editedVB) {
                    setBugfixNote(
                        virtueBaneNote, false, {},
                        QString("Warning: %1 is ON and automatically swaps Virtue and Bane "
                                "resistance at export for this item (ID %2). Because you also edited "
                                "Virtue/Bane here (%3 / %4), disable Bugfix 3.5 or verify you are not "
                                "double-swapping.")
                            .arg(bugfixLink("fix_class_accessory_virtue_bane_resists", "Bugfix 3.5"))
                            .arg(*selected)
                            .arg(curV)
                            .arg(curB),
                        true);
                } else if (fix35) {
                    setBugfixNote(
                        virtueBaneNote, true,
                        QString("%1: at export, Virtue (%2) and Bane (%3) resistances "
                                "swap to Virtue %3 / Bane %2 to correct the vanilla inversion.")
                            .arg(bugfixLink("fix_class_accessory_virtue_bane_resists", "Bugfix 3.5 active"))
                            .arg(curV)
                            .arg(curB),
                        {});
                } else {
                    setBugfixNote(
                        virtueBaneNote, false, {},
                        QString("Vanilla inversion: this item's Virtue (%1) and Bane (%2) resistances "
                                "are swapped in the retail ROM. Enable Bugfix 3.5 in %3 "
                                "or edit them directly here.")
                            .arg(curV)
                            .arg(curB)
                            .arg(bugfixLink("fix_class_accessory_virtue_bane_resists")));
                }
                virtueBaneNote->show();
            } else {
                virtueBaneNote->clear();
                virtueBaneNote->hide();
            }
        }
        if (itemElementResCue) {
            if (table == Table::Items && *selected >= 1 &&
                *selected < project_->records(Table::Items).size()) {
                const auto &rec = project_->record(Table::Items, *selected);
                const int elem = u8(rec.bytes, 5);
                if (elem >= 1 && elem <= 6) {
                    static const char *const elemNames[] = {"", "Wind", "Fire", "Earth", "Water", "Virtue", "Bane"};
                    static const int oppElem[] = {0, 3, 4, 1, 2, 6, 5};
                    const int opp = oppElem[elem];
                    const int sameRes = static_cast<qint8>(rec.bytes[17 + elem]);
                    const int oppRes = static_cast<qint8>(rec.bytes[17 + opp]);
                    const QString eName = QString::fromLatin1(elemNames[elem]);
                    const QString oName = QString::fromLatin1(elemNames[opp]);
                    const bool inverted = (sameRes > 0 && oppRes <= 0) || (sameRes >= 0 && oppRes < 0);
                    if (inverted) {
                        const auto fmt = [](int v) { return v > 0 ? QString("+%1").arg(v) : QString::number(v); };
                        itemElementResCue->setStyleSheet("color: #8c5300; font-weight: 600;");
                        itemElementResCue->setText(
                            QString("Notice: %1 item has inverted elemental resistances (%1 %2 / %3 %4). "
                                    "Standard OB64 convention for %1 items is -%1 / +%3 (resists the opposing element).")
                                .arg(eName, fmt(sameRes), oName, fmt(oppRes)));
                    } else {
                        itemElementResCue->setStyleSheet("color: #6a5233;");
                        itemElementResCue->setText(
                            QString("%1 item · Standard OB64 convention: -%1 / +%2 (resists the opposing element).")
                                .arg(eName, oName));
                    }
                    itemElementResCue->show();
                } else {
                    itemElementResCue->clear();
                    itemElementResCue->hide();
                }
            } else {
                itemElementResCue->clear();
                itemElementResCue->hide();
            }
        }
        if (classEquipmentReachNote) {
            const auto unreachable = unreachableClassDefaultEquipment(project_.get(), *selected);
            if (!unreachable.isEmpty()) {
                classEquipmentReachNote->setStyleSheet("color: #8c5300; font-weight: 600;");
                classEquipmentReachNote->setText(
                    QString("Reachability notice: default equipment %1 is not found in any shop, "
                            "buried treasure, enemy drop, or neutral encounter reward. Make sure "
                            "players can obtain it (or grant it via a story event), or Class Change "
                            "auto-purchase may be blocked.")
                        .arg(unreachable.join(", ")));
                classEquipmentReachNote->show();
            } else {
                classEquipmentReachNote->clear();
                classEquipmentReachNote->hide();
            }
        }
        if (defaultClassHelp) {
            installBugfixLinkHandler(defaultClassHelp);
            const bool fix22 = bugfixOn(project_.get(), "vad_unique_class_level_up_growth");
            const QString growthLine =
                fix22 ? QString("<b>%1 active:</b> ordinary level-up growth reads from the primary "
                                "identity class record rather than vanilla's secondary-class lookup.")
                            .arg(bugfixLink("vad_unique_class_level_up_growth", "Bugfix 2.2"))
                      : QString("Ordinary level-up growth comes directly from the current class (see %1 for unique primary-class growths).")
                            .arg(bugfixLink("vad_unique_class_level_up_growth", "Bugfix 2.2"));
            defaultClassHelp->setText(
                "<p><b>Default class and identity anchor</b><br>"
                "Sets the current class used when a character is created.</p>"
                "<p>A nonzero value also keeps the character's original class identity during manual class "
                "changes. Only their current class changes. With <b>0 - Same as this class</b>, new characters "
                "start in this class, but a later manual class change replaces both class IDs.</p>"
                "<p><b>Asnabel example (IDs in hex)</b><br>"
                "<b>76</b> is Asnabel's special Berserker class record. The standard Berserker class "
                "is <b>06</b>. His identity stays tied to his special record.<br>"
                "Starts as Berserker: identity <b>76</b>, current class <b>76</b>.<br>"
                "Changes to Knight: identity <b>76</b>, current class <b>05</b>.<br>"
                "Returns to Berserker: his existing class-menu mapping restores current class <b>76</b>.</p>"
                "<p>When current class matches this setting, supported class and appearance lookups use "
                "this class's own record; otherwise they use the current class. " +
                growthLine +
                "</p><p>Changing this default does not rewrite existing characters' stored class IDs.</p>");
        }
        if (classIdentityBugfixNote) {
            QStringList idNotes;
            if (table == Table::Classes && bugfixAvailable(project_.get()) && *selected >= 1 &&
                *selected < project_->records(Table::Classes).size()) {
                const auto &rec = project_->record(Table::Classes, *selected);
                const QString cname = rec.name.simplified();
                if (*selected == 38 || cname.compare("Princess", Qt::CaseInsensitive) == 0) {
                    const bool fix23 = bugfixOn(project_.get(), "princess_bonus_action_persistence");
                    idNotes << (fix23
                                    ? QString("%1 active: Princess +1 action aura persists cleanly in Round 2+ and mid-battle class changes.")
                                          .arg(bugfixLink("princess_bonus_action_persistence", "Bugfix 2.3"))
                                    : QString("Vanilla note: Princess +1 action aura has Round 2+ and mid-battle class-change quirks unless %1 is enabled.")
                                          .arg(bugfixLink("princess_bonus_action_persistence", "Bugfix 2.3")));
                }
                if (*selected == 60 || cname.contains("Cockatrice", Qt::CaseInsensitive) ||
                    cname.contains("Golem", Qt::CaseInsensitive)) {
                    const bool fix29 = bugfixOn(project_.get(), "cockatrice_petrify_and_melee_golem_transform");
                    idNotes << (fix29
                                    ? QString("%1 active: Cockatrice petrify and melee petrify-weapon Golem transforms apply cleanly.")
                                          .arg(bugfixLink("cockatrice_petrify_and_melee_golem_transform", "Bugfix 2.9"))
                                    : QString("Vanilla note: Cockatrice petrification and melee petrify Golem transforms have bugs unless %1 is enabled.")
                                          .arg(bugfixLink("cockatrice_petrify_and_melee_golem_transform", "Bugfix 2.9")));
                }
                const int eq0 = rec.bytes.size() >= 48 ? u16(rec.bytes, 46) : 1;
                if (eq0 == 0 && (cname.contains("Wizard", Qt::CaseInsensitive) ||
                                 cname.contains("Witch", Qt::CaseInsensitive) ||
                                 cname.contains("Sorceress", Qt::CaseInsensitive) ||
                                 cname.contains("Siren", Qt::CaseInsensitive) ||
                                 cname.contains("Lich", Qt::CaseInsensitive) ||
                                 cname.contains("Cleric", Qt::CaseInsensitive) ||
                                 cname.contains("Priest", Qt::CaseInsensitive) ||
                                 cname.contains("Enchanter", Qt::CaseInsensitive))) {
                    const bool fix32 = bugfixOn(project_.get(), "fix_unarmed_spellcaster_oob_weapon_synergy");
                    idNotes << (fix32
                                    ? QString("%1 active: unarmed spellcasters no longer read out-of-bounds weapon synergy.")
                                          .arg(bugfixLink("fix_unarmed_spellcaster_oob_weapon_synergy", "Bugfix 3.2"))
                                    : QString("Vanilla note: unarmed spellcasters read out-of-bounds weapon synergy unless %1 is enabled.")
                                          .arg(bugfixLink("fix_unarmed_spellcaster_oob_weapon_synergy", "Bugfix 3.2")));
                }
            }
            if (!idNotes.isEmpty()) {
                setBugfixNote(classIdentityBugfixNote, false, {}, idNotes.join("<br>"));
                classIdentityBugfixNote->show();
            } else {
                classIdentityBugfixNote->clear();
                classIdentityBugfixNote->hide();
            }
        }
        if (classAttacksNote) {
            const bool fix51 = bugfixOn(project_.get(), "middle_row_attack_primary_class_lookup");
            const bool fix418 = bugfixOn(project_.get(), "attack_label_all_equipment_slots");
            const bool highAtk = project_->tools() && project_->tools()->highAttack().enabled();
            bool hasHighCount = false;
            if (*selected >= 1 && *selected < project_->records(Table::Classes).size()) {
                const auto &bytes = project_->record(Table::Classes, *selected).bytes;
                for (int off : {56, 58, 60}) {
                    const int cnt = u8(bytes, off);
                    if (cnt >= 4 && cnt != 255)
                        hasHighCount = true;
                }
            }
            QStringList parts;
            parts << (fix51
                          ? QString("%1 active: Middle-row attack lookup and UI display cleanly use the Middle attack and count.")
                                .arg(bugfixLink("middle_row_attack_primary_class_lookup", "Bugfix 5.1"))
                          : QString("Vanilla note: Middle-row attacks have lookup/display quirks unless Bugfix 5.1 is enabled in %1.")
                                .arg(bugfixLink("middle_row_attack_primary_class_lookup")));
            if (!fix418 && bugfixAvailable(project_.get())) {
                parts << QString("Banner palette note: Battle name banners only check equipment slot 0 unless %1 is enabled.")
                             .arg(bugfixLink("attack_label_all_equipment_slots", "Bugfix 4.18"));
            }
            if (hasHighCount && !highAtk) {
                parts << QString("Warning: An attack count of 4 or higher can overflow the vanilla 2 KiB "
                                 "battle command stream and freeze battles. Enable High Attack in %1 "
                                 "to expand the battle stream safely (works in 4 MiB and 8 MiB).")
                             .arg(toolLink("highAttack"));
                setBugfixNote(classAttacksNote, false, {}, parts.join("<br>"), true);
            } else {
                setBugfixNote(classAttacksNote, fix51 && fix418, parts.join("<br>"), parts.join("<br>"));
            }
        }
        if (datedPriceNote)
            datedPriceNote->setVisible(*selected == 250);
        if (zeroPriceNote) {
            const bool showZero = *selected >= 1 && *selected != 250 &&
                                  *selected < project_->records(Table::Items).size() &&
                                  u16(project_->record(Table::Items, *selected).bytes, 8) == 0;
            zeroPriceNote->setVisible(showZero);
        }
        if (equipTypeImpactNote) {
            if (*selected >= 1 && *selected < project_->records(Table::Items).size()) {
                QStringList users;
                for (const auto &cls : project_->records(Table::Classes)) {
                    if (cls.id <= 0 || project_->contentDeleted("classes", cls.id))
                        continue;
                    bool matched = false;
                    for (int slot = 0; slot < 4; ++slot)
                        if (u16(cls.bytes, 46 + slot * 2) == quint16(*selected))
                            matched = true;
                    if (matched)
                        users << cls.name.simplified();
                }
                if (users.isEmpty()) {
                    equipTypeImpactNote->clear();
                    equipTypeImpactNote->hide();
                } else {
                    const int total = int(users.size());
                    const QString summary = total > 6
                        ? users.mid(0, 6).join(", ") + QString(", and %1 more").arg(total - 6)
                        : users.join(", ");
                    const auto &rec = project_->record(Table::Items, *selected);
                    const int origType = u8(rec.original, ItemData::equipmentTypeOffset);
                    const int curType = u8(rec.bytes, ItemData::equipmentTypeOffset);
                    const auto typeNames = project_->catalog()["EQUIP_TYPES"].toObject();
                    auto typeName = [&](int t) {
                        const auto n = typeNames[QString::number(t)].toString();
                        return n.isEmpty() ? QString("Type %1").arg(t) : n;
                    };
                    if (curType != origType) {
                        equipTypeImpactNote->setStyleSheet("color: #c62828; font-weight: 600;");
                        equipTypeImpactNote->setText(
                            QString("Warning: Equipment type changed from %1 to %2. This changes "
                                    "the allowed gear category for %3 class(es) that equip this "
                                    "item by default: %4.")
                                .arg(typeName(origType), typeName(curType))
                                .arg(total)
                                .arg(summary));
                    } else {
                        equipTypeImpactNote->setStyleSheet("");
                        equipTypeImpactNote->setText(
                            QString("Default gear for %1 class(es) (%2). Changing Equipment type "
                                    "changes what those classes can equip in that slot.")
                                .arg(total)
                                .arg(summary));
                    }
                    equipTypeImpactNote->show();
                }
            } else {
                equipTypeImpactNote->clear();
                equipTypeImpactNote->hide();
            }
        }
        if (unitSizeNote) {
            if (*selected >= 1 && *selected < project_->records(Table::Classes).size()) {
                const auto &cls = project_->record(Table::Classes, *selected).bytes;
                const int unitSize = cls.size() > 4 ? u8(cls, 4) : 1;
                if (unitSize == 0) {
                    if (*selected == 1) {
                        unitSizeNote->setStyleSheet(QString{});
                        unitSizeNote->setText(
                            "Size 0 (Soldier): gives 0.8x enemy XP when defeated. Real Soldier "
                            "squad behavior (group of up to 3 sharing a tile, 50% ATK/HP scaling, "
                            "auto-promotion) is driven by Soldier unit slots (character ID >= 100) "
                            "and Class 1, not this Size byte.");
                    } else {
                        unitSizeNote->setStyleSheet("color: #b45309; font-weight: 600;");
                        unitSizeNote->setText(
                            "Warning: Size 0 (Soldier) on a non-Soldier class causes invisible "
                            "formation icons on the World Map, Stage Map, Battle, and Site "
                            "Reorganize screens, a corrupted Church recovery icon, and "
                            "formation/exchange glitches during stages. It does not turn this "
                            "class into a 3-man Soldier group. Use Size 1 (Regular) or Size 2 "
                            "(Large) instead.");
                    }
                    unitSizeNote->show();
                } else {
                    unitSizeNote->clear();
                    unitSizeNote->hide();
                }
            } else {
                unitSizeNote->clear();
                unitSizeNote->hide();
            }
        }
        if (multiWeaponNote) {
            if (*selected >= 1 && *selected < project_->records(Table::Classes).size()) {
                static const char *const slotLabels[] = {"Weapon", "Body", "Off-hand", "Head"};
                const auto &cls = project_->record(Table::Classes, *selected).bytes;
                const auto &items = project_->records(Table::Items);
                QStringList weaponSlots;
                for (int slot = 0; slot < 4; ++slot) {
                    const int itemId = u16(cls, 46 + slot * 2);
                    if (itemId >= 1 && itemId < items.size() &&
                        WeaponStatus::isWeapon(items[itemId].bytes)) {
                        weaponSlots << QString("%1 (%2)")
                                           .arg(slotLabels[slot], items[itemId].name.simplified());
                    }
                }
                if (weaponSlots.size() >= 2) {
                    multiWeaponNote->setText(
                        QString("Note: Multiple weapon slots equipped (%1). In battle, OB64 uses "
                                "only the first weapon slot (%2) for attack element and "
                                "status-on-hit effects; later weapon slots still grant stats and "
                                "resistances, but their element and status-on-hit will not apply.")
                            .arg(weaponSlots.join(", "), weaponSlots.first()));
                    multiWeaponNote->show();
                } else {
                    multiWeaponNote->clear();
                    multiWeaponNote->hide();
                }
            } else {
                multiWeaponNote->clear();
                multiWeaponNote->hide();
            }
        }
        if (deleteRecord) {
            const int minCustom = table == Table::Classes ? 165 : table == Table::Items ? 278 : 45;
            deleteRecord->setEnabled(*selected >= minCustom &&
                                     !project_->contentDeleted(tableKey(table), *selected));
        }
        if (newItem)
            newItem->setEnabled(project_->nextContentId("items", model->rowCount()) < ItemData::maximumCount);
        if (newConsumable)
            newConsumable->setEnabled(project_->nextContentId("consumables", model->rowCount()) <
                                      ConsumableData::maximumCount);
        if (*selected >= model->rowCount())
            *selected = -1;
        if (editIcon)
            editIcon->setEnabled(*selected > 0 && !project_->contentDeleted(tableKey(table), *selected));
        if (renameConsumable)
            renameConsumable->setEnabled(
                *selected >= 1 &&
                *selected < (project_->hasConsumableData() ? model->rowCount() : 45) &&
                !project_->contentDeleted("consumables", *selected));
        if (addConsumable)
            addConsumable->setEnabled(
                *selected >= 1 &&
                !project_->contentDeleted("consumables", *selected) &&
                project_->nextContentId("consumables", model->rowCount()) <
                    ConsumableData::maximumCount);
        if (uniqueName) {
            const auto names = project_->personalNames();
            const int id = *selected >= 0 ? names.assignment(*selected) : -1;
            uniqueName->setText(*selected < 0 ? QString() : id < 0 ? "Random name" : decodeText(names.names()[id]));
            choosePersonalName->setEnabled(*selected >= 0);
        }
        if (setup)
            setup->selectClass(*selected);
        if (leaderAffinity)
            leaderAffinity->selectClass(*selected);
        if (classDayNight)
            classDayNight->selectClass(*selected);
        description->selectDescription(
            tableKey(table),
            *selected < 0 ? -1 : table == Table::Classes ? Project::classDescriptionIndex(*selected) : *selected);
        if (addItem)
            addItem->setEnabled(*selected >= 1 &&
                                project_->nextContentId("items", model->rowCount()) < ItemData::maximumCount);
        if (renameClass)
            renameClass->setEnabled(*selected >= 0 &&
                                    (model->flags(model->index(*selected, 1)) & Qt::ItemIsEditable));
        if (renameItem)
            renameItem->setEnabled(*selected >= 0 &&
                                   (model->flags(model->index(*selected, 1)) & Qt::ItemIsEditable));
        if (newClass)
            newClass->setEnabled(project_->nextContentId("classes", model->rowCount()) < ClassData::maximumCount);
        if (addClass)
            addClass->setEnabled(*selected >= 1 && project_->nextContentId("classes", model->rowCount()) < ClassData::maximumCount);
        if (promotion)
            promotion->selectClass(*selected);
        if (effects)
            effects->selectConsumable(*selected);
        if (equipmentLocks) {
            const QSignalBlocker blocked(equipmentLocks);
            equipmentLocks->setEnabled(
                *selected >= 0 &&
                (model->flags(model->index(*selected, equipmentLocksField + 2)) & Qt::ItemIsEditable));
            equipmentLocks->setCurrentIndex(
                *selected >= 0
                    ? equipmentLocks->findData(
                          model->index(*selected, equipmentLocksField + 2).data(Qt::EditRole).toInt() & 15)
                    : -1);
        }
        if (weaponStatus) {
            const QSignalBlocker blocked(weaponStatus);
            while (weaponStatus->count() > 7)
                weaponStatus->removeItem(7);
            const auto record = *selected >= 0 ? project_->record(Table::Items, *selected).bytes : QByteArray();
            const bool weapon = *selected >= 1 && WeaponStatus::isWeapon(record);
            const int status = record.isEmpty() ? 0 : u8(record, WeaponStatus::offset) & WeaponStatus::mask;
            if (weaponStatus->findData(status) < 0)
                weaponStatus->addItem("Existing combination: " + WeaponStatus::name(status), status);
            weaponStatus->setCurrentIndex(weaponStatus->findData(status));
            weaponStatus->setEnabled(weapon);
            weaponStatusHelp->setText(
                weapon
                    ? "Applies after a physical hit if the target survives and is not immune. No extra chance roll. "
                      "Uses the first equipped weapon; casting a spell does not apply this effect. "
                      "Poison cannot replace another ailment. Choose None to remove the on-hit status."
                    : "Select a weapon to give its physical hits a status effect. Armor and accessories do not apply on-hit effects.");
            if (weapon && (status & (WeaponStatus::powerUp | WeaponStatus::powerDown)))
                weaponStatusHelp->setText(
                    weaponStatusHelp->text() +
                    "\n\nPower Up strengthens the target you hit; Power Down weakens that target. "
                    "Repeated hits stack changes to their baseline STR, VIT, INT, MEN, AGI, DEX and Luck. "
                    "Set the strength and see examples in Rules and Balance → Status effects. "
                    "HP is unchanged; the effect lasts for this battle.");
        }
        for (int n = 0; n < editors->size(); ++n) {
            auto editor = (*editors)[n];
            if (!editor)
                continue;
            editor->setEnabled(*selected >= 0 &&
                               (model->flags(model->index(*selected, n + 2)) & Qt::ItemIsEditable));
            editor->setChoices(project_->catalog());
            if (*selected >= 0)
                editor->setValue(project_->value(table, *selected, n));
        }
        for (auto it = actionDescriptions->cbegin(); it != actionDescriptions->cend(); ++it) {
            const int id = actionId(it.key());
            const bool valid = project_->textBanks().contains("actions") && id >= 0 &&
                               id < project_->textBanks()["actions"].entries.size();
            it.value()->setEnabled(valid);
            it.value()->setToolTip(
                valid
                    ? QString("Edit action %1 · %2. Shared by every class using this action.")
                          .arg(id)
                          .arg(project_->catalog()["ACTION_NAMES"].toObject()[QString::number(id)].toString())
                    : "This action has no description record.");
        }
    };
    connect(grid->selectionModel(), &QItemSelectionModel::currentRowChanged, page,
            [proxy, selected, refresh](const QModelIndex &current) {
                *selected = current.isValid() ? proxy->mapToSource(current).row() : -1;
                refresh();
            });
    connect(search, &QLineEdit::textChanged, proxy, &QSortFilterProxyModel::setFilterFixedString);
    auto position = std::make_shared<QPoint>();
    auto selectedBeforeReset = std::make_shared<int>(-1);
    connect(model, &RecordModel::aboutToReplace, page, [selectedBeforeReset, selected, position, grid] {
        *selectedBeforeReset = *selected;
        *position = {grid->horizontalScrollBar()->value(), grid->verticalScrollBar()->value()};
    });
    connect(model, &RecordModel::replaced, page, [selectedBeforeReset, model, grid, proxy, position] {
        if (*selectedBeforeReset >= 0 && model->rowCount())
            grid->setCurrentIndex(proxy->mapFromSource(
                model->index(std::min(*selectedBeforeReset, model->rowCount() - 1), 1)));
        grid->doItemsLayout();
        grid->horizontalScrollBar()->setValue(position->x());
        grid->verticalScrollBar()->setValue(position->y());
    });
    connect(model, &RecordModel::edited, page, [this, refresh] {
        refresh();
        updateStatus();
    });
    const auto recordDomains = table == Table::Classes ? Domain::Classes | Domain::Items | Domain::Attacks
                             : table == Table::Items   ? Domain::Items | Domain::Classes
                                                       : Domain::Consumables | Domain::Items;
    watchProjectChanges(undo_, page, recordDomains | Domain::Names | Domain::Artwork | Domain::GameRules,
                        [model, proxy, refresh](const ProjectChangeSet &) {
                            proxy->invalidate();
                            emit model->headerDataChanged(Qt::Horizontal, 0, model->columnCount() - 1);
                            emit model->dataChanged(
                                model->index(0, 0),
                                model->index(model->rowCount() - 1, model->columnCount() - 1));
                            refresh();
                        });
    if (table != Table::Consumables) {
        const auto showColumns = [table, grid, model, sections](const QString &group) {
            for (int i = 0; i < fields(table).size(); ++i)
                grid->setColumnHidden(i + 2, !group.isEmpty() && fields(table)[i].group != group);
            if (table == Table::Items)
                grid->setColumnHidden(model->weaponStatusColumn(), !group.isEmpty() && group != "Stats");
            const auto section = sections->findText(group);
            if (section >= 0)
                sections->setCurrentIndex(section);
        };
        auto columns = new QComboBox;
        columns->setObjectName(tableKey(table) + "ColumnView");
        columns->setToolTip("Choose the columns shown for every record in the list.");
        columns->addItem("All fields", "");
        for (auto group = groups.begin(); group != groups.end(); ++group)
            columns->addItem(group.key() + " columns", group.key());
        layout->insertWidget(1, columns);
        connect(columns, &QComboBox::currentIndexChanged, page,
                [showColumns, columns] { showColumns(columns->currentData().toString()); });
        columns->setCurrentIndex(columns->findData("Stats"));
    }
    if (setup)
        sections->setCurrentIndex(sections->findText("Overview"));
    records_[tableKey(table)] = {grid, search, sections, promotion, effects, classDayNight};
    grid->selectRow(1);
    return page;
}
} // namespace lordly
