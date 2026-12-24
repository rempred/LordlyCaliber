#include "app/content_refresh.h"
#include "app/custom_squad_editor.h"
#include "app/encounter_labels.h"
#include "app/item_picker.h"
#include "app/notice_banner.h"
#include "app/squad_members_editor.h"
#include "app/view_position.h"
#include "engine/mission_tables.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardItemModel>
#include <QTableWidget>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
namespace lordly {
static QComboBox *choice(const QString &name, bool searchable = true) {
    auto box = new QComboBox;
    box->setObjectName(name);
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setMinimumContentsLength(10);
    if (searchable) {
        box->setEditable(true);
        box->setInsertPolicy(QComboBox::NoInsert);
        box->completer()->setCompletionMode(QCompleter::PopupCompletion);
        box->completer()->setFilterMode(Qt::MatchContains);
        box->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    }
    return box;
}
static int selected(QComboBox *box) {
    const auto index = box->currentIndex();
    if (index < 0 || (box->isEditable() && box->currentText() != box->itemText(index)))
        throw Error("Choose a matching entry from each search list");
    return box->currentData().toInt();
}
static QSpinBox *spin(const QString &name, int minimum, int maximum) {
    auto box = new QSpinBox;
    box->setObjectName(name);
    box->setRange(minimum, maximum);
    return box;
}
CustomSquadEditor::CustomSquadEditor(
    Project *project, QUndoStack *undo,
    std::function<void(const Encounters &, const QString &)> commit, QWidget *parent)
    : QWidget(parent), project_(project), commit_(std::move(commit)) {
    setObjectName("customSquadsPage");
    project_->loadEncounters();
    try {
        if (!project_->scenarios())
            project_->loadScenarios();
    } catch (...) {
    }
    auto layout = new QVBoxLayout(this);
    auto intro = new QLabel(
        "Replace both creature choices for one scenario and encounter pool with a multi-member squad. "
        "The scenario and terrain encounter rolls still apply. Member 1 is the squad leader.");
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto split = new QSplitter;
    layout->addWidget(split, 1);
    auto browser = new QWidget;
    auto left = new QVBoxLayout(browser);
    left->setContentsMargins(0, 0, 8, 0);
    search_ = new QLineEdit;
    search_->setObjectName("customSearch");
    search_->setPlaceholderText("Find a squad, scenario or key...");
    search_->setClearButtonEnabled(true);
    left->addWidget(search_);
    list_ = new QListWidget;
    list_->setObjectName("customSquadList");
    list_->setWordWrap(true);
    list_->setIconSize(QSize(28, 28));
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    left->addWidget(list_, 1);
    auto create = new QPushButton("New squad");
    create->setObjectName("customNew");
    copy_ = new QPushButton("Duplicate");
    copy_->setObjectName("customCopy");
    auto actions = new QHBoxLayout;
    actions->addWidget(create);
    actions->addWidget(copy_);
    left->addLayout(actions);
    split->addWidget(browser);

    details_ = new QWidget;
    auto detail = new QVBoxLayout(details_);
    detail->setContentsMargins(8, 0, 0, 0);
    detail->setSpacing(8);

    auto identity = new QGridLayout;
    identity->setColumnStretch(1, 2);
    identity->setColumnStretch(3, 1);
    scenario_ = choice("customScenario");
    terrain_ = choice("customTerrain", false);
    {
        // Order playable scenarios (1..66 + authored >= 67) first, then unused keys.
        QVector<int> orderedKeys;
        orderedKeys.reserve(256);
        for (int key = 1; key < 256; ++key)
            if (MissionTables::hasScenario(project_->rom(), key))
                orderedKeys.append(key);
        for (int key = 0; key < 256; ++key)
            if (!orderedKeys.contains(key))
                orderedKeys.append(key);
        auto *model = new QStandardItemModel(int(orderedKeys.size()), 1, scenario_);
        for (int row = 0; row < orderedKeys.size(); ++row) {
            const int key = orderedKeys[row];
            auto *item = new QStandardItem(
                QString("%1 · %2").arg(key).arg(project_->encounters()->scenarioLabel(key)));
            item->setData(key, Qt::UserRole);
            model->setItem(row, 0, item);
        }
        scenario_->setModel(model);
    }
    for (int i = 0; i < project_->encounters()->slotsPerPool(); ++i)
        terrain_->addItem(project_->encounters()->poolSlotLabel(i), i);
    identity->addWidget(new QLabel("Scenario"), 0, 0);
    identity->addWidget(scenario_, 0, 1);
    identity->addWidget(new QLabel("Encounter pool"), 0, 2);
    identity->addWidget(terrain_, 0, 3);
    label_ = new QLineEdit;
    label_->setObjectName("customLabel");
    label_->setMaxLength(24);
    enabled_ = new QCheckBox("Use this squad for encounters");
    enabled_->setObjectName("customEnabled");
    enabled_->setToolTip("When checked, this squad replaces the normal creature choices for its "
                         "scenario and encounter pool. When unchecked, the normal pool applies "
                         "and this squad remains saved for later use.");
    identity->addWidget(new QLabel("Encounter card"), 1, 0);
    identity->addWidget(label_, 1, 1, 1, 2);
    identity->addWidget(enabled_, 1, 3);
    detail->addLayout(identity);

    reachabilityBanner_ = new QLabel;
    reachabilityBanner_->setObjectName("customReachabilityBanner");
    reachabilityBanner_->setWordWrap(true);
    reachabilityBanner_->setContentsMargins(8, 6, 8, 6);
    detail->addWidget(reachabilityBanner_);

    // Clean vertical splitter (full-width Formation + Members on top; Talk/Retreat + Drops side by side below).
    detailsSplit_ = new QSplitter(Qt::Vertical);
    detailsSplit_->setObjectName("customDetailsSplit");
    detail->addWidget(detailsSplit_, 1);

    auto memberPage = new QWidget;
    auto memberLayout = new QVBoxLayout(memberPage);
    memberLayout->setContentsMargins(0, 0, 0, 4);
    auto memberGroup = new QGroupBox("Formation and members");
    auto memberGroupLayout = new QVBoxLayout(memberGroup);
    memberEditor_ = new SquadMembersEditor(project_, "custom", 2, 2);
    memberGroupLayout->addWidget(memberEditor_);
    connect(memberEditor_, &SquadMembersEditor::edited, this, [this] { preview(); });
    auto levels = new QLabel(
        "Member 1 is flagged as squad leader. Level offsets (-128 to +127) are added to the "
        "scenario base level and clamped to 1-255.");
    levels->setWordWrap(true);
    memberGroupLayout->addWidget(levels);
    memberLayout->addWidget(memberGroup);
    memberLayout->addStretch();
    auto memberScroll = new QScrollArea;
    memberScroll->setWidgetResizable(true);
    memberScroll->setFrameShape(QFrame::NoFrame);
    memberScroll->setWidget(memberPage);
    detailsSplit_->addWidget(memberScroll);

    auto behaviorPage = new QWidget;
    auto behaviorLayout = new QHBoxLayout(behaviorPage);
    behaviorLayout->setContentsMargins(0, 4, 0, 0);
    behaviorLayout->setSpacing(10);

    auto talkGroup = new QGroupBox("Talk, persuasion and retreat");
    auto talkLayout = new QVBoxLayout(talkGroup);
    auto form = new QFormLayout;
    persuasion_ = choice("customPersuasion", false);
    persuasion_->addItem("Fixed chance (last living target only)", 1);
    persuasion_->addItem("Original game persuasion table", 0);
    chance_ = spin("customChance", 0, 100);
    chance_->setSuffix("%");
    retreat_ = spin("customRetreat", 0, 100);
    retreat_->setSuffix("%");
    retreat_->setSpecialValueText("Never");
    form->addRow("Talk behavior", persuasion_);
    form->addRow("Base chance", chance_);
    form->addRow("Retreat at or below HP", retreat_);
    talkLayout->addLayout(form);

    auto affinityTitle = new QLabel("Player leader class bonuses (matches primary class)");
    affinityTitle->setObjectName("customAffinityLabel");
    talkLayout->addWidget(affinityTitle);
    auto bonusTable = new QTableWidget(3, 2);
    bonusTable->setHorizontalHeaderLabels({"Player leader class", "Chance bonus"});
    bonusTable->verticalHeader()->hide();
    bonusTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    bonusTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    bonusTable->setMinimumHeight(142);
    bonusTable->setMaximumHeight(156);
    bonusTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    for (int i = 0; i < 3; ++i) {
        bonusTable->setRowHeight(i, 36);
        auto cl = choice(QString("customBonusClass_%1").arg(i));
        bonusClasses_ << cl;
        auto bonus = spin(QString("customBonus_%1").arg(i), 1, 100);
        bonus->setSuffix("%");
        bonuses_ << bonus;
        bonusTable->setCellWidget(i, 0, cl);
        bonusTable->setCellWidget(i, 1, bonus);
        connect(cl, &QComboBox::currentIndexChanged, this, [this] { preview(); });
        connect(bonus, &QSpinBox::valueChanged, this, [this] { preview(); });
    }
    talkLayout->addWidget(bonusTable);
    auto talkHint = new QLabel(
        "Fixed chance adds the Base chance plus one matching player leader primary class bonus, "
        "capped at 100%. Talk succeeds only on the last eligible survivor and does not force "
        "retreat on failure. Fight and Talk remain available across rounds.");
    talkHint->setWordWrap(true);
    talkLayout->addWidget(talkHint);
    behaviorLayout->addWidget(talkGroup, 1);

    auto rewardGroup = new QGroupBox("Victory drops");
    auto rewardLayout = new QVBoxLayout(rewardGroup);
    auto rewards = new QTableWidget(3, 3);
    rewards->setHorizontalHeaderLabels({"Victory reward", "Weight", "Share"});
    rewards->verticalHeader()->hide();
    rewards->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    rewards->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    rewards->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    rewards->setMinimumHeight(144);
    rewards->setMaximumHeight(160);
    rewards->setEditTriggers(QAbstractItemView::NoEditTriggers);
    for (int i = 0; i < 3; ++i) {
        rewards->setRowHeight(i, 36);
        auto item = new RewardItemPicker(project_);
        item->setObjectName(QString("customReward_%1").arg(i));
        rewards_ << item;
        auto weight = spin(QString("customWeight_%1").arg(i), 0, 65535);
        weights_ << weight;
        auto odds = new QLabel;
        odds->setMargin(6);
        odds_ << odds;
        rewards->setCellWidget(i, 0, item);
        rewards->setCellWidget(i, 1, weight);
        rewards->setCellWidget(i, 2, odds);
        connect(item, &QComboBox::currentIndexChanged, this, [this] { preview(); });
        connect(weight, &QSpinBox::valueChanged, this, [this] { preview(); });
    }
    rewardLayout->addWidget(rewards);
    auto rewardHint = new QLabel(
        "Zero weight excludes an outcome. None with positive weight can grant no drop. "
        "Persuading the squad grants no victory drop.");
    rewardHint->setWordWrap(true);
    rewardLayout->addWidget(rewardHint);
    rewardLayout->addStretch();
    behaviorLayout->addWidget(rewardGroup, 1);

    auto behaviorScroll = new QScrollArea;
    behaviorScroll->setWidgetResizable(true);
    behaviorScroll->setFrameShape(QFrame::NoFrame);
    behaviorScroll->setWidget(behaviorPage);
    detailsSplit_->addWidget(behaviorScroll);
    detailsSplit_->setSizes({360, 290});

    notice_ = new QLabel;
    notice_->setObjectName("customNotice");
    notice_->setWordWrap(true);
    detail->addWidget(notice_);
    auto buttons = new QHBoxLayout;
    auto applyButton = new QPushButton("Apply squad");
    applyButton->setObjectName("customApply");
    restore_ = new QPushButton("Restore loaded squad");
    restore_->setObjectName("customRestore");
    remove_ = new QPushButton("Remove squad");
    remove_->setObjectName("customRemove");
    buttons->addWidget(applyButton);
    buttons->addWidget(restore_);
    buttons->addStretch();
    buttons->addWidget(remove_);
    detail->addLayout(buttons);
    split->addWidget(details_);
    split->setSizes({245, 960});

    connect(create, &QPushButton::clicked, this, [this] { newDraft(false); });
    connect(copy_, &QPushButton::clicked, this, [this] { newDraft(true); });
    connect(applyButton, &QPushButton::clicked, this, [this] { apply(); });
    connect(remove_, &QPushButton::clicked, this, [this] { remove(false); });
    connect(restore_, &QPushButton::clicked, this, [this] { remove(true); });
    connect(search_, &QLineEdit::textChanged, this, [this] { filter(); });
    connect(list_, &QListWidget::currentRowChanged, this, [this] { showSelected(); });
    connect(label_, &QLineEdit::textChanged, this, [this] { preview(); });
    connect(scenario_, &QComboBox::currentIndexChanged, this, [this] { preview(); });
    connect(terrain_, &QComboBox::currentIndexChanged, this, [this] { preview(); });
    connect(enabled_, &QCheckBox::toggled, this, [this] { preview(); });
    connect(persuasion_, &QComboBox::currentIndexChanged, this, [this] { preview(); });
    connect(chance_, &QSpinBox::valueChanged, this, [this] { preview(); });
    connect(retreat_, &QSpinBox::valueChanged, this, [this] { preview(); });
    watchProjectChanges(
        undo, this,
        Domain::Encounters | Domain::Classes | Domain::Items | Domain::Consumables | Domain::Names |
            Domain::Scenarios,
        [this](const ProjectChangeSet &) { refresh(); });
    loading_ = false;
    refresh();
}
int CustomSquadEditor::scenarioBaseLevel(int scenarioKey) const {
    if (project_->scenarios() && project_->scenarios()->entries().contains(scenarioKey))
        return project_->scenarios()->scenario(scenarioKey).layout.baseLevel();
    return 0;
}
void CustomSquadEditor::updateReachability(const CustomSquad &squad) {
    const auto &enc = *project_->encounters();
    const int baseLevel = scenarioBaseLevel(squad.scenarioKey);
    memberEditor_->setBaseLevel(baseLevel);

    const int encIdx = enc.encounterIndex(squad.scenarioKey);
    QStringList activeTerrains;
    QStringList zeroTerrains;
    for (int t = 0; t < Encounters::terrainCount; ++t) {
        if (enc.lookup(t) == squad.terrainSlot + 1) {
            if (enc.rate(t) > 0)
                activeTerrains << QString("%1 (%2%)").arg(Encounters::mapTerrainName(t)).arg(enc.rate(t));
            else
                zeroTerrains << Encounters::mapTerrainName(t);
        }
    }

    QString levelSummary;
    if (baseLevel > 0 && !squad.members.isEmpty()) {
        int lo = 255, hi = 1;
        for (const auto &m : squad.members) {
            const int eff = std::clamp(baseLevel + m.levelOffset, 1, 255);
            lo = std::min(lo, eff);
            hi = std::max(hi, eff);
        }
        levelSummary = (lo == hi)
                           ? QString("Base Lv. %1 -> Squad Lv. %2").arg(baseLevel).arg(lo)
                           : QString("Base Lv. %1 -> Squad Lv. %2-%3").arg(baseLevel).arg(lo).arg(hi);
    }

    if (encIdx < 3) {
        reachabilityBanner_->setStyleSheet(
            "QLabel { background: #f8e2df; color: #7a1c17; border: 1px solid #c9857d; border-radius: 4px; }");
        reachabilityBanner_->setText(
            QString("Unreachable: %1 does not run neutral encounters in the game (no encounter table assigned).")
                .arg(enc.scenarioLabel(squad.scenarioKey)));
    } else if (activeTerrains.isEmpty()) {
        reachabilityBanner_->setStyleSheet(
            "QLabel { background: #fbf0d9; color: #6e4500; border: 1px solid #d4b06a; border-radius: 4px; }");
        QString msg = QString("Unreachable: Pool %1 has no terrain with a chance above 0%.")
                          .arg(squad.terrainSlot + 1);
        if (!zeroTerrains.isEmpty())
            msg += QString(" Assigned terrains at 0%: %1.").arg(zeroTerrains.join(", "));
        if (!levelSummary.isEmpty())
            msg += " · " + levelSummary;
        reachabilityBanner_->setText(msg);
    } else if (!squad.enabled) {
        reachabilityBanner_->setStyleSheet(
            "QLabel { background: #eee8da; color: #544634; border: 1px solid #c5b699; border-radius: 4px; }");
        QString msg = QString("Saved but disabled: would spawn on %1 (%2).")
                          .arg(enc.scenarioLabel(squad.scenarioKey), activeTerrains.join(", "));
        if (!levelSummary.isEmpty())
            msg += " · " + levelSummary;
        reachabilityBanner_->setText(msg);
    } else {
        reachabilityBanner_->setStyleSheet(
            "QLabel { background: #e3f0e0; color: #1f4d1e; border: 1px solid #96bd8f; border-radius: 4px; }");
        QString msg = QString("Spawns on %1 · %2")
                          .arg(enc.scenarioLabel(squad.scenarioKey), activeTerrains.join(", "));
        if (!levelSummary.isEmpty())
            msg += " · " + levelSummary;
        reachabilityBanner_->setText(msg);
    }
}
void CustomSquadEditor::refresh() {
    ++refreshCount_;
    const ViewPosition keepView(this);
    const QSignalBlocker terrainBlock(terrain_);
    const int terrain = terrain_->currentData().toInt();
    terrain_->clear();
    for (int i = 0; i < project_->encounters()->slotsPerPool(); ++i)
        terrain_->addItem(project_->encounters()->poolSlotLabel(i), i);
    terrain_->setCurrentIndex(qMax(0, terrain_->findData(terrain)));
    loading_ = true;
    QSignalBlocker block(list_);
    list_->clear();
    const auto &profiles = project_->encounters()->customSquads().profiles();
    int selectedRow = -1;
    for (auto it = profiles.begin(); it != profiles.end(); ++it) {
        const auto &s = it.value();
        auto item =
            new QListWidgetItem(QString("%1%2\n%3 · %4")
                                    .arg(s.enabled ? "" : "[Disabled] ")
                                    .arg(encounterSquadName(*project_, it.key()))
                                    .arg(project_->encounters()->scenarioLabel(s.scenarioKey))
                                    .arg(project_->encounters()->poolSlotLabel(s.terrainSlot)),
                                list_);
        item->setData(Qt::UserRole, it.key());
        if (!s.members.isEmpty())
            item->setIcon(QIcon(encounterClassPixmap(project_, s.members.first().classId, 28)));
        item->setToolTip(QString("Scenario key %1 · %2").arg(s.scenarioKey).arg(item->text()));
        if (it.key() == editing_)
            selectedRow = list_->count() - 1;
    }
    QVector<QPair<int, QString>> rewardChoices;
    rewardChoices.reserve(350);
    rewardChoices.append({0, QStringLiteral("None")});
    for (const auto kind : {Table::Items, Table::Consumables}) {
        const QString delDomain = kind == Table::Items ? QStringLiteral("items")
                                                       : QStringLiteral("consumables");
        for (int id = 1; id < project_->records(kind).size(); ++id) {
            if (project_->contentDeleted(delDomain, id))
                continue;
            rewardChoices.append({(kind == Table::Items ? 0x8000 : 0) | id,
                                  QString("%1 %2 · %3")
                                      .arg(kind == Table::Items ? "Equipment" : "Consumable")
                                      .arg(id)
                                      .arg(project_->record(kind, id).name.simplified())});
        }
    }
    if (rewardChoices != rewardChoices_) {
        rewardChoices_ = std::move(rewardChoices);
        for (auto box : rewards_) {
            const QSignalBlocker blocker(box);
            auto *model = new QStandardItemModel(int(rewardChoices_.size()), 1, box);
            for (int row = 0; row < rewardChoices_.size(); ++row) {
                auto *entry = new QStandardItem(rewardChoices_[row].second);
                entry->setData(rewardChoices_[row].first, Qt::UserRole);
                model->setItem(row, 0, entry);
            }
            box->setModel(model);
        }
    }
    QVector<QPair<int, QString>> bonusChoices;
    bonusChoices.reserve(project_->records(Table::Classes).size());
    bonusChoices.append({0, QStringLiteral("None")});
    for (int id = 2; id < project_->records(Table::Classes).size(); ++id)
        if (!project_->contentDeleted("classes", id))
            bonusChoices.append(
                {id, QString("%1 · %2")
                         .arg(id)
                         .arg(QString(project_->record(Table::Classes, id).name).replace('\n', ' '))});
    if (bonusChoices != bonusClassChoices_) {
        bonusClassChoices_ = std::move(bonusChoices);
        for (auto box : bonusClasses_) {
            const QSignalBlocker blocker(box);
            auto *model = new QStandardItemModel(int(bonusClassChoices_.size()), 1, box);
            for (int row = 0; row < bonusClassChoices_.size(); ++row) {
                auto *entry = new QStandardItem(bonusClassChoices_[row].second);
                entry->setData(bonusClassChoices_[row].first, Qt::UserRole);
                model->setItem(row, 0, entry);
            }
            box->setModel(model);
        }
    }
    list_->setCurrentRow(selectedRow >= 0 ? selectedRow : list_->count() ? 0 : -1);
    loading_ = false;
    filter();
    showSelected();
}
void CustomSquadEditor::filter() {
    const auto text = search_->text().trimmed();
    int first = -1;
    for (int i = 0; i < list_->count(); ++i) {
        auto item = list_->item(i);
        const QString searchable = item->text() + " " + item->toolTip();
        item->setHidden(!searchable.contains(text, Qt::CaseInsensitive));
        if (first < 0 && !item->isHidden())
            first = i;
    }
    if (!list_->currentItem() || list_->currentItem()->isHidden())
        list_->setCurrentRow(first);
    if (!list_->currentItem())
        showSelected();
}
void CustomSquadEditor::showSelected() {
    if (loading_)
        return;
    const auto item = list_->currentItem();
    const bool valid = item && !item->isHidden();
    details_->setEnabled(valid);
    copy_->setEnabled(valid);
    remove_->setEnabled(valid);
    restore_->setEnabled(valid);
    editing_ = valid ? item->data(Qt::UserRole).toInt() : -1;
    if (valid) {
        display(project_->encounters()->customSquads().profiles().value(editing_));
    } else {
        reachabilityBanner_->setStyleSheet("");
        reachabilityBanner_->setText("Create a custom squad, or select an existing squad from the list.");
        setNotice(notice_, NoticeSeverity::Info, "Create a squad, or select one from the list.");
    }
}
void CustomSquadEditor::editAssignment(int scenarioKey, int slot) {
    flushPendingProjectRefresh(this);
    search_->clear();
    const int key = CustomSquads::key(scenarioKey, slot);
    for (int row = 0; row < list_->count(); ++row)
        if (list_->item(row)->data(Qt::UserRole).toInt() == key) {
            list_->setCurrentRow(row);
            showSelected();
            return;
        }
    CustomSquad squad;
    squad.scenarioKey = scenarioKey;
    squad.terrainSlot = slot;
    editing_ = -1;
    QSignalBlocker block(list_);
    list_->setCurrentRow(-1);
    details_->setEnabled(true);
    copy_->setEnabled(false);
    remove_->setEnabled(false);
    restore_->setEnabled(false);
    display(squad);
    setNotice(notice_, NoticeSeverity::Warning,
              "New squad for the selected map and terrain: click Apply squad to save it.");
}
void CustomSquadEditor::display(const CustomSquad &s) {
    loading_ = true;
    scenario_->setCurrentIndex(scenario_->findData(s.scenarioKey));
    terrain_->setCurrentIndex(terrain_->findData(s.terrainSlot));
    label_->setText(s.label);
    enabled_->setChecked(s.enabled);
    memberEditor_->setBaseLevel(scenarioBaseLevel(s.scenarioKey));
    memberEditor_->setMembers(s.members);
    persuasion_->setCurrentIndex(persuasion_->findData(s.fixedPersuasion ? 1 : 0));
    chance_->setValue(s.chance);
    retreat_->setValue(s.retreatHp);
    for (int i = 0; i < 3; ++i) {
        bonusClasses_[i]->setCurrentIndex(
            bonusClasses_[i]->findData(i < s.bonuses.size() ? s.bonuses[i].first : 0));
        bonuses_[i]->setValue(i < s.bonuses.size() ? s.bonuses[i].second : 10);
        const int rIdx = rewards_[i]->findData(s.rewards.outcomes[i]);
        rewards_[i]->setCurrentIndex(rIdx >= 0 ? rIdx : 0);
        weights_[i]->setValue(s.rewards.weights[i]);
    }
    clearNotice(notice_);
    loading_ = false;
    preview();
}
CustomSquad CustomSquadEditor::collect() const {
    CustomSquad s;
    s.scenarioKey = selected(scenario_);
    s.terrainSlot = selected(terrain_);
    s.label = label_->text();
    s.enabled = enabled_->isChecked();
    s.members = memberEditor_->members();
    s.fixedPersuasion = selected(persuasion_) == 1;
    s.chance = chance_->value();
    s.retreatHp = retreat_->value();
    for (int i = 0; i < 3; ++i) {
        const int id = selected(bonusClasses_[i]);
        if (id)
            s.bonuses << qMakePair(id, bonuses_[i]->value());
        s.rewards.outcomes[i] = selected(rewards_[i]);
        s.rewards.weights[i] = weights_[i]->value();
    }
    return s;
}
void CustomSquadEditor::newDraft(bool copy) {
    flushPendingProjectRefresh(this);
    try {
        CustomSquad s = copy ? collect() : CustomSquad{};
        const auto &profiles = project_->encounters()->customSquads().profiles();
        const int start = CustomSquads::key(s.scenarioKey, s.terrainSlot);
        int free = -1;
        for (int i = 0; i < 8192; ++i) {
            const int key = (start + i) % 8192;
            if (key % 32 < project_->encounters()->slotsPerPool() && !profiles.contains(key)) {
                free = key;
                break;
            }
        }
        if (free < 0)
            throw Error("Every scenario and terrain slot already has a squad");
        s.scenarioKey = free / 32;
        s.terrainSlot = free % 32;
        editing_ = -1;
        QSignalBlocker block(list_);
        list_->setCurrentRow(-1);
        details_->setEnabled(true);
        copy_->setEnabled(false);
        remove_->setEnabled(false);
        restore_->setEnabled(false);
        display(s);
        setNotice(notice_, NoticeSeverity::Warning,
                  "New squad draft: click Apply squad to save it to the project.");
    } catch (const std::exception &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
void CustomSquadEditor::apply() {
    auto focusForError = [this](const QString &msg) -> QWidget * {
        if (msg.contains("already has a squad", Qt::CaseInsensitive))
            return scenario_;
        if (msg.contains("label", Qt::CaseInsensitive) || msg.contains("ASCII", Qt::CaseInsensitive) ||
            msg.contains("card", Qt::CaseInsensitive))
            return label_;
        if (msg.contains("reward", Qt::CaseInsensitive) || msg.contains("weight", Qt::CaseInsensitive))
            return rewards_.value(0, nullptr);
        if (msg.contains("bonus", Qt::CaseInsensitive) || msg.contains("affinity", Qt::CaseInsensitive) ||
            msg.contains("persuasion", Qt::CaseInsensitive))
            return bonusClasses_.value(0, nullptr);
        if (msg.contains("formation", Qt::CaseInsensitive) || msg.contains("adjacent", Qt::CaseInsensitive) ||
            msg.contains("member", Qt::CaseInsensitive) || msg.contains("class", Qt::CaseInsensitive))
            return memberEditor_;
        return nullptr;
    };
    try {
        const auto row =
            CustomSquad::parse(collect().json(), int(project_->records(Table::Classes).size()));
        const int key = CustomSquads::key(row.scenarioKey, row.terrainSlot);
        auto next = *project_->encounters();
        if (key != editing_ && next.customSquads().profiles().contains(key))
            throw Error("That scenario and terrain slot already has a squad");
        if (editing_ >= 0 && key != editing_)
            next.removeCustomSquad(editing_ / 32, editing_ % 32);
        next.setCustomSquad(row, int(project_->records(Table::Classes).size()));
        next.customSquads().validateFormations(project_->classData());
        editing_ = key;
        const bool unchanged = next.json() == project_->encounters()->json();
        commit_(next, "Edit custom encounter squad");
        if (unchanged)
            refresh();
        else if (!isVisible())
            flushPendingProjectRefresh(this);
        setNotice(notice_, NoticeSeverity::Success, "Squad saved to the project.");
    } catch (const std::exception &e) {
        const QString msg = QString::fromUtf8(e.what());
        setNotice(notice_, NoticeSeverity::Error, msg, focusForError(msg));
    }
}
void CustomSquadEditor::remove(bool restore) {
    if (editing_ < 0)
        return;
    try {
        auto next = *project_->encounters();
        const int key = editing_;
        next.removeCustomSquad(key / 32, key % 32);
        if (restore) {
            const auto original =
                CustomSquads::load(project_->rom(), int(project_->records(Table::Classes).size()));
            if (original.profiles().contains(key))
                next.setCustomSquad(original.profiles()[key],
                                    int(project_->records(Table::Classes).size()));
        }
        const bool unchanged = next.json() == project_->encounters()->json();
        commit_(next, restore ? "Restore loaded custom squad" : "Remove custom encounter squad");
        if (unchanged)
            refresh();
        else if (!isVisible())
            flushPendingProjectRefresh(this);
    } catch (const std::exception &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
void CustomSquadEditor::preview() {
    if (loading_)
        return;
    clearNotice(notice_);
    const bool fixed = persuasion_->currentData().toInt() == 1;
    chance_->setEnabled(fixed);
    for (int i = 0; i < 3; ++i) {
        bonusClasses_[i]->setEnabled(fixed);
        bonuses_[i]->setEnabled(fixed && bonusClasses_[i]->currentData().toInt() != 0);
    }
    const auto total = weights_[0]->value() + weights_[1]->value() + weights_[2]->value();
    for (int i = 0; i < 3; ++i)
        odds_[i]->setText(
            total ? QString::number(100.0 * weights_[i]->value() / total, 'f', 1) + "%" : "-");
    try {
        const auto s = collect();
        updateReachability(s);
        if (editing_ < 0 ||
            project_->encounters()->customSquads().profiles().value(editing_).json() != s.json())
            setNotice(notice_, NoticeSeverity::Warning,
                      "Unapplied changes: click Apply squad to update the project.");
    } catch (const std::exception &e) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
} // namespace lordly
