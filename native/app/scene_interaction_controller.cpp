#include "app/scene_interaction_controller.h"
#include "app/scene_frame_renderer.h"
#include "app/scene_selection_controller.h"
#include "engine/scene_actions.h"
#include <QApplication>
#include <QComboBox>
#include <QGraphicsRectItem>
#include <QGraphicsView>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <bit>
#include <cmath>
namespace lordly {
namespace {
class StageView final : public QGraphicsView {
  public:
    using QGraphicsView::QGraphicsView;
    void aim(std::optional<QPointF> from = {}, std::optional<QPointF> to = {}) {
        from_ = from;
        to_ = to;
        viewport()->update();
    }

  protected:
    void drawForeground(QPainter *painter, const QRectF &) override {
        if (!to_)
            return;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        for (const auto color : {QColor("#21190e"), QColor("#fff2a8")}) {
            QPen pen(color, color.lightness() < 100 ? 4 : 2);
            pen.setCosmetic(true);
            painter->setPen(pen);
            if (from_)
                painter->drawLine(*from_, *to_);
            painter->drawEllipse(*to_, 4, 4);
        }
        painter->restore();
    }

  private:
    std::optional<QPointF> from_, to_;
};
} // namespace

SceneInteractionController::SceneInteractionController(ScenePreviewSession &session,
                                                       SceneFrameRenderer &renderer)
    : session_(session), renderer_(renderer) {}

void SceneInteractionController::build(QVBoxLayout *layout) {
    canvas_ = new QGraphicsScene(this);
    view_ = new StageView(canvas_);
    view_->viewport()->setMouseTracking(true);
    view_->setObjectName("sceneCanvas");
    view_->installEventFilter(this);
    view_->viewport()->installEventFilter(this);
    view_->setToolTip("Click an Actor or sprite to select it; drag to place or move it. "
                      "Double-click to find its action. Drag empty space to pan.");
    view_->setBackgroundBrush(QColor("#252931"));
    view_->setDragMode(QGraphicsView::ScrollHandDrag);
    layout->addWidget(view_, 1);
    auto actors = new QHBoxLayout;

    liveObjects_ = new QComboBox;
    liveObjects_->setObjectName("sceneLiveActors");
    liveObjects_->setMinimumContentsLength(10);
    liveObjects_->setPlaceholderText("No cast on stage");
    liveObjects_->setToolTip(
        "Select an actor or sprite present at this update. Play or step to see later entrances.");
    actors->addWidget(liveObjects_);
    objectState_ = new QLabel("No active Actors");
    objectState_->setObjectName("sceneActorState");
    objectState_->setWordWrap(true);
    actors->addWidget(objectState_, 1);
    findObject_ = new QPushButton("Find Actor action");
    findObject_->setObjectName("sceneFindActorAction");
    findObject_->setToolTip("Find the selected slot's placement or first supported action in the "
                            "current script. Conditions may give a slot more than one action.");
    findObject_->setEnabled(false);
    findObject_->hide();
    actors->addWidget(findObject_);
    layout->addLayout(actors);
    auto placement = new QHBoxLayout;
    placementHelp_ = new QLabel;
    placementHelp_->setObjectName("scenePlacementHelp");
    placementHelp_->setWordWrap(true);
    placement->addWidget(placementHelp_, 1);
    cancelPlacement_ = new QPushButton("Cancel positioning");
    cancelPlacement_->setObjectName("sceneCancelPosition");
    cancelPlacement_->hide();
    placement->addWidget(cancelPlacement_);
    layout->addLayout(placement);
    connect(cancelPlacement_, &QPushButton::clicked, this,
            &SceneInteractionController::cancelPositionPick);
    connect(liveObjects_, &QComboBox::currentIndexChanged, this, [this] {
        if (selectionController_ && !selectionController_->canChange()) {
            const QSignalBlocker block(liveObjects_);
            presentObjects();
            return;
        }
        if (placingCast_)
            cancelPositionPick();
        if (liveObjects_->currentIndex() >= 0)
            selectedObject_ = {SceneObjectKind(liveObjects_->currentData(Qt::UserRole + 1).toInt()),
                               liveObjects_->currentData().toInt()};
        presentSelectedObject();
    });
    connect(findObject_, &QPushButton::clicked, this, [this] {
        if (!session_.current || liveObjects_->currentIndex() < 0)
            return;
        emit pauseRequested();
        findSelectedAction();
    });
}
void SceneInteractionController::resetCast(bool clearSelection) {
    if (clearSelection)
        selectedObject_ = {};
    castNames_.clear();
    confirmedNamedSlots_.clear();
    try {
        const auto cast =
            SceneActions::discoverCast(session_.rom, session_.currentProgram,
                                       session_.dialogues ? &*session_.dialogues : nullptr);
        for (const auto &m : cast) {
            castNames_.insert(m.slot, m.displayName);
            if (m.hasWindowPreset && objectNavigationEnabled_)
                confirmedNamedSlots_.insert(m.slot);
        }
        // Renumbering or removing an actor invalidates the old selection.
        // Preserve selections for actors that simply enter later in this script.
        if (selectedObject_.kind == SceneObjectKind::Actor &&
            !castNames_.contains(selectedObject_.slot))
            selectedObject_ = {};
    } catch (const std::exception &) {
    }
}
void SceneInteractionController::fitStage() {
    view_->fitInView(canvas_->sceneRect(), Qt::KeepAspectRatio);
}
QImage SceneInteractionController::presentFrame() {
    selectionOutline_ = nullptr;
    return SceneFrameRenderer::present(*canvas_, session_.current ? &*session_.current : nullptr);
}

void SceneInteractionController::preparePlacementFrame() {
    if (session_.current && session_.tick == 0 && !session_.preparing &&
        !session_.current->stopped) {
        // The opening commands install the camera used to draw newly created cast members.
        emit pauseRequested();
        emit stepRequested();
    }
}
void SceneInteractionController::armAssetPlacement(bool sprite, int bank, int animation, int facing,
                                                   int variant) {
    preparePlacementFrame();
    if (!session_.current || session_.preparing ||
        (session_.current->playback.director().selector() != session_.selector ||
         session_.current->playback.director().isContinuation())) {
        showEditFeedback(session_.preparing ? "Wait for the scene to finish loading."
                                            : "Open the scene currently playing to edit its cast.");
        return;
    }
    emit pauseRequested();
    cancelPositionPick();
    assetSprite_ = sprite;
    assetBank_ = bank;
    assetAnimation_ = animation;
    assetFacing_ = facing;
    assetVariant_ = variant;
    placementHelp_->setText(
        QString("Click the stage to place the %1.").arg(sprite ? "sprite" : "actor"));
    placementHelp_->show();
    cancelPlacement_->show();
    view_->viewport()->setCursor(Qt::CrossCursor);
    view_->setFocus();
}
void SceneInteractionController::clearAssetPlacement() {
    cancelPositionPick();
}
void SceneInteractionController::pauseForEditing() {
    if (!session_.preparing)
        emit pauseRequested();
    cancelPositionPick();
}
void SceneInteractionController::showEditFeedback(const QString &message) {
    placementHelp_->setText(message);
}
void SceneInteractionController::selectCastMember(bool sprite, int slot) {
    if (selectionController_ && !selectionController_->canChange())
        return;
    selectedObject_ = {sprite ? SceneObjectKind::Sprite : SceneObjectKind::Actor, slot};
    presentObjects();
}
QPointF SceneInteractionController::selectedOrigin() const {
    if (!session_.current || selectedObjectRecord().isEmpty())
        throw Error("Select an actor or sprite on stage.");
    const auto &playback = session_.current->playback;
    const int slot = selectedObject_.slot;
    if (selectedObject_.kind == SceneObjectKind::Sprite) {
        const auto record = selectedObjectRecord();
        return spriteScreenPosition(
            *session_.current, slot,
            {double(qint32(u32(record, 0x24))), double(-qint64(qint32(u32(record, 0x28)))), 0});
    }
    const auto &actor = playback.actors().actor(slot)->pose().actor().position;
    return playback.actors().projectPosition(slot, {actor.x, actor.y, actor.z}, playback.cameras(),
                                             playback.transforms(), playback.lighting(),
                                             &playback.projection());
}
void SceneInteractionController::beginCastPlacement(bool move) {
    pauseForEditing();
    preparePlacementFrame();
    if (!session_.current || session_.preparing || selectedObjectRecord().isEmpty() ||
        (session_.current->playback.director().selector() != session_.selector ||
         session_.current->playback.director().isContinuation())) {
        showEditFeedback("Play or step to a cast member in the selected scene first.");
        return;
    }
    if (move) {
        try {
            aimOrigin_ = selectedOrigin();
        } catch (const std::exception &e) {
            showEditFeedback(QString::fromUtf8(e.what()));
            return;
        }
    }
    placingCast_ = true;
    movingCast_ = move;
    castTarget_ = selectedObject_;
    placementHelp_->setText(
        move ? tr("Click the destination for %1.").arg(liveObjects_->currentText())
             : tr("Click where %1 should stand.").arg(liveObjects_->currentText()));
    cancelPlacement_->show();
    view_->viewport()->setCursor(Qt::CrossCursor);
    view_->setFocus();
}
QPointF SceneInteractionController::spriteScreenPosition(const Snapshot &s, int slot,
                                                         SceneVector position) const {
    const auto sprite = s.playback.sprites().sprite(slot);
    if (!sprite)
        throw Error("Select a visible sprite.");
    const auto record = sprite->record();
    const auto parent = session_.mode == 0
                            ? s.playback.transforms().layerMatrix(u8(record, 0x4a))
                            : SceneWorldDrawing::modelMatrix(s.playback.projection());
    const auto camera = session_.mode == 0
                            ? s.playback.cameras().actor()
                            : SceneCamera::orthographic(SceneWorldDrawing::clipMatrix());
    SceneSpriteDraw draw;
    draw.slot = slot;
    draw.x = float(position.x);
    draw.y = float(-position.y);
    draw.scale = 1;
    return camera.projectPackedOrigin(SpriteMatrices::prepare(session_.rom, draw, parent).combined)
        .screen;
}
SceneVector SceneInteractionController::spritePositionAt(const Snapshot &s, int slot,
                                                         QPointF screen) const {
    const auto record = s.playback.sprites().sprite(slot)->record();
    SceneVector p{double(qint32(u32(record, 0x24))), double(-qint32(u32(record, 0x28))), 0};
    for (int i = 0; i < 12; ++i) {
        const auto a = spriteScreenPosition(s, slot, p), error = screen - a;
        if (std::hypot(error.x(), error.y()) < .1)
            return p;
        const auto x = spriteScreenPosition(s, slot, p + SceneVector{1, 0, 0}) - a,
                   y = spriteScreenPosition(s, slot, p + SceneVector{0, 1, 0}) - a;
        const auto det = x.x() * y.y() - x.y() * y.x();
        if (std::abs(det) < 1e-8)
            throw Error("This camera cannot resolve the sprite plane.");
        p.x += (error.x() * y.y() - error.y() * y.x()) / det;
        p.y += (x.x() * error.y() - x.y() * error.x()) / det;
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || std::abs(p.x) > 32767 ||
            std::abs(p.y) > 32767)
            throw Error("Sprite position exceeds the scene range.");
    }
    throw Error("The sprite position could not be resolved.");
}
bool SceneInteractionController::eventFilter(QObject *object, QEvent *event) {
    if (positioning() && event->type() == QEvent::KeyPress &&
        static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
        const bool wasDragging = draggingActor_ >= 0;
        cancelPositionPick();
        if (wasDragging)
            emit redrawRequested();
        return true;
    }
    if (object == view_->viewport()) {
        if (assetBank_ >= 0 || placingCast_) {
            auto stage = static_cast<StageView *>(view_);
            if (event->type() == QEvent::Leave)
                stage->aim();
            if (event->type() == QEvent::MouseMove) {
                auto point =
                    view_->mapToScene(static_cast<QMouseEvent *>(event)->position().toPoint());
                if (QRectF(0, 0, 320, 240).contains(point))
                    stage->aim(aimOrigin_, point);
                else
                    stage->aim();
                return true;
            }
        }
        if (assetBank_ >= 0 && handleAsset(event))
            return true;
        if (draggingActor_ >= 0 && handleDrag(event))
            return true;
        if ((placementCommand_ >= 0 || placingCast_) && handlePositionPick(event))
            return true;
        if (handleSelection(event))
            return true;
    }
    if (object == view_) {
        if (event->type() == QEvent::Resize)
            QTimer::singleShot(0, this, &SceneInteractionController::fitStage);
        if (event->type() == QEvent::FocusOut)
            emit imageInput({});
        if (session_.current &&
            (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease))
            return handleKey(static_cast<QKeyEvent *>(event));
    }
    return QObject::eventFilter(object, event);
}

bool SceneInteractionController::handleAsset(QEvent *event) {
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease) {
        if (event->type() == QEvent::MouseButtonPress)
            return true;
        const auto mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() != Qt::LeftButton)
            return true;
        try {
            if (!session_.current || session_.preparing)
                throw Error("Wait for the scene to be ready before placing an object.");
            auto draft = *session_.current;
            const auto point = view_->mapToScene(mouse->position().toPoint());
            if (!QRectF(0, 0, 320, 240).contains(point))
                throw Error("Choose a point inside the scene.");
            QSet<quint32> occupied;
            for (int n = 0; n < (assetSprite_ ? 30 : 28); ++n)
                if (assetSprite_ ? draft.playback.sprites().sprite(n) != nullptr
                                 : draft.playback.actors().actor(n).has_value())
                    occupied.insert(n);
            const auto resource = session_.resources->entries().constFind(
                session_.resources->selectors()[session_.selector]);
            if (resource == session_.resources->entries().cend() ||
                draft.playback.director().isContinuation())
                throw Error("Return to the selected scene to add a cast member.");
            const auto &program = resource->program;
            const int slot = SceneActions::unusedObjectSlot(program, assetSprite_, occupied);
            int value = 0;
            SceneVector position;
            if (assetSprite_) {
                draft.playback.sprites().service(0x46,
                                                 {quint32(slot), quint32(assetBank_),
                                                  quint32(assetAnimation_), quint32(assetFacing_),
                                                  0, 0, 0, 100, quint32(assetVariant_)},
                                                 value);
                position = spritePositionAt(draft, slot, point);
            } else {
                draft.playback.actors().service(0x14,
                                                {quint32(slot), quint32(assetBank_),
                                                 quint32(assetAnimation_), quint32(assetFacing_), 0,
                                                 0, 0, 0, quint32(assetVariant_)},
                                                value);
                position = draft.playback.actors().positionAt(
                    slot, point, draft.playback.cameras(), draft.playback.transforms(),
                    draft.playback.lighting(), &draft.playback.projection());
            }
            const int bank = assetBank_;
            clearAssetPlacement();
            emit assetPlaced(assetSprite_, bank, assetAnimation_, assetFacing_, position,
                             assetVariant_, slot);
        } catch (const std::exception &e) {
            placementHelp_->setText(QString::fromUtf8(e.what()));
        }
        return true;
    }

    return false;
}
bool SceneInteractionController::handleDrag(QEvent *event) {
    if (event->type() == QEvent::MouseMove) {
        const auto mouse = static_cast<QMouseEvent *>(event);
        const auto point = view_->mapToScene(mouse->position().toPoint());
        if (selectionPress_ && (mouse->position().toPoint() - *selectionPress_).manhattanLength() <
                                   QApplication::startDragDistance())
            return true;
        try {
            const auto &playback = session_.current->playback;
            const auto position =
                draggingSprite_
                    ? spritePositionAt(*session_.current, draggingActor_,
                                       dragOrigin_ + point - dragPress_)
                    : playback.actors().positionAt(draggingActor_, dragOrigin_ + point - dragPress_,
                                                   playback.cameras(), playback.transforms(),
                                                   playback.lighting(), &playback.projection());
            if (!std::isfinite(position.x) || !std::isfinite(position.z) ||
                std::abs(position.x) > 2147483. || std::abs(position.z) > 2147483.)
                throw Error("Actor position exceeds game coordinates");
            auto draft = *session_.current;
            const auto x = quint32(qint32(std::round(position.x * 1000.)));
            const auto z = quint32(qint32(std::round(position.z * 1000.)));
            int value = 0;
            const auto startX = x == quint32(-1000) && z == quint32(-1000) ? quint32(-999) : x;
            if (draggingSprite_) {
                auto record = draft.playback.sprites().sprite(draggingActor_)->record();
                put32(record, 0x24, quint32(qint32(std::round(position.x))));
                put32(record, 0x28, quint32(-qint32(std::round(position.y))));
                draft.playback.sprites().supplyRecord(draggingActor_, record);
            } else
                draft.playback.actors().service(7, {quint32(draggingActor_), startX, z, x, z, 0, 0},
                                                value);
            renderer_.render(draft, false);
            dragPosition_ = position;
            selectionOutline_ = nullptr;
            SceneFrameRenderer::present(*canvas_, &draft);
            placementHelp_->setText(
                QString("%1 %2 · X %3 · %4 %5. Release to place; Escape cancels.")
                    .arg(draggingSprite_ ? "Sprite" : "Actor")
                    .arg(draggingActor_)
                    .arg(position.x, 0, 'f', 3)
                    .arg(draggingSprite_ ? "Y" : "Z")
                    .arg(draggingSprite_ ? position.y : position.z, 0, 'f', 3));
        } catch (const std::exception &e) {
            dragPosition_.reset();
            placementHelp_->setText(QString::fromUtf8(e.what()));
        }
        return true;
    }
    if (event->type() == QEvent::MouseButtonRelease) {
        const int slot = draggingActor_;
        const bool sprite = draggingSprite_;
        const auto position = dragPosition_;
        cancelPositionPick();
        emit redrawRequested();
        if (position) {
            if (sprite)
                emit spritePlacedAtPlayhead(slot, *position);
            else
                emit actorPlacedAtPlayhead(slot, *position);
        }
        return true;
    }

    return false;
}
bool SceneInteractionController::handlePositionPick(QEvent *event) {
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease) {
        const auto mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() != Qt::LeftButton)
            return true;
        if (event->type() == QEvent::MouseButtonPress)
            return true;
        try {
            const auto point = view_->mapToScene(mouse->position().toPoint());
            if (!QRectF(0, 0, 320, 240).contains(point))
                throw Error("Choose a point within the scene image.");
            const auto &playback = session_.current->playback;
            const bool cast = placingCast_;
            const bool sprite = cast && castTarget_.kind == SceneObjectKind::Sprite;
            const int slot = cast ? castTarget_.slot : placementSlot_;
            const auto position =
                sprite ? spritePositionAt(*session_.current, slot, point)
                       : playback.actors().positionAt(slot, point, playback.cameras(),
                                                      playback.transforms(), playback.lighting(),
                                                      &playback.projection());
            const int command = placementCommand_;
            cancelPositionPick();
            if (!cast)
                emit positionPicked(command, position);
            else
                emit castDestination(sprite, slot, position, movingCast_);
        } catch (const std::exception &e) {
            placementHelp_->setText(QString::fromUtf8(e.what()));
        }
        return true;
    }

    return false;
}
bool SceneInteractionController::handleSelection(QEvent *event) {
    if (event->type() == QEvent::MouseButtonPress) {
        const auto mouse = static_cast<QMouseEvent *>(event);
        selectionPress_ = mouse->button() == Qt::LeftButton && mouse->modifiers() == Qt::NoModifier
                              ? std::optional<QPoint>{mouse->position().toPoint()}
                              : std::nullopt;
        if (selectionPress_ && objectNavigationEnabled_ && session_.current &&
            !session_.preparing &&
            session_.current->playback.director().selector() == session_.selector) {
            const auto point = view_->mapToScene(*selectionPress_);
            const auto target = objectAt({qFloor(point.x()), qFloor(point.y())});
            if (target &&
                (target.kind == SceneObjectKind::Actor || target.kind == SceneObjectKind::Sprite)) {
                try {
                    const auto &playback = session_.current->playback;
                    draggingSprite_ = target.kind == SceneObjectKind::Sprite;
                    if (draggingSprite_) {
                        const auto r = playback.sprites().sprite(target.slot)->record();
                        dragOrigin_ = spriteScreenPosition(
                            *session_.current, target.slot,
                            {double(qint32(u32(r, 0x24))), double(-qint32(u32(r, 0x28))), 0});
                    } else {
                        const auto &origin =
                            playback.actors().actor(target.slot)->pose().actor().position;
                        dragOrigin_ = playback.actors().projectPosition(
                            target.slot, {origin.x, origin.y, origin.z}, playback.cameras(),
                            playback.transforms(), playback.lighting(), &playback.projection());
                    }
                    emit pauseRequested();
                    selectedObject_ = target;
                    presentObjects();
                    dragPress_ = point;
                    draggingActor_ = target.slot;
                    dragPosition_.reset();
                    view_->setDragMode(QGraphicsView::NoDrag);
                    view_->setFocus();
                    return true;
                } catch (const std::exception &e) {
                    placementHelp_->setText(QString::fromUtf8(e.what()));
                }
            }
        }
    } else if (event->type() == QEvent::MouseButtonRelease ||
               event->type() == QEvent::MouseButtonDblClick) {
        const auto mouse = static_cast<QMouseEvent *>(event);
        const bool doubleClick = event->type() == QEvent::MouseButtonDblClick;
        const bool click =
            doubleClick ||
            (selectionPress_ && (mouse->position().toPoint() - *selectionPress_).manhattanLength() <
                                    QApplication::startDragDistance());
        selectionPress_.reset();
        if (click && mouse->button() == Qt::LeftButton && mouse->modifiers() == Qt::NoModifier) {
            const auto point = view_->mapToScene(mouse->position().toPoint());
            const auto target = objectAt({qFloor(point.x()), qFloor(point.y())});
            if (target) {
                emit pauseRequested();
                selectedObject_ = target;
                presentObjects();
                if (doubleClick && objectNavigationEnabled_)
                    findSelectedAction();
            }
        }
    }

    return false;
}
bool SceneInteractionController::handleKey(QKeyEvent *key) {
    const bool pressed = key->type() == QEvent::KeyPress;
    if (pressed && (!session_.current->playback.panels().empty() || session_.hasDialogue() ||
                    session_.scriptInputControls)) {
        const bool confirmKey = key->key() == Qt::Key_A || key->key() == Qt::Key_Z ||
                                key->key() == Qt::Key_Space ||
                                ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) &&
                                 !session_.current->playback.skipArmed());
        const quint16 bit = confirmKey                   ? 0x8000
                            : key->key() == Qt::Key_B    ? 0x4000
                            : key->key() == Qt::Key_Up   ? 0x800
                            : key->key() == Qt::Key_Down ? 0x400
                                                         : 0;
        if (bit) {
            if (!key->isAutoRepeat())
                emit panelButton(bit);
            return true;
        }
    }
    if (pressed && session_.current->playback.skipArmed()) {
        if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
            if (!key->isAutoRepeat())
                emit skipRequested();
            return true;
        }
    }

    if (session_.current->playback.imageControlsEnabled()) {
        quint16 bit = 0;
        switch (key->key()) {
        case Qt::Key_Left:
            bit = 0x200;
            break;
        case Qt::Key_Right:
            bit = 0x100;
            break;
        case Qt::Key_Up:
            bit = 0x800;
            break;
        case Qt::Key_Down:
            bit = 0x400;
            break;
        case Qt::Key_Plus:
        case Qt::Key_Equal:
            bit = 8;
            break;
        case Qt::Key_Minus:
            bit = 4;
            break;
        }
        if (bit) {
            if (!key->isAutoRepeat())
                emit imageButton(bit, pressed);
            return true;
        }
    }

    return false;
}
void SceneInteractionController::setCastNames(SceneId id, const QMap<int, QString> &shortNames) {
    if (session_.sceneId != id)
        return;
    QMap<int, QString> next = castNames_;
    QSet<int> nextConfirmed = confirmedNamedSlots_;
    for (auto it = shortNames.cbegin(); it != shortNames.cend(); ++it) {
        if (it.value().isEmpty())
            continue;
        next.insert(it.key(), QString("%1 (Actor %2)").arg(it.value()).arg(it.key()));
        if (objectNavigationEnabled_)
            nextConfirmed.insert(it.key());
    }
    if (next != castNames_ || nextConfirmed != confirmedNamedSlots_) {
        castNames_ = std::move(next);
        confirmedNamedSlots_ = std::move(nextConfirmed);
        presentObjects();
    }
}
void SceneInteractionController::setObjectNavigationEnabled(bool enabled) {
    if (!enabled)
        cancelPositionPick();
    objectNavigationEnabled_ = enabled;
    placementHelp_->setMinimumHeight(enabled ? cancelPlacement_->sizeHint().height() : 0);
    findObject_->setVisible(enabled);
    presentSelectedObject();
}
void SceneInteractionController::cancelPositionPick() {
    assetBank_ = -1;
    placingCast_ = false;
    aimOrigin_.reset();
    static_cast<StageView *>(view_)->aim();
    draggingActor_ = -1;
    dragPosition_.reset();
    selectionPress_.reset();
    placementCommand_ = placementSlot_ = -1;
    placementHelp_->clear();
    cancelPlacement_->hide();
    view_->setDragMode(QGraphicsView::ScrollHandDrag);
    view_->viewport()->unsetCursor();
}
QByteArray SceneInteractionController::selectedObjectRecord() const {
    if (!session_.current || !selectedObject_)
        return {};
    if (selectedObject_.kind == SceneObjectKind::Sprite) {
        const auto sprite = session_.current->playback.sprites().sprite(selectedObject_.slot);
        return sprite ? sprite->record() : QByteArray{};
    }
    const auto actor = session_.current->playback.actors().actor(selectedObject_.slot);
    return actor ? actor->record() : QByteArray{};
}
void SceneInteractionController::beginPositionPick(int command, int slot) {
    cancelPositionPick();
    if (session_.preparing) {
        placementHelp_->setText(
            "Wait for the inherited scene to finish preparing before choosing a position.");
        return;
    }
    emit pauseRequested();
    try {
        if (!session_.current || !objectNavigationEnabled_)
            throw Error("Load an editable scene before choosing an Actor position.");
        if (!session_.current->playback.actors().actor(slot) && !session_.current->stopped)
            emit stepRequested();
        const auto &playback = session_.current->playback;
        if (playback.director().selector() != session_.selector)
            throw Error("Playback is in a different scene. Return to the selected scene before "
                        "positioning its Actors.");
        if (!playback.actors().actor(slot))
            throw Error("Play the scene until this Actor is present, then choose its position.");
        const auto origin = playback.actors().actor(slot)->pose().actor().position;
        playback.actors().projectPosition(slot, {origin.x, origin.y, origin.z}, playback.cameras(),
                                          playback.transforms(), playback.lighting(),
                                          &playback.projection());
        placementCommand_ = command;
        placementSlot_ = slot;
        selectedObject_ = {SceneObjectKind::Actor, slot};
        presentObjects();
        placementHelp_->setText(
            "Click or drag to the Actor's new origin. Its height stays unchanged. Escape cancels.");
        cancelPlacement_->show();
        view_->setDragMode(QGraphicsView::NoDrag);
        view_->viewport()->setCursor(Qt::CrossCursor);
        view_->setFocus();
    } catch (const std::exception &e) {
        placementHelp_->setText(QString::fromUtf8(e.what()));
    }
}
SceneSelectionTarget SceneInteractionController::objectAt(QPoint point) const {
    return session_.current && !session_.current->playback.display().black()
               ? session_.current->selection.objectAt(point)
               : SceneSelectionTarget{};
}
int SceneInteractionController::actorAt(QPoint point) const {
    const auto target = objectAt(point);
    return target.kind == SceneObjectKind::Actor ? target.slot : -1;
}
int SceneInteractionController::spriteAt(QPoint point) const {
    const auto target = objectAt(point);
    return target.kind == SceneObjectKind::Sprite ? target.slot : -1;
}
void SceneInteractionController::findSelectedAction() {
    if (!session_.current || !selectedObject_ || liveObjects_->currentIndex() < 0)
        return;
    const int selector = session_.current->playback.director().selector();
    if (selectedObject_.kind == SceneObjectKind::Actor)
        emit findActorAction(selector, selectedObject_.slot);
    else
        emit findSpriteAction(selector, selectedObject_.slot);
}
void SceneInteractionController::presentObjects() {
    QVector<SceneSelectionTarget> objects;
    if (session_.current) {
        for (int slot = 0; slot < 28; ++slot)
            if (session_.current->playback.actors().actor(slot))
                objects << SceneSelectionTarget{SceneObjectKind::Actor, slot};
        for (int slot = 0; slot < 30; ++slot)
            if (session_.current->playback.sprites().sprite(slot))
                objects << SceneSelectionTarget{SceneObjectKind::Sprite, slot};
    }
    auto formatObjectLabel = [&](const SceneSelectionTarget &object) {
        if (object.kind == SceneObjectKind::Actor && confirmedNamedSlots_.contains(object.slot) &&
            castNames_.contains(object.slot)) {
            return castNames_.value(object.slot);
        }
        return QString("%1 %2")
            .arg(object.kind == SceneObjectKind::Actor ? "Actor" : "Sprite")
            .arg(object.slot);
    };
    bool changed = liveObjects_->count() != objects.size();
    for (int row = 0; !changed && row < objects.size(); ++row)
        changed =
            liveObjects_->itemData(row).toInt() != objects[row].slot ||
            liveObjects_->itemData(row, Qt::UserRole + 1).toInt() != int(objects[row].kind) ||
            liveObjects_->itemText(row) != formatObjectLabel(objects[row]) ||
            liveObjects_->itemData(row, Qt::UserRole + 2).toString() !=
                (objects[row].kind == SceneObjectKind::Actor ? castNames_.value(objects[row].slot)
                                                             : QString{});
    const QSignalBlocker guard(liveObjects_);
    if (changed) {
        liveObjects_->clear();
        for (const auto &object : objects) {
            const QString label = formatObjectLabel(object);
            liveObjects_->addItem(label, object.slot);
            const int idx = liveObjects_->count() - 1;
            liveObjects_->setItemData(idx, int(object.kind), Qt::UserRole + 1);
            if (object.kind == SceneObjectKind::Actor && castNames_.contains(object.slot)) {
                liveObjects_->setItemData(idx, castNames_.value(object.slot), Qt::UserRole + 2);
                liveObjects_->setItemData(idx, castNames_.value(object.slot), Qt::ToolTipRole);
            }
        }
    }
    if (!selectedObject_ && !objects.isEmpty())
        selectedObject_ = objects.first();
    const int selected = int(objects.indexOf(selectedObject_));
    if (liveObjects_->currentIndex() != selected)
        liveObjects_->setCurrentIndex(selected);
    liveObjects_->setEnabled(!objects.isEmpty());
    presentSelectedObject();
    if (changed)
        QMetaObject::invokeMethod(liveObjects_, "currentIndexChanged",
                                  Q_ARG(int, liveObjects_->currentIndex()));
}
void SceneInteractionController::presentSelectedObject() {
    if (selectionController_)
        selectionController_->selectCast(selectedObject_);
    const int slot = liveObjects_->currentIndex() < 0 ? -1 : selectedObject_.slot;
    const bool actor = selectedObject_.kind == SceneObjectKind::Actor;
    const bool present = session_.current && slot >= 0 &&
                         (actor ? session_.current->playback.actors().actor(slot).has_value()
                                : session_.current->playback.sprites().sprite(slot) != nullptr);
    emit castEditable(present && objectNavigationEnabled_ && !session_.preparing &&
                      !session_.current->playback.director().isContinuation() &&
                      session_.current->playback.director().selector() == session_.selector);
    findObject_->setText(actor ? "Find Actor action" : "Find sprite action");
    findObject_->setEnabled(present && objectNavigationEnabled_ && !session_.preparing);
    presentSelectionOutline();
    if (!present) {
        objectState_->setText(!selectedObject_ ? "No active Actors or sprites"
                                               : QString("%1 %2 is not active at this step")
                                                     .arg(actor ? "Actor" : "Sprite")
                                                     .arg(selectedObject_.slot));
        return;
    }
    if (!actor) {
        const auto record = session_.current->playback.sprites().sprite(slot)->record();
        objectState_->setText(
            QString("Art bank %1 · Animation %2 · X %3 · Y %4 · Channel %5 · Scale %6%")
                .arg(qint32(u32(record, 0x30)))
                .arg(qint16(u16(record, 0x44)))
                .arg(qint32(u32(record, 0x24)))
                .arg(qint32(0U - u32(record, 0x28)))
                .arg(u8(record, 0x4a))
                .arg(qint16(u16(record, 0x48))));
        return;
    }
    const auto &instance = *session_.current->playback.actors().actor(slot);
    const auto record = instance.record();
    const auto source = qint32(u32(record, 0xe8)), owner = qint32(u32(record, 0xec));
    const auto kind = instance.pose().art().isBody()
                          ? QString("Class pair %1 / %2").arg(source).arg(owner)
                          : QString("Art bank %1").arg(source);
    objectState_->setText(QString("%1 · X %2 · Y %3 · Z %4")
                              .arg(kind)
                              .arg(std::bit_cast<float>(u32(record, 0x11c)), 0, 'f', 3)
                              .arg(std::bit_cast<float>(u32(record, 0x120)), 0, 'f', 3)
                              .arg(std::bit_cast<float>(u32(record, 0x124)), 0, 'f', 3));
}
void SceneInteractionController::presentSelectionOutline() {
    delete selectionOutline_;
    selectionOutline_ = nullptr;
    if (!session_.current || session_.current->playback.display().black() ||
        liveObjects_->currentIndex() < 0)
        return;
    const auto bounds = session_.current->selection.bounds(selectedObject_);
    if (bounds.isEmpty())
        return;
    QPen pen(QColor(selectedObject_.kind == SceneObjectKind::Actor ? "#54d6ff" : "#ffd166"));
    pen.setCosmetic(true);
    pen.setStyle(Qt::DashLine);
    selectionOutline_ = canvas_->addRect(bounds.adjusted(-1, -1, 1, 1), pen);
    selectionOutline_->setZValue(1);
    selectionOutline_->setAcceptedMouseButtons(Qt::NoButton);
}

} // namespace lordly
