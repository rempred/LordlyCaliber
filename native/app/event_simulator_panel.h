#pragma once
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

// Interactive "Test / Simulate" drawer for live dry-run testing of event rules.
class EventSimulatorPanel final : public QWidget {
    Q_OBJECT
  public:
    explicit EventSimulatorPanel(Project *project, QWidget *parent = nullptr);
    void setContext(int row, int group, int singleEntry = -1, int worldLocation = -1);
    void runSimulation();

  signals:
    void simulationCompleted(const EventSimulationResult &result);
    void openSceneRequested(int selector, int requestOffset);

  private:
    void rebuildFlagToggles();
    EventSimulationState collectState() const;

    Project *project_ = nullptr;
    int row_ = -1;
    int group_ = 0;
    int singleEntry_ = -1;
    int worldLocation_ = -1;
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
