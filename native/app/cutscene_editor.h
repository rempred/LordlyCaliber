#pragma once
#include "engine/project_references.h"
#include "engine/scene_images.h"
#include "engine/scene_background_edit.h"
#include "engine/scene_programs.h"
#include <QWidget>
#include <functional>
#include <optional>
class QUndoStack;
class QPushButton;
class QComboBox;
class QLabel;
class QListWidget;
class QTableWidget;
class QGraphicsView;
class QGraphicsScene;
class QGraphicsPixmapItem;
class QTabWidget;
class QVBoxLayout;
class QSplitter;
namespace lordly {
class Project;
class SaveDocument;
class DialogueInspector;
class SceneCommandEditor;
class SceneActionEditor;
class SceneSelectionController;
struct SceneSelectionState;
class TransformPreview;
class ScenePreview;
class SceneTimeline;
class SceneKeyPicker;
class CutsceneEditor : public QWidget {
    Q_OBJECT
  public:
    explicit CutsceneEditor(const Rom &rom, QWidget *parent = nullptr, Project *project = nullptr,
                            QUndoStack *undo = nullptr, std::function<void()> changed = {});
    void setSaveProvider(std::function<const SaveDocument *()>);
    DialogueInspector *takeDialogueTab();
    void setReturnLocation(const EditLocation &loc, const QString &label = {});
    bool openScene(const EditLocation &);
    const SceneSelectionState &selection() const;
    bool canChangeSelection() const;
    void selectCommandWord(int word);
    QListWidget *sceneCatalog() const { return scenes_; }
    QTabWidget *catalogTabs() const { return catalogTabs_; }
    void setCatalogVisible(bool visible);
    static std::optional<SceneId> promptCreateScene(Project *project, QUndoStack *undo,
                                                    QWidget *parent,
                                                    SceneId preferredTemplate = {},
                                                    const QString &suggestedName = {},
                                                    bool *usedHold = nullptr);

  private:
    void refreshProvenance();
    void focusStepInspector();
    void revealDialogue();
    void selectScene();
    SceneId selectedScene() const;
    SceneId browserScene() const;
    SceneSelectionController *selection_;
    int filteredEventRow_ = -1;
    QString sceneSearch_;
    bool filterModified_ = false;
    const ScenePrograms &programs() const;
    void reloadScenes(SceneId preferred = {});
    void createScene(bool blank);
    void renameScene();
    void removeScene();
    void wipeScene();
    void selectRequest();
    void selectImage(const QString &id);
    void showImage();
    QWidget *createBackgroundControls();
    void refreshBackgroundEdit();
    void previewBackgroundChoice();
    void applyBackgroundChoice(bool restore);
    bool invalidSceneInput() const;
    void refreshSceneInputState();
    void createWorkspace(QTabWidget *);
    void createCastTools(QVBoxLayout *);
    void createArtworkDialog(QPushButton *addCast, QPushButton *animate, QComboBox *cast);
    void refreshEventRows();
    void filterScenes();
    void createSceneTrigger();
    Rom rom_;
    Project *project_ = nullptr;
    QUndoStack *undo_ = nullptr;
    std::function<void()> changed_;
    std::optional<ScenePrograms> readOnlyPrograms_;
    QString sceneCatalogSignature_;
    QPushButton *newScene_ = nullptr, *duplicateScene_ = nullptr, *renameScene_ = nullptr,
                *removeScene_ = nullptr, *wipeScene_ = nullptr, *templateScene_ = nullptr,
                *modifiedOnly_ = nullptr;
    SceneCommandEditor *commandEditor_ = nullptr;
    SceneActionEditor *actionEditor_ = nullptr;
    TransformPreview *transformPreview_ = nullptr;
    ScenePreview *scenePreview_ = nullptr;
    SceneTimeline *timeline_ = nullptr;
    SceneKeyPicker *keyPicker_ = nullptr;
    DialogueInspector *dialogue_ = nullptr;
    QTabWidget *detailPages_ = nullptr;
    QSplitter *mainSplit_ = nullptr;
    QPushButton *catalogToggle_ = nullptr;
    int savedCatalogWidth_ = 310;
    QPushButton *stepInspectorToggle_ = nullptr;
    QWidget *workspace_ = nullptr;
    QWidget *provenanceBar_ = nullptr;
    QLabel *provenanceLabel_ = nullptr;
    QPushButton *openLaunchButton_ = nullptr, *backToEventButton_ = nullptr,
                *graduationOathButton_ = nullptr;
    EditLocation primaryLaunchLocation_;
    EditLocation returnLocation_;
    QComboBox *eventRows_ = nullptr;
    std::optional<Directors> directors_;
    std::optional<DecodedImage> image_;
    SceneBackgrounds backgrounds_;
    quint64 generation_ = 0;
    bool decoding_ = false;
    QString imageId_;
    QListWidget *scenes_, *assets_, *layers_;
    QComboBox *mode_, *requests_, *images_, *frames_;
    QLabel *sceneStatus_, *imageStatus_;
    QTableWidget *commands_;
    QGraphicsView *view_;
    QGraphicsScene *canvas_;
    QTabWidget *catalogTabs_;
    QVector<QGraphicsPixmapItem *> layerItems_;
    BackgroundEdit backgroundEdit_;
    QMap<int, QVector<BackgroundChoice>> backgroundOptions_;
    QComboBox *backgroundChoice_ = nullptr;
    QPushButton *backgroundApply_ = nullptr, *backgroundRestore_ = nullptr;
    QLabel *backgroundHelp_ = nullptr;
};
} // namespace lordly
