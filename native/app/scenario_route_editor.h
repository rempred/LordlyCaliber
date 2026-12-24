#pragma once
#include "engine/project.h"
#include "engine/scenario_map.h"
#include <QCache>
#include <QWidget>
#include <functional>
class QComboBox;
class QGroupBox;
class QLabel;
class QPushButton;
class QTextBrowser;
class QCheckBox;
namespace lordly {
class SquadOrderEditor;
class SquadRouteSteps;
class OrdersRouteMapCanvas;
class ScenarioRouteEditor : public QWidget {
  public:
    ScenarioRouteEditor(Project *project,
                        std::function<void(const Scenarios &, const QString &)> commit,
                        QWidget *parent = nullptr, bool embeddedOnMap = false);
    void refresh(int key);
    void selectNode(int row);
    void selectSquad(int row);
    void selectDraft(const QString &kind, int row);
    int selectedSquadRow() const;
    SquadOrderEditor *orderEditor() const { return orders_; }
    SquadRouteSteps *stepsEditor() const { return routeSteps_; }
    std::function<void(int)> squadSelected;
    std::function<void(int)> openSquadOnMap;
    std::function<void()> routePreviewChanged;

  protected:
    void showEvent(QShowEvent *event) override;

  private:
    void showSquadRoute();
    void showCommand();
    void showBehaviorFields();
    void changeBehaviorFields();
    void showLegionCard();
    void showStartControls();
    void applyStartOrder(bool forFollowerFallback);
    void updateMiniMap();
    void change(const QString &label, const std::function<void(Scenarios &)> &edit);
    void populateOrderCombo(QComboBox *combo, const Scenario &s) const;

    Project *project_;
    std::function<void(const Scenarios &, const QString &)> commit_;
    QMap<int, ScenarioMap> maps_;
    QCache<QString, QImage> terrainCache_{64 * 1024};
    OrdersRouteMapCanvas *miniMap_ = nullptr;
    QLabel *miniMapStatus_ = nullptr;

    QComboBox *routeSquad_ = nullptr;
    QComboBox *strategy_ = nullptr, *facing_ = nullptr;

    // Legion card
    QGroupBox *legionCard_ = nullptr;
    QLabel *legionStatus_ = nullptr;
    QWidget *legionPatternRow_ = nullptr;
    QComboBox *legionPattern_ = nullptr;
    QPushButton *legionCreateNext_ = nullptr;
    QPushButton *legionAddNext_ = nullptr;
    QPushButton *legionJoinPrev_ = nullptr;
    QPushButton *legionLeave_ = nullptr;
    QPushButton *legionSelectLeader_ = nullptr;
    QLabel *legionBehaviorNote_ = nullptr;

    // Route Assignment bar (leader / active route)
    QWidget *startBar_ = nullptr;
    QComboBox *routeStart_ = nullptr;
    QCheckBox *routeDormant_ = nullptr;

    // Follower Post-Disband Fallback order card
    QGroupBox *followerFallbackBox_ = nullptr;
    QComboBox *fallbackStart_ = nullptr;
    QCheckBox *fallbackDormant_ = nullptr;
    QPushButton *fallbackInspectBtn_ = nullptr;

    QTextBrowser *routeSummary_ = nullptr;
    SquadRouteSteps *routeSteps_ = nullptr;
    QCheckBox *replaceOrders_ = nullptr;
    SquadOrderEditor *orders_ = nullptr;
    QPushButton *createRoute_ = nullptr;
    QLabel *notice_ = nullptr;

    int key_ = -1;
    bool embeddedOnMap_ = false;
    bool loading_ = true;
    bool miniMapDirty_ = false;
};
} // namespace lordly
