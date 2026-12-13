#pragma once
#include "app/event_selection_controller.h"
#include "engine/event_simulator.h"
#include "engine/project.h"
#include <QMap>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;
class QVBoxLayout;

namespace lordly {

enum class SimulationScope { SingleRule, WholeTriggerGroup };
struct EventSimulationRequest {
    const int row, trigger;
    const SimulationScope scope;
    const QString authoredId;
    const int entryOffset, worldLocation;
    const EventSimulationState inputs;
};

// Interactive "Test / Simulate" drawer for live dry-run testing of event rules.
class EventSimulatorPanel final : public QWidget {
    Q_OBJECT
  public:
    explicit EventSimulatorPanel(Project *project, QWidget *parent = nullptr);
    void setContext(const EventSelection &, const EventRuleSummary &);
    void setScope(SimulationScope);
    void invalidate(bool revision = false);
    EventSimulationRequest request() const;
    void runSimulation();

  signals:
    void invalidated();
    void simulationCompleted(const EventSimulationResult &result);
    void openSceneRequested(int selector, int requestOffset);

  private:
    void rebuildFlagToggles();
    EventSimulationState collectState() const;

    Project *project_ = nullptr;
    EventSelection context_;
    EventRuleSummary rule_;
    QLabel *banner_ = nullptr;
    bool hasResult_ = false;
    QComboBox *modeCombo_ = nullptr;
    QSpinBox *targetSpin_ = nullptr;
    QLabel *targetLabel_ = nullptr;
    QSlider *chaosSlider_ = nullptr;
    QLabel *chaosValLabel_ = nullptr;
    QSpinBox *gothSpin_ = nullptr;
    QComboBox *answerCombo_ = nullptr;
    QSpinBox *addFlagSpin_ = nullptr;
    QWidget *flagsBox_ = nullptr;
    QVBoxLayout *flagsLayout_ = nullptr;
    QMap<int, QCheckBox *> flagChecks_;
    QLabel *statusLabel_ = nullptr;
    QListWidget *resultsList_ = nullptr;
};

} // namespace lordly
