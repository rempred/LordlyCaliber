#pragma once
#include "engine/dialogue_session.h"
#include "engine/scene_actor_renderer.h"
#include "engine/scene_background_renderer.h"
#include "engine/scene_party.h"
#include "engine/scene_playback.h"
#include "engine/scene_playback_inputs.h"
#include "engine/scene_programs.h"
#include "engine/scene_selection.h"
#include "engine/scene_world_drawing.h"
#include "engine/sprite_renderer.h"
#include "engine/stage_object_renderer.h"
#include "engine/stage_orthographic.h"

namespace lordly {
class SceneFrameRenderer;
struct ScenePreviewSession {
    explicit ScenePreviewSession(const Rom &source) : rom(source) {}
    struct Snapshot {
        ScenePlayback playback;
        QImage frame;
        QString reason, backgroundName;
        bool stopped = false, finished = false;
        bool sceneRamApplied = false;
        SceneSelection selection;
        std::optional<SceneBackgroundRenderer> backgrounds;
        QMap<quint32, SceneBackgroundChannel> backgroundResources;
        std::array<quint32, 20> backgroundHandles{};
        quint32 nextBackgroundHandle = 3;
        std::optional<StageOrthographic> flatProps;
        std::optional<StagePerspective> worldProps;
        int foregroundSelector = -1;
        int environmentSelector = -1;
        quint32 previewRandom = 1;
        quint32 texturePhase = 0;
        std::optional<DialoguePlayback> dialogue;
        int activeWord = -1;
        int exitWord = -1, unfinishedPan = 0;
        QSet<int> unfinishedActors;
        bool unfinishedFade = false, pausedMovement = false;
        bool automaticInputLastUpdate = false, automaticChoiceMoved = false;
        int automaticChoices = 0;
        int previewChaos = 50;
        int armyCursorLatch = 0;
        int approximatedServiceCount = 0;
        QString lastApproximatedService;
    };

    void reset();
    void clearHistory();
    void enterScene();
    void branchInput();
    void rewindBranch();
    void restore(int target);
    void advance(SceneFrameRenderer &, bool autoAdvance = false);
    bool canAdvance() const {
        return current && !current->stopped && tick < 30000;
    }
    bool hasDialogue() const;
    bool waitingOnInteractivePrompt() const;
    bool atDialoguePrompt() const;
    const ScenePlaybackInputs *activeInputs() const;
    void importInputs(const QByteArray &);
    void removeInputs();
    void applySceneRam(Snapshot &);
    bool referenceCommand(Snapshot &, quint32, const QVector<quint32> &, int *value = nullptr);
    void checkpointLaunch();

    Rom rom;
    BodyAnimationData::Pointer bodyAnimations;
    std::optional<Directors> resources;
    QByteArray sceneRam;
    std::optional<Dialogues> dialogues;
    DialogueTextEnvironment dialogueEnvironment;
    std::optional<Snapshot> current;
    QMap<int, int> commandTimes;
    SceneId sceneId;
    DirectorProgram currentProgram;
    QMap<int, int> seekChoiceAnswers;
    int preferredChoiceOption = 1;
    bool previewDaytime = true;
    QString playbackAssetId;
    int defaultMode = -1;
    LordlyImageInput liveInput{};
    quint16 pendingPressed = 0;
    int selector = -1, mode = -1, tick = 0;
    std::optional<SceneParty> party;
    bool scriptInputControls = false;
    std::optional<QPair<quint32, bool>> inputResource;

    bool preparing = false;
    std::function<void(const QVector<SceneAudioRequest> &)> onAudioRequests;
    std::function<int()> liveAudioVoices;

  private:
    QMap<int, Snapshot> checkpoints_;
    QMap<QString, ScenePlaybackInputs> playbackInputs_;
    QMap<int, LordlyImageInput> inputHistory_;
    QMap<int, quint16> pressedHistory_;
    void retainBackgrounds(Snapshot &);
    void convertBackgrounds(Snapshot &);
    std::optional<QPointF> dialoguePoint(const Snapshot &, int slot) const;
};
} // namespace lordly
