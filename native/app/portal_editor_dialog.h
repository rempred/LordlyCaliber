#pragma once
#include "engine/portal_spawner.h"
#include "engine/project.h"
#include <QDialog>
#include <array>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTabWidget;

namespace lordly {

class SquadMembersEditor;

class PortalEditorDialog final : public QDialog {
  public:
    PortalEditorDialog(Project *project, int scenarioKey, const ScenarioPortal &portal,
                       bool editableMap, bool sharedMap, QWidget *parent = nullptr);
    const ScenarioPortal &portal() const { return draft_; }

  private:
    void populateFlags(QComboBox *box, int selectedValue);
    void populateStopParams();
    void updateConditionVisibility();
    void updateRouteVisibility();
    void refreshWaveSelector();
    void loadWaveToUi(int waveIndex);
    void saveUiToCurrentWave();
    void saveGeneralToDraft();
    void acceptEdits();

    Project *project_;
    int scenarioKey_ = -1;
    bool editableMap_ = false;
    bool loading_ = false;
    int currentWave_ = 0;
    ScenarioPortal draft_;

    QTabWidget *tabs_ = nullptr;
    QLineEdit *name_ = nullptr;
    QSpinBox *mapX_ = nullptr;
    QSpinBox *mapZ_ = nullptr;
    QSpinBox *facing_ = nullptr;
    std::array<QPushButton *, 24> hourButtons_{};
    QSpinBox *maxActive_ = nullptr;
    QSpinBox *maxTotal_ = nullptr;
    QCheckBox *place3d_ = nullptr;
    QCheckBox *warpEffect_ = nullptr;

    QComboBox *startCond_ = nullptr;
    QComboBox *startParam_ = nullptr;
    QComboBox *stopCond_ = nullptr;
    QComboBox *stopParam_ = nullptr;

    QComboBox *routeMode_ = nullptr;
    QComboBox *targetSite_ = nullptr;
    QSpinBox *targetX_ = nullptr;
    QSpinBox *targetZ_ = nullptr;
    QSpinBox *routeEsetNode_ = nullptr;
    QComboBox *moveMode_ = nullptr;
    QComboBox *idleMode_ = nullptr;

    QComboBox *waveSelector_ = nullptr;
    QPushButton *addWave_ = nullptr;
    QPushButton *removeWave_ = nullptr;
    SquadMembersEditor *members_ = nullptr;
    QComboBox *waveDrop_ = nullptr;
    QComboBox *waveStrategy_ = nullptr;
    QSpinBox *waveAlignment_ = nullptr;
    QSpinBox *waveSupply_ = nullptr;
    QSpinBox *waveEsetNode_ = nullptr;
    QLabel *waveEsetLabel_ = nullptr;

    QLabel *notice_ = nullptr;
};

} // namespace lordly
