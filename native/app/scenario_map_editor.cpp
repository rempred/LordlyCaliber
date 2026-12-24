#include "app/content_refresh.h"
#include "app/portal_editor_dialog.h"
#include "app/scenario_map_editor.h"
#include "app/scenario_map_canvas.h"
#include "app/scenario_map_commands.h"
#include "app/scenario_route_editor.h"
#include "app/scenario_squad_panel.h"
#include "app/scenario_world_editor.h"
#include "app/squad_order_editor.h"
#include "app/squad_route_steps.h"
#include "engine/event_script.h"
#include "engine/portal_spawner.h"
#include "engine/scene_events.h"
#include "engine/squad_members.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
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
namespace {

class MapPaletteButton final : public QPushButton {
  public:
    explicit MapPaletteButton(const QString &label, QWidget *parent = nullptr)
        : QPushButton(label, parent) {
        setCheckable(true);
        setFixedSize(64, 58);
        setCursor(Qt::PointingHandCursor);
        setIconSize(QSize(34, 34));
    }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QRectF box = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
        const bool enabled = isEnabled();
        const bool checked = isChecked();
        const bool hover = underMouse() && enabled;
        const QColor fill = !enabled   ? QColor("#eee3cb")
                            : checked  ? QColor("#f5dca8")
                            : hover    ? QColor("#fbf3df")
                                       : QColor("#f6ecd6");
        const QColor border = !enabled  ? QColor("#d1bf9c")
                              : checked ? QColor("#7f2424")
                              : hover   ? QColor("#a67d3d")
                                        : QColor("#c8b187");
        p.setPen(QPen(border, checked ? 2.0 : 1.1));
        p.setBrush(fill);
        p.drawRoundedRect(box, 6, 6);

        const QRect iconRect((width() - 34) / 2, 5, 34, 34);
        if (!icon().isNull()) {
            const QPixmap pm = icon().pixmap(34, 34, QIcon::Normal);
            p.save();
            if (!enabled)
                p.setOpacity(0.55);
            p.drawPixmap(iconRect, pm);
            p.restore();
        } else {
            p.setPen(QPen(border, 1));
            p.setBrush(QColor("#e6d5b2"));
            p.drawEllipse(iconRect.adjusted(3, 3, -3, -3));
        }

        // Small placement '+' badge in the top-right corner.
        if (enabled) {
            const QRectF plusRect(width() - 16, 4, 12, 12);
            p.setPen(Qt::NoPen);
            p.setBrush(checked ? QColor("#7f2424") : QColor("#5d4323"));
            p.drawEllipse(plusRect);
            p.setPen(QPen(QColor("#fff8e6"), 1.5, Qt::SolidLine, Qt::RoundCap));
            const QPointF c = plusRect.center();
            p.drawLine(QPointF(c.x() - 3, c.y()), QPointF(c.x() + 3, c.y()));
            p.drawLine(QPointF(c.x(), c.y() - 3), QPointF(c.x(), c.y() + 3));
        }

        QFont f = font();
        f.setPointSizeF(8.2);
        f.setBold(checked);
        p.setFont(f);
        p.setPen(!enabled ? QColor("#8f7d60") : checked ? QColor("#6d1818") : QColor("#352616"));
        p.drawText(QRect(2, 40, width() - 4, 16), Qt::AlignHCenter | Qt::AlignVCenter, text());
    }
};

QIcon makePeakPaletteIcon() {
    QImage img(34, 34, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor("#d9a94e"), 1.6));
    p.setBrush(QColor("#23201b"));
    p.drawEllipse(QRectF(1.5, 1.5, 31.0, 31.0));

    QPolygonF leftSlope, rightSlope;
    leftSlope << QPointF(6, 26) << QPointF(17, 11) << QPointF(17, 26);
    rightSlope << QPointF(17, 11) << QPointF(28, 26) << QPointF(17, 26);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#9c7848"));
    p.drawPolygon(leftSlope);
    p.setBrush(QColor("#694d2c"));
    p.drawPolygon(rightSlope);

    p.setPen(QPen(QColor("#e7d2a6"), 1.2));
    p.drawLine(QPointF(17, 11), QPointF(12, 18));

    QPolygonF diamond;
    diamond << QPointF(17, 4) << QPointF(21, 8) << QPointF(17, 12) << QPointF(13, 8);
    p.setPen(QPen(QColor("#3c260d"), 1.0));
    p.setBrush(QColor("#ffe48c"));
    p.drawPolygon(diamond);
    return QIcon(QPixmap::fromImage(img));
}

} // namespace

QWidget *ScenarioMapEditor::buildLeftPalette() {
    auto *rail = new QFrame;
    rail->setObjectName("mapLeftPalette");
    rail->setFixedWidth(74);
    rail->setStyleSheet(
        "#mapLeftPalette {"
        "  background: #efe3c8;"
        "  border: 1px solid #cbb488;"
        "  border-radius: 6px;"
        "}");
    auto *col = new QVBoxLayout(rail);
    col->setContentsMargins(4, 6, 4, 6);
    col->setSpacing(6);
    col->setAlignment(Qt::AlignHCenter | Qt::AlignTop);

    auto *heading = new QLabel("PLACE");
    heading->setAlignment(Qt::AlignCenter);
    QFont hf = heading->font();
    hf.setPointSizeF(7.5);
    hf.setBold(true);
    hf.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
    heading->setFont(hf);
    heading->setStyleSheet("color: #6b5231; border: none; background: transparent;");
    col->addWidget(heading);

    addSquad_ = new MapPaletteButton("Squad");
    addSquad_->setObjectName("mapSquadAdd");
    addSquad_->setToolTip(
        "Click the map to place a squad with one Knight leader and no other members.");
    col->addWidget(addSquad_);

    addTreasure_ = new MapPaletteButton("Treasure");
    addTreasure_->setObjectName("mapTreasureAdd");
    addTreasure_->setToolTip("Click the map to place a buried treasure item.");
    col->addWidget(addTreasure_);

    addPortal_ = new MapPaletteButton("Portal");
    addPortal_->setObjectName("mapPortalAdd");
    addPortal_->setEnabled(false);
    addPortal_->setToolTip("Click the map to place a Portal Spawner.");
    col->addWidget(addPortal_);

    addSite_ = new MapPaletteButton("Site");
    addSite_->setObjectName("mapSiteAdd");
    addSite_->setEnabled(false);
    col->addWidget(addSite_);

    auto *sep = new QFrame;
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet("color: #cbb488; background: #cbb488; max-height: 1px;");
    col->addWidget(sep);

    quickPeak_ = new MapPaletteButton("Peak");
    quickPeak_->setObjectName("mapQuickPeak");
    quickPeak_->setIcon(makePeakPaletteIcon());
    quickPeak_->setEnabled(false);
    quickPeak_->setToolTip(
        "Switch to Peaks mode and click inside Highlands to add a new mountain peak.");
    col->addWidget(quickPeak_);

    col->addStretch();
    return rail;
}

ScenarioMapEditor::ScenarioMapEditor(Project *project, QUndoStack *undo,
                                     std::function<void(const Scenarios &, const QString &)> commit,
                                     std::function<void(MapObject, int)> editFields,
                                     QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), commit_(std::move(commit)),
      editFields_(std::move(editFields)) {
    auto layout = new QVBoxLayout(this);
    layout->setSpacing(6);

    buildToolbars(layout);

    auto split = new QSplitter;
    auto *mapStage = new QWidget;
    auto *stageLayout = new QHBoxLayout(mapStage);
    stageLayout->setContentsMargins(0, 0, 0, 0);
    stageLayout->setSpacing(6);
    stageLayout->addWidget(buildLeftPalette());
    canvas_ = new MapCanvas;
    stageLayout->addWidget(canvas_, 1);
    split->addWidget(mapStage);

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
                            "Treasures", "City scenery", "Mountain peaks", "Portal spawners"};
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

    buildSquadInspector(fields);
    buildSceneryInspectors(fields);
    buildPortalInspector(fields);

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

    connectPlacementActions();

    if (auto *fit = findChild<QPushButton *>("mapFit"))
        connect(fit, &QPushButton::clicked, this, [this] { canvas_->resetView(); });
    if (auto *boundaryToggle = findChild<QCheckBox *>("mapBoundary"))
        connect(boundaryToggle, &QCheckBox::toggled, this, [this](bool value) {
            canvas_->cancelDrag();
            canvas_->showBoundary = value;
            canvas_->update();
        });
    connect(terrain_, &QCheckBox::toggled, this, [this](bool value) {
        canvas_->showTerrain = value;
        canvas_->update();
    });
    if (auto *grid = findChild<QCheckBox *>("mapGrid"))
        connect(grid, &QCheckBox::toggled, this, [this](bool value) {
            canvas_->grid = value;
            canvas_->update();
        });
    if (auto *labels = findChild<QCheckBox *>("mapLabels"))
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
    connect(objects_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (!item)
            return;
        if (item->data(Qt::UserRole).toInt() == int(MapObject::Portal))
            openPortalDialog(item->data(Qt::UserRole + 1).toInt());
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
    watchProjectChanges(undo_, this, Domain::GameRules, [this](const ProjectChangeSet &) {
        if (loading_)
            return;
        const int row = objects_->currentRow();
        if (row >= 0 && row < canvas_->markers.size() &&
            canvas_->markers[row].kind == MapObject::Squad)
            updateRoutePreview(canvas_->markers[row].row);
    });
}

void ScenarioMapEditor::buildSquadInspector(QVBoxLayout *fields) {
    auto ordersPage = new QWidget;
    ordersPage->setObjectName("mapSquadOrders");
    auto ordersLayout = new QVBoxLayout(ordersPage);
    ordersLayout->setContentsMargins(0, 0, 0, 0);
    ordersLayout->setSpacing(6);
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
    auto beginPicking = [this, steps](bool on) {
        if (on) {
            addSquad_->setChecked(false);
            addTreasure_->setChecked(false);
            addSite_->setChecked(false);
            addPortal_->setChecked(false);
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

void ScenarioMapEditor::connectPlacementActions() {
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
    canvas_->doubleClicked = [this](int row) {
        if (row >= 0 && row < canvas_->markers.size() &&
            canvas_->markers[row].kind == MapObject::Portal) {
            objects_->setCurrentRow(row);
            openPortalDialog(canvas_->markers[row].row);
        }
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
        move(row, m.bytes(world, kind == MapObject::Squad || kind == MapObject::Waypoint ||
                                     kind == MapObject::Portal));
    };
    connect(quickPeak_, &QPushButton::toggled, this, [this](bool on) {
        if (on) {
            addSquad_->setChecked(false);
            addTreasure_->setChecked(false);
            addSite_->setChecked(false);
            addPortal_->setChecked(false);
            if (activeTool() != 6)
                selectMode(2, 1);
            if (!addPeak_->isChecked())
                addPeak_->setChecked(true);
            canvas_->setFocus();
        } else if (addPeak_->isChecked()) {
            addPeak_->setChecked(false);
        }
    });
    connect(addTreasure_, &QPushButton::toggled, this, [this](bool on) {
        if (on) {
            addSquad_->setChecked(false);
            addSite_->setChecked(false);
            addPortal_->setChecked(false);
            routes_->orderEditor()->cancelPick();
            routes_->stepsEditor()->cancelPick();
            tool_->setCurrentIndex(0);
            canvas_->cancelDrag();
            canvas_->setFocus();
        }
        canvas_->placing =
            on || addSquad_->isChecked() || addSite_->isChecked() || addPortal_->isChecked();
        canvas_->setCursor(canvas_->placing ? Qt::CrossCursor : Qt::ArrowCursor);
        notice_->setText(on ? "Click the map to place a new treasure. Click Treasure again or "
                              "press Escape to cancel. Choose its item in the sidebar."
                            : "");
    });
    connect(addSquad_, &QPushButton::toggled, this, [this](bool on) {
        if (on) {
            addTreasure_->setChecked(false);
            addSite_->setChecked(false);
            addPortal_->setChecked(false);
            routes_->orderEditor()->cancelPick();
            routes_->stepsEditor()->cancelPick();
            tool_->setCurrentIndex(0);
            canvas_->cancelDrag();
            canvas_->setFocus();
        }
        canvas_->placing =
            on || addTreasure_->isChecked() || addSite_->isChecked() || addPortal_->isChecked();
        canvas_->setCursor(canvas_->placing ? Qt::CrossCursor : Qt::ArrowCursor);
        notice_->setText(on ? "Click the map to place a Knight leader with no other members. "
                              "Escape or Squad cancels."
                            : "");
    });
    connect(addSite_, &QPushButton::toggled, this, [this](bool on) {
        if (on) {
            addSquad_->setChecked(false);
            addTreasure_->setChecked(false);
            addPortal_->setChecked(false);
            routes_->orderEditor()->cancelPick();
            routes_->stepsEditor()->cancelPick();
            tool_->setCurrentIndex(0);
            canvas_->cancelDrag();
            canvas_->setFocus();
        }
        canvas_->placing =
            on || addSquad_->isChecked() || addTreasure_->isChecked() || addPortal_->isChecked();
        canvas_->setCursor(canvas_->placing ? Qt::CrossCursor : Qt::ArrowCursor);
        notice_->setText(
            on ? "Click the map to place a new site / POI marker (town, shop, or stronghold). "
                 "Place visual buildings using the City tool above."
               : "");
    });
    connect(addPortal_, &QPushButton::toggled, this, [this](bool on) {
        if (on) {
            addSquad_->setChecked(false);
            addTreasure_->setChecked(false);
            addSite_->setChecked(false);
            routes_->orderEditor()->cancelPick();
            routes_->stepsEditor()->cancelPick();
            tool_->setCurrentIndex(0);
            canvas_->cancelDrag();
            canvas_->setFocus();
        }
        canvas_->placing =
            on || addSquad_->isChecked() || addTreasure_->isChecked() || addSite_->isChecked();
        canvas_->setCursor(canvas_->placing ? Qt::CrossCursor : Qt::ArrowCursor);
        notice_->setText(
            on ? "Click the map to place a new Portal Spawner (and optional 3D Danika portal visual). "
                 "Escape or Portal cancels."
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
            const auto shared = nextMap.sharedScenarios(key_);
            for (const int sk : shared)
                nextWorld.removeSite(sk, siteRow);
            nextMap.removeAddedSite(key_, siteRow);
            undo_->push(new SiteTopologyCommand(project_, project_->world()->json(),
                                                nextWorld.json(),
                                                beforeMap.difference(key_, nextMap),
                                                "Remove added site"));
            refresh(key_);
            if (shared.size() > 1) {
                QStringList companions;
                for (const int sk : shared)
                    if (sk != key_)
                        companions << (project_->scenarios()->entries().contains(sk)
                                           ? project_->scenarios()->scenario(sk).name
                                           : QString("Scenario %1").arg(sk));
                notice_->setText("Removed added site (also removed matching site row on shared map: " +
                                 companions.join(", ") + ").");
            }
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
    canvas_->cancelPlacement = [this] {
        addSquad_->setChecked(false);
        addTreasure_->setChecked(false);
        addSite_->setChecked(false);
        addPortal_->setChecked(false);
    };
    canvas_->place = [this](QPointF position) {
        if (key_ < 1 || !maps_.contains(key_))
            return;
        if (addPortal_->isChecked()) {
            if (position.x() < 1 || position.x() > 255 || position.y() < 1 || position.y() > 255) {
                notice_->setText("Place the portal inside the map (X and Z from 1 to 255).");
                return;
            }
            try {
                project_->loadPortalSpawner();
                if (!project_->portalSpawner())
                    throw Error("Portal spawners require a US Rev 0 ROM.");
                auto nextPortals = *project_->portalSpawner();
                const auto beforePortals = nextPortals.json();
                const int localNum = nextPortals.portalCountForScenario(key_) + 1;
                const quint8 px = quint8(std::clamp(qRound(position.x()), 1, 255));
                const quint8 pz = quint8(std::clamp(qRound(position.y()), 1, 255));
                ScenarioPortal portal = PortalSpawner::defaultPortal(
                    key_, px, pz, QString("Portal %1").arg(localNum), mapEditable_);
                std::optional<FieldEditDelta> mapDelta;
                QString visualNote;
                if (mapEditable_ && portal.place3dPortal && project_->mapEdits()) {
                    try {
                        auto nextMap = *project_->mapEdits();
                        const auto beforeMap = nextMap;
                        syncPortal3dPiece(nextMap, std::nullopt, maps_[key_].world(px, pz));
                        nextMap.model(key_);
                        mapDelta = beforeMap.difference(key_, nextMap);
                    } catch (const Error &e) {
                        portal.place3dPortal = false;
                        visualNote = QString(" (3D portal model skipped: %1)")
                                         .arg(QString::fromUtf8(e.what()));
                    }
                }
                const int newIndex = nextPortals.addPortal(portal, project_->classData());
                addPortal_->setChecked(false);
                undo_->push(new PortalMapCommand(project_, beforePortals, nextPortals.json(),
                                                 mapDelta, "Add portal spawner"));
                refresh(key_);
                selectObject(MapObject::Portal, newIndex);
                notice_->setText("Portal spawner placed" + visualNote +
                                 ". Click Edit portal… or double-click the marker to configure "
                                 "waves, trigger hours, route, and conditions.");
            } catch (const Error &e) {
                notice_->setText(QString::fromUtf8(e.what()));
            }
            return;
        }
        if (addSite_->isChecked()) {
            if (position.x() < 0 || position.x() > 255 || position.y() < 0 || position.y() > 255) {
                notice_->setText("Place the site inside the map bounds.");
                return;
            }
            try {
                auto nextWorld = *project_->world();
                auto nextMap = *project_->mapEdits();
                const auto beforeMap = nextMap;
                const auto shared = nextMap.sharedScenarios(key_);
                for (const int sk : shared)
                    if (nextWorld.siteCount(sk) >= ScenarioWorld::siteCapacity)
                        throw Error("A companion scenario sharing this map already uses all 20 site slots");
                const auto unused = nextWorld.unusedTownIds();
                const int townId = unused.isEmpty() ? 1 : unused.first();
                const QPointF worldPos =
                    maps_[key_].world(qRound(position.x()), qRound(position.y()));
                int row = -1;
                for (const int sk : shared) {
                    const int r = nextWorld.addSite(sk, townId, 0x2002);
                    if (sk == key_)
                        row = r;
                }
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
                QString sharedNote;
                if (shared.size() > 1) {
                    QStringList companions;
                    for (const int sk : shared)
                        if (sk != key_)
                            companions << (project_->scenarios()->entries().contains(sk)
                                               ? project_->scenarios()->scenario(sk).name
                                               : QString("Scenario %1").arg(sk));
                    sharedNote = " Shared map: added matching site row on " + companions.join(", ") +
                                 " (allegiance can be customized independently per scenario).";
                }
                notice_->setText(
                    "Site placed. Set its name, allegiance, shop, or town events in "
                    "the sidebar, and place visual buildings with City mode." + sharedNote);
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
            addTreasure_->setChecked(false);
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
    const bool portal = valid && canvas_->markers[row].kind == MapObject::Portal &&
                        project_->portalSpawner() && canvas_->markers[row].row >= 0 &&
                        canvas_->markers[row].row < project_->portalSpawner()->portals().size();
    peakInspector_->setVisible(peak);
    portalInspector_->setVisible(portal);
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
                               project_->world() && project_->world()->canResizeSites(key_) &&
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
        const auto pts = mapEditable_ ? project_->mapEdits()->points(key_) : maps_[key_].points;
        QMap<int, QString> pointSiteNames;
        if (project_->world()) {
            const auto &sites = project_->world()->scenario(key_).sites;
            for (int sRow = 0; sRow < project_->world()->siteCount(key_); ++sRow)
                pointSiteNames[ScenarioMap::sitePointIndex(key_, sRow)] =
                    project_->world()->townName(u16(sites, 1 + sRow * 4));
        }
        for (int i = 0; i < pts.size(); ++i) {
            const QString name = pointSiteNames.value(i, QString("Placement point %1").arg(i + 1));
            startPoint_->addItem(name, i + 1);
        }
        if (startPoint_->findData(point) < 0)
            startPoint_->addItem(QString("Original placement point %1").arg(point), point);
        startPoint_->setCurrentIndex(startPoint_->findData(point));
    }
    fields_->setVisible(valid && !worldObject && !city && !peak && !squad && !portal);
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
    } else if (portal) {
        const auto &p = project_->portalSpawner()->portals()[m.row];
        const auto activeHours = p.activeTriggerHours();
        QString scheduleText;
        if (activeHours.isEmpty()) {
            scheduleText = "None";
        } else if (activeHours.size() == 24) {
            scheduleText = "Every hour (00:00 to 23:00)";
        } else {
            QStringList hoursText;
            const int showCount = std::min<int>(int(activeHours.size()), 8);
            for (int i = 0; i < showCount; ++i)
                hoursText << QString("%1:00").arg(activeHours[i], 2, 10, QChar('0'));
            scheduleText = hoursText.join(", ");
            if (activeHours.size() > showCount)
                scheduleText += QString(" (+%1 more)").arg(activeHours.size() - showCount);
        }
        QStringList waveNames;
        const int showWaves = std::min<int>(int(p.waves.size()), 4);
        for (int wi = 0; wi < showWaves; ++wi) {
            const int leaderId = p.waves[wi].squad.size() >= 1 ? u8(p.waves[wi].squad, 0) : 1;
            const QString clsName =
                leaderId < project_->records(Table::Classes).size()
                    ? project_->record(Table::Classes, leaderId).name.simplified()
                    : QString("Class %1").arg(leaderId);
            waveNames << QString("W%1: %2 (%3)")
                             .arg(wi + 1)
                             .arg(clsName)
                             .arg(Scenarios::memberCount(p.waves[wi].squad));
        }
        QString wavesText = waveNames.join(" · ");
        if (p.waves.size() > showWaves)
            wavesText += QString(" (+%1 more)").arg(p.waves.size() - showWaves);
        const QString routeLabel =
            p.routeMode == PortalRouteMode::PlayerHq      ? "March to Player HQ"
            : p.routeMode == PortalRouteMode::Site        ? QString("March to Site %1").arg(p.targetSite + 1)
            : p.routeMode == PortalRouteMode::Coordinates ? QString("March to (%1, %2)").arg(p.targetX).arg(p.targetZ)
                                                          : QString("ESET Route Node %1").arg(p.routeEsetNode);
        auto flagLabel = [this](int fid) {
            return project_->sceneEvents() ? project_->sceneEvents()->flagName(fid)
                                           : EventScript::flagName(fid);
        };
        QStringList lines;
        lines << QString("Schedule: %1").arg(scheduleText);
        lines << QString("Waves (%1): %2").arg(p.waves.size()).arg(wavesText);
        lines << QString("Route: %1 · Max active %2 · %3")
                     .arg(routeLabel)
                     .arg(p.maxActiveEnemies)
                     .arg(p.maxTotalSpawns == 0 ? QString("Unlimited spawns")
                                                : QString("Max %1 total").arg(p.maxTotalSpawns));
        if (p.startCondition == PortalStartCondition::StoryFlagSet)
            lines << QString("Starts after: %1 is ON").arg(flagLabel(p.startParam));
        if (p.stopCondition == PortalStopCondition::StoryFlagSet)
            lines << QString("Stops when: %1 is ON").arg(flagLabel(p.stopParam));
        else if (p.stopCondition == PortalStopCondition::SiteLiberated)
            lines << QString("Stops when: Site %1 liberated").arg(p.stopParam + 1);
        else if (p.stopCondition == PortalStopCondition::UnitDefeated)
            lines << QString("Stops when: Squad %1 defeated").arg(p.stopParam);
        lines << QString("Visuals: %1 · %2")
                     .arg(p.place3dPortal ? "3D Danika portal on map" : "No added 3D model")
                     .arg(p.warpEffect ? "Warp-in flash ON" : "Warp-in flash OFF");
        summary_->setText(lines.join('\n'));
        restorePortals_->setEnabled(project_->portalSpawner()->scenarioModified(key_));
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
    x_->setMinimum(portal ? 1 : 0);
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
        if (marker.kind == MapObject::Portal) {
            movePortal(marker.row, {std::max(1, bytes.x()), std::max(1, bytes.y())});
        } else if (marker.kind == MapObject::City) {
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

void ScenarioMapEditor::buildPortalInspector(QVBoxLayout *fields) {
    portalInspector_ = new QWidget;
    portalInspector_->setObjectName("mapPortalInspector");
    auto *box = new QVBoxLayout(portalInspector_);
    box->setContentsMargins(0, 0, 0, 0);
    auto *btnRow = new QHBoxLayout;
    editPortal_ = new QPushButton("Edit portal…");
    editPortal_->setObjectName("mapPortalEdit");
    removePortal_ = new QPushButton("Remove portal");
    removePortal_->setObjectName("mapPortalRemove");
    btnRow->addWidget(editPortal_);
    btnRow->addWidget(removePortal_);
    box->addLayout(btnRow);
    restorePortals_ = new QPushButton("Restore scenario portals");
    restorePortals_->setObjectName("mapPortalRestore");
    box->addWidget(restorePortals_);
    fields->addWidget(portalInspector_);
    portalInspector_->hide();

    connect(editPortal_, &QPushButton::clicked, this, [this] {
        const int row = objects_->currentRow();
        if (row >= 0 && row < canvas_->markers.size() &&
            canvas_->markers[row].kind == MapObject::Portal)
            openPortalDialog(canvas_->markers[row].row);
    });
    connect(removePortal_, &QPushButton::clicked, this, [this] { removeSelectedPortal(); });
    connect(restorePortals_, &QPushButton::clicked, this, [this] { restoreScenarioPortals(); });
}

bool ScenarioMapEditor::syncPortal3dPiece(MapEdits &nextMap, std::optional<QPointF> oldWorld,
                                          std::optional<QPointF> newWorld) const {
    if (!mapEditable_ || !maps_.contains(key_))
        return false;
    const auto &bounds = maps_[key_].bounds;
    const double tol = std::hypot(bounds.width(), bounds.height()) * 0.05;
    int matchIdx = -1;
    if (oldWorld) {
        double bestDist = tol;
        const auto &pieces = nextMap.changes(key_).city;
        for (int i = 0; i < pieces.size(); ++i) {
            if (pieces[i].asset != QStringLiteral("danika-portal"))
                continue;
            const double d = std::hypot(pieces[i].position.x() - oldWorld->x(),
                                        pieces[i].position.y() - oldWorld->y());
            if (d <= bestDist) {
                bestDist = d;
                matchIdx = i;
            }
        }
    }
    if (matchIdx >= 0) {
        if (newWorld) {
            nextMap.moveCity(key_, matchIdx, *newWorld,
                             nextMap.changes(key_).city[matchIdx].rotation);
        } else {
            nextMap.removeCity(key_, matchIdx);
        }
        return true;
    }
    if (newWorld) {
        nextMap.placeCity(key_, QStringLiteral("danika-portal"), *newWorld, 0);
        return true;
    }
    return false;
}

void ScenarioMapEditor::movePortal(int portalIndex, QPoint bytes) {
    if (!project_->portalSpawner() || portalIndex < 0 ||
        portalIndex >= project_->portalSpawner()->portals().size() || !maps_.contains(key_))
        return;
    auto nextPortals = *project_->portalSpawner();
    const auto beforePortals = nextPortals.json();
    auto portal = nextPortals.portals()[portalIndex];
    const quint8 nx = quint8(std::clamp(bytes.x(), 1, 255));
    const quint8 nz = quint8(std::clamp(bytes.y(), 1, 255));
    if (portal.mapX == nx && portal.mapZ == nz)
        return;
    const QPointF oldWorld = maps_[key_].world(portal.mapX, portal.mapZ);
    const QPointF newWorld = maps_[key_].world(nx, nz);
    portal.mapX = nx;
    portal.mapZ = nz;
    nextPortals.setPortal(portalIndex, portal, project_->classData());
    std::optional<FieldEditDelta> mapDelta;
    if (mapEditable_ && portal.place3dPortal && project_->mapEdits()) {
        auto nextMap = *project_->mapEdits();
        const auto beforeMap = nextMap;
        if (syncPortal3dPiece(nextMap, oldWorld, newWorld)) {
            nextMap.model(key_);
            mapDelta = beforeMap.difference(key_, nextMap);
        }
    }
    undo_->push(new PortalMapCommand(project_, beforePortals, nextPortals.json(), mapDelta,
                                     "Move portal on map"));
    refresh(key_);
    selectObject(MapObject::Portal, portalIndex);
}

void ScenarioMapEditor::openPortalDialog(int portalIndex) {
    if (!project_->portalSpawner() || portalIndex < 0 ||
        portalIndex >= project_->portalSpawner()->portals().size())
        return;
    const auto current = project_->portalSpawner()->portals()[portalIndex];
    const bool sharedMap =
        mapEditable_ && project_->mapEdits() && project_->mapEdits()->sharedScenarios(key_).size() > 1;
    PortalEditorDialog dlg(project_, key_, current, mapEditable_, sharedMap, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    try {
        auto nextPortals = *project_->portalSpawner();
        const auto beforePortals = nextPortals.json();
        auto updated = dlg.portal();
        std::optional<FieldEditDelta> mapDelta;
        if (mapEditable_ && project_->mapEdits() && maps_.contains(key_)) {
            const std::optional<QPointF> oldW =
                current.place3dPortal ? std::optional<QPointF>(maps_[key_].world(current.mapX, current.mapZ))
                                      : std::nullopt;
            const std::optional<QPointF> newW =
                updated.place3dPortal ? std::optional<QPointF>(maps_[key_].world(updated.mapX, updated.mapZ))
                                      : std::nullopt;
            if (oldW != newW) {
                auto nextMap = *project_->mapEdits();
                const auto beforeMap = nextMap;
                if (syncPortal3dPiece(nextMap, oldW, newW)) {
                    nextMap.model(key_);
                    mapDelta = beforeMap.difference(key_, nextMap);
                }
            }
        }
        nextPortals.setPortal(portalIndex, updated, project_->classData());
        const auto afterPortals = nextPortals.json();
        if (afterPortals == beforePortals && (!mapDelta || mapDelta->empty()))
            return;
        undo_->push(new PortalMapCommand(project_, beforePortals, afterPortals, mapDelta,
                                         "Edit portal spawner"));
        refresh(key_);
        selectObject(MapObject::Portal, portalIndex);
        notice_->setText("Portal spawner changes saved.");
    } catch (const Error &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ScenarioMapEditor::removeSelectedPortal() {
    const int row = objects_->currentRow();
    if (row < 0 || row >= canvas_->markers.size() ||
        canvas_->markers[row].kind != MapObject::Portal || !project_->portalSpawner())
        return;
    const int portalIndex = canvas_->markers[row].row;
    if (portalIndex < 0 || portalIndex >= project_->portalSpawner()->portals().size())
        return;
    try {
        auto nextPortals = *project_->portalSpawner();
        const auto beforePortals = nextPortals.json();
        const auto removed = nextPortals.portals()[portalIndex];
        std::optional<FieldEditDelta> mapDelta;
        if (mapEditable_ && removed.place3dPortal && project_->mapEdits() && maps_.contains(key_)) {
            auto nextMap = *project_->mapEdits();
            const auto beforeMap = nextMap;
            if (syncPortal3dPiece(nextMap, maps_[key_].world(removed.mapX, removed.mapZ),
                                  std::nullopt)) {
                nextMap.model(key_);
                mapDelta = beforeMap.difference(key_, nextMap);
            }
        }
        nextPortals.removePortal(portalIndex);
        undo_->push(new PortalMapCommand(project_, beforePortals, nextPortals.json(), mapDelta,
                                         "Remove portal spawner"));
        refresh(key_);
        notice_->setText("Portal spawner removed.");
    } catch (const Error &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ScenarioMapEditor::restoreScenarioPortals() {
    if (!project_->portalSpawner() || key_ <= 0)
        return;
    try {
        auto nextPortals = *project_->portalSpawner();
        const auto beforePortals = nextPortals.json();
        std::optional<FieldEditDelta> mapDelta;
        if (mapEditable_ && project_->mapEdits() && maps_.contains(key_)) {
            auto nextMap = *project_->mapEdits();
            const auto beforeMap = nextMap;
            bool touched = false;
            for (int idx : nextPortals.portalIndicesForScenario(key_)) {
                const auto &p = nextPortals.portals()[idx];
                if (p.place3dPortal)
                    touched |= syncPortal3dPiece(nextMap, maps_[key_].world(p.mapX, p.mapZ),
                                                 std::nullopt);
            }
            if (touched) {
                nextMap.model(key_);
                mapDelta = beforeMap.difference(key_, nextMap);
            }
        }
        nextPortals.restoreScenario(key_);
        const auto afterPortals = nextPortals.json();
        if (afterPortals == beforePortals && (!mapDelta || mapDelta->empty()))
            return;
        undo_->push(new PortalMapCommand(project_, beforePortals, afterPortals, mapDelta,
                                         "Restore scenario portals"));
        refresh(key_);
        notice_->setText("Restored this scenario's portal spawners.");
    } catch (const Error &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

} // namespace lordly
