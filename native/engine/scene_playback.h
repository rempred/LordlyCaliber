#pragma once
#include "engine/director_session.h"
#include "engine/scene_actors.h"
#include "engine/scene_audio.h"
#include "engine/scene_camera.h"
#include "engine/scene_chapter_card.h"
#include "engine/scene_crop.h"
#include "engine/scene_dialogue.h"
#include "engine/scene_dialogue_context.h"
#include "engine/scene_display.h"
#include "engine/scene_effects.h"
#include "engine/scene_fade.h"
#include "engine/scene_image_controls.h"
#include "engine/scene_image_motion.h"
#include "engine/scene_image_presentation.h"
#include "engine/scene_iris.h"
#include "engine/scene_launch_plan.h"
#include "engine/scene_panels.h"
#include "engine/scene_projection.h"
#include "engine/scene_ribbons.h"
#include "engine/scene_sprites.h"
#include "engine/scene_title_reveal.h"
#include "engine/scene_transforms.h"
#include "game/director/scene_schedule.h"
namespace lordly {
struct ScenePlaybackStart {
    BodyAnimationData::Pointer bodyAnimations;
    int mode = 2;
    quint8 presentation = 0, alternate = 0, delayedCounter = 0;
    DirectorLaunchTranslations translations;
    std::optional<quint32> sceneFlags;
    std::optional<LordlyActorLighting> lighting;
    int missionScenario = 0, missionSequenceBefore = 0;
};
struct SceneDialogueState {
    SceneResources resources;
    SceneDialogue windows;
    SceneDialogue::Project project;
    std::optional<SceneDialogueContext> context;
    SceneDialogue::Portrait portrait;
};
// One normal/alternate Actor-scene scheduler invocation, not a video frame.
// Rendering and the fade's independent permanent-scheduler slot remain separate.
class ScenePlayback {
  public:
    enum Result { Advanced, Suspended, Budget, Released };
    using Update = std::function<bool(LordlySceneService)>;
    ScenePlayback(const Rom &, Directors, int selector, ScenePlaybackStart, SceneCameras cameras,
                  ActorInstance::Height height = {});
    // Actor and sprite poses share the native sweep, in that order.
    // Missing supplemental callbacks suspend, including empty pools
    // whose absence has not been established by the owner of that domain.
    Result advance(const Update &supplemental = {}, const DirectorSession::Service &commands = {},
                   int instructionBudget = 10000, int stageBudget = 64,
                   const DirectorSession::Observer &observer = {});
    void advanceFade();
    // Render preparation is separate from update cadence. This prepares main
    // and shadow matrices; final draw ordering remains separate.
    void prepareModeZeroDrawing(int channelCount);
    void prepareModeTwoDrawing(const LordlyActorLighting &lighting);
    const std::optional<LordlyActorLighting> &lighting() const {
        return lighting_;
    }
    SceneDrawQueue drawQueue(const QVector<QByteArray> &objects, LordlySceneDrawLayout) const;
    void setMode(int mode);
    // Preview event scheduling shares scene services while each Director keeps
    // its own counter, continuation and cursor. Event timing is approximate.
    void supplyLaunchPlan(const Directors &, const SceneLaunchPlan &);
    QStringList answerPath() const;
    const SceneGift *answerGift() const {
        if (!selectedAnswer_ || !answerDecision_) return nullptr;
        const auto &gift = answerDecision_->reaction(*selectedAnswer_).gift;
        return gift ? &*gift : nullptr;
    }
    bool hasAnswerOutcome() const { return selectedAnswer_.has_value(); }
    bool storyFlag(int id) const { return storyFlags_.value(id,false); }
    const QMap<int, bool> &writtenStoryFlags() const { return storyFlags_; }
    void setStoryFlag(int id,bool value) { storyFlags_[id]=value; }
    bool selectedSceneEntered() const {
        return selectedEntered_;
    }
    const LordlySceneSchedule &schedule() const {
        return schedule_;
    }
    void setAlternate(quint8 value) {
        schedule_.alternate = value;
    }
    void setDelayedCounter(quint8 value) {
        schedule_.delayed_counter = value;
    }
    quint64 completedUpdates() const {
        return completed_;
    }
    bool released() const {
        return released_;
    }
    int directorResult() const {
        return directorResult_;
    }
    const QString &reason() const {
        return reason_;
    }
    std::optional<LordlySceneService> pendingService() const {
        return pending_;
    }
    DirectorSession &director() {
        return contexts_.isEmpty() || activeContext_ >= 0 ? director_ : contexts_.last().session;
    }
    const DirectorSession &director() const {
        return contexts_.isEmpty() || activeContext_ >= 0 ? director_ : contexts_.last().session;
    }
    SceneActors &actors() {
        return actors_;
    }
    using BriefingCalls = QMap<QPair<QString, int>, BriefingCall>;
    void supplyBriefingCalls(QString asset, BriefingCalls calls, bool slotsKnown);
    const SceneActors &actors() const {
        return actors_;
    }
    SceneSprites &sprites() {
        return sprites_;
    }
    const SceneSprites &sprites() const {
        return sprites_;
    }
    SceneProjection &projection() {
        return projection_;
    }
    const SceneProjection &projection() const {
        return projection_;
    }
    SceneCameras &cameras() {
        return cameras_;
    }
    const SceneCameras &cameras() const {
        return cameras_;
    }
    SceneCamera worldActorCamera() const {
        return schedule_.mode == 2 ? cameras_.actor().withWorldProjection(rom_, projection_)
                                   : cameras_.actor();
    }
    SceneFade &fade() {
        return fade_;
    }
    const SceneFade &fade() const {
        return fade_;
    }
    SceneEffects &effects() {
        return effects_;
    }
    SceneDisplay &display() {
        return display_;
    }
    const SceneDisplay &display() const {
        return display_;
    }
    SceneCrop &crop() {
        return crop_;
    }
    const SceneCrop &crop() const {
        return crop_;
    }
    const ScenePanels &panels() const {
        return panels_;
    }
    const SceneTitleReveal &titleReveal() const {
        return titleReveal_;
    }
    const std::optional<SceneChapterCard> &chapterCard() const {
        return chapterCard_;
    }
    bool titleScene() const {
        return screenVariant_ == 0;
    }
    bool highResolution() const {
        return highResolution_;
    }
    ScenePanels &panels() {
        return panels_;
    }
    void supplyAudio(SceneAudio audio) {
        audio.loadChannelTable(rom_.bytes());
        audio_ = std::move(audio);
    }
    std::optional<SceneAudio> &audio() {
        return audio_;
    }
    const std::optional<SceneAudio> &audio() const {
        return audio_;
    }
    const SceneEffects &effects() const {
        return effects_;
    }
    SceneTransforms &transforms() {
        return transforms_;
    }
    void supplyImageView(QByteArray context);
    void loadImagePresentation(int row);
    void setImageInput(LordlyImageInput input, quint16 pressed = 0, std::optional<quint16> direction = {}) {
        imageInput_ = input;
        pressed_ = pressed;
        direction_ = direction.value_or(pressed & 0x0c00);
    }
    bool skipArmed() const {
        return imageView_ && u8(*imageView_, 0x840) != 0;
    }
    bool imageControlsEnabled() const {
        return imageControls_.enabled();
    }
    void finishImageDraw() {
        if (imageView_)
            imageControls_.finishDraw(*imageView_, sprites_);
    }
    const std::optional<SceneImagePresentation> &imagePresentation() const {
        return imagePresentation_;
    }
    const std::optional<QByteArray> &imageView() const {
        return imageView_;
    }
    const SceneImageMotion &imageMotion() const {
        return imageMotion_;
    }
    const SceneRibbons &ribbons() const {
        return ribbons_;
    }
    // Background handles are caller-owned and must remain valid across snapshots.
    // Handles1/2 identify original/processed presentation images; zero is empty.
    void startIris(const QVector<quint32> &, const QImage &,
                   const std::array<quint32, 20> &backgrounds, int channelCount);
    void replaceIrisBackgrounds(const std::array<quint32, 20> &, int channelCount);
    const std::optional<SceneIris> &iris() const {
        return iris_;
    }
    const SceneTransforms &transforms() const {
        return transforms_;
    }
    // The six UI resources are shared beyond one scene. Their current state
    // must be supplied by the UI-resource owner, rather than reset on launch.
    void supplyDialogue(SceneResources resources, SceneDialogue windows,
                        SceneDialogue::Project project = {}) {
        dialogue_ =
            SceneDialogueState{std::move(resources), std::move(windows), std::move(project)};
    }
    std::optional<SceneDialogueState> &dialogue() {
        return dialogue_;
    }
    const std::optional<SceneDialogueState> &dialogue() const {
        return dialogue_;
    }

  private:
    static int invoke(void *, LordlySceneService);
    bool update(LordlySceneService);
    bool command(quint32, const QVector<quint32> &, int &);
    void syncIris();
    void applyIris();
    bool updateDirectors();
    struct DirectorContext {
        DirectorSession session;
        int tick = 0;
        bool entered = false, done = false;
        qint64 lastPass = -1;
        std::optional<DirectorCommand> entryGate;
        std::optional<int> chaosBand;
        DirectorLaunchTranslations launchTranslations;
    };
    QVector<DirectorContext> contexts_;
    std::optional<SceneAnswerDecision> answerDecision_;
    std::optional<int> selectedAnswer_;
    QMap<int,bool> storyFlags_;
    QSet<int> createdWindows_;
    int activeContext_ = -1, tailCall_ = -1;
    bool selectedEntered_ = true;
    DirectorSession director_;
    Rom rom_;
    SceneActors actors_;
    BriefingCalls briefingCalls_;
    QMap<int, int> briefingOccurrences_;
    QString briefingNodePrefix_;
    std::optional<quint32> briefingResource_;
    bool briefingSlotsKnown_ = true;
    SceneSprites sprites_;
    SceneProjection projection_;
    SceneCameras cameras_;
    SceneFade fade_;
    SceneEffects effects_;
    SceneCrop crop_;
    SceneDisplay display_;
    SceneTitleReveal titleReveal_;
    std::optional<SceneChapterCard> chapterCard_;
    bool highResolution_ = false;
    int titlePhase_ = 0;
    ScenePanels panels_;
    std::optional<SceneAudio> audio_;
    int screenVariant_ = -1;
    SceneTransforms transforms_;
    SceneImageMotion imageMotion_;
    SceneRibbons ribbons_;
    std::optional<SceneIris> iris_;
    std::optional<QByteArray> imageView_;
    std::optional<SceneImagePresentation> imagePresentation_;
    SceneImageControls imageControls_;
    LordlyImageInput imageInput_{};
    quint16 pressed_ = 0;
    quint16 direction_ = 0;
    std::optional<LordlyActorLighting> lighting_;
    std::optional<SceneDialogueState> dialogue_;
    LordlySceneSchedule schedule_{};
    bool actorsAdvanced_ = false, releaseRequested_ = false, released_ = false;
    bool poseSweepStarted_ = false;
    bool poseBudgetReached_ = false;
    quint64 completed_ = 0;
    int directorResult_ = LORDLY_DIRECTOR_YIELD, instructionBudget_ = 10000;
    std::optional<LordlySceneService> pending_;
    QString reason_;
    const Update *supplemental_ = nullptr;
    const DirectorSession::Service *commands_ = nullptr;
    const DirectorSession::Observer *observer_ = nullptr;
};
} // namespace lordly
