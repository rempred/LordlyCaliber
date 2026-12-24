#include "app/content_refresh.h"
#include "app/custom_content.h"
#include "app/view_position.h"
#include "app/shop_editor.h"
#include "app/bugfix_note.h"
#include "app/notice_banner.h"
#include "engine/game_calendar.h"
#include <QSpinBox>
#include "app/item_picker.h"
#include <QButtonGroup>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QSplitter>
#include <QVBoxLayout>
namespace lordly {
class ShopCommand final : public QUndoCommand {
  public:
    ShopCommand(Project *project, QString label, QJsonObject before, QJsonObject after)
        : QUndoCommand(label), project_(project), before_(std::move(before)),
          after_(std::move(after)) {}
    void undo() override {
        project_->setShops(before_);
    }
    void redo() override {
        project_->setShops(after_);
    }

  private:
    Project *project_;
    QJsonObject before_, after_;
};
namespace {
class ShopFacilityCommand final : public QUndoCommand {
  public:
    ShopFacilityCommand(Project *project, Project after, const QString &label)
        : QUndoCommand(label), project_(project), before_(*project), after_(std::move(after)) {}
    void undo() override {
        *project_ = before_;
    }
    void redo() override {
        *project_ = after_;
    }

  private:
    Project *project_;
    Project before_, after_;
};
void setShop(Project &project, int townId, int shopId) {
    project.loadWorld();
    project.loadShops();
    if (shopId < 0 || shopId >= project.shops()->size())
        throw Error("Choose an existing shop");
    auto world = *project.world();
    auto town = world.town(townId);
    if (shopId && u8(town, 24) == 255)
        throw Error(
            "Mission objectives cannot open shops. Clear Mission objective in Sites first.");
    put8(town, 27, quint8(shopId));
    // The native town menu gives Shop priority over Witch's den. Assigning a
    // shop replaces that facility; removing a shop preserves other flags.
    put8(town, 25, quint8((u8(town, 25) & ~(shopId ? 3 : 1)) | (shopId ? 1 : 0)));
    world.setTown(townId, town);
    project.setWorld(world.json());
}
} // namespace
int addShop(Project *project, QUndoStack *undo, int townId) {
    auto next = *project;
    next.loadShops();
    const int id=next.createShop();
    auto shops = *next.shops();
    if (townId > 0) {
        ShopStock stock;
        stock.consumables = {1, 2, 3, 4, 5, 6, 8};
        shops.setStock(id, stock);
    }
    next.setShops(shops.json());
    if (townId > 0)
        setShop(next, townId, id);
    undo->push(new ShopFacilityCommand(project, std::move(next), "Add shop"));
    return id;
}
void assignShop(Project *project, QUndoStack *undo, int townId, int shopId) {
    auto next = *project;
    setShop(next, townId, shopId);
    if (next.manifest() != project->manifest())
        undo->push(
            new ShopFacilityCommand(project, std::move(next),
                                    shopId ? "Assign stronghold shop" : "Remove stronghold shop"));
}
ShopEditor::ShopEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                       QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)) {
    setObjectName("shopEditor");
    project_->loadWorld();
    project_->loadScenarios();
    project_->loadIconArtwork();
    auto layout = new QVBoxLayout(this);
    returnBar_ = new QWidget;
    returnBar_->setObjectName("shopReturnBar");
    auto returnLayout = new QHBoxLayout(returnBar_);
    returnLayout->setContentsMargins(0, 0, 0, 4);
    returnButton_ = new QPushButton("← Back to Scenario");
    returnButton_->setObjectName("shopBackToScenario");
    returnLayout->addWidget(returnButton_);
    returnLayout->addStretch();
    returnBar_->hide();
    layout->addWidget(returnBar_);
    connect(returnButton_, &QPushButton::clicked, this, [this] {
        const auto cb = std::move(returnCallback_);
        returnCallback_ = {};
        returnBar_->hide();
        if (cb)
            cb();
    });
    scope_ = new QComboBox;
    scope_->setObjectName("shopScope");
    scope_->addItems({"This scenario", "All shops"});
    scope_->setItemData(0, 0); scope_->setItemData(1, 1);
    scope_->setCurrentIndex(1);
    layout->addWidget(scope_);
    scopeNotice_ = new QLabel;
    scopeNotice_->setObjectName("shopScopeNotice");
    scopeNotice_->setWordWrap(true);
    scopeNotice_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    layout->addWidget(scopeNotice_);
    search_ = new QLineEdit;
    search_->setPlaceholderText("Find a shop by town, item name, or shop number…");
    search_->setClearButtonEnabled(true);
    search_->setObjectName("shopSearch");
    layout->addWidget(search_);
    auto add = new QPushButton("Add shop");
    add->setObjectName("shopAdd");
    auto shopActions=new QHBoxLayout;shopActions->addWidget(add);
    auto remove=new QPushButton("Delete shop");remove->setObjectName("deleteShop");shopActions->addWidget(remove);
    priceCalcToggle_ = new QPushButton("Price calculator");
    priceCalcToggle_->setObjectName("shopPriceCalculatorToggle");
    priceCalcToggle_->setCheckable(true);
    priceCalcToggle_->setChecked(true);
    shopActions->addWidget(priceCalcToggle_);
    shopActions->addStretch();layout->addLayout(shopActions);
    connect(remove,&QPushButton::clicked,this,[this]{if(selected()>=36)deleteCustomEntry(this,project_,undo_,"shops",selected());});
    connect(add, &QPushButton::clicked, this, [this] {
        try {
            const int id = addShop(project_, undo_);
            scope_->setCurrentIndex(1);
            search_->clear();
            shops_->setCurrentRow(id - 1);
        } catch (const Error &e) {
            setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
        }
    });
    auto split = new QSplitter;
    layout->addWidget(split, 1);
    shops_ = new QListWidget;
    shops_->setObjectName("shopList");
    shops_->setMinimumWidth(220);
    split->addWidget(shops_);
    details_ = new QWidget;
    auto detail = new QVBoxLayout(details_);
    heading_ = new QLabel;
    heading_->setWordWrap(true);
    auto font = heading_->font();
    font.setPointSize(font.pointSize() + 3);
    font.setBold(true);
    heading_->setFont(font);
    detail->addWidget(heading_);
    auto assignment = new QHBoxLayout;
    town_ = new QComboBox;
    town_->setObjectName("shopStronghold");
    town_->setEditable(true);
    town_->setInsertPolicy(QComboBox::NoInsert);
    town_->completer()->setFilterMode(Qt::MatchContains);
    town_->setMinimumContentsLength(30);
    town_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    town_->setToolTip("Every stronghold, grouped by scenario. A shared stronghold's shop changes "
                      "in all scenarios that use it.");
    assignment->addWidget(town_, 1);
    auto attach = new QPushButton("Assign to stronghold");
    attach->setObjectName("shopAssign");
    auto detach = new QPushButton("Remove stronghold's shop");
    detach->setObjectName("shopDetach");
    assignment->addWidget(attach);
    assignment->addWidget(detach);
    detail->addLayout(assignment);
    for (const auto button : {attach, detach})
        connect(button, &QPushButton::clicked, this, [this, button, attach] {
            try {
                if (town_->currentIndex() < 0 ||
                    town_->currentText() != town_->itemText(town_->currentIndex()))
                    throw Error("Choose a stronghold from the list");
                assignShop(project_, undo_, town_->currentData().toInt(),
                           button == attach ? selected() : 0);
            } catch (const Error &e) {
                setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
            }
        });
    auto inventories = new QHBoxLayout;
    inventories->addWidget(makeInventory(true));
    inventories->addWidget(makeInventory(false));
    detail->addLayout(inventories, 1);
    priceWarning_ = new QLabel;
    priceWarning_->setObjectName("shopZeroPriceWarning");
    priceWarning_->setWordWrap(true);
    priceWarning_->setStyleSheet("color: #c62828; font-weight: 600;");
    priceWarning_->hide();
    detail->addWidget(priceWarning_);
    auto sample = new QGroupBox("Purchase preview");
    auto sampleForm = new QVBoxLayout(sample);
    auto inputs = new QHBoxLayout;
    sampleForm->addLayout(inputs);
    auto number = [&](const QString &title, int low, int high, int initial) {
        inputs->addWidget(new QLabel(title));
        auto spin = new QSpinBox;
        spin->setObjectName("shopPreview" + title);
        spin->setRange(low, high);
        spin->setValue(initial);
        inputs->addWidget(spin);
        connect(spin, &QSpinBox::valueChanged, this, [this] { updatePurchase(); });
        return spin;
    };
    year_ = number("Year", 1, 999, 251);
    month_ = number("Month", 1, 15, 4);
    day_ = number("Day", 1, 31, 2);
    goth_ = number("Goth", 0, 9999999, 60000);
    owned_ = number("Owned", 0, 99, 0);
    purchase_ = new QLabel;
    purchase_->setWordWrap(true);
    purchase_->setObjectName("shopPurchaseResult");
    sampleForm->addWidget(purchase_);
    detail->addWidget(sample);
    connect(priceCalcToggle_, &QPushButton::toggled, sample, &QWidget::setVisible);
    auto actions = new QHBoxLayout;
    copyFrom_ = new QComboBox;
    copyFrom_->setObjectName("shopCopySource");
    auto copy = new QPushButton("Copy stock from…");
    copy->setObjectName("shopCopy");
    actions->addWidget(copy);
    actions->addWidget(copyFrom_, 1);
    auto reset = new QPushButton("Restore loaded stock");
    reset->setObjectName("shopRestore");
    actions->addWidget(reset);
    detail->addLayout(actions);
    notice_ = new QLabel;
    notice_->setWordWrap(true);
    detail->addWidget(notice_);
    bugfixNote_ = new QLabel;
    bugfixNote_->setObjectName("shopBugfixNote");
    bugfixNote_->setWordWrap(true);
    detail->addWidget(bugfixNote_);
    split->addWidget(details_);
    split->setStretchFactor(1, 1);
    split->setSizes({300, 950});
    connect(shops_, &QListWidget::currentRowChanged, this, [this] { refresh(); });
    connect(search_, &QLineEdit::textChanged, this, [this] { filter(); });
    connect(scope_, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
    connect(copy, &QPushButton::clicked, this, [this] {
        if (selected() > 0)
            edit("Copy shop stock", project_->shops()->stock(copyFrom_->currentData().toInt()));
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        if (selected() > 0)
            edit("Restore shop stock", project_->shops()->originalStock(selected()));
    });
    watchContentChanges(undo_, this, [this] {
        refresh();
        changed_();
    });
    shops_->setCurrentRow(0);
    refresh();
}
void ShopEditor::setPriceCalculatorExpanded(bool expanded) {
    if (priceCalcToggle_)
        priceCalcToggle_->setChecked(expanded);
}
QWidget *ShopEditor::makeInventory(bool equipment) {
    auto &inventory = equipment ? equipment_ : consumables_;
    const auto key = equipment ? QString("shopEquipment") : QString("shopConsumables");
    auto group = new QGroupBox(equipment ? "Equipment" : "Consumables");
    auto layout = new QVBoxLayout(group);
    inventory.count = new QLabel;
    layout->addWidget(inventory.count);
    inventory.list = new QListWidget;
    inventory.list->setObjectName(key + "List");
    layout->addWidget(inventory.list, 1);
    auto buttons = new QHBoxLayout;
    const QStringList labels = {"Add", "Remove", "Up", "Down"};
    QPushButton **buttonSlots[] = {&inventory.add, &inventory.remove, &inventory.up,
                                   &inventory.down};
    for (int action = 0; action < 4; ++action) {
        auto button = new QPushButton(labels[action]);
        button->setObjectName(key + labels[action]);
        *buttonSlots[action] = button;
        buttons->addWidget(button);
        connect(button, &QPushButton::clicked, this,
                [this, equipment, action] { change(equipment, action); });
    }
    layout->addLayout(buttons);
    connect(inventory.list, &QListWidget::currentRowChanged, this, [this, equipment] {
        auto &i = equipment ? equipment_ : consumables_;
        const auto row = i.list->currentRow();
        if (row >= 0) previewEquipment_ = equipment;
        updatePurchase();
        i.remove->setEnabled(row >= 0);
        i.up->setEnabled(row > 0);
        i.down->setEnabled(row >= 0 && row + 1 < i.list->count());
    });
    connect(inventory.list, &QListWidget::itemClicked, this, [this,equipment] {
        previewEquipment_ = equipment;
        updatePurchase();
    });
    return group;
}
void ShopEditor::updatePurchase() {
    if (!purchase_) return;
    const auto months = project_->rom().bytes().mid(0x5cf00, 15);
    const QSignalBlocker block(day_);
    day_->setMaximum(gameMonthLength(months, year_->value(), month_->value()));
    auto item = (previewEquipment_ ? equipment_ : consumables_).list->currentItem();
    if (!item) { purchase_->setText("Select a stocked item to check its price."); return; }
    const int id = item->data(Qt::UserRole).toInt();
    const auto table = previewEquipment_ ? Table::Items : Table::Consumables;
    const bool dated = previewEquipment_ && id == 250;
    const auto &spec = fields(table);
    const auto field = std::find_if(spec.cbegin(), spec.cend(), [](const auto &f){ return f.key == "price"; });
    if (field == spec.cend()) { purchase_->setText("Price unavailable."); return; }
    const int price = dated ? Shops::datedPrice(months, year_->value(), month_->value(), day_->value())
                            : project_->value(table, id, int(field - spec.cbegin()));
    const auto limit = Shops::purchaseLimit(price, goth_->value(), owned_->value());
    purchase_->setText(QString("%1 · %2 Goth each%3 · %4")
        .arg(itemName(previewEquipment_, id)).arg(price)
        .arg(dated ? " (set by game date)" : "")
        .arg(limit ? QString("Can buy %1").arg(*limit)
                   : QString("Warning: 0 Goth price crashes the game in shops (divide by zero). Set a positive price before exporting.")));
}
QString ShopEditor::itemName(bool equipment, int id) const {
    if (equipment)
        return project_->record(Table::Items, id).name.simplified();
    return project_->catalog()["CONSUMABLE_NAMES"].toObject()[QString::number(id)].toString(
        QString("Consumable %1").arg(id)).simplified();
}
int ShopEditor::selected() const {
    return shops_->currentItem() ? shops_->currentItem()->data(Qt::UserRole).toInt() : -1;
}
void ShopEditor::filter() {
    const auto query = search_->text().trimmed();
    QSet<int> assigned;
    if (scenario_ >= 0) {
        const auto &sites = project_->world()->scenario(scenario_).sites;
        for (int i = 0; i < project_->world()->siteCount(scenario_); ++i) {
            const auto town = project_->world()->town(u16(sites, 1 + i * 4));
            if ((u8(town, 25) & 1) && u8(town, 24) != 255) assigned.insert(u8(town, 27));
        }
    }
    int first = -1;
    for (int n = 0; n < shops_->count(); ++n) {
        auto row = shops_->item(n);
        row->setHidden(project_->contentDeleted("shops",row->data(Qt::UserRole).toInt()) ||
            (!scope_->currentIndex() && !assigned.contains(row->data(Qt::UserRole).toInt())) ||
            !row->data(Qt::UserRole + 1).toString().contains(query, Qt::CaseInsensitive));
        if (!row->isHidden() && first < 0) first = n;
    }
    if (!shops_->currentItem() || shops_->currentItem()->isHidden()) shops_->setCurrentRow(first);
    details_->setEnabled(selected() > 0);
    scopeNotice_->setText(!scope_->currentIndex() && assigned.isEmpty()
        ? "This scenario has no active shops. Select a town on its map to assign or create one, or open All shops."
        : "Editing stock affects every town using this shop.");
}
void ShopEditor::setScenario(int key) {
    if (scenario_ == key) return;
    scenario_ = key;
    refresh();
}
void ShopEditor::showAllShops() { scope_->setCurrentIndex(1); }
void ShopEditor::selectShop(int id, int town) {
    search_->clear();
    if (id > 0 && id < project_->shops()->size()) {
        shops_->setCurrentRow(id - 1);
        if (shops_->currentItem()->isHidden()) showAllShops();
        if (town >= 0) town_->setCurrentIndex(town_->findData(town));
    }
}
void ShopEditor::refresh() {
    const ViewPosition keepView(this);
    const int keep = selected(), copy = copyFrom_->currentData().toInt();
    QSignalBlocker block(shops_), copyBlock(copyFrom_);
    const int scroll = shops_->verticalScrollBar()->value();
    while (shops_->count() >= project_->shops()->size())
        delete shops_->takeItem(shops_->count() - 1);
    while (shops_->count() + 1 < project_->shops()->size()) {
        auto row = new QListWidgetItem(shops_);
        row->setData(Qt::UserRole, shops_->count());
    }
    copyFrom_->clear();
    for (int id = 1; id < project_->shops()->size(); ++id)
        if(!project_->contentDeleted("shops",id)) copyFrom_->addItem(QString("Shop %1 — %2").arg(id).arg(locations(id).join(", ")), id);
    shops_->setCurrentRow(qBound(0, keep - 1, shops_->count() - 1));
    copyFrom_->setCurrentIndex(qMax(0, copyFrom_->findData(copy)));
    findChild<QPushButton *>("shopAdd")->setEnabled(project_->nextContentId("shops",project_->shops()->size()) < 256);
    for (int n = 0; n < shops_->count(); ++n) {
        const auto id = n + 1;
        const auto &stock = project_->shops()->stock(id);
        const auto label = QString("Shop %1%2\n%3")
                               .arg(id)
                               .arg(stock == project_->shops()->originalStock(id) ? "" : " •")
                               .arg(locations(id).join(", "));
        auto searchable = label;
        for (auto item : stock.equipment)
            searchable += " " + itemName(true, item);
        for (auto item : stock.consumables)
            searchable += " " + itemName(false, item);
        shops_->item(n)->setText(label);
        shops_->item(n)->setData(Qt::UserRole + 1, searchable);
    }
    filter();
    const auto id = selected();
    findChild<QPushButton *>("deleteShop")->setEnabled(id>=36 && !project_->contentDeleted("shops",id));
    details_->setEnabled(id > 0);
    if (bugfixNote_) {
        const bool avail = bugfixAvailable(project_);
        bugfixNote_->setVisible(avail);
        if (avail) {
            const bool fix121 = bugfixOn(project_, "shop_equip_bit80_dup_and_sell_underflow");
            const bool fix124 = bugfixOn(project_, "shop_quantity_16bit_truncation");
            QStringList lines;
            lines << (fix121
                          ? QString("%1 active: shop equip-to-unit consumable duplication and sell-underflow exploits are fixed.")
                                .arg(bugfixLink("shop_equip_bit80_dup_and_sell_underflow", "Bugfix 1.21"))
                          : QString("Vanilla exploit: shop equip-to-unit duplication and 65,535-item sell underflow remain unless %1 is enabled.")
                                .arg(bugfixLink("shop_equip_bit80_dup_and_sell_underflow", "Bugfix 1.21")));
            lines << (fix124
                          ? QString("%1 active: wealthy buyers are no longer blocked by 16-bit quantity/price truncation.")
                                .arg(bugfixLink("shop_quantity_16bit_truncation", "Bugfix 1.24"))
                          : QString("High-Goth note: 16-bit truncation of player Goth / price can block wealthy buyers unless %1 is enabled.")
                                .arg(bugfixLink("shop_quantity_16bit_truncation", "Bugfix 1.24")));
            setBugfixNote(bugfixNote_, fix121 && fix124, lines.join("<br>"), lines.join("<br>"));
        }
    }
    if (id < 1)
        return;
    heading_->setText(QString("Shop %1 · %2").arg(id).arg(locations(id).join(", ")));
    const QSignalBlocker townBlock(town_);
    const int previousTown = town_->currentData().toInt();
    town_->clear();
    town_->addItem("Choose a stronghold…", -1);
    QSet<int> listed;
    for (const auto &scenario : project_->scenarios()->entries()) {
        if (!scope_->currentIndex() && scenario.key != scenario_) continue;
        const auto &sites = project_->world()->scenario(scenario.key).sites;
        for (int row = 0; row < project_->world()->siteCount(scenario.key); ++row) {
            const int townId = u16(sites, 1 + row * 4);
            listed.insert(townId);
            town_->addItem(QString("%1 · %2 / %3 [%4]")
                               .arg(scenario.key, 2, 10, QChar('0'))
                               .arg(scenario.name, project_->world()->townName(townId))
                               .arg(townId),
                           townId);
        }
    }
    for (int townId = 1; townId <= ScenarioWorld::townCount; ++townId)
        if (scope_->currentIndex() && !listed.contains(townId))
            town_->addItem(QString("Other strongholds / %1 [%2]")
                               .arg(project_->world()->townName(townId))
                               .arg(townId),
                           townId);
    int assigned = -1;
    for (int at = 1; at < town_->count(); ++at) {
        const int townId = town_->itemData(at).toInt();
        const auto town = project_->world()->town(townId);
        if (u8(town, 27) == id && (u8(town, 25) & 1) && u8(town, 24) != 255) {
            if (assigned < 0 || townId == previousTown)
                assigned = at;
        }
    }
    town_->setCurrentIndex(assigned < 0 ? 0 : assigned);
    shops_->doItemsLayout();
    shops_->verticalScrollBar()->setValue(scroll);
    for (bool equipment : {true, false}) {
        auto &i = equipment ? equipment_ : consumables_;
        const auto &stock = project_->shops()->stock(id);
        const auto &ids = equipment ? stock.equipment : stock.consumables;
        const auto capacity = equipment ? 50 : 30;
        const auto previous =
            i.list->currentItem() ? i.list->currentItem()->data(Qt::UserRole).toInt() : -1;
        const QSignalBlocker block(i.list);
        i.list->clear();
        for (auto item : ids) {
            auto row = new QListWidgetItem(
                QString("%1  ·  %2").arg(itemName(equipment, item)).arg(item), i.list);
            row->setData(Qt::UserRole, item);
            row->setIcon(
                QPixmap::fromImage(project_->iconArtwork()->image(item | (equipment ? 0 : 0x200))));
            if (item == previous)
                i.list->setCurrentItem(row);
        }
        i.count->setText(QString("%1 of %2 entries").arg(ids.size()).arg(capacity));
        i.add->setEnabled(ids.size() < capacity);
        if (i.list->currentRow() < 0 && i.list->count())
            i.list->setCurrentRow(0);
        const auto row = i.list->currentRow();
        i.remove->setEnabled(row >= 0);
        i.up->setEnabled(row > 0);
        i.down->setEnabled(row >= 0 && row + 1 < i.list->count());
    }
    if (!(previewEquipment_ ? equipment_ : consumables_).list->currentItem())
        previewEquipment_ = equipment_.list->currentItem() != nullptr;
    if (priceWarning_) {
        QStringList zeroPriced;
        const auto &stock = project_->shops()->stock(id);
        for (const auto item : stock.equipment) {
            if (item == 250 || item >= project_->records(Table::Items).size()) continue;
            if (u16(project_->record(Table::Items, item).bytes, 8) == 0)
                zeroPriced << QString("%1 (Item %2)").arg(itemName(true, item)).arg(item);
        }
        for (const auto item : stock.consumables) {
            if (item >= project_->records(Table::Consumables).size()) continue;
            if (u16(project_->record(Table::Consumables, item).bytes, 6) == 0)
                zeroPriced << QString("%1 (Consumable %2)").arg(itemName(false, item)).arg(item);
        }
        if (zeroPriced.isEmpty()) {
            priceWarning_->clear();
            priceWarning_->hide();
        } else {
            priceWarning_->setText(
                QString("Warning: Zero-price stock crashes the game in shops (divide by zero): %1. "
                        "Set a positive price before exporting.")
                    .arg(zeroPriced.join(", ")));
            priceWarning_->show();
        }
    }
    updatePurchase();
    clearNotice(notice_);
}
void ShopEditor::edit(const QString &label, const ShopStock &stock) {
    const auto id = selected();
    if (id < 1)
        return;
    try {
        auto next = *project_->shops();
        next.setStock(id, stock);
        if (next.json() != project_->shops()->json())
            undo_->push(new ShopCommand(project_, label, project_->shops()->json(), next.json()));
    } catch (const std::exception &error) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(error.what()));
    }
}
QStringList ShopEditor::locations(int id) const {
    QStringList names;
    for (int townId = 1; townId <= ScenarioWorld::townCount; ++townId) {
        const auto town = project_->world()->town(townId);
        if (u8(town, 27) == id && (u8(town, 25) & 1) && u8(town, 24) != 255)
            names << project_->world()->townName(townId);
    }
    return names.isEmpty() ? QStringList{"Unassigned"} : names;
}
QVector<quint16> ShopEditor::chooseItems(bool equipment) {
    const auto &stock = project_->shops()->stock(selected());
    const auto &existing = equipment ? stock.equipment : stock.consumables;
    return chooseRomItems(project_, this, equipment, existing, (equipment ? 50 : 30) - existing.size());
}
void ShopEditor::change(bool equipment, int operation) {
    const auto id = selected();
    if (id < 1)
        return;
    auto &i = equipment ? equipment_ : consumables_;
    auto stock = project_->shops()->stock(id);
    auto &ids = equipment ? stock.equipment : stock.consumables;
    const auto row = i.list->currentRow();
    if (operation == 0) {
        const auto selectedItems = chooseItems(equipment);
        if (selectedItems.isEmpty())
            return;
        ids += selectedItems;
    } else if (row < 0 || row >= ids.size())
        return;
    else if (operation == 1)
        ids.removeAt(row);
    else {
        const auto other = row + (operation == 2 ? -1 : 1);
        if (other < 0 || other >= ids.size())
            return;
        ids.swapItemsAt(row, other);
    }
    edit(operation == 0   ? "Add shop item"
         : operation == 1 ? "Remove shop item"
                          : "Reorder shop stock",
         stock);
    if (operation == 0)
        i.list->setCurrentRow(i.list->count() - 1);
}
void ShopEditor::setReturnCallback(const QString &label, std::function<void()> callback) {
    returnCallback_ = std::move(callback);
    if (returnButton_)
        returnButton_->setText(label.isEmpty() ? QStringLiteral("← Back to Scenario") : label);
    if (returnBar_)
        returnBar_->setVisible(bool(returnCallback_));
}
} // namespace lordly
