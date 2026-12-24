#pragma once
#include "engine/project.h"
#include "engine/scenario_map.h"
#include <QCache>
#include <QWidget>
#include <functional>
class QLabel;
class QComboBox;
class QCheckBox;
class QListWidget;
class QSpinBox;
class QDoubleSpinBox;
class QPushButton;
class QUndoStack;
class QLineEdit;
class QTabWidget;
class QHideEvent;
class QVBoxLayout;
namespace lordly {
enum class MapObject { Squad, Waypoint, Site, Treasure, City, Peak, Portal };
class MapCanvas;
class ScenarioWorldEditor;
class ScenarioRouteEditor;
class SquadOrderEditor;
class ScenarioSquadPanel;
class ScenarioMapEditor : public QWidget {
  public:
    ScenarioMapEditor(Project *project, QUndoStack *undo,
                      std::function<void(const Scenarios &, const QString &)> commit,
                      std::function<void(MapObject, int)> editFields, QWidget *parent = nullptr);
    void refresh(int key);
    void selectSquad(int row);
    void openSquadOrders(int row);
    void openRouteDraft(const QString &key, int row);
    void openWaypoint(int row);
    void selectObject(MapObject kind, int row);
    ScenarioRouteEditor *routeEditor() const { return routes_; }
    SquadOrderEditor *orderEditor() const;
    ScenarioWorldEditor *worldEditor() const { return world_; }
    std::function<void(int)> squadSelected;
    std::function<void(MapObject, int)> worldObjectSelected;
    std::function<void(int, int)> editShop;

  private:
    void buildToolbars(QVBoxLayout *layout);
    QWidget *buildLeftPalette();
    void updatePaletteIcons();
    void selectMode(int toolIndex, int subIndex = 0);
    void buildSquadInspector(QVBoxLayout *fields);
    void buildSceneryInspectors(QVBoxLayout *fields);
    void buildPortalInspector(QVBoxLayout *fields);
    void connectPlacementActions();
    void openPortalDialog(int portalIndex);
    void movePortal(int portalIndex, QPoint bytes);
    void removeSelectedPortal();
    void restoreScenarioPortals();
    bool syncPortal3dPiece(MapEdits &nextMap, std::optional<QPointF> oldWorld,
                           std::optional<QPointF> newWorld) const;
    void hideEvent(QHideEvent *event) override;
    void select(int row);
    void filterObjects();
    void move(int row, QPoint bytes);
    Project *project_;
    QUndoStack *undo_;
    std::function<void(const Scenarios &, const QString &)> commit_;
    std::function<void(MapObject, int)> editFields_;
    QMap<int, ScenarioMap> maps_;
    QCache<QString, QImage> battlefieldImages_{128 * 1024};
    QMap<QString, QStringList> battlefieldNotices_;
    MapCanvas *canvas_;
    QListWidget *objects_;
    QLabel *notice_, *reference_, *referenceName_, *selection_, *summary_;
    QLabel *routePreview_;
    void updateRoutePreview(int squad);
    QWidget *coordinates_;
    ScenarioWorldEditor *world_;
    ScenarioRouteEditor *routes_ = nullptr;
    QPushButton *addSquad_ = nullptr;
    QPushButton *addTreasure_ = nullptr;
    QPushButton *addSite_ = nullptr;
    QPushButton *addPortal_ = nullptr;
    QPushButton *removeSite_ = nullptr;
    QPushButton *modeSelect_ = nullptr;
    QPushButton *modePaint_ = nullptr;
    QPushButton *modeRoad_ = nullptr;
    QPushButton *modeErase_ = nullptr;
    QPushButton *modeCity_ = nullptr;
    QPushButton *modePeaks_ = nullptr;
    QWidget *terrainSubToggle_ = nullptr;
    QPushButton *terrainSubPaint_ = nullptr;
    QPushButton *restoreMap_ = nullptr;
    QWidget *toolOptionsBar_ = nullptr;
    QLabel *paintTypeLabel_ = nullptr;
    QLabel *toolHint_ = nullptr;
    QImage portalIcon_;
    bool paletteIconsLoaded_ = false;
    QWidget *portalInspector_ = nullptr;
    QPushButton *editPortal_ = nullptr;
    QPushButton *removePortal_ = nullptr;
    QPushButton *restorePortals_ = nullptr;
    ScenarioSquadPanel *squadPanel_;
    QTabWidget *squadTabs_;
    QLineEdit *objectSearch_;
    QComboBox *objectType_, *startPoint_;
    QLabel *positionLabel_;
    QSpinBox *x_, *z_;
    QPushButton *fields_;
    QCheckBox *terrain_;
    QWidget *paintTools_;
    void changeBoundary(QRectF);
    QComboBox *tool_, *terrainAction_, *sceneryAction_, *paintType_;
    int activeTool() const;
    void updateTool();
    QDoubleSpinBox *brushSize_;
    QLabel *brushLabel_;
    QWidget *cityTools_, *cityInspector_;
    QWidget *peakInspector_;
    QDoubleSpinBox *peakHeight_;
    QPushButton *restorePeak_;
    void editPeak(int row, double height);
    void movePeak(int row, QPointF position);
    void commitPeakEdit(const MapEdits &, const QString &,
                        std::optional<MountainPeak> selected = {});
    QWidget *peakTools_;
    QPushButton *addPeak_, *restorePeaks_;
    QComboBox *cityType_;
    QSpinBox *cityAngle_, *placedCityAngle_;
    void updateCityTool();
    void editCity(int row, QPointF position, int rotation);
    QLabel *mapScope_;
    void paint(const QVector<QPointF> &stroke);
    int key_ = -1;
    bool loading_ = false;
    bool syncingSquad_ = false;
    bool mapEditable_ = false;
};
} // namespace lordly
