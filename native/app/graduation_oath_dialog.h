#pragma once
#include "engine/graduation_oath.h"
#include "engine/project.h"
#include <QDialog>
#include <QMap>
#include <functional>

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class QUndoStack;

namespace lordly {
class SquadMembersEditor;

class GraduationOathDialog : public QDialog {
    Q_OBJECT
  public:
    GraduationOathDialog(Project *project, QWidget *parent = nullptr,
                         std::function<void()> openEventRow1 = {});
    const GraduationOath &result() const { return working_; }

  private:
    void loadAllTabs();
    void loadQuestion(int qIndex);
    void loadGifts(int arch);
    void loadStats();
    void rebuildSquadList(const QString &selectKey = {});
    void showSelectedSquad();
    void applySquadEditorChange();
    QString currentListKey() const;
    QByteArray currentBaseEnemies() const;
    void populateEquipmentCombo(QComboBox *combo, quint16 selected) const;
    void acceptIfValid();

    Project *project_;
    GraduationOath working_;
    QByteArray baseEnemies_;
    std::function<void()> openEventRow1_;
    bool refreshing_ = false;

    QTabWidget *tabs_ = nullptr;
    QLabel *errorLabel_ = nullptr;

    // Tab 1: Oath Questions
    QComboBox *questionCombo_ = nullptr;
    QTableWidget *optionsTable_ = nullptr;

    // Tab 2: Gift Equipment
    QComboBox *giftArchCombo_ = nullptr;
    std::array<std::array<QComboBox *, GraduationOath::giftSlotsPerTier>, GraduationOath::rankTierCount>
        rankGiftCombos_{};
    std::array<QComboBox *, GraduationOath::bonusSlotsPerArchetype> bonusGiftCombos_{};

    // Tab 3: Starting Squads & Custom Templates
    QListWidget *squadList_ = nullptr;
    QPushButton *newTplBtn_ = nullptr;
    QPushButton *dupTplBtn_ = nullptr;
    QPushButton *renameTplBtn_ = nullptr;
    QPushButton *deleteTplBtn_ = nullptr;
    QLabel *squadHeading_ = nullptr;
    QComboBox *slotSourceCombo_ = nullptr;
    QPushButton *resetSlotBtn_ = nullptr;
    QLabel *slotHintLabel_ = nullptr;
    SquadMembersEditor *membersEditor_ = nullptr;
    QLabel *squadErrorLabel_ = nullptr;

    // Tab 4: Stat Bonuses
    QTableWidget *statsTable_ = nullptr;
};

bool editGraduationOath(Project *project, QUndoStack *undo, QWidget *parent,
                        std::function<void()> changed = {},
                        std::function<void()> openEventRow1 = {});

} // namespace lordly
