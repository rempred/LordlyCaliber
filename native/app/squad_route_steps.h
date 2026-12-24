#pragma once
#include "engine/project.h"
#include "engine/squad_route.h"
#include <QWidget>
#include <functional>
#include <optional>
class QComboBox;
class QSpinBox;
class QListWidget;
class QLabel;
class QPushButton;
class QCheckBox;
namespace lordly {
class SquadTriggerEditor;
class SquadRouteSteps : public QWidget {
  public:
    SquadRouteSteps(Project *, std::function<void(const Scenarios &, const QString &)>,
                    QWidget *parent = nullptr);
    void refresh(int key, int squad);
    void selectNode(int row);
    void setShowAllNodes(bool all);
    bool showAllNodes() const { return showAll_; }
    void setDestination(QPoint);
    void cancelPick();
    bool isPicking() const;
    bool isPickingArea() const { return areaSlot_ >= 0; }
    QString pickPrompt() const;
    QVector<QPair<QString, QRectF>> triggerAreas() const;
    const SquadRoute &route() const { return route_; }
    int selectedNode() const;
    std::function<void(bool)> picking;
    std::function<void()> stateChanged;
    std::function<void(int)> selectLeader;

  protected:
    void hideEvent(QHideEvent *) override;

  private:
    void showStep();
    void edit(const QString &, const std::function<void(QByteArray &)> &);
    void change(const QString &, const std::function<void(Scenarios &)> &);
    void transition();
    void addStep();
    void insertStepBefore();
    void moveStep(int delta);
    void removeStep();
    void addStandaloneNode();
    void forkRoute();
    void openTriggerManager();
    void addConditionTerm();
    void removeConditionTerm();
    bool canSwapLinear(int firstRow, int secondRow) const;
    QByteArray defaultTrigger(int kind) const;
    void writeTrigger(int slot, const QByteArray &, bool create = false);
    QString destination(int x, int z) const;
    QString nextName(int id) const;
    QString continueName(const QByteArray &) const;
    int firstUsableConditionId(const Eset &e) const;
    void populateNodeTargetCombo(QComboBox *w, const Eset &e, bool isBranchDefault = false) const;

    Project *project_;
    std::function<void(const Scenarios &, const QString &)> commit_;
    SquadRoute route_;
    QMap<int, QString> siteNames_, squadNames_;
    int key_ = -1, squad_ = -1;
    bool loading_ = false;
    bool showAll_ = false;
    QMap<QPair<int, int>, int> selections_;

    QPushButton *scopeMine_ = nullptr, *scopeAll_ = nullptr, *manageTriggers_ = nullptr;
    QListWidget *steps_ = nullptr;
    QWidget *details_ = nullptr, *place_ = nullptr, *conditions_ = nullptr, *branch_ = nullptr;
    QWidget *kind14Box_ = nullptr;
    QLabel *kind20Note_ = nullptr;
    QComboBox *kind14Targets_[4] = {nullptr, nullptr, nullptr, nullptr};

    // 3 sequential waypoint stops (bytes 4..5, 6..7, 8..9)
    QWidget *stopRows_[3] = {nullptr, nullptr, nullptr};
    QComboBox *stopDest_[3] = {nullptr, nullptr, nullptr};
    QWidget *stopCoordRows_[3] = {nullptr, nullptr, nullptr};
    QSpinBox *stopX_[3] = {nullptr, nullptr, nullptr};
    QSpinBox *stopZ_[3] = {nullptr, nullptr, nullptr};
    QPushButton *stopPick_[3] = {nullptr, nullptr, nullptr};
    QPushButton *stopClear_[3] = {nullptr, nullptr, nullptr};
    QPushButton *addStopBtn_ = nullptr;
    int pickStop_ = -1;

    QComboBox *action_ = nullptr, *when_ = nullptr, *next_ = nullptr, *fork_ = nullptr;
    SquadTriggerEditor *triggers_[4] = {nullptr, nullptr, nullptr, nullptr};
    QWidget *triggerGroups_[4] = {nullptr, nullptr, nullptr, nullptr};
    QComboBox *chainOps_[3] = {nullptr, nullptr, nullptr};
    QWidget *chainOpRows_[3] = {nullptr, nullptr, nullptr};
    QWidget *chainControls_ = nullptr;
    QPushButton *addTermBtn_ = nullptr, *removeTermBtn_ = nullptr;
    int areaSlot_ = -1;
    std::optional<QPoint> areaCorner_;

    QLabel *notice_ = nullptr, *scope_ = nullptr, *heading_ = nullptr, *actionHelp_ = nullptr;
    QPushButton *add_ = nullptr, *insertBefore_ = nullptr, *moveUp_ = nullptr, *moveDown_ = nullptr,
                *remove_ = nullptr, *addStandalone_ = nullptr, *forkRoute_ = nullptr,
                *leader_ = nullptr;
    QCheckBox *shared_ = nullptr;
};
} // namespace lordly
