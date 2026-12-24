#include "app/scenario_map_canvas.h"
#include <QKeyEvent>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <limits>

namespace lordly {

QImage mapIcon(const QImage &source, bool portrait) {
    if (source.isNull())
        return {};
    QImage result(32, 32, QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing);
    QPainterPath circle;
    circle.addEllipse(QRectF(1, 1, 30, 30));
    painter.setClipPath(circle);
    painter.fillRect(result.rect(), QColor("#1d1a16"));
    if (portrait) {
        const int side = std::min(source.width(), source.height());
        painter.drawImage(
            QRectF(1, 1, 30, 30), source,
            QRectF((source.width() - side) / 2., (source.height() - side) / 2., side, side));
    } else {
        const QSize size = source.size().scaled(24, 24, Qt::KeepAspectRatio);
        painter.drawImage(
            QRectF(QPointF((32 - size.width()) / 2., (32 - size.height()) / 2.), size), source);
    }
    return result;
}

MapCanvas::MapCanvas(QWidget *parent) : QWidget(parent) {
    setObjectName("scenarioMapCanvas");
    setMinimumSize(300, 300);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

void MapCanvas::cancelDrag() {
    if (drag_ >= 0 && drag_ < markers.size() && markers[drag_].kind == MapObject::Peak)
        setCursor(Qt::CrossCursor);
    drag_ = -1;
    dragging_ = false;
    movingPeak_ = false;
    panning_ = false;
    stroke.clear();
    boundaryCorner = -1;
}

void MapCanvas::resetView() {
    zoom_ = 1;
    pan_ = {};
    update();
}

QPointF MapCanvas::toPixel(QPointF p) const {
    const qreal side = std::max(1, std::min(width(), height()) - 72) * zoom_;
    return QPointF(width() / 2., height() / 2.) + pan_ + (p - QPointF(128, 128)) * side / 256.;
}

QPointF MapCanvas::fromPixel(QPointF p) const {
    const qreal side = std::max(1, std::min(width(), height()) - 72) * zoom_;
    return (p - QPointF(width() / 2., height() / 2.) - pan_) * 256. / side + QPointF(128, 128);
}

double MapCanvas::draggedHeight(int row, QPointF mouse) const {
    return std::clamp(markers[row].peak.height + (press_.y() - mouse.y()) / 24., 0., 8.);
}

QPointF MapCanvas::peakBasePixel(int row) const {
    const auto delta = movingPeak_ && row == drag_ && dragging_ ? mouse_ - press_ : QPointF();
    return toPixel(*markers[row].position) + delta;
}

QPointF MapCanvas::markerPixel(int row) const {
    const auto &m = markers[row];
    if (m.kind == MapObject::Peak) {
        const double height = row == drag_ && dragging_ && !movingPeak_
                                  ? draggedHeight(row, mouse_)
                                  : m.peak.height;
        return peakBasePixel(row) - QPointF(0, 12 + height * 24);
    }
    if (m.legionSlot > 0 && m.legionLeaderMarker >= 0 && m.legionLeaderMarker < markers.size() &&
        markers[m.legionLeaderMarker].position && m.position) {
        const QPointF leaderBase = toPixel(*markers[m.legionLeaderMarker].position);
        const QPointF leaderNow = (dragging_ && drag_ == m.legionLeaderMarker)
                                      ? (mouse_ - dragOffset_)
                                      : leaderBase;
        QPointF offset = toPixel(*m.position) - leaderBase;
        const int pIdx = (m.legionParentMarker >= 0 && m.legionParentMarker < markers.size() &&
                          markers[m.legionParentMarker].position)
                             ? m.legionParentMarker
                             : m.legionLeaderMarker;
        const QPointF hop = toPixel(*m.position) - toPixel(*markers[pIdx].position);
        const qreal hopLen = std::hypot(hop.x(), hop.y());
        if (hopLen > 0.5 && hopLen < 22.0)
            offset *= (22.0 / hopLen);
        return leaderNow + offset;
    }
    if (dragging_ && drag_ == row)
        return mouse_ - dragOffset_;
    return toPixel(*m.position);
}

void MapCanvas::paintEvent(QPaintEvent *) {
    labelHits.clear();
    stepHits.clear();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor("#141e29"));
    const QRectF area(toPixel({0, 0}), toPixel({256, 256}));
    p.fillRect(area, QColor("#1c2c39"));
    if (showTerrain && !terrain.isNull()) {
        p.save();
        p.setClipRect(area);
        p.drawImage(
            QRectF(toPixel(terrainBounds.topLeft()), toPixel(terrainBounds.bottomRight())),
            terrain);
        p.restore();
    }
    p.setPen(QColor("#526678"));
    p.drawRect(area);
    if (showBoundary && boundary.isValid()) {
        const auto edge = boundaryCorner >= 0 ? boundaryDrag : boundary;
        const QRectF outline(toPixel(edge.topLeft()), toPixel(edge.bottomRight()));
        QPainterPath outside;
        outside.addRect(area);
        outside.addRect(outline);
        p.fillPath(outside, QColor(8, 14, 20, 32));
        if (!terrainEdge.isNull() && boundaryCorner < 0)
            p.drawImage(area, terrainEdge);
        if (boundaryCorner >= 0) {
            const auto buffer = edge.adjusted(-2, -2, 2, 2).intersected(QRectF(0, 0, 256, 256));
            p.setPen(QPen(QColor("#73c5db"), 1.5));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRectF(toPixel(buffer.topLeft()), toPixel(buffer.bottomRight())));
        }
        p.setPen(QPen(QColor("#ffcf67"), editBoundary ? 2.5 : 1.5, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(outline);
        p.drawText(outline.topLeft() + QPointF(6, 16), "Cursor boundary");
        p.setPen(QColor("#73c5db"));
        p.drawText(outline.topLeft() + QPointF(6, 33), "Terrain edge");
        if (editBoundary) {
            p.setPen(QColor("#ffcf67"));
            p.setBrush(QColor("#fff2a8"));
            for (auto point : {outline.topLeft(), outline.topRight(), outline.bottomRight(),
                               outline.bottomLeft()})
                p.drawRect(QRectF(point - QPointF(5, 5), QSizeF(10, 10)));
        }
    }
    if (grid)
        for (int n = 0; n <= 256; n += 32) {
            p.setPen(QColor("#344856"));
            p.drawLine(toPixel({qreal(n), 0}), toPixel({qreal(n), 256}));
            p.drawLine(toPixel({0, qreal(n)}), toPixel({256, qreal(n)}));
            p.setPen(QColor("#a6bdc9"));
            p.drawText(toPixel({qreal(n), 0}) + QPointF(-8, -10), QString::number(n));
            p.drawText(toPixel({0, qreal(n)}) + QPointF(-32, 4), QString::number(n));
        }
    for (int i = 0; i < triggerAreas.size(); ++i) {
        const auto &[name, region] = triggerAreas[i];
        const QRectF box(toPixel(region.topLeft()), toPixel(region.bottomRight()));
        const QColor color = i ? QColor("#d9a6ff") : QColor("#6de4ff");
        p.setPen(QPen(color, 2, Qt::DashLine));
        p.setBrush(QColor(color.red(), color.green(), color.blue(), 28));
        p.drawRect(box);
        p.fillRect(QRectF(box.topLeft(), QSizeF(p.fontMetrics().horizontalAdvance(name) + 10, 20)),
                   QColor("#172534"));
        p.drawText(box.topLeft() + QPointF(5, 15), name);
    }
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#678b98"), 1.5, Qt::DashLine));
    for (const auto &[a, b] : edges)
        if (markers[a].position && markers[b].position)
            p.drawLine(toPixel(*markers[a].position), toPixel(*markers[b].position));
    // Draw Legion formation chain links between followers and their parent slot.
    const int activeLegionGroup =
        (current >= 0 && current < markers.size()) ? markers[current].legionGroupId : 0;
    for (int i = 0; i < markers.size(); ++i) {
        const auto &m = markers[i];
        if (m.kind != MapObject::Squad || m.legionSlot <= 0 || !m.position ||
            m.legionParentMarker < 0 || m.legionParentMarker >= markers.size() ||
            !markers[m.legionParentMarker].position)
            continue;
        const bool highlighted = activeLegionGroup > 0 && m.legionGroupId == activeLegionGroup;
        const QPointF childPx = markerPixel(i);
        const QPointF parentPx = markerPixel(m.legionParentMarker);
        p.setPen(QPen(QColor(18, 14, 8, 185), highlighted ? 5.0 : 3.5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(parentPx, childPx);
        p.setPen(QPen(highlighted ? QColor("#ffe885") : QColor(240, 194, 88, 200),
                      highlighted ? 2.6 : 1.8, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(parentPx, childPx);
    }
    if (route.size() > 1) {
        QPolygonF line;
        for (auto point : route)
            line << toPixel(point);
        p.setPen(QPen(QColor(25, 22, 15, 220), 6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(line);
        const QColor color = routeReached ? QColor("#ffe080") : QColor("#ffae70");
        p.setPen(QPen(color, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(line);
        double since = 0;
        for (int i = 1; i < line.size(); ++i) {
            const auto d = line[i] - line[i - 1];
            const double length = std::hypot(d.x(), d.y());
            since += length;
            if (length < 1 || since < 65)
                continue;
            since = 0;
            const QPointF unit = d / length, normal(-unit.y(), unit.x());
            const QPointF tip = (line[i] + line[i - 1]) / 2;
            p.drawLine(tip, tip - unit * 8 + normal * 5);
            p.drawLine(tip, tip - unit * 8 - normal * 5);
        }
    }
    if (destination) {
        const auto point = toPixel(*destination);
        p.setPen(QPen(QColor("#6de4ff"), 2));
        p.setBrush(QColor("#263844"));
        QPolygonF diamond;
        diamond << point + QPointF(0, -9) << point + QPointF(9, 0) << point + QPointF(0, 9)
                << point + QPointF(-9, 0);
        p.drawPolygon(diamond);
        p.drawText(point + QPointF(12, -10),
                   draftRoute ? "Pending destination" : "Order destination");
    }
    if (current >= 0 && current < markers.size() && markers[current].kind == MapObject::Squad &&
        markers[current].position) {
        const auto point = toPixel(*markers[current].position);
        p.setPen(QColor("#fff2a8"));
        p.drawText(point + QPointF(20, 24), "Starting position");
    }
    QVector<QRectF> labelAreas;
    QVector<int> drawOrder;
    if (current >= 0 && current < markers.size())
        drawOrder << current;
    for (int i = 0; i < markers.size(); ++i)
        if (i != current)
            drawOrder << i;
    // Draw the selected marker last, then reserve icon bounds while placing labels.
    auto paintOrder = drawOrder;
    std::stable_sort(paintOrder.begin(), paintOrder.end(), [&](int a, int b) {
        return (a == current ? 4 : markers[a].layer()) < (b == current ? 4 : markers[b].layer());
    });
    for (int i : paintOrder) {
        const auto &m = markers[i];
        if (!m.position)
            continue;
        const QPointF center = markerPixel(i);
        const qreal radius = m.radius();
        labelAreas << QRectF(center - QPointF(radius + 3, radius + 3),
                             QSizeF((radius + 3) * 2, (radius + 3) * 2));
        p.setPen(
            QPen(i == current ? QColor("#fff2a8") : QColor("#0d131a"), i == current ? 3 : 1.5));
        p.setBrush(m.color);
        if (m.kind == MapObject::Peak) {
            const auto foot = peakBasePixel(i);
            labelAreas << QRectF(foot - QPointF(10, 8), QSizeF(20, 16));
            p.setPen(QPen(i == current ? QColor("#fff2a8") : m.color, 2));
            p.drawLine(foot, center);
            p.setBrush(QColor("#263021"));
            p.drawEllipse(foot, 5., 4.);
            p.setBrush(m.color);
            QPolygonF diamond;
            diamond << center + QPointF(0, -8) << center + QPointF(7, 0)
                    << center + QPointF(0, 8) << center + QPointF(-7, 0);
            p.drawPolygon(diamond);
        } else if (!m.icon.isNull()) {
            const qreal iconHalf = (m.kind == MapObject::Squad && m.legionSlot > 0) ? 12.0 : 16.0;
            const qreal ringRad = (m.kind == MapObject::Squad && m.legionSlot > 0) ? 11.5 : 15.0;
            p.drawImage(QRectF(center - QPointF(iconHalf, iconHalf), QSizeF(iconHalf * 2, iconHalf * 2)),
                        m.icon);
            p.setBrush(Qt::NoBrush);
            const bool sameLegion = activeLegionGroup > 0 && m.legionGroupId == activeLegionGroup;
            p.setPen(QPen(m.legionGroupId > 0 && m.legionSlot == 0 ? QColor("#ffd86b")
                          : sameLegion                             ? QColor("#f5c65c")
                                                                   : m.color,
                          m.legionGroupId > 0 && m.legionSlot == 0 ? 2.4 : 2.0));
            p.drawEllipse(center, ringRad, ringRad);
            if (i == current) {
                p.setPen(QPen(QColor("#fff2a8"), 3));
                p.drawEllipse(center, ringRad + 3.0, ringRad + 3.0);
            }
            if (m.kind == MapObject::Squad && m.legionGroupId > 0) {
                const QString badge = m.legionSlot == 0 ? QString("L%1").arg(m.legionGroupId)
                                                        : QString::number(m.legionSlot + 1);
                QFont bf = p.font();
                bf.setPointSizeF(7.2);
                bf.setBold(true);
                p.save();
                p.setFont(bf);
                const qreal bw = std::max<qreal>(14.0, p.fontMetrics().horizontalAdvance(badge) + 6.0);
                const QRectF pill(center.x() + iconHalf - bw * 0.65, center.y() - iconHalf - 4.0,
                                  bw, 13.0);
                p.setPen(QPen(QColor("#2c1d0a"), 1.0));
                p.setBrush(m.legionSlot == 0 ? QColor("#ffd86b") : QColor("#d9a94e"));
                p.drawRoundedRect(pill, 4.0, 4.0);
                p.setPen(QColor("#1e1406"));
                p.drawText(pill, Qt::AlignCenter, badge);
                p.restore();
            }
        } else if (m.kind == MapObject::Site) {
            QColor fill = m.color;
            fill.setAlpha(i == current ? 90 : 48);
            p.setBrush(fill);
            p.setPen(QPen(i == current ? QColor("#fff2a8") : m.color, i == current ? 2.5 : 1.5));
            p.drawRect(QRectF(center - QPointF(6, 6), QSizeF(12, 12)));
        } else if (m.kind == MapObject::Portal) {
            p.setPen(QPen(i == current ? QColor("#fff2a8") : QColor("#ff9ec4"),
                          i == current ? 3. : 2.));
            p.setBrush(QColor("#2b1228"));
            p.drawEllipse(center, 12., 12.);
            p.setPen(QPen(QColor("#d94c7a"), 2.));
            p.setBrush(QColor("#5b1941"));
            p.drawEllipse(center, 7.5, 7.5);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#f5c26b"));
            p.drawEllipse(center, 3., 3.);
        } else if (m.kind == MapObject::Treasure) {
            QPolygonF diamond;
            diamond << center + QPointF(0, -7) << center + QPointF(7, 0)
                    << center + QPointF(0, 7) << center + QPointF(-7, 0);
            p.drawPolygon(diamond);
        } else
            p.drawEllipse(center, radius, radius);
    }
    for (int i : drawOrder) {
        const auto &m = markers[i];
        if (m.kind == MapObject::Waypoint && routeRows.contains(m.row))
            continue;
        if (!m.position)
            continue;
        const QPointF center = markerPixel(i);
        if (labels || i == current) {
            const QString text =
                m.label.section(" · ", 0, 0) +
                (m.kind == MapObject::Peak
                     ? QString(" · %1").arg(i == drag_ && dragging_ && !movingPeak_
                                                ? draggedHeight(i, mouse_)
                                                : m.peak.height,
                                            0, 'f', 2)
                     : QString());
            const qreal labelW = p.fontMetrics().horizontalAdvance(text) + 8;
            const qreal labelH = 20;
            auto clampToArea = [&](QRectF r) {
                if (area.width() > labelW + 8 && area.height() > labelH + 8) {
                    r.moveLeft(
                        std::clamp(r.left(), area.left() + 4.0, area.right() - labelW - 4.0));
                    r.moveTop(
                        std::clamp(r.top(), area.top() + 4.0, area.bottom() - labelH - 4.0));
                }
                return r;
            };
            QVector<QPointF> candidates{
                center + QPointF(m.radius() + 6, -10),
                center + QPointF(-m.radius() - labelW - 6, -10),
                center + QPointF(-labelW / 2.0, -m.radius() - labelH - 5),
                center + QPointF(-labelW / 2.0, m.radius() + 5)};
            for (int step = 1; step <= 6; ++step) {
                candidates << center + QPointF(m.radius() + 6, -10 + step * 21)
                           << center + QPointF(m.radius() + 6, -10 - step * 21)
                           << center + QPointF(-m.radius() - labelW - 6, -10 - step * 21)
                           << center + QPointF(-m.radius() - labelW - 6, -10 + step * 21);
            }
            QRectF label = clampToArea(QRectF(candidates.front(), QSizeF(labelW, labelH)));
            for (const auto &cand : candidates) {
                const QRectF trial = clampToArea(QRectF(cand, QSizeF(labelW, labelH)));
                if (std::none_of(labelAreas.begin(), labelAreas.end(),
                                 [&](const QRectF &other) { return other.intersects(trial); })) {
                    label = trial;
                    break;
                }
            }
            labelAreas << label;
            labelHits << qMakePair(i, label);
            if (QLineF(center, label.center()).length() > m.radius() + 26) {
                p.setPen(QPen(QColor(215, 232, 244, 175), 1.1, Qt::DashLine));
                p.drawLine(center, label.center());
            }
            p.fillRect(label, QColor(12, 20, 28, 215));
            p.setPen(Qt::white);
            p.drawText(label.adjusted(4, 0, 0, 0), Qt::AlignVCenter, text);
        }
    }
    if (current >= 0 && current < markers.size() && !markers[current].footprint.isEmpty()) {
        QPolygonF outline;
        const auto delta = current == drag_ && dragging_ ? mouse_ - press_ : QPointF();
        for (auto v : markers[current].footprint)
            outline << toPixel(v) + delta;
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#ffe6a3"), 2));
        p.drawPolygon(outline);
    }
    if (brushMode == 5 && !cityFootprint.isEmpty() && underMouse()) {
        QPolygonF preview;
        const auto origin = fromPixel(mouse_);
        for (auto v : cityFootprint)
            preview << toPixel(origin + v);
        p.setPen(QPen(QColor("#ffe6a3"), 2));
        p.setBrush(QColor(255, 230, 163, 55));
        p.drawPolygon(preview);
        p.drawLine(mouse_, mouse_ + QPointF(0, -12));
    } else if (brushMode && underMouse()) {
        const auto radius = QLineF(toPixel({0, 0}), toPixel({qreal(brushRadius), 0})).length();
        p.save();
        p.setClipRect(area);
        p.setPen(QPen(QColor(250, 220, 130, 150), radius * 2, Qt::SolidLine,
                      straightBrush ? Qt::SquareCap : Qt::RoundCap, Qt::RoundJoin));
        for (int i = 1; i < stroke.size(); ++i)
            p.drawLine(toPixel(stroke[i - 1]), toPixel(stroke[i]));
        p.setPen(QPen(QColor("#fff2a8"), 1.5));
        p.setBrush(QColor(250, 220, 130, 50));
        if (!straightBrush)
            p.drawEllipse(mouse_, radius, radius);
        else if (stroke.size() < 2)
            p.drawRect(QRectF(mouse_ - QPointF(radius, radius), QSizeF(radius * 2, radius * 2)));
        p.restore();
    }
    // Route badges sit above ordinary labels and select a step without leaving its squad.
    QVector<QRectF> badgeAreas;
    for (const auto &step : stepMarkers) {
        const auto anchor = toPixel(step.position);
        if (!rect().adjusted(-15, -15, 15, 15).contains(anchor.toPoint()))
            continue;
        const qreal width = std::max(24, p.fontMetrics().horizontalAdvance(step.number) + 12);
        QRectF badge;
        for (int attempt = 0; attempt < 48; ++attempt) {
            const qreal dy = (attempt % 2 ? -1 : 1) * ((attempt + 1) / 2) * 27;
            badge = QRectF(QPointF(std::clamp(anchor.x() + 9, 4., this->width() - width - 4),
                                   std::clamp(anchor.y() - 32 + dy, 4., qreal(height() - 54))),
                           QSizeF(width, 24));
            if (std::none_of(badgeAreas.begin(), badgeAreas.end(),
                             [&](const QRectF &r) { return r.intersects(badge); }))
                break;
        }
        badgeAreas << badge;
        stepHits << qMakePair(step.row, badge);
        p.setPen(QPen(QColor("#6de4ff"), 1.5));
        p.drawLine(anchor, badge.center());
        p.setBrush(step.row == selectedStep ? QColor("#fff2a8") : QColor("#263844"));
        p.drawRoundedRect(badge, 5, 5);
        p.setPen(step.row == selectedStep ? QColor("#241c10") : QColor("#ffffff"));
        p.drawText(badge, Qt::AlignCenter, step.number);
    }
    p.setPen(QColor("#bdd0dc"));
    p.drawText(QRect(10, height() - 25, width() - 20, 20),
               "X →   Z ↓     Wheel: zoom · Right-drag: pan");
}

void MapCanvas::mousePressEvent(QMouseEvent *e) {
    press_ = mouse_ = e->position();
    if (e->button() == Qt::RightButton) {
        panning_ = true;
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    if (pickingDestination && destinationPicked) {
        destinationPicked(fromPixel(e->position()));
        return;
    }
    if (placing && place) {
        place(fromPixel(e->position()));
        return;
    }
    if (addingPeak && peakPlaced) {
        peakPlaced(fromPixel(e->position()));
        return;
    }
    if (editBoundary && showBoundary && boundary.isValid()) {
        const QPointF corners[] = {boundary.topLeft(), boundary.topRight(),
                                   boundary.bottomRight(), boundary.bottomLeft()};
        for (int i = 0; i < 4; ++i)
            if (QLineF(toPixel(corners[i]), press_).length() < 14) {
                boundaryCorner = i;
                boundaryDrag = boundary;
                update();
                return;
            }
    }
    if (brushMode) {
        stroke = {fromPixel(e->position())};
        update();
        return;
    }
    // Labels are painted over markers. Resolve the topmost visible label
    // first, including labels displaced to avoid crowded icons. A label
    // click selects only; dragging the marker still moves the object.
    for (auto i = stepHits.crbegin(); i != stepHits.crend(); ++i)
        if (i->second.contains(press_)) {
            cancelDrag();
            if (stepSelected)
                stepSelected(i->first);
            update();
            return;
        }
    for (auto i = labelHits.crbegin(); i != labelHits.crend(); ++i)
        if (i->second.contains(press_) && i->first >= 0 && i->first < markers.size()) {
            cancelDrag();
            current = i->first;
            if (selected)
                selected(current);
            update();
            return;
        }
    const auto hit = markerHit(press_);
    current = hit.row;
    if (selected)
        selected(current);
    drag_ = current >= 0 && markers[current].movable() ? current : -1;
    movingPeak_ = hit.peakBase;
    dragOffset_ = drag_ >= 0 ? press_ - toPixel(*markers[drag_].position) : QPointF();
    updatePeakCursor();
    update();
}

void MapCanvas::mouseMoveEvent(QMouseEvent *e) {
    if (panning_)
        pan_ += e->position() - mouse_;
    mouse_ = e->position();
    if (boundaryCorner >= 0) {
        const auto p = fromPixel(mouse_);
        if (boundaryCorner == 0 || boundaryCorner == 3)
            boundaryDrag.setLeft(std::clamp(p.x(), 1., boundaryDrag.right() - 8));
        else
            boundaryDrag.setRight(std::clamp(p.x(), boundaryDrag.left() + 8, 254.));
        if (boundaryCorner < 2)
            boundaryDrag.setTop(std::clamp(p.y(), 1., boundaryDrag.bottom() - 8));
        else
            boundaryDrag.setBottom(std::clamp(p.y(), boundaryDrag.top() + 8, 254.));
    }
    if (!stroke.isEmpty() && !panning_)
        extendStroke(fromPixel(mouse_));
    if (drag_ >= 0 && QLineF(press_, mouse_).length() > 3)
        dragging_ = true;
    updatePeakCursor();
    update();
}

void MapCanvas::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() == Qt::RightButton) {
        panning_ = false;
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    if (boundaryCorner >= 0) {
        boundaryCorner = -1;
        if (resizedBoundary)
            resizedBoundary(boundaryDrag);
        update();
        return;
    }
    if (!stroke.isEmpty()) {
        extendStroke(fromPixel(e->position()));
        const auto completed = stroke;
        stroke.clear();
        if (painted)
            painted(completed);
        update();
        return;
    }
    const int index = drag_;
    const bool changed = dragging_;
    const bool heightDrag = index >= 0 && markers[index].kind == MapObject::Peak && !movingPeak_;
    drag_ = -1;
    dragging_ = false;
    movingPeak_ = false;
    if (changed && heightDrag) {
        if (heightMoved)
            heightMoved(index, draggedHeight(index, e->position()));
    } else if (changed && moved)
        moved(index, fromPixel(e->position() - dragOffset_));
    updatePeakCursor();
    update();
}

void MapCanvas::mouseDoubleClickEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton || !doubleClicked || placing || pickingDestination ||
        addingPeak || brushMode) {
        QWidget::mouseDoubleClickEvent(e);
        return;
    }
    const QPointF pt = e->position();
    for (auto i = labelHits.crbegin(); i != labelHits.crend(); ++i) {
        if (i->second.contains(pt) && i->first >= 0 && i->first < markers.size()) {
            doubleClicked(i->first);
            return;
        }
    }
    const auto hit = markerHit(pt);
    if (hit.row >= 0 && hit.row < markers.size()) {
        doubleClicked(hit.row);
        return;
    }
    QWidget::mouseDoubleClickEvent(e);
}

void MapCanvas::wheelEvent(QWheelEvent *e) {
    const auto before = fromPixel(e->position());
    zoom_ = std::clamp(zoom_ * std::pow(1.0015, e->angleDelta().y()), .5, 8.);
    pan_ += e->position() - toPixel(before);
    update();
    e->accept();
}

void MapCanvas::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Escape && placing && cancelPlacement) {
        cancelPlacement();
        return;
    }
    if (e->key() == Qt::Key_Escape && addingPeak && cancelPeakPlacement) {
        cancelPeakPlacement();
        return;
    }
    if (e->key() == Qt::Key_Escape && (drag_ >= 0 || boundaryCorner >= 0)) {
        cancelDrag();
        update();
        return;
    }
    if (e->key() == Qt::Key_Escape && pickingDestination && cancelDestination) {
        cancelDestination();
        return;
    }
    QWidget::keyPressEvent(e);
}

MapCanvas::MarkerHit MapCanvas::markerHit(QPointF point) const {
    MarkerHit hit;
    qreal nearest = std::numeric_limits<qreal>::max();
    auto consider = [&](int row, bool footprint) {
        const auto &m = markers[row];
        if (!m.position)
            return false;
        qreal distance = QLineF(markerPixel(row), point).length();
        bool base = false;
        if (m.kind == MapObject::Peak) {
            const qreal baseDistance = QLineF(peakBasePixel(row), point).length();
            const auto diamond = point - markerPixel(row), foot = point - peakBasePixel(row);
            const bool onDiamond = std::abs(diamond.x()) / 7 + std::abs(diamond.y()) / 8 <= 1,
                       onBase = foot.x() * foot.x() / 25 + foot.y() * foot.y() / 16 <= 1;
            // Keep the visible diamond's lower tip a height handle even at
            // zero height. Outside the shapes, use the nearest padded hit.
            base = !onDiamond && (onBase || (baseDistance <= 9 && baseDistance < distance));
            if (base)
                distance = baseDistance;
            else if (distance > 11)
                return false;
        } else if (distance > std::max(12., m.radius() + 2) &&
                   !(footprint && m.footprint.containsPoint(fromPixel(point), Qt::OddEvenFill)))
            return false;
        if (hit.row < 0 || m.layer() > markers[hit.row].layer() ||
            (m.layer() == markers[hit.row].layer() && distance <= nearest)) {
            hit = {row, base};
            nearest = distance;
        }
        return true;
    };
    // Keep the selected marker reachable when handles overlap.
    if (current >= 0 && current < markers.size() && consider(current, false))
        return hit;
    for (int i = 0; i < markers.size(); ++i)
        consider(i, true);
    return hit;
}

void MapCanvas::updatePeakCursor() {
    if (markers.isEmpty() || markers.front().kind != MapObject::Peak || addingPeak || placing ||
        pickingDestination || panning_)
        return;
    const auto hit = drag_ >= 0 ? MarkerHit{drag_, movingPeak_} : markerHit(mouse_);
    setCursor(hit.row < 0    ? Qt::CrossCursor
              : hit.peakBase ? Qt::SizeAllCursor
                             : Qt::SizeVerCursor);
}

void MapCanvas::extendStroke(QPointF p) {
    if (straightBrush && stroke.size() > 1)
        stroke.last() = p;
    else
        stroke << p;
}

} // namespace lordly
