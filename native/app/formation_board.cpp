#include "app/formation_board.h"
#include "engine/project.h"
#include <QApplication>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <cmath>
#include <algorithm>

namespace lordly {
namespace {
// Real buttons retain keyboard focus, activation and accessible names. The board
// paints their shared artwork in depth order; their masks follow the tile tops.
class BoardCell final : public QPushButton {
  public:
    using QPushButton::QPushButton;
  protected:
    void paintEvent(QPaintEvent *) override {}
};
}
FormationBoard::FormationBoard(Project *project, const QString &prefix, bool player,
                               QWidget *parent, int firstCellNumber)
    : QWidget(parent), project_(project), playerFormation_(player) {
    setObjectName(prefix + "Board");
    setFixedSize(sizeHint());
    setMouseTracking(true);
    try { board_ = ArmyArtwork::boardImage(project_->rom()); }
    catch (const std::exception &e) { artworkError_ = QString::fromUtf8(e.what()); }
    for (int i = 0; i < 9; ++i) {
        auto button = new BoardCell(this);
        button->setObjectName(prefix + QString::number(i + firstCellNumber));
        button->setCheckable(true);
        button->setMouseTracking(true);
        button->installEventFilter(this);
        connect(button, &QPushButton::toggled, this, qOverload<>(&QWidget::update));
        cells_[i] = button;
    }
    clearUnits();
    arrangeCells();
}
void FormationBoard::setPixelScale(int scale) {
    zoom_ = std::clamp(scale, 1, 6);
    setFixedSize(sizeHint());
    arrangeCells();
    update();
}
QPointF FormationBoard::origin() const { return {4.0 * zoom_, 20.0 * zoom_}; }
QPointF FormationBoard::foot(int cell) const {
    // Keep the accepted front-row foot offset on every tile. A separate native
    // sprite-grid projection left middle/rear units above this board's tile tops.
    return QPointF(cellCenter(cell)) + QPointF(-zoom_, zoom_);
}
QPolygonF FormationBoard::cellPolygon(int id) const {
    const auto center = QPointF(cellCenter(id));
    // Exclude the beveled risers and transparent corners from highlights and drops.
    return {center + QPointF(-13, -2) * zoom_, center + QPointF(4, -8) * zoom_,
            center + QPointF(13, 2) * zoom_, center + QPointF(-4, 8) * zoom_};
}
QPoint FormationBoard::cellCenter(int id) const {
    // Army Management uses the front-facing board for both player saves and
    // enemy editors. Stored cells 6..8 are the front row in both formats.
    const int display = id;
    return (origin() + QPointF(53 - 19*(display%3) + 10*(display/3),
                               13 + 6*(display%3) + 13*(display/3)) * zoom_).toPoint();
}
int FormationBoard::cellAt(QPoint p) const {
    for (int i = 0; i < 9; ++i)
        if (cellPolygon(i).containsPoint(p, Qt::OddEvenFill)) return i;
    return -1;
}
int FormationBoard::snapCellAt(QPoint p) const {
    const int exact = cellAt(p);
    if (exact >= 0)
        return exact;
    if (!rect().contains(p))
        return -1;
    int best = -1;
    double bestDist = 24.0 * zoom_;
    for (int i = 0; i < 9; ++i) {
        const QPointF d = QPointF(p) - QPointF(cellCenter(i));
        const double dist = std::hypot(d.x(), d.y());
        if (dist < bestDist) {
            bestDist = dist;
            best = i;
        }
    }
    return best;
}
QRectF FormationBoard::spriteRect(int cell) const {
    const auto size = sprites_[cell].size() * zoom_;
    return {foot(cell) - QPointF(size.width() / 2.0, size.height()), QSizeF(size)};
}
int FormationBoard::memberAt(QPoint p) const {
    int result = -1;
    for (int i = 0; i < 9; ++i) {
        if (!occupied_[i] || sprites_[i].isNull()) continue;
        const auto rect = spriteRect(i);
        const auto local = ((QPointF(p) - rect.topLeft()) / zoom_).toPoint();
        if (rect.contains(p) && sprites_[i].rect().contains(local) &&
            qAlpha(sprites_[i].pixel(local)) && (result < 0 || foot(i).y() > foot(result).y()))
            result = i;
    }
    return result;
}
void FormationBoard::arrangeCells() {
    for (int i = 0; i < 9; ++i) {
        const auto polygon = cellPolygon(i);
        const auto bounds = polygon.boundingRect().toAlignedRect();
        cells_[i]->setGeometry(bounds);
        cells_[i]->setMask(QRegion(polygon.translated(-bounds.topLeft()).toPolygon()));
    }
}
void FormationBoard::resizeEvent(QResizeEvent *) { arrangeCells(); }
void FormationBoard::clearUnits() {
    for (int i = 0; i < 9; ++i) {
        sprites_[i] = {}; occupied_[i] = false; conflicts_[i] = false; hints_[i].clear();
        cells_[i]->setIcon({}); cells_[i]->setChecked(false);
        cells_[i]->setText(QString("Cell %1 · Empty").arg(i + 1));
        cells_[i]->setAccessibleName(cells_[i]->text());
        cells_[i]->setToolTip(cells_[i]->text());
    }
}
void FormationBoard::setUnit(int cell, int classId, const QString &label, bool selected,
                            bool conflict, int currentClass) {
    if (cell < 0 || cell >= 9) return;
    occupied_[cell] = true; conflicts_[cell] = conflict;
    cells_[cell]->setText(label); cells_[cell]->setToolTip(label + QString("\nCell %1").arg(cell+1));
    cells_[cell]->setAccessibleName(QString("Cell %1 · %2").arg(cell + 1).arg(label));
    cells_[cell]->setChecked(selected);
    try {
        project_->loadArmyArtwork();
        const auto classes = project_->classData();
        if (classId < 0 || classId >= classes.entries().size()) throw Error("Class has no Army sprite route");
        const auto route = ArmyArtwork::characterRoute(classes, classId, currentClass);
        sprites_[cell] = project_->armyArtwork()->image(route.lane * 2, route.model);
        cells_[cell]->setIcon(QPixmap::fromImage(sprites_[cell]));
    } catch (const std::exception &e) {
        cells_[cell]->setToolTip(label + "\nArtwork unavailable: " + QString::fromUtf8(e.what()));
    }
}
void FormationBoard::setCellHint(int cell, const QString &hint) {
    if (cell < 0 || cell >= 9 || occupied_[cell]) return;
    hints_[cell] = hint;
    cells_[cell]->setToolTip(hint);
}
void FormationBoard::finishUpdate() { update(); }
QImage FormationBoard::overviewImage() {
    QImage result(size(), QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    overview_ = true;
    render(&result, {}, {}, QWidget::DrawChildren);
    overview_ = false;
    return result.copy(0, 3 * zoom_, width(), height()-9 * zoom_).scaledToWidth(208, Qt::FastTransformation);
}
QPolygonF FormationBoard::overviewCellPolygon(int cell) const {
    auto polygon = cellPolygon(cell);
    const qreal scale = 208.0 / width();
    for (auto &point : polygon)
        point = (point - QPointF(0, 3 * zoom_)) * scale;
    return polygon;
}
QImage FormationBoard::overviewHitMap() const {
    QImage result(size(), QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setPen(Qt::NoPen);
    for (int cell = 0; cell < 9; ++cell) {
        painter.setBrush(QColor(cell + 1, 0, 0));
        painter.drawPolygon(cellPolygon(cell));
    }
    std::array<int, 9> order{0, 1, 2, 3, 4, 5, 6, 7, 8};
    std::sort(order.begin(), order.end(), [this](int a, int b) { return foot(a).y() < foot(b).y(); });
    for (int cell : order) {
        if (sprites_[cell].isNull()) continue;
        auto mask = sprites_[cell].convertToFormat(QImage::Format_ARGB32);
        for (int y = 0; y < mask.height(); ++y)
            for (int x = 0; x < mask.width(); ++x)
                mask.setPixel(x, y, qAlpha(mask.pixel(x, y)) ? qRgb(cell + 1, 0, 0) : 0);
        painter.drawImage(spriteRect(cell), mask);
    }
    painter.end();
    return result.copy(0, 3 * zoom_, width(), height() - 9 * zoom_)
        .scaledToWidth(208, Qt::FastTransformation);
}
void FormationBoard::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    if (!board_.isNull()) p.drawImage(QRectF(origin(), QSizeF(board_.size() * zoom_)), board_);
    else {
        p.setPen(palette().color(QPalette::Text));
        p.drawText(QRect(0, 0, width(), 45), Qt::TextWordWrap, artworkError_);
        for (int i = 0; i < 9; ++i) {
            p.setBrush(i % 2 ? QColor("#283887") : QColor("#c9a149"));
            p.drawPolygon(cellPolygon(i));
        }
    }
    p.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < 9; ++i) {
        if (conflicts_[i] || cells_[i]->isChecked() || cells_[i]->hasFocus() || target_ == i) {
            const bool isSnapTarget = dragging_ && target_ == i;
            const auto color = conflicts_[i] ? QColor("#ff6040")
                               : isSnapTarget ? QColor("#ffe36e")
                                              : QColor("#fff291");
            p.setPen(QPen(color, isSnapTarget ? 3 : (target_ == i ? 3 : 2)));
            p.setBrush(QColor(color.red(), color.green(), color.blue(), isSnapTarget ? 85 : 35));
            p.drawPolygon(cellPolygon(i));
        }
        if (!hints_[i].isEmpty()) {
            p.setPen(QPen(QColor("#982018"), 2));
            const auto at = cellCenter(i);
            p.drawLine(at + QPoint(-5,-5), at + QPoint(5,5));
            p.drawLine(at + QPoint(5,-5), at + QPoint(-5,5));
        }
    }
    std::array<int,9> order{0,1,2,3,4,5,6,7,8};
    std::sort(order.begin(), order.end(), [this](int a,int b){return foot(a).y()<foot(b).y();});
    const bool showSwapGhost = dragging_ && pressed_ >= 0 && target_ >= 0 && target_ != pressed_ &&
                               occupied_[target_] && !sprites_[target_].isNull();
    for (int i : order) {
        if (dragging_ && i == pressed_) {
            if (showSwapGhost) {
                p.setOpacity(0.55);
                const auto swapSize = sprites_[target_].size() * zoom_;
                p.drawImage(QRectF(foot(pressed_) - QPointF(swapSize.width() / 2.0, swapSize.height()),
                                   swapSize),
                            sprites_[target_]);
                continue;
            }
            p.setOpacity(0.25);
        } else if (showSwapGhost && i == target_) {
            p.setOpacity(0.25);
        } else {
            p.setOpacity(cells_[i]->isEnabled() ? 1 : 0.55);
        }
        if (!sprites_[i].isNull()) p.drawImage(spriteRect(i), sprites_[i]);
        else if (occupied_[i]) {
            p.setPen(palette().color(QPalette::Text));
            p.drawText(QRectF(foot(i)-QPointF(12,30), QSizeF(24,24)), Qt::AlignCenter, "?");
        }
    }
    p.setOpacity(1);
    if (dragging_ && pressed_ >= 0 && !sprites_[pressed_].isNull()) {
        const auto size = sprites_[pressed_].size() * zoom_;
        if (target_ >= 0 && cells_[target_]->isEnabled()) {
            // Snap dragged unit cleanly onto the highlighted square with a subtle lift.
            const QPointF snapFoot = foot(target_) - QPointF(0, 2.0 * zoom_);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 75));
            p.drawEllipse(QPointF(foot(target_).x(), foot(target_).y() - zoom_), 6.0 * zoom_,
                          3.0 * zoom_);
            p.drawImage(QRectF(snapFoot - QPointF(size.width() / 2.0, size.height()), size),
                        sprites_[pressed_]);
        } else {
            p.drawImage(QRectF(pointerPosition_ + dragBaseOffset_ - QPoint(size.width()/2,size.height()), size),
                        sprites_[pressed_]);
        }
    }
    p.setPen(palette().color(QPalette::Text));
    if (!overview_)
        p.drawText(QRect(0, height()-23, width(), 23), Qt::AlignCenter,
                   playerFormation_ ? "Front · player squad (cells 7–9)" : "Front · enemy squad (cells 7–9)");
}
void FormationBoard::cancelDrag() {
    pressed_ = target_ = -1; dragging_ = false; unsetCursor(); update();
}
bool FormationBoard::pointerEvent(QEvent *event, QWidget *source) {
    if (event->type() != QEvent::MouseButtonPress && event->type() != QEvent::MouseMove &&
        event->type() != QEvent::MouseButtonRelease) return false;
    const auto mouse = static_cast<QMouseEvent *>(event);
    const auto point = source->mapTo(this, mouse->position().toPoint());
    if (event->type() == QEvent::MouseButtonPress && mouse->button() == Qt::LeftButton) {
        int cell = memberAt(point);
        if (cell < 0) cell = cellAt(point);
        if (cell < 0 || !cells_[cell]->isEnabled()) return true;
        pressed_ = cell; pressPosition_ = point; pointerPosition_ = point;
        dragBaseOffset_=foot(cell).toPoint()-point;
        cells_[cell]->setFocus(Qt::MouseFocusReason);
        emit cellPressed(cell);
        update();
        return true;
    }
    if (event->type() == QEvent::MouseMove) {
        const QPoint probe = pressed_ >= 0 ? point + dragBaseOffset_ : point;
        target_ = pressed_ >= 0 ? snapCellAt(probe) : cellAt(probe);
        if (pressed_ >= 0 && (mouse->buttons() & Qt::LeftButton)) {
            if (!dragging_ && occupied_[pressed_] &&
                (point-pressPosition_).manhattanLength() >= QApplication::startDragDistance()) {
                dragging_ = true;
                setCursor(Qt::ClosedHandCursor);
                emit cellDragStarted(pressed_);
            }
            pointerPosition_ = point;
            if (dragging_ && externalDragEnabled_ && !rect().contains(point)) {
                const int from = pressed_;
                cancelDrag();
                emit cellDraggedOutside(from);
                return true;
            }
        } else if (pressed_ < 0) {
            const int hoverUnit = memberAt(point);
            if (hoverUnit >= 0 && cells_[hoverUnit]->isEnabled())
                setCursor(Qt::OpenHandCursor);
            else
                unsetCursor();
        }
        update(); return true;
    }
    if (event->type() == QEvent::MouseButtonRelease && mouse->button() == Qt::LeftButton) {
        const int from = pressed_, to = snapCellAt(point+dragBaseOffset_);
        const bool dragged = dragging_;
        cancelDrag();
        if (from >= 0 && dragged && to >= 0 && cells_[to]->isEnabled()) emit cellMoved(from,to);
        else if (from >= 0 && !dragged && cells_[from]->isEnabled()) cells_[from]->click();
        return true;
    }
    return false;
}
bool FormationBoard::eventFilter(QObject *object, QEvent *event) {
    auto widget = qobject_cast<QWidget *>(object);
    if (widget && pointerEvent(event,widget)) return true;
    if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut) update();
    return QWidget::eventFilter(object,event);
}
bool FormationBoard::event(QEvent *event) {
    if (pointerEvent(event,this)) return true;
    if (event->type() == QEvent::Hide || event->type() == QEvent::WindowDeactivate) cancelDrag();
    if (event->type() == QEvent::Leave && pressed_ < 0) {target_=-1;update();}
    if (event->type() == QEvent::ToolTip) {
        auto help = static_cast<QHelpEvent *>(event);
        int cell = memberAt(help->pos());
        if (cell < 0) cell = cellAt(help->pos());
        if (cell >= 0) QToolTip::showText(help->globalPos(), cells_[cell]->toolTip(), this);
        return true;
    }
    return QWidget::event(event);
}
}
