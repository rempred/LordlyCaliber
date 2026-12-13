#pragma once
#include "app/scene_preview_session.h"
class QGraphicsScene;

namespace lordly {
class SceneFrameRenderer {
    using Snapshot = ScenePreviewSession::Snapshot;

  public:
    explicit SceneFrameRenderer(const ScenePreviewSession &);
    void setArtwork(const ActorArtworkEdits &);
    void setPortraitProvider(DialogueDrawing::PortraitProvider);
    const DialogueDrawing::PortraitProvider &portraits() const {
        return portraits_;
    }
    void render(Snapshot &, bool commitDraw);
    static int activeChannels(const Snapshot &);
    static QImage present(QGraphicsScene &, const Snapshot *);

  private:
    const ScenePreviewSession &session_;
    DialogueDrawing::PortraitProvider portraits_;
    SceneActorRenderer renderer_;
    SpriteRenderer spriteRenderer_;
    StageFlatRenderer stageRenderer_;
    StageObjectRenderer objectRenderer_;
    std::optional<DialogueDrawing> dialogueDrawing_;
};
} // namespace lordly
