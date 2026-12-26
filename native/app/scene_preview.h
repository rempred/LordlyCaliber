#pragma once
#include "app/scene_frame_renderer.h"
#include "app/scene_interaction_controller.h"
#include "app/scene_launch_session.h"
#include "app/scene_launch_settings.h"
#include "app/scene_seek_controller.h"
#include "app/scene_transport_bar.h"
#include "app/sound_output.h"
#include "engine/sound_preview.h"
#include <QMap>
#include <QWidget>
#include <memory>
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
class CustomMusicLibrary;
// Interactive PC reference stage. Unknown game services stop the preview.
// Completed draw snapshots keep ordinary UI repaints from advancing tint.
class ScenePreview : public QWidget {
    Q_OBJECT
  public:
    void setSelectionController(SceneSelectionController *controller) {
        selectionController_ = controller;
        interaction_.setSelectionController(controller);
    }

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
    void setGraduationOath(std::optional<GraduationOath>);
    void setSaveProvider(std::function<const SaveDocument *()> provider);
    void setScenariosProvider(std::function<const Scenarios *()> provider);
    void setCustomMusicProvider(std::function<const CustomMusicLibrary *()> provider);
    void selectEventLaunch(int row, int requestOffset);
    void setObjectNavigationEnabled(bool enabled) {
        interaction_.setObjectNavigationEnabled(enabled);
    }
    void beginPositionPick(int command, int slot) {
        interaction_.beginPositionPick(command, slot);
    }
    void armAssetPlacement(bool sprite, int bank, int animation, int facing, int variant = 0) {
        interaction_.armAssetPlacement(sprite, bank, animation, facing, variant);
    }
    void clearAssetPlacement() {
        interaction_.clearAssetPlacement();
    }
    void beginCastPlacement(bool move) {
        interaction_.beginCastPlacement(move);
    }
    void selectCastMember(bool sprite, int slot) {
        interaction_.selectCastMember(sprite, slot);
    }
    void pauseForEditing() {
        interaction_.pauseForEditing();
    }
    void showEditFeedback(const QString &message) {
        interaction_.showEditFeedback(message);
    }
    SceneSelectionTarget selectedObject() const {
        return interaction_.selectedObject();
    }
    QByteArray selectedObjectRecord() const {
        return interaction_.selectedObjectRecord();
    }
    QPointF selectedOrigin() const {
        return interaction_.selectedOrigin();
    }
    void seekToCommand(int word);
    bool seekToUpdate(int tick);
    bool scrubToUpdate(int tick);
    void waitForSeekComplete();
    void setPreferredChoiceOption(int option);
    void setCastNames(SceneId id, const QMap<int, QString> &shortNames) {
        interaction_.setCastNames(id, shortNames);
    }
    void reportExit();
    void importPlaybackInputs(const QByteArray &);
    void clearPlaybackInputs();
    QString playbackAssetId() const {
        return session_.playbackAssetId;
    }
    const QMap<int, int> &commandTimes() const {
        return session_.commandTimes;
    }
    int activeWord() const {
        return session_.current ? session_.current->activeWord : -1;
    }
    int actorAt(QPoint point) const {
        return interaction_.actorAt(point);
    }
    int spriteAt(QPoint point) const {
        return interaction_.spriteAt(point);
    }
    SceneSelectionTarget objectAt(QPoint point) const {
        return interaction_.objectAt(point);
    }
  signals:
    void findActorAction(int selector, int slot);
    void findSpriteAction(int selector, int slot);
    void positionPicked(int command, SceneVector position);
    void actorPlacedAtPlayhead(int slot, SceneVector position);
    void spritePlacedAtPlayhead(int slot, SceneVector position);
    void assetPlaced(bool sprite, int bank, int animation, int facing, SceneVector position,
                     int variant, int slot);
    void castDestination(bool sprite, int slot, SceneVector position, bool moving);
    void castEditable(bool editable);
    void timelineChanged(SceneId, const QMap<int, int> &commandTimes, int activeWord, int tick);
    void promptWaitChanged(SceneId, bool waiting);
    void exitReached(SceneId, int word, const QSet<int> &actors, bool fade, int panUpdates,
                     bool paused);

  public:
    const QImage &renderedFrame() const {
        return frame_;
    }
    int activeAudioVoices() const {
        return libmusAudio_ ? libmusAudio_->activeVoiceCount() : 0;
    }
    int activeAudioSong() const {
        return libmusAudio_ ? libmusAudio_->currentSongId() : 0;
    }

  protected:
    void hideEvent(QHideEvent *) override;

  private:
    SceneSelectionController *selectionController_ = nullptr;

    ScenePreviewSession session_;
    SceneLaunchSession launch_;
    SceneLaunchSettings settings_;
    SceneFrameRenderer renderer_;
    SceneSeekController seek_;
    SceneTransportBar transport_;
    SceneInteractionController interaction_;
    QTimer *timer_;
    QImage frame_;
    QLabel *status_, *context_;
    QPushButton *answerPath_;
    std::unique_ptr<LibmusAudioSession> libmusAudio_;
    std::unique_ptr<SoundOutput> soundOutput_;
    std::function<const CustomMusicLibrary *()> customMusicProvider_;
    double audioSongGain_ = 1.0;
    double audioSfxGain_ = 1.0;
    void buildLaunchSettings(QVBoxLayout *);
    void ensureAudioEngine();
    void handleAudioRequests(const QVector<SceneAudioRequest> &requests);
    void startAudioStream();
    void stopAudioStream();
    void resetAudioEngine();
    void startPlayback();
    void stop();
    void step();
    void restart();
    void present();
    void updateWarning();
    bool seekUpdate(int tick, bool scrub);
    void updateInputControls();
    void showLaunchError(const std::exception &);
    void imageButton(quint16 bit, bool down);
    void imageInput(LordlyImageInput);
    void branchInput();
    void skipScene();
    void panelButton(quint16);
    void setWaitingForPrompt(bool waiting);
    bool waitingForPrompt_ = false;
    QComboBox *daytime_ = nullptr;
    QWidget *daytimeUi_ = nullptr;
    QLabel *inputsStatus_;
    QPushButton *clearInputs_;
    QWidget *launchImageUi_;
    QComboBox *launchImage_;
    QComboBox *visitingUnit_;
    QWidget *missionTitleUi_;
    QComboBox *chapterChoice_;
    QSpinBox *missionScenario_, *missionNumber_;
    QString contextSummary_;
    QWidget *dialogueNamesUi_;
    QWidget *rewardUi_;
    QLabel *rewardEffects_;
    void showGift(const SceneGift *);
    QComboBox *reward_;
    std::array<QLineEdit *, 4> dialogueNames_{};
};

} // namespace lordly
