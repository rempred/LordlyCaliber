#include "app/scenario_route_editor.h"
#include "app/squad_order_editor.h"
#include "app/squad_route_steps.h"
#include "app/view_position.h"
#include "engine/avatar_artwork.h"
#include "engine/battlefield.h"
#include "engine/name_tables.h"
#include "engine/route_preview.h"
#include "engine/squad_members.h"
#include "engine/squad_route.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace lordly {
class OrdersRouteMapCanvas final : public QWidget {
  public:
    struct Marker {
        QPointF pos;
        QString label;
        QColor color;
        bool isSquad = false;
        bool selected = false;
        int squadRow = -1;
        int legionGroupId = 0;
        int legionSlot = -1;
        int legionParentMarker = -1;
    };
    struct StepBadge {
        int nodeRow = -1;
        QString number;
        QPointF pos;
    };
    OrdersRouteMapCanvas() {
        setObjectName("ordersRouteMap");
        setMinimumSize(210, 210);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
    }
    QImage terrain;
    QRectF boundary;
    QVector<Marker> markers;
    QVector<QPointF> route;
    bool routeReached = false, draftRoute = false;
    std::optional<QPointF> destination;
    QVector<QPair<QString, QRectF>> triggerAreas;
    QVector<StepBadge> stepBadges;
    int selectedStep = -1;
    bool picking = false;
    QString pickBanner;
    std::function<void(QPointF)> pointPicked;
    std::function<void()> cancelPick;
    std::function<void(int)> stepClicked;
    std::function<void(int)> squadClicked;

    void resetView() {
        zoom_ = 1.0;
        pan_ = {};
        update();
    }

  protected:
    QRectF mapArea() const {
        const qreal side = std::max(64.0, qreal(std::min(width(), height()) - 40)) * zoom_;
        const QPointF center = QPointF(width() / 2.0, height() / 2.0) + pan_;
        return {center.x() - side / 2.0, center.y() - side / 2.0, side, side};
    }
    QPointF toPixel(QPointF p) const {
        const auto a = mapArea();
        return {a.left() + p.x() / 256.0 * a.width(), a.top() + p.y() / 256.0 * a.height()};
    }
    QPointF fromPixel(QPointF px) const {
        const auto a = mapArea();
        return {(px.x() - a.left()) / a.width() * 256.0, (px.y() - a.top()) / a.height() * 256.0};
    }
    void paintEvent(QPaintEvent *) override {
        stepHits_.clear();
        squadHits_.clear();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), QColor("#101b24"));
        const auto area = mapArea();
        if (!terrain.isNull())
            p.drawImage(area, terrain);
        else
            p.fillRect(area, QColor("#1c2b36"));
        p.setPen(QPen(QColor("#5b7485"), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(area);
        if (boundary.isValid()) {
            p.setPen(QPen(QColor("#e8c56b"), 1.2, Qt::DashLine));
            p.drawRect(QRectF(toPixel(boundary.topLeft()), toPixel(boundary.bottomRight())));
        }
        for (const auto &[name, rect256] : triggerAreas) {
            const QRectF r(toPixel(rect256.topLeft()), toPixel(rect256.bottomRight()));
            p.setPen(QPen(QColor("#6de4ff"), 1.5, Qt::DashLine));
            p.setBrush(QColor(109, 228, 255, 38));
            p.drawRect(r);
            p.setPen(QColor("#c7f6ff"));
            p.setFont(QFont("Segoe UI", 8, QFont::Bold));
            p.drawText(r.topLeft() + QPointF(4, 13), name);
        }
        // Draw Legion formation chain links
        int activeLegion = 0;
        for (const auto &m : markers)
            if (m.selected && m.legionGroupId > 0)
                activeLegion = m.legionGroupId;
        for (int i = 0; i < markers.size(); ++i) {
            const auto &m = markers[i];
            if (!m.isSquad || m.legionSlot <= 0 || m.legionParentMarker < 0 ||
                m.legionParentMarker >= markers.size())
                continue;
            const bool hi = activeLegion > 0 && m.legionGroupId == activeLegion;
            p.setPen(QPen(hi ? QColor("#ffe885") : QColor(240, 194, 88, 190), hi ? 2.4 : 1.5));
            p.drawLine(toPixel(markers[m.legionParentMarker].pos), toPixel(m.pos));
        }
        if (route.size() >= 2) {
            QPainterPath path(toPixel(route.front()));
            for (int i = 1; i < route.size(); ++i)
                path.lineTo(toPixel(route[i]));
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(16, 24, 32, 200), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(path);
            p.setPen(QPen(routeReached ? QColor("#ffd86b") : QColor("#ff9d5c"), 2.6,
                          draftRoute ? Qt::DashLine : Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(path);
        }
        if (destination) {
            const QPointF dp = toPixel(*destination);
            p.setPen(QPen(QColor("#ffd86b"), 2));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(dp, 8, 8);
        }
        p.setFont(QFont("Segoe UI", 8));
        QVector<QRectF> placedLabels;
        for (const auto &m : markers) {
            const QPointF pt = toPixel(m.pos);
            if (m.isSquad) {
                const qreal rad = m.selected ? 7.5 : (m.legionSlot > 0 ? 4.2 : 5.2);
                p.setPen(QPen(m.selected ? QColor("#fff2a8")
                              : m.legionGroupId > 0 && m.legionSlot == 0 ? QColor("#ffd86b")
                                                                         : QColor("#141c24"),
                              m.selected ? 2.5 : 1.4));
                p.setBrush(m.color);
                p.drawEllipse(pt, rad, rad);
                squadHits_.append({m.squadRow, QRectF(pt - QPointF(10, 10), QSizeF(20, 20))});
            } else {
                p.setPen(QPen(QColor("#141c24"), 1));
                p.setBrush(m.color);
                p.drawRect(QRectF(pt - QPointF(4, 4), QSizeF(8, 8)));
            }
            if (!m.isSquad || m.selected) {
                const int tw = p.fontMetrics().horizontalAdvance(m.label) + 8;
                QRectF lbl(pt + QPointF(8, -9), QSizeF(tw, 17));
                lbl.moveLeft(std::clamp(lbl.left(), area.left() + 2,
                                        std::max(area.left() + 2, area.right() - tw - 2)));
                lbl.moveTop(std::clamp(lbl.top(), area.top() + 2,
                                       std::max(area.top() + 2, area.bottom() - 19)));
                for (int tries = 0; tries < 6; ++tries) {
                    if (std::none_of(placedLabels.begin(), placedLabels.end(),
                                     [&](const QRectF &o) { return o.intersects(lbl); }))
                        break;
                    lbl.translate(0, 18);
                    if (lbl.bottom() > area.bottom() - 2)
                        lbl.moveTop(std::max(area.top() + 2, pt.y() - 26));
                }
                placedLabels.append(lbl);
                p.fillRect(lbl, QColor(12, 20, 28, 205));
                p.setPen(m.selected ? QColor("#fff2a8") : QColor("#e8f0f6"));
                p.drawText(lbl.adjusted(4, 0, -2, 0), Qt::AlignVCenter, m.label);
            }
        }
        QVector<QRectF> badgeRects;
        for (const auto &b : stepBadges) {
            const QPointF anchor = toPixel(b.pos);
            const qreal bw = std::max(22, p.fontMetrics().horizontalAdvance(b.number) + 10);
            QRectF box(anchor + QPointF(8, -26), QSizeF(bw, 20));
            box.moveLeft(std::clamp(box.left(), 4.0, std::max(4.0, width() - bw - 4.0)));
            box.moveTop(std::clamp(box.top(), 4.0, std::max(4.0, height() - 46.0)));
            for (int t = 0; t < 8; ++t) {
                if (std::none_of(badgeRects.begin(), badgeRects.end(),
                                 [&](const QRectF &o) { return o.intersects(box); }))
                    break;
                box.translate(0, 22);
            }
            badgeRects.append(box);
            stepHits_.append({b.nodeRow, box});
            p.setPen(QPen(QColor("#6de4ff"), 1.4));
            p.drawLine(anchor, box.center());
            p.setBrush(b.nodeRow == selectedStep ? QColor("#fff2a8") : QColor("#263844"));
            p.drawRoundedRect(box, 4, 4);
            p.setPen(b.nodeRow == selectedStep ? QColor("#241c10") : Qt::white);
            p.drawText(box, Qt::AlignCenter, b.number);
        }
        if (picking && !pickBanner.isEmpty()) {
            const QRect banner(8, 8, width() - 16, 26);
            p.fillRect(banner, QColor(28, 52, 68, 235));
            p.setPen(QColor("#fff2a8"));
            p.drawText(banner.adjusted(8, 0, -8, 0), Qt::AlignVCenter, pickBanner);
        }
        p.setPen(QColor("#9cb3c2"));
        p.drawText(QRect(8, height() - 22, width() - 16, 18),
                   "Click step # or squad · Wheel: zoom · Right-drag: pan");
    }
    void mousePressEvent(QMouseEvent *e) override {
        lastMouse_ = e->position();
        if (e->button() == Qt::RightButton) {
            panning_ = true;
            return;
        }
        if (e->button() != Qt::LeftButton)
            return;
        if (picking && pointPicked) {
            pointPicked(fromPixel(e->position()));
            return;
        }
        for (auto it = stepHits_.crbegin(); it != stepHits_.crend(); ++it) {
            if (it->second.contains(e->position())) {
                if (stepClicked)
                    stepClicked(it->first);
                return;
            }
        }
        for (auto it = squadHits_.crbegin(); it != squadHits_.crend(); ++it) {
            if (it->second.contains(e->position())) {
                if (squadClicked)
                    squadClicked(it->first);
                return;
            }
        }
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (panning_) {
            pan_ += e->position() - lastMouse_;
            update();
        }
        lastMouse_ = e->position();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::RightButton)
            panning_ = false;
    }
    void wheelEvent(QWheelEvent *e) override {
        const auto before = fromPixel(e->position());
        zoom_ = std::clamp(zoom_ * std::pow(1.0015, e->angleDelta().y()), 0.6, 6.0);
        pan_ += e->position() - toPixel(before);
        update();
        e->accept();
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (e->key() == Qt::Key_Escape && picking && cancelPick) {
            cancelPick();
            return;
        }
        QWidget::keyPressEvent(e);
    }

  private:
    qreal zoom_ = 1.0;
    QPointF pan_, lastMouse_;
    bool panning_ = false;
    QVector<QPair<int, QRectF>> stepHits_;
    QVector<QPair<int, QRectF>> squadHits_;
};

namespace {
QComboBox *box(const char *name, const QStringList &labels = {}) {
    auto result = new QComboBox;
    result->setObjectName(name);
    result->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    result->setMinimumContentsLength(6);
    for (int i = 0; i < labels.size(); ++i)
        result->addItem(labels[i], i);
    return result;
}
void selectValue(QComboBox *box, int value) {
    int at = box->findData(value);
    if (at < 0) {
        box->addItem(QString("%1 · Preserved original value").arg(value), value);
        at = box->count() - 1;
    }
    box->setCurrentIndex(at);
}
QString squadDisplayName(const Project *project, const Scenario &s, int row) {
    const int src = u8(s.layout.deployments[row], 0) & 127;
    const int leader = u8(s.squads[row], 0);
    const QString cls = leader < project->records(Table::Classes).size()
                            ? QString(project->record(Table::Classes, leader).name).replace('\n', ' ')
                            : QString("Class %1").arg(leader);
    return QString("Squad %1 · %2").arg(src).arg(cls);
}
QString compassFacingLabel(int phase) {
    static const QStringList compass{
        {},
        "1 · South (Front)",
        "2 · South-East",
        "3 · East",
        "4 · North-East",
        "5 · North (Back)",
        "6 · North-West",
        "7 · West",
        "8 · South-West"};
    return (phase >= 1 && phase <= 8) ? compass[phase] : QString("Direction %1").arg(phase);
}
QIcon legionPatternIcon(int pattern) {
    QImage img(22, 22, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor("#8c734b"), 1.0));
    p.setBrush(QColor("#231c13"));
    p.drawRoundedRect(QRectF(0.5, 0.5, 21.0, 21.0), 4.0, 4.0);
    // Forward = up (-y), Left = left (-x) so the icon reads naturally facing upward.
    auto pt = [&](int slot) -> QPointF {
        const QPointF fl = LegionLayout::localOffset(pattern, slot);
        return {11.0 - fl.y() * 3.8, 11.0 - fl.x() * 3.8};
    };
    p.setPen(QPen(QColor("#c79b42"), 1.1));
    for (int s = 1; s < 5; ++s) {
        const int par = LegionLayout::chainParentSlot(pattern, s);
        if (par >= 0)
            p.drawLine(pt(par), pt(s));
    }
    for (int s = 4; s >= 0; --s) {
        p.setPen(Qt::NoPen);
        p.setBrush(s == 0 ? QColor("#ffe27a") : QColor("#d9a44b"));
        p.drawEllipse(pt(s), s == 0 ? 2.4 : 1.7, s == 0 ? 2.4 : 1.7);
    }
    return QIcon(QPixmap::fromImage(img));
}
QIcon squadLeaderBadge(Project *project, const ClassData &classes, int classId, bool allied) {
    QImage portrait;
    try {
        project->loadAvatarArtwork();
        if (project->avatarArtwork()) {
            const int sel = allied ? 0 : 1;
            auto words = project->avatarArtwork()->words(classes, classId, sel);
            if (words.isEmpty())
                words = project->avatarArtwork()->words(classes, classId, 1 - sel);
            if (!words.isEmpty())
                portrait = AvatarArtwork::render(words);
        }
    } catch (const Error &) {
    }
    if (portrait.isNull())
        return {};
    QImage badge(28, 28, QImage::Format_ARGB32_Premultiplied);
    badge.fill(Qt::transparent);
    QPainter p(&badge);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPainterPath clip;
    clip.addEllipse(QRectF(1.5, 1.5, 25.0, 25.0));
    p.save();
    p.setClipPath(clip);
    p.fillRect(badge.rect(), QColor("#1d1a16"));
    const int side = std::min(portrait.width(), portrait.height());
    p.drawImage(QRectF(1.5, 1.5, 25.0, 25.0), portrait,
                QRectF((portrait.width() - side) / 2.0, (portrait.height() - side) / 2.0, side, side));
    p.restore();
    p.setPen(QPen(allied ? QColor("#69c9f0") : QColor("#f08780"), 1.6));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QRectF(1.5, 1.5, 25.0, 25.0));
    return QIcon(QPixmap::fromImage(badge));
}
int combinedMovementType(const Project *project, const Scenario &s, const QVector<int> &rows) {
    const auto &classes = project->classData();
    const auto priority = project->movementTypes().priorityBytes();
    QVector<int> types;
    for (int r : rows) {
        const int src = (u8(s.layout.deployments[r], 0) & 127) + 1;
        if ((src == 31 && s.key != 8) ||
            (src == 32 && QSet<int>{39, 45, 46, 47, 60}.contains(s.key))) {
            types << 7;
            continue;
        }
        for (const auto &m : squadMembers(s.squads[r])) {
            if (m.classId >= 1 && m.classId < classes.entries().size()) {
                const int t = m.classId == 1 ? 2 : u8(classes.entries()[m.classId].record, 44);
                types << t;
            }
        }
    }
    for (auto p : priority)
        if (types.contains(quint8(p)))
            return quint8(p);
    return 7;
}
bool routeUsesEvade(const Scenario &s, int leaderRow) {
    const auto route = SquadRoute::read(s, leaderRow, false);
    for (int nr : route.rows) {
        if (nr < 0 || nr >= s.layout.nodes.size())
            continue;
        const int act = SquadRoute::action(s.layout.nodes[nr]);
        if (act == int(SquadBehavior::Evade) || act == int(SquadBehavior::EvadeAndIntercept) ||
            act == int(SquadBehavior::EvadeAndDefend))
            return true;
    }
    return false;
}
} // namespace

ScenarioRouteEditor::ScenarioRouteEditor(
    Project *project, std::function<void(const Scenarios &, const QString &)> commit,
    QWidget *parent, bool embeddedOnMap)
    : QWidget(parent), project_(project), commit_(std::move(commit)),
      embeddedOnMap_(embeddedOnMap) {
    setObjectName("scenarioRoutesEditor");
    auto outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(6);

    routeSquad_ = box("behaviorSquad");
    routeSquad_->setIconSize(QSize(24, 24));
    routeSquad_->setMinimumContentsLength(8);
    strategy_ = box("routeSquadStrategy");
    strategy_->setMinimumContentsLength(6);
    facing_ = box("routeSquadFacing");
    facing_->setMinimumContentsLength(6);
    for (int i = 1; i <= 8; ++i)
        facing_->addItem(compassFacingLabel(i), i);

    QVBoxLayout *layout = nullptr;
    if (embeddedOnMap_) {
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
        auto headerForm = new QFormLayout;
        headerForm->setContentsMargins(0, 2, 0, 0);
        headerForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
        headerForm->setVerticalSpacing(5);
        headerForm->addRow("Squad", routeSquad_);
        auto tacticsRow = new QHBoxLayout;
        tacticsRow->setContentsMargins(0, 0, 0, 0);
        tacticsRow->setSpacing(6);
        tacticsRow->addWidget(strategy_, 1);
        tacticsRow->addWidget(new QLabel("Facing"));
        tacticsRow->addWidget(facing_, 1);
        headerForm->addRow("Strategy", tacticsRow);
        outer->addLayout(headerForm);
        layout = outer;
    } else {
        auto topBar = new QHBoxLayout;
        topBar->setContentsMargins(6, 4, 6, 0);
        topBar->setSpacing(6);
        topBar->addWidget(new QLabel("Squad"));
        topBar->addWidget(routeSquad_, 2);
        topBar->addWidget(new QLabel("Battle strategy"));
        topBar->addWidget(strategy_, 1);
        topBar->addWidget(new QLabel("Facing"));
        topBar->addWidget(facing_, 1);
        auto openMapBtn = new QPushButton("Show on Map");
        openMapBtn->setObjectName("routeOpenOnMap");
        auto fitMiniBtn = new QPushButton("Fit route map");
        fitMiniBtn->setObjectName("ordersRouteMapFit");
        topBar->addWidget(fitMiniBtn);
        topBar->addWidget(openMapBtn);
        outer->addLayout(topBar);

        auto mainSplit = new QSplitter(Qt::Horizontal);
        mainSplit->setChildrenCollapsible(false);
        outer->addWidget(mainSplit, 1);

        auto mapPane = new QWidget;
        auto mapPaneLayout = new QVBoxLayout(mapPane);
        mapPaneLayout->setContentsMargins(6, 0, 4, 6);
        mapPaneLayout->setSpacing(4);
        miniMap_ = new OrdersRouteMapCanvas;
        mapPaneLayout->addWidget(miniMap_, 1);
        miniMapStatus_ = new QLabel;
        miniMapStatus_->setObjectName("ordersRouteMapStatus");
        miniMapStatus_->setWordWrap(true);
        mapPaneLayout->addWidget(miniMapStatus_);
        mainSplit->addWidget(mapPane);
        connect(fitMiniBtn, &QPushButton::clicked, miniMap_, &OrdersRouteMapCanvas::resetView);
        connect(openMapBtn, &QPushButton::clicked, this, [this] {
            if (openSquadOnMap && routeSquad_->currentIndex() >= 0)
                openSquadOnMap(routeSquad_->currentData().toInt());
        });

        auto scroll = new QScrollArea;
        scroll->setObjectName("scenarioOrdersScroll");
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto content = new QWidget;
        layout = new QVBoxLayout(content);
        layout->setSpacing(8);
        scroll->setWidget(content);
        mainSplit->addWidget(scroll);
        mainSplit->setSizes({460, 720});
    }

    // Compact Legion formation card
    legionCard_ = new QGroupBox("Legion formation");
    legionCard_->setObjectName("legionCard");
    legionCard_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto legionLayout = new QVBoxLayout(legionCard_);
    legionLayout->setSpacing(5);
    legionStatus_ = new QLabel;
    legionStatus_->setObjectName("legionStatus");
    legionStatus_->setWordWrap(true);
    legionLayout->addWidget(legionStatus_);

    legionPatternRow_ = new QWidget;
    auto patLayout = new QHBoxLayout(legionPatternRow_);
    patLayout->setContentsMargins(0, 0, 0, 0);
    patLayout->setSpacing(6);
    patLayout->addWidget(new QLabel("Pattern"));
    legionPattern_ = box("legionPattern");
    legionPattern_->setIconSize(QSize(22, 22));
    for (int p = 0; p < LegionLayout::patternCount; ++p)
        legionPattern_->addItem(legionPatternIcon(p), LegionLayout::patternName(p), p);
    patLayout->addWidget(legionPattern_, 1);
    legionLayout->addWidget(legionPatternRow_);

    auto legionBtns = new QHBoxLayout;
    legionBtns->setSpacing(4);
    legionCreateNext_ = new QPushButton("Create Legion with next squad");
    legionCreateNext_->setObjectName("legionCreateNext");
    legionAddNext_ = new QPushButton("Add next squad");
    legionAddNext_->setObjectName("legionAddNext");
    legionJoinPrev_ = new QPushButton("Join previous Legion");
    legionJoinPrev_->setObjectName("legionJoinPrev");
    legionLeave_ = new QPushButton("Leave Legion");
    legionLeave_->setObjectName("legionLeave");
    legionSelectLeader_ = new QPushButton("Select leader");
    legionSelectLeader_->setObjectName("legionSelectLeader");
    for (auto *b : {legionCreateNext_, legionAddNext_, legionJoinPrev_, legionLeave_,
                    legionSelectLeader_})
        legionBtns->addWidget(b);
    legionBtns->addStretch();
    legionLayout->addLayout(legionBtns);

    legionBehaviorNote_ = new QLabel;
    legionBehaviorNote_->setObjectName("legionBehaviorNote");
    legionBehaviorNote_->setWordWrap(true);
    legionLayout->addWidget(legionBehaviorNote_);
    layout->addWidget(legionCard_);

    // Orders & patrol route box
    auto route = new QGroupBox("Orders && patrol route");
    route->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto routeLayout = new QVBoxLayout(route);
    routeLayout->setSpacing(6);

    // Route Assignment Bar
    startBar_ = new QWidget;
    auto startLay = new QVBoxLayout(startBar_);
    startLay->setContentsMargins(0, 0, 0, 0);
    startLay->setSpacing(4);
    auto startRow = new QHBoxLayout;
    startRow->setContentsMargins(0, 0, 0, 0);
    startRow->setSpacing(6);
    startRow->addWidget(new QLabel("Starting order"));
    routeStart_ = box("behaviorStart");
    startRow->addWidget(routeStart_, 1);
    startLay->addLayout(startRow);
    routeDormant_ = new QCheckBox("Wait dormant until <15 active enemies");
    routeDormant_->setObjectName("behaviorDormant");
    routeDormant_->setToolTip(
        "Encodes deployment[6] as 20 to 38 so this squad stays dormant until fewer than 15 enemies are active.");
    startLay->addWidget(routeDormant_);
    routeLayout->addWidget(startBar_);

    // Follower Post-Disband Fallback Order card
    followerFallbackBox_ = new QGroupBox("Post-disband fallback order (used if leader falls)");
    followerFallbackBox_->setObjectName("followerFallbackBox");
    auto fbLay = new QVBoxLayout(followerFallbackBox_);
    fbLay->setSpacing(4);
    auto fbRow = new QHBoxLayout;
    fbRow->setContentsMargins(0, 0, 0, 0);
    fbRow->setSpacing(6);
    fbRow->addWidget(new QLabel("Fallback order"));
    fallbackStart_ = box("followerFallbackStart");
    fbRow->addWidget(fallbackStart_, 1);
    fallbackInspectBtn_ = new QPushButton("Edit fallback node");
    fallbackInspectBtn_->setObjectName("followerFallbackInspect");
    fbRow->addWidget(fallbackInspectBtn_);
    fbLay->addLayout(fbRow);
    fallbackDormant_ = new QCheckBox("Wait dormant until <15 active enemies");
    fallbackDormant_->setObjectName("followerFallbackDormant");
    fbLay->addWidget(fallbackDormant_);
    followerFallbackBox_->hide();
    routeLayout->addWidget(followerFallbackBox_);

    routeSummary_ = new QTextBrowser;
    routeSummary_->setObjectName("behaviorSummary");
    routeSummary_->setOpenLinks(false);
    routeSummary_->setMaximumHeight(125);
    routeSummary_->setStyleSheet(
        "#behaviorSummary {"
        "  background: #faf2df;"
        "  border: 1px solid #d1ba90;"
        "  border-radius: 5px;"
        "  padding: 4px;"
        "}");
    routeLayout->addWidget(routeSummary_);

    routeSteps_ = new SquadRouteSteps(project_, commit_);
    if (!embeddedOnMap_)
        routeSteps_->setObjectName("ordersRouteSteps");
    routeSteps_->selectLeader = [this](int row) { selectSquad(row); };
    routeLayout->addWidget(routeSteps_);

    if (embeddedOnMap_) {
        replaceOrders_ = new QCheckBox("Replace entire route with one command...");
        replaceOrders_->setObjectName("mapReplaceRoute");
        routeLayout->addWidget(replaceOrders_);
    }

    orders_ = new SquadOrderEditor(project_, commit_);
    orders_->setObjectName(embeddedOnMap_ ? "mapSimpleOrders" : "routeSquadOrders");
    orders_->selectLeader = [this](int row) { selectSquad(row); };
    routeLayout->addWidget(orders_);

    if (replaceOrders_) {
        connect(replaceOrders_, &QCheckBox::toggled, this, [this](bool on) {
            orders_->setVisible(on || routeSteps_->route().rows.isEmpty());
        });
    }

    createRoute_ = new QPushButton(embeddedOnMap_ ? "Create step list from current order"
                                                  : "Create step-by-step patrol from current order");
    createRoute_->setObjectName(embeddedOnMap_ ? "mapCreateRoute" : "ordersCreateRoute");
    routeLayout->addWidget(createRoute_);
    connect(createRoute_, &QPushButton::clicked, this, [this] {
        const int sq = routeSquad_->currentIndex() >= 0 ? routeSquad_->currentData().toInt() : -1;
        if (key_ < 0 || sq < 0)
            return;
        const int startCode = u8(project_->scenarios()->scenario(key_).layout.deployments[sq], 6);
        const int baseCode = startCode >= 20 ? startCode - 19 : startCode;
        const SquadBehavior initial = baseCode == 2   ? SquadBehavior::GuardAndFace
                                      : baseCode == 3 ? SquadBehavior::Intercept
                                                      : SquadBehavior::Guard;
        change("Create squad route steps", [this, sq, initial](Scenarios &s) {
            s.setSquadCommand(key_, sq, {initial}, project_->classData());
        });
    });

    layout->addWidget(route);

    notice_ = new QLabel;
    notice_->setObjectName("routeNotice");
    notice_->setWordWrap(true);
    layout->addWidget(notice_);
    layout->addStretch();

    if (miniMap_) {
        auto beginMiniPick = [this](bool on) {
            miniMap_->picking = on;
            miniMap_->pickBanner =
                on ? (routeSteps_->isPicking()
                          ? routeSteps_->pickPrompt()
                          : QStringLiteral("Click a destination on the route map. Escape cancels."))
                   : QString();
            miniMap_->setCursor(on ? Qt::CrossCursor : Qt::ArrowCursor);
            if (on)
                miniMap_->setFocus();
            miniMap_->update();
        };
        orders_->enableMapPicking([this, beginMiniPick](bool on) {
            if (on)
                routeSteps_->cancelPick();
            beginMiniPick(on);
        });
        routeSteps_->picking = [this, beginMiniPick](bool on) {
            if (on)
                orders_->cancelPick();
            beginMiniPick(on);
        };
        miniMap_->cancelPick = [this] {
            orders_->cancelPick();
            routeSteps_->cancelPick();
        };
        miniMap_->pointPicked = [this](QPointF pt) {
            const int minimum = routeSteps_->isPickingArea() ? 0 : 1;
            if (pt.x() < minimum || pt.x() > 255 || pt.y() < minimum || pt.y() > 255) {
                notice_->setText("Choose a point inside the mission map (0 to 255).");
                return;
            }
            const QPoint pos(qRound(pt.x()), qRound(pt.y()));
            if (routeSteps_->isPicking())
                routeSteps_->setDestination(pos);
            else
                orders_->setDestination(pos);
        };
        miniMap_->stepClicked = [this](int row) { routeSteps_->selectNode(row); };
        miniMap_->squadClicked = [this](int sqRow) { selectSquad(sqRow); };
    }
    orders_->stateChanged = [this] {
        if (replaceOrders_ && orders_->hasDraft() && !replaceOrders_->isChecked()) {
            const QSignalBlocker b(replaceOrders_);
            replaceOrders_->setChecked(true);
            orders_->setVisible(true);
        }
        if (!loading_) {
            showLegionCard();
            updateMiniMap();
            if (routePreviewChanged)
                routePreviewChanged();
        }
    };
    routeSteps_->stateChanged = orders_->stateChanged;

    connect(strategy_, &QComboBox::activated, this, [this] { changeBehaviorFields(); });
    connect(facing_, &QComboBox::activated, this, [this] { changeBehaviorFields(); });
    connect(routeStart_, &QComboBox::activated, this, [this] { applyStartOrder(false); });
    connect(routeDormant_, &QCheckBox::toggled, this, [this] {
        if (!loading_)
            applyStartOrder(false);
    });
    connect(fallbackStart_, &QComboBox::activated, this, [this] { applyStartOrder(true); });
    connect(fallbackDormant_, &QCheckBox::toggled, this, [this] {
        if (!loading_)
            applyStartOrder(true);
    });
    connect(fallbackInspectBtn_, &QPushButton::clicked, this, [this] {
        const int sq = selectedSquadRow();
        if (key_ < 0 || sq < 0)
            return;
        const int raw = u8(project_->scenarios()->scenario(key_).layout.deployments[sq], 6);
        const int id = raw >= 20 ? raw - 19 : raw;
        if (id >= 4)
            selectNode(id - 4);
    });

    // Legion actions
    connect(legionPattern_, &QComboBox::activated, this, [this] {
        const int sq = selectedSquadRow();
        if (loading_ || key_ < 0 || sq < 0)
            return;
        const int pat = legionPattern_->currentData().toInt();
        change("Change Legion formation pattern", [this, sq, pat](Scenarios &s) {
            const auto leg = LegionLayout::legionForSquad(s.scenario(key_).layout, sq);
            if (!leg)
                return;
            for (int r : leg->memberRows)
                s.setRouteGroup(key_, r, leg->groupId, pat, project_->classData());
        });
    });
    connect(legionCreateNext_, &QPushButton::clicked, this, [this] {
        const int sq = selectedSquadRow();
        if (key_ < 0 || sq < 0)
            return;
        change("Create Legion", [this, sq](Scenarios &s) {
            const auto &e = s.scenario(key_).layout;
            if (sq + 1 >= e.deployments.size())
                return;
            const int gid = LegionLayout::nextAvailableGroupId(e);
            const int pat = 5; // Wedge Shift default
            s.setRouteGroup(key_, sq, gid, pat, project_->classData());
            s.setRouteGroup(key_, sq + 1, gid, pat, project_->classData());
            // Align follower placement to leader's starting position.
            auto fd = s.scenario(key_).layout.deployments[sq + 1];
            const auto &ld = s.scenario(key_).layout.deployments[sq];
            put8(fd, 3, u8(ld, 3));
            put8(fd, 4, u8(ld, 4));
            s.setDeployment(key_, sq + 1, fd, project_->classData());
        });
    });
    connect(legionAddNext_, &QPushButton::clicked, this, [this] {
        const int sq = selectedSquadRow();
        if (key_ < 0 || sq < 0)
            return;
        change("Add squad to Legion", [this, sq](Scenarios &s) {
            const auto &e = s.scenario(key_).layout;
            const auto leg = LegionLayout::legionForSquad(e, sq);
            if (!leg || leg->memberRows.size() >= LegionLayout::maxMembers)
                return;
            const int nextRow = leg->memberRows.last() + 1;
            if (nextRow >= e.deployments.size() || LegionLayout::groupAt(e, nextRow) != 0)
                return;
            s.setRouteGroup(key_, nextRow, leg->groupId, leg->pattern, project_->classData());
            auto fd = s.scenario(key_).layout.deployments[nextRow];
            const auto &ld = s.scenario(key_).layout.deployments[leg->leaderRow];
            put8(fd, 3, u8(ld, 3));
            put8(fd, 4, u8(ld, 4));
            s.setDeployment(key_, nextRow, fd, project_->classData());
        });
    });
    connect(legionJoinPrev_, &QPushButton::clicked, this, [this] {
        const int sq = selectedSquadRow();
        if (key_ < 0 || sq < 1)
            return;
        change("Join adjacent Legion", [this, sq](Scenarios &s) {
            const auto &e = s.scenario(key_).layout;
            const auto leg = LegionLayout::legionForSquad(e, sq - 1);
            if (!leg || leg->memberRows.size() >= LegionLayout::maxMembers)
                return;
            s.setRouteGroup(key_, sq, leg->groupId, leg->pattern, project_->classData());
            auto fd = s.scenario(key_).layout.deployments[sq];
            const auto &ld = s.scenario(key_).layout.deployments[leg->leaderRow];
            put8(fd, 3, u8(ld, 3));
            put8(fd, 4, u8(ld, 4));
            s.setDeployment(key_, sq, fd, project_->classData());
        });
    });
    connect(legionLeave_, &QPushButton::clicked, this, [this] {
        const int sq = selectedSquadRow();
        if (key_ < 0 || sq < 0)
            return;
        change("Leave Legion", [this, sq](Scenarios &s) {
            const auto &e = s.scenario(key_).layout;
            const auto leg = LegionLayout::legionForSquad(e, sq);
            if (!leg)
                return;
            const int idx = int(leg->memberRows.indexOf(sq));
            const bool splitsMiddle = idx > 0 && idx + 1 < leg->memberRows.size();
            if (splitsMiddle) {
                // Reassign trailing fragment to a fresh group ID (or make it independent if singleton)
                const int trailCount = int(leg->memberRows.size()) - (idx + 1);
                const int newGid = trailCount > 1 ? LegionLayout::nextAvailableGroupId(e) : 0;
                for (int k = idx + 1; k < leg->memberRows.size(); ++k)
                    s.setRouteGroup(key_, leg->memberRows[k], newGid, newGid ? leg->pattern : 0,
                                    project_->classData());
            }
            s.setRouteGroup(key_, sq, 0, 0, project_->classData());
            // If only 1 member remains on the leading side, dissolve singleton cleanly.
            if (leg->memberRows.size() == 2) {
                const int other = leg->memberRows[0] == sq ? leg->memberRows[1] : leg->memberRows[0];
                s.setRouteGroup(key_, other, 0, 0, project_->classData());
            } else if (splitsMiddle && idx == 1) {
                s.setRouteGroup(key_, leg->memberRows[0], 0, 0, project_->classData());
            }
        });
    });
    connect(legionSelectLeader_, &QPushButton::clicked, this, [this] {
        const int sq = selectedSquadRow();
        if (key_ < 0 || sq < 0)
            return;
        const int leader = LegionLayout::leaderRow(project_->scenarios()->scenario(key_).layout, sq);
        if (leader >= 0 && leader != sq)
            selectSquad(leader);
    });

    connect(routeSquad_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_ || key_ < 0)
            return;
        const int row = routeSquad_->currentData().toInt();
        showBehaviorFields();
        showLegionCard();
        showStartControls();
        showSquadRoute();
        showCommand();
        updateMiniMap();
        if (squadSelected)
            squadSelected(row);
    });
    connect(routeSummary_, &QTextBrowser::anchorClicked, this, [this](const QUrl &link) {
        const int id = link.toString().toInt();
        const auto &nodes = project_->scenarios()->scenario(key_).layout.nodes;
        for (int i = 0; i < nodes.size(); ++i)
            if (u8(nodes[i], 0) == id) {
                selectNode(i);
                break;
            }
    });
    setEnabled(false);
}

void ScenarioRouteEditor::populateOrderCombo(QComboBox *combo, const Scenario &s) const {
    combo->clear();
    combo->addItem("1 · Guard post (hold still)", 1);
    combo->addItem("2 · Defend post & face enemies", 2);
    combo->addItem("3 · Guard post & intercept nearby", 3);
    for (int i = 0; i < s.layout.nodes.size(); ++i) {
        const auto &node = s.layout.nodes[i];
        const int id = u8(node, 0);
        int uses = 0;
        for (const auto &d : s.layout.deployments) {
            const int st = u8(d, 6);
            if (st == id || (st >= 20 && st - 19 == id))
                ++uses;
        }
        const QString tag = uses == 0 ? QStringLiteral(" (Unused)")
                                      : QString(" (%1 squad%2)").arg(uses).arg(uses == 1 ? "" : "s");
        combo->addItem(QString("Node %1 · %2%3").arg(id).arg(SquadRoute::actionName(node), tag), id);
    }
}

void ScenarioRouteEditor::showBehaviorFields() {
    if (key_ < 0 || routeSquad_->currentIndex() < 0)
        return;
    const int row = routeSquad_->currentData().toInt();
    const auto &s = project_->scenarios()->scenario(key_);
    if (row < 0 || row >= s.layout.deployments.size())
        return;
    const QSignalBlocker b1(strategy_), b2(facing_);
    const auto &d = s.layout.deployments[row];
    strategy_->clear();
    const auto strategies = NameTables::squadTacticNames(project_->rom());
    const QStringList strategyTips{
        "Attacks choose a random eligible target.",
        "Prefers highest current HP and disables combo magic.",
        "Prefers the enemy leader when targetable.",
        "Prefers the target expected to take the highest simulated damage."};
    for (int i = 0; i < strategies.size(); ++i) {
        strategy_->addItem(strategies[i], i + 1);
        if (i < strategyTips.size())
            strategy_->setItemData(i, strategyTips[i], Qt::ToolTipRole);
    }
    const int curStrat = u8(d, 8);
    if (strategy_->findData(curStrat) < 0)
        strategy_->addItem(QString("Keep unknown (%1)").arg(curStrat), curStrat);
    strategy_->setCurrentIndex(strategy_->findData(curStrat));
    selectValue(facing_, u8(d, 5));
}

void ScenarioRouteEditor::changeBehaviorFields() {
    if (loading_ || key_ < 0 || routeSquad_->currentIndex() < 0)
        return;
    const int row = routeSquad_->currentData().toInt();
    change("Change squad battle strategy / facing", [this, row](Scenarios &s) {
        auto d = s.scenario(key_).layout.deployments[row];
        put8(d, 8, quint8(strategy_->currentData().toInt()));
        put8(d, 5, quint8(facing_->currentData().toInt()));
        s.setDeployment(key_, row, d, project_->classData());
    });
}

void ScenarioRouteEditor::showLegionCard() {
    const int row = selectedSquadRow();
    if (key_ < 0 || row < 0 || !project_->scenarios()->entries().contains(key_)) {
        legionCard_->setVisible(false);
        return;
    }
    const auto &s = project_->scenarios()->scenario(key_);
    const auto &e = s.layout;
    if (row >= e.deployments.size()) {
        legionCard_->setVisible(false);
        return;
    }
    legionCard_->setVisible(true);
    const auto leg = LegionLayout::legionForSquad(e, row);
    const bool inLegion = leg.has_value() && leg->memberRows.size() > 1;
    const bool hasGroupByte = leg.has_value();
    const bool isLeader = hasGroupByte && leg->leaderRow == row;
    const bool isFollower = hasGroupByte && leg->leaderRow != row;
    const int totalLegions = int(LegionLayout::legions(e).size());

    if (inLegion) {
        const int slot = int(leg->memberRows.indexOf(row));
        if (isLeader) {
            legionStatus_->setText(
                QString("Legion %1 Leader (%2/5 squads) · %3")
                    .arg(leg->groupId)
                    .arg(leg->memberRows.size())
                    .arg(LegionLayout::patternShortName(leg->pattern)));
        } else {
            legionStatus_->setText(
                QString("Legion %1 Follower (slot %2/%3 of %4) · %5")
                    .arg(leg->groupId)
                    .arg(slot + 1)
                    .arg(leg->memberRows.size())
                    .arg(squadDisplayName(project_, s, leg->leaderRow))
                    .arg(LegionLayout::patternShortName(leg->pattern)));
        }
    } else if (hasGroupByte) {
        legionStatus_->setText(
            QString("Legion %1 (1/5 squads) · Add the next squad to form a multi-squad Legion.")
                .arg(leg->groupId));
    } else {
        legionStatus_->setText("Independent squad (not in a Legion)");
    }

    legionPatternRow_->setVisible(hasGroupByte);
    if (hasGroupByte) {
        const QSignalBlocker b(legionPattern_);
        selectValue(legionPattern_, leg->pattern);
    }

    const bool nextIsFree =
        (row + 1 < e.deployments.size()) && LegionLayout::groupAt(e, row + 1) == 0;
    const bool canCreate = !hasGroupByte && nextIsFree && totalLegions < LegionLayout::maxLegions;
    const bool canAddNext =
        hasGroupByte && leg->memberRows.size() < LegionLayout::maxMembers &&
        (leg->memberRows.last() + 1 < e.deployments.size()) &&
        LegionLayout::groupAt(e, leg->memberRows.last() + 1) == 0;
    const auto prevLeg = row > 0 ? LegionLayout::legionForSquad(e, row - 1) : std::optional<LegionInfo>{};
    const bool canJoinPrev =
        !hasGroupByte && prevLeg.has_value() && prevLeg->memberRows.size() < LegionLayout::maxMembers;

    legionCreateNext_->setVisible(canCreate);
    legionAddNext_->setVisible(canAddNext);
    legionJoinPrev_->setVisible(canJoinPrev);
    legionLeave_->setVisible(hasGroupByte);
    legionSelectLeader_->setVisible(isFollower);

    if (inLegion) {
        const int mvType = combinedMovementType(project_, s, leg->memberRows);
        const QString mvName = project_->movementTypes().entries().contains(mvType)
                                   ? project_->movementTypes().entries()[mvType].name
                                   : QString("Type %1").arg(mvType);
        QStringList notes;
        notes << QString("Combined movement: %1 · Size terrain slowdown: %2x (%3 squads)")
                     .arg(mvName)
                     .arg(LegionLayout::terrainSlowdown(int(leg->memberRows.size())), 0, 'f', 2)
                     .arg(leg->memberRows.size());
        if (leg->pattern == 0)
            notes << "Pattern 0 (Single-File Column) disables Legion Charge Support.";
        if (routeUsesEvade(s, leg->leaderRow))
            notes << "Warning: Legion leaders ignore idle Evade/Avoidance in the N64 engine; they will hold position instead of fleeing nearby enemies.";
        legionBehaviorNote_->setText(notes.join('\n'));
        legionBehaviorNote_->setStyleSheet(
            routeUsesEvade(s, leg->leaderRow) ? "color: #8f4700; font-weight: 600;" : "color: #5c4932;");
        legionBehaviorNote_->setVisible(true);
    } else {
        legionBehaviorNote_->clear();
        legionBehaviorNote_->setVisible(false);
    }
}

void ScenarioRouteEditor::showStartControls() {
    const int row = selectedSquadRow();
    if (key_ < 0 || row < 0 || !project_->scenarios()->entries().contains(key_)) {
        startBar_->setVisible(false);
        followerFallbackBox_->setVisible(false);
        return;
    }
    const auto &s = project_->scenarios()->scenario(key_);
    if (row >= s.layout.deployments.size()) {
        startBar_->setVisible(false);
        followerFallbackBox_->setVisible(false);
        return;
    }
    const int leader = LegionLayout::leaderRow(s.layout, row);
    const bool isFollower = (leader != row);

    const QSignalBlocker b1(routeStart_), b2(routeDormant_), b3(fallbackStart_), b4(fallbackDormant_);
    populateOrderCombo(routeStart_, s);
    const int leaderRaw = u8(s.layout.deployments[leader], 6);
    const bool leaderDormant = leaderRaw >= 20;
    const int leaderBase = leaderDormant ? leaderRaw - 19 : leaderRaw;
    selectValue(routeStart_, leaderBase);
    routeDormant_->setChecked(leaderDormant);
    startBar_->setVisible(true);
    startBar_->setEnabled(!isFollower);

    followerFallbackBox_->setVisible(isFollower);
    if (isFollower) {
        populateOrderCombo(fallbackStart_, s);
        const int ownRaw = u8(s.layout.deployments[row], 6);
        const bool ownDormant = ownRaw >= 20;
        const int ownBase = ownDormant ? ownRaw - 19 : ownRaw;
        selectValue(fallbackStart_, ownBase);
        fallbackDormant_->setChecked(ownDormant);
        fallbackInspectBtn_->setVisible(ownBase >= 4 && ownBase < 4 + s.layout.nodes.size());
    }
}

void ScenarioRouteEditor::applyStartOrder(bool forFollowerFallback) {
    const int row = selectedSquadRow();
    if (loading_ || key_ < 0 || row < 0)
        return;
    auto *cb = forFollowerFallback ? fallbackStart_ : routeStart_;
    auto *dorm = forFollowerFallback ? fallbackDormant_ : routeDormant_;
    const int baseId = cb->currentData().toInt();
    const int encoded = dorm->isChecked() && baseId >= 1 && baseId <= 19 ? baseId + 19 : baseId;
    change(forFollowerFallback ? "Change follower fallback order" : "Change squad starting order",
           [this, row, encoded](Scenarios &s) {
               auto d = s.scenario(key_).layout.deployments[row];
               put8(d, 6, quint8(encoded));
               s.setDeployment(key_, row, d, project_->classData());
           });
}

void ScenarioRouteEditor::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (miniMapDirty_)
        updateMiniMap();
}

void ScenarioRouteEditor::updateMiniMap() {
    if (!miniMap_)
        return;
    if (!isVisible() && key_ >= 1) {
        miniMapDirty_ = true;
        return;
    }
    miniMapDirty_ = false;
    miniMap_->markers.clear();
    miniMap_->route.clear();
    miniMap_->triggerAreas.clear();
    miniMap_->stepBadges.clear();
    miniMap_->destination.reset();
    miniMap_->draftRoute = false;
    miniMap_->routeReached = false;
    miniMapStatus_->clear();
    if (key_ < 1) {
        miniMap_->terrain = {};
        miniMap_->boundary = {};
        miniMap_->update();
        return;
    }
    const int squad = routeSquad_->currentIndex() >= 0 ? routeSquad_->currentData().toInt() : -1;
    try {
        if (!maps_.contains(key_))
            maps_[key_] = ScenarioMap::load(project_->rom(), key_);
        auto map = maps_[key_];
        QVector<quint16> siteFlags;
        if (project_->world()) {
            const auto &w = *project_->world();
            const auto &sc = w.scenario(key_);
            for (int i = 0; i < w.siteCount(key_); ++i) {
                const int id = u16(sc.sites, 1 + i * 4);
                siteFlags << quint16(u16(w.town(id), 25) + u16(sc.sites, 3 + i * 4));
            }
        }
        bool hasMapEdits = false;
        try {
            project_->loadMapEdits();
            map.points = project_->mapEdits()->points(key_);
            miniMap_->boundary = project_->mapEdits()->boundary(key_);
            hasMapEdits = true;
        } catch (const Error &) {
            miniMap_->boundary = {};
        }
        QString cacheKey = QString::number(key_);
        if (hasMapEdits)
            cacheKey += ':' + QString::number(project_->mapEdits()->revision(key_));
        if (!terrainCache_.contains(cacheKey)) {
            QImage img;
            try {
                const auto field = Battlefield::load(
                    project_->rom(), key_, siteFlags,
                    hasMapEdits ? project_->mapEdits()->model(key_) : QByteArray());
                img = field.render(map.bounds);
            } catch (const Error &) {
                if (map.image) {
                    img = QImage(reinterpret_cast<const uchar *>(map.image->rgba.constData()),
                                 map.image->width, map.image->height, map.image->width * 4,
                                 QImage::Format_RGBA8888)
                              .copy();
                }
            }
            if (!img.isNull())
                terrainCache_.insert(cacheKey, new QImage(img), std::max(1, int(img.sizeInBytes() / 1024)));
        }
        miniMap_->terrain = terrainCache_.contains(cacheKey) ? *terrainCache_.object(cacheKey) : QImage{};

        auto toGrid = [&](std::optional<QPointF> wpt) -> std::optional<QPointF> {
            if (!wpt)
                return {};
            return QPointF((wpt->x() - map.bounds.left()) / map.bounds.width() * 256.0,
                           (wpt->y() - map.bounds.top()) / map.bounds.height() * 256.0);
        };
        if (project_->world()) {
            const auto &w = *project_->world();
            const auto &sc = w.scenario(key_);
            for (int i = 0; i < w.siteCount(key_); ++i) {
                const int id = u16(sc.sites, 1 + i * 4);
                if (const auto gp = toGrid(map.placement(ScenarioMap::sitePointIndex(key_, i) + 1, 0)))
                    miniMap_->markers.append({*gp, w.townName(id), QColor("#c9b4eb"), false, false, -1});
            }
        }
        const auto &s = project_->scenarios()->scenario(key_);
        QMap<int, LegionInfo> squadLegion;
        for (const auto &leg : LegionLayout::legions(s.layout))
            if (leg.memberRows.size() > 1)
                for (int r : leg.memberRows)
                    squadLegion.insert(r, leg);
        QMap<int, int> squadToMarkerIdx;
        for (int i = 0; i < s.layout.deployments.size(); ++i) {
            const auto &d = s.layout.deployments[i];
            std::optional<QPointF> worldPos = map.placement(u8(d, 3), u8(d, 4));
            int lGroup = 0, lSlot = -1;
            if (squadLegion.contains(i)) {
                const auto &leg = squadLegion[i];
                lGroup = leg.groupId;
                lSlot = int(leg.memberRows.indexOf(i));
                if (lSlot > 0) {
                    const auto &ld = s.layout.deployments[leg.leaderRow];
                    if (const auto lp = map.placement(u8(ld, 3), u8(ld, 4)))
                        worldPos = *lp + LegionLayout::worldOffset(leg.pattern, lSlot, u8(ld, 5));
                }
            }
            if (const auto gp = toGrid(worldPos)) {
                squadToMarkerIdx[i] = int(miniMap_->markers.size());
                miniMap_->markers.append({*gp,
                                          squadDisplayName(project_, s, i),
                                          u8(d, 0) & 128 ? QColor("#69c9f0") : QColor("#f08780"),
                                          true,
                                          i == squad,
                                          i,
                                          lGroup,
                                          lSlot,
                                          -1});
            }
        }
        for (auto it = squadLegion.cbegin(); it != squadLegion.cend(); ++it) {
            const int i = it.key();
            if (!squadToMarkerIdx.contains(i))
                continue;
            const auto &leg = it.value();
            const int slot = int(leg.memberRows.indexOf(i));
            const int pSlot = LegionLayout::chainParentSlot(leg.pattern, slot);
            if (pSlot >= 0 && pSlot < leg.memberRows.size() &&
                squadToMarkerIdx.contains(leg.memberRows[pSlot])) {
                miniMap_->markers[squadToMarkerIdx[i]].legionParentMarker =
                    squadToMarkerIdx[leg.memberRows[pSlot]];
            }
        }
        if (squad >= 0 && squad < s.layout.deployments.size() && hasMapEdits) {
            miniMap_->triggerAreas = routeSteps_->triggerAreas();
            miniMap_->selectedStep = routeSteps_->selectedNode();
            auto tempScenarios = *project_->scenarios();
            const auto draft = orders_->previewCommand();
            if (draft) {
                tempScenarios.setSquadCommand(key_, squad, *draft, project_->classData());
                miniMap_->draftRoute = true;
            }
            const auto cmd = draft ? draft : tempScenarios.squadCommand(key_, squad);
            if (cmd && isMovingBehavior(cmd->behavior) &&
                (draft || routeSteps_->route().rows.isEmpty())) {
                miniMap_->destination = toGrid(map.placement(cmd->x, cmd->z));
            }
            const auto prev =
                RoutePreview::squad(project_->rom(), tempScenarios, project_->classData(),
                                    *project_->mapEdits(), key_, squad, &project_->movementTypes());
            miniMap_->route = prev.points;
            miniMap_->routeReached = prev.reachable;
            miniMapStatus_->setText((draft ? "Pending order preview: " : "") + prev.message);
            const auto &rt = routeSteps_->route();
            if (rt.leader >= 0 && rt.leader < s.layout.deployments.size() && !rt.rows.isEmpty()) {
                for (int r : rt.rows) {
                    if (r < 0 || r >= s.layout.nodes.size())
                        continue;
                    const auto &n = s.layout.nodes[r];
                    std::optional<QPointF> bp;
                    if (u8(n, 1) == 1 && u8(n, 4))
                        bp = toGrid(map.placement(u8(n, 4), u8(n, 5)));
                    else {
                        const auto &ld = s.layout.deployments[rt.leader];
                        bp = toGrid(map.placement(u8(ld, 3), u8(ld, 4)));
                    }
                    if (bp)
                        miniMap_->stepBadges.append({r, QString::number(rt.number(r + 4)), *bp});
                }
            }
        }
    } catch (const Error &e) {
        miniMapStatus_->setText(QString::fromUtf8(e.what()));
    }
    miniMap_->update();
}

void ScenarioRouteEditor::refresh(int key) {
    orders_->cancelPick();
    routeSteps_->cancelPick();
    const ViewPosition keepView(this, key_ == key);
    const bool validScenario = key >= 0 && project_->scenarios()->entries().contains(key);
    setEnabled(validScenario);
    if (!validScenario) {
        key_ = -1;
        updateMiniMap();
        return;
    }
    if (key != key_ && miniMap_)
        miniMap_->resetView();
    key_ = key;
    loading_ = true;
    const auto &s = project_->scenarios()->scenario(key_);
    const auto classes = project_->classData();
    const int squadRow = routeSquad_->currentData().toInt();
    routeSquad_->clear();
    for (int row = 0; row < s.squads.size(); ++row) {
        const bool allied = row < s.layout.deployments.size() && (u8(s.layout.deployments[row], 0) & 128);
        QString label = squadDisplayName(project_, s, row);
        if (const auto leg = LegionLayout::legionForSquad(s.layout, row)) {
            if (leg->memberRows.size() > 1) {
                const int slot = int(leg->memberRows.indexOf(row));
                label += slot == 0 ? QString(" [L%1 Leader]").arg(leg->groupId)
                                   : QString(" [L%1 #%2]").arg(leg->groupId).arg(slot + 1);
            }
        }
        routeSquad_->addItem(squadLeaderBadge(project_, classes, u8(s.squads[row], 0), allied),
                             label, row);
    }
    routeSquad_->setCurrentIndex(std::max(0, routeSquad_->findData(squadRow)));
    showBehaviorFields();
    showLegionCard();
    showStartControls();
    loading_ = false;
    notice_->clear();
    showSquadRoute();
    showCommand();
    updateMiniMap();
}

void ScenarioRouteEditor::showCommand() {
    const int sq = routeSquad_->currentIndex() < 0 ? -1 : routeSquad_->currentData().toInt();
    const bool hasScenario = key_ >= 0 && project_->scenarios()->entries().contains(key_);
    const int validSq =
        (hasScenario && sq >= 0 && sq < project_->scenarios()->scenario(key_).layout.deployments.size())
            ? sq
            : -1;
    orders_->refresh(key_, validSq);
    routeSteps_->refresh(key_, validSq);
    if (replaceOrders_) {
        const bool hasSteps = routeSteps_->showAllNodes() || !routeSteps_->route().rows.isEmpty();
        replaceOrders_->setVisible(hasSteps);
        if (orders_->hasDraft() && hasSteps && !replaceOrders_->isChecked()) {
            const QSignalBlocker b(replaceOrders_);
            replaceOrders_->setChecked(true);
        }
        orders_->setVisible(!hasSteps || replaceOrders_->isChecked());
    }
    const int startCode =
        validSq >= 0 ? u8(project_->scenarios()->scenario(key_).layout.deployments[validSq], 6) : 0;
    const int baseCode = startCode >= 20 ? startCode - 19 : startCode;
    const bool canSeedSteps =
        validSq >= 0 && routeSteps_->route().rows.isEmpty() && !routeSteps_->showAllNodes() &&
        (baseCode == 1 || baseCode == 2 || baseCode == 3) &&
        routeSteps_->route().leader == validSq;
    createRoute_->setVisible(canSeedSteps);
    if (routePreviewChanged)
        routePreviewChanged();
}

void ScenarioRouteEditor::showSquadRoute() {
    if (key_ < 0 || !project_->scenarios()->entries().contains(key_) || routeSquad_->currentIndex() < 0) {
        routeSummary_->clear();
        return;
    }
    const auto &s = project_->scenarios()->scenario(key_);
    const int sqRow = routeSquad_->currentData().toInt();
    if (sqRow < 0 || sqRow >= s.layout.deployments.size()) {
        routeSummary_->clear();
        return;
    }
    QMap<int, QString> siteNames, squadNames;
    if (project_->world()) {
        const auto &w = *project_->world();
        const auto &sites = w.scenario(key_).sites;
        for (int i = 0; i < w.siteCount(key_); ++i)
            siteNames[i + 1] = w.townName(u16(sites, 1 + i * 4));
    }
    for (int i = 0; i < s.squads.size(); ++i)
        squadNames[u8(s.layout.deployments[i], 0) & 127] = squadDisplayName(project_, s, i);

    const auto route = SquadRoute::read(s, sqRow);
    const int leaderRow = route.leader >= 0 ? route.leader : sqRow;
    auto targetLink = [&](int id) -> QString {
        if (id == 0)
            return QStringLiteral("stay on this step");
        if (id == 1 || id == 2 || id == 3 || id == 255)
            return SquadRoute::builtinNodeName(id).toHtmlEscaped();
        if (id >= 20)
            return SquadRoute::builtinNodeName(id, &s.layout).toHtmlEscaped();
        const int stepNum = route.number(id);
        return stepNum > 0 ? QString("<a href=\"%1\">Step %2 (Node %1)</a>").arg(id).arg(stepNum)
                           : QString("<a href=\"%1\">Node %1</a>").arg(id);
    };

    const int startCode = u8(s.layout.deployments[leaderRow], 6);
    QString html = "<b>" + routeSquad_->currentText().toHtmlEscaped() + "</b>";
    html += " · <span style=\"color:#5c4932;\">" +
            SquadRoute::retreatPolicyName(u8(s.layout.deployments[sqRow], 7)).toHtmlEscaped() +
            "</span><br>";
    if (leaderRow != sqRow) {
        html += "<i>Active orders follow Legion leader " +
                squadDisplayName(project_, s, leaderRow).toHtmlEscaped() + ".</i><br>";
    }
    if (startCode >= 20) {
        html += "<b>Starts:</b> " +
                SquadRoute::builtinNodeName(startCode, &s.layout).toHtmlEscaped() + ".<br>";
    } else if (startCode < 4 || startCode == 255) {
        html += "<b>Behavior:</b> " + targetLink(startCode) + " (no scripted transitions).<br>";
    }

    QList<int> pending{startCode >= 20 ? startCode - 19 : startCode};
    QSet<int> seen;
    while (!pending.isEmpty()) {
        const int rawId = pending.takeFirst();
        const int id = rawId >= 20 ? rawId - 19 : rawId;
        if (seen.contains(id) || id < 4 || id == 255)
            continue;
        seen.insert(id);
        const auto found = std::find_if(s.layout.nodes.cbegin(), s.layout.nodes.cend(),
                                        [id](const auto &n) { return u8(n, 0) == id; });
        if (found == s.layout.nodes.cend())
            continue;
        const auto &n = *found;
        QString action = SquadRoute::actionName(n).toHtmlEscaped();
        if (u8(n, 1) == 1) {
            QStringList places;
            for (int at : {4, 6, 8}) {
                if (!u8(n, at))
                    break;
                if (u8(n, at + 1)) {
                    places << QString("map position %1, %2").arg(u8(n, at)).arg(u8(n, at + 1));
                } else {
                    const int point = u8(n, at);
                    places << siteNames.value(point, QString("scenario point %1").arg(point));
                }
            }
            if (!places.isEmpty())
                action += " &rarr; <b>" + places.join(" &rarr; ").toHtmlEscaped() + "</b>";
        }
        auto condText = [&](int cid) -> QString {
            if (!cid)
                return QStringLiteral("immediately");
            QString text = SquadRoute::conditionName(s.layout, cid, &siteNames, &squadNames);
            const int sep = text.indexOf(" · ");
            if (sep > 0)
                text = text.mid(sep + 3);
            return text.toHtmlEscaped();
        };
        QString transition;
        if (!u8(n, 17)) {
            transition = "Stays on this step";
        } else if (SquadRoute::isKind14Node(n, &s.layout)) {
            transition = "4-way site branch (2/3/4/7) &rarr; " + targetLink(u8(n, 14)) + " / " +
                         targetLink(u8(n, 15)) + " / " + targetLink(u8(n, 16)) + " / " +
                         targetLink(u8(n, 17));
            for (int at : {14, 15, 16})
                if (u8(n, at))
                    pending << u8(n, at);
        } else if (SquadRoute::isKind20Node(n, &s.layout)) {
            transition = "Mission 54 stage-flag cycle &rarr; " + targetLink(u8(n, 17));
        } else if (SquadRoute::extended(n, &s.layout)) {
            transition = "Preserved mission script &rarr; " + targetLink(u8(n, 17));
        } else if (u8(n, 11) == 1) {
            transition = "Changes if " + condText(u8(n, 10)) + " &rarr; " +
                         targetLink(u8(n, 16)) + "; else if " + condText(u8(n, 12)) +
                         " &rarr; " + targetLink(u8(n, 17));
            pending << u8(n, 16);
        } else if (!u8(n, 10) && !u8(n, 11)) {
            transition = "Then immediately &rarr; " + targetLink(u8(n, 17));
        } else {
            QString cond = condText(u8(n, 10));
            const int count = SquadRoute::conditionChainCount(n, &s.layout);
            for (int term = 1; term < count; ++term) {
                const int op = u8(n, 11 + (term - 1) * 2);
                const int cid = u8(n, 10 + term * 2);
                cond += (op == 3 ? " <b>OR</b> " : " <b>AND</b> ") + condText(cid);
            }
            transition = "Changes when " + cond + " &rarr; " + targetLink(u8(n, 17));
        }
        html += targetLink(id) + ": " + action + ". " + transition + ".<br>";
        if (u8(n, 17))
            pending << u8(n, 17);
    }
    routeSummary_->setHtml(html);
}

int ScenarioRouteEditor::selectedSquadRow() const {
    return routeSquad_->currentIndex() < 0 ? -1 : routeSquad_->currentData().toInt();
}

void ScenarioRouteEditor::selectSquad(int row) {
    const int index = routeSquad_->findData(row);
    if (index >= 0)
        routeSquad_->setCurrentIndex(index);
}

void ScenarioRouteEditor::selectNode(int row) {
    routeSteps_->selectNode(row);
}

void ScenarioRouteEditor::selectDraft(const QString &kind, int row) {
    if (kind == "node")
        selectNode(row);
    else if (kind == "group" || kind == "start")
        selectSquad(row);
}

void ScenarioRouteEditor::change(const QString &label, const std::function<void(Scenarios &)> &edit) {
    try {
        auto next = *project_->scenarios();
        edit(next);
        if (next.json() != project_->scenarios()->json()) {
            commit_(next, label);
            refresh(key_);
            notice_->setText("Saved. Undo restores the previous route.");
        }
    } catch (const Error &e) {
        notice_->setText(QString::fromUtf8(e.what()));
        refresh(key_);
    }
}
} // namespace lordly
