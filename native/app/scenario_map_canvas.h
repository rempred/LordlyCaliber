#pragma once
#include "app/scenario_map_editor.h"
#include "engine/map_edits.h"
#include <QColor>
#include <QImage>
#include <QPair>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QString>
#include <QVector>
#include <QWidget>
#include <functional>
#include <optional>

class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QWheelEvent;

namespace lordly {

QImage mapIcon(const QImage &source, bool portrait);

struct MapMarker {
    MapObject kind;
    int row;
    QString label;
    std::optional<QPointF> position;
    QColor color;
    QImage icon;
    bool locked = false;
    QPolygonF footprint;
    MountainPeak peak;
    int legionGroupId = 0;
    int legionSlot = -1; // 0 = leader, 1..4 = follower
    int legionLeaderMarker = -1;
    int legionParentMarker = -1;
    qreal radius() const {
        if (kind == MapObject::Squad && legionSlot > 0)
            return 12.;
        return kind == MapObject::Squad || kind == MapObject::Treasure ? 16.
               : kind == MapObject::Portal                             ? 12.
               : kind == MapObject::Waypoint                           ? 4.
                                                                       : 6.;
    }
    int layer() const {
        if (kind == MapObject::Squad && legionSlot == 0)
            return 3;
        return kind == MapObject::Site ? 0 : kind == MapObject::Waypoint ? 1 : 2;
    }
    bool movable() const {
        return !locked;
    }
};

class MapCanvas : public QWidget {
  public:
    explicit MapCanvas(QWidget *parent = nullptr);
    QVector<MapMarker> markers;
    QVector<QPair<int, QRectF>> labelHits;
    QVector<QPair<int, int>> edges;
    QVector<QPointF> route;
    struct StepMarker {
        int row;
        QString number;
        QPointF position;
    };
    QVector<StepMarker> stepMarkers;
    QVector<int> routeRows;
    QVector<QPair<int, QRectF>> stepHits;
    QVector<QPair<QString, QRectF>> triggerAreas;
    int selectedStep = -1;
    std::function<void(int)> stepSelected;
    bool routeReached = false;
    std::optional<QPointF> destination;
    bool draftRoute = false;
    std::function<void(int)> selected;
    std::function<void(int)> doubleClicked;
    std::function<void(int, QPointF)> moved;
    std::function<void(int, double)> heightMoved;
    bool addingPeak = false;
    std::function<void(QPointF)> peakPlaced;
    std::function<void()> cancelPeakPlacement;
    std::function<void(QPointF)> place;
    std::function<void()> cancelPlacement;
    bool placing = false;
    bool pickingDestination = false;
    std::function<void(QPointF)> destinationPicked;
    std::function<void()> cancelDestination;
    int brushMode = 0;
    double brushRadius = 3;
    bool straightBrush = false;
    QPolygonF cityFootprint;
    QVector<QPointF> stroke;
    std::function<void(const QVector<QPointF> &)> painted;
    int current = -1;
    bool grid = false, labels = true, showTerrain = true;
    QImage terrain;
    QRectF terrainBounds, boundary;
    bool showBoundary = true, editBoundary = false;
    QImage terrainEdge;
    int boundaryCorner = -1;
    QRectF boundaryDrag;
    std::function<void(QRectF)> resizedBoundary;

    void cancelDrag();
    void resetView();
    QPointF toPixel(QPointF p) const;
    QPointF fromPixel(QPointF p) const;
    double draggedHeight(int row, QPointF mouse) const;
    QPointF peakBasePixel(int row) const;
    QPointF markerPixel(int row) const;

  protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

  private:
    struct MarkerHit {
        int row = -1;
        bool peakBase = false;
    };
    MarkerHit markerHit(QPointF point) const;
    void updatePeakCursor();
    void extendStroke(QPointF p);

    qreal zoom_ = 1;
    QPointF pan_, mouse_, press_, dragOffset_;
    int drag_ = -1;
    bool dragging_ = false, panning_ = false, movingPeak_ = false;
};

} // namespace lordly
