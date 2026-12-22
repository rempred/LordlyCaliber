#include "app/scenario_map_editor.h"
#include "app/scenario_map_canvas.h"
#include "app/scenario_map_commands.h"
#include "app/scenario_route_editor.h"
#include "app/squad_order_editor.h"
#include "app/squad_route_steps.h"
#include <QComboBox>
#include <QDoubleSpinBox>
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

void ScenarioMapEditor::buildToolbars(QVBoxLayout *layout) {
    paintTools_ = new QWidget;
    auto painting = new QHBoxLayout(paintTools_);
    painting->setContentsMargins(0, 0, 0, 0);
    tool_ = new QComboBox;
    tool_->setObjectName("mapTool");
    tool_->addItems({"Select / move", "Terrain", "Scenery"});
    painting->addWidget(tool_);
    terrainAction_ = new QComboBox;
    terrainAction_->setObjectName("mapTerrainAction");
    terrainAction_->addItem("Paint terrain", 1);
    terrainAction_->addItem("Draw road", 2);
    terrainAction_->addItem("Erase painting", 3);
    terrainAction_->hide();
    painting->addWidget(terrainAction_);
    sceneryAction_ = new QComboBox;
    sceneryAction_->setObjectName("mapSceneryAction");
    sceneryAction_->addItem("City pieces", 5);
    sceneryAction_->addItem("Mountain peaks", 6);
    sceneryAction_->hide();
    painting->addWidget(sceneryAction_);
    paintType_ = new QComboBox;
    paintType_->setObjectName("mapPaintType");
    for (int type = 1; type <= 14; ++type)
        paintType_->addItem(Encounters::mapTerrainName(type), type);
    paintType_->setCurrentIndex(2);
    painting->addWidget(paintType_);
    brushLabel_ = new QLabel("Brush radius");
    painting->addWidget(brushLabel_);
    brushSize_ = new QDoubleSpinBox;
    brushSize_->setObjectName("mapBrushSize");
    brushSize_->setRange(1, 16);
    brushSize_->setDecimals(1);
    brushSize_->setSingleStep(.5);
    brushSize_->setValue(3);
    painting->addWidget(brushSize_);
    auto restore = new QPushButton("Restore map from opened ROM");
    restore->setObjectName("mapRestore");
    painting->addWidget(restore);
    painting->addStretch();
    layout->addWidget(paintTools_);

    peakTools_ = new QWidget;
    auto peakToolbar = new QHBoxLayout(peakTools_);
    peakToolbar->setContentsMargins(0, 0, 0, 0);
    peakToolbar->addWidget(new QLabel("Base: move · Diamond: height"));
    addPeak_ = new QPushButton("Add peak on map");
    addPeak_->setObjectName("mapPeakAdd");
    addPeak_->setCheckable(true);
    peakToolbar->addWidget(addPeak_);
    restorePeaks_ = new QPushButton("Restore all peaks");
    restorePeaks_->setObjectName("mapPeaksRestore");
    peakToolbar->addWidget(restorePeaks_);
    peakToolbar->addStretch();
    layout->addWidget(peakTools_);
    peakTools_->hide();

    cityTools_ = new QWidget;
    auto cityLayout = new QHBoxLayout(cityTools_);
    cityLayout->setContentsMargins(0, 0, 0, 0);
    cityLayout->addWidget(new QLabel("City pieces"));
    cityType_ = new QComboBox;
    cityType_->setObjectName("mapCityType");
    cityType_->setIconSize(QSize(48, 48));
    cityType_->setMinimumWidth(280);
    cityType_->setMinimumHeight(42);
    cityType_->setMaxVisibleItems(12);
    cityType_->addItem("Cobblestone paving", 32);
    cityType_->addItem("Cobblestone road", 33);
    cityType_->addItem("Romulus road", 34);
    cityType_->addItem("Talpaea road", 35);
    cityLayout->addWidget(cityType_, 1);
    cityLayout->addWidget(new QLabel("Rotation"));
    cityAngle_ = new QSpinBox;
    cityAngle_->setObjectName("mapCityRotation");
    cityAngle_->setRange(0, 359);
    cityAngle_->setSingleStep(15);
    cityAngle_->setSuffix("°");
    cityAngle_->setWrapping(true);
    cityLayout->addWidget(cityAngle_);
    auto cityHelp = new QLabel("Drag paving and roads. Click to place a building or wall.");
    cityHelp->setWordWrap(true);
    cityLayout->addWidget(cityHelp, 1);
    layout->addWidget(cityTools_);
    cityTools_->hide();

    mapScope_ = new QLabel;
    mapScope_->setObjectName("mapEditScope");
    mapScope_->setWordWrap(true);
    layout->addWidget(mapScope_);

    paintType_->setToolTip("Paint over existing roads with Plain or another terrain to remove "
                           "them. Highlands raise the ground; forests add a canopy and edge. "
                           "Existing landforms and fixed fortress walls remain.");
    tool_->setToolTip("Select / move edits objects and the map border. Terrain groups painting, "
                      "roads and erasing. Scenery groups city pieces and mountain peaks.");
    terrainAction_->setToolTip("Drag to paint. Erase painting restores the opened ROM in that area. "
                               "Each stroke can be undone.");

    paintType_->setEnabled(false);
    paintType_->hide();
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
    connect(restore, &QPushButton::clicked, this, [this] {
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
    terrainAction_->setVisible(tool_->currentIndex() == 1);
    sceneryAction_->setVisible(tool_->currentIndex() == 2);
    cityTools_->setVisible(mode == 5);
    peakTools_->setVisible(mode == 6);
    addPeak_->setChecked(false);
    paintType_->setVisible(mode == 1);
    paintType_->setEnabled(mode == 1);
    brushLabel_->setVisible(mode > 0 && mode < 4);
    brushSize_->setVisible(mode > 0 && mode < 4);
    brushSize_->setEnabled(mode > 0 && mode < 4);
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
