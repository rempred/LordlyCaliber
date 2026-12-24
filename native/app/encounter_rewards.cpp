#include "app/encounter_editor.h"
#include "app/encounter_labels.h"
#include "app/item_picker.h"
#include "app/notice_banner.h"
#include "app/view_position.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardItemModel>
#include <QTableWidget>
#include <QVBoxLayout>
namespace lordly {
namespace {
CreatureReward rewardAt(const Encounters &e, int id) {
    return id >= 0 ? e.rewards().row(id) : e.customSquads().profiles().value(-id - 1).rewards;
}
void setRewardAt(Encounters &e, int id, const CreatureReward &reward, int classCount) {
    if (id >= 0)
        e.setReward(id, reward);
    else {
        const int key = -id - 1;
        if (!e.customSquads().profiles().contains(key))
            throw Error("This custom squad no longer exists");
        auto squad = e.customSquads().profiles().value(key);
        squad.rewards = reward;
        e.setCustomSquad(squad, classCount);
    }
}
int secondaryClassFor(Project *p, int id) {
    const auto &rows = p->records(Table::Classes);
    if (id <= 0 || id >= rows.size() || rows[id].bytes.size() <= 69)
        return id;
    const int link = u8(rows[id].bytes, 69);
    return link ? link : id;
}
} // namespace

QWidget *EncounterEditor::createRewardsPage() {
    auto page = new QWidget;
    page->setObjectName("creatureRewardsPage");
    auto layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 4, 0, 0);
    auto explanation = new QLabel(
        "Choose a class for single-creature neutral encounters, or a custom squad for its own "
        "victory drops. Each entry has three weighted outcomes; zero weight excludes an outcome, "
        "and None with positive weight gives a chance of no drop. Mission squad drops are separate.");
    explanation->setWordWrap(true);
    layout->addWidget(explanation);

    auto filterRow = new QHBoxLayout;
    rewardSearch_ = new QLineEdit;
    rewardSearch_->setObjectName("rewardSearch");
    rewardSearch_->setPlaceholderText("Find a class, squad, scenario or ID...");
    rewardSearch_->setClearButtonEnabled(true);
    rewardUsedOnly_ = new QCheckBox("Used in neutral encounters only");
    rewardUsedOnly_->setObjectName("rewardUsedOnly");
    filterRow->addWidget(rewardSearch_, 1);
    filterRow->addWidget(rewardUsedOnly_);
    layout->addLayout(filterRow);

    auto split = new QSplitter;
    layout->addWidget(split, 1);
    rewardClasses_ = new QListWidget;
    rewardClasses_->setObjectName("rewardClasses");
    rewardClasses_->setIconSize(QSize(24, 24));
    split->addWidget(rewardClasses_);

    auto details = new QWidget;
    rewardDetails_ = details;
    auto detail = new QVBoxLayout(details);

    auto secRow = new QHBoxLayout;
    rewardSecondaryWarning_ = new QLabel;
    rewardSecondaryWarning_->setObjectName("rewardSecondaryWarning");
    rewardSecondaryWarning_->setWordWrap(true);
    rewardSecondaryWarning_->setContentsMargins(8, 6, 8, 6);
    rewardSecondaryWarning_->setStyleSheet(
        "QLabel { background: #fbf0d9; color: #6e4500; border: 1px solid #d4b06a; border-radius: 4px; }");
    rewardSecondaryWarning_->hide();
    rewardJumpSecondary_ = new QPushButton("Jump to secondary class");
    rewardJumpSecondary_->setObjectName("rewardJumpSecondary");
    rewardJumpSecondary_->hide();
    secRow->addWidget(rewardSecondaryWarning_, 1);
    secRow->addWidget(rewardJumpSecondary_);
    detail->addLayout(secRow);

    auto table = new QTableWidget(3, 3);
    table->setHorizontalHeaderLabels({"Outcome", "Weight", "Relative share"});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table->verticalHeader()->hide();
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    table->setFixedHeight(152);
    detail->addWidget(table);

    rewardChoices_.clear();
    rewardChoices_.reserve(350);
    rewardChoices_.append({0, QStringLiteral("None")});
    for (const auto kind : {Table::Items, Table::Consumables}) {
        const QString delDomain =
            kind == Table::Items ? QStringLiteral("items") : QStringLiteral("consumables");
        for (int id = 1; id < project_->records(kind).size(); ++id) {
            if (project_->contentDeleted(delDomain, id))
                continue;
            rewardChoices_.append(
                {(kind == Table::Items ? 0x8000 : 0) | id,
                 QString("%1 %2 · %3")
                     .arg(kind == Table::Items ? "Equipment" : "Consumable")
                     .arg(id)
                     .arg(project_->record(kind, id).name.simplified())});
        }
    }
    for (int slot = 0; slot < 3; ++slot) {
        table->setRowHeight(slot, 38);
        auto item = new RewardItemPicker(project_);
        item->setObjectName(QString("rewardItem_%1").arg(slot));
        auto *model = new QStandardItemModel(int(rewardChoices_.size()), 1, item);
        for (int row = 0; row < rewardChoices_.size(); ++row) {
            auto *entry = new QStandardItem(rewardChoices_[row].second);
            entry->setData(rewardChoices_[row].first, Qt::UserRole);
            model->setItem(row, 0, entry);
        }
        item->setModel(model);
        table->setCellWidget(slot, 0, item);
        rewardItems_ << item;
        auto weight = new QSpinBox;
        weight->setObjectName(QString("rewardWeight_%1").arg(slot));
        weight->setRange(0, 65535);
        table->setCellWidget(slot, 1, weight);
        rewardWeights_ << weight;
        auto odds = new QLabel;
        odds->setMargin(8);
        table->setCellWidget(slot, 2, odds);
        rewardOdds_ << odds;
        connect(weight, &QSpinBox::valueChanged, this, [this] { showRewardOdds(); });
    }
    auto actions = new QHBoxLayout;
    auto apply = new QPushButton("Apply rewards");
    apply->setObjectName("rewardApply");
    auto restore = new QPushButton("Restore loaded rewards");
    restore->setObjectName("rewardRestore");
    auto clear = new QPushButton("No rewards");
    clear->setObjectName("rewardClear");
    actions->addWidget(apply);
    actions->addWidget(restore);
    actions->addWidget(clear);
    detail->addLayout(actions);
    auto copyLayout = new QHBoxLayout;
    auto copy = new QPushButton("Copy rewards from...");
    copy->setObjectName("rewardCopy");
    rewardCopyFrom_ = new QComboBox;
    rewardCopyFrom_->setObjectName("rewardCopySource");
    copyLayout->addWidget(copy);
    copyLayout->addWidget(rewardCopyFrom_, 1);
    detail->addLayout(copyLayout);
    rewardNotice_ = new QLabel;
    rewardNotice_->setObjectName("rewardNotice");
    rewardNotice_->setWordWrap(true);
    detail->addWidget(rewardNotice_);
    detail->addStretch();
    split->addWidget(details);
    split->setSizes({310, 900});

    connect(rewardSearch_, &QLineEdit::textChanged, this, [this] { filterRewards(); });
    connect(rewardUsedOnly_, &QCheckBox::toggled, this, [this] { filterRewards(); });
    connect(rewardClasses_, &QListWidget::currentRowChanged, this, [this] { showReward(); });
    connect(rewardJumpSecondary_, &QPushButton::clicked, this, [this] {
        if (rewardSecondaryTarget_ > 0)
            selectReward(rewardSecondaryTarget_);
    });
    connect(apply, &QPushButton::clicked, this, [this] { applyReward(false); });
    connect(restore, &QPushButton::clicked, this, [this] { applyReward(true); });
    connect(clear, &QPushButton::clicked, this, [this] {
        if (!rewardClasses_->currentItem())
            return;
        try {
            auto next = *project_->encounters();
            setRewardAt(next, rewardClasses_->currentItem()->data(Qt::UserRole).toInt(),
                        CreatureReward{}, project_->records(Table::Classes).size());
            commit(next, "Remove class rewards");
            showReward();
        } catch (const std::exception &e) {
            setNotice(rewardNotice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
        }
    });
    connect(copy, &QPushButton::clicked, this, [this] {
        if (!rewardClasses_->currentItem())
            return;
        try {
            auto next = *project_->encounters();
            setRewardAt(next, rewardClasses_->currentItem()->data(Qt::UserRole).toInt(),
                        rewardAt(next, rewardCopyFrom_->currentData().toInt()),
                        project_->records(Table::Classes).size());
            commit(next, "Copy class rewards");
            showReward();
        } catch (const std::exception &e) {
            setNotice(rewardNotice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
        }
    });
    return page;
}
void EncounterEditor::refreshRewardClasses() {
    const ViewPosition keepView(this);
    if (!rewardClasses_)
        return;
    QVector<QPair<int, QString>> choices;
    choices.reserve(350);
    choices.append({0, QStringLiteral("None")});
    for (const auto kind : {Table::Items, Table::Consumables}) {
        const QString delDomain =
            kind == Table::Items ? QStringLiteral("items") : QStringLiteral("consumables");
        for (int id = 1; id < project_->records(kind).size(); ++id) {
            if (project_->contentDeleted(delDomain, id))
                continue;
            choices.append({(kind == Table::Items ? 0x8000 : 0) | id,
                            QString("%1 %2 · %3")
                                .arg(kind == Table::Items ? "Equipment" : "Consumable")
                                .arg(id)
                                .arg(project_->record(kind, id).name.simplified())});
        }
    }
    if (choices != rewardChoices_) {
        rewardChoices_ = std::move(choices);
        for (auto box : rewardItems_) {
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
    const auto selectedId = rewardClasses_->currentItem()
                                ? rewardClasses_->currentItem()->data(Qt::UserRole).toInt()
                                : -1;
    const auto copy = rewardCopyFrom_->currentData().toInt();
    QSignalBlocker block(rewardClasses_), copyBlock(rewardCopyFrom_);
    rewardClasses_->clear();
    rewardCopyFrom_->clear();
    QSet<int> used;
    for (int pool = 1; pool <= Encounters::poolCount; ++pool)
        for (int slot = 0; slot < project_->encounters()->slotsPerPool(); ++slot)
            for (int side = 0; side < 2; ++side) {
                const int cid = project_->encounters()->classAt(pool, slot, side);
                if (cid > 0) {
                    used.insert(cid);
                    used.insert(secondaryClassFor(project_, cid));
                }
            }
    for (const auto &squad : project_->encounters()->customSquads().profiles())
        for (const auto &member : squad.members)
            used.insert(member.classId);
    QVector<int> ordered;
    for (bool active : {true, false})
        for (int id = 1; id < project_->records(Table::Classes).size(); ++id)
            if (!project_->contentDeleted("classes", id) && used.contains(id) == active)
                ordered << id;
    int selectedRow = 0;
    const auto &profiles = project_->encounters()->customSquads().profiles();
    for (auto it = profiles.cbegin(); it != profiles.cend(); ++it) {
        const int id = -it.key() - 1;
        if (id == selectedId)
            selectedRow = rewardClasses_->count();
        const auto label = encounterSquadName(*project_, it.key()) +
                           QString(" · Scenario %1 / %2%3")
                               .arg(it->scenarioKey)
                               .arg(project_->encounters()->poolSlotLabel(it->terrainSlot),
                                    it->enabled ? "" : " (disabled)");
        auto item = new QListWidgetItem(label, rewardClasses_);
        item->setData(Qt::UserRole, id);
        item->setData(Qt::UserRole + 1, true); // Used in encounters
        if (!it->members.isEmpty())
            item->setIcon(QIcon(encounterClassPixmap(project_, it->members.first().classId, 24)));
        item->setToolTip("Custom squad victory drops. Encounter message: " + it->label);
        rewardCopyFrom_->addItem(label, id);
    }
    for (const int id : ordered) {
        if (id == selectedId)
            selectedRow = rewardClasses_->count();
        const auto label = QString("%1 · %2").arg(id).arg(
            QString(project_->record(Table::Classes, id).name).replace('\n', ' '));
        auto item = new QListWidgetItem(label, rewardClasses_);
        item->setData(Qt::UserRole, id);
        item->setData(Qt::UserRole + 1, used.contains(id));
        item->setIcon(QIcon(encounterClassPixmap(project_, id, 24)));
        item->setToolTip(used.contains(id) ? "Used in an encounter pool or custom squad"
                                           : "Not currently used in neutral encounters");
        rewardCopyFrom_->addItem(label, id);
    }
    rewardClasses_->setCurrentRow(selectedRow);
    rewardCopyFrom_->setCurrentIndex(qMax(0, rewardCopyFrom_->findData(copy)));
    filterRewards();
    showReward();
}
void EncounterEditor::filterRewards() {
    const auto query = rewardSearch_->text().trimmed();
    const bool usedOnly = rewardUsedOnly_ && rewardUsedOnly_->isChecked();
    for (int i = 0; i < rewardClasses_->count(); ++i) {
        auto item = rewardClasses_->item(i);
        const bool isUsed = item->data(Qt::UserRole + 1).toBool();
        const bool hide = (usedOnly && !isUsed) ||
                          (!query.isEmpty() && !item->text().contains(query, Qt::CaseInsensitive));
        item->setHidden(hide);
    }
    if (!rewardClasses_->currentItem() || rewardClasses_->currentItem()->isHidden()) {
        int first = -1;
        for (int i = 0; i < rewardClasses_->count(); ++i)
            if (!rewardClasses_->item(i)->isHidden()) {
                first = i;
                break;
            }
        rewardClasses_->setCurrentRow(first);
    }
}
void EncounterEditor::showReward() {
    rewardDetails_->setEnabled(rewardClasses_->currentItem() != nullptr);
    rewardSecondaryTarget_ = -1;
    if (rewardSecondaryWarning_)
        rewardSecondaryWarning_->hide();
    if (rewardJumpSecondary_)
        rewardJumpSecondary_->hide();
    if (!rewardClasses_->currentItem()) {
        rewardNotice_->setText("No matching class.");
        return;
    }
    const int id = rewardClasses_->currentItem()->data(Qt::UserRole).toInt();
    if (id > 0) {
        const int sec = secondaryClassFor(project_, id);
        if (sec != id && sec > 0 && sec < project_->records(Table::Classes).size()) {
            rewardSecondaryTarget_ = sec;
            const QString secName = project_->record(Table::Classes, sec).name.simplified();
            rewardSecondaryWarning_->setText(
                QString("In battle, single-creature victory drops look up secondary class ID %1 (%2) "
                        "rather than primary class %3. Edit Class %1 to change what this enemy drops.")
                    .arg(sec)
                    .arg(secName)
                    .arg(id));
            rewardSecondaryWarning_->show();
            rewardJumpSecondary_->setText(QString("Jump to %1 (%2)").arg(secName).arg(sec));
            rewardJumpSecondary_->show();
        }
    }
    const auto row = rewardAt(*project_->encounters(), id);
    for (int i = 0; i < 3; ++i) {
        QSignalBlocker block(rewardWeights_[i]);
        const int idx = rewardItems_[i]->findData(row.outcomes[i]);
        rewardItems_[i]->setCurrentIndex(idx >= 0 ? idx : 0);
        rewardWeights_[i]->setValue(row.weights[i]);
    }
    clearNotice(rewardNotice_);
    showRewardOdds();
}
void EncounterEditor::showRewardOdds() {
    if (rewardWeights_.size() != 3)
        return;
    int total = 0;
    for (auto w : rewardWeights_)
        total += w->value();
    for (int i = 0; i < 3; ++i)
        rewardOdds_[i]->setText(
            total ? QString("%1%").arg(100.0 * rewardWeights_[i]->value() / total, 0, 'f', 1)
                  : "Invalid total");
}
void EncounterEditor::applyReward(bool restore) {
    if (!rewardClasses_->currentItem())
        return;
    try {
        const int id = rewardClasses_->currentItem()->data(Qt::UserRole).toInt();
        CreatureReward value;
        if (restore) {
            if (id >= 0)
                value = CreatureRewards::load(project_->rom()).row(id);
            else
                value = CustomSquads::load(project_->rom(), project_->records(Table::Classes).size())
                            .profiles()
                            .value(-id - 1)
                            .rewards;
        } else {
            for (int i = 0; i < 3; ++i) {
                if (rewardItems_[i]->currentIndex() < 0 ||
                    rewardItems_[i]->currentText() !=
                        rewardItems_[i]->itemText(rewardItems_[i]->currentIndex()))
                    throw Error("Choose a reward from the item list");
                value.outcomes[i] = rewardItems_[i]->currentData().toInt();
                value.weights[i] = rewardWeights_[i]->value();
            }
        }
        auto next = *project_->encounters();
        setRewardAt(next, id, value, project_->records(Table::Classes).size());
        commit(next, restore ? "Restore class rewards" : "Edit class rewards");
        showReward();
        setNotice(rewardNotice_, NoticeSeverity::Success,
                  restore ? "Loaded rewards restored." : "Rewards applied to the project.");
    } catch (const std::exception &e) {
        setNotice(rewardNotice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
    }
}
} // namespace lordly
