#pragma once
#include "engine/image.h"
#include <QMap>
#include <QPointF>
#include <QRectF>
#include <QVector>
#include <optional>

namespace lordly {
// World X/Z coordinates. The image is a separate reference: its projection is
// not assumed to equal the gameplay rectangle.
struct ScenarioMap {
    QRectF bounds;
    QVector<QPointF> points; // One-based placement selectors.
    QString imageName;
    QString placementNotice;
    std::optional<RasterImage> image;
    std::optional<QRectF> imageBounds; // Calibrated approximate world rectangle, source-bound.
    std::optional<QRectF> imageGridBounds() const;
    static ScenarioMap load(const Rom &rom, int key);
    static QMap<int, int> initialSiteCounts(const Rom &rom);
    // Returns {nativeStrongholdCap, nativeTotalPoints} for the six castle-gate
    // fortress stages (Keys 39, 47, 48, 51, 60, 61), or {0, 0} for ordinary maps.
    static QPair<int, int> fortressNativeCounts(int key);
    static int fortressExtraPoints(int key);
    // Translates an active stronghold row (SCINCSV index) to its 0-based index in pointsKey.
    static int sitePointIndex(int key, int siteRow);
    QPointF world(int x, int z) const;
    QPoint bytes(QPointF position, bool selectorEncoding) const;
    std::optional<QPointF> placement(int x, int z) const;
};
} // namespace lordly
