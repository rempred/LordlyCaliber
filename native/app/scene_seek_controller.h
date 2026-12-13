#pragma once
#include "app/scene_preview_session.h"
#include <QObject>

namespace lordly {
class SceneSeekController : public QObject {
    Q_OBJECT
  public:
    enum class Failure { None, BranchMiss, Predecessor, PlaybackStopped, UpdateLimit };
    struct Result {
        Failure failure = Failure::None;
        int word = -1;
        int tick = 0;
        QString reason;
    };
    SceneSeekController(ScenePreviewSession &, SceneFrameRenderer &);
    void prepare(bool resume);
    void seekToUpdate(int tick, bool scrub);
    void seekToCommand(int word);
    void cancel();
    void waitForSeekComplete();
    void clearFailure() {
        result_ = {};
    }
    const Result &result() const {
        return result_;
    }
    bool active() const {
        return active_;
    }
    bool advancesDialogue() const {
        return (scrub_ || word_ >= 0) && !session_.activeInputs();
    }
    int target() const {
        return target_;
    }
  signals:
    void progress();
    void finished(bool resume);

  private:
    void planCommand(int word);
    void schedule();
    void continueSeek(quint64 generation, bool synchronous);
    void finish(Failure failure = Failure::None);
    ScenePreviewSession &session_;
    SceneFrameRenderer &renderer_;
    Result result_;
    quint64 generation_ = 0;
    int target_ = -1, word_ = -1, settleFrom_ = -1;
    bool active_ = false, resume_ = false, scrub_ = false;
    bool dialogue_ = false, canRewind_ = false;
};
} // namespace lordly
