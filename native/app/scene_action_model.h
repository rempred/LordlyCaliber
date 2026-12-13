#pragma once
#include "engine/scene_insertion_planner.h"
#include "engine/scene_programs.h"
#include <QObject>
class QComboBox;
class QListWidget;
class QListWidgetItem;
class QColor;

namespace lordly {
class Project;
void markSceneItem(QListWidgetItem *, const QColor &, const QString &symbol);
class SceneActionModel : public QObject {
  public:
    static constexpr int kActionIndexRole = Qt::UserRole + 3;
    static constexpr int kBranchInsertRole = Qt::UserRole + 4;
    static constexpr int kSetupHeaderRole = Qt::UserRole + 5;
    static constexpr int kIsSetupItemRole = Qt::UserRole + 6;

    SceneActionModel(Project *project, QListWidget *list, QComboBox *position, QObject *parent)
        : QObject(parent), project_(project), list_(list), position_(position) {}
    void refresh(SceneId, int command, bool storyMode, bool technicalControls);
    void updateTimeline(SceneId, const QMap<int, int> &, int word, int tick);
    int selectedActionIndex() const;
    int findActor(int slot) const;
    int findSprite(int slot) const;
    bool selectCommand(int command);
    int rowForActionIndex(int action) const;
    int branchDestination() const;
    int selectedBranch() const;
    void followSelection(bool after, quint32 kind);
    void keepMoveBoundary(int command) { moveBoundary_ = command; }
    void toggleSetupCollapsed();
    QVector<SceneCastMember> effectiveCast(const DirectorProgram &) const;
    QVector<QPair<QString, int>> storyDestinations() const;
    QString destinationSummary(const SceneInsertionPlan &) const;
    QMap<int, QString> dialogueLabels, branchAnswers, castNames, branchLabels;
    QVector<SceneAction> actions_;
    QMap<int, int> commandTimes_;
    QMap<QPair<QString, int>, SceneCharacterPreset> slotCharacterPresets_;
    bool setupCollapsed_ = true;

  private:
    SceneId key_;
    Project *project_;
    QListWidget *list_;
    QComboBox *position_;
    int activeWord_ = -1, moveBoundary_ = -1, setupEnd_ = -1;
    QMap<int, int> branchEnds_, boundaryWords_;
};
} // namespace lordly
