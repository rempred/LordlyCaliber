#pragma once
#include "engine/scene_actions.h"
#include "engine/scene_programs.h"
#include <QGraphicsView>
class QLabel;
class QGraphicsItemGroup;
class QGraphicsRectItem;
class QGraphicsLineItem;
class QGraphicsPolygonItem;
class QGraphicsSimpleTextItem;
namespace lordly {
class SceneSelectionController;
// A projection of the native program and observed execution times. It never
// persists a second schedule that can disagree with the exported commands.
class SceneTimeline : public QGraphicsView {
    Q_OBJECT
  public:
    void setSelectionController(SceneSelectionController *controller) {
        selectionController_ = controller;
    }

    enum ItemRole { CommandRole = 0, AnchorXRole, ObservedRole, StackRole };
    explicit SceneTimeline(QWidget *parent = nullptr);
    void setProgram(SceneId, const DirectorProgram &);
    void updatePlayback(SceneId, const QMap<int, int> &, int activeWord, int tick);
    void setWaitingForInput(SceneId, bool waiting);
    void selectCommand(int);
    int selectedCommand() const {
        return command_;
    }
    void setDialogueLabels(SceneId, const QMap<int, QString> &, const QMap<int, QString> &);
    void setCastNames(SceneId, const QMap<int, QString> &);
    void zoomIn();
    void zoomOut();
    void fitToView();
    double pixelsPerTick() const {
        return pixelsPerTick_;
    }
    double sceneXForTick(int tick) const;
  signals:
    void commandSelected(int);
    void commandActivated(int);
    void timeSelected(int);
    void zoomChanged(double);

  protected:
    void resizeEvent(QResizeEvent *) override;
    void drawForeground(QPainter *, const QRectF &) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;

  private:
    SceneSelectionController *selectionController_ = nullptr;
    void rebuild();
    void layoutLegend();
    QGraphicsItem *actionAt(QPoint) const;
    QLabel *legend_;
    QSet<int> expandedStacks_;
    int activeWord_ = -1;
    void syncPlayheadVisuals();
    void setZoom(double next, bool userTriggered);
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
    int maxEstimatedTick_ = 120;
    int sceneHeight_ = 140;
    double pixelsPerTick_ = 1.5;
    bool userZoomed_ = false;
    bool waitingForInput_ = false;
};
} // namespace lordly
