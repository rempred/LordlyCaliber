#pragma once
#include "app/scene_dialogue_codec.h"
#include "engine/scene_actions.h"
#include <QDialog>

namespace lordly {
struct SceneDialogueResult {
    bool open = false;
    int archive = 5, entry = -1;
    std::optional<SceneDialogueDraft> draft;
    QByteArray text;
    bool independent = false, appearanceChanged = false;
};

class SceneDialogueDialog : public QDialog {
    Q_OBJECT
  public:
    using QDialog::QDialog;
    SceneDialogueResult run(Project *, const DirectorProgram &, int command, bool create,
                            bool choice, const QVector<SceneCastMember> &cast);
};
} // namespace lordly
