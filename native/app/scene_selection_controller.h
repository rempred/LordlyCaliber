#pragma once
#include "engine/scene_programs.h"
#include "engine/scene_selection.h"
#include <QObject>
#include <functional>
class QAbstractItemView;

namespace lordly {
struct SceneSelectionState {
    SceneId sceneId;
    int selectedAction = -1, command = -1, commandWord = -1, playhead = 0, branch = -1;
    SceneSelectionTarget castMember;
};

class SceneSelectionController : public QObject {
    Q_OBJECT
  public:
    explicit SceneSelectionController(QObject *parent = nullptr) : QObject(parent) {}
    const SceneSelectionState &current() const {
        return state_;
    }
    void guard(QAbstractItemView *);
    void setDraftGuard(std::function<bool()> guard) {
        invalid_ = std::move(guard);
    }
    bool canChange() const {
        return !invalid_ || !invalid_();
    }
    bool selectScene(SceneId);
    bool selectCommand(SceneId, const DirectorProgram &, int command, int action, int branch);
    bool setPlayhead(SceneId, int tick);
    bool selectCast(SceneSelectionTarget);
  signals:
    void commandChanged(int command);

  private:
    SceneSelectionState state_;
    std::function<bool()> invalid_;
};
} // namespace lordly
