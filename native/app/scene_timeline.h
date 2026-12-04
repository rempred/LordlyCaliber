#pragma once
#include "engine/scene_actions.h"
#include "engine/scene_programs.h"
#include <QGraphicsView>
class QGraphicsItemGroup;
class QGraphicsRectItem;
class QGraphicsLineItem;
class QGraphicsPolygonItem;
class QGraphicsSimpleTextItem;
namespace lordly {
// A projection of the native program and observed execution times. It never
// persists a second schedule that can disagree with the exported commands.
class SceneTimeline : public QGraphicsView {
    Q_OBJECT
  public:
    explicit SceneTimeline(QWidget *parent = nullptr);
    void setProgram(SceneId, const DirectorProgram &);
    void updatePlayback(SceneId, const QMap<int, int> &, int activeWord, int tick);
    void setWaitingForInput(SceneId, bool waiting);
    void selectCommand(int);
    void setDialogueLabels(SceneId, const QMap<int, QString> &, const QMap<int, QString> &);
    void setCastNames(SceneId, const QMap<int, QString> &);
  signals:
    void commandSelected(int);
    void commandActivated(int);
    void timeSelected(int);
  protected:
    void drawForeground(QPainter *, const QRectF &) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
  private:
    void rebuild();
    void syncPlayheadVisuals();
    SceneId id_;
    DirectorProgram program_;
    QMap<int, int> times_;
    QMap<int, QString> dialogueLabels_, branchAnswers_, castNames_;
    QVector<QPair<QRectF, QString>> trackLabels_;
    QGraphicsItemGroup *playhead_ = nullptr;
    QGraphicsRectItem *playheadHalo_ = nullptr;
    QGraphicsLineItem *playheadLine_ = nullptr;
    QGraphicsPolygonItem *playheadTip_ = nullptr;
    QGraphicsRectItem *playheadCap_ = nullptr;
    QGraphicsSimpleTextItem *playheadText_ = nullptr;
    int command_ = -1, tick_ = 0;
    int sceneHeight_ = 160;
    int pendingStartTick_ = 30;
    bool hasPendingClips_ = false;
    bool waitingForInput_ = false;
};
}
