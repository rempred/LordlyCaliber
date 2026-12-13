#pragma once
#include "engine/project.h"
#include <QWidget>
#include <functional>
class QUndoStack;
class QFormLayout;
class QComboBox;
class QLabel;
class QPushButton;
namespace lordly {
class PendingEdits;
void pushSceneProgramChange(Project *, QUndoStack *, const QString &label, const ScenePrograms &,
                            const QString &merge = {});
class SceneCommandEditor : public QWidget {
    Q_OBJECT
  public:
    SceneCommandEditor(Project *, QUndoStack *, std::function<void()> changed,
                       QWidget *parent = nullptr);
    bool editing() const { return editing_; }
    void selectCommand(SceneId key, int command);
  signals:
    void programChanged();

  private:
    void refresh();
    void publish(const QString &label, const ScenePrograms &, bool merge = false);
    void validity(bool valid);
    PendingEdits *status_;
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    SceneId key_;
    int command_ = -1;
    bool editing_ = false;
    QFormLayout *fields_;
    QComboBox *kind_;
    QLabel *notice_, *description_;
    QPushButton *insert_, *remove_, *restore_, *discard_;
};
} // namespace lordly
