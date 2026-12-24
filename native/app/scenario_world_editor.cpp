#include "app/content_refresh.h"
#include "app/shared_impact.h"
#include "app/scenario_world_editor.h"
#include "app/shop_editor.h"
#include "engine/event_flow.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QGridLayout>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {
class WorldCommand final : public QUndoCommand {
  public:
    WorldCommand(Project *p, const QString &label, QJsonObject before, QJsonObject after,
                 std::optional<QJsonObject> beforeMap = {},
                 std::optional<QJsonObject> afterMap = {})
        : QUndoCommand(label), p_(p), before_(std::move(before)), after_(std::move(after)),
          beforeMap_(std::move(beforeMap)), afterMap_(std::move(afterMap)) {}
    void undo() override {
        p_->setWorld(before_);
        if (beforeMap_)
            p_->setMapEdits(*beforeMap_);
    }
    void redo() override {
        p_->setWorld(after_);
        if (afterMap_)
            p_->setMapEdits(*afterMap_);
    }

  private:
    Project *p_;
    QJsonObject before_, after_;
    std::optional<QJsonObject> beforeMap_, afterMap_;
};
QSpinBox *spin(const QString &name, int maximum) {
    auto box = new QSpinBox;
    box->setObjectName(name);
    box->setRange(0, maximum);
    return box;
}
void select(QComboBox *box, int value) {
    int at = box->findData(value);
    if (at < 0) {
        box->addItem(QString("Loaded value %1").arg(value), value);
        at = box->count() - 1;
    }
    box->setCurrentIndex(at);
}
} // namespace
ScenarioWorldEditor::ScenarioWorldEditor(Project *project, QUndoStack *undo,
                                         std::function<void()> changed, QWidget *parent,
                                         const QString &prefix)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)),
      prefix_(prefix) {
    project_->loadWorld();
    project_->loadShops();
    setObjectName(prefix_ == "world" ? QString("mapWorldInspector") : prefix_ + "Inspector");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    siteFields_ = new QWidget;
    siteFields_->setObjectName(prefix_ + "SiteFields");
    layout->addWidget(siteFields_);
    auto siteLayout = new QVBoxLayout(siteFields_);
    siteLayout->setContentsMargins(0, 0, 0, 0);
    siteHelp_ = new QLabel;
    siteHelp_->setWordWrap(true);
    siteLayout->addWidget(siteHelp_);
    auto form = new QFormLayout;
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    siteLayout->addLayout(form);
    name_ = new QLineEdit;
    name_->setObjectName(prefix_ + "SiteName");
    name_->setMaxLength(20);
    form->addRow("Site name", name_);
    population_ = spin(prefix_ + "Population", 65535);
    form->addRow("Population", population_);
    morale_ = spin(prefix_ + "Morale", 127);
    form->addRow("Morale (0–127)", morale_);
    morale_->setToolTip("Compared with the capturing squad's average Alignment to determine the Chaos Frame change.");
    takeoverPenalty_ = new QCheckBox("Takeover penalty");
    takeoverPenalty_->setObjectName(prefix_ + "TakeoverPenalty");
    takeoverPenalty_->setToolTip("Adds 40 to the takeover score, making capture lower Chaos Frame. "
                                "This is independent of the site's starting allegiance. "
                                "Penalized sites support morale 0–126; 127 is reserved for mission objectives.");
    form->addRow(takeoverPenalty_);
    objective_ = new QCheckBox("Mission objective");
    objective_->setObjectName(prefix_ + "Objective");
    objective_->setToolTip("Store the special objective-site value instead of morale. This marks "
                           "an objective site and prevents its shop from opening; it does not "
                           "create or rewrite the mission's victory events.");
    form->addRow(objective_);
    type_ = new QComboBox;
    type_->setObjectName(prefix_ + "SiteType");
    type_->addItem("Town", 9);
    type_->addItem("Fort", 0x29);
    type_->addItem("Boss fort", 0x49);
    type_->addItem("Castle", 0x89);
    type_->setToolTip(
        "The game's stronghold category: town, fort, boss fort or castle. On added POIs, changing "
        "this also updates the 3D stronghold building unless Building visual is set to None.");
    form->addRow("Stronghold type", type_);
    buildingVisualLabel_ = new QLabel("Building visual");
    buildingVisual_ = new QComboBox;
    buildingVisual_->setObjectName(prefix_ + "BuildingVisual");
    buildingVisual_->addItem("Stronghold · Town", QStringLiteral("stronghold-town"));
    buildingVisual_->addItem("Stronghold · Fort", QStringLiteral("stronghold-fort"));
    buildingVisual_->addItem("Stronghold · Boss fort", QStringLiteral("stronghold-boss-fort"));
    buildingVisual_->addItem("Stronghold · Castle", QStringLiteral("stronghold-castle"));
    buildingVisual_->addItem("None (marker only)", QString());
    buildingVisual_->setToolTip(
        "3D stronghold model rendered on the battlefield for this added POI. Roof and banner "
        "colors follow live site allegiance (allied, enemy, neutral) in-game and in the editor.");
    form->addRow(buildingVisualLabel_, buildingVisual_);
    buildingVisualLabel_->setVisible(false);
    buildingVisual_->setVisible(false);
    auto facilityRow = new QGridLayout;
    for (const auto &label : {"Shop", "Witch’s den", "Treasure", "Mine"}) {
        auto check = new QCheckBox(label);
        check->setObjectName(QString("%1Facility%2").arg(prefix_).arg(facilities_.size()));
        facilities_ << check;
        if (facilities_.size() == 2)
            check->setToolTip(
                "Check to add a witch’s den, or clear to remove it. "
                "Changes apply to every scenario using the stronghold.");
        if (facilities_.size() > 2) {
            check->setText(facilities_.size() == 3 ? "Treasure flag"
                                                   : "Mine flag");
            check->setToolTip(
                "Original site capability flag. Its complete gameplay effect is not verified. This "
                "does not add a hidden treasure; use Add treasure on the Map tab for that.");
        }
        const int i = facilities_.size() - 1;
        facilityRow->addWidget(check, i / 2, i % 2);
    }
    form->addRow("Facilities", facilityRow);
    auto facilityHelp = new QLabel(
        "Changes apply automatically. Shop and Witch’s den replace each other. "
        "Export the ROM and enter the mission from the world map to test them.");
    facilityHelp->setWordWrap(true);
    form->addRow(facilityHelp);
    shop_ = spin(prefix_ + "Shop", project_->shops()->size() - 1);
    shop_->setSpecialValueText("None");
    shop_->setToolTip("Choose an existing inventory, or None to remove the shop. "
                      "Checking Shop creates an inventory when this site has none.");
    form->addRow("Shop ID", shop_);
    editShopButton_ = new QPushButton("Edit shop inventory…");
    editShopButton_->setObjectName(prefix_ + "EditShop");
    form->addRow(editShopButton_);
    connect(editShopButton_, &QPushButton::clicked, this, [this] {
        if (siteId() >= 0 && shop_->value() > 0 && editShop) editShop(shop_->value(), siteId());
    });
    allegiance_ = new QComboBox;
    allegiance_->setObjectName(prefix_ + "Allegiance");
    allegiance_->addItem("Keep loaded value", -1);
    allegiance_->addItem("Neutral", 0);
    allegiance_->addItem("Allied HQ (deployable)", 1);
    allegiance_->addItem("Allied stronghold (no deploy)", 3);
    allegiance_->addItem("Enemy", 2);
    form->addRow("Initial allegiance", allegiance_);
    auto eventsBox = new QGroupBox("Town events");
    eventsBox->setObjectName(prefix_ + "TownEventsGroup");
    auto eventsLayout = new QVBoxLayout(eventsBox);
    eventsLayout->setContentsMargins(6, 6, 6, 6);
    eventsLayout->setSpacing(4);
    townEventsEmpty_ = new QLabel("No arrival or stronghold events target this town yet.");
    townEventsEmpty_->setObjectName(prefix_ + "TownEventsEmpty");
    townEventsEmpty_->setWordWrap(true);
    townEventsEmpty_->setStyleSheet("color: #6a5233;");
    eventsLayout->addWidget(townEventsEmpty_);
    townEventsList_ = new QListWidget;
    townEventsList_->setObjectName(prefix_ + "TownEventsList");
    townEventsList_->setWordWrap(true);
    townEventsList_->setMaximumHeight(88);
    townEventsList_->setToolTip("Double-click a rule to open it in Scenarios → Events.");
    townEventsList_->hide();
    eventsLayout->addWidget(townEventsList_);
    connect(townEventsList_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        if (!item || !openTownEvent)
            return;
        openTownEvent(item->data(Qt::UserRole).toInt(),
                      item->data(Qt::UserRole + 1).toString(),
                      item->data(Qt::UserRole + 2).toInt());
    });
    addTownEventButton_ = new QPushButton("+ Add liberation / visit cutscene…");
    addTownEventButton_->setObjectName(prefix_ + "AddTownEvent");
    addTownEventButton_->setToolTip(
        "Create an Arrive at town rule for this stronghold (with optional once-only friendly liberation preset and cutscene).");
    eventsLayout->addWidget(addTownEventButton_);
    connect(addTownEventButton_, &QPushButton::clicked, this, [this] {
        if (siteRow_ >= 0 && addTownEvent)
            addTownEvent(siteRow_, name_->text().trimmed());
    });
    siteLayout->addWidget(eventsBox);
    auto restoreSite = new QPushButton("Restore loaded site metadata");
    restoreSite->setObjectName(prefix_ + "SiteRestore");
    restoreSite->setToolTip("Restore this site's name, morale, type, and facilities from the loaded ROM (Ctrl+Z undoes).");
    siteLayout->addWidget(restoreSite);
    siteLayout->addStretch();
    treasureFields_ = new QWidget;
    treasureFields_->setObjectName(prefix_ + "TreasureFields");
    layout->addWidget(treasureFields_);
    auto treasureLayout = new QVBoxLayout(treasureFields_);
    treasureLayout->setContentsMargins(0, 0, 0, 0);
    auto help = new QLabel(
        "Changes apply automatically and can be undone. Coordinates use the game's 0–255 map scale. Collection flags are shared across scenarios; "
        "editing an existing treasure retains its flag. New treasures receive an unused flag.");
    help->setWordWrap(true);
    treasureLayout->addWidget(help);
    flag_ = new QLabel;
    treasureLayout->addWidget(flag_);
    auto treasureForm = new QFormLayout;
    treasureForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    treasureLayout->addLayout(treasureForm);
    x_ = spin(prefix_ + "TreasureX", 255);
    z_ = spin(prefix_ + "TreasureZ", 255);
    treasureForm->addRow("X", x_);
    treasureForm->addRow("Z", z_);
    table_ = new QComboBox;
    table_->setObjectName(prefix_ + "TreasureTable");
    table_->addItem("Equipment", 1);
    table_->addItem("Consumable", 2);
    item_ = new QComboBox;
    item_->setObjectName(prefix_ + "TreasureItem");
    item_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    item_->setMinimumContentsLength(16);
    treasureForm->addRow("Item table", table_);
    treasureForm->addRow("Item", item_);
    auto remove = new QPushButton("Remove treasure");
    remove->setObjectName(prefix_ + "TreasureRemove");
    treasureLayout->addWidget(remove);
    treasureLayout->addStretch();
    auto restore = new QPushButton("Restore scenario treasure and allegiance");
    restore->setObjectName(prefix_ + "ScenarioRestore");
    restore->setToolTip("Restore all loaded treasure and initial site allegiances in this scenario.");
    layout->addWidget(restore);
    notice_ = new QLabel;
    notice_->setWordWrap(true);
    notice_->setObjectName(prefix_ + "Notice");
    layout->addWidget(notice_);
    for (int i = 0; i < facilities_.size(); ++i)
        connect(facilities_[i], &QCheckBox::toggled, this,
                [this, i](bool on) { setFacility(i, on); });
    // Commit only the changed field. Refresh and Undo must never save other
    // controls as accidental edits or reset a name while it is being typed.
    connect(name_, &QLineEdit::textEdited, this, [this](const QString &name) {
        editSite("Rename site", [name](QByteArray &record) {
            const auto bytes = name.toLatin1();
            if (QString::fromLatin1(bytes) != name)
                throw Error("Site names require printable ASCII");
            record.replace(1, 20, bytes + QByteArray(20 - bytes.size(), 0));
        });
    });
    for (auto input : {population_, morale_, shop_}) input->setKeyboardTracking(false);
    connect(population_, &QSpinBox::valueChanged, this, [this](int n) {
        editSite("Change site population", [n](QByteArray &r) { put16(r, 22, quint16(n)); });
    });
    connect(morale_, &QSpinBox::valueChanged, this, [this](int n) {
        if (!objective_->isChecked())
            editSite("Change site morale", [n](QByteArray &r) { put8(r, 24, quint8((u8(r, 24) & 0x80) | n)); });
    });
    connect(takeoverPenalty_, &QCheckBox::toggled, this, [this](bool on) {
        if (!objective_->isChecked())
            editSite("Change site takeover penalty", [on](QByteArray &r) {
                const int morale = u8(r, 24) & 127;
                if (on && morale == 127) throw Error("A penalized site can use morale 0–126.");
                put8(r, 24, quint8(morale | (on ? 0x80 : 0)));
            });
    });
    connect(objective_, &QCheckBox::toggled, this, [this](bool on) {
        const int n = on ? 255 : rememberedMorale_.value(siteId(), 50);
        editSite("Change site objective", [n](QByteArray &r) { put8(r, 24, quint8(n)); });
    });
    connect(type_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_ || siteId() < 0)
            return;
        const int type = type_->currentData().toInt();
        const int id = siteId();
        const bool isAdded = key_ > 0 && siteRow_ >= project_->world()->baseSiteCount(key_);
        if (isAdded && project_->mapEdits()) {
            const QString currentAsset = project_->mapEdits()->siteBuilding(key_, siteRow_);
            if (isStrongholdAsset(currentAsset)) {
                try {
                    auto nextWorld = *project_->world();
                    auto record = nextWorld.town(id);
                    put8(record, 26, quint8(type));
                    nextWorld.setTown(id, record);
                    auto nextMap = *project_->mapEdits();
                    const QString targetAsset = strongholdAssetForType(type);
                    nextMap.setSiteBuilding(key_, siteRow_, targetAsset);
                    nextMap.model(key_);
                    const auto beforeW = project_->world()->json(), afterW = nextWorld.json();
                    const auto beforeM = project_->mapEdits()->json(), afterM = nextMap.json();
                    if (beforeW != afterW || beforeM != afterM)
                        undo_->push(new WorldCommand(project_, "Change stronghold type", beforeW,
                                                     afterW, beforeM, afterM));
                    notice_->clear();
                    showSite();
                    return;
                } catch (const Error &e) {
                    notice_->setText(QString::fromUtf8(e.what()));
                }
            }
        }
        editSite("Change stronghold type", [type](QByteArray &r) { put8(r, 26, quint8(type)); });
    });
    connect(buildingVisual_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_ || key_ <= 0 || siteRow_ < 0 || !project_->mapEdits())
            return;
        const bool isAdded = siteRow_ >= project_->world()->baseSiteCount(key_);
        if (!isAdded)
            return;
        const QString asset = buildingVisual_->currentData().toString();
        try {
            auto nextMap = *project_->mapEdits();
            nextMap.setSiteBuilding(key_, siteRow_, asset);
            nextMap.model(key_);
            const auto beforeM = project_->mapEdits()->json(), afterM = nextMap.json();
            if (beforeM != afterM) {
                const auto curW = project_->world()->json();
                undo_->push(new WorldCommand(project_, "Change POI building visual", curW, curW,
                                             beforeM, afterM));
            }
            notice_->clear();
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
            showSite();
        }
    });
    connect(shop_, &QSpinBox::valueChanged, this, &ScenarioWorldEditor::setShop);
    connect(allegiance_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_ || siteId() < 0 || allegiance_->currentData().toInt() < 0) return;
        const int value = allegiance_->currentData().toInt(), key = key_, row = siteRow_;
        change("Change site allegiance", [key, row, value](ScenarioWorld &next) {
            next.setSiteAllegiance(key, row, value);
        });
        showSite();
    });
    connect(table_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_) return;
        const int table = table_->currentData().toInt();
        editTreasure("Change treasure item type", [table](QByteArray &r) {
            put8(r, 3, quint8(table));
            put16(r, 4, 1); // A valid item in either table; table and item undo together.
        });
    });
    connect(item_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_ || item_->currentIndex() < 0) return;
        const int item = item_->currentData().toInt();
        editTreasure("Change treasure item", [item](QByteArray &r) { put16(r, 4, quint16(item)); });
    });
    for (auto input : {x_, z_}) input->setKeyboardTracking(false);
    connect(x_, &QSpinBox::valueChanged, this, [this](int value) {
        editTreasure("Move treasure X", [value](QByteArray &r) { put8(r, 1, quint8(value)); });
    });
    connect(z_, &QSpinBox::valueChanged, this, [this](int value) {
        editTreasure("Move treasure Z", [value](QByteArray &r) { put8(r, 2, quint8(value)); });
    });
    connect(restoreSite, &QPushButton::clicked, this, [this] {
        if (siteId() >= 0)
            change("Restore site metadata", [this](ScenarioWorld &next) {
                next.restoreTown(siteId());
            });
    });
    connect(remove, &QPushButton::clicked, this, [this] {
        change("Remove scenario treasure", [this](ScenarioWorld &next) {
            next.removeTreasure(key_, treasureRow_);
        });
    });
    connect(restore, &QPushButton::clicked, this, [this] {
        if (key_ <= 0)
            return;
        try {
            auto next = *project_->world();
            next.restoreScenario(key_);
            std::optional<QJsonObject> beforeMap, afterMap;
            if (project_->world()->canResizeSites(key_)) {
                project_->loadMapEdits();
                auto nextMap = *project_->mapEdits();
                if (!nextMap.changes(key_).addedSites.isEmpty()) {
                    const auto shared = nextMap.sharedScenarios(key_);
                    for (const int sk : shared)
                        if (sk != key_) {
                            const int base = next.baseSiteCount(sk);
                            while (next.siteCount(sk) > base)
                                next.removeSite(sk, next.siteCount(sk) - 1);
                        }
                    nextMap.clearAddedSites(key_);
                    if (nextMap.json() != project_->mapEdits()->json()) {
                        beforeMap = project_->mapEdits()->json();
                        afterMap = nextMap.json();
                    }
                }
            }
            const auto before = project_->world()->json(), after = next.json();
            if (before != after || beforeMap.has_value())
                undo_->push(new WorldCommand(project_, "Restore scenario world data", before, after,
                                             beforeMap, afterMap));
            notice_->clear();
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
    watchContentChanges(undo_, this, [this] {
        cachedEventsKey_ = -1;
        refresh(key_);
        changed_();
    });
}
void ScenarioWorldEditor::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (townEventsDirty_)
        refreshTownEvents();
}
void ScenarioWorldEditor::refresh(int key) {
    // Undo can remove a newly created shop. Its ID may then be reused by a
    // different inventory, so stop remembering it as soon as it disappears.
    for (auto it = rememberedShops_.begin(); it != rememberedShops_.end();) {
        if (it.value() >= project_->shops()->size()) it = rememberedShops_.erase(it);
        else ++it;
    }
    if (key != key_) siteRow_ = treasureRow_ = -1;
    key_ = key;
    setEnabled(key_ > 0);
    if (key_ > 0) {
        if (siteRow_ >= project_->world()->siteCount(key_)) siteRow_ = -1;
        if (treasureRow_ >= ScenarioWorld::treasureCount(project_->world()->scenario(key_).treasures))
            treasureRow_ = -1;
    }
    showSite();
    showTreasure();
}
int ScenarioWorldEditor::siteId() const {
    if (key_ <= 0 || siteRow_ < 0 || siteRow_ >= project_->world()->siteCount(key_)) return -1;
    return u16(project_->world()->scenario(key_).sites, 1 + siteRow_ * 4);
}
void ScenarioWorldEditor::showSite() {
    if (loading_)
        return;
    siteFields_->setEnabled(siteId() >= 0);
    if (siteId() < 0)
        return;
    loading_ = true;
    const int id = siteId();
    const auto record = project_->world()->town(id);
    const auto name = project_->world()->townName(id);
    if (name_->text() != name) name_->setText(name);
    population_->setValue(u16(record, 22));
    const bool objective = u8(record, 24) == 255;
    if (!objective) rememberedMorale_[id] = u8(record, 24);
    const int morale = rememberedMorale_.value(id, 50);
    morale_->setMaximum(morale & 0x80 ? 126 : 127);
    morale_->setValue(morale & 127);
    objective_->setChecked(objective);
    takeoverPenalty_->setChecked(morale & 0x80);
    takeoverPenalty_->setEnabled(!objective && (morale & 127) != 127);
    morale_->setEnabled(!objective_->isChecked());
    select(type_, u8(record, 26));
    if (buildingVisual_ && buildingVisualLabel_) {
        const bool isAdded = key_ > 0 && siteRow_ >= project_->world()->baseSiteCount(key_);
        buildingVisualLabel_->setVisible(isAdded);
        buildingVisual_->setVisible(isAdded);
        if (isAdded) {
            const QString asset =
                project_->mapEdits() ? project_->mapEdits()->siteBuilding(key_, siteRow_) : QString();
            const int idx = buildingVisual_->findData(asset);
            buildingVisual_->setCurrentIndex(idx >= 0 ? idx : buildingVisual_->count() - 1);
        }
    }
    shop_->setMaximum(std::max(project_->shops()->size() - 1, int(u8(record, 27))));
    shop_->setValue(u8(record, 27));
    if (editShopButton_)
        editShopButton_->setEnabled(!objective && (u8(record, 25) & 1) && u8(record, 27) > 0);
    if ((u8(record, 25) & 1) && u8(record, 27)) rememberedShops_[id] = u8(record, 27);
    for (int i = 0; i < 4; ++i)
        facilities_[i]->setChecked(u8(record, 25) & (1 << i));
    const int raw = u16(project_->world()->scenario(key_).sites, 3 + siteRow_ * 4);
    const auto label = raw == 0                    ? "Neutral"
                       : raw == 4                  ? "Enemy"
                       : raw == 0x2012             ? "Allied HQ"
                       : raw == 0x2002 || raw == 2 ? "Allied stronghold"
                                                   : "Unclassified";
    allegiance_->setItemText(0, QString("Keep current: %1").arg(label));
    allegiance_->setToolTip(
        QString("Stored descriptor: 0x%1. An explicit choice uses the game's standard value.")
            .arg(raw, 4, 16, QChar('0')));
    allegiance_->setCurrentIndex(0);
    siteHelp_->setObjectName(prefix_ == "world" ? QString("townEditImpact") : prefix_ + "Impact");
    showEditImpact(siteHelp_, "Town details and shop are shared by these missions",
                   findProjectUses(*project_, "town", id), "Allegiance changes only the selected mission. Changes apply automatically and can be undone.");
    if (townEventsList_ && townEventsEmpty_) {
        if (isVisible())
            refreshTownEvents();
        else
            townEventsDirty_ = true;
    }
    loading_ = false;
}
void ScenarioWorldEditor::refreshTownEvents() {
    if (!townEventsList_ || !townEventsEmpty_)
        return;
    townEventsDirty_ = false;
    const QSignalBlocker blockEvents(townEventsList_);
    townEventsList_->clear();
    if (siteId() < 0)
        return;
    try {
        project_->loadSceneEvents();
        project_->loadScenePrograms();
        const QJsonObject curEdits = project_->sceneEvents()->flagEdits();
        if (cachedEventsKey_ != key_ || cachedEventsEdits_ != curEdits) {
            cachedTownEvents_.clear();
            cachedEventsKey_ = key_;
            cachedEventsEdits_ = curEdits;
            for (int evRow : project_->sceneEvents()->scenarioRows(key_)) {
                QMap<QString, int> authoredTargets;
                for (const auto &v :
                     curEdits[QString::number(evRow)].toObject()["trees"].toArray()) {
                    const auto t = v.toObject();
                    authoredTargets[t["id"].toString()] = t["target"].toInt(-1);
                }
                const auto events = EventFlow::read(project_->rom(), *project_->sceneEvents(),
                                                    *project_->scenePrograms(), evRow);
                for (const auto &ev : events) {
                    if (ev.group != 1 && ev.group != 2)
                        continue;
                    const int tgt =
                        !ev.authoredId.isEmpty()
                            ? authoredTargets.value(ev.authoredId, -1)
                            : (ev.triggerFields.isEmpty() ? -1 : ev.triggerFields.first().value);
                    if (tgt <= 0)
                        continue;
                    cachedTownEvents_.insert(
                        tgt, {evRow, ev.authoredId, ev.entry,
                              QString("%1 · %2").arg(ev.trigger, ev.title)});
                }
            }
        }
        const auto matches = cachedTownEvents_.values(siteRow_ + 1);
        for (auto it = matches.crbegin(); it != matches.crend(); ++it) {
            auto *item = new QListWidgetItem(it->label, townEventsList_);
            item->setData(Qt::UserRole, it->evRow);
            item->setData(Qt::UserRole + 1, it->authoredId);
            item->setData(Qt::UserRole + 2, it->entryOffset);
        }
    } catch (const std::exception &) {
    }
    const bool hasRules = townEventsList_->count() > 0;
    townEventsList_->setVisible(hasRules);
    townEventsEmpty_->setVisible(!hasRules);
}
void ScenarioWorldEditor::editSite(const QString &label,
                                  const std::function<void(QByteArray &)> &edit) {
    if (loading_ || siteId() < 0) return;
    const int id = siteId();
    change(label, [id, &edit](ScenarioWorld &next) {
        auto record = next.town(id);
        edit(record);
        next.setTown(id, record);
    });
    showSite(); // Roll invalid input back to the unchanged project, too.
}
void ScenarioWorldEditor::setShop(int id) {
    if (loading_ || siteId() < 0) return;
    try {
        assignShop(project_, undo_, siteId(), id);
        notice_->clear();
    } catch (const Error &e) {
        showSite();
        notice_->setText(QString::fromUtf8(e.what()));
    }
}
void ScenarioWorldEditor::setFacility(int bit, bool enabled) {
    if (loading_ || siteId() < 0) return;
    if (bit == 0) {
        if (!enabled) { setShop(0); return; }
        const int id = siteId();
        int shop = u8(project_->world()->town(id), 27);
        if (!shop) shop = rememberedShops_.value(id);
        if (shop > 0 && shop < project_->shops()->size()) { setShop(shop); return; }
        try {
            addShop(project_, undo_, id);
            notice_->clear();
        } catch (const Error &e) {
            showSite();
            notice_->setText(QString::fromUtf8(e.what()));
        }
        return;
    }
    editSite("Change site facility", [bit, enabled](QByteArray &record) {
        int flags = u8(record, 25);
        flags = enabled ? flags | (1 << bit) : flags & ~(1 << bit);
        if (bit == 1 && enabled) {
            flags &= ~1;
            put8(record, 27, 0);
        }
        put8(record, 25, quint8(flags));
    });
}
void ScenarioWorldEditor::fillItems() {
    item_->clear();
    const int table = table_->currentData().toInt();
    if (table != 1 && table != 2)
        return;
    for (const auto &r : project_->records(table == 1 ? Table::Items : Table::Consumables))
        item_->addItem(QString("%1 · %2").arg(r.id).arg(r.name.simplified()), r.id);
}
void ScenarioWorldEditor::editTreasure(const QString &label,
                                      const std::function<void(QByteArray &)> &edit) {
    if (loading_ || key_ <= 0 || treasureRow_ < 0) return;
    const int key = key_, row = treasureRow_;
    change(label, [key, row, &edit](ScenarioWorld &next) {
        auto record = ScenarioWorld::treasureRecord(next.scenario(key).treasures, row);
        edit(record);
        next.setTreasure(key, row, record);
    });
    showTreasure();
}
void ScenarioWorldEditor::selectObject(bool treasure, int row) {
    if (treasure) {
        treasureRow_ = row;
        showTreasure();
    } else {
        siteRow_ = row;
        showSite();
    }
    siteFields_->setVisible(!treasure);
    treasureFields_->setVisible(treasure);
    notice_->clear();
}
void ScenarioWorldEditor::showTreasure() {
    if (loading_)
        return;
    treasureFields_->setEnabled(key_ > 0 && treasureRow_ >= 0);
    if (key_ <= 0 || treasureRow_ < 0)
        return;
    loading_ = true;
    const auto r = ScenarioWorld::treasureRecord(project_->world()->scenario(key_).treasures,
                                                 treasureRow_);
    x_->setValue(u8(r, 1));
    z_->setValue(u8(r, 2));
    select(table_, u8(r, 3));
    fillItems();
    select(item_, u16(r, 4));
    flag_->setText(QString("Collection flag %1 · %2 of 16 scene slots used")
                       .arg(u8(r, 0))
                       .arg(ScenarioWorld::treasureCount(project_->world()->scenario(key_).treasures)));
    loading_ = false;
}
void ScenarioWorldEditor::change(const QString &label,
                                 const std::function<void(ScenarioWorld &)> &edit) {
    if (key_ <= 0)
        return;
    try {
        auto next = *project_->world();
        edit(next);
        const auto before = project_->world()->json(), after = next.json();
        if (before != after)
            undo_->push(new WorldCommand(project_, label, before, after));
        notice_->clear();
    } catch (const Error &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}
} // namespace lordly
