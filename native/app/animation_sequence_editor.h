#pragma once
#include "engine/project.h"
#include <QWidget>
#include <QSet>
#include <functional>
class QComboBox;
class QLabel;
class QSpinBox;
class QTableWidget;
class QUndoStack;
class QPushButton;
class QListWidget;
class QCheckBox;
class QSplitter;
class QAction;
namespace lordly {
class ActorPoseEditor;
class AnimationSequenceEditor : public QWidget {
    Q_OBJECT
  public:
    AnimationSequenceEditor(Project *, QUndoStack *, std::function<void()> changed,
                            QWidget *parent = nullptr);
    void importImage(const QString &);
    void copyToLibrary(bool selectedFrame = false);
    void importSequence(const SpriteAsset &);
    void copySequence(int sourceClass, int sourceRoute, int sourcePose, bool controls = true);
    void copyFrame(int sourceClass, int sourceRoute, int sourcePose, int sourceRecord, bool duration);
    void translateFrames(const QMap<int, QSet<int>> &, QPoint, int layer = -1, bool sceneSpace = false);
    void setContext(int classId, int flags, int pose);
    void setGuided(bool);
    QWidget *stageHeaderHost() const { return stageHeaderHost_; }
    void setInspectorWidget(QWidget *inspector);
    void assignAnimation(int action, bool blocked, int pose);
    void applyReplacement(const Project &candidate, const QString &label = "Replace combat animation") { publish(candidate, label); }
    void moveVisibleFrame(int from, int to);
    void exportFrame(const QString &path) const;
    enum class AnimationExport { AnimatedPng, FramesZip, Webm };
    bool exportAnimation(const QString &path, AnimationExport);
    bool exportWebm(const QString &path);
    void setSelectedFrameTicks(int ticks);
    void setSyncIdleVariations(bool value) { syncIdleVariations_ = value; }

  signals:
    void frameStateChanged(int totalFrames, int selectedCount, int currentTicks);

  private:
    void refresh();
    void selectRecord();
    void editLayers();
    void editSprite();
    void chooseSource(bool compare, int destinationRecord = -1, bool duration = false);
    void chooseTranslation();
    void prepareImage(const QImage &);
    void guarded(const std::function<void()> &);
    void apply(AnimationSequences, const QString &);
    void publish(const Project &, const QString &);
    void refreshAssignments();
    void edit(const QString &, const std::function<void(PoseBank &, int, int)> &);
    AnimationSequences editableSequences();
    void buildFrameWorkspace();
    void chooseFrameExport();
    void chooseAnimationExport(AnimationExport);
    void chooseFrameSource(bool replace);
    void refreshFrames();
    void selectVisibleFrames();
    void updateFrameTools();
    void changeFrameDuration(int state, int record, int ticks);
    void duplicateVisibleFrames();
    void removeVisibleFrames();
    void moveFrameArtwork(QPoint, int layer = -1);
    QSet<int> selectedFrameRecords() const;
    QVector<QPair<int, int>> selectedFrameLocations() const;
    QPair<int, int> currentFrameLocation() const;
    int selectedClass() const;
    int owner(int classId) const;
    AnimationDescriptor descriptor() const;
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    bool refreshing_ = false;
    int preferredPose_ = 40;
    QComboBox *classes_ = nullptr, *routes_ = nullptr, *poses_ = nullptr;
    QComboBox *library_ = nullptr;
    QComboBox *actions_ = nullptr, *attackModes_ = nullptr;
    QLabel *assignmentSummary_ = nullptr;
    QSpinBox *libraryFrame_ = nullptr;
    QTableWidget *records_ = nullptr;
    QSpinBox *frame_ = nullptr, *ticks_ = nullptr;
    QLabel *notice_ = nullptr, *summary_ = nullptr;
    QWidget *edits_ = nullptr;
    QPushButton *create_ = nullptr, *remove_ = nullptr;
    ActorPoseEditor *preview_ = nullptr;
    QVector<QWidget *> advanced_;
    QWidget *assignmentControls_ = nullptr;
    bool guided_ = false, durationEdit_ = false, syncIdleVariations_ = false;
    QWidget *rawWorkspace_ = nullptr, *frameWorkspace_ = nullptr, *frameTools_ = nullptr;
    QWidget *framePreviewHost_ = nullptr, *stageHeaderHost_ = nullptr;
    QSplitter *rawSplit_ = nullptr, *stageSplit_ = nullptr;
    QListWidget *frames_ = nullptr;
    QLabel *frameHeading_ = nullptr, *frameSelection_ = nullptr, *frameStatus_ = nullptr;
    QLabel *emptyPreview_ = nullptr;
    QCheckBox *onion_ = nullptr;
    QPushButton *paint_ = nullptr, *exportButton_ = nullptr;
    QAction *earlier_ = nullptr, *later_ = nullptr, *layersButton_ = nullptr;
    QString frameContext_;
    int pendingRecord_ = -1;
    int pendingState_ = -1;
};
} // namespace lordly
