#include "app/scenario_map_editor.h"
#include "app/scenario_map_canvas.h"
#include "app/scenario_map_commands.h"
#include "app/scenario_route_editor.h"
#include "app/squad_order_editor.h"
#include "app/squad_route_steps.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMetaType>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QUndoStack>
#include <QVBoxLayout>
#include <cmath>

namespace lordly {

void ScenarioMapEditor::selectMode(int toolIndex, int subIndex) {
    {
        const QSignalBlocker b1(tool_), b2(terrainAction_), b3(sceneryAction_);
        tool_->setCurrentIndex(toolIndex);
        if (toolIndex == 1)
            terrainAction_->setCurrentIndex(subIndex);
        else if (toolIndex == 2)
            sceneryAction_->setCurrentIndex(subIndex);
    }
    updateTool();
}

void ScenarioMapEditor::buildToolbars(QVBoxLayout *layout) {
    // Hidden compatibility selectors kept synced with the visible mode strip for tests & scripts.
    paintTools_ = new QWidget(this);
    paintTools_->hide();
    tool_ = new QComboBox(paintTools_);
    tool_->setObjectName("mapTool");
    tool_->addItems({"Select / move", "Terrain", "Scenery"});
    terrainAction_ = new QComboBox(paintTools_);
    terrainAction_->setObjectName("mapTerrainAction");
    terrainAction_->addItem("Paint terrain", 1);
    terrainAction_->addItem("Draw road", 2);
    terrainAction_->addItem("Erase painting", 3);
    sceneryAction_ = new QComboBox(paintTools_);
    sceneryAction_->setObjectName("mapSceneryAction");
    sceneryAction_->addItem("City pieces", 5);
    sceneryAction_->addItem("Mountain peaks", 6);

    // Row 1: Classic map-editor mode strip + view toggles + restore.
    auto *topBar = new QFrame;
    topBar->setObjectName("mapModeBar");
    topBar->setStyleSheet(
        "#mapModeBar {"
        "  background: #efe3c8;"
        "  border: 1px solid #cbb488;"
        "  border-radius: 6px;"
        "}"
        "#mapModeBar QPushButton[mapMode=\"true\"] {"
        "  padding: 4px 10px;"
        "  min-height: 22px;"
        "  border-radius: 4px;"
        "}"
        "#mapModeBar QPushButton[mapMode=\"true\"]:checked {"
        "  background: #7f2424;"
        "  color: #fff7e6;"
        "  border: 1px solid #591616;"
        "  font-weight: 600;"
        "}");
    auto *topRow = new QHBoxLayout(topBar);
    topRow->setContentsMargins(6, 4, 6, 4);
    topRow->setSpacing(4);

    auto makeModeBtn = [&](const QString &label, const char *name, const QString &tip,
                           int toolIdx, int subIdx) {
        auto *btn = new QPushButton(label);
        btn->setObjectName(name);
        btn->setCheckable(true);
        btn->setProperty("mapMode", true);
        btn->setToolTip(tip);
        topRow->addWidget(btn);
        connect(btn, &QPushButton::clicked, this,
                [this, toolIdx, subIdx] { selectMode(toolIdx, subIdx); });
        return btn;
    };
    modeSelect_ = makeModeBtn("Select", "mapModeSelect",
                              "Select and drag squads, towns, treasures, portals, and the map border.",
                              0, 0);
    modePaint_ = makeModeBtn("Terrain", "mapModePaint",
                             "Paint terrain types and edit mountain peaks inside Highlands.",
                             1, 0);
    modeRoad_ = makeModeBtn("Road", "mapModeRoad", "Draw roads directly on the map.", 1, 1);
    modeErase_ = makeModeBtn("Erase", "mapModeErase",
                             "Erase painted terrain and roads back to the opened ROM.", 1, 2);
    modeCity_ = makeModeBtn("City", "mapModeCity",
                            "Place 3D city buildings, walls, portals, or paint cobblestone roads.",
                            2, 0);
    modeSelect_->setChecked(true);

    auto *sep1 = new QFrame;
    sep1->setFrameShape(QFrame::VLine);
    sep1->setStyleSheet("color: #cbb488;");
    topRow->addWidget(sep1);

    auto *fit = new QPushButton("Fit");
    fit->setObjectName("mapFit");
    fit->setToolTip("Reset zoom and fit the entire map in view.");
    topRow->addWidget(fit);

    auto *grid = new QCheckBox("Grid");
    grid->setObjectName("mapGrid");
    grid->setChecked(false);
    auto *labels = new QCheckBox("Labels");
    labels->setObjectName("mapLabels");
    labels->setChecked(true);
    terrain_ = new QCheckBox("Battlefield");
    terrain_->setObjectName("mapTerrain");
    terrain_->setToolTip("Show the in-scenario terrain, roads and buildings from your ROM.");
    terrain_->setChecked(true);
    auto *boundaryToggle = new QCheckBox("Boundary");
    boundaryToggle->setObjectName("mapBoundary");
    boundaryToggle->setToolTip(
        "Gold: cursor limit. Blue: terrain edge. Drag the gold corner handles in Select mode; "
        "terrain keeps a two-cell safety margin.");
    boundaryToggle->setChecked(true);
    topRow->addWidget(grid);
    topRow->addWidget(labels);
    topRow->addWidget(terrain_);
    topRow->addWidget(boundaryToggle);
    topRow->addStretch();

    restoreMap_ = new QPushButton("Restore map");
    restoreMap_->setObjectName("mapRestore");
    restoreMap_->setToolTip(
        "Restore all terrain, road, city scenery, and peak edits on this map from the opened ROM.");
    topRow->addWidget(restoreMap_);
    layout->addWidget(topBar);

    // Row 2: Contextual tool options bar (only shown when Terrain, Road, Erase, City, or Peaks is active).
    toolOptionsBar_ = new QFrame;
    toolOptionsBar_->setObjectName("mapToolOptions");
    toolOptionsBar_->setStyleSheet(
        "#mapToolOptions {"
        "  background: #f5ebd4;"
        "  border: 1px solid #d4bf96;"
        "  border-radius: 5px;"
        "}");
    auto *optRow = new QHBoxLayout(toolOptionsBar_);
    optRow->setContentsMargins(8, 4, 8, 4);
    optRow->setSpacing(8);

    terrainSubToggle_ = new QWidget;
    terrainSubToggle_->setObjectName("mapTerrainSubToggle");
    auto *subRow = new QHBoxLayout(terrainSubToggle_);
    subRow->setContentsMargins(0, 0, 0, 0);
    subRow->setSpacing(3);
    auto makeSubBtn = [&](const QString &label, const char *name, const QString &tip,
                          int toolIdx, int subIdx) {
        auto *btn = new QPushButton(label);
        btn->setObjectName(name);
        btn->setCheckable(true);
        btn->setProperty("mapMode", true);
        btn->setToolTip(tip);
        subRow->addWidget(btn);
        connect(btn, &QPushButton::clicked, this,
                [this, toolIdx, subIdx] { selectMode(toolIdx, subIdx); });
        return btn;
    };
    terrainSubPaint_ = makeSubBtn(
        "Paint", "mapTerrainSubPaint",
        "Paint terrain types (Plain, Forest, Highlands, Snow, Marsh, Water).", 1, 0);
    modePeaks_ = makeSubBtn(
        "Peaks", "mapModePeaks",
        "Add, move, remove, and adjust mountain peak heights inside Highlands.", 2, 1);
    auto *subSep = new QFrame;
    subSep->setFrameShape(QFrame::VLine);
    subSep->setStyleSheet("color: #cbb488;");
    subRow->addWidget(subSep);
    optRow->addWidget(terrainSubToggle_);
    terrainSubToggle_->hide();

    paintTypeLabel_ = new QLabel("Type");
    paintType_ = new QComboBox;
    paintType_->setObjectName("mapPaintType");
    for (int type = 1; type <= 14; ++type)
        paintType_->addItem(Encounters::mapTerrainName(type), type);
    paintType_->setCurrentIndex(2);
    paintType_->setToolTip("Paint over existing roads with Plain or another terrain to remove "
                           "them. Highlands raise the ground; forests add a canopy and edge. "
                           "Existing landforms and fixed fortress walls remain.");
    optRow->addWidget(paintTypeLabel_);
    optRow->addWidget(paintType_);

    cityTools_ = new QWidget;
    auto *cityLayout = new QHBoxLayout(cityTools_);
    cityLayout->setContentsMargins(0, 0, 0, 0);
    cityLayout->setSpacing(6);
    cityLayout->addWidget(new QLabel("Piece"));
    cityType_ = new QComboBox;
    cityType_->setObjectName("mapCityType");
    cityType_->setIconSize(QSize(44, 44));
    cityType_->setMinimumWidth(260);
    cityType_->setMinimumHeight(42);
    cityType_->setMaxVisibleItems(12);
    cityType_->addItem("Cobblestone paving", 32);
    cityType_->addItem("Cobblestone road", 33);
    cityType_->addItem("Romulus road", 34);
    cityType_->addItem("Talpaea road", 35);
    cityLayout->addWidget(cityType_);
    cityLayout->addWidget(new QLabel("Rotation"));
    cityAngle_ = new QSpinBox;
    cityAngle_->setObjectName("mapCityRotation");
    cityAngle_->setRange(0, 359);
    cityAngle_->setSingleStep(15);
    cityAngle_->setSuffix("°");
    cityAngle_->setWrapping(true);
    cityLayout->addWidget(cityAngle_);
    optRow->addWidget(cityTools_);

    brushLabel_ = new QLabel("Radius");
    brushSize_ = new QDoubleSpinBox;
    brushSize_->setObjectName("mapBrushSize");
    brushSize_->setRange(1, 16);
    brushSize_->setDecimals(1);
    brushSize_->setSingleStep(.5);
    brushSize_->setValue(3);
    optRow->addWidget(brushLabel_);
    optRow->addWidget(brushSize_);

    peakTools_ = new QWidget;
    auto *peakToolbar = new QHBoxLayout(peakTools_);
    peakToolbar->setContentsMargins(0, 0, 0, 0);
    peakToolbar->setSpacing(6);
    addPeak_ = new QPushButton("+ Add peak on map");
    addPeak_->setObjectName("mapPeakAdd");
    addPeak_->setCheckable(true);
    peakToolbar->addWidget(addPeak_);
    restorePeaks_ = new QPushButton("Restore all peaks");
    restorePeaks_->setObjectName("mapPeaksRestore");
    peakToolbar->addWidget(restorePeaks_);
    optRow->addWidget(peakTools_);

    toolHint_ = new QLabel;
    toolHint_->setStyleSheet("color: #5c4932;");
    optRow->addWidget(toolHint_, 1);
    layout->addWidget(toolOptionsBar_);
    toolOptionsBar_->hide();

    mapScope_ = new QLabel;
    mapScope_->setObjectName("mapEditScope");
    mapScope_->setWordWrap(true);
    layout->addWidget(mapScope_);

    paintTypeLabel_->hide();
    paintType_->setEnabled(false);
    paintType_->hide();
    cityTools_->hide();
    peakTools_->hide();
    brushLabel_->hide();
    brushSize_->hide();
    brushSize_->setEnabled(false);

    for (auto choice : {tool_, terrainAction_, sceneryAction_})
        connect(choice, &QComboBox::currentIndexChanged, this, [this] { updateTool(); });
    connect(paintType_, &QComboBox::currentIndexChanged, this, [this] {
        canvas_->cancelDrag();
        const int terrain = paintType_->currentData().toInt();
        canvas_->straightBrush = activeTool() == 1 && (terrain == 2 || terrain == 10);
        canvas_->update();
    });
    connect(cityType_, &QComboBox::currentIndexChanged, this, [this] { updateCityTool(); });
    connect(cityAngle_, &QSpinBox::valueChanged, this, [this] { updateCityTool(); });
    connect(brushSize_, &QDoubleSpinBox::valueChanged, this, [this](double n) {
        canvas_->brushRadius = n;
        canvas_->update();
    });
    connect(restoreMap_, &QPushButton::clicked, this, [this] {
        try {
            auto next = *project_->mapEdits();
            const auto before = next;
            next.restore(key_);
            if (!before.difference(key_, next).empty()) {
                undo_->push(new FieldEditCommand(project_, before.difference(key_, next),
                                                 "Restore map terrain and buildings"));
                refresh(key_);
            }
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
}

void ScenarioMapEditor::buildSceneryInspectors(QVBoxLayout *fields) {
    cityInspector_ = new QWidget;
    auto cityFields = new QHBoxLayout(cityInspector_);
    cityFields->setContentsMargins(0, 0, 0, 0);
    cityFields->addWidget(new QLabel("Rotation"));
    placedCityAngle_ = new QSpinBox;
    placedCityAngle_->setObjectName("mapPlacedCityRotation");
    placedCityAngle_->setRange(0, 359);
    placedCityAngle_->setSingleStep(15);
    placedCityAngle_->setSuffix("°");
    cityFields->addWidget(placedCityAngle_);
    auto removeCity = new QPushButton("Remove piece");
    placedCityAngle_->setKeyboardTracking(false);
    removeCity->setObjectName("mapCityRemove");
    cityFields->addWidget(removeCity);
    fields->addWidget(cityInspector_);
    cityInspector_->hide();
    connect(placedCityAngle_, &QSpinBox::valueChanged, this, [this] {
        if (loading_)
            return;
        const int row = objects_->currentRow();
        if (row < 0 || row >= canvas_->markers.size() ||
            canvas_->markers[row].kind != MapObject::City)
            return;
        const int index = canvas_->markers[row].row;
        editCity(index, project_->mapEdits()->changes(key_).city[index].position,
                 placedCityAngle_->value());
    });
    connect(removeCity, &QPushButton::clicked, this, [this] {
        const int row = objects_->currentRow();
        if (row < 0 || row >= canvas_->markers.size() ||
            canvas_->markers[row].kind != MapObject::City)
            return;
        try {
            auto next = *project_->mapEdits();
            const auto before = next;
            next.removeCity(key_, canvas_->markers[row].row);
            undo_->push(
                new FieldEditCommand(project_, before.difference(key_, next), "Remove city piece"));
            refresh(key_);
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });

    peakInspector_ = new QWidget;
    auto peakFields = new QVBoxLayout(peakInspector_);
    peakFields->setContentsMargins(0, 0, 0, 0);
    auto peakHelp =
        new QLabel("Drag the marker base to move the peak, or the diamond to change height. "
                   "Release to redraw the slopes. Escape cancels the drag.");
    peakHelp->setWordWrap(true);
    peakFields->addWidget(peakHelp);
    peakFields->addWidget(new QLabel("Height above ground"));
    peakHeight_ = new QDoubleSpinBox;
    peakHeight_->setObjectName("mapPeakHeight");
    peakHeight_->setRange(0, 8);
    peakHeight_->setDecimals(2);
    peakHeight_->setSingleStep(.1);
    peakHeight_->setKeyboardTracking(false);
    peakFields->addWidget(peakHeight_);
    restorePeak_ = new QPushButton("Restore peak height");
    restorePeak_->setObjectName("mapPeakRestore");
    peakFields->addWidget(restorePeak_);
    auto removePeak = new QPushButton("Remove peak");
    removePeak->setObjectName("mapPeakRemove");
    peakFields->addWidget(removePeak);
    fields->addWidget(peakInspector_);
    peakInspector_->hide();
    connect(peakHeight_, &QDoubleSpinBox::valueChanged, this, [this](double height) {
        if (!loading_)
            editPeak(objects_->currentRow(), height);
    });
    connect(restorePeak_, &QPushButton::clicked, this, [this] {
        const int row = objects_->currentRow();
        if (row >= 0 && row < canvas_->markers.size())
            editPeak(row, canvas_->markers[row].peak.defaultHeight);
    });
    canvas_->heightMoved = [this](int row, double height) { editPeak(row, height); };
    connect(removePeak, &QPushButton::clicked, this, [this] {
        const int row = objects_->currentRow();
        if (row < 0 || row >= canvas_->markers.size() ||
            canvas_->markers[row].kind != MapObject::Peak)
            return;
        try {
            auto next = *project_->mapEdits();
            next.removePeak(key_, canvas_->markers[row].peak);
            commitPeakEdit(next, "Remove mountain peak");
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(addPeak_, &QPushButton::toggled, this, [this](bool on) {
        canvas_->cancelDrag();
        canvas_->addingPeak = on;
        canvas_->setCursor(Qt::CrossCursor);
        notice_->setText(on ? "Click inside Highlands to add a peak. Escape cancels."
                            : "Drag the base to move the peak, or the diamond to change height.");
        canvas_->update();
    });
    canvas_->cancelPeakPlacement = [this] { addPeak_->setChecked(false); };
    canvas_->peakPlaced = [this](QPointF position) {
        try {
            auto next = *project_->mapEdits();
            const auto peak = next.addPeak(key_, position);
            addPeak_->setChecked(false);
            commitPeakEdit(next, "Add mountain peak", peak);
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    };
    connect(restorePeaks_, &QPushButton::clicked, this, [this] {
        auto next = *project_->mapEdits();
        next.restorePeaks(key_);
        commitPeakEdit(next, "Restore mountain peaks");
    });

    canvas_->resizedBoundary = [this](QRectF b) { changeBoundary(b); };
    canvas_->painted = [this](const QVector<QPointF> &stroke) { paint(stroke); };
}

int ScenarioMapEditor::activeTool() const {
    // Keep the existing brush operations independent of their grouped selectors.
    if (tool_->currentIndex() == 1)
        return terrainAction_->currentData().toInt();
    if (tool_->currentIndex() == 2)
        return sceneryAction_->currentData().toInt();
    return 0;
}

void ScenarioMapEditor::updateTool() {
    const int mode = activeTool();
    if (mode) {
        canvas_->cancelPlacement();
        routes_->orderEditor()->cancelPick();
        routes_->stepsEditor()->cancelPick();
    }
    canvas_->cancelDrag();
    canvas_->brushMode = mode < 4 ? mode : 0;

    if (modeSelect_) {
        const QSignalBlocker b0(modeSelect_), b1(modePaint_), b2(modeRoad_), b3(modeErase_),
            b4(modeCity_), b5(modePeaks_), b6(terrainSubPaint_);
        modeSelect_->setChecked(mode == 0);
        modePaint_->setChecked(mode == 1 || mode == 6);
        modeRoad_->setChecked(mode == 2);
        modeErase_->setChecked(mode == 3);
        modeCity_->setChecked(mode == 5);
        if (terrainSubPaint_)
            terrainSubPaint_->setChecked(mode == 1);
        if (modePeaks_)
            modePeaks_->setChecked(mode == 6);
    }

    toolOptionsBar_->setVisible(mode != 0);
    if (terrainSubToggle_)
        terrainSubToggle_->setVisible(mode == 1 || mode == 6);
    cityTools_->setVisible(mode == 5);
    peakTools_->setVisible(mode == 6);
    addPeak_->setChecked(false);
    paintTypeLabel_->setVisible(mode == 1);
    paintType_->setVisible(mode == 1);
    paintType_->setEnabled(mode == 1);
    brushLabel_->setVisible(mode > 0 && mode < 4);
    brushSize_->setVisible(mode > 0 && mode < 4);
    brushSize_->setEnabled(mode > 0 && mode < 4);
    toolHint_->setText(
        mode == 1   ? "Drag to paint terrain. Highlands raise mountains; forests add canopy."
        : mode == 2 ? "Drag to draw roads. Paint Plain over roads to remove them."
        : mode == 3 ? "Drag to restore terrain and roads back to the opened ROM."
        : mode == 5 ? "Drag cobblestone/roads, or click to place a 3D building or wall."
        : mode == 6 ? "Drag base to move a peak; drag diamond to change height."
                    : QString());
    const int terrain = paintType_->currentData().toInt();
    canvas_->straightBrush = mode == 1 && (terrain == 2 || terrain == 10);
    canvas_->editBoundary = mode == 0 && key_ > 0 && key_ != 39;
    if (mode == 5)
        updateCityTool();
    else
        canvas_->cityFootprint.clear();
    canvas_->setCursor(mode ? Qt::CrossCursor : Qt::ArrowCursor);
    if (!loading_)
        refresh(key_);
}

void ScenarioMapEditor::editPeak(int row, double height) {
    if (row < 0 || row >= canvas_->markers.size() || canvas_->markers[row].kind != MapObject::Peak)
        return;
    try {
        auto next = *project_->mapEdits();
        next.setPeakHeight(key_, canvas_->markers[row].peak, height);
        commitPeakEdit(next, "Change mountain peak height");
    } catch (const Error &e) {
        select(row);
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ScenarioMapEditor::movePeak(int row, QPointF position) {
    if (row < 0 || row >= canvas_->markers.size() || canvas_->markers[row].kind != MapObject::Peak)
        return;
    try {
        auto next = *project_->mapEdits();
        next.movePeak(key_, canvas_->markers[row].peak, position);
        commitPeakEdit(next, "Move mountain peak");
    } catch (const Error &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ScenarioMapEditor::commitPeakEdit(const MapEdits &next, const QString &label,
                                       std::optional<MountainPeak> selected) {
    const auto before = *project_->mapEdits();
    if (before.difference(key_, next).empty())
        return;
    undo_->push(new FieldEditCommand(project_, before.difference(key_, next), label));
    refresh(key_);
    if (selected)
        for (int i = 0; i < canvas_->markers.size(); ++i)
            if (canvas_->markers[i].kind == MapObject::Peak &&
                canvas_->markers[i].peak.sameIdentity(*selected)) {
                objects_->setCurrentRow(i);
                break;
            }
}

void ScenarioMapEditor::changeBoundary(QRectF b) {
    if (loading_ || key_ < 1 || !project_->mapEdits())
        return;
    try {
        auto next = *project_->mapEdits();
        const auto before = next;
        next.setBoundary(key_, b);
        if (!before.difference(key_, next).empty()) {
            undo_->push(new FieldEditCommand(project_, before.difference(key_, next),
                                             "Resize playable boundary"));
            refresh(key_);
        }
    } catch (const Error &e) {
        const auto message = QString::fromUtf8(e.what());
        refresh(key_);
        notice_->setText(message);
    }
}

void ScenarioMapEditor::paint(const QVector<QPointF> &stroke) {
    if (key_ < 1 || !project_->mapEdits())
        return;
    try {
        auto next = *project_->mapEdits();
        const auto before = next;
        const bool cityMode = activeTool() == 5;
        if (cityMode && cityType_->currentData().metaType().id() == QMetaType::QString) {
            const auto p = stroke.last();
            const auto &b = maps_[key_].bounds;
            next.placeCity(key_, cityType_->currentData().toString(),
                           b.topLeft() + QPointF(p.x() * b.width() / 256, p.y() * b.height() / 256),
                           cityAngle_->value());
            next.model(key_);
            undo_->push(
                new FieldEditCommand(project_, before.difference(key_, next), "Place city piece"));
            refresh(key_);
            objects_->setCurrentRow(-1);
            notice_->setText("City piece placed. Click to place another, or choose Select / move.");
            return;
        }
        const int type = activeTool() == 3   ? 255
                         : activeTool() == 2 ? 1
                         : cityMode          ? cityType_->currentData().toInt()
                                             : paintType_->currentData().toInt();
        next.paint(key_, stroke, type, brushSize_->value());
        if (before.difference(key_, next).empty())
            return;
        next.model(key_); // Check geometry and texture budgets before committing.
        undo_->push(new FieldEditCommand(project_, before.difference(key_, next),
                                         type == 255 ? "Erase map painting"
                                         : type == 1 ? "Paint road"
                                                     : "Paint terrain"));
        refresh(key_);
    } catch (const Error &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ScenarioMapEditor::updateCityTool() {
    if (activeTool() != 5 || !project_->mapEdits() || !maps_.contains(key_))
        return;
    try {
        if (cityType_->count() == 4) {
            QSignalBlocker blocked(cityType_);
            for (const auto &asset : project_->mapEdits()->cityAssets())
                cityType_->addItem(QPixmap::fromImage(asset.thumbnail), asset.name, asset.id);
        }
        canvas_->cancelDrag();
        canvas_->brushMode = 5;
        canvas_->straightBrush = false;
        canvas_->cityFootprint.clear();
        const bool object = cityType_->currentData().metaType().id() == QMetaType::QString;
        cityAngle_->setEnabled(object);
        brushSize_->setEnabled(!object);
        brushSize_->setVisible(!object);
        brushLabel_->setVisible(!object);
        if (object) {
            const auto &asset =
                project_->mapEdits()->cityAsset(cityType_->currentData().toString());
            const auto &b = maps_[key_].bounds;
            const double a = cityAngle_->value() * 3.141592653589793 / 180.;
            for (auto p : {asset.bounds.topLeft(), asset.bounds.topRight(),
                           asset.bounds.bottomRight(), asset.bounds.bottomLeft()})
                canvas_->cityFootprint
                    << QPointF((p.x() * std::cos(a) - p.y() * std::sin(a)) * 256 / b.width(),
                               (p.x() * std::sin(a) + p.y() * std::cos(a)) * 256 / b.height());
        }
        canvas_->update();
    } catch (const Error &e) {
        canvas_->brushMode = 0;
        notice_->setText(QString::fromUtf8(e.what()));
    }
}

void ScenarioMapEditor::editCity(int row, QPointF position, int rotation) {
    try {
        auto next = *project_->mapEdits();
        const auto before = next;
        next.moveCity(key_, row, position, rotation);
        next.model(key_);
        if (!before.difference(key_, next).empty()) {
            undo_->push(new FieldEditCommand(project_, before.difference(key_, next),
                                             "Move or rotate city piece"));
            refresh(key_);
        }
    } catch (const Error &e) {
        const auto message = QString::fromUtf8(e.what());
        select(objects_->currentRow());
        notice_->setText(message);
    }
}

} // namespace lordly
