#pragma once
#include "engine/project.h"
#include <QJsonArray>
#include <QWidget>
#include <array>
#include <functional>
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QUndoStack;
namespace lordly {
class AnimationSequenceEditor;
class CombatAnimationEditor : public QWidget {
    Q_OBJECT
  public:
    CombatAnimationEditor(Project *, QUndoStack *, std::function<void()> changed,
                          QWidget *parent = nullptr);
    void selectAttack(int classId, int actionId);
    QComboBox *classPicker() const { return classes_; }
    void selectClassVariant(int id, int flags);
  private:
    void refresh(bool assigned = false);
    void populateMoveList();
    void syncStagePills();
    void refreshBodySettings();
    void preview();
    void showAssignments();
    void setEditingEnabled(bool);
    int classId() const;
    int owner() const;
    int flags() const;
    int assignedPose(int mode) const;
    Project *project_;
    QUndoStack *undo_ = nullptr;
    std::function<void()> changed_;
    bool refreshing_ = false;
    QComboBox *ending_ = nullptr;
    QLabel *endingFixedLabel_ = nullptr;
    QComboBox *classes_ = nullptr, *actions_ = nullptr, *side_ = nullptr, *mode_ = nullptr,
              *variant_ = nullptr, *animations_ = nullptr, *previewWeapon_ = nullptr;
    QLineEdit *moveFilter_ = nullptr;
    QCheckBox *showAllActions_ = nullptr, *showRawSlots_ = nullptr;
    QListWidget *moveList_ = nullptr;
    QSet<int> emptyMotionActions_;
    std::array<QPushButton *, 2> sidePills_{}, variantPills_{}, modePills_{};
    QWidget *modePillHost_ = nullptr;
    std::array<QSpinBox *, 2> bodySpeeds_{};
    QComboBox *bodyEquipmentArt_ = nullptr, *bodyCopySource_ = nullptr;
    QLabel *activeMoveTitle_ = nullptr, *activeMoveSource_ = nullptr;
    QLabel *assignment_ = nullptr, *formation_ = nullptr, *notice_ = nullptr;
    QLabel *frameCardHint_ = nullptr;
    QSpinBox *inspectorTicks_ = nullptr;
    QPushButton *framePaintBtn_ = nullptr, *frameReplaceBtn_ = nullptr, *frameAddBtn_ = nullptr,
                *frameDupBtn_ = nullptr, *frameDelBtn_ = nullptr, *frameLayersBtn_ = nullptr;
    QJsonArray assignments_;
    int mapClass_ = -1, mapFlags_ = -1;
    QPushButton *assign_ = nullptr, *replace_ = nullptr;
    AnimationSequenceEditor *sequence_ = nullptr;
};
} // namespace lordly
