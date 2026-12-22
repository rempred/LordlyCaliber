#include "app/save_extended_tabs.h"
#include "app/save_editor.h"
#include "engine/save_document.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QVector>

namespace lordly {
namespace {

class SaveSoldiersTab final : public QWidget {
  public:
    explicit SaveSoldiersTab(SaveEditor *editor) : QWidget(editor), editor_(editor) {
        setObjectName("saveSoldiersTab");
        auto layout = new QVBoxLayout(this);
        auto top = new QHBoxLayout;
        top->addWidget(new QLabel("Reserve Soldiers:"));
        reserve_ = new QSpinBox;
        reserve_->setObjectName("saveSoldierReserve");
        reserve_->setRange(0, 99);
        reserve_->setKeyboardTracking(false);
        top->addWidget(reserve_);
        top->addSpacing(12);
        top->addWidget(new QLabel("Group Max HP:"));
        maxHp_ = new QSpinBox;
        maxHp_->setObjectName("saveSoldierMaxHp");
        maxHp_->setRange(3, 999);
        maxHp_->setKeyboardTracking(false);
        top->addWidget(maxHp_);
        top->addSpacing(12);
        showEmpty_ = new QCheckBox("Show empty group slots");
        showEmpty_->setObjectName("saveSoldierShowEmpty");
        top->addWidget(showEmpty_);
        top->addStretch();
        layout->addLayout(top);

        table_ = new QTableWidget;
        table_->setObjectName("saveSoldierGroupsTable");
        table_->setColumnCount(5);
        table_->setHorizontalHeaderLabels({"Group ID", "Squad", "Living Soldiers", "Current HP", "Status"});
        table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        table_->horizontalHeader()->setStretchLastSection(true);
        table_->setAlternatingRowColors(true);
        table_->setSelectionBehavior(QAbstractItemView::SelectRows);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        layout->addWidget(table_, 1);

        auto applyReserve = [this] {
            if (loading_ || !editor_->document())
                return;
            if (!editor_->setReserveSoldiers(reserve_->value(), maxHp_->value()))
                refresh();
        };
        connect(reserve_, &QSpinBox::valueChanged, this, applyReserve);
        connect(maxHp_, &QSpinBox::valueChanged, this, applyReserve);
        connect(showEmpty_, &QCheckBox::toggled, this, [this] { refresh(); });
        connect(editor_, &SaveEditor::refreshed, this, [this] { refresh(); });
        refresh();
    }

  private:
    void refresh() {
        loading_ = true;
        const auto &docOpt = editor_->document();
        table_->setRowCount(0);
        const bool hasDoc = docOpt.has_value();
        reserve_->setEnabled(hasDoc && docOpt->canEditUnits());
        maxHp_->setEnabled(hasDoc && docOpt->canEditUnits());
        if (!hasDoc) {
            loading_ = false;
            return;
        }
        const auto &doc = *docOpt;
        {
            const QSignalBlocker b1(reserve_), b2(maxHp_);
            reserve_->setValue(qBound(0, doc.reserveSoldiers(), 99));
            const int mhp = doc.soldierGroupMaxHp();
            maxHp_->setValue(mhp >= 3 && mhp <= 999 ? mhp : 300);
        }
        QMap<int, QString> squadByMember;
        for (const auto &unit : doc.units()) {
            for (int m : unit.members) {
                if (m >= 100 && m < 220)
                    squadByMember[m] = QString("Squad %1").arg(unit.label);
            }
        }
        const bool all = showEmpty_->isChecked();
        for (int member = 100; member < 220; ++member) {
            const int hp = doc.soldierGroupHp(member);
            const int st = doc.soldierGroupStatus(member);
            const QString squad = squadByMember.value(member);
            if (!all && squad.isEmpty() && hp == 0 && st == 0)
                continue;
            const int row = table_->rowCount();
            table_->insertRow(row);
            table_->setItem(row, 0, new QTableWidgetItem(QString::number(member)));
            table_->setItem(row, 1, new QTableWidgetItem(squad.isEmpty() ? "Unassigned" : squad));
            table_->setItem(row, 2, new QTableWidgetItem(QString::number(doc.soldiersInGroup(member))));

            auto hpSpin = new QSpinBox;
            hpSpin->setObjectName(QString("saveSoldierHp_%1").arg(member));
            hpSpin->setRange(0, 999);
            hpSpin->setKeyboardTracking(false);
            hpSpin->setValue(hp);
            table_->setCellWidget(row, 3, hpSpin);

            auto stSpin = new QSpinBox;
            stSpin->setObjectName(QString("saveSoldierStatus_%1").arg(member));
            stSpin->setRange(0, 7);
            stSpin->setKeyboardTracking(false);
            stSpin->setValue(st);
            table_->setCellWidget(row, 4, stSpin);

            connect(hpSpin, &QSpinBox::valueChanged, this, [this, member, hpSpin, stSpin] {
                if (!loading_ && !editor_->setSoldierGroup(member, hpSpin->value(), stSpin->value()))
                    refresh();
            });
            connect(stSpin, &QSpinBox::valueChanged, this, [this, member, hpSpin, stSpin] {
                if (!loading_ && !editor_->setSoldierGroup(member, hpSpin->value(), stSpin->value()))
                    refresh();
            });
        }
        loading_ = false;
    }

    SaveEditor *editor_;
    bool loading_ = false;
    QSpinBox *reserve_ = nullptr;
    QSpinBox *maxHp_ = nullptr;
    QCheckBox *showEmpty_ = nullptr;
    QTableWidget *table_ = nullptr;
};

class SaveFlagsTab final : public QWidget {
  public:
    explicit SaveFlagsTab(SaveEditor *editor) : QWidget(editor), editor_(editor) {
        setObjectName("saveFlagsTab");
        auto layout = new QVBoxLayout(this);
        subTabs_ = new QTabWidget;
        subTabs_->setObjectName("saveFlagsSubTabs");
        layout->addWidget(subTabs_, 1);

        auto buildChecklist = [&](const QString &tabTitle, const QString &searchName,
                                  const QString &listName, QLineEdit *&searchOut,
                                  QListWidget *&listOut) {
            auto page = new QWidget;
            auto inner = new QVBoxLayout(page);
            searchOut = new QLineEdit;
            searchOut->setObjectName(searchName);
            searchOut->setPlaceholderText("Filter by ID or label...");
            searchOut->setClearButtonEnabled(true);
            inner->addWidget(searchOut);
            listOut = new QListWidget;
            listOut->setObjectName(listName);
            listOut->setAlternatingRowColors(true);
            inner->addWidget(listOut, 1);
            connect(searchOut, &QLineEdit::textChanged, this, [listOut](const QString &q) {
                for (int i = 0; i < listOut->count(); ++i)
                    listOut->item(i)->setHidden(!listOut->item(i)->text().contains(q, Qt::CaseInsensitive));
            });
            subTabs_->addTab(page, tabTitle);
        };

        buildChecklist("Story Flags", "saveEventFlagsSearch", "saveEventFlagsList", flagsSearch_, flagsList_);
        buildChecklist("Class Unlocks", "saveClassUnlocksSearch", "saveClassUnlocksList", classesSearch_, classesList_);
        buildChecklist("Buried Treasures", "saveBuriedTreasuresSearch", "saveBuriedTreasuresList",
                       treasuresSearch_, treasuresList_);

        connect(flagsList_, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
            if (loading_ || !item)
                return;
            if (!editor_->setEventFlag(item->data(Qt::UserRole).toInt(), item->checkState() == Qt::Checked))
                refresh();
        });
        connect(classesList_, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
            if (loading_ || !item)
                return;
            if (!editor_->setClassUnlocked(item->data(Qt::UserRole).toInt(), item->checkState() == Qt::Checked))
                refresh();
        });
        connect(treasuresList_, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
            if (loading_ || !item)
                return;
            if (!editor_->setBuriedTreasure(item->data(Qt::UserRole).toInt(), item->checkState() == Qt::Checked))
                refresh();
        });
        connect(editor_, &SaveEditor::refreshed, this, [this] { refresh(); });
        refresh();
    }

  private:
    void refresh() {
        loading_ = true;
        const QSignalBlocker b1(flagsList_), b2(classesList_), b3(treasuresList_);
        const auto &docOpt = editor_->document();
        if (!docOpt) {
            flagsList_->clear();
            classesList_->clear();
            treasuresList_->clear();
            loading_ = false;
            return;
        }
        const auto &doc = *docOpt;
        const auto project = editor_->project();

        const int flagCount = doc.eventFlagCount();
        if (flagsList_->count() != flagCount) {
            flagsList_->clear();
            for (int i = 0; i < flagCount; ++i) {
                auto item = new QListWidgetItem(
                    i < 256 ? QString("Flag %1 (0x%2)").arg(i).arg(i, 2, 16, QChar('0'))
                            : QString("Custom Flag %1 (Bank +%2)").arg(i).arg(i - 256));
                item->setData(Qt::UserRole, i);
                item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
                flagsList_->addItem(item);
            }
        }
        for (int i = 0; i < flagCount; ++i) {
            auto item = flagsList_->item(i);
            item->setCheckState(doc.eventFlag(i) ? Qt::Checked : Qt::Unchecked);
            if (!flagsSearch_->text().isEmpty())
                item->setHidden(!item->text().contains(flagsSearch_->text(), Qt::CaseInsensitive));
        }

        const int unlockCount = doc.classUnlockCount();
        const auto &classRecords = project->records(Table::Classes);
        if (classesList_->count() != unlockCount) {
            classesList_->clear();
            for (int id = 0; id < unlockCount; ++id) {
                const QString name = id < classRecords.size()
                                         ? classRecords[id].name.simplified()
                                         : QString("Slot %1").arg(id);
                auto item = new QListWidgetItem(QString("%1: %2").arg(id).arg(name));
                item->setData(Qt::UserRole, id);
                item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
                classesList_->addItem(item);
            }
        }
        for (int id = 0; id < unlockCount; ++id) {
            auto item = classesList_->item(id);
            item->setCheckState(doc.classUnlocked(id) ? Qt::Checked : Qt::Unchecked);
            if (!classesSearch_->text().isEmpty())
                item->setHidden(!item->text().contains(classesSearch_->text(), Qt::CaseInsensitive));
        }

        if (treasuresList_->count() != 256) {
            treasuresList_->clear();
            for (int i = 0; i < 256; ++i) {
                auto item = new QListWidgetItem(
                    QString("Treasure %1 (0x%2)").arg(i).arg(i, 2, 16, QChar('0')));
                item->setData(Qt::UserRole, i);
                item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
                treasuresList_->addItem(item);
            }
        }
        for (int i = 0; i < 256; ++i) {
            auto item = treasuresList_->item(i);
            item->setCheckState(doc.buriedTreasure(i) ? Qt::Checked : Qt::Unchecked);
            if (!treasuresSearch_->text().isEmpty())
                item->setHidden(!item->text().contains(treasuresSearch_->text(), Qt::CaseInsensitive));
        }

        loading_ = false;
    }

    SaveEditor *editor_;
    bool loading_ = false;
    QTabWidget *subTabs_ = nullptr;
    QLineEdit *flagsSearch_ = nullptr, *classesSearch_ = nullptr, *treasuresSearch_ = nullptr;
    QListWidget *flagsList_ = nullptr, *classesList_ = nullptr, *treasuresList_ = nullptr;
};

class SaveWorldMapTab final : public QWidget {
  public:
    explicit SaveWorldMapTab(SaveEditor *editor) : QWidget(editor), editor_(editor) {
        setObjectName("saveWorldMapTab");
        auto layout = new QVBoxLayout(this);
        auto top = new QHBoxLayout;
        top->addWidget(new QLabel("Active World Map Node:"));
        activeNode_ = new QComboBox;
        activeNode_->setObjectName("saveWorldActiveNode");
        top->addWidget(activeNode_);
        top->addStretch();
        layout->addLayout(top);

        auto split = new QSplitter;
        nodesTable_ = new QTableWidget(40, 4);
        nodesTable_->setObjectName("saveWorldNodesTable");
        nodesTable_->setHorizontalHeaderLabels({"Node", "Name", "Node Kind", "Marker Flag"});
        nodesTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        nodesTable_->horizontalHeader()->setStretchLastSection(true);
        nodesTable_->setAlternatingRowColors(true);
        nodesTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);

        roadsTable_ = new QTableWidget(40, 2);
        roadsTable_->setObjectName("saveWorldRoadsTable");
        roadsTable_->setHorizontalHeaderLabels({"Road", "Unlocked"});
        roadsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        roadsTable_->horizontalHeader()->setStretchLastSection(true);
        roadsTable_->setAlternatingRowColors(true);
        roadsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);

        split->addWidget(nodesTable_);
        split->addWidget(roadsTable_);
        split->setStretchFactor(0, 3);
        split->setStretchFactor(1, 1);
        layout->addWidget(split, 1);

        const auto locNames = editor_->project()->catalog()["LOCATION_NAMES"].toObject();
        activeNode_->addItem("0: None", 0);
        for (int id = 1; id <= 40; ++id) {
            const QString name = locNames.value(QString::number(id)).toString(QString("Location %1").arg(id));
            activeNode_->addItem(QString("%1: %2").arg(id).arg(name), id);

            const int row = id - 1;
            nodesTable_->setItem(row, 0, new QTableWidgetItem(QString::number(id)));
            nodesTable_->setItem(row, 1, new QTableWidgetItem(name));
            auto kindBox = new QComboBox;
            kindBox->setObjectName(QString("saveWorldNodeKind_%1").arg(id));
            kindBox->addItem("0: Hidden", 0);
            kindBox->addItem("1: Available", 1);
            kindBox->addItem("2: Cleared", 2);
            kindBox->addItem("3: Special", 3);
            nodesTable_->setCellWidget(row, 2, kindBox);
            kindBoxes_.append(kindBox);
            connect(kindBox, &QComboBox::activated, this, [this, id, kindBox] {
                if (!loading_ && !editor_->setWorldNodeKind(id, kindBox->currentData().toInt()))
                    refresh();
            });
            auto markerItem = new QTableWidgetItem("Marked");
            markerItem->setFlags(markerItem->flags() | Qt::ItemIsUserCheckable);
            markerItem->setCheckState(Qt::Unchecked);
            nodesTable_->setItem(row, 3, markerItem);

            roadsTable_->setItem(row, 0, new QTableWidgetItem(QString("Road %1").arg(id)));
            auto roadItem = new QTableWidgetItem("Open");
            roadItem->setFlags(roadItem->flags() | Qt::ItemIsUserCheckable);
            roadItem->setCheckState(Qt::Unchecked);
            roadsTable_->setItem(row, 1, roadItem);
        }

        connect(activeNode_, &QComboBox::activated, this, [this] {
            if (!loading_ && !editor_->setWorldActiveNode(activeNode_->currentData().toInt()))
                refresh();
        });
        connect(nodesTable_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
            if (loading_ || !item || item->column() != 3)
                return;
            if (!editor_->setWorldMarkerFlag(item->row() + 1, item->checkState() == Qt::Checked))
                refresh();
        });
        connect(roadsTable_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
            if (loading_ || !item || item->column() != 1)
                return;
            if (!editor_->setWorldRoadUnlocked(item->row() + 1, item->checkState() == Qt::Checked))
                refresh();
        });
        connect(editor_, &SaveEditor::refreshed, this, [this] { refresh(); });
        refresh();
    }

  private:
    void refresh() {
        loading_ = true;
        const QSignalBlocker b1(activeNode_), b2(nodesTable_), b3(roadsTable_);
        const auto &docOpt = editor_->document();
        setEnabled(docOpt.has_value());
        if (!docOpt) {
            loading_ = false;
            return;
        }
        const auto &doc = *docOpt;
        const int active = doc.worldActiveNode();
        const int activeIdx = activeNode_->findData(active);
        if (activeIdx >= 0)
            activeNode_->setCurrentIndex(activeIdx);
        for (int id = 1; id <= 40; ++id) {
            const int row = id - 1;
            const QSignalBlocker kb(kindBoxes_[row]);
            kindBoxes_[row]->setCurrentIndex(kindBoxes_[row]->findData(doc.worldNodeKind(id)));
            nodesTable_->item(row, 3)->setCheckState(doc.worldMarkerFlag(id) ? Qt::Checked : Qt::Unchecked);
            roadsTable_->item(row, 1)->setCheckState(doc.worldRoadUnlocked(id) ? Qt::Checked : Qt::Unchecked);
        }
        loading_ = false;
    }

    SaveEditor *editor_;
    bool loading_ = false;
    QComboBox *activeNode_ = nullptr;
    QTableWidget *nodesTable_ = nullptr;
    QTableWidget *roadsTable_ = nullptr;
    QVector<QComboBox *> kindBoxes_;
};

class SaveOptionsTab final : public QWidget {
  public:
    explicit SaveOptionsTab(SaveEditor *editor) : QWidget(editor), editor_(editor) {
        setObjectName("saveOptionsTab");
        auto outer = new QVBoxLayout(this);
        auto scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        auto content = new QWidget;
        auto layout = new QVBoxLayout(content);

        auto optsGroup = new QGroupBox("In-Game Options (Opts42 at 0x0E9C08)");
        auto optsForm = new QFormLayout(optsGroup);
        repeatInit_ = new QSpinBox;
        repeatInit_->setObjectName("saveOptsRepeatInit");
        repeatInit_->setRange(0, 65535);
        repeatInit_->setKeyboardTracking(false);
        optsForm->addRow("Button repeat initial delay (+0):", repeatInit_);
        repeatPeriod_ = new QSpinBox;
        repeatPeriod_->setObjectName("saveOptsRepeatPeriod");
        repeatPeriod_->setRange(0, 65535);
        repeatPeriod_->setKeyboardTracking(false);
        optsForm->addRow("Button repeat period (+2):", repeatPeriod_);
        word4_ = new QSpinBox;
        word4_->setObjectName("saveOptsWord4");
        word4_->setRange(0, 65535);
        word4_->setKeyboardTracking(false);
        optsForm->addRow("Option word (+4):", word4_);

        auto bytesGrid = new QGridLayout;
        for (int off = 6; off <= 16; ++off) {
            auto spin = new QSpinBox;
            spin->setObjectName(QString("saveOptsByte%1").arg(off));
            spin->setRange(0, (off == 11 || off == 14) ? 3 : 1);
            spin->setKeyboardTracking(false);
            const int idx = off - 6;
            bytesGrid->addWidget(new QLabel(QString("Option +%1:").arg(off)), idx / 3, (idx % 3) * 2);
            bytesGrid->addWidget(spin, idx / 3, (idx % 3) * 2 + 1);
            optBytes_[off] = spin;
            connect(spin, &QSpinBox::valueChanged, this, [this, off](int val) {
                if (!loading_ && !editor_->setOptionsByte(off, quint8(val)))
                    refresh();
            });
        }
        optsForm->addRow("Persisted option flags (+6..+16):", bytesGrid);
        layout->addWidget(optsGroup);

        globalGroup_ = new QGroupBox("Global SRAM Record (Slot 14, Bits42)");
        globalGroup_->setObjectName("saveGlobalSlotGroup");
        auto globalForm = new QFormLayout(globalGroup_);
        soundTest_ = new QCheckBox("Sound Test unlocked (bit 31)");
        soundTest_->setObjectName("saveGlobalSoundTest");
        globalForm->addRow(soundTest_);
        lastSlot_ = new QComboBox;
        lastSlot_->setObjectName("saveGlobalLastSlot");
        lastSlot_->addItem("0: Slot 1", 0);
        lastSlot_->addItem("1: Slot 2", 1);
        for (int i = 2; i <= 14; ++i)
            lastSlot_->addItem(QString("%1: Slot code %1").arg(i), i);
        lastSlot_->addItem("15: Suspend", 15);
        globalForm->addRow("Last saved slot (bits 30..27):", lastSlot_);
        layout->addWidget(globalGroup_);
        layout->addStretch();

        scroll->setWidget(content);
        outer->addWidget(scroll);

        connect(repeatInit_, &QSpinBox::valueChanged, this, [this](int v) {
            if (!loading_ && !editor_->setOptionsHalf(0, quint16(v)))
                refresh();
        });
        connect(repeatPeriod_, &QSpinBox::valueChanged, this, [this](int v) {
            if (!loading_ && !editor_->setOptionsHalf(2, quint16(v)))
                refresh();
        });
        connect(word4_, &QSpinBox::valueChanged, this, [this](int v) {
            if (!loading_ && !editor_->setOptionsHalf(4, quint16(v)))
                refresh();
        });
        auto applyGlobal = [this] {
            if (loading_ || !editor_->document() || !editor_->document()->hasGlobalSlot())
                return;
            if (!editor_->setGlobalOptions(soundTest_->isChecked(), lastSlot_->currentData().toInt()))
                refresh();
        };
        connect(soundTest_, &QCheckBox::toggled, this, applyGlobal);
        connect(lastSlot_, &QComboBox::activated, this, applyGlobal);
        connect(editor_, &SaveEditor::refreshed, this, [this] { refresh(); });
        refresh();
    }

  private:
    void refresh() {
        loading_ = true;
        const auto &docOpt = editor_->document();
        setEnabled(docOpt.has_value());
        if (!docOpt) {
            loading_ = false;
            return;
        }
        const auto &doc = *docOpt;
        const auto opts = doc.optionsBytes();
        if (opts.size() >= 17) {
            const QSignalBlocker b0(repeatInit_), b1(repeatPeriod_), b2(word4_);
            repeatInit_->setValue(u16(opts, 0));
            repeatPeriod_->setValue(u16(opts, 2));
            word4_->setValue(u16(opts, 4));
            for (int off = 6; off <= 16; ++off) {
                auto spin = optBytes_.value(off);
                const QSignalBlocker sb(spin);
                spin->setValue(qBound(spin->minimum(), int(u8(opts, off)), spin->maximum()));
            }
        }
        const bool hasGlobal = doc.hasGlobalSlot();
        globalGroup_->setEnabled(hasGlobal);
        if (hasGlobal) {
            const QSignalBlocker bs(soundTest_), bl(lastSlot_);
            soundTest_->setChecked(doc.globalSoundTestUnlocked());
            const int idx = lastSlot_->findData(doc.globalLastSavedSlot());
            if (idx >= 0)
                lastSlot_->setCurrentIndex(idx);
        }
        loading_ = false;
    }

    SaveEditor *editor_;
    bool loading_ = false;
    QSpinBox *repeatInit_ = nullptr, *repeatPeriod_ = nullptr, *word4_ = nullptr;
    QMap<int, QSpinBox *> optBytes_;
    QGroupBox *globalGroup_ = nullptr;
    QCheckBox *soundTest_ = nullptr;
    QComboBox *lastSlot_ = nullptr;
};

class SaveSuspendTab final : public QWidget {
  public:
    explicit SaveSuspendTab(SaveEditor *editor) : QWidget(editor), editor_(editor) {
        setObjectName("saveSuspendTab");
        auto layout = new QVBoxLayout(this);
        auto top = new QHBoxLayout;
        status_ = new QLabel;
        status_->setObjectName("saveSuspendStatus");
        status_->setWordWrap(true);
        top->addWidget(status_, 1);
        clearButton_ = new QPushButton("Clear Suspend Slot");
        clearButton_->setObjectName("saveClearSuspend");
        top->addWidget(clearButton_);
        layout->addLayout(top);

        auto split = new QSplitter(Qt::Vertical);
        unitsTable_ = new QTableWidget;
        unitsTable_->setObjectName("saveSuspendUnitsTable");
        unitsTable_->setColumnCount(9);
        unitsTable_->setHorizontalHeaderLabels(
            {"Index", "Squad", "Kind", "Location", "Map Cell", "Home Tile", "ESET Node", "Flags", "Position"});
        unitsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        unitsTable_->horizontalHeader()->setStretchLastSection(true);
        unitsTable_->setAlternatingRowColors(true);
        unitsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);

        townsTable_ = new QTableWidget;
        townsTable_->setObjectName("saveSuspendTownsTable");
        townsTable_->setColumnCount(5);
        townsTable_->setHorizontalHeaderLabels({"Town Index", "Flags", "Faction", "Morale", "State"});
        townsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        townsTable_->horizontalHeader()->setStretchLastSection(true);
        townsTable_->setAlternatingRowColors(true);
        townsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);

        split->addWidget(unitsTable_);
        split->addWidget(townsTable_);
        split->setStretchFactor(0, 3);
        split->setStretchFactor(1, 1);
        layout->addWidget(split, 1);

        connect(clearButton_, &QPushButton::clicked, this, [this] {
            if (!editor_->document() || !editor_->document()->hasSuspendSlot())
                return;
            editor_->clearSuspendSlot();
        });
        connect(editor_, &SaveEditor::refreshed, this, [this] { refresh(); });
        refresh();
    }

  private:
    void refresh() {
        unitsTable_->setRowCount(0);
        townsTable_->setRowCount(0);
        const auto &docOpt = editor_->document();
        if (!docOpt) {
            status_->setText("Load a Battery SRAM or Savestate to inspect Suspend or live map state.");
            clearButton_->setEnabled(false);
            return;
        }
        const auto &doc = *docOpt;
        const auto summary = doc.suspendSummary();
        clearButton_->setEnabled(doc.hasSuspendSlot());
        if (!summary.present) {
            status_->setText(doc.isControllerPak()
                                 ? "Controller Pak notes store normal saves only (no Suspend slot)."
                                 : "No active Suspend slot (Slot 15 is empty or cleared).");
            return;
        }
        if (summary.liveState) {
            status_->setText(QString("Live savestate runtime table: %1 active map units, Army Heap pointer 0x%2.")
                                 .arg(summary.activeUnitCount)
                                 .arg(summary.armyHeapPointer, 8, 16, QChar('0')));
        } else {
            status_->setText(QString("Suspend Slot 15 active: %1 map units and %2 populated town rows.")
                                 .arg(summary.activeUnitCount)
                                 .arg(summary.townCount));
        }
        unitsTable_->setRowCount(summary.units.size());
        for (int r = 0; r < summary.units.size(); ++r) {
            const auto &u = summary.units[r];
            unitsTable_->setItem(r, 0, new QTableWidgetItem(QString::number(u.index)));
            unitsTable_->setItem(r, 1, new QTableWidgetItem(QString::number(u.squadIndex)));
            unitsTable_->setItem(r, 2, new QTableWidgetItem(QString::number(u.unitKind)));
            unitsTable_->setItem(r, 3, new QTableWidgetItem(QString::number(u.location)));
            unitsTable_->setItem(r, 4, new QTableWidgetItem(QString::number(u.mapCell)));
            unitsTable_->setItem(r, 5, new QTableWidgetItem(QString::number(u.homeTile)));
            unitsTable_->setItem(r, 6, new QTableWidgetItem(QString::number(u.esetNodeId)));
            unitsTable_->setItem(r, 7, new QTableWidgetItem(QString("0x%1").arg(u.flags, 4, 16, QChar('0'))));
            unitsTable_->setItem(r, 8, new QTableWidgetItem(
                QString("(%1, %2, %3)").arg(u.posX, 0, 'f', 1).arg(u.posY, 0, 'f', 1).arg(u.posZ, 0, 'f', 1)));
        }
        townsTable_->setRowCount(summary.towns.size());
        for (int r = 0; r < summary.towns.size(); ++r) {
            const auto &t = summary.towns[r];
            townsTable_->setItem(r, 0, new QTableWidgetItem(QString::number(t.index)));
            townsTable_->setItem(r, 1, new QTableWidgetItem(QString("0x%1").arg(t.flags, 2, 16, QChar('0'))));
            townsTable_->setItem(r, 2, new QTableWidgetItem(QString::number(t.faction)));
            townsTable_->setItem(r, 3, new QTableWidgetItem(QString::number(t.morale)));
            townsTable_->setItem(r, 4, new QTableWidgetItem(QString("0x%1").arg(t.state, 4, 16, QChar('0'))));
        }
    }

    SaveEditor *editor_;
    QLabel *status_ = nullptr;
    QPushButton *clearButton_ = nullptr;
    QTableWidget *unitsTable_ = nullptr;
    QTableWidget *townsTable_ = nullptr;
};

} // namespace

QWidget *createSaveSoldiersTab(SaveEditor *editor) {
    return new SaveSoldiersTab(editor);
}
QWidget *createSaveFlagsTab(SaveEditor *editor) {
    return new SaveFlagsTab(editor);
}
QWidget *createSaveWorldMapTab(SaveEditor *editor) {
    return new SaveWorldMapTab(editor);
}
QWidget *createSaveOptionsTab(SaveEditor *editor) {
    return new SaveOptionsTab(editor);
}
QWidget *createSaveSuspendTab(SaveEditor *editor) {
    return new SaveSuspendTab(editor);
}
} // namespace lordly
