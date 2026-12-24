#pragma once
#include "engine/battlefield.h"
#include "engine/field_resources.h"
#include "engine/scenario_map.h"
#include <QJsonObject>
namespace lordly {
struct FieldMapSource {
    int key = 0, modelId = 0, geometryIndex = 0, terrainIndex = 0, pointIndex = 0;
    ScenarioMap map;
    Battlefield field;
    QVector<FieldMember> geometry, terrain;
    QByteArray points, visualTerrain;
    QVector<FieldTriangle> terrainFaces;
    QRectF boundary;
};
struct MountainPeak {
    QPointF position; // 256 by 256 map grid.
    int terrain = 7;
    double height = 0, defaultHeight = 0;
    QPointF origin;  // Default summit identity, independent of its edited position.
    int addedId = 0; // Positive IDs identify explicitly added summits.
    bool removed = false;
    bool operator==(const MountainPeak &) const = default;
    bool sameIdentity(const MountainPeak &other) const {
        return addedId || other.addedId ? addedId == other.addedId
                                        : terrain == other.terrain && origin == other.origin;
    }
};
struct FieldChanges {
    QByteArray paint = QByteArray(65536, char(-1));
    QMap<int, QPointF> sites;
    QVector<QPointF> addedSites;
    std::optional<QRectF> boundary;
    QVector<CityPlacement> city;
    QVector<MountainPeak> peaks;
    bool operator==(const FieldChanges &) const = default;
};
struct FieldPaintDelta {
    int offset = 0;
    QByteArray before, after;
};
struct FieldEditDelta {
    int model = 0;
    FieldChanges before, after; // Paint is stored only in the changed runs below.
    QVector<FieldPaintDelta> paint;
    bool empty() const { return before == after && paint.isEmpty(); }
    qsizetype bytes() const;
};
struct FieldPlan {
    int geometryIndex = 0, terrainIndex = 0, pointIndex = 0;
    QByteArray geometry, terrain, points;
};
class MapEdits {
  public:
    static MapEdits load(const Rom &);
    const FieldMapSource &source(int key) const;
    const FieldChanges &changes(int key) const;
    QVector<int> sharedScenarios(int key) const;
    int scenarioForModel(int model) const;
    QVector<QPointF> points(int key) const;
    int siteCount(int key) const;
    bool canMoveSite(int key, int row) const;
    void moveSite(int key, int row, QPointF destination);
    int addSite(int key, QPointF destination);
    void removeAddedSite(int key, int row);
    void clearAddedSites(int key);
    void paint(int key, const QVector<QPointF> &stroke, int terrain, double radius);
    QVector<MountainPeak> mountainPeaks(int key) const;
    void setPeakHeight(int key, const MountainPeak &, double height);
    MountainPeak addPeak(int key, QPointF position, double height = 1.6);
    void movePeak(int key, const MountainPeak &, QPointF position);
    void removePeak(int key, const MountainPeak &);
    void restorePeaks(int key);
    const QVector<CityAsset> &cityAssets() const;
    const CityAsset &cityAsset(const QString &id) const;
    QString siteBuilding(int key, int row) const;
    void setSiteBuilding(int key, int row, const QString &asset, int rotation = 0);
    void placeCity(int key, const QString &asset, QPointF position, int rotation = 0,
                   int siteIndex = 0);
    void moveCity(int key, int row, QPointF position, int rotation);
    void removeCity(int key, int row);
    QRectF boundary(int key) const;
    void setBoundary(int key, QRectF boundary);
    void restore(int key);
    QByteArray model(int key) const;
    QByteArray fineTerrain(int key) const;
    QByteArray movementTerrain(int key) const;
    QVector<FieldPlan> plan() const;
    QByteArray rebuild(const Rom &) const;
    QJsonObject json() const;
    void apply(const QJsonObject &);
    FieldEditDelta difference(int key, const MapEdits &after) const;
    void applyDelta(const FieldEditDelta &, bool forward);
    quint64 revision(int key) const { return revisions_.value(modelId(key)); }
    bool modified() const {
        return !edits_.isEmpty();
    }
    int changedMaps() const {
        return int(edits_.size());
    }

  private:
    Rom rom_;
    mutable QMap<int, FieldMapSource> sources_;
    mutable QMap<int, FieldBrush> textures_;
    mutable QVector<CityAsset> cityAssets_;
    QMap<int, FieldChanges> edits_;
    QMap<int, quint64> revisions_;
    void touch(int model);
    int modelId(int key) const;
    FieldBrush texture(int code) const;
    void prune(int model);
    MountainPeak currentPeak(int key, const MountainPeak &) const;
    void savePeak(int key, const MountainPeak &);
};
// Original packed model is retained; edits append native display lists and
// translate a town's verified culling group. No bitmap replaces the battlefield.
QByteArray editFieldModel(const FieldMapSource &, const FieldChanges &,
                          const QMap<int, FieldBrush> &, const QVector<CityAsset> &city = {});
QByteArray editFieldHeight(const FieldMapSource &, const FieldChanges &, int memberIndex = 1);
QByteArray blankFieldModel(const FieldMapSource &,const FieldBrush &,const QVector<int> &sites={});
QByteArray blankFieldHeight(const FieldMapSource &);
QByteArray fieldBriefing(const FieldMapSource &,const Battlefield &,const Rom &);
QVector<MountainPeak> fieldMountainPeaks(const FieldMapSource &, const FieldChanges &);
} // namespace lordly
