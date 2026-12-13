#include "app/scene_selection_controller.h"
#include "app/scene_timeline.h"
#include <QGraphicsItem>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
namespace lordly {
namespace {
constexpr int gutter = 148;
constexpr int rulerHeight = 24;
constexpr int clipHeight = 22;
constexpr int laneStride = 25;
constexpr int trackPadding = 5;
constexpr double minPixelsPerTick = 0.35;
constexpr double maxPixelsPerTick = 6.0;
constexpr double defaultPixelsPerTick = 1.5;

int adaptiveTickStep(double pxPerTick) {
    static constexpr int candidates[] = {10, 15, 30, 60, 120, 180, 240, 300, 600};
    for (int step : candidates) {
        if (step * pxPerTick >= 72.0)
            return step;
    }
    return 600;
}
} // namespace
SceneTimeline::SceneTimeline(QWidget *parent) : QGraphicsView(parent) {
    setObjectName("sceneTimeline");
    setScene(new QGraphicsScene(this));
    setMinimumHeight(140);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setBackgroundBrush(QColor("#faf3df"));
}
void SceneTimeline::setProgram(SceneId id, const DirectorProgram &p) {
    if (selectionController_ && !selectionController_->canChange())
        return;
    if (id_ == id && program_.source == p.source)
        return;
    const bool sameScene = (id_ == id);
    id_ = id;
    program_ = p;
    times_.clear();
    dialogueLabels_.clear();
    branchAnswers_.clear();
    if (!sameScene) {
        castNames_.clear();
        userZoomed_ = false;
        pixelsPerTick_ = defaultPixelsPerTick;
    }
    command_ = -1;
    tick_ = 0;
    waitingForInput_ = false;
    rebuild();
}
void SceneTimeline::setZoom(double next, bool userTriggered) {
    const double clamped = qBound(minPixelsPerTick, next, maxPixelsPerTick);
    if (userTriggered)
        userZoomed_ = true;
    if (std::abs(clamped - pixelsPerTick_) < 0.01)
        return;
    const double oldScale = pixelsPerTick_;
    const double centerTick =
        qMax(0.0, (horizontalScrollBar()->value() + viewport()->width() * 0.5 - gutter) / oldScale);
    pixelsPerTick_ = clamped;
    rebuild();
    const int targetScroll = qMax(0, qRound(gutter + centerTick * pixelsPerTick_ - viewport()->width() * 0.5));
    horizontalScrollBar()->setValue(targetScroll);
    emit zoomChanged(pixelsPerTick_);
}
void SceneTimeline::zoomIn() { setZoom(pixelsPerTick_ * 1.35, true); }
void SceneTimeline::zoomOut() { setZoom(pixelsPerTick_ / 1.35, true); }
void SceneTimeline::fitToView() {
    const int usable = qMax(200, viewport()->width() - gutter - 36);
    const int span = qMax(60, qMax(maxEstimatedTick_, tick_) + 30);
    setZoom(double(usable) / double(span), true);
    horizontalScrollBar()->setValue(0);
}
double SceneTimeline::sceneXForTick(int tick) const {
    return gutter + tick * pixelsPerTick_;
}
void SceneTimeline::setCastNames(SceneId id, const QMap<int, QString> &castNames) {
    if (id_ == id && castNames_ != castNames) {
        castNames_ = castNames;
        rebuild();
    }
}
void SceneTimeline::setDialogueLabels(SceneId id, const QMap<int, QString> &labels,
                                      const QMap<int, QString> &branchAnswers) {
    if (id_ == id && (dialogueLabels_ != labels || branchAnswers_ != branchAnswers)) {
        dialogueLabels_ = labels;
        branchAnswers_ = branchAnswers;
        rebuild();
    }
}
void SceneTimeline::setWaitingForInput(SceneId id, bool waiting) {
    if (id == id_ && waitingForInput_ != waiting) {
        waitingForInput_ = waiting;
        syncPlayheadVisuals();
    }
}
void SceneTimeline::updatePlayback(SceneId id, const QMap<int, int> &times, int word, int tick) {
    if (selectionController_ && !selectionController_->canChange())
        return;
    Q_UNUSED(word);
    if (id != id_)
        return;
    const bool changed = times_ != times;
    const bool moved = tick_ != tick;
    times_ = times;
    tick_ = tick;
    if (changed || !playhead_)
        rebuild();
    else
        syncPlayheadVisuals();
    if (moved && playhead_) {
        const auto x = mapFromScene(playhead_->pos()).x();
        const int left = qMin(gutter, viewport()->width() / 2);
        if (x < left || x > viewport()->width() - 14)
            horizontalScrollBar()->setValue(horizontalScrollBar()->value() + x - left - 24);
    }
}
void SceneTimeline::selectCommand(int command) {
    if (selectionController_ && !selectionController_->canChange())
        return;
    if (command_ == command)
        return;
    command_ = command;
    rebuild();
}
void SceneTimeline::syncPlayheadVisuals() {
    if (!playhead_)
        return;
    const double x = gutter + tick_ * pixelsPerTick_;
    playhead_->setPos(x, 0);
    const QColor core = waitingForInput_ ? QColor("#d95f02") : QColor("#d62828");
    const QColor capFill = waitingForInput_ ? QColor("#c2410c") : QColor("#c92118");
    const QColor capBorder = waitingForInput_ ? QColor("#6b2404") : QColor("#5c1111");
    const QColor halo = waitingForInput_ ? QColor(217, 95, 2, 58) : QColor(214, 40, 40, 52);

    if (playheadHalo_) {
        playheadHalo_->setRect(-4.0, rulerHeight - 4, 8.0, qMax(10, sceneHeight_ - (rulerHeight - 4)));
        playheadHalo_->setBrush(halo);
    }
    if (playheadLine_) {
        playheadLine_->setLine(0, rulerHeight - 6, 0, sceneHeight_);
        playheadLine_->setPen(QPen(core, 2.5));
    }
    if (playheadTip_) {
        playheadTip_->setBrush(capFill);
        playheadTip_->setPen(QPen(capBorder, 1.0));
    }
    if (playheadCap_ && playheadText_) {
        QFont badgeFont = font();
        badgeFont.setBold(true);
        badgeFont.setPointSizeF(qMax(7.5, badgeFont.pointSizeF() - 0.5));
        playheadText_->setFont(badgeFont);
        playheadText_->setBrush(Qt::white);
        const QString badge =
            waitingForInput_ ? QString("%1 · Press A").arg(tick_) : QString::number(tick_);
        playheadText_->setText(badge);
        const QRectF tr = playheadText_->boundingRect();
        const double capW = qMax(26.0, tr.width() + 10.0);
        const double capH = 16.0;
        double capLeft = -capW / 2.0;
        if (x + capLeft < gutter + 2.0)
            capLeft = (gutter + 2.0) - x;
        playheadCap_->setRect(capLeft, 1.0, capW, capH);
        playheadCap_->setBrush(capFill);
        playheadCap_->setPen(QPen(capBorder, 1.0));
        playheadText_->setPos(capLeft + (capW - tr.width()) / 2.0,
                              1.0 + (capH - tr.height()) / 2.0);
    }
}
void SceneTimeline::rebuild() {
    const int horizontal = horizontalScrollBar()->value(), vertical = verticalScrollBar()->value();
    scene()->clear();
    playhead_ = nullptr;
    playheadHalo_ = nullptr;
    playheadLine_ = nullptr;
    playheadTip_ = nullptr;
    playheadCap_ = nullptr;
    playheadText_ = nullptr;
    trackLabels_.clear();

    struct Clip {
        int command, track, lane;
        double x, width;
        QString label, tip;
        bool pending;
        bool speech;
    };
    QVector<Clip> clips;
    QStringList tracks{"Scene / camera", "Dialogue / choices", "Logic / waits"};
    const auto actions = SceneActions::inspect(program_);
    const auto choices = SceneActions::choices(program_);
    auto actorTrackLabel = [&](int slot) {
        const auto who = castNames_.value(slot);
        return who.isEmpty() ? QString("Actor %1").arg(slot)
                             : QString("%1 (Actor %2)").arg(who).arg(slot);
    };

    int reached = tick_;
    for (int t : times_)
        reached = qMax(reached, t);

    // Precompute a deterministic sequential start tick for every command from the
    // script's waits, fades, pans, moves, and dialogue windows, anchored to any
    // observed execution ticks so unreached clips sit in stable chronological order
    // instead of shifting right on every playback update.
    QVector<int> estimatedStart(program_.commands.size(), 1);
    {
        int cursor = 1;
        int counterBase = 1;
        int activeFadeEnd = 1;
        int activePanEnd = 1;
        QMap<int, int> actorMoveEnd;
        QMap<int, int> actorTurnEnd;
        QSet<int> openWindows;
        QMap<int, int> choiceSplitTick, choiceFirstEndTick;
        for (int i = 0; i < program_.commands.size(); ++i) {
            for (int ci = 0; ci < choices.size(); ++ci) {
                const auto &ch = choices[ci];
                if (i == ch.firstBegin)
                    choiceSplitTick[ci] = cursor;
                if (i == ch.secondBegin) {
                    choiceFirstEndTick[ci] = cursor;
                    cursor = choiceSplitTick.value(ci, cursor);
                    counterBase = cursor;
                }
                if (i == ch.end) {
                    cursor = qMax(cursor, choiceFirstEndTick.value(ci, cursor));
                    counterBase = cursor;
                }
            }
            const auto &cmd = program_.commands[i];
            const int obs = times_.value(cmd.word, -1);
            if (obs >= 0) {
                estimatedStart[i] = obs;
                if (obs > cursor)
                    cursor = obs;
            } else {
                estimatedStart[i] = cursor;
            }
            if (cmd.opcode == 0x01 || cmd.opcode == 0x02) {
                counterBase = cursor;
            } else if ((cmd.opcode == 0x0e || cmd.opcode == 0xb5) && cmd.operands.size() >= 2) {
                cursor = qMax(cursor, counterBase + qMax(0, qint32(cmd.operands[1])));
            } else if (cmd.opcode == 0x1b && !cmd.operands.isEmpty()) {
                activeFadeEnd = cursor + qMax(0, qint32(cmd.operands[0]));
            } else if (cmd.opcode == 0x7f) {
                cursor = qMax(cursor, activeFadeEnd);
            } else if (cmd.opcode == 0x2c && cmd.operands.size() >= 5) {
                activePanEnd = cursor + qMax(0, int(qint16(cmd.operands[4])));
            } else if (cmd.opcode == 0x2d || cmd.opcode == 0x3e) {
                cursor = qMax(cursor, activePanEnd);
            } else if (cmd.opcode == 0x07 && cmd.operands.size() >= 6) {
                const int dur = qint32(cmd.operands[5]) > 0 ? qint32(cmd.operands[5]) : 36;
                actorMoveEnd[qint32(cmd.operands[0])] = cursor + dur;
            } else if (cmd.opcode == 0x11 && cmd.operands.size() >= 3) {
                cursor = qMax(cursor, actorMoveEnd.value(qint32(cmd.operands[2]), cursor));
            } else if (cmd.opcode == 0x15 && cmd.operands.size() >= 5) {
                actorTurnEnd[qint32(cmd.operands[0])] = cursor + qMax(1, qint32(cmd.operands[4]));
            } else if (cmd.opcode == 0x16 && cmd.operands.size() >= 3) {
                cursor = qMax(cursor, actorTurnEnd.value(qint32(cmd.operands[2]), cursor));
            } else if (cmd.opcode == 0x0f) {
                cursor += 20;
            } else if (cmd.opcode == 0xbf && !cmd.operands.isEmpty()) {
                openWindows.insert(quint8(cmd.operands[0]));
            } else if (cmd.opcode == 0x06 && !cmd.operands.isEmpty()) {
                openWindows.insert(quint8(cmd.operands[0]));
            } else if (cmd.opcode == 0x10 && cmd.operands.size() >= 3) {
                const int win = quint8(cmd.operands[2]);
                cursor += openWindows.remove(win) ? 45 : 20;
            }
        }
    }

    maxEstimatedTick_ = qMax(120, reached);
    for (int t : estimatedStart)
        maxEstimatedTick_ = qMax(maxEstimatedTick_, t);

    // When a new scene opens without manual zoom, keep long scenes compact enough
    // to read comfortably instead of sprawling thousands of pixels horizontally.
    if (!userZoomed_ && viewport()->width() > gutter + 120) {
        const double usable = viewport()->width() - gutter - 36.0;
        const double span = qMax(120.0, double(maxEstimatedTick_ + 40));
        pixelsPerTick_ = qBound(0.65, usable / span, defaultPixelsPerTick);
    }

    QMap<int, QVector<double>> laneEnds;
    double width = qMax(640.0, double(viewport()->width()));

    for (const auto &a : actions) {
        const auto &c = program_.commands[a.command];
        QString track = "Scene / camera";
        bool isSpeech = false;
        if (c.opcode == 0xbf) {
            isSpeech = (a.kind != SceneActionKind::Choice);
            if (isSpeech && c.operands.size() >= 13 && c.operands[3] < 28 && c.operands[12] == 0)
                track = actorTrackLabel(int(c.operands[3]));
            else
                track = "Dialogue / choices";
        } else if (a.actorOperand >= 0) {
            const auto slot = SceneActions::actorSlotWord(c, a.actorOperand);
            track = (slot & 0xffffff00U) == 0x08880000U ? "Actor from launch"
                    : slot < 28                         ? actorTrackLabel(int(slot))
                                                        : "Scene / cast";
        } else if (a.kind == SceneActionKind::PlaceSprite || a.kind == SceneActionKind::MoveSprite)
            track = QString("Sprite %1").arg(c.operands[0] & 0xffff);
        else if (c.opcode == 0x46 || c.opcode == 0x63 || c.opcode == 0x64 || c.opcode == 0x66)
            track = QString("Sprite %1").arg(quint8(c.operands[0]));
        else if (a.timing != SceneActionTiming::None || c.opcode == 0x8e || c.opcode == 0x8f)
            track = "Logic / waits";

        const QString rawLabel = dialogueLabels_.value(a.command, a.name);
        QString singleLine = rawLabel;
        singleLine.replace('\r', ' ');
        singleLine.replace('\n', ' ');
        singleLine = singleLine.simplified();

        QString condition;
        for (const auto &choice : choices) {
            if (const int branch = choice.option(a.command)) {
                const auto answer = branchAnswers_.value(a.command);
                condition = answer.isEmpty() ? tr("Option %1").arg(branch) : tr("If “%1”").arg(answer);
                track = condition + " · " + track;
            }
        }
        if (!tracks.contains(track))
            tracks << track;
        const int r = tracks.indexOf(track);
        const int observed = times_.value(c.word, -1);

        bool hasDuration = false;
        int duration = 12;
        if (c.opcode == 7) {
            hasDuration = true;
            duration = qint32(c.operands[5]) > 0 ? int(c.operands[5]) : 24;
        } else if (c.opcode == 0x15 && c.operands.size() >= 5 && qint32(c.operands[4]) > 1) {
            hasDuration = true;
            duration = int(c.operands[4]);
        } else if (c.opcode == 0x1b && !c.operands.isEmpty() && qint32(c.operands[0]) > 1) {
            hasDuration = true;
            duration = int(c.operands[0]);
        } else if (c.opcode == 0x2c && c.operands.size() >= 5 && qint16(c.operands[4]) > 1) {
            hasDuration = true;
            duration = int(qint16(c.operands[4]));
        } else if (a.kind == SceneActionKind::MoveSprite) {
            hasDuration = true;
            duration = int(program_.commands[a.command + 2].operands[1]);
        } else if (a.timing == SceneActionTiming::Counter ||
                   a.timing == SceneActionTiming::SharedCounter) {
            hasDuration = true;
            const auto &f = a.fields.first();
            duration = int(
                f.text(program_.commands[a.command + f.commandOffset].operands[f.operand]).toLongLong());
        } else if (c.opcode == 0xbf) {
            hasDuration = true;
            duration = qBound(30, int(singleLine.size()) / 2 + 18, 56);
        }

        const int startTick = observed >= 0 ? observed : estimatedStart.value(a.command, 1);
        double x = gutter + startTick * pixelsPerTick_;
        const double w = hasDuration
                             ? qBound(58.0, duration * pixelsPerTick_, 420.0)
                             : qBound(52.0, 22.0 + singleLine.size() * 3.4, 96.0);
        auto &ends = laneEnds[r];
        int lane = 0;
        while (lane < ends.size() && ends[lane] > x + 0.5)
            ++lane;
        // Cap vertical lane stacking to 2 lanes per track so simultaneous setup commands
        // pack side-by-side cleanly instead of inflating a track into a tall empty band.
        if (lane >= 2) {
            lane = (ends[0] <= ends[1]) ? 0 : 1;
            x = qMax(x, ends[lane]);
        } else if (lane == ends.size()) {
            ends << 0.;
        }
        ends[lane] = x + w + 4;

        const QString tip = (condition.isEmpty() ? QString{} : condition + "\n") + rawLabel +
                            (observed < 0
                                 ? QString("\nEstimated around update %1 · Click to jump to this step.")
                                       .arg(startTick)
                                 : QString("\nStart: update %1").arg(observed));
        clips << Clip{a.command, r, lane, x, w, singleLine, tip, observed < 0, isSpeech};
        width = qMax(width, x + w + 24);
    }

    auto isObjectTrack = [](const QString &t) {
        return t.startsWith("Actor") || t.startsWith("Sprite") || t.contains(" (Actor ");
    };
    QVector<int> order;
    for (int r = 0; r < tracks.size(); ++r)
        order << r;
    std::stable_sort(order.begin(), order.end(),
                     [&](int a, int b) { return isObjectTrack(tracks[a]) > isObjectTrack(tracks[b]); });
    QVector<int> tops(tracks.size()), bottoms(tracks.size());
    int height = rulerHeight + 3;
    for (int r : order) {
        tops[r] = height;
        height += qMax(1, int(laneEnds.value(r).size())) * laneStride + trackPadding;
        bottoms[r] = height;
    }
    sceneHeight_ = height;

    const QFont baseFont = font();
    const QFontMetrics baseFm(baseFont);
    QFont rulerFont = baseFont;
    rulerFont.setPointSizeF(qMax(7.5, baseFont.pointSizeF() - 0.5));
    const QFontMetrics rulerFm(rulerFont);

    const double fullWidth = qMax(width, gutter + (qMax(reached, maxEstimatedTick_) + 60) * pixelsPerTick_);
    auto *rulerBg = scene()->addRect(0, 0, fullWidth, rulerHeight, QPen(QColor("#c6ab70")),
                                     QBrush(QColor("#f3e7c9")));
    rulerBg->setZValue(-2);

    auto *gutterHeader = scene()->addSimpleText("Track · Updates");
    gutterHeader->setFont(rulerFont);
    gutterHeader->setBrush(QColor("#5c4326"));
    gutterHeader->setPos(8, (rulerHeight - rulerFm.height()) / 2.0);
    gutterHeader->setZValue(-1);

    const int tickStep = adaptiveTickStep(pixelsPerTick_);
    const int maxRulerTick = int(std::ceil((fullWidth - gutter) / pixelsPerTick_));
    for (int t = 0; t <= maxRulerTick; t += tickStep) {
        const auto x = gutter + t * pixelsPerTick_;
        auto *grid = scene()->addLine(x, rulerHeight, x, height, QPen(QColor("#ded1ac")));
        grid->setZValue(-1);
        auto *tickMark = scene()->addLine(x, rulerHeight - 5, x, rulerHeight, QPen(QColor("#a98e54")));
        tickMark->setZValue(-1);
        auto *label = scene()->addSimpleText(QString::number(t));
        label->setFont(rulerFont);
        label->setBrush(QColor("#5c4326"));
        label->setPos(x + 4, (rulerHeight - rulerFm.height()) / 2.0);
        label->setZValue(-1);
    }

    for (int r = 0; r < tracks.size(); ++r) {
        trackLabels_ << qMakePair(QRectF(0, tops[r], gutter, bottoms[r] - tops[r]), tracks[r]);
        auto *name = scene()->addSimpleText(baseFm.elidedText(tracks[r], Qt::ElideRight, gutter - 14));
        name->setFont(baseFont);
        name->setBrush(QColor("#3a2614"));
        name->setPos(8, tops[r] + qMax(2, (laneStride - baseFm.height()) / 2));
        name->setToolTip(tracks[r]);
        scene()->addLine(0, bottoms[r], fullWidth, bottoms[r], QPen(QColor("#c6ab70")));
    }
    scene()->addLine(gutter, 0, gutter, height, QPen(QColor("#b89b5e")));

    for (const auto &c : clips) {
        const auto y = tops[c.track] + c.lane * laneStride + 2;
        const QColor fillColor = c.command == command_ ? QColor("#882c22")
                               : c.pending             ? (c.speech ? QColor("#e3eef5") : QColor("#eee2bf"))
                               : c.speech              ? QColor("#cfe6f5")
                                                       : QColor("#ecd49b");
        const QColor borderColor =
            c.speech && c.command != command_ ? QColor("#5488ad") : QColor("#b49356");
        auto *box = scene()->addRect(c.x, y, c.width, clipHeight, QPen(borderColor), QBrush(fillColor));
        box->setFlag(QGraphicsItem::ItemClipsChildrenToShape, true);
        box->setData(0, c.command);
        box->setToolTip(c.tip);

        const QString elided = baseFm.elidedText(c.label, Qt::ElideRight, qMax(14, int(c.width) - 10));
        auto *text = scene()->addSimpleText(elided);
        text->setFont(baseFont);
        text->setParentItem(box);
        text->setPos(c.x + 5, y + qMax(1, (clipHeight - baseFm.height()) / 2));
        text->setBrush(c.command == command_ ? Qt::white
                                             : QColor(c.speech ? "#1b364a" : "#442b15"));
        text->setData(0, c.command);
        text->setToolTip(c.tip);
    }

    playhead_ = new QGraphicsItemGroup;
    playhead_->setZValue(200);
    scene()->addItem(playhead_);
    playheadHalo_ = new QGraphicsRectItem(playhead_);
    playheadHalo_->setPen(Qt::NoPen);
    playheadLine_ = new QGraphicsLineItem(playhead_);
    playheadTip_ =
        new QGraphicsPolygonItem(QPolygonF{{-5.5, 16.0}, {5.5, 16.0}, {0.0, 22.0}}, playhead_);
    playheadCap_ = new QGraphicsRectItem(playhead_);
    playheadText_ = new QGraphicsSimpleTextItem(playhead_);
    syncPlayheadVisuals();

    scene()->setSceneRect(0, 0, fullWidth, height + 8);
    horizontalScrollBar()->setValue(horizontal);
    verticalScrollBar()->setValue(vertical);
}
void SceneTimeline::drawForeground(QPainter *painter, const QRectF &) {
    const double left = mapToScene(viewport()->rect().topLeft()).x();
    if (left <= 0.5)
        return;
    painter->save();
    painter->setFont(font());
    QFont rulerFont = font();
    rulerFont.setPointSizeF(qMax(7.5, font().pointSizeF() - 0.5));
    const QFontMetrics fm(font());

    painter->fillRect(QRectF(left - 1.0, 0, gutter + 1.0, rulerHeight + 3), QColor("#f3e7c9"));
    painter->setPen(QColor("#5c4326"));
    painter->setFont(rulerFont);
    painter->drawText(QRectF(left + 8.0, 0, gutter - 12.0, rulerHeight),
                      Qt::AlignLeft | Qt::AlignVCenter, "Track · Updates");
    painter->setPen(QColor("#c6ab70"));
    painter->drawLine(QPointF(left - 1.0, rulerHeight), QPointF(left + gutter, rulerHeight));

    painter->setFont(font());
    for (const auto &[row, label] : trackLabels_) {
        auto box = row.translated(left, 0);
        painter->fillRect(box.adjusted(-1.0, 0, 0, 0), backgroundBrush());
        painter->setPen(QColor("#3a2614"));
        painter->drawText(box.adjusted(8, qMax(2, (laneStride - fm.height()) / 2), -6, 0),
                          Qt::AlignLeft | Qt::AlignTop,
                          fm.elidedText(label, Qt::ElideRight, gutter - 14));
        painter->setPen(QColor("#c6ab70"));
        painter->drawLine(QPointF(left - 1.0, box.bottom()), box.bottomRight());
    }
    painter->setPen(QColor("#b89b5e"));
    painter->drawLine(QPointF(left + gutter, 0),
                      QPointF(left + gutter, scene()->sceneRect().height()));
    painter->restore();
}
void SceneTimeline::mousePressEvent(QMouseEvent *e) {
    if (e->position().x() < gutter && mapToScene(0, 0).x() > 0)
        return;
    if (e->button() == Qt::LeftButton) {
        const auto item = itemAt(e->position().toPoint());
        if (item && item->data(0).isValid()) {
            emit commandSelected(item->data(0).toInt());
            return;
        }
        const auto p = mapToScene(e->position().toPoint());
        if (p.x() >= gutter) {
            emit timeSelected(qMax(0, qRound((p.x() - gutter) / pixelsPerTick_)));
            return;
        }
    }
    QGraphicsView::mousePressEvent(e);
}
void SceneTimeline::mouseDoubleClickEvent(QMouseEvent *e) {
    if (e->position().x() < gutter && mapToScene(0, 0).x() > 0)
        return;
    const auto item = itemAt(e->position().toPoint());
    if (item && item->data(0).isValid()) {
        emit commandActivated(item->data(0).toInt());
        return;
    }
    QGraphicsView::mouseDoubleClickEvent(e);
}
void SceneTimeline::wheelEvent(QWheelEvent *e) {
    if (e->modifiers() & Qt::ControlModifier) {
        if (e->angleDelta().y() > 0)
            zoomIn();
        else if (e->angleDelta().y() < 0)
            zoomOut();
        e->accept();
        return;
    }
    QGraphicsView::wheelEvent(e);
}
} // namespace lordly
