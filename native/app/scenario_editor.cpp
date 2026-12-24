#include "app/content_refresh.h"
#include "app/view_position.h"
#include "app/scenario_editor.h"
#include "app/notice_banner.h"
#include "app/workspace_registry.h"
#include "app/scenario_route_editor.h"
#include "app/squad_order_editor.h"
#include "engine/new_campaign.h"
#include "app/game_rules_editor.h"
#include "app/scenario_squad_panel.h"
#include "app/scenario_map_editor.h"
#include "app/scenario_event_editor.h"
#include "app/scenario_world_editor.h"
#include "app/shop_editor.h"
#include "app/encounter_editor.h"
#include "app/sound_output.h"
#include "engine/sound_preview.h"
#include <QCheckBox>
#include <QHideEvent>
#include <QMessageBox>
#include <QTimeEdit>
#include <QGroupBox>
#include <QComboBox>
#include <QCompleter>
#include <QFile>
#include <QFormLayout>
#include <QGridLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScopedValueRollback>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QTabBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QElapsedTimer>
#include <algorithm>
#include <cstdio>

namespace lordly {
class ScenarioCommand final : public QUndoCommand {
  public:
    ScenarioCommand(Project *project, const QString &label, QJsonObject before, QJsonObject after)
        : QUndoCommand(label), project_(project), before_(std::move(before)),
          after_(std::move(after)) {}
    void undo() override {
        project_->setScenarios(before_);
    }
    void redo() override {
        project_->setScenarios(after_);
    }

  private:
    Project *project_;
    QJsonObject before_, after_;
};
static QComboBox *choice(const QString &name) {
    auto box = new QComboBox;
    box->setObjectName(name);
    box->setEditable(true);
    box->setInsertPolicy(QComboBox::NoInsert);
    box->completer()->setCompletionMode(QCompleter::PopupCompletion);
    box->completer()->setFilterMode(Qt::MatchContains);
    box->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    return box;
}
static void selectValue(QComboBox *box, int value) {
    auto index = box->findData(value);
    if (index < 0) {
        box->addItem(QString("Original value %1").arg(value), value);
        index = box->count() - 1;
    }
    box->setCurrentIndex(index);
}
static int selected(QComboBox *box) {
    if (box->currentIndex() < 0 || box->currentText() != box->itemText(box->currentIndex()))
        throw Error("Choose a listed value or finish the search before applying");
    return box->currentData().toInt();
}
static void revealAncestors(QWidget *widget) {
    if (!widget) return;
    for (auto parent = widget->parentWidget(); parent; parent = parent->parentWidget()) {
        if (auto tabs = qobject_cast<QTabWidget *>(parent))
            for (int i = 0; i < tabs->count(); ++i)
                if (tabs->widget(i) == widget || tabs->widget(i)->isAncestorOf(widget))
                    tabs->setCurrentIndex(i);
        if (auto stack = qobject_cast<QStackedWidget *>(parent))
            for (int i = 0; i < stack->count(); ++i)
                if (stack->widget(i) == widget || stack->widget(i)->isAncestorOf(widget))
                    stack->setCurrentIndex(i);
    }
}
static QIcon squadLeaderPortraitIcon(Project *project, const ClassData &classes, int classId,
                                     bool allied) {
    QImage portrait;
    try {
        project->loadAvatarArtwork();
        if (project->avatarArtwork()) {
            const int sel = allied ? 0 : 1;
            auto words = project->avatarArtwork()->words(classes, classId, sel);
            if (words.isEmpty())
                words = project->avatarArtwork()->words(classes, classId, 1 - sel);
            if (!words.isEmpty())
                portrait = AvatarArtwork::render(words);
        }
    } catch (const Error &) {
    }
    if (portrait.isNull())
        return {};
    QImage badge(32, 32, QImage::Format_ARGB32_Premultiplied);
    badge.fill(Qt::transparent);
    QPainter p(&badge);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPainterPath clip;
    clip.addEllipse(QRectF(1.5, 1.5, 29.0, 29.0));
    p.save();
    p.setClipPath(clip);
    p.fillRect(badge.rect(), QColor("#1d1a16"));
    const int side = std::min(portrait.width(), portrait.height());
    p.drawImage(QRectF(1.5, 1.5, 29.0, 29.0), portrait,
                QRectF((portrait.width() - side) / 2.0, (portrait.height() - side) / 2.0, side,
                       side));
    p.restore();
    p.setPen(QPen(allied ? QColor("#69c9f0") : QColor("#f08780"), 1.8));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QRectF(1.5, 1.5, 29.0, 29.0));
    return QIcon(QPixmap::fromImage(badge));
}
ScenarioEditor::ScenarioEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                               QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), changed_(std::move(changed)) {
    setObjectName("scenarioEditor");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto navigation = navigation_ = new QTabBar;
    navigation->setObjectName("scenarioNavigation");
    navigation->setExpanding(false);
    navigation->setUsesScrollButtons(true);
    navigation->setMinimumWidth(160);
    navigation->setDrawBase(false);
    auto navigationRow = new QHBoxLayout;
    auto browse = new QPushButton("◂ Scenarios");
    browse->setCheckable(true);
    browse->setChecked(true);
    browse->setObjectName("scenarioBrowse");
    browse->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
    browse->setToolTip("Show or hide the scenario mission list (Ctrl+B).");
    browse->setStyleSheet(
        "QPushButton { padding: 4px 9px; margin-right: 6px; font-weight: bold; "
        "background: #e9d7b1; color: #3d2817; border: 1px solid #9f865d; border-radius: 4px; }"
        "QPushButton:checked { background: #dfd0ae; color: #3d2817; border: 1px solid #7d643d; }");
    navigationRow->addWidget(browse);
    navigationRow->addWidget(navigation);
    auto title = new QLabel;
    title->setObjectName("scenarioCurrentTitle");
    title->setMinimumWidth(0);
    title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    navigationRow->addWidget(title, 1);
    auto story=new QPushButton("Story connections…");story->setObjectName("scenarioStoryConnections");navigationRow->addWidget(story);
    connect(story,&QPushButton::clicked,this,[this]{if(key()>=0&&openStoryline)openStoryline(key());});
    auto test = new QPushButton("Test this mission…"); test->setObjectName("scenarioTestMission");
    navigationRow->addWidget(test);
    connect(test, &QPushButton::clicked, this, [this] { if (key() >= 0 && testScenario) testScenario(key()); });
    layout->addLayout(navigationRow);
    auto content = new QWidget;
    auto contentLayout = new QVBoxLayout(content);
    layout->addWidget(content, 1);
    auto split = new QSplitter;
    contentLayout->addWidget(split);
    auto picker = new QWidget;
    auto pickerLayout = new QVBoxLayout(picker);
    pickerLayout->setContentsMargins(0, 0, 0, 0);
    search_ = new QLineEdit;
    search_->setObjectName("scenarioSearch");
    search_->setPlaceholderText("Find a scenario…");
    search_->setToolTip("Search by map, title, branch, or runtime key");
    search_->setClearButtonEnabled(true);
    pickerLayout->addWidget(search_);
    scenarios_ = new QListWidget;
    scenarios_->setObjectName("scenarioList");
    scenarios_->setMinimumWidth(150);
    scenarios_->setWordWrap(true);
    scenarios_->setSpacing(2);
    pickerLayout->addWidget(scenarios_, 1);
    split->addWidget(picker);
    connect(browse, &QPushButton::toggled, this, [picker, browse](bool visible) {
        picker->setVisible(visible);
        browse->setText(visible ? "◂ Scenarios" : "▸ Scenarios");
    });
    details_ = new QWidget;
    auto detail = new QVBoxLayout(details_);
    detail->setContentsMargins(0, 0, 0, 0);
    scenarioBanner_ = new QLabel;
    scenarioBanner_->setObjectName("scenarioSpecialNotice");
    scenarioBanner_->setWordWrap(true);
    scenarioBanner_->setStyleSheet(
        "QLabel { color: #54370e; background: #fff3d6; border-bottom: 1px solid #d4b06a; padding: 5px 8px; }");
    scenarioBanner_->hide();
    detail->addWidget(scenarioBanner_);
    auto pages = pages_ = new QStackedWidget;
    pages->setProperty("navigationBar", QVariant::fromValue<QObject *>(navigation));
    pages->setObjectName("scenarioPages");
    detail->addWidget(pages, 1);
    connect(navigation, &QTabBar::currentChanged, pages, &QStackedWidget::setCurrentIndex);
    connect(pages, &QStackedWidget::currentChanged, navigation, &QTabBar::setCurrentIndex);
    auto addPage = [&](QWidget *page, const QString &title) {
        pages->addWidget(page);
        navigation->addTab(title);
    };
    auto squadPage = squadPage_ = new QWidget;
    auto squadLayout = new QVBoxLayout(squadPage);
    squadLayout->setContentsMargins(0, 0, 0, 0);
    auto top = new QHBoxLayout;
    top->addWidget(new QLabel("Base level"));
    base_ = new QSpinBox;
    base_->setObjectName("scenarioBase");
    base_->setRange(1, 99);
    top->addWidget(base_);
    base_->setKeyboardTracking(false);
    top->addWidget(new QLabel("This mission · Applied automatically"));
    auto restore = new QPushButton("Restore loaded scenario");
    restore->setObjectName("scenarioRestoreLoaded");
    top->addWidget(restore);
    top->addStretch();
    squadLayout->addLayout(top);
    auto body = new QSplitter;
    squadLayout->addWidget(body, 1);
    const bool prof = qEnvironmentVariable("LORDLY_PROFILE_LOAD") == "1";
    QElapsedTimer profTimer;
    if (prof) profTimer.start();
    auto profMark = [&](const char *label) {
        if (prof)
            std::fprintf(stderr, "[profile] scenario.%s=%lldms\n", label, profTimer.restart());
    };
    map_ = new ScenarioMapEditor(
        project_, undo_,
        [this](const Scenarios &next, const QString &label) { commit(next, label); },
        [this, pages, squadPage](MapObject kind, int row) {
            if (kind == MapObject::Squad) {
                squads_->setCurrentRow(row);
                pages->setCurrentWidget(squadPage);
            } else if (kind == MapObject::Waypoint) {
                map_->openWaypoint(row);
                pages->setCurrentWidget(map_);
            }
        });
    addPage(map_, "Map");
    profMark("map");
    addPage(squadPage, "Squads");
    auto settingsPage = new QWidget;
    settingsPage->setObjectName("scenarioSettings");
    auto settingsLayout = new QVBoxLayout(settingsPage);
    auto baseBox = new QGroupBox("Mission level baseline");
    auto baseForm = new QFormLayout(baseBox);
    settingsBase_ = new QSpinBox;
    settingsBase_->setObjectName("scenarioSettingsBase");
    settingsBase_->setRange(1, 99);
    settingsBase_->setKeyboardTracking(false);
    baseForm->addRow("Base level", settingsBase_);
    auto baseHelp = new QLabel(
        "Each deployed squad member's effective level equals this mission base level plus the member's level offset (also shown in Squads).");
    baseHelp->setWordWrap(true);
    baseForm->addRow(baseHelp);
    settingsLayout->addWidget(baseBox);
    connect(settingsBase_, &QSpinBox::valueChanged, this, [this](int val) {
        if (loading_ || key() < 0)
            return;
        base_->setValue(val);
    });
    auto clockBox = new QGroupBox("Mission starting time");
    auto clockForm = new QFormLayout(clockBox);
    missionTime_ = new QTimeEdit;
    missionTime_->setDisplayFormat("HH:mm");
    missionTime_->setKeyboardTracking(false);
    missionTime_->setObjectName("scenarioStartingTime");
    clockForm->addRow("Start at", missionTime_);
    auto timeHelp = new QLabel("Applies when entering this mission from the world map. A suspended mission keeps its saved clock. Daylight runs from 06:00 to 18:00.");
    timeHelp->setWordWrap(true);
    clockForm->addRow(timeHelp);
    settingsLayout->addWidget(clockBox);
    clockRule_ = new GameRulesEditor(project_, undo_, changed_, {"clock"});
    settingsLayout->addWidget(clockRule_);
    auto rewardBox = new QGroupBox("Completion item reward");
    auto rewardForm = new QFormLayout(rewardBox);
    auto rewardHelp = new QLabel("The completion screen awards the primary boss item. If that item was already collected or is None, it uses the fallback boss item. These choices also update the corresponding squad's drop.");
    rewardHelp->setWordWrap(true);
    rewardForm->addRow(rewardHelp);
    for (int i = 0; i < 2; ++i) {
        missionRewards_[i] = choice(QString("scenarioMissionReward%1").arg(i));
        rewardForm->addRow(i ? "Fallback boss item" : "Primary boss item", missionRewards_[i]);
        connect(missionRewards_[i], &QComboBox::activated, this, [this, i] {
            if (loading_ || key() < 0) return;
            change("Change completion item reward", [this, i](Scenarios &next) {
                const int value = selected(missionRewards_[i]);
                const auto rows = next.scenario(key()).layout.deployments;
                for (int row = 0; row < rows.size(); ++row) {
                    if ((u8(rows[row], 0) & 127) != 30 + i) continue;
                    auto record = rows[row];
                    put8(record, 10, (value & 0x8000) ? 1 : 0);
                    put16(record, 11, quint16(value & 0x7fff));
                    next.setDeployment(key(), row, record, project_->classData());
                    return;
                }
            });
        });
    }
    settingsLayout->addWidget(rewardBox);
    auto bgmBox = new QGroupBox("Stage map music");
    bgmBox->setObjectName("scenarioBgmGroup");
    auto bgmForm = new QFormLayout(bgmBox);
    auto bgmRow = new QWidget;
    auto bgmRowLayout = new QHBoxLayout(bgmRow);
    bgmRowLayout->setContentsMargins(0, 0, 0, 0);
    bgmTrack_ = new QComboBox;
    bgmTrack_->setObjectName("scenarioBgmTrack");
    for (const auto &song : songCatalog()) {
        const QString text = song.empty
            ? QString("%1. %2 (empty)").arg(song.id).arg(song.name)
            : QString("%1. %2").arg(song.id).arg(song.name);
        bgmTrack_->addItem(text, song.id);
    }
    bgmPlay_ = new QPushButton("Play");
    bgmPlay_->setObjectName("scenarioBgmAudition");
    bgmRestore_ = new QPushButton("Restore retail track");
    bgmRestore_->setObjectName("scenarioBgmRestore");
    bgmRowLayout->addWidget(bgmTrack_, 1);
    bgmRowLayout->addWidget(bgmPlay_);
    bgmRowLayout->addWidget(bgmRestore_);
    bgmForm->addRow("Track", bgmRow);
    auto bgmHelp = new QLabel(
        "Background music played on this scenario's stage map. Click Play to audition the selected track.");
    bgmHelp->setWordWrap(true);
    bgmForm->addRow(bgmHelp);
    settingsLayout->addWidget(bgmBox);
    connect(bgmTrack_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_ || key() < 0 || !bgmTrack_->isEnabled()) return;
        const int track = bgmTrack_->currentData().toInt();
        if (track == project_->scenarios()->scenario(key()).bgmTrack) return;
        change("Change stage map music", [this, track](Scenarios &next) {
            next.setBgmTrack(key(), track);
        });
    });
    connect(bgmPlay_, &QPushButton::clicked, this, [this] { toggleBgmAudition(); });
    connect(bgmRestore_, &QPushButton::clicked, this, [this] {
        if (loading_ || key() < 0) return;
        const int orig = project_->scenarios()->original(key()).bgmTrack;
        if (orig < 0) return;
        change("Restore stage map music", [this, orig](Scenarios &next) {
            next.setBgmTrack(key(), orig);
        });
    });
    auto townsHelp = new QLabel(
        "Town names, morale, facilities, shops, and buried treasures: edit them in the Towns and Treasures tab or select a marker on Map. Shared town metadata updates every scenario that uses that town.");
    townsHelp->setWordWrap(true);
    settingsLayout->addWidget(townsHelp);
    settingsLayout->addStretch();
    auto settingsScroll = new QScrollArea;
    settingsScroll_ = settingsScroll;
    settingsScroll->setWidgetResizable(true);
    settingsScroll->setFrameShape(QFrame::NoFrame);
    settingsLayout->setSizeConstraint(QLayout::SetMinimumSize);
    settingsScroll->setWidget(settingsPage);
    addPage(settingsScroll, "Settings");
    events_ = new ScenarioEventEditor(project_, undo_, changed_);
    events_->setSingleScenarioMode(true);
    addPage(events_, "Events");
    profMark("events");
    auto wireTownEventActions = [this, pages](ScenarioWorldEditor *we) {
        if (!we)
            return;
        we->addTownEvent = [this, pages](int siteRow, const QString &siteName) {
            if (!events_ || siteRow < 0)
                return;
            pages->setCurrentWidget(events_);
            revealAncestors(events_);
            events_->openTownCutsceneDraft(siteRow + 1, siteName);
            if (map_ && map_->worldEditor())
                map_->worldEditor()->refresh(key());
            if (worldBrowser_)
                worldBrowser_->refresh(key());
        };
        we->openTownEvent = [this, pages](int evRow, const QString &authoredId, int entryOffset) {
            if (!events_ || evRow < 0)
                return;
            pages->setCurrentWidget(events_);
            revealAncestors(events_);
            events_->selectEventRule(evRow, authoredId.isEmpty() ? entryOffset : -1, authoredId);
        };
    };
    wireTownEventActions(map_->worldEditor());
    if (project_->shops()) {
        shops_ = new ShopEditor(project_, undo_, changed_);
        addPage(shops_, "Shops");
        shops_->findChild<QComboBox *>("shopScope")->setCurrentIndex(0);
        profMark("shops");
        map_->editShop = [this, pages](int id, int town) {
            if (!shops_) return;
            const int returnKey = key();
            QWidget *returnPage = pages->currentWidget();
            shops_->setReturnCallback(
                QString("← Back to %1").arg(project_->scenarioName(returnKey)),
                [this, pages, returnKey, returnPage] {
                    revealAncestors(this);
                    selectScenario(returnKey);
                    if (returnPage)
                        pages->setCurrentWidget(returnPage);
                });
            shops_->selectShop(id, town);
            revealAncestors(shops_);
        };
    }
    if (project_->encounters()) {
        encounters_ = new EncounterEditor(project_, undo_, changed_);
        addPage(encounters_, "Neutral encounters");
        profMark("encounters");
    }
    if (project_->rom().revision() == 0) {
        project_->loadWorld();
        if (project_->world()) {
            auto townsPage = new QWidget;
            townsPage->setObjectName("scenarioTownsPage");
            auto townsLayout = new QVBoxLayout(townsPage);
            auto townsToolbar = new QHBoxLayout;
            worldFilter_ = new QComboBox;
            worldFilter_->setObjectName("townBrowserFilter");
            worldFilter_->addItem("All strongholds & treasures", 0);
            worldFilter_->addItem("Strongholds only", 1);
            worldFilter_->addItem("Buried treasures only", 2);
            townsToolbar->addWidget(worldFilter_);
            worldSearch_ = new QLineEdit;
            worldSearch_->setObjectName("townBrowserSearch");
            worldSearch_->setPlaceholderText("Find a town, stronghold, shop, or buried item…");
            worldSearch_->setClearButtonEnabled(true);
            townsToolbar->addWidget(worldSearch_, 1);
            auto locateWorld = new QPushButton("Show on map");
            locateWorld->setObjectName("scenarioWorldLocateOnMap");
            townsToolbar->addWidget(locateWorld);
            townsLayout->addLayout(townsToolbar);
            auto townsSplit = new QSplitter;
            townsSplit->setChildrenCollapsible(false);
            worldObjects_ = new QTableWidget(0, 4);
            worldObjects_->setObjectName("townBrowserTable");
            worldObjects_->setHorizontalHeaderLabels({"Kind", "Name / Item", "Allegiance / Coords", "Details"});
            worldObjects_->verticalHeader()->hide();
            worldObjects_->setSelectionBehavior(QAbstractItemView::SelectRows);
            worldObjects_->setSelectionMode(QAbstractItemView::SingleSelection);
            worldObjects_->setEditTriggers(QAbstractItemView::NoEditTriggers);
            worldObjects_->setAlternatingRowColors(true);
            worldObjects_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
            worldObjects_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
            worldObjects_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
            worldObjects_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
            townsSplit->addWidget(worldObjects_);
            auto worldScroll = new QScrollArea;
            worldScroll->setWidgetResizable(true);
            worldScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            worldBrowser_ = new ScenarioWorldEditor(project_, undo_, changed_, nullptr, "townBrowser");
            worldBrowser_->setMinimumWidth(220);
            wireTownEventActions(worldBrowser_);
            if (shops_) {
                worldBrowser_->editShop = [this, pages, townsPage](int id, int town) {
                    if (!shops_) return;
                    const int returnKey = key();
                    shops_->setReturnCallback(
                        QString("← Back to %1").arg(project_->scenarioName(returnKey)),
                        [this, pages, returnKey, townsPage] {
                            revealAncestors(this);
                            selectScenario(returnKey);
                            pages->setCurrentWidget(townsPage);
                        });
                    shops_->selectShop(id, town);
                    revealAncestors(shops_);
                };
            }
            worldScroll->setWidget(worldBrowser_);
            townsSplit->addWidget(worldScroll);
            townsSplit->setSizes({640, 380});
            townsLayout->addWidget(townsSplit, 1);
            addPage(townsPage, "Towns and Treasures");
            connect(worldSearch_, &QLineEdit::textChanged, this, [this] { filterWorldBrowser(); });
            connect(worldFilter_, &QComboBox::currentIndexChanged, this, [this] { filterWorldBrowser(); });
            connect(worldObjects_, &QTableWidget::currentCellChanged, this, [this](int row, int, int, int) {
                if (loading_ || !worldBrowser_ || row < 0 || row >= worldObjects_->rowCount()) return;
                auto item = worldObjects_->item(row, 0);
                if (!item) return;
                const bool treasure = item->data(Qt::UserRole).toBool();
                const int objRow = item->data(Qt::UserRole + 1).toInt();
                worldBrowser_->selectObject(treasure, objRow);
            });
            auto jumpToMap = [this, pages] {
                if (!worldObjects_ || worldObjects_->currentRow() < 0) return;
                auto item = worldObjects_->item(worldObjects_->currentRow(), 0);
                if (!item) return;
                const bool treasure = item->data(Qt::UserRole).toBool();
                const int objRow = item->data(Qt::UserRole + 1).toInt();
                map_->selectObject(treasure ? MapObject::Treasure : MapObject::Site, objRow);
                pages->setCurrentWidget(map_);
            };
            connect(locateWorld, &QPushButton::clicked, this, jumpToMap);
            connect(worldObjects_, &QTableWidget::cellDoubleClicked, this, [jumpToMap](int, int) { jumpToMap(); });
            map_->worldObjectSelected = [this](MapObject kind, int objRow) {
                if (loading_ || !worldObjects_ || !worldBrowser_)
                    return;
                const bool wantTreasure = (kind == MapObject::Treasure);
                for (int r = 0; r < worldObjects_->rowCount(); ++r) {
                    auto *it = worldObjects_->item(r, 0);
                    if (it && it->data(Qt::UserRole).toBool() == wantTreasure &&
                        it->data(Qt::UserRole + 1).toInt() == objRow) {
                        const QSignalBlocker b(worldObjects_);
                        worldObjects_->setCurrentCell(r, 0);
                        worldBrowser_->selectObject(wantTreasure, objRow);
                        break;
                    }
                }
            };
        }
    }
    connect(missionTime_, &QTimeEdit::timeChanged, this, [this](QTime time) {
        if (loading_ || key() < 0) return;
        change("Change mission starting time", [this, time](Scenarios &next) {
            next.setStartTime(key(), time.hour(), time.minute(), project_->classData());
        });
    });
    auto roster = new QWidget;
    auto rosterLayout = new QVBoxLayout(roster);
    rosterLayout->setContentsMargins(0, 0, 0, 0);
    squads_ = new QListWidget;
    squads_->setObjectName("scenarioSquads");
    squads_->setIconSize(QSize(32, 32));
    rosterLayout->addWidget(squads_);
    auto create = new QPushButton("New squad");
    create->setObjectName("scenarioNewSquad");
    rosterLayout->addWidget(create);
    auto add = new QPushButton("Duplicate");
    add->setObjectName("scenarioAddSquad");
    rosterLayout->addWidget(add);
    remove_ = new QPushButton("Remove added squad");
    remove_->setObjectName("scenarioRemoveSquad");
    rosterLayout->addWidget(remove_);
    body->addWidget(roster);
    squadDetails_ = new QWidget;
    auto squad = new QVBoxLayout(squadDetails_);
    auto squadHeader = new QHBoxLayout;
    auto locate = new QPushButton("Show selected squad on map");
    locate->setObjectName("scenarioLocateSquad");
    squadHeader->addWidget(locate);
    connect(locate, &QPushButton::clicked, this, [this, pages] {
        map_->selectSquad(editingRow_);
        pages->setCurrentWidget(map_);
    });
    auto openOrders = new QPushButton("Edit AI orders && patrol…");
    openOrders->setObjectName("scenarioOpenSquadOrders");
    openOrders->setToolTip("Open this squad's AI orders and patrol waypoints on the Map tab.");
    squadHeader->addWidget(openOrders);
    connect(openOrders, &QPushButton::clicked, this, [this, pages] {
        map_->openSquadOrders(editingRow_);
        pages->setCurrentWidget(map_);
    });
    squadHeader->addStretch();
    squad->addLayout(squadHeader);
    auto panelScroll = new QScrollArea;panelScroll->setWidgetResizable(true);panelScroll->setFrameShape(QFrame::NoFrame);
    squadPanel_=new ScenarioSquadPanel(project_,[this](const Scenarios &next,const QString &label){commit(next,label);},"scenario");
    panelScroll->setWidget(squadPanel_);squad->addWidget(panelScroll,1);
    body->addWidget(squadDetails_);
    body->setChildrenCollapsible(false);
    body->setSizes({230, 960});
    notice_ = new QLabel;
    notice_->setObjectName("scenarioEditNotice");
    notice_->setWordWrap(true);
    detail->addWidget(notice_);
    split->addWidget(details_);
    split->setSizes({265, 1165});
    connect(search_, &QLineEdit::textChanged, this, [this] { filter(); });
    connect(scenarios_, &QListWidget::currentRowChanged, this, [this] { showScenario(); });
    connect(squads_, &QListWidget::currentRowChanged, this, [this] {
        if (loading_ || syncingSelection_)
            return;
        const QScopedValueRollback<bool> guard(syncingSelection_, true);
        showSquad();
        map_->selectSquad(editingRow_);
    });
    map_->squadSelected = [this](int row) {
        if (loading_ || syncingSelection_)
            return;
        const QScopedValueRollback<bool> guard(syncingSelection_, true);
        const QSignalBlocker block(squads_);
        squads_->setCurrentRow(row);
        showSquad();
    };
    connect(base_, &QSpinBox::valueChanged, this, [this] {
        if(loading_ || key()<0) return;
        change("Change scenario base level", [this](Scenarios &next) {next.setBaseLevel(key(),base_->value(),project_->classData());});
        const QSignalBlocker block(base_);base_->setValue(project_->scenarios()->scenario(key()).layout.baseLevel());
    });
    connect(restore, &QPushButton::clicked, this, [this] {
        change("Restore loaded scenario", [this](Scenarios &next) { next.restore(key()); });
        notice_->setText("Scenario restored from opened ROM (Edit → Undo restores your edits).");
    });
    connect(create, &QPushButton::clicked, this, [this] {
        change("New scenario squad", [this](Scenarios &next) {
            editingRow_ = next.addSquad(key(), -1, project_->classData());
        });
    });
    connect(add, &QPushButton::clicked, this, [this] {
        change("Add scenario squad", [this](Scenarios &next) {
            editingRow_ = next.addSquad(key(), squads_->currentRow(), project_->classData());
        });
    });
    connect(remove_, &QPushButton::clicked, this, [this] {
        change("Remove scenario squad", [this](Scenarios &next) {
            next.removeSquad(key(), squads_->currentRow(), project_->classData());
        });
    });
    watchContentChanges(undo_, this, [this] {
        refresh();
        changed_();
    });
    refresh();
    profMark("refresh");
}
ScenarioEditor::~ScenarioEditor() {
    stopBgmAudition();
}
void ScenarioEditor::hideEvent(QHideEvent *event) {
    stopBgmAudition();
    QWidget::hideEvent(event);
}
void ScenarioEditor::stopBgmAudition() {
    if (bgmOutput_) bgmOutput_->stop();
    if (bgmSession_) bgmSession_->stopAll();
    if (bgmPlay_) bgmPlay_->setText("Play");
    bgmPlaying_ = false;
}
void ScenarioEditor::toggleBgmAudition() {
    if (bgmPlaying_) {
        stopBgmAudition();
        return;
    }
    if (!bgmTrack_ || bgmTrack_->currentIndex() < 0) return;
    const int songId = bgmTrack_->currentData().toInt();
    try {
        if (!bgmOutput_) bgmOutput_ = std::make_unique<SoundOutput>(this);
        const auto *cm = project_->customMusic() ? &*project_->customMusic() : nullptr;
        bgmSession_ = std::make_shared<LibmusAudioSession>(project_->rom(), cm);
        bgmSession_->stopAll();
        bgmSession_->playSong(songId);
        bgmPlaying_ = true;
        bgmPlay_->setText("Stop");
        auto session = bgmSession_;
        bgmOutput_->startStream([session](int ticks) { return session->stepTicks(ticks); }, 3);
    } catch (const Error &e) {
        stopBgmAudition();
        QMessageBox::warning(this, "Stage map music audition", QString::fromUtf8(e.what()));
    }
}
int ScenarioEditor::key() const {
    const auto item = scenarios_->currentItem();
    return item && (item->flags() & Qt::ItemIsEnabled) ? item->data(Qt::UserRole).toInt() : -1;
}
void ScenarioEditor::removePageWidget(QWidget *page) {
    if (!page || !pages_ || !navigation_) return;
    const int idx = pages_->indexOf(page);
    if (idx < 0) return;
    const QSignalBlocker b1(pages_), b2(navigation_);
    pages_->removeWidget(page);
    navigation_->removeTab(idx);
    if (pages_->count() > 0) {
        const int next = std::clamp(pages_->currentIndex(), 0, pages_->count() - 1);
        pages_->setCurrentIndex(next);
        navigation_->setCurrentIndex(next);
    }
}
ShopEditor *ScenarioEditor::takeShops() {
    if (!shops_) return nullptr;
    shopsDetached_ = true;
    removePageWidget(shops_);
    if (auto scope = shops_->findChild<QComboBox *>("shopScope"))
        scope->setCurrentIndex(1);
    shops_->setPriceCalculatorExpanded(false);
    return shops_;
}
EncounterEditor *ScenarioEditor::takeEncounters() {
    if (!encounters_) return nullptr;
    auto *taken = encounters_;
    encounters_ = nullptr;
    removePageWidget(taken);
    taken->clearScenario();
    return taken;
}
void ScenarioEditor::detachGlobalClockRule() {
    if (!clockRule_) return;
    delete clockRule_;
    clockRule_ = nullptr;
}
void ScenarioEditor::openLocation(const EditLocation &location) {
    const auto &kind = location.editor;
    selectScenario(location.id);
    if (key() != location.id)
        throw Error("Unknown scenario");
    if (kind == "scenarioSettings") {
        navigation_->setCurrentIndex(2);
        WorkspaceRegistry::reveal(missionTime_);
    } else if (kind == "scenarios") {
        navigation_->setCurrentIndex(1);
        if (location.child >= 0)
            squads_->setCurrentRow(location.child);
        const auto fields = location.key.split(':');
        if (fields.size() == 3 && fields.first() == "equipment")
            squadPanel_->editMembers(fields[1].toInt(), fields[2].toInt());
    } else {
        navigation_->setCurrentIndex(0);
        if (kind == "squad-order-draft") {
            const auto &rows = project_->scenarios()->scenario(key()).layout.deployments;
            for (int i = 0; i < rows.size(); ++i)
                if ((u8(rows[i], 0) & 127) == location.child) {
                    map_->openSquadOrders(i);
                    WorkspaceRegistry::reveal(map_->orderEditor());
                    return;
                }
            throw Error("The pending squad no longer exists.");
        }
        if (kind == "route-draft") {
            map_->openRouteDraft(location.key, location.child);
            WorkspaceRegistry::reveal(map_->routeEditor());
        } else if (location.key == "site" || location.key == "treasure") {
            map_->selectObject(location.key == "site" ? MapObject::Site : MapObject::Treasure,
                               location.child);
        } else if (location.key == "portal") {
            map_->selectObject(MapObject::Portal, location.child);
        }
    }
}

void ScenarioEditor::selectScenario(int key) {
    search_->clear();
    for (int row = 0; row < scenarios_->count(); ++row)
        if (scenarios_->item(row)->data(Qt::UserRole).toInt() == key) {
            scenarios_->setCurrentRow(row);
            return;
        }
}
void ScenarioEditor::refresh() {
    const ViewPosition keepView(this);
    loading_ = true;
    QSignalBlocker block(scenarios_);
    const int previous = key();
    QFile labels(":/game/encounters/labels.json");
    QJsonObject catalog;
    if (labels.open(QIODevice::ReadOnly))
        catalog = QJsonDocument::fromJson(labels.readAll()).object();
    const auto notes = catalog["notes"].toObject();
    const auto names = catalog["labels"].toObject();
    const auto &entries = project_->scenarios()->entries();
    auto keys = entries.keys();
    if (project_->rom().revision() == 0 && !keys.contains(54))
        keys.append(54);
    QSet<int> devKeys;
    for (const auto value : catalog["devKeys"].toArray()) {
        const int id = value.toInt();
        bool authored = false;
        for (const auto &battlefield : project_->scenarioBattlefields())
            authored |= battlefield.toObject()["key"].toInt() == id;
        if (authored) continue;
        devKeys.insert(id);
        if (!entries.contains(id))
            keys.append(id);
    }
    std::sort(keys.begin(), keys.end(), [&](int a, int b) {
        if (devKeys.contains(a) != devKeys.contains(b))
            return !devKeys.contains(a);
        return a < b;
    });
    scenarios_->clear();
    for (const int id : keys) {
        if(project_->sceneEvents()&&!NewCampaign::includesBattlefield(*project_->sceneEvents(),id))continue;
        if((devKeys.contains(id)||id==54)&&project_->sceneEvents()&&!NewCampaign::settings(*project_->sceneEvents())["keepScenarioMaps"].toBool(true))continue;
        const auto entry = entries.constFind(id);
        const bool isPortalKey54 = (id == 54 && project_->rom().revision() == 0);
        const bool editable = entry != entries.cend() || isPortalKey54;
        const auto name = entry != entries.cend() ? project_->scenarioName(id)
                                                  : names[QString::number(id)].toString();
        const bool modified =
            (entry != entries.cend() && entry->json() != project_->scenarios()->original(id).json()) ||
            (project_->portalSpawner() && project_->portalSpawner()->scenarioModified(id));
        auto item = new QListWidgetItem(
            QString("%1 · %2%3%4").arg(id).arg(name)
                .arg(editable ? "" : " — editing unavailable").arg(modified ? " *" : ""),
            scenarios_);
        item->setData(Qt::UserRole, id);
        if (!editable)
            item->setFlags(item->flags() & ~(Qt::ItemIsEnabled | Qt::ItemIsSelectable));
        auto help = QString("Runtime key %1\n%2").arg(id).arg(name);
        const auto note = notes[QString::number(id)].toString();
        if (!note.isEmpty())
            help += "\n\n" + note;
        item->setToolTip(help);
        if (editable && id == previous)
            scenarios_->setCurrentItem(item);
    }
    {
        QVector<QPair<int, QString>> rewardChoices;
        rewardChoices.reserve(350);
        for (const auto kind : {Table::Consumables, Table::Items})
            for (const auto &r : project_->records(kind))
                rewardChoices.append(
                    {r.id | (kind == Table::Items ? 0x8000 : 0),
                     QString("%1 %2 · %3")
                         .arg(kind == Table::Items ? "Equipment" : "Consumable")
                         .arg(r.id)
                         .arg(r.name.simplified())});
        for (auto box : missionRewards_) {
            const QSignalBlocker blocker(box);
            auto *model = new QStandardItemModel(int(rewardChoices.size()), 1, box);
            for (int row = 0; row < rewardChoices.size(); ++row) {
                auto *item = new QStandardItem(rewardChoices[row].second);
                item->setData(rewardChoices[row].first, Qt::UserRole);
                model->setItem(row, 0, item);
            }
            box->setModel(model);
        }
    }
    loading_ = false;
    filter();
    showScenario();
}
void ScenarioEditor::filter() {
    int first = -1;
    for (int i = 0; i < scenarios_->count(); ++i) {
        auto item = scenarios_->item(i);
        item->setHidden(!item->text().contains(search_->text().trimmed(), Qt::CaseInsensitive));
        if (!item->isHidden() && (item->flags() & Qt::ItemIsEnabled) && first < 0)
            first = i;
    }
    if (key() < 0 || scenarios_->currentItem()->isHidden())
        scenarios_->setCurrentRow(first);
}
void ScenarioEditor::showScenario() {
    if (loading_)
        return;
    const bool valid = key() >= 0;
    if (editingKey_ != key()) stopBgmAudition();
    if (shops_ && !shopsDetached_) shops_->setScenario(key());
    if (encounters_) encounters_->setScenario(key());
    if (scenarioChanged) scenarioChanged(key());
    details_->setEnabled(valid);
    if (!valid) {
        editingKey_ = -1;
        editingRow_ = -1;
        if (scenarioBanner_) scenarioBanner_->hide();
        map_->refresh(-1);
        events_->selectScenario(-1);
        if (worldBrowser_) worldBrowser_->refresh(-1);
        if (worldObjects_) worldObjects_->setRowCount(0);
        return;
    }
    const int currentKey = key();
    const bool keyChanged = (editingKey_ != currentKey);
    const bool isPortalKey54 =
        currentKey == 54 && !project_->scenarios()->entries().contains(54);
    if (squadPage_)
        squadPage_->setEnabled(!isPortalKey54);
    if (settingsScroll_)
        settingsScroll_->setEnabled(!isPortalKey54);
    if (scenarioBanner_) {
        QStringList bannerNotes;
        if (isPortalKey54) {
            bannerNotes << "Key 54 (Danika Portals Phase 2) bypasses normal ESET squad deployment "
                           "and spawns cycling portal waves from ovl_07. Select a Portal marker on "
                           "the Map tab (or double-click it) to edit its waves, placements, and "
                           "trigger hours.";
        }
        static const QSet<int> specialSiteMaps{39, 47, 48, 51, 60, 61};
        if (specialSiteMaps.contains(currentKey)) {
            bannerNotes << "This castle or stronghold scenario uses a special native site "
                           "initializer for its interior points.";
        }
        static const QSet<int> dynamicPlacementKeys{10, 22, 51, 54, 64};
        if (dynamicPlacementKeys.contains(currentKey)) {
            bannerNotes << "Some initial placement points on this scenario are assigned "
                           "dynamically or differ from older editor placement references.";
        }
        scenarioBanner_->setText(bannerNotes.join(" "));
        scenarioBanner_->setVisible(!bannerNotes.isEmpty());
    }
    if (isPortalKey54) {
        editingKey_ = 54;
        editingRow_ = -1;
        findChild<QLabel *>("scenarioCurrentTitle")
            ->setText("Mount Keryoleth · The Sleeping Goddess (Phase 2: Danika Portals)");
        {
            const QSignalBlocker block(squads_);
            squads_->clear();
        }
        map_->refresh(54);
        events_->selectScenario(54);
        refreshWorldBrowser();
        if (keyChanged &&
            (pages_->currentWidget() == squadPage_ || pages_->currentWidget() == settingsScroll_)) {
            pages_->setCurrentWidget(map_);
        }
        return;
    }
    QSignalBlocker block(squads_);
    const auto &s = project_->scenarios()->scenario(currentKey);
    if (keyChanged)
        editingRow_ = 0;
    editingKey_ = currentKey;
    {
        const QSignalBlocker baseBlock(base_);
        base_->setValue(s.layout.baseLevel());
    }
    if (settingsBase_) {
        const QSignalBlocker sbBlock(settingsBase_);
        settingsBase_->setValue(s.layout.baseLevel());
    }
    findChild<QLabel *>("scenarioCurrentTitle")->setText(project_->scenarioName(s.key));
    {
        const QSignalBlocker blocker(missionTime_);
        missionTime_->setTime(QTime(s.layout.startHour(), s.layout.startMinute()));
    }
    for (int i = 0; i < 2; ++i) {
        auto box = missionRewards_[i];
        const QSignalBlocker blocker(box);
        bool found = false;
        for (const auto &row : s.layout.deployments) {
            if ((u8(row, 0) & 127) != 30 + i) continue;
            selectValue(box, u16(row, 11) | (u8(row, 10) ? 0x8000 : 0));
            found = true;
            break;
        }
        if (!found) box->setCurrentIndex(-1);
        box->setEnabled(found);
        box->setToolTip(found ? "Shared with this boss squad's drop" : "This scenario has no corresponding boss squad");
    }
    if (bgmTrack_) {
        const QSignalBlocker blocker(bgmTrack_);
        bgmTrack_->clear();
        const auto *cm = project_->customMusic() ? &*project_->customMusic() : nullptr;
        for (const auto &song : songCatalog()) {
            if (cm && cm->contains(song.id)) {
                bgmTrack_->addItem(QString("%1. %2 (Custom)").arg(song.id).arg(cm->track(song.id)->name), song.id);
            } else {
                const QString text = song.empty
                    ? QString("%1. %2 (empty)").arg(song.id).arg(song.name)
                    : QString("%1. %2").arg(song.id).arg(song.name);
                bgmTrack_->addItem(text, song.id);
            }
        }
        if (cm) {
            for (auto it = cm->tracks().cbegin(); it != cm->tracks().cend(); ++it) {
                if (it.key() >= CustomMusicLibrary::firstAddedSlot)
                    bgmTrack_->addItem(QString("%1. %2 (Custom)").arg(it.key()).arg(it.value().name), it.key());
            }
        }
        const bool canEditBgm = s.bgmTrack >= 0 && project_->rom().revision() == 0;
        const int idx = canEditBgm ? bgmTrack_->findData(s.bgmTrack) : -1;
        bgmTrack_->setCurrentIndex(idx);
        bgmTrack_->setEnabled(canEditBgm);
        bgmPlay_->setEnabled(canEditBgm && idx >= 0);
        const int origTrack = project_->scenarios()->original(s.key).bgmTrack;
        bgmRestore_->setEnabled(canEditBgm && origTrack >= 0 && s.bgmTrack != origTrack);
        bgmTrack_->setToolTip(
            canEditBgm ? "Stage map background music track (MissionTables::World byte +7)."
                       : (project_->rom().revision() != 0
                              ? "Stage map music editing requires US revision zero."
                              : "This scenario has no MissionTables::World music entry."));
    }
    squads_->clear();
    const auto classes = project_->classData();
    QMap<int, QIcon> squadIcons;
    for (int i = 0; i < s.squads.size(); ++i) {
        const int id = u8(s.squads[i], 0);
        const auto name = id < project_->records(Table::Classes).size()
                              ? project_->record(Table::Classes, id).name
                              : "Unknown class";
        const auto &dep = s.layout.deployments[i];
        const bool allied = bool(u8(dep, 0) & 128);
        const int srcId = u8(dep, 0) & 127;
        QString where;
        if (u8(dep, 4) == 0 && u8(dep, 3) > 0 && project_->world() &&
            u8(dep, 3) <= project_->world()->siteCount(key())) {
            where = project_->world()->townName(
                u16(project_->world()->scenario(key()).sites, 1 + (u8(dep, 3) - 1) * 4));
        } else if (u8(dep, 3) || u8(dep, 4)) {
            where = QString("(%1, %2)").arg(u8(dep, 3)).arg(u8(dep, 4));
        }
        const auto simpleCmd = project_->scenarios()->squadCommand(key(), i);
        const QString orderTag =
            u8(dep, 6) == 1 ? QStringLiteral("Guard")
            : simpleCmd     ? QStringList{"Guard",      "Intercept", "Move",    "Move & attack",
                                          "Hit & run",  "Evade",     "Retreat"}
                                  .value(int(simpleCmd->behavior), "Order")
                            : QStringLiteral("Patrol route");
        const QString sub = (where.isEmpty() ? QString() : (where + " · ")) + orderTag + " · " +
                            QString("%1 members%2")
                                .arg(Scenarios::memberCount(s.squads[i]))
                                .arg(allied ? " · Allied" : "");
        const int iconKey = id * 2 + (allied ? 1 : 0);
        if (!squadIcons.contains(iconKey))
            squadIcons[iconKey] = squadLeaderPortraitIcon(project_, classes, id, allied);
        auto *item = new QListWidgetItem(
            squadIcons[iconKey],
            QString("Squad %1 · %2\n%3").arg(srcId).arg(QString(name).replace('\n', ' '), sub),
            squads_);
        item->setToolTip(item->text());
    }
    squads_->setCurrentRow(
        s.squads.isEmpty() ? -1 : std::clamp(editingRow_, 0, int(s.squads.size()) - 1));
    {
        const QScopedValueRollback<bool> syncGuard(syncingSelection_, true);
        showSquad();
        map_->refresh(key());
    }
    events_->selectScenario(key());
    refreshWorldBrowser();
}
void ScenarioEditor::refreshWorldBrowser() {
    if (!worldObjects_ || !worldBrowser_ || !project_->world())
        return;
    const int k = key();
    worldBrowser_->refresh(k);
    if (k <= 0) {
        worldObjects_->setRowCount(0);
        return;
    }
    bool prevTreasure = false;
    int prevRow = 0;
    if (worldObjects_->currentRow() >= 0) {
        if (auto cur = worldObjects_->item(worldObjects_->currentRow(), 0)) {
            prevTreasure = cur->data(Qt::UserRole).toBool();
            prevRow = cur->data(Qt::UserRole + 1).toInt();
        }
    }
    const QSignalBlocker block(worldObjects_);
    worldObjects_->setRowCount(0);
    const auto &world = *project_->world();
    const auto &sc = world.scenario(k);
    const int siteCount = world.siteCount(k);
    for (int r = 0; r < siteCount; ++r) {
        const int id = u16(sc.sites, 1 + r * 4);
        const auto record = world.town(id);
        const auto name = world.townName(id);
        const int typeByte = u8(record, 26);
        const QString typeName = typeByte == 0x89 ? "Castle"
                               : typeByte == 0x49 ? "Boss fort"
                               : typeByte == 0x29 ? "Fort"
                                                  : "Town";
        const int raw = u16(sc.sites, 3 + r * 4);
        const QString allegiance = raw == 0                                     ? "Neutral"
                                 : raw == 4                                   ? "Enemy"
                                 : raw == 0x2012 || raw == 0x2002 || raw == 2 ? "Allied"
                                                                              : "Custom";
        const bool objective = u8(record, 24) == 255;
        const int morale = u8(record, 24) & 127;
        const int flags = u8(record, 25);
        const int shopId = u8(record, 27);
        QStringList details;
        details << (objective ? QString("Objective") : QString("Morale %1").arg(morale));
        if ((flags & 1) && shopId > 0) details << QString("Shop %1").arg(shopId);
        else if (flags & 2) details << "Witch's den";
        const int row = worldObjects_->rowCount();
        worldObjects_->insertRow(row);
        auto kindItem = new QTableWidgetItem(typeName);
        kindItem->setData(Qt::UserRole, false);
        kindItem->setData(Qt::UserRole + 1, r);
        worldObjects_->setItem(row, 0, kindItem);
        worldObjects_->setItem(row, 1, new QTableWidgetItem(QString("%1 · %2").arg(id).arg(name)));
        worldObjects_->setItem(row, 2, new QTableWidgetItem(allegiance));
        worldObjects_->setItem(row, 3, new QTableWidgetItem(details.join(" · ")));
    }
    const int treasureCount = ScenarioWorld::treasureCount(sc.treasures);
    for (int r = 0; r < treasureCount; ++r) {
        const auto rec = ScenarioWorld::treasureRecord(sc.treasures, r);
        const int tbl = u8(rec, 3);
        const int itemId = u16(rec, 4);
        const auto &records = project_->records(tbl == 1 ? Table::Items : Table::Consumables);
        const QString itemName = itemId >= 0 && itemId < records.size()
                                     ? records[itemId].name.simplified()
                                     : QString("Item %1").arg(itemId);
        const int row = worldObjects_->rowCount();
        worldObjects_->insertRow(row);
        auto kindItem = new QTableWidgetItem("Treasure");
        kindItem->setData(Qt::UserRole, true);
        kindItem->setData(Qt::UserRole + 1, r);
        worldObjects_->setItem(row, 0, kindItem);
        worldObjects_->setItem(row, 1,
                               new QTableWidgetItem(QString("Treasure %1 · %2").arg(r + 1).arg(itemName)));
        worldObjects_->setItem(row, 2, new QTableWidgetItem(QString("(%1, %2)").arg(u8(rec, 1)).arg(u8(rec, 2))));
        worldObjects_->setItem(row, 3, new QTableWidgetItem(
            QString("%1 · Flag %2").arg(tbl == 1 ? "Equipment" : "Consumable").arg(u8(rec, 0))));
    }
    filterWorldBrowser();
    int selectRow = -1;
    for (int i = 0; i < worldObjects_->rowCount(); ++i) {
        if (worldObjects_->isRowHidden(i)) continue;
        if (selectRow < 0) selectRow = i;
        auto it = worldObjects_->item(i, 0);
        if (it->data(Qt::UserRole).toBool() == prevTreasure &&
            it->data(Qt::UserRole + 1).toInt() == prevRow) {
            selectRow = i;
            break;
        }
    }
    if (selectRow >= 0) {
        worldObjects_->setCurrentCell(selectRow, 0);
        auto it = worldObjects_->item(selectRow, 0);
        worldBrowser_->selectObject(it->data(Qt::UserRole).toBool(), it->data(Qt::UserRole + 1).toInt());
    }
}
void ScenarioEditor::filterWorldBrowser() {
    if (!worldObjects_) return;
    const int mode = worldFilter_ ? worldFilter_->currentData().toInt() : 0;
    const QString q = worldSearch_ ? worldSearch_->text().trimmed() : QString();
    for (int r = 0; r < worldObjects_->rowCount(); ++r) {
        const bool treasure = worldObjects_->item(r, 0)->data(Qt::UserRole).toBool();
        bool show = mode == 0 || (mode == 1 && !treasure) || (mode == 2 && treasure);
        if (show && !q.isEmpty()) {
            QString hay;
            for (int c = 0; c < worldObjects_->columnCount(); ++c)
                if (auto cell = worldObjects_->item(r, c)) hay += cell->text() + " ";
            show = hay.contains(q, Qt::CaseInsensitive);
        }
        worldObjects_->setRowHidden(r, !show);
    }
}
void ScenarioEditor::showSquad() {
    if(loading_) return;
    editingRow_=squads_->currentRow();
    const int depCount = key() >= 0 ? int(project_->scenarios()->scenario(key()).layout.deployments.size()) : 0;
    if (editingRow_ >= depCount)
        editingRow_ = -1;
    squadDetails_->setEnabled(editingRow_>=0);
    squadPanel_->refresh(key(),editingRow_);
    if(editingRow_>=0) {
        const auto &d=project_->scenarios()->scenario(key()).layout.deployments[editingRow_];
        bool original=false;for(const auto &r:project_->scenarios()->original(key()).layout.deployments)original|=(u8(r,0)&127)==(u8(d,0)&127);
        remove_->setEnabled(!original);
        remove_->setToolTip(
            original
                ? "Original ROM squad slots are preserved because story events may reference their ID; use Events → Set squad presence / allegiance to hide or gate an original squad."
                : "Remove this custom added squad from the scenario.");
    }
}
void ScenarioEditor::selectTownEvent(int scenarioKey, int localSiteRow) {
    selectScenario(scenarioKey);
    if (!events_ || localSiteRow < 0)
        return;
    if (pages_)
        pages_->setCurrentWidget(events_);
    QString siteName;
    if (project_->world() && scenarioKey > 0 && localSiteRow < project_->world()->siteCount(scenarioKey)) {
        const int id = u16(project_->world()->scenario(scenarioKey).sites, 1 + localSiteRow * 4);
        siteName = project_->world()->townName(id);
    }
    events_->openTownCutsceneDraft(localSiteRow + 1, siteName);
}
void ScenarioEditor::commit(const Scenarios &next, const QString &label) {
    const auto before = project_->scenarios()->json(), after = next.json();
    if (before != after)
        undo_->push(new ScenarioCommand(project_, label, before, after));
}
void ScenarioEditor::change(const QString &label, const std::function<void(Scenarios &)> &edit) {
    try {
        auto next = *project_->scenarios();
        edit(next);
        commit(next, label);
        setNotice(notice_, NoticeSeverity::Success, "Changes applied.");
    } catch (const Error &error) {
        setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(error.what()));
    }
}
} // namespace lordly
