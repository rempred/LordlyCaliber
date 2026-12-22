#include "app/scenario_map_editor.h"
#include "app/scenario_map_canvas.h"
#include "app/scenario_map_commands.h"
#include "app/scenario_route_editor.h"
#include "app/scenario_squad_panel.h"
#include "app/scenario_world_editor.h"
#include "app/squad_order_editor.h"
#include "app/squad_route_steps.h"
#include "engine/squad_members.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <utility>

namespace lordly {

ScenarioMapEditor::ScenarioMapEditor(Project *project, QUndoStack *undo,
                                     std::function<void(const Scenarios &, const QString &)> commit,
                                     std::function<void(MapObject, int)> editFields,
                                     QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), commit_(std::move(commit)),
      editFields_(std::move(editFields)) {
    auto layout = new QVBoxLayout(this);
    auto toolbar = new QHBoxLayout;
    auto fit = new QPushButton("Fit map");
    fit->setObjectName("mapFit");
    toolbar->addWidget(fit);
    addSquad_ = new QPushButton("Add squad");
    addSquad_->setObjectName("mapSquadAdd");
    addSquad_->setCheckable(true);
    addSquad_->setToolTip(
        "Click the map to place a squad with one Knight leader and no other members.");
    toolbar->addWidget(addSquad_);
    auto addTreasure = new QPushButton("Add treasure on map");
    addTreasure->setObjectName("mapTreasureAdd");
    addTreasure->setCheckable(true);
    toolbar->addWidget(addTreasure);
    addSite_ = new QPushButton("+ Add site / POI…");
    addSite_->setObjectName("mapSiteAdd");
    addSite_->setCheckable(true);
    addSite_->setEnabled(false);
    toolbar->addWidget(addSite_);
    auto grid = new QCheckBox("Grid"), labels = new QCheckBox("Labels");
    grid->setChecked(false);
    labels->setChecked(true);
    toolbar->addWidget(grid);
    toolbar->addWidget(labels);
    terrain_ = new QCheckBox("Battlefield");
    terrain_->setObjectName("mapTerrain");
    terrain_->setToolTip("Show the in-scenario terrain, roads and buildings from your ROM.");
    terrain_->setChecked(true);
    toolbar->addWidget(terrain_);
    toolbar->addStretch();
    auto boundaryToggle = new QCheckBox("Cursor boundary");
    boundaryToggle->setObjectName("mapBoundary");
    boundaryToggle->setToolTip(
        "Gold: cursor limit. Blue: terrain edge. Drag the gold corner handles in Select / move; "
        "terrain keeps a two-cell safety margin.");
    boundaryToggle->setChecked(true);
    toolbar->addWidget(boundaryToggle);
    layout->addLayout(toolbar);

    buildToolbars(layout);

    auto split = new QSplitter;
    canvas_ = new MapCanvas;
    split->addWidget(canvas_);

    auto sidebar = new QWidget;
    auto side = new QVBoxLayout(sidebar);
    objects_ = new QListWidget;
    objects_->setObjectName("mapObjects");
    objects_->setIconSize(QSize(32, 32));
    objects_->setMinimumHeight(110);
    objects_->setMaximumHeight(165);
    objectSearch_ = new QLineEdit;
    objectSearch_->setObjectName("mapObjectSearch");
    objectSearch_->setPlaceholderText("Find object…");
    objectSearch_->setClearButtonEnabled(true);
    objectType_ = new QComboBox;
    objectType_->setObjectName("mapObjectType");
    objectType_->addItem("All objects", -1);
    const QStringList types{"Squads",    "Waypoints",    "Towns and strongholds",
                            "Treasures", "City scenery", "Mountain peaks"};
    for (int i = 0; i < types.size(); ++i)
        objectType_->addItem(types[i], i);
    auto objectFilter = new QHBoxLayout;
    objectFilter->addWidget(objectSearch_, 1);
    objectFilter->addWidget(objectType_);
    side->addLayout(objectFilter);
    side->addWidget(objects_);
    connect(objectSearch_, &QLineEdit::textChanged, this, [this] { filterObjects(); });
    connect(objectType_, &QComboBox::currentIndexChanged, this, [this] { filterObjects(); });

    auto inspector = new QWidget;
    auto fields = new QVBoxLayout(inspector);
    fields->setContentsMargins(0, 2, 4, 4);
    fields->setSpacing(6);
    auto scroll = new QScrollArea;
    scroll->setObjectName("mapInspectorScroll");
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(inspector);
    side->addWidget(scroll, 1);

    selection_ = new QLabel;
    selection_->setObjectName("mapSelectionTitle");
    selection_->setTextFormat(Qt::PlainText);
    selection_->setWordWrap(true);
    auto headingFont = selection_->font();
    headingFont.setBold(true);
    headingFont.setPointSize(12);
    selection_->setFont(headingFont);
    fields->addWidget(selection_);
    summary_ = new QLabel;
    summary_->setObjectName("mapSelectionSummary");
    summary_->setTextFormat(Qt::PlainText);
    summary_->setWordWrap(true);
    fields->addWidget(summary_);
    coordinates_ = new QWidget;
    auto coords = new QHBoxLayout(coordinates_);
    coords->setContentsMargins(0, 0, 0, 0);
    x_ = new QSpinBox;
    z_ = new QSpinBox;
    x_->setRange(0, 255);
    z_->setRange(0, 255);
    x_->setObjectName("mapX");
    z_->setObjectName("mapZ");
    coords->addWidget(new QLabel("X"));
    coords->addWidget(x_);
    coords->addWidget(new QLabel("Z"));
    coords->addWidget(z_);
    coords->addStretch();
    positionLabel_ = new QLabel;
    positionLabel_->setWordWrap(true);
    fields->addWidget(positionLabel_);
    startPoint_ = new QComboBox;
    startPoint_->setObjectName("mapPlacementPoint");
    fields->addWidget(startPoint_);
    fields->addWidget(coordinates_);
    x_->setKeyboardTracking(false);
    z_->setKeyboardTracking(false);

    buildSquadInspector(fields, addTreasure);
    buildSceneryInspectors(fields);

    connect(startPoint_, &QComboBox::activated, this, [this] {
        if (loading_ || key_ < 0)
            return;
        const int row = objects_->currentRow();
        if (row < 0 || row >= canvas_->markers.size())
            return;
        const auto marker = canvas_->markers[row];
        const int point = startPoint_->currentData().toInt();
        if (!point) {
            move(row, {x_->value(), z_->value()});
            return;
        }
        try {
            auto next = *project_->scenarios();
            const bool squad = marker.kind == MapObject::Squad;
            auto record = squad ? next.scenario(key_).layout.deployments[marker.row]
                                : next.scenario(key_).layout.nodes[marker.row];
            put8(record, squad ? 3 : 4, quint8(point));
            put8(record, squad ? 4 : 5, 0);
            if (squad)
                next.setDeployment(key_, marker.row, record, project_->classData());
            else
                next.setNode(key_, marker.row, record, project_->classData());
            commit_(next, "Change scenario placement point");
        } catch (const Error &e) {
            const auto message = QString::fromUtf8(e.what());
            select(row);
            notice_->setText(message);
        }
    });

    fields_ = new QPushButton("Edit selected fields");
    fields_->setObjectName("mapEditFields");
    fields->addWidget(fields_);
    removeSite_ = new QPushButton("Remove added site");
    removeSite_->setObjectName("mapSiteRemove");
    removeSite_->setToolTip(
        "Remove this newly added marker-only site from the custom scenario.");
    fields->addWidget(removeSite_);
    removeSite_->hide();
    // The shared object list owns selection; site/treasure forms need no second picker.
    world_ = new ScenarioWorldEditor(project_, undo_, [] {});
    world_->editShop = [this](int shop, int town) {
        if (editShop)
            editShop(shop, town);
    };
    fields->addWidget(world_);
    world_->hide();
    referenceName_ = new QLabel;
    referenceName_->setWordWrap(true);
    referenceName_->setObjectName("mapTerrainStatus");
    fields->addWidget(referenceName_);
    reference_ = new QLabel;
    reference_->setAlignment(Qt::AlignCenter);
    fields->addWidget(reference_);
    fields->addStretch();
    sidebar->setMinimumWidth(300);
    split->addWidget(sidebar);
    split->setSizes({700, 370});
    layout->addWidget(split, 1);

    notice_ = new QLabel;
    notice_->setObjectName("mapNotice");
    notice_->setWordWrap(true);
    layout->addWidget(notice_);

    connect(boundaryToggle, &QCheckBox::toggled, this, [this](bool value) {
        canvas_->cancelDrag();
        canvas_->showBoundary = value;
        canvas_->update();
    });
    canvas_->selected = [this](int row) {
        if (row >= 0 && row < objects_->count() && objects_->item(row)->isHidden()) {
            objectSearch_->clear();
            objectType_->setCurrentIndex(0);
        }
        if (row >= 0 && row < canvas_->markers.size() &&
            canvas_->markers[row].kind == MapObject::Squad)
            squadTabs_->setCurrentIndex(0);
        objects_->setCurrentRow(row);
    };
    canvas_->moved = [this](int row, QPointF position) {
        if (row < 0 || row >= canvas_->markers.size() || !maps_.contains(key_))
            return;
        const auto &m = maps_[key_];
        const QPointF world(m.bounds.left() + m.bounds.width() * position.x() / 256.,
                            m.bounds.top() + m.bounds.height() * position.y() / 256.);
        const auto kind = canvas_->markers[row].kind;
        if (kind == MapObject::Peak) {
            movePeak(row, position);
            return;
        }
        if (kind == MapObject::City) {
            const int index = canvas_->markers[row].row;
            editCity(index, world, project_->mapEdits()->changes(key_).city[index].rotation);
            return;
        }
        move(row, m.bytes(world, kind == MapObject::Squad || kind == MapObject::Waypoint));
    };

    connectPlacementActions(addTreasure);

    connect(fit, &QPushButton::clicked, this, [this] { canvas_->resetView(); });
    connect(terrain_, &QCheckBox::toggled, this, [this](bool value) {
        canvas_->showTerrain = value;
        canvas_->update();
    });
    connect(grid, &QCheckBox::toggled, this, [this](bool value) {
        canvas_->grid = value;
        canvas_->update();
    });
    connect(labels, &QCheckBox::toggled, this, [this](bool value) {
        canvas_->labels = value;
        canvas_->update();
    });
    connect(objects_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (loading_)
            return;
        select(row);
        if (row >= 0 && row < canvas_->markers.size()) {
            const auto &mk = canvas_->markers[row];
            if (mk.kind == MapObject::Squad && squadSelected)
                squadSelected(mk.row);
            else if ((mk.kind == MapObject::Site || mk.kind == MapObject::Treasure) &&
                     worldObjectSelected)
                worldObjectSelected(mk.kind, mk.row);
        }
    });
    for (auto box : {x_, z_})
        connect(box, &QSpinBox::valueChanged, this, [this] {
            if (!loading_)
                move(objects_->currentRow(), {x_->value(), z_->value()});
        });
    routes_->routePreviewChanged = [this] {
        if (loading_)
            return;
        const int row = objects_->currentRow();
        if (row >= 0 && row < canvas_->markers.size() &&
            canvas_->markers[row].kind == MapObject::Squad)
            updateRoutePreview(canvas_->markers[row].row);
    };
    connect(fields_, &QPushButton::clicked, this, [this] {
        const int row = objects_->currentRow();
        if (row >= 0) {
            const auto marker = canvas_->markers[row];
            editFields_(marker.kind, marker.row);
        }
    });
}

void ScenarioMapEditor::buildSquadInspector(QVBoxLayout *fields, QPushButton *addTreasure) {
    auto ordersPage = new QWidget;
    ordersPage->setObjectName("mapSquadOrders");
    auto ordersLayout = new QVBoxLayout(ordersPage);
    ordersLayout->setContentsMargins(0, 0, 0, 0);
    ordersLayout->setSpacing(6);
    ordersPage->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    ordersLayout->setAlignment(Qt::AlignTop);
    routes_ = new ScenarioRouteEditor(project_, commit_, nullptr, true);
    ordersLayout->addWidget(routes_);
    routes_->squadSelected = [this](int sqRow) {
        if (loading_ || syncingSquad_)
            return;
        const QScopedValueRollback<bool> syncGuard(syncingSquad_, true);
        selectSquad(sqRow);
        if (squadSelected)
            squadSelected(sqRow);
    };
    squadTabs_ = new QTabWidget;
    squadTabs_->setObjectName("mapSquadTabs");
    squadTabs_->addTab(ordersPage, "Orders");
    squadPanel_ = new ScenarioSquadPanel(project_, commit_, "mapSquad");
    squadTabs_->addTab(squadPanel_, "Members and supplies");
    fields->addWidget(squadTabs_);
    squadTabs_->hide();
    connect(routes_->advancedToggle(), &QCheckBox::toggled, this, [this](bool on) {
        if (on && key_ >= 1 && !squadTabs_->isVisible()) {
            squadTabs_->setCurrentIndex(0);
            squadTabs_->setTabEnabled(1, false);
            squadTabs_->setVisible(true);
        }
    });
    auto syncSquadTabHeights = [this] {
        for (int i = 0; i < squadTabs_->count(); ++i) {
            if (auto *page = squadTabs_->widget(i)) {
                page->setSizePolicy(QSizePolicy::Preferred,
                                    i == squadTabs_->currentIndex() ? QSizePolicy::Minimum
                                                                    : QSizePolicy::Ignored);
                page->updateGeometry();
            }
        }
        squadTabs_->updateGeometry();
    };
    connect(squadTabs_, &QTabWidget::currentChanged, this,
            [syncSquadTabHeights](int) { syncSquadTabHeights(); });
    syncSquadTabHeights();
    routePreview_ = new QLabel;
    routePreview_->setObjectName("mapTerrainRoute");
    routePreview_->setWordWrap(true);
    routePreview_->setTextFormat(Qt::PlainText);
    ordersLayout->addWidget(routePreview_);
    auto legend = new QLabel(
        "Numbers: route steps · Gold: planned route · Orange: partial route · Dashed: scripted "
        "links. Repeated numbers show possible positions after different branches.");
    legend->setWordWrap(true);
    legend->setObjectName("mapRouteLegend");
    ordersLayout->addWidget(legend);
    routePreview_->hide();
    auto *orders = routes_->orderEditor();
    auto *steps = routes_->stepsEditor();
    auto beginPicking = [this, addTreasure, steps](bool on) {
        if (on) {
            addSquad_->setChecked(false);
            addTreasure->setChecked(false);
            addSite_->setChecked(false);
            tool_->setCurrentIndex(0);
            canvas_->cancelDrag();
            canvas_->setFocus();
        }
        canvas_->pickingDestination = on;
        canvas_->setCursor(on ? Qt::CrossCursor : Qt::ArrowCursor);
        notice_->setText(on ? steps->pickPrompt() : "");
        canvas_->update();
    };
    orders->enableMapPicking([beginPicking, steps](bool on) {
        if (on)
            steps->cancelPick();
        beginPicking(on);
    });
    steps->picking = [beginPicking, orders](bool on) {
        if (on)
            orders->cancelPick();
        beginPicking(on);
    };
    canvas_->cancelDestination = [orders, steps] {
        orders->cancelPick();
        steps->cancelPick();
    };
    canvas_->destinationPicked = [this, orders, steps](QPointF point) {
        const int minimum = steps->isPickingArea() ? 0 : 1;
        if (point.x() < minimum || point.x() > 255 || point.y() < minimum || point.y() > 255) {
            notice_->setText("Choose a point inside the mission map.");
            return;
        }
        const QPoint position(qRound(point.x()), qRound(point.y()));
        if (steps->isPicking())
            steps->setDestination(position);
        else
            orders->setDestination(position);
    };
    canvas_->stepSelected = [steps](int row) { steps->selectNode(row); };
}

void ScenarioMapEditor::connectPlacementActions(QPushButton *addTreasure) {
    connect(addTreasure, &QPushButton::toggled, this, [this](bool on) {
        if (on) {
            addSquad_->setChecked(false);
            addSite_->setChecked(false);
            routes_->orderEditor()->cancelPick();
            routes_->stepsEditor()->cancelPick();
            tool_->setCurrentIndex(0);
            canvas_->cancelDrag();
            canvas_->setFocus();
        }
        canvas_->placing = on || addSquad_->isChecked() || addSite_->isChecked();
        canvas_->setCursor(canvas_->placing ? Qt::CrossCursor : Qt::ArrowCursor);
        notice_->setText(on ? "Click the map to place a new treasure. Click Add treasure again to "
                              "cancel. Choose its item in the sidebar."
                            : "");
    });
    connect(addSquad_, &QPushButton::toggled, this, [this, addTreasure](bool on) {
        if (on) {
            addTreasure->setChecked(false);
            addSite_->setChecked(false);
            routes_->orderEditor()->cancelPick();
            routes_->stepsEditor()->cancelPick();
            tool_->setCurrentIndex(0);
            canvas_->cancelDrag();
            canvas_->setFocus();
        }
        canvas_->placing = on || addTreasure->isChecked() || addSite_->isChecked();
        canvas_->setCursor(canvas_->placing ? Qt::CrossCursor : Qt::ArrowCursor);
        notice_->setText(on ? "Click the map to place a Knight leader with no other members. "
                              "Escape or Add squad cancels."
                            : "");
    });
    connect(addSite_, &QPushButton::toggled, this, [this, addTreasure](bool on) {
        if (on) {
            addSquad_->setChecked(false);
            addTreasure->setChecked(false);
            routes_->orderEditor()->cancelPick();
            routes_->stepsEditor()->cancelPick();
            tool_->setCurrentIndex(0);
            canvas_->cancelDrag();
            canvas_->setFocus();
        }
        canvas_->placing = on || addSquad_->isChecked() || addTreasure->isChecked();
        canvas_->setCursor(canvas_->placing ? Qt::CrossCursor : Qt::ArrowCursor);
        notice_->setText(
            on ? "Click the map to place a new site / POI marker (town, shop, or stronghold). "
                 "Place visual buildings with Scenery → City pieces."
               : "");
    });
    connect(removeSite_, &QPushButton::clicked, this, [this] {
        const int row = objects_->currentRow();
        if (row < 0 || row >= canvas_->markers.size() ||
            canvas_->markers[row].kind != MapObject::Site)
            return;
        try {
            const int siteRow = canvas_->markers[row].row;
            auto nextWorld = *project_->world();
            auto nextMap = *project_->mapEdits();
            const auto beforeMap = nextMap;
            nextWorld.removeSite(key_, siteRow);
            nextMap.removeAddedSite(key_, siteRow);
            undo_->push(new SiteTopologyCommand(project_, project_->world()->json(),
                                                nextWorld.json(),
                                                beforeMap.difference(key_, nextMap),
                                                "Remove added site"));
            refresh(key_);
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
    canvas_->cancelPlacement = [this, addTreasure] {
        addSquad_->setChecked(false);
        addTreasure->setChecked(false);
        addSite_->setChecked(false);
    };
    canvas_->place = [this, addTreasure](QPointF position) {
        if (key_ < 1 || !maps_.contains(key_))
            return;
        if (addSite_->isChecked()) {
            if (position.x() < 0 || position.x() > 255 || position.y() < 0 || position.y() > 255) {
                notice_->setText("Place the site inside the map bounds.");
                return;
            }
            try {
                auto nextWorld = *project_->world();
                auto nextMap = *project_->mapEdits();
                const auto beforeMap = nextMap;
                const auto unused = nextWorld.unusedTownIds();
                const int townId = unused.isEmpty() ? 1 : unused.first();
                const QPointF worldPos =
                    maps_[key_].world(qRound(position.x()), qRound(position.y()));
                const int row = nextWorld.addSite(key_, townId, 0x2002);
                const int mapRow = nextMap.addSite(key_, worldPos);
                if (row != mapRow)
                    throw Error("Scenario site table and map point set are out of sync");
                addSite_->setChecked(false);
                undo_->push(new SiteTopologyCommand(project_, project_->world()->json(),
                                                    nextWorld.json(),
                                                    beforeMap.difference(key_, nextMap),
                                                    "Add site on map"));
                refresh(key_);
                for (int i = 0; i < canvas_->markers.size(); ++i)
                    if (canvas_->markers[i].kind == MapObject::Site &&
                        canvas_->markers[i].row == row) {
                        objects_->setCurrentRow(i);
                        break;
                    }
                notice_->setText(
                    "Site placed. Set its name, allegiance, shop, or town events in "
                    "the sidebar, and place visual buildings with Scenery → City pieces.");
            } catch (const Error &e) {
                notice_->setText(QString::fromUtf8(e.what()));
            }
            return;
        }
        if (addSquad_->isChecked()) {
            if (position.x() < 1 || position.x() > 255 || position.y() < 1 || position.y() > 255) {
                notice_->setText("Place the squad inside the map (X and Z from 1 to 255).");
                return;
            }
            try {
                auto next = *project_->scenarios();
                const auto classes = project_->classData();
                const int row = next.addSquad(key_, -1, classes);
                auto deployment = next.scenario(key_).layout.deployments[row];
                put8(deployment, 3, quint8(qRound(position.x())));
                put8(deployment, 4, quint8(qRound(position.y())));
                next.setDeployment(key_, row, deployment, classes);
                addSquad_->setChecked(false);
                commit_(next, "Place new squad on map");
                refresh(key_);
                selectSquad(row);
                squadTabs_->setCurrentWidget(squadPanel_);
                notice_->setText("Squad placed with a Knight leader and no other members. "
                                 "Edit its members in the sidebar, or drag to move it.");
            } catch (const Error &e) {
                notice_->setText(QString::fromUtf8(e.what()));
            }
            return;
        }
        if (position.x() < 0 || position.x() > 255 || position.y() < 0 || position.y() > 255) {
            notice_->setText("Place the treasure inside the map bounds.");
            return;
        }
        try {
            auto next = *project_->world();
            const int row = next.addTreasure(key_);
            auto record = ScenarioWorld::treasureRecord(next.scenario(key_).treasures, row);
            put8(record, 1, quint8(std::round(position.x())));
            put8(record, 2, quint8(std::round(position.y())));
            next.setTreasure(key_, row, record);
            addTreasure->setChecked(false);
            undo_->push(new MapWorldCommand(project_, project_->world()->json(), next.json(),
                                            "Place new treasure on map"));
            refresh(key_);
            for (int i = 0; i < canvas_->markers.size(); ++i)
                if (canvas_->markers[i].kind == MapObject::Treasure &&
                    canvas_->markers[i].row == row) {
                    objects_->setCurrentRow(i);
                    break;
                }
            notice_->setText("Treasure placed. Choose its item in the sidebar, or "
                             "drag to move it.");
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    };
}

void ScenarioMapEditor::hideEvent(QHideEvent *event) {
    canvas_->cancelPlacement();
    QWidget::hideEvent(event);
}

SquadOrderEditor *ScenarioMapEditor::orderEditor() const {
    return routes_->orderEditor();
}

void ScenarioMapEditor::filterObjects() {
    for (int row = 0; row < objects_->count(); ++row) {
        auto item = objects_->item(row);
        item->setHidden(
            (objectType_->currentData().toInt() >= 0 &&
             item->data(Qt::UserRole).toInt() != objectType_->currentData().toInt()) ||
            !item->text().contains(objectSearch_->text(), Qt::CaseInsensitive));
    }
}

void ScenarioMapEditor::selectObject(MapObject kind, int row) {
    for (int i = 0; i < canvas_->markers.size(); ++i)
        if (canvas_->markers[i].kind == kind && canvas_->markers[i].row == row) {
            if (objects_->item(i)->isHidden()) {
                objectSearch_->clear();
                objectType_->setCurrentIndex(0);
            }
            objects_->setCurrentRow(i);
            return;
        }
}

void ScenarioMapEditor::selectSquad(int row) {
    selectObject(MapObject::Squad, row);
}

void ScenarioMapEditor::openRouteDraft(const QString &key, int row) {
    squadTabs_->setCurrentIndex(0);
    squadTabs_->show();
    routes_->selectDraft(key, row);
}

void ScenarioMapEditor::openSquadOrders(int row) {
    squadTabs_->setCurrentIndex(0);
    selectSquad(row);
    squadTabs_->setCurrentIndex(0);
}

void ScenarioMapEditor::openWaypoint(int row) {
    selectObject(MapObject::Waypoint, row);
    squadTabs_->setCurrentIndex(0);
    squadTabs_->setTabEnabled(1, false);
    squadTabs_->setVisible(true);
    routes_->selectNode(row);
    if (auto *scroll = findChild<QScrollArea *>("mapInspectorScroll"))
        if (auto *nodes = routes_->findChild<QWidget *>("scenarioNodes"))
            scroll->ensureWidgetVisible(nodes);
}

void ScenarioMapEditor::select(int row) {
    if (loading_)
        return;
    const QScopedValueRollback<bool> guard(loading_, true);
    canvas_->current = row;
    canvas_->update();
    const bool valid = row >= 0 && row < canvas_->markers.size();
    const bool movable = valid && canvas_->markers[row].movable();
    const bool city = valid && canvas_->markers[row].kind == MapObject::City;
    const bool peak = valid && canvas_->markers[row].kind == MapObject::Peak;
    peakInspector_->setVisible(peak);
    const bool hasScenario = key_ >= 0 && project_->scenarios()->entries().contains(key_);
    const bool squad = valid && canvas_->markers[row].kind == MapObject::Squad && hasScenario &&
                       canvas_->markers[row].row >= 0 &&
                       canvas_->markers[row].row <
                           project_->scenarios()->scenario(key_).layout.deployments.size();
    const bool waypoint = valid && canvas_->markers[row].kind == MapObject::Waypoint && hasScenario &&
                          canvas_->markers[row].row >= 0 &&
                          canvas_->markers[row].row <
                              project_->scenarios()->scenario(key_).layout.nodes.size();
    if (squad) {
        const int sqRow = canvas_->markers[row].row;
        squadTabs_->setTabEnabled(1, true);
        squadTabs_->setVisible(true);
        squadPanel_->refresh(key_, sqRow);
        {
            const QScopedValueRollback<bool> syncGuard(syncingSquad_, true);
            routes_->selectSquad(sqRow);
        }
        updateRoutePreview(sqRow);
    } else if (waypoint) {
        squadTabs_->setCurrentIndex(0);
        squadTabs_->setTabEnabled(1, false);
        squadTabs_->setVisible(true);
        squadPanel_->refresh(-1, -1);
        routes_->selectNode(canvas_->markers[row].row);
        updateRoutePreview(-1);
    } else {
        const bool keepAdvanced = hasScenario && routes_->advancedToggle()->isChecked();
        if (keepAdvanced) {
            squadTabs_->setCurrentIndex(0);
            squadTabs_->setTabEnabled(1, false);
        }
        squadTabs_->setVisible(keepAdvanced);
        squadPanel_->refresh(-1, -1);
        updateRoutePreview(-1);
    }
    cityInspector_->setVisible(city);
    const bool worldObject = valid && (canvas_->markers[row].kind == MapObject::Site ||
                                       canvas_->markers[row].kind == MapObject::Treasure);
    world_->setVisible(worldObject);
    const bool removableSite = valid && canvas_->markers[row].kind == MapObject::Site &&
                               project_->isAuthoredScenario(key_) &&
                               canvas_->markers[row].row >= project_->world()->baseSiteCount(key_);
    removeSite_->setVisible(removableSite);
    coordinates_->setVisible(
        valid && !peak &&
        (!worldObject || (canvas_->markers[row].kind == MapObject::Site && movable)));
    positionLabel_->setVisible(
        valid && !peak &&
        (!worldObject || (canvas_->markers[row].kind == MapObject::Site && movable)));
    startPoint_->setVisible(valid && (squad || canvas_->markers[row].kind == MapObject::Waypoint));
    startPoint_->clear();
    startPoint_->addItem("Map coordinates", 0);
    if (valid && (squad || canvas_->markers[row].kind == MapObject::Waypoint)) {
        const auto &m = canvas_->markers[row];
        const auto &scenario = project_->scenarios()->scenario(key_);
        const auto record = squad ? scenario.layout.deployments[m.row] : scenario.layout.nodes[m.row];
        const int point = u8(record, squad ? 4 : 5) ? 0 : u8(record, squad ? 3 : 4);
        for (int i = 0; i < maps_[key_].points.size(); ++i) {
            QString name = QString("Placement point %1").arg(i + 1);
            if (project_->world() && i < project_->world()->siteCount(key_))
                name = project_->world()->townName(
                    u16(project_->world()->scenario(key_).sites, 1 + i * 4));
            startPoint_->addItem(name, i + 1);
        }
        if (startPoint_->findData(point) < 0)
            startPoint_->addItem(QString("Original placement point %1").arg(point), point);
        startPoint_->setCurrentIndex(startPoint_->findData(point));
    }
    fields_->setVisible(valid && !worldObject && !city && !peak && !squad);
    summary_->setVisible(valid && !squad &&
                         (!worldObject || canvas_->markers[row].kind == MapObject::Site));
    reference_->setVisible(!worldObject && canvas_->terrain.isNull());
    referenceName_->setVisible(!worldObject);
    x_->setEnabled(movable);
    z_->setEnabled(movable);
    positionLabel_->setText(
        squad ? "Starting position · Drag the squad or edit coordinates. This is separate from its "
                "order destination."
              : "Map position · Changes apply automatically.");
    fields_->setEnabled(valid);
    selection_->clear();
    summary_->clear();
    if (!valid) {
        selection_->setText(
            activeTool() == 6
                ? "Select a peak, or use Add peak on map. Paint Highlands to add a mountain."
                : "Select a squad, waypoint, site, treasure or city piece on the map.");
        return;
    }
    const auto &m = canvas_->markers[row];
    selection_->setText(m.label.section(" · flag ", 0, 0));
    if (peak) {
        QSignalBlocker block(peakHeight_);
        peakHeight_->setValue(m.peak.height);
        restorePeak_->setEnabled(std::abs(m.peak.height - m.peak.defaultHeight) > .00001);
        summary_->setText(
            "Peaks in the same mountain connect with ridges automatically. "
            "Add, move, remove or change a peak to reshape them. "
            "This top-down view shows height through shading; the terrain outline stays fixed.");
    } else if (worldObject) {
        world_->selectObject(m.kind == MapObject::Treasure, m.row);
        if (m.kind == MapObject::Site)
            summary_->setText(movable ? "Drag this building on the map to move its appearance and "
                                        "gameplay location together."
                                      : "This site has no separate building group yet. "
                                        "Its position is not editable.");
    } else if (m.kind == MapObject::Squad) {
        const auto &scenario = project_->scenarios()->scenario(key_);
        const auto members = squadMembers(scenario.squads[m.row]);
        const auto &deployment = scenario.layout.deployments[m.row];
        QStringList lines{u8(deployment, 0) & 128 ? "Allied squad" : "Enemy squad"};
        for (const auto &member : members)
            lines << QString("%1 · Level %2")
                         .arg(QString(project_->record(Table::Classes, member.classId).name)
                                  .replace('\n', ' '))
                         .arg(scenario.layout.baseLevel() + member.levelOffset);
        summary_->setText(lines.join('\n'));
        fields_->setText("Edit squad members and deployment…");
    } else if (city) {
        const auto &piece = project_->mapEdits()->changes(key_).city[m.row];
        placedCityAngle_->setValue(piece.rotation);
        summary_->setText("City scenery · Drag to move, or change its rotation below. "
                          "Movement follows the terrain underneath. This piece does not add "
                          "a town or a mission event.");
    } else {
        summary_->setText("Route waypoint · connected paths are shown on the map.");
        fields_->setText("Edit route and conditions…");
    }
    z_->setMinimum(m.kind == MapObject::Treasure || m.kind == MapObject::Site || city ? 0 : 1);
    if (m.position) {
        x_->setValue(int(std::round(m.position->x())));
        z_->setValue(int(std::round(m.position->y())));
    } else {
        x_->setValue(128);
        z_->setValue(128);
    }
}

void ScenarioMapEditor::move(int row, QPoint bytes) {
    if (row < 0 || row >= canvas_->markers.size())
        return;
    const auto marker = canvas_->markers[row];
    if (!marker.movable())
        return;
    try {
        if (marker.kind == MapObject::City) {
            editCity(marker.row, maps_[key_].world(bytes.x(), bytes.y()),
                     project_->mapEdits()->changes(key_).city[marker.row].rotation);
        } else if (marker.kind == MapObject::Site) {
            auto next = *project_->mapEdits();
            const auto before = next;
            next.moveSite(key_, marker.row, maps_[key_].world(bytes.x(), bytes.y()));
            if (!before.difference(key_, next).empty()) {
                undo_->push(new FieldEditCommand(project_, before.difference(key_, next),
                                                 "Move town or stronghold"));
                refresh(key_);
            }
        } else if (marker.kind == MapObject::Treasure) {
            auto next = *project_->world();
            auto r = ScenarioWorld::treasureRecord(next.scenario(key_).treasures, marker.row);
            put8(r, 1, quint8(bytes.x()));
            put8(r, 2, quint8(bytes.y()));
            next.setTreasure(key_, marker.row, r);
            const auto before = project_->world()->json(), after = next.json();
            if (before != after)
                undo_->push(new MapWorldCommand(project_, before, after));
        } else {
            auto next = *project_->scenarios();
            const bool squad = marker.kind == MapObject::Squad;
            auto r = squad ? next.scenario(key_).layout.deployments[marker.row]
                           : next.scenario(key_).layout.nodes[marker.row];
            put8(r, squad ? 3 : 4, quint8(bytes.x()));
            put8(r, squad ? 4 : 5, quint8(std::max(1, bytes.y())));
            if (squad)
                next.setDeployment(key_, marker.row, r, project_->classData());
            else
                next.setNode(key_, marker.row, r, project_->classData());
            commit_(next, squad ? "Move squad on map" : "Move waypoint on map");
        }
    } catch (const Error &e) {
        const auto message = QString::fromUtf8(e.what());
        select(row);
        notice_->setText(message);
    }
    canvas_->update();
}

} // namespace lordly
