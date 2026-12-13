#pragma once
#include "engine/scene_actions.h"
#include "engine/scene_programs.h"
#include <QWidget>
#include <functional>
class QFormLayout;
class QUndoStack;
namespace lordly {
class Project;
class SceneActionEditService;
struct EditStatusEntry;

class SceneActionInspector : public QWidget {
    Q_OBJECT
  public:
    SceneActionInspector(Project *, QUndoStack *, SceneActionEditService &,
                         std::function<void()> changed, QWidget *parent = nullptr);
    void clear();
    void inspect(SceneId, const SceneAction &, bool simple, int eventRow,
                 const QVector<SceneCastMember> &cast);
    void refreshClassChoices();
    void expandDialogue() {
        dialogueAdvancedExpanded_ = true;
    }
    bool editing() const {
        return editing_;
    }
  signals:
    void poseRequested();
    void dialogueRequested(bool choice);
    void refreshRequested(int command);
    void redisplayRequested();
    void notice(const QString &);
    void invalidInput(const EditStatusEntry &);
    void validity(bool valid);

  private:
    void publishFields();
    Project *project_;
    QUndoStack *undo_;
    SceneActionEditService &service_;
    std::function<void()> changed_;
    QFormLayout *fields_;
    SceneId key_;
    SceneAction action_;
    bool editing_ = false, invalid_ = false, dialogueAdvancedExpanded_ = false;
};
} // namespace lordly
