#pragma once
#include "engine/dialogue_session.h"
#include "engine/scene_actor_renderer.h"
#include "engine/scene_background_renderer.h"
#include "engine/scene_playback.h"
#include "engine/scene_playback_inputs.h"
#include "engine/scene_party.h"
#include "engine/scene_programs.h"
#include "engine/scene_selection.h"
#include "engine/scene_world_drawing.h"
#include "engine/sprite_renderer.h"
#include "engine/stage_object_renderer.h"
#include "engine/stage_orthographic.h"
#include <QMap>
#include <QWidget>
class QLabel;
class QPushButton;
class QSpinBox;
class QTimer;
class QGraphicsView;
class QGraphicsScene;
class QGraphicsRectItem;
class QComboBox;
class QLineEdit;
class QCheckBox;
namespace lordly {
class SceneSelectionController;
class SaveDocument;
// Interactive PC reference stage. Unknown game services stop the preview.
// Completed draw snapshots keep ordinary UI repaints from advancing tint.
class ScenePreview : public QWidget {
    Q_OBJECT
  public:
    void setSelectionController(SceneSelectionController *controller) { selectionController_ = controller; }

    explicit ScenePreview(const Rom &, QWidget *parent = nullptr);
    ~ScenePreview() override;
    void selectScene(const ScenePrograms &, SceneId, int mode, std::optional<Dialogues> = {},
                     std::optional<SceneEvents> = {});
    void setDialogues(std::optional<Dialogues>);
    void setPortraitProvider(DialogueDrawing::PortraitProvider);
    void refreshPortraits();
    void setArtwork(const ActorArtworkEdits &);
    void setBodyAnimations(BodyAnimationData::Pointer);
    void setItems(ItemData, IconArtwork);
    void setSaveProvider(std::function<const SaveDocument *()> provider);
    void selectEventLaunch(int row, int requestOffset);
    void setObjectNavigationEnabled(bool enabled);
    void beginPositionPick(int command, int slot);
    void armAssetPlacement(bool sprite, int bank, int animation, int facing, int variant = 0);
    void clearAssetPlacement();
    void beginCastPlacement(bool move);
    void selectCastMember(bool sprite, int slot);
    void pauseForEditing();
    void showEditFeedback(const QString &message);
    SceneSelectionTarget selectedObject() const { return selectedObject_; }
    QByteArray selectedObjectRecord() const;
    QPointF selectedOrigin() const;
    void seekToCommand(int word);
    void seekToUpdate(int tick);
    void scrubToUpdate(int tick);
    void waitForSeekComplete();
    void setPreferredChoiceOption(int option);
    void setCastNames(SceneId id, const QMap<int, QString> &shortNames);
    void reportExit();
    void importPlaybackInputs(const QByteArray &);
    void clearPlaybackInputs();
    QString playbackAssetId() const { return playbackAssetId_; }
    const QMap<int, int> &commandTimes() const { return commandTimes_; }
    int activeWord() const { return current_ ? current_->activeWord : -1; }
    int actorAt(QPoint) const;
    int spriteAt(QPoint) const;
    SceneSelectionTarget objectAt(QPoint) const;
  signals:
    void findActorAction(int selector, int slot);
    void findSpriteAction(int selector, int slot);
    void positionPicked(int command, SceneVector position);
    void actorPlacedAtPlayhead(int slot, SceneVector position);
    void spritePlacedAtPlayhead(int slot, SceneVector position);
    void assetPlaced(bool sprite, int bank, int animation, int facing, SceneVector position, int variant, int slot);
    void castDestination(bool sprite, int slot, SceneVector position, bool moving);
    void castEditable(bool editable);
    void timelineChanged(SceneId, const QMap<int, int> &commandTimes, int activeWord, int tick);
    void promptWaitChanged(SceneId, bool waiting);
    void exitReached(SceneId, int word, const QSet<int> &actors, bool fade, int panUpdates, bool paused);

  public:
    const QImage &renderedFrame() const {
        return frame_;
    }

  protected:
    void hideEvent(QHideEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

  private:
    SceneSelectionController *selectionController_ = nullptr;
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
    void restart();
    void seek(int tick);
    void beginSeek(int tick, int commandWord);
    void continueSeek();
    void step();
    void stepInternal();
    void present();
    void presentObjects();
    void presentSelectedObject();
    void presentSelectionOutline();
    void stop();
    void startPlayback();
    void render(Snapshot &, bool commitDraw);
    void applySceneRam(Snapshot &);
    bool referenceCommand(Snapshot &, quint32, const QVector<quint32> &, int *value = nullptr);
    void retainBackgrounds(Snapshot &);
    void convertBackgrounds(Snapshot &);
    int activeChannels(const Snapshot &) const;
    void imageButton(quint16 bit, bool down);
    void imageInput(LordlyImageInput);
    void branchInput();
    void skipScene();
    void panelButton(quint16);
    bool hasDialogue() const;
    bool waitingOnInteractivePrompt() const;
    void setWaitingForPrompt(bool waiting);
    bool waitingForPrompt_ = false;
    bool scriptInputControls_ = false;
    std::optional<QPair<quint32,bool>> inputResource_;
    std::optional<QPointF> dialoguePoint(const Snapshot &, int slot) const;
    Rom rom_;
    BodyAnimationData::Pointer bodyAnimations_;
    std::optional<ItemData> items_;
    std::optional<IconArtwork> itemIcons_;
    DialogueDrawing::PortraitProvider portraits_;
    SceneActorRenderer renderer_;
    SpriteRenderer spriteRenderer_;
    StageFlatRenderer stageRenderer_;
    StageObjectRenderer objectRenderer_;
    std::optional<Directors> resources_;
    QByteArray originalReportScript_;
    QByteArray sceneRam_;
    std::optional<Dialogues> dialogues_;
    std::optional<SceneEvents> events_;
    std::optional<DialogueDrawing> dialogueDrawing_;
    DialogueTextEnvironment dialogueEnvironment_;
    std::optional<Snapshot> current_;
    QMap<int, Snapshot> checkpoints_;
    QMap<int, int> commandTimes_;
    SceneId sceneId_;
    DirectorProgram currentProgram_;
    QMap<int, QString> castNames_;
    QSet<int> confirmedNamedSlots_;
    QMap<int, int> seekChoiceAnswers_;
    int preferredChoiceOption_ = 1;
    bool previewDaytime_ = true;
    QComboBox *choicePath_ = nullptr;
    QComboBox *daytime_ = nullptr;
    QWidget *daytimeUi_ = nullptr;
    int commandSeekWord_ = -1;
    int deferredSeekTick_ = -1;
    bool deferredScrubAutoAdvance_ = false;
    bool scrubAutoAdvance_ = false;
    bool canRewindCommandSeek_ = false;
    int settlingDialogueUntilTick_ = -1;
    QString commandSeekNotice_;
    QString playbackAssetId_;
    QMap<QString, ScenePlaybackInputs> playbackInputs_;
    const ScenePlaybackInputs *activeInputs() const;
    QLabel *inputsStatus_;
    QPushButton *clearInputs_;
    int defaultMode_ = -1;
    QMap<int, LordlyImageInput> inputHistory_;
    QMap<int, quint16> pressedHistory_;
    LordlyImageInput liveInput_{};
    quint16 pendingPressed_ = 0;
    QImage frame_;
    int selector_ = -1, mode_ = -1, tick_ = 0;
    QSpinBox *position_, *rate_;
    QPushButton *play_, *step_, *skip_;
    QCheckBox *loop_;
    QLabel *status_, *context_, *transportState_;
    QPushButton *answerPath_;
    QComboBox *liveObjects_;
    QLabel *objectState_;
    QPushButton *findObject_;
    SceneSelectionTarget selectedObject_;
    void findSelectedAction();
    void cancelPositionPick();
    void preparePlacementFrame();
    bool placingCast_ = false, movingCast_ = false;
    SceneSelectionTarget castTarget_;
    std::optional<QPointF> aimOrigin_;
    int placementCommand_ = -1, placementSlot_ = -1;
    QLabel *placementHelp_;
    QPushButton *cancelPlacement_;
    bool objectNavigationEnabled_ = false;
    std::optional<QPoint> selectionPress_;
    int draggingActor_ = -1;
    QPointF dragPress_, dragOrigin_;
    std::optional<SceneVector> dragPosition_;
    bool assetSprite_ = false, draggingSprite_ = false;
    int assetBank_ = -1, assetAnimation_ = 0, assetFacing_ = 0, assetVariant_ = 0;
    QPointF spriteScreenPosition(const Snapshot &, int slot, SceneVector) const;
    SceneVector spritePositionAt(const Snapshot &, int slot, QPointF) const;
    QTimer *timer_, *seekTimer_;
    int seekTarget_ = -1;
    QGraphicsScene *canvas_;
    QGraphicsRectItem *selectionOutline_ = nullptr;
    QGraphicsView *view_;
    QWidget *imageControlsUi_;
    QWidget *panelControlsUi_;
    QWidget *launchImageUi_;
    QComboBox *launchImage_;
    QComboBox *visitingUnit_;
    QWidget *missionTitleUi_;
    QComboBox *chapterChoice_;
    QSpinBox *missionScenario_, *missionNumber_;
    QWidget *storyCastUi_;
    std::array<QComboBox *, 5> storyCast_{}, storySecondary_{};
    std::function<const SaveDocument *()> saveProvider_;
    QPushButton *savedCast_, *armyCast_;
    bool armyCastActive_ = true;
    void loadArmyCast();
    QLabel *castSource_;
    int classCount_ = 0;
    bool storyCastEnabled_ = false;
    bool classDefaultsEnabled_ = false;
    std::optional<SceneParty> party_;
    QVector<SceneLaunchPlan> launchPlans_;
    QWidget *launchContextUi_;
    QComboBox *launchContext_;
    QPushButton *sampleFlagsButton_;
    QMap<int,bool> sampleFlags_;
    std::function<void()> refreshAnswers_;
    bool preparing_ = false, resumeAfterPrepare_ = false;
    QString contextSummary_;
    QMap<int, QString> flagNames_;
    QWidget *dialogueNamesUi_;
    QWidget *rewardUi_;
    QLabel *rewardEffects_;
    void showGift(const SceneGift *);
    QComboBox *reward_;
    std::array<QLineEdit *, 4> dialogueNames_{};
};
} // namespace lordly
