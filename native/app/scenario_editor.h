#pragma once
#include "engine/project.h"
#include <QWidget>
#include <functional>
#include <memory>
class QUndoStack;
class QTimeEdit;
class QListWidget;
class QLineEdit;
class QSpinBox;
class QComboBox;
class QCheckBox;
class QLabel;
class QTableWidget;
class QPushButton;
class QStackedWidget;
class QTabBar;
namespace lordly {
class ScenarioSquadPanel;
class ScenarioMapEditor;
class ScenarioEventEditor;
class ScenarioWorldEditor;
class ShopEditor;
class EncounterEditor;
class PortalSpawnerEditor;
class SoundOutput;
class LibmusAudioSession;
class ScenarioEditor : public QWidget {
  public:
    ScenarioEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                   QWidget *parent = nullptr);
    ~ScenarioEditor() override;
    std::function<void(int)> testScenario;
    std::function<void(int)> scenarioChanged;
    std::function<void(int)> openStoryline;
    std::function<void(int, int)> openTownEventAuthoring;
    void selectScenario(int key);
    void openLocation(const EditLocation &location);
    ScenarioEventEditor *eventEditor() const { return events_; }
    void selectTownEvent(int key, int localSiteRow);
    int selectedScenario() const { return key(); }
    ShopEditor *takeShops();
    EncounterEditor *takeEncounters();
    void detachGlobalClockRule();

  protected:
    void hideEvent(QHideEvent *) override;

  private:
    void stopBgmAudition();
    void toggleBgmAudition();
    void removePageWidget(QWidget *page);
    void refresh();
    void filter();
    void showScenario();
    void showSquad();
    void refreshWorldBrowser();
    void filterWorldBrowser();
    void commit(const Scenarios &next, const QString &label);
    void change(const QString &label, const std::function<void(Scenarios &)> &edit);
    int key() const;
    ScenarioSquadPanel *squadPanel_;
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    QLineEdit *search_, *worldSearch_ = nullptr;
    QComboBox *worldFilter_ = nullptr;
    QTableWidget *worldObjects_ = nullptr;
    ScenarioWorldEditor *worldBrowser_ = nullptr;
    QListWidget *scenarios_, *squads_;
    QWidget *details_, *squadDetails_;
    QStackedWidget *pages_ = nullptr;
    QTabBar *navigation_ = nullptr;
    QWidget *clockRule_ = nullptr;
    QTimeEdit *missionTime_;
    QComboBox *missionRewards_[2]{};
    QComboBox *bgmTrack_ = nullptr;
    QPushButton *bgmPlay_ = nullptr;
    QPushButton *bgmRestore_ = nullptr;
    std::unique_ptr<SoundOutput> bgmOutput_;
    std::shared_ptr<LibmusAudioSession> bgmSession_;
    bool bgmPlaying_ = false;
    QSpinBox *base_, *settingsBase_ = nullptr;
    QLabel *notice_, *scenarioBanner_ = nullptr;
    QPushButton *remove_;
    ScenarioMapEditor *map_ = nullptr;
    ScenarioEventEditor *events_ = nullptr;
    ShopEditor *shops_ = nullptr;
    EncounterEditor *encounters_ = nullptr;
    PortalSpawnerEditor *portalSpawner_ = nullptr;
    QWidget *squadPage_ = nullptr;
    QWidget *settingsScroll_ = nullptr;
    int editingKey_ = -1, editingRow_ = -1, prePortalPage_ = 0;
    bool loading_ = true, syncingSelection_ = false, shopsDetached_ = false;
};
} // namespace lordly
