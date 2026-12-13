#include "app/scene_selection_controller.h"
#include <QAbstractItemView>
#include <QItemSelectionModel>
#include <QPointer>

namespace lordly {
namespace {
// Reject both the current index and the highlight before Qt publishes either.
class GuardedSelection final : public QItemSelectionModel {
  public:
    GuardedSelection(QAbstractItemView *view, SceneSelectionController *controller)
        : QItemSelectionModel(view->model(), view), controller_(controller) {}
    void setCurrentIndex(const QModelIndex &index, SelectionFlags flags) override {
        if (controller_ && controller_->canChange())
            QItemSelectionModel::setCurrentIndex(index, flags);
    }
    void select(const QItemSelection &selection, SelectionFlags flags) override {
        if (controller_ && controller_->canChange())
            QItemSelectionModel::select(selection, flags);
    }

  private:
    QPointer<SceneSelectionController> controller_;
};
} // namespace

void SceneSelectionController::guard(QAbstractItemView *view) {
    view->setSelectionModel(new GuardedSelection(view, this));
}
bool SceneSelectionController::selectScene(SceneId scene) {
    if (!canChange())
        return false;
    if (state_.sceneId != scene)
        state_ = SceneSelectionState{scene};
    return true;
}
bool SceneSelectionController::selectCommand(SceneId id, const DirectorProgram &program,
                                             int command, int action, int branch) {
    if (!canChange() || state_.sceneId != id || command < -1 || command >= program.commands.size())
        return false;
    const int word = command < 0 ? -1 : int(program.commands[command].word);
    if (state_.command == command && state_.selectedAction == action && state_.branch == branch &&
        state_.commandWord == word)
        return true;
    state_.command = command;
    state_.commandWord = word;
    state_.selectedAction = action;
    state_.branch = branch;
    emit commandChanged(command);
    return true;
}
bool SceneSelectionController::setPlayhead(SceneId scene, int tick) {
    if (scene != state_.sceneId || !canChange())
        return false;
    state_.playhead = tick;
    return true;
}
bool SceneSelectionController::selectCast(SceneSelectionTarget target) {
    if (!canChange())
        return false;
    state_.castMember = target;
    return true;
}
} // namespace lordly
