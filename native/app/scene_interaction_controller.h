#pragma once
#include "app/scene_preview_session.h"
#include <QObject>
class QVBoxLayout;
class QLabel;
class QPushButton;
class QKeyEvent;
class QGraphicsView;
class QGraphicsScene;
class QGraphicsRectItem;
class QComboBox;

namespace lordly {
class SceneSelectionController;
class SceneInteractionController : public QObject {
    Q_OBJECT
    using Snapshot = ScenePreviewSession::Snapshot;

  public:
    SceneInteractionController(ScenePreviewSession &, SceneFrameRenderer &);
    void build(QVBoxLayout *);
    void fitStage();
    QImage presentFrame();
    void presentObjects();
    void cancelPositionPick();
    bool positioning() const {
        return placementCommand_ >= 0 || placingCast_ || assetBank_ >= 0 || draggingActor_ >= 0;
    }
    void resetCast(bool clearSelection);
    void setSelectionController(SceneSelectionController *controller) {
        selectionController_ = controller;
    }
    void setObjectNavigationEnabled(bool enabled);
    void beginPositionPick(int command, int slot);
    void armAssetPlacement(bool sprite, int bank, int animation, int facing, int variant = 0);
    void clearAssetPlacement();
    void beginCastPlacement(bool move);
    void selectCastMember(bool sprite, int slot);
    void pauseForEditing();
    void showEditFeedback(const QString &message);
    SceneSelectionTarget selectedObject() const {
        return selectedObject_;
    }
    QByteArray selectedObjectRecord() const;
    QPointF selectedOrigin() const;
    void setCastNames(SceneId id, const QMap<int, QString> &shortNames);
    int actorAt(QPoint) const;
    int spriteAt(QPoint) const;
    SceneSelectionTarget objectAt(QPoint) const;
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

    void pauseRequested();
    void stepRequested();
    void redrawRequested();
    void skipRequested();
    void panelButton(quint16);
    void imageButton(quint16, bool);
    void imageInput(LordlyImageInput);

  protected:
    bool eventFilter(QObject *, QEvent *) override;

  private:
    ScenePreviewSession &session_;
    SceneFrameRenderer &renderer_;
    SceneSelectionController *selectionController_ = nullptr;
    bool handleAsset(QEvent *);
    bool handleDrag(QEvent *);
    bool handlePositionPick(QEvent *);
    bool handleSelection(QEvent *);
    bool handleKey(QKeyEvent *);
    void presentSelectedObject();
    void presentSelectionOutline();
    QMap<int, QString> castNames_;
    QSet<int> confirmedNamedSlots_;
    QComboBox *liveObjects_;
    QLabel *objectState_;
    QPushButton *findObject_;
    SceneSelectionTarget selectedObject_;
    void findSelectedAction();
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
    QGraphicsScene *canvas_;
    QGraphicsRectItem *selectionOutline_ = nullptr;
    QGraphicsView *view_;
};
} // namespace lordly
