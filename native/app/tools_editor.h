#pragma once
#include "engine/project.h"
#include <QUndoStack>
#include <QWidget>
#include <functional>
#include <memory>
class QSpinBox;
class QLabel;
class QPushButton;
class QCheckBox;
class QComboBox;
namespace lordly {
class BugfixEditor;
class GameRulesEditor;
class TrainingEditor;
class MovementTypesEditor;
class NamesTextEditor;
class SoundOutput;
class LibmusAudioSession;
class ToolsEditor : public QWidget {
    Q_OBJECT
  public:
    ToolsEditor(Project *, QUndoStack *, std::function<void()> changed, QWidget *parent = nullptr,
                bool standalone = true);
    ~ToolsEditor() override;

    QWidget *ruleField(const QString &key) const;
    TrainingEditor *training() const { return training_; }
    MovementTypesEditor *movementTypes() const { return movement_; }
    NamesTextEditor *names() const { return names_; }
    BugfixEditor *bugfixes() const { return bugfixes_; }
    QWidget *agentsPage() const { return agents_; }

  protected:
    void hideEvent(QHideEvent *) override;

  private:
    MovementTypesEditor *movement_ = nullptr;
    NamesTextEditor *names_ = nullptr;
    BugfixEditor *bugfixes_ = nullptr;
    QWidget *agents_ = nullptr;
    QList<GameRulesEditor *> rules_;
    TrainingEditor *training_ = nullptr;
    void refresh();
    void setPercent(int);
    void setChaos(bool);
    void setDisplay(ToolLabel, bool);
    void setHighAttack(bool);
    void setHardwareTarget(HardwareTarget);
    void setFatigueTierHud(bool);
    void setBattleBgm(const BattleBgmSettings &);
    void toggleBattleBgmAudition(int slot);
    void stopBattleBgmAudition();
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    QSpinBox *percent_;
    QLabel *weights_, *notice_;
    QPushButton *restore_, *retail_;
    QCheckBox *chaos_;
    QPushButton *chaosRestore_;
    QLabel *chaosNotice_;
    QCheckBox *displayBoxes_[2];
    QPushButton *displayRestores_[2];
    QLabel *displayNotices_[2];
    QCheckBox *highAttack_;
    QPushButton *highAttackRestore_;
    QLabel *highAttackNotice_;
    QComboBox *hardwareTarget_ = nullptr;
    QLabel *hardwareTargetStatus_ = nullptr;
    QPushButton *hardwareTargetSwitch8mb_ = nullptr;
    QCheckBox *fatigueTierHud_ = nullptr;
    QPushButton *fatigueTierRestore_ = nullptr;
    QLabel *fatigueTierNotice_ = nullptr;
    QComboBox *battleBgmBoxes_[6]{};
    QPushButton *battleBgmPlay_[6]{};
    QPushButton *battleBgmRestore_ = nullptr;
    QPushButton *battleBgmRetail_ = nullptr;
    QLabel *battleBgmNotice_ = nullptr;
    QLabel *battleBgmBugfixNote_ = nullptr;
    std::unique_ptr<SoundOutput> bgmOutput_;
    std::shared_ptr<LibmusAudioSession> bgmSession_;
    int playingBattleSlot_ = -1;
};
} // namespace lordly
