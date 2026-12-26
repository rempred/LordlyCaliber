#pragma once
#include "engine/graduation_oath.h"
#include "engine/project.h"
#include <QDialog>
#include <QMap>
#include <functional>

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class QUndoStack;
class QVBoxLayout;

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
    void rebuildQuestionCombo(int selectQ = 0);
    void loadQuestion(int qIndex);
    void rebuildArchetypeCombos(int selectArch = 0);
    void loadGifts(int arch);
    void rebuildGiftGroup(QGroupBox *box, QVBoxLayout *lay, const QString &titleBase,
                          const QString &slotTooltip, const QVector<quint16> &items,
                          const QString &comboPrefix, bool isBonus, int tier);
    void loadStats();
    void updateStatSpinAppearance(QSpinBox *spin, int arch, int stat, int value);
    void rebuildSquadList(const QString &selectKey = {});
    void showSelectedSquad();
    void applySquadEditorChange();
    void applyExtraSquadMetadataChange();
    void addArchetypeInteractive();
    void renameArchetypeInteractive(int arch);
    void deleteArchetypeInteractive(int arch);
    QString currentListKey() const;
    void populateEquipmentCombo(QComboBox *combo, quint16 selected) const;
    void acceptIfValid();

    Project *project_;
    GraduationOath working_;
    QByteArray baseEnemies_;
    std::function<void()> openEventRow1_;
    bool refreshing_ = false;
    QString lastValidSquadKey_;

    QTabWidget *tabs_ = nullptr;
    QLabel *errorLabel_ = nullptr;

    // Tab 1: Oath Questions
    QComboBox *questionCombo_ = nullptr;
    QPushButton *addQuestionBtn_ = nullptr;
    QPushButton *deleteQuestionBtn_ = nullptr;
    QPlainTextEdit *promptEdit_ = nullptr;
    QPlainTextEdit *replyEdit_ = nullptr;
    QPushButton *addChoiceBtn_ = nullptr;
    QTableWidget *optionsTable_ = nullptr;

    // Tab 2: Gift Equipment
    QComboBox *giftArchCombo_ = nullptr;
    QPushButton *giftAddArchBtn_ = nullptr;
    QPushButton *giftRenameArchBtn_ = nullptr;
    QPushButton *giftDeleteArchBtn_ = nullptr;
    QLabel *giftTotalSummary_ = nullptr;
    std::array<QGroupBox *, GraduationOath::rankTierCount> rankGiftBoxes_{};
    std::array<QVBoxLayout *, GraduationOath::rankTierCount> rankGiftLayouts_{};
    QGroupBox *bonusGiftBox_ = nullptr;
    QVBoxLayout *bonusGiftLayout_ = nullptr;

    // Tab 3: Starting Squads & Custom Templates
    QListWidget *squadList_ = nullptr;
    QPushButton *addExtraSquadBtn_ = nullptr;
    QPushButton *removeExtraSquadBtn_ = nullptr;
    QPushButton *newTplBtn_ = nullptr;
    QPushButton *dupTplBtn_ = nullptr;
    QPushButton *renameTplBtn_ = nullptr;
    QPushButton *deleteTplBtn_ = nullptr;
    QLabel *squadHeading_ = nullptr;
    QGroupBox *extraMetaBox_ = nullptr;
    QLineEdit *extraNameEdit_ = nullptr;
    QComboBox *extraJoinCombo_ = nullptr;
    QComboBox *extraCondArchCombo_ = nullptr;
    QLabel *extraCondRankLabel_ = nullptr;
    QComboBox *extraCondRankCombo_ = nullptr;
    QCheckBox *extraBonusCheck_ = nullptr;
    QWidget *sourceRowWidget_ = nullptr;
    QComboBox *slotSourceCombo_ = nullptr;
    QPushButton *resetSlotBtn_ = nullptr;
    QLabel *slotHintLabel_ = nullptr;
    SquadMembersEditor *membersEditor_ = nullptr;
    QLabel *squadErrorLabel_ = nullptr;

    // Tab 4: Stat Bonuses
    QPushButton *statsAddArchBtn_ = nullptr;
    QPushButton *statsRenameArchBtn_ = nullptr;
    QPushButton *statsDeleteArchBtn_ = nullptr;
    QTableWidget *statsTable_ = nullptr;
};

bool editGraduationOath(Project *project, QUndoStack *undo, QWidget *parent,
                        std::function<void()> changed = {},
                        std::function<void()> openEventRow1 = {});

} // namespace lordly
