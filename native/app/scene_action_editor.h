#pragma once
#include "app/scene_action_edit_service.h"
#include "engine/project.h"
#include "engine/scene_actions.h"
#include "engine/scene_camera.h"
#include "engine/scene_insertion_planner.h"
#include <QWidget>
#include <functional>
class QUndoStack;
class QComboBox;
class QListWidget;
class QLabel;
class QPushButton;
namespace lordly {
class PendingEdits;
class SceneActionModel;
class SceneActionInspector;
class SceneSelectionController;
class SceneActionEditor : public QWidget {
    Q_OBJECT
  public:
    SceneActionEditor(Project *, QUndoStack *, std::function<void()> changed,
                      QWidget *parent = nullptr, SceneSelectionController *selection = nullptr);
    void selectScene(SceneId, int command);
    void selectCommand(int command);
    void selectWord(int word);
    bool selectActor(int slot);
    bool selectSprite(int slot);
    void applyPosition(int command, SceneVector);
    void updateTimeline(SceneId, const QMap<int, int> &, int activeWord, int tick);
    void placeActorAtPlayhead(int slot, SceneVector);
    void setPlacementMode(bool move, int duration, bool wait);
    void addAtPlayhead(quint32 kind);
    QVector<QPair<QString, int>> storyDestinations() const;
    SceneInsertionPlan insertionPlan(quint32 kind, int where, int explicitCommand = -1) const;
    QString destinationSummary(const SceneInsertionPlan &) const;
    int insertionDestination() const;
    void addFromWorkspace(quint32 kind, int where, int before = -1);
    void playObjectKey(bool sprite, int slot, int bank, int animation, int facing,
                       const QByteArray &record, int variant = -1);
    void playBodyPose(int slot, int primaryClass, int bodyFlags, int pose,
                      const QByteArray &record);
    void addAsset(bool sprite, int bank, int animation, int facing, SceneVector position,
                  int variant = 0, int slot = -1);
    void placeSpriteAtPlayhead(int slot, SceneVector position);
    void reportExit(SceneId, int word, const QSet<int> &movingActors, bool fade, int panUpdates,
                    bool paused);
    void setStoryMode(bool storyMode, bool showTechnicalControls = false);
    QMap<int, QString> currentCastNames() const;
  signals:
    void dialogueLabelsChanged(SceneId id, const QMap<int, QString> &labels,
                               const QMap<int, QString> &branchAnswers);
    void castNamesChanged(SceneId id, const QMap<int, QString> &castNames);
    void stageFeedback(const QString &message);
    void assetAdded(bool sprite, int slot);
    void commandSelected(int command);
    void actionActivated(int command);
    void previewUpdateRequested(int tick);
    void editDialogue(int selector, int entry);
    void validityChanged();
    void choosePosition(int command, int slot);

  private:
    const SceneAction *selected() const;
    bool selectObject(bool sprite, int slot);
    void publishSelection(int command = -1);
    void refresh(int command);
    void showAction();
    void validity(bool valid);
    void updateStructureControls();
    void updateTimedControl();
    void refreshDestination();
    void insert(quint32 kind, int destination);
    void execute(const SceneInsertionPlan &);
    void changeStructure(bool remove);
    void holdBeforeExit();
    void changeDialogue(bool choice, const SceneInsertionPlan *create = nullptr);
    void composePoseStep(bool actor);
    void changeStepPose();
    void perform(const std::function<void()> &);
    void commit(const TimedSceneEdit &, const QString &, int tick = -1);
    void edited(int command);
    ScenePlacement placement() const;
    SceneSelectionController *selection_;
    const SceneId &key_;
    SceneActionEditService service_;
    SceneActionModel *model_;
    SceneActionInspector *inspector_;
    QLabel *destination_;
    SceneInsertionPlan currentPlan_;
    QComboBox *kind_, *position_;
    QPushButton *insert_, *remove_, *move_, *text_, *positionPick_;
    QPushButton *quickActor_ = nullptr, *quickDialogue_ = nullptr, *quickChoice_ = nullptr,
                *quickPose_ = nullptr, *quickMove_ = nullptr, *quickFlag_ = nullptr,
                *quickWait_ = nullptr;
    QWidget *advancedInsertBox_ = nullptr;
    QPushButton *advancedInsertToggle_ = nullptr;
    QLabel *placementReason_ = nullptr;
    PendingEdits *status_;
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    QListWidget *list_;
    QLabel *notice_;
    QPushButton *discard_;
    bool editing_ = false;
    bool storyMode_ = false;
    bool technicalControlsVisible_ = true;
    QLabel *exitWarning_ = nullptr;
    QPushButton *hold_ = nullptr, *insertTimed_ = nullptr;
    int exitWord_ = -1, unfinishedPan_ = 0;
    QSet<int> unfinishedActors_;
    bool unfinishedFade_ = false;
    bool moveTool_ = false, waitForMove_ = false;
    int moveDuration_ = 30;
};
} // namespace lordly
