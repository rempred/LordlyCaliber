#pragma once
#include "engine/event_simulator.h"
#include "engine/project.h"
#include <QJsonArray>
#include <QWidget>
#include <optional>

class QComboBox;
class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace lordly {

std::optional<QJsonArray> editArrivalRules(QWidget *parent, const SceneEvents &, int node,
                                           int row, QComboBox *destination);

// Priority Rule Stack for World Map Routes (Row 0 Story Arrival & Row 70 Area Investigation).
class WorldArrivalBoard final : public QWidget {
    Q_OBJECT
  public:
    explicit WorldArrivalBoard(Project *project, QWidget *parent = nullptr);
    void setLocation(int row, int location);
    void selectRule(int index);
    void clearSimulation();
    int matchedRule() const { return matchedRule_; }
    void applySimulation(const EventSimulationResult &result);

  signals:
    void ruleSelected(int index);
    void rulesChanged(int location, const QJsonArray &newRules);
    void openTargetMission(int targetRow);
    void testLocationRequested(int row, int location);

  private:
    void rebuild();
    void editRule(int ruleIndex);
    Project *project_ = nullptr;
    int row_ = 0;
    int location_ = 1;
    int selectedRule_ = -1, matchedRule_ = -1;
    QVector<QPushButton *> ranks_;
    QLabel *headerLabel_ = nullptr;
    QPushButton *addBtn_ = nullptr;
    QPushButton *testBtn_ = nullptr;
    QScrollArea *scroll_ = nullptr;
    QWidget *container_ = nullptr;
    QVBoxLayout *stackLayout_ = nullptr;
};

} // namespace lordly
