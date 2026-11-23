#pragma once
#include "engine/project.h"
#include <QJsonArray>
#include <QWidget>
#include <functional>
class QComboBox;
class QLabel;
class QPushButton;
class QUndoStack;
namespace lordly {
class AnimationSequenceEditor;
class CombatAnimationEditor : public QWidget {
    Q_OBJECT
  public:
    CombatAnimationEditor(Project *, QUndoStack *, std::function<void()> changed,
                          QWidget *parent = nullptr);
    void selectAttack(int classId, int actionId);
  private:
    void refresh(bool assigned = false);
    void preview();
    void showAssignments();
    void setEditingEnabled(bool);
    int classId() const;
    int owner() const;
    int flags() const;
    int assignedPose(int mode) const;
    Project *project_;
    bool refreshing_ = false;
    QComboBox *ending_;
    QComboBox *classes_, *actions_, *side_, *mode_, *variant_, *animations_;
    QLabel *assignment_, *formation_, *notice_;
    QJsonArray assignments_;
    int mapClass_ = -1, mapFlags_ = -1;
    QPushButton *assign_, *replace_;
    AnimationSequenceEditor *sequence_ = nullptr;
};
} // namespace lordly
