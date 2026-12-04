#include "app/scene_timeline.h"
#include <QGraphicsItem>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <algorithm>
namespace lordly {
namespace {
constexpr int gutter = 168;
constexpr int rulerHeight = 28;
constexpr double pixelsPerTick = 4.;
} // namespace
SceneTimeline::SceneTimeline(QWidget *parent) : QGraphicsView(parent) {
    setObjectName("sceneTimeline");
    setScene(new QGraphicsScene(this));
    setMinimumHeight(160);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setBackgroundBrush(QColor("#faf3df"));
}
void SceneTimeline::setProgram(SceneId id, const DirectorProgram &p) {
    if (id_ == id && program_.source == p.source)
        return;
    const bool sameScene = (id_ == id);
    id_ = id;
    program_ = p;
    times_.clear();
    dialogueLabels_.clear();
    branchAnswers_.clear();
    if (!sameScene)
        castNames_.clear();
    command_ = -1;
    tick_ = 0;
    waitingForInput_ = false;
    rebuild();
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
    if (command_ == command)
        return;
    command_ = command;
    rebuild();
}
void SceneTimeline::syncPlayheadVisuals() {
    if (!playhead_)
        return;
    const double x = gutter + tick_ * pixelsPerTick;
    playhead_->setPos(x, 0);
    const QColor core = waitingForInput_ ? QColor("#d95f02") : QColor("#d62828");
    const QColor capFill = waitingForInput_ ? QColor("#c2410c") : QColor("#c92118");
    const QColor capBorder = waitingForInput_ ? QColor("#6b2404") : QColor("#5c1111");
    const QColor halo = waitingForInput_ ? QColor(217, 95, 2, 58) : QColor(214, 40, 40, 52);

    if (playheadHalo_) {
        playheadHalo_->setRect(-4.5, rulerHeight - 6, 9.0, qMax(10, sceneHeight_ - (rulerHeight - 6)));
        playheadHalo_->setBrush(halo);
    }
    if (playheadLine_) {
        playheadLine_->setLine(0, rulerHeight - 8, 0, sceneHeight_);
        playheadLine_->setPen(QPen(core, 3.0));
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
        const double capW = qMax(26.0, tr.width() + 12.0);
        const double capH = 17.0;
        double capLeft = -capW / 2.0;
        if (x + capLeft < gutter + 1.0)
            capLeft = (gutter + 1.0) - x;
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

    QMap<int, QVector<double>> laneEnds;
    double width = 1000;

    for (const auto &a : actions) {
        const auto &c = program_.commands[a.command];
        QString track = "Scene / camera";
        bool isSpeech = false;
        if (c.opcode == 0xbf) {
            isSpeech = (a.name != "Choice");
            if (isSpeech && c.operands.size() >= 13 && c.operands[3] < 28 && c.operands[12] == 0)
                track = actorTrackLabel(int(c.operands[3]));
            else
                track = "Dialogue / choices";
        } else if (a.actorOperand >= 0) {
            const auto slot = SceneActions::actorSlotWord(c, a.actorOperand);
            track = (slot & 0xffffff00U) == 0x08880000U ? "Actor from launch"
                    : slot < 28                         ? actorTrackLabel(int(slot))
                                                        : "Scene / cast";
        } else if (a.name == "Place sprite" || a.name == "Move sprite")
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

        int duration = 30;
        if (c.opcode == 7)
            duration = qint32(c.operands[5]) > 0 ? int(c.operands[5]) : 30;
        else if (a.name == "Move sprite")
            duration = int(program_.commands[a.command + 2].operands[1]);
        else if (a.timing == SceneActionTiming::Counter ||
                 a.timing == SceneActionTiming::SharedCounter) {
            const auto &f = a.fields.first();
            duration = int(
                f.text(program_.commands[a.command + f.commandOffset].operands[f.operand]).toLongLong());
        } else if (c.opcode == 0xbf) {
            duration = qBound(36, int(singleLine.size()) / 2 + 20, 56);
        }

        const int startTick = observed >= 0 ? observed : estimatedStart.value(a.command, 1);
        const double x = gutter + startTick * pixelsPerTick;
        const double w = qBound(120., duration * pixelsPerTick, 1200.);
        auto &ends = laneEnds[r];
        int lane = 0;
        while (lane < ends.size() && ends[lane] > x + 0.5)
            ++lane;
        if (lane == ends.size())
            ends << 0.;
        ends[lane] = x + w + 5;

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
    int height = rulerHeight + 4;
    for (int r : order) {
        tops[r] = height;
        height += qMax(1, int(laneEnds.value(r).size())) * 34 + 12;
        bottoms[r] = height;
    }
    sceneHeight_ = height;

    const QFont baseFont = font();
    const QFontMetrics baseFm(baseFont);
    QFont rulerFont = baseFont;
    rulerFont.setPointSizeF(qMax(7.5, baseFont.pointSizeF() - 0.5));

    const double fullWidth = qMax(width, gutter + (reached + 60) * pixelsPerTick);
    auto *rulerBg = scene()->addRect(0, 0, fullWidth, rulerHeight, QPen(QColor("#c6ab70")),
                                     QBrush(QColor("#f3e7c9")));
    rulerBg->setZValue(-2);

    for (int t = 0; t <= qMax(150, reached + 60); t += 30) {
        const auto x = gutter + t * pixelsPerTick;
        auto *grid = scene()->addLine(x, rulerHeight, x, height, QPen(QColor("#ded1ac")));
        grid->setZValue(-1);
        auto *tickMark = scene()->addLine(x, rulerHeight - 6, x, rulerHeight, QPen(QColor("#a98e54")));
        tickMark->setZValue(-1);
        auto *label = scene()->addSimpleText(QString::number(t) + " updates");
        label->setFont(rulerFont);
        label->setBrush(QColor("#5c4326"));
        label->setPos(x + 4, 5);
        label->setZValue(-1);
    }

    for (int r = 0; r < tracks.size(); ++r) {
        trackLabels_ << qMakePair(QRectF(0, tops[r], gutter, bottoms[r] - tops[r]), tracks[r]);
        auto *name = scene()->addSimpleText(baseFm.elidedText(tracks[r], Qt::ElideRight, gutter - 12));
        name->setFont(baseFont);
        name->setBrush(QColor("#3a2614"));
        name->setPos(6, tops[r] + 7);
        name->setToolTip(tracks[r]);
        scene()->addLine(0, bottoms[r], fullWidth, bottoms[r], QPen(QColor("#c6ab70")));
    }
    scene()->addLine(gutter, 0, gutter, height, QPen(QColor("#b89b5e")));

    for (const auto &c : clips) {
        const auto y = tops[c.track] + c.lane * 34 + 2;
        const QColor fillColor = c.command == command_ ? QColor("#882c22")
                               : c.pending             ? (c.speech ? QColor("#e3eef5") : QColor("#eee2bf"))
                               : c.speech              ? QColor("#cfe6f5")
                                                       : QColor("#ecd49b");
        const QColor borderColor =
            c.speech && c.command != command_ ? QColor("#5488ad") : QColor("#b49356");
        auto *box = scene()->addRect(c.x, y, c.width, 30, QPen(borderColor), QBrush(fillColor));
        box->setFlag(QGraphicsItem::ItemClipsChildrenToShape, true);
        box->setData(0, c.command);
        box->setToolTip(c.tip);

        const QString elided = baseFm.elidedText(c.label, Qt::ElideRight, qMax(16, int(c.width) - 12));
        auto *text = scene()->addSimpleText(elided);
        text->setFont(baseFont);
        text->setParentItem(box);
        text->setPos(c.x + 6, y + qMax(2, (30 - baseFm.height()) / 2));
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
        new QGraphicsPolygonItem(QPolygonF{{-6.5, 17.0}, {6.5, 17.0}, {0.0, 24.0}}, playhead_);
    playheadCap_ = new QGraphicsRectItem(playhead_);
    playheadText_ = new QGraphicsSimpleTextItem(playhead_);
    syncPlayheadVisuals();

    scene()->setSceneRect(0, 0, fullWidth, height + 10);
    horizontalScrollBar()->setValue(horizontal);
    verticalScrollBar()->setValue(vertical);
}
void SceneTimeline::drawForeground(QPainter *painter, const QRectF &) {
    const int left = mapToScene(0, 0).toPoint().x();
    if (left <= 0)
        return;
    painter->save();
    painter->setFont(font());
    painter->setPen(QColor("#3a2614"));
    painter->fillRect(QRectF(left, 0, gutter, rulerHeight + 4), QColor("#f3e7c9"));
    painter->setPen(QColor("#c6ab70"));
    painter->drawLine(QPointF(left, rulerHeight), QPointF(left + gutter, rulerHeight));
    const QFontMetrics fm(font());
    for (const auto &[row, label] : trackLabels_) {
        auto box = row.translated(left, 0);
        painter->fillRect(box, backgroundBrush());
        painter->setPen(QColor("#3a2614"));
        painter->drawText(box.adjusted(6, 7, -6, 0), Qt::AlignLeft | Qt::AlignTop,
                          fm.elidedText(label, Qt::ElideRight, gutter - 12));
        painter->setPen(QColor("#c6ab70"));
        painter->drawLine(box.bottomLeft(), box.bottomRight());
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
            emit timeSelected(qMax(0, qRound((p.x() - gutter) / pixelsPerTick)));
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
} // namespace lordly
