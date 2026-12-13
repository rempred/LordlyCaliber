#pragma once
#include "engine/scene_programs.h"
#include "engine/scene_timed_authoring.h"
class QUndoStack;
namespace lordly {
class Project;
struct SceneDialogueResult;

class SceneActionEditService {
  public:
    SceneActionEditService(Project *project, QUndoStack *undo) : project_(project), undo_(undo) {}
    void commit(SceneId, const DirectorProgram &, const QString &label, const QString &merge = {});
    void editFields(SceneId, const SceneAction &, const QVector<SceneFieldEdit> &, int *badField);
    void createFlag(SceneId, int command, int field, const QString &);
    void saveDialogue(SceneId, DirectorProgram, int command, bool create, bool choice,
                      const SceneDialogueResult &, const QString &label);
    static TimedSceneEdit restructure(const DirectorProgram &, const SceneAction &, int destination,
                                      bool remove);
    static DirectorProgram applyPosition(const DirectorProgram &, const SceneAction &, SceneVector);

  private:
    Project *project_;
    QUndoStack *undo_;
};

struct ScenePlacement {
    DirectorProgram program;
    QMap<int, int> times;
    int tick;
    bool move;
    int duration;
    bool wait;
    TimedSceneEdit actor(int slot, SceneVector) const;
    TimedSceneEdit sprite(int slot, SceneVector) const;
    TimedSceneEdit asset(bool sprite, int bank, int animation, int facing, SceneVector, int variant,
                         int &slot) const;
    TimedSceneEdit objectKey(bool sprite, int slot, int bank, int animation, int facing,
                             const QByteArray &record, int variant) const;
    TimedSceneEdit bodyPose(int slot, int primaryClass, int flags, int pose,
                            const QByteArray &) const;
};
} // namespace lordly
