#pragma once
#include "engine/project.h"
#include <QUndoStack>
#include <QWidget>
#include <functional>
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTableWidget;
class QTabWidget;
namespace lordly {
class CustomSquadEditor;
class PersuasionEditor;
class EncounterEditor : public QWidget {
  public:
    EncounterEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                    QWidget *parent = nullptr);
    void setScenario(int key);
    void clearScenario();
    void showAllEncounters();
    QWidget *selectReward(int id);
    QWidget *selectPool(int pool, int key = -1);
    QWidget *selectMap(int key);
    CustomSquadEditor *customSquads() const { return custom_; }

  private:
    void refresh();
    void filter();
    void chooseCreatures();
    void assignSquad();
    void editSquad();
    void copyEncounters();
    void showTerrain();
    int selectedKey() const;
    int selectedSlot() const;
    void changeTerrain(int terrain);
    void changeTerrainPool(int terrain, int pool);
    void showGlobalRatio();
    void refreshPoolRows();
    void refreshMapRateBar();
    void editTerrainRules(int slot);
    void editScenarioRate(int key);
    QString poolContents(int slot) const;
    QStringList squadSummaries(int slot) const;
    void applyGlobalRate(bool restore);
    QWidget *createRewardsPage();
    void refreshRewardClasses();
    void showReward();
    void showRewardOdds();
    void applyReward(bool restore);
    void filterRewards();
    QWidget *createScenarioPage();
    void refreshScenarios();
    void filterScenarios();
    void showScenario();
    void showScenarioOdds();
    void applyScenario(bool restore);
    void commit(const Encounters &next, const QString &label);
    int selected() const;
    void applyScope();

    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    QTabWidget *tabs_ = nullptr;
    CustomSquadEditor *custom_ = nullptr;
    PersuasionEditor *persuasion_ = nullptr;

    // Tab 0: Map Encounters
    QListWidget *pools_ = nullptr;
    QLineEdit *search_ = nullptr;
    QLabel *heading_ = nullptr, *notice_ = nullptr, *terrainContext_ = nullptr,
           *terrainNotice_ = nullptr;
    QComboBox *mapKey_ = nullptr;
    QLabel *viewScopeNotice_ = nullptr;
    QWidget *mapDetails_ = nullptr;
    int scenario_ = -1;
    QLabel *selection_ = nullptr, *scope_ = nullptr;
    QLabel *bugfixNote_ = nullptr;
    QLabel *mapRateSummary_ = nullptr;
    QPushButton *mapRateEdit_ = nullptr;
    QTableWidget *pairTable_ = nullptr;

    // Tab 2: Rates & Terrains
    QWidget *ratesPage_ = nullptr;
    QStackedWidget *ratesSubStack_ = nullptr;
    QButtonGroup *ratesSubButtons_ = nullptr;
    QTableWidget *terrainTable_ = nullptr, *estimates_ = nullptr;
    QListWidget *poolTiles_ = nullptr;
    QVector<QSpinBox *> rates_;
    QVector<QComboBox *> terrainPoolCombos_;
    QSpinBox *deployed_ = nullptr;
    QDoubleSpinBox *checks_ = nullptr;
    QCheckBox *decoyCap_ = nullptr;
    QWidget *exactRatioBox_ = nullptr;
    QDoubleSpinBox *divisor_ = nullptr, *normalPass_ = nullptr, *alternatePass_ = nullptr;
    QCheckBox *linkedRates_ = nullptr;
    QLabel *areaChance_ = nullptr, *missionChance_ = nullptr;
    QLabel *globalRatio_ = nullptr, *globalNotice_ = nullptr;

    // Per-Scenario Rate Overrides (inside Tab 2)
    QListWidget *scenarios_ = nullptr;
    QLineEdit *scenarioSearch_ = nullptr;
    QCheckBox *scenarioShowUnused_ = nullptr;
    QWidget *scenarioDetails_ = nullptr;
    QLabel *scenarioNoEncWarning_ = nullptr;
    QVector<QComboBox *> scenarioModes_;
    QVector<QDoubleSpinBox *> scenarioDivisors_, scenarioPasses_;
    QVector<QLabel *> scenarioOdds_;
    QLabel *scenarioNotice_ = nullptr;

    // Tab 3: Persuasion & Rewards
    QWidget *persuasionRewardsPage_ = nullptr;
    QStackedWidget *persuasionSubStack_ = nullptr;
    QButtonGroup *persuasionSubButtons_ = nullptr;
    QListWidget *rewardClasses_ = nullptr;
    QLineEdit *rewardSearch_ = nullptr;
    QCheckBox *rewardUsedOnly_ = nullptr;
    QLabel *rewardSecondaryWarning_ = nullptr;
    QPushButton *rewardJumpSecondary_ = nullptr;
    int rewardSecondaryTarget_ = -1;
    QComboBox *rewardCopyFrom_ = nullptr;
    QVector<QComboBox *> rewardItems_;
    QVector<QPair<int, QString>> rewardChoices_;
    QVector<QSpinBox *> rewardWeights_;
    QVector<QLabel *> rewardOdds_;
    QLabel *rewardNotice_ = nullptr;
    QWidget *rewardDetails_ = nullptr;
};
} // namespace lordly
