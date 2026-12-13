#pragma once
#include "engine/scene_actions.h"
#include <QDialog>
#include <QImage>

namespace lordly {
class Project;
QString compassFacingShort(int);
QString compassFacingLong(int);
QImage renderPoseThumbnail(Project *, bool sprite, bool body, int bankOrClass,
                           int appearanceOrFlags, int keyOrPose, int facing, int *frames = nullptr,
                           bool *loops = nullptr);
struct ScenePoseResult {
    DirectorProgram program;
    int actorSlot = -1;
    std::optional<SceneCharacterPreset> preset;
};
class ScenePoseDialog : public QDialog {
    Q_OBJECT
  public:
    using QDialog::QDialog;
    std::optional<ScenePoseResult> compose(Project *, const DirectorProgram &, int targetCmd,
                                           bool startAsNewActor, const QVector<SceneCastMember> &,
                                           const SceneAction *selected);
    std::optional<DirectorProgram> change(Project *, DirectorProgram, const SceneAction &);
};
} // namespace lordly
