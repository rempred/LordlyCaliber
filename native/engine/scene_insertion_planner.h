#pragma once
#include "engine/scene_actions.h"

namespace lordly {
enum class SceneDestination { Boundary, Before, After, Playhead, FirstAnswer, SecondAnswer };
struct SceneInsertionTarget {
    SceneDestination where = SceneDestination::Boundary;
    int command = -1;
};
struct SceneInsertionPlan {
    quint32 kind = 0;
    int resolvedDestination = -1;
    bool eligible = false;
    QString explanation, branchLabel;
    int updateTick = -1;
    bool timed = false;
    DirectorProgram program;
};
class SceneInsertionPlanner {
  public:
    static SceneInsertionPlan plan(const DirectorProgram &, quint32 kind, SceneInsertionTarget,
                                   const QMap<int, int> &times = {}, int playhead = 0,
                                   const QMap<int, QString> &branchLabels = {});
};
} // namespace lordly
