#include "app/effect_canvas.h"
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <algorithm>
namespace lordly {
EffectCanvas::EffectCanvas() {
    setMinimumSize(360, 300);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}
QRectF EffectCanvas::scene() const {
    const double scale = std::max(.1, std::min((width() - 24) / 320.0, (height() - 24) / 240.0));
    return {(width() - 320 * scale) / 2, (height() - 240 * scale) / 2, 320 * scale, 240 * scale};
}
static QString shortPieceLabel(const QString &name, int index) {
    const auto trimmed = name.section("·", 0, 0).trimmed();
    return trimmed.isEmpty() ? QString("Piece %1").arg(index + 1) : trimmed;
}
void EffectCanvas::drawGhostPiece(QPainter &p, const EffectPiece &piece, bool atEnd) const {
    if (piece.artwork.frames.isEmpty())
        return;
    const int frame = atEnd ? int(piece.artwork.frames.size()) - 1 : 0;
    const auto pixels = piece.artwork.composite(frame);
    if (pixels.isNull())
        return;
    const QPoint pt = atEnd ? piece.to : piece.from;
    const double sc = (atEnd ? piece.toScale : piece.fromScale) / 100.0;
    const double ang = atEnd ? piece.toAngle : piece.fromAngle;
    p.save();
    p.setClipRect(QRectF(160 - model.size.width() / 2.0, 120 - model.size.height() / 2.0,
                         model.size.width(), model.size.height()),
                  Qt::IntersectClip);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.translate(160.0 + pt.x(), 120.0 + pt.y());
    p.rotate(ang);
    p.scale(sc, sc);
    p.setOpacity(0.32);
    p.drawImage(QPointF(-pixels.width() / 2.0, -pixels.height() / 2.0), pixels);
    p.restore();
}
void EffectCanvas::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor("#1d2027"));
    const auto r = scene();
    const auto scale = r.width() / 320;
    p.translate(r.topLeft());
    p.scale(scale, scale);
    p.setClipRect(QRectF(0, 0, 320, 240));
    for (int y = 0; y < 240; y += 8)
        for (int x = 0; x < 320; x += 8)
            p.fillRect(x, y, 8, 8, ((x / 8 + y / 8) & 1) ? QColor("#303641") : QColor("#242932"));
    p.setPen(QColor("#e7d8bd"));
    p.drawText(QPoint(8, 16), model.placement == 1   ? "Origin: each affected unit"
                              : model.placement == 2 ? "Origin: caster"
                              : model.placement == 3 ? "Origin: target squad centre"
                                                     : "Origin: screen centre");
    if (!playing && showOtherPieces) {
        for (int i = 0; i < model.pieces.size(); ++i) {
            if (i == selected)
                continue;
            const auto &other = model.pieces[i];
            if (tick < other.start || tick >= other.start + other.duration)
                drawGhostPiece(p, other, end && other.duration > 1);
        }
    }
    p.drawImage(QPointF(160 - model.size.width() / 2.0, 120 - model.size.height() / 2.0),
                model.render(tick));
    p.setPen(QPen(QColor("#a5a5aa"), .8, Qt::DashLine));
    p.drawRect(QRectF(160 - model.size.width() / 2.0, 120 - model.size.height() / 2.0,
                      model.size.width(), model.size.height()));

    if (playing)
        return;
    p.setFont(QFont("Segoe UI", 8));
    for (int i = 0; i < model.pieces.size(); ++i) {
        const bool active = i == selected;
        if (!active && !showOtherPieces)
            continue;
        const auto &piece = model.pieces[i];
        p.setPen(QPen(QColor(active ? "#ffca68" : "#7cc4ff"), active ? 1.2 : 1,
                      active ? Qt::SolidLine : Qt::DashLine));
        p.drawLine(QPoint(160, 120) + piece.from, QPoint(160, 120) + piece.to);
    }
    auto pins = markers();
    std::stable_partition(pins.begin(), pins.end(), [](const Marker &pin) { return pin.selected; });
    QVector<QRect> labels;
    for (const auto &marker : pins) {
        const auto pt = marker.point + QPoint(160, 120);
        const QColor color(marker.selected ? "#ffca68" : "#7cc4ff");
        p.setPen(color);
        p.setBrush(color);
        p.drawEllipse(pt, 3, 3);
        const auto label = p.fontMetrics().elidedText(marker.label, Qt::ElideRight, 138);
        const auto size = p.fontMetrics().size(Qt::TextSingleLine, label) + QSize(5, 2);
        const int left = pt.x() - size.width() - 4, right = pt.x() + 4;
        const int top = pt.y() - size.height() - 3, bottom = pt.y() + 3;
        for (QPoint origin :
             {QPoint(right, top), QPoint(left, top), QPoint(right, bottom), QPoint(left, bottom)}) {
            const QRect box(origin, size);
            if (!QRect(0, 0, 320, 240).contains(box) ||
                std::any_of(labels.cbegin(), labels.cend(),
                            [&](QRect other) { return box.intersects(other); }))
                continue;
            labels.append(box);
            p.fillRect(box, QColor(29, 32, 39, 200));
            p.drawText(box, Qt::AlignCenter, label);
            break;
        }
        if (marker.selected && marker.details.size() > 1) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor("#6be6ff"), 1));
            p.drawEllipse(pt, 6, 6);
        }
    }
}
QVector<EffectCanvas::Marker> EffectCanvas::markers() const {
    QVector<Marker> result;
    if (playing)
        return result;
    QHash<QPoint, int> at;
    for (int i = 0; i < model.pieces.size(); ++i) {
        if (i != selected && !showOtherPieces)
            continue;
        const auto &piece = model.pieces[i];
        for (bool finish : {false, true}) {
            const auto pt = finish ? piece.to : piece.from;
            if (!at.contains(pt)) {
                at.insert(pt, result.size());
                result.append(Marker{pt});
            }
            auto &marker = result[at.value(pt)];
            const QString endpoint = finish ? "End" : "Start";
            const auto name = shortPieceLabel(piece.name, i);
            marker.details << QString("%1 · %2 · tick %3")
                                  .arg(name, endpoint)
                                  .arg(piece.start + (finish ? piece.duration - 1 : 0));
            if (i == selected || marker.label.isEmpty()) {
                marker.selected = i == selected;
                marker.label = (i == selected ? QString() : name + " ") +
                               (piece.from == piece.to ? "Start/End" : endpoint);
            }
        }
    }
    for (auto &marker : result)
        if (marker.details.size() > 1 && !marker.label.endsWith("Start/End"))
            marker.label += QString(" (+%1)").arg(marker.details.size() - 1);
    return result;
}
bool EffectCanvas::event(QEvent *event) {
    if (event->type() == QEvent::ToolTip) {
        auto help = static_cast<QHelpEvent *>(event);
        const auto r = scene();
        const QPointF pt = (help->pos() - r.topLeft()) / (r.width() / 320) - QPointF(160, 120);
        for (const auto &marker : markers()) {
            if (QLineF(pt, marker.point).length() <= 8) {
                QToolTip::showText(help->globalPos(), marker.details.join("\n"), this);
                return true;
            }
        }
        QToolTip::hideText();
    }
    return QWidget::event(event);
}
void EffectCanvas::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton || selected < 0 || selected >= model.pieces.size() ||
        !scene().contains(e->position()))
        return;
    if (startDrag)
        startDrag();
    moveBoth_ = !end && model.pieces[selected].from == model.pieces[selected].to;
    dragging_ = true;
    drag(e->position(), e->modifiers());
}
void EffectCanvas::mouseMoveEvent(QMouseEvent *e) {
    if (dragging_)
        drag(e->position(), e->modifiers());
}
void EffectCanvas::mouseReleaseEvent(QMouseEvent *e) {
    if (!dragging_ || e->button() != Qt::LeftButton)
        return;
    drag(e->position(), e->modifiers());
    dragging_ = false;
    if (moved)
        moved(end ? model.pieces[selected].to : model.pieces[selected].from);
}

void EffectCanvas::drag(QPointF at, Qt::KeyboardModifiers mods) {
    const auto r = scene();
    const auto point = (at - r.topLeft()) / (r.width() / 320);
    QPoint value(std::clamp(qRound(point.x()) - 160, -512, 512),
                 std::clamp(qRound(point.y()) - 120, -512, 512));
    if (!(mods & Qt::ShiftModifier) && selected >= 0 && selected < model.pieces.size()) {
        int bestDist2 = 37; // Snap within 6 canvas pixels (6^2 = 36).
        QPoint best = value;
        auto consider = [&](QPoint candidate) {
            const int dx = value.x() - candidate.x();
            const int dy = value.y() - candidate.y();
            const int d2 = dx * dx + dy * dy;
            if (d2 < bestDist2) {
                bestDist2 = d2;
                best = candidate;
            }
        };
        consider(QPoint(0, 0));
        if (!moveBoth_)
            consider(end ? model.pieces[selected].from : model.pieces[selected].to);
        for (int i = 0; i < model.pieces.size(); ++i) {
            if (i == selected)
                continue;
            consider(model.pieces[i].from);
            consider(model.pieces[i].to);
        }
        value = best;
    }
    if (end)
        model.pieces[selected].to = value;
    else {
        if (moveBoth_)
            model.pieces[selected].to = value;
        model.pieces[selected].from = value;
    }
    if (draggingEndpoints)
        draggingEndpoints(model.pieces[selected].from, model.pieces[selected].to);
    update();
}
} // namespace lordly
