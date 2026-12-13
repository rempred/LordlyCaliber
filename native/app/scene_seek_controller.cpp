#include "app/scene_seek_controller.h"
#include "app/scene_frame_renderer.h"
#include "engine/scene_actions.h"
#include <QElapsedTimer>
#include <QTimer>

namespace lordly {
SceneSeekController::SceneSeekController(ScenePreviewSession &session, SceneFrameRenderer &renderer)
    : session_(session), renderer_(renderer) {}

void SceneSeekController::cancel() {
    ++generation_;
    active_ = resume_ = scrub_ = dialogue_ = canRewind_ = false;
    target_ = word_ = settleFrom_ = -1;
}

void SceneSeekController::prepare(bool resume) {
    if (!session_.preparing)
        return;
    resume_ = resume;
    if (!active_) {
        active_ = true;
        schedule();
    }
}

void SceneSeekController::seekToUpdate(int tick, bool scrub) {
    cancel();
    clearFailure();
    if (!session_.current || tick < 0 || tick > 30000)
        return;
    target_ = tick;
    scrub_ = scrub;
    active_ = true;
    if (!session_.preparing)
        session_.restore(tick);
    continueSeek(generation_, false);
}

void SceneSeekController::seekToCommand(int word) {
    cancel();
    clearFailure();
    if (!session_.current || word < 0)
        return;
    active_ = true;
    word_ = word;
    if (!session_.preparing)
        planCommand(word);
    continueSeek(generation_, false);
}

void SceneSeekController::planCommand(int word) {
    const auto &commands = session_.currentProgram.commands;
    int index = -1;
    for (int i = 0; i < commands.size(); ++i) {
        const auto &cmd = commands[i];
        if (cmd.word == word) {
            index = i;
            dialogue_ = (cmd.opcode == 0xbf);
            break;
        }
    }
    session_.seekChoiceAnswers.clear();
    const auto choices = SceneActions::choices(session_.currentProgram);
    for (int i = 0; i < choices.size(); ++i) {
        const int branch = choices[i].option(index);
        session_.seekChoiceAnswers.insert(i, branch ? branch : session_.preferredChoiceOption);
    }

    if (!choices.isEmpty())
        session_.preferredChoiceOption = session_.seekChoiceAnswers.value(0);
    if (session_.commandTimes.contains(word)) {
        const int start = session_.commandTimes.value(word);
        session_.restore(start);
        word_ = -1;
        settleFrom_ = dialogue_ ? start : -1;
        target_ = dialogue_ ? qMin(30000, start + 240) : start;
        return;
    }
    bool needBranchRewind = !session_.current || session_.current->stopped;
    for (int i = 0; i < choices.size() && !needBranchRewind; ++i) {
        const auto &ch = choices[i];
        const int wanted = session_.seekChoiceAnswers.value(i, session_.preferredChoiceOption);
        const int oppBegin = (wanted == 2) ? ch.firstBegin : ch.secondBegin;
        const int oppEnd = (wanted == 2) ? ch.firstEnd : ch.secondEnd;
        for (int ci = oppBegin; ci < oppEnd && ci < session_.currentProgram.commands.size(); ++ci) {
            if (session_.commandTimes.contains(session_.currentProgram.commands[ci].word)) {
                needBranchRewind = true;
                break;
            }
        }
    }

    if (needBranchRewind)
        session_.rewindBranch();
    canRewind_ = session_.tick > 0;
    target_ = 30000;
}

void SceneSeekController::schedule() {
    // Yield to queued input and paint events between slices. A replaced request
    // cannot advance the new scene even if its old timeout has already posted.
    QTimer::singleShot(1, this,
                       [this, generation = generation_] { continueSeek(generation, false); });
}

void SceneSeekController::waitForSeekComplete() {
    // CLI callers drain the same state machine without pumping unrelated UI events.
    const auto generation = ++generation_;
    while (active_ && generation == generation_)
        continueSeek(generation, true);
}

void SceneSeekController::finish(Failure failure) {
    const bool resume = resume_ && failure == Failure::None;
    result_ = {failure, word_, session_.tick,
               session_.current ? session_.current->reason : QString{}};
    cancel();
    emit finished(resume);
}

void SceneSeekController::continueSeek(quint64 generation, bool synchronous) {
    if (!active_ || generation != generation_)
        return;
    if (!session_.current) {
        finish(Failure::PlaybackStopped);
        return;
    }
    QElapsedTimer budget;
    budget.start();
    // A native update, including the committed draw, is indivisible.
    constexpr int sliceMs = 6;
    constexpr int stepLimit = 64;
    for (int i = 0;; ++i) {
        // Always resolve a stop or arrival before publishing the next frame.
        const bool yield = i >= stepLimit || (i > 0 && budget.elapsed() >= sliceMs);
        const auto &state = *session_.current;
        if (session_.preparing) {
            if (state.playback.selectedSceneEntered()) {
                session_.enterScene();
                if (word_ >= 0)
                    planCommand(word_);
                else if (target_ < 0) {
                    finish();
                    return;
                }
                continue;
            }
            if (!session_.canAdvance()) {
                session_.preparing = false;
                session_.current->stopped = true;
                finish(Failure::Predecessor);
                return;
            }
            if (yield)
                break;
            session_.advance(renderer_);
            continue;
        }

        if (word_ >= 0 && session_.commandTimes.contains(word_)) {
            const int start = session_.commandTimes.value(word_);
            word_ = -1;
            canRewind_ = false;
            settleFrom_ = dialogue_ ? start : -1;
            target_ = dialogue_ ? qMin(30000, start + 240) : start;
        }
        const bool settled =
            settleFrom_ >= 0 && session_.tick >= settleFrom_ && session_.atDialoguePrompt();
        if (settled || session_.tick >= target_ || !session_.canAdvance()) {
            if (word_ >= 0 && canRewind_) {
                canRewind_ = false;
                session_.rewindBranch();
                continue;
            }
            if (state.stopped && !state.finished)
                finish(Failure::PlaybackStopped);
            else if (word_ >= 0)
                finish(session_.tick >= 30000 ? Failure::UpdateLimit : Failure::BranchMiss);
            else
                finish();
            return;
        }
        if (yield)
            break;
        session_.advance(renderer_, advancesDialogue());
    }
    if (!synchronous) {
        schedule();
        emit progress();
    }
}

} // namespace lordly
