#include "app/scenario_route_editor.h"
#include "app/pending_edits.h"
#include "app/shared_impact.h"
#include "app/squad_order_editor.h"
#include "app/squad_route_steps.h"
#include "app/view_position.h"
#include "engine/avatar_artwork.h"
#include "engine/battlefield.h"
#include "engine/name_tables.h"
#include "engine/route_preview.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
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
                const qreal rad = m.selected ? 7.5 : 5.0;
                p.setPen(QPen(m.selected ? QColor("#fff2a8") : QColor("#141c24"),
                              m.selected ? 2.5 : 1.2));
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
QSpinBox *byte(const QString &name) {
    auto result = new QSpinBox;
    result->setObjectName(name);
    result->setRange(0, 255);
    return result;
}
void select(QComboBox *box, int value) {
    int at = box->findData(value);
    if (at < 0) {
        box->addItem(QString("%1 · Preserved original value").arg(value), value);
        at = box->count() - 1;
    }
    box->setCurrentIndex(at);
}
QString kindName(int kind) {
    return SquadRoute::conditionKindName(kind);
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

    auto route = new QGroupBox("Orders && patrol route");
    route->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto routeLayout = new QVBoxLayout(route);
    routeLayout->setSpacing(6);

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
    routeSteps_->advanced = [this](int row) { selectNode(row); };
    routeSteps_->selectLeader = [this](int row) { selectSquad(row); };
    routeLayout->addWidget(routeSteps_);

    if (embeddedOnMap_) {
        replaceOrders_ = new QCheckBox("Replace entire route with one command…");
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
        const SquadBehavior initial = startCode == 2   ? SquadBehavior::GuardAndFace
                                      : startCode == 3 ? SquadBehavior::Intercept
                                                       : SquadBehavior::Guard;
        change("Create squad route steps", [this, sq, initial](Scenarios &s) {
            s.setSquadCommand(key_, sq, {initial}, project_->classData());
        });
    });

    layout->addWidget(route);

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
                notice_->setText("Choose a point inside the mission map (0–255).");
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
            updateMiniMap();
            if (routePreviewChanged)
                routePreviewChanged();
        }
    };
    routeSteps_->stateChanged = orders_->stateChanged;

    routeStart_ = box("behaviorStart");
    auto startChoices = new QHBoxLayout;
    startChoices->addWidget(new QLabel("Starting step"));
    startChoices->addWidget(routeStart_, 1);
    auto assign = new QPushButton("Assign start");
    assign->setObjectName("behaviorAssign");
    startChoices->addWidget(assign);

    advancedToggle_ = new QCheckBox("Advanced routes && conditions");
    advancedToggle_->setObjectName("scenarioRouteAdvanced");
    advancedToggle_->setToolTip("Inspect and edit raw movement nodes, condition predicates, and squad groups.");
    layout->addWidget(advancedToggle_);
    advanced_ = new QWidget;
    advanced_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    auto advancedLayout = new QVBoxLayout(advanced_);
    advancedLayout->setContentsMargins(0, 0, 0, 0);
    auto advHint = new QLabel("Raw nodes, predicates, and squad groups. Click Apply below to commit.");
    advHint->setWordWrap(true);
    advancedLayout->addWidget(advHint);
    advancedLayout->addLayout(startChoices);
    layout->addWidget(advanced_, embeddedOnMap_ ? 0 : 1);
    advanced_->hide();
    connect(advancedToggle_, &QCheckBox::toggled, this, [this](bool on) {
        advanced_->setVisible(on);
        updateGeometry();
        if (auto *p = parentWidget())
            p->updateGeometry();
    });

    connect(strategy_, &QComboBox::activated, this, [this] { changeBehaviorFields(); });
    connect(facing_, &QComboBox::activated, this, [this] { changeBehaviorFields(); });

    connect(routeSquad_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_ || key_ < 0)
            return;
        const auto &s = project_->scenarios()->scenario(key_);
        const int row = routeSquad_->currentData().toInt();
        if (row >= 0 && row < s.layout.deployments.size()) {
            restoreStart();
            if (row > 0 && !drafts_.contains(draftKey("group", groupSquad_->currentData().toInt()))) {
                const int gIdx = groupSquad_->findData(row);
                if (gIdx >= 0)
                    groupSquad_->setCurrentIndex(gIdx);
            }
        }
        showBehaviorFields();
        showSquadRoute();
        showCommand();
        updateMiniMap();
        if (squadSelected)
            squadSelected(row);
    });
    connect(routeStart_, &QComboBox::currentIndexChanged, this, [this] {
        if (!loading_ && key_ >= 0 && routeSquad_->currentIndex() >= 0) {
            const int row = routeSquad_->currentData().toInt();
            const auto &deps = project_->scenarios()->scenario(key_).layout.deployments;
            if (row < 0 || row >= deps.size())
                return;
            const auto source = deps[row].mid(6, 1);
            const auto key = draftKey("start", row);
            if (routeStart_->currentData().toInt() == u8(source, 0))
                drafts_.remove(key);
            else
                drafts_[key] = {drafts_.contains(key) ? drafts_[key].source : source,
                                {{"start", routeStart_->currentData()}}};
            pending_->notify();
            showSquadRoute();
        }
    });
    connect(routeSummary_, &QTextBrowser::anchorClicked, this, [this](const QUrl &link) {
        const int id = link.toString().toInt();
        const auto &nodes = project_->scenarios()->scenario(key_).layout.nodes;
        for (int i = 0; i < nodes.size(); ++i)
            if (u8(nodes[i], 0) == id) {
                if (routeSteps_->isVisible())
                    routeSteps_->selectNode(i);
                else
                    selectNode(i);
                break;
            }
    });
    connect(assign, &QPushButton::clicked, this, [this] {
        if (routeSquad_->currentIndex() < 0)
            return;
        change("Assign squad behavior", [this](Scenarios &s) {
            const int row = routeSquad_->currentData().toInt();
            auto deployment = s.scenario(key_).layout.deployments[row];
            checkDraft("start", row, deployment.mid(6, 1));
            put8(deployment, 6, quint8(routeStart_->currentData().toInt()));
            s.setDeployment(key_, row, deployment, project_->classData());
            drafts_.remove(draftKey("start", row));
        });
    });

    auto tabs = new QTabWidget;
    tabs->setObjectName("scenarioRouteTabs");
    tabs->tabBar()->setUsesScrollButtons(true);
    tabs->tabBar()->setExpanding(false);
    advancedLayout->addWidget(tabs, embeddedOnMap_ ? 0 : 1);
    auto nodePage = new QWidget;
    auto nodeLayout = new QVBoxLayout(nodePage);
    QSplitter *split = nullptr;
    if (!embeddedOnMap_) {
        split = new QSplitter(Qt::Horizontal);
        nodeLayout->addWidget(split, 1);
    }
    nodes_ = new QListWidget;
    nodes_->setObjectName("scenarioNodes");
    if (embeddedOnMap_) {
        nodes_->setMinimumHeight(100);
        nodes_->setMaximumHeight(145);
        nodeLayout->addWidget(nodes_);
    } else {
        split->addWidget(nodes_);
    }
    nodeDetails_ = new QWidget;
    auto nodeForm = new QFormLayout(nodeDetails_);
    nodeForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    nodeKind_ = box("routeKind", {"Stationary stance", "Move to waypoint", "Dormant gate"});
    nodeForm->addRow("Kind", nodeKind_);
    move_ = box("routeMove",
                {"Direct (ignore side targets)", "Advance & engage enemies", "Evade enemies"});
    wait_ = box("routeWait",
                {"Guard (hold still)", "Intercept nearby enemies", "Defend post & face enemies"});
    nodeForm->addRow("Travel style", move_);
    nodeForm->addRow("Arrival / idle stance", wait_);
    placement_ = box("routePlacement", {"Scenario point", "Map coordinates"});
    nodeForm->addRow("Waypoint destination", placement_);
    nodePointSiteLabel_ = new QLabel("Scenario town");
    nodePointSite_ = box("routePointTown");
    nodeForm->addRow(nodePointSiteLabel_, nodePointSite_);
    x_ = byte("routeX");
    z_ = byte("routeZ");
    z_->setMinimum(1);
    nodeForm->addRow("Point / X", x_);
    nodeForm->addRow("Z", z_);
    connect(nodePointSite_, &QComboBox::activated, this, [this] {
        if (!loading_ && nodePointSite_->currentData().toInt() > 0)
            x_->setValue(nodePointSite_->currentData().toInt());
    });
    conditionA_ = box("routeConditionA");
    conditionB_ = box("routeConditionB");
    gate_ = box("routeGate", {"Single condition", "Branch choice", "AND", "OR"});
    nodeForm->addRow("Condition A", conditionA_);
    nodeForm->addRow("Gate", gate_);
    nodeForm->addRow("Condition B", conditionB_);
    next_ = box("routeNext");
    fork_ = box("routeFork");
    nodeForm->addRow("Then / Branch B", next_);
    nodeForm->addRow("Branch A", fork_);
    extension_ = new QLabel;
    extension_->setWordWrap(true);
    nodeForm->addRow(extension_);
    auto nodeApply = new QPushButton("Apply node");
    nodeApply->setObjectName("routeNodeApply");
    nodeForm->addRow(nodeApply);
    discardNode_ = new QPushButton("Discard pending step");
    discardNode_->setObjectName("routeDiscardNode");
    nodeForm->addRow(discardNode_);
    connect(discardNode_, &QPushButton::clicked, this, [this] {
        drafts_.remove(draftKey("node", nodeRow_));
        showNode();
    });
    nodeImpact_ = new QLabel;
    nodeImpact_->setObjectName("routeStepImpact");
    nodeImpact_->setWordWrap(true);
    nodeDetails_->layout()->addWidget(nodeImpact_);
    if (embeddedOnMap_) {
        nodeLayout->addWidget(nodeDetails_);
    } else {
        split->addWidget(nodeDetails_);
        split->setSizes({300, 620});
    }
    auto actions = new QHBoxLayout;
    auto addNode = new QPushButton("Add node");
    addNode->setObjectName("routeNodeAdd");
    auto removeNode = new QPushButton("Remove node");
    removeNode->setObjectName("routeNodeRemove");
    actions->addWidget(addNode);
    actions->addWidget(removeNode);
    actions->addStretch();
    nodeLayout->addLayout(actions);
    tabs->addTab(nodePage, "Movement nodes");

    auto conditionPage = new QWidget;
    auto conditionLayout = new QVBoxLayout(conditionPage);
    QSplitter *conditionSplit = nullptr;
    if (!embeddedOnMap_) {
        conditionSplit = new QSplitter(Qt::Horizontal);
        conditionLayout->addWidget(conditionSplit, 1);
    }
    conditions_ = new QListWidget;
    conditions_->setObjectName("scenarioConditions");
    if (embeddedOnMap_) {
        conditions_->setMinimumHeight(92);
        conditions_->setMaximumHeight(135);
        conditionLayout->addWidget(conditions_);
    } else {
        conditionSplit->addWidget(conditions_);
    }
    conditionDetails_ = new QWidget;
    auto conditionForm = new QFormLayout(conditionDetails_);
    conditionForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    conditionKind_ = box("routeConditionKind");
    for (const int kind : {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 16, 19, 21, 22, 23, 24, 25, 26, 27})
        conditionKind_->addItem(kindName(kind), kind);
    conditionForm->addRow("Predicate", conditionKind_);
    conditionTargetLabel_ = new QLabel("Named target");
    conditionTargetCombo_ = box("routeConditionTargetPicker");
    conditionForm->addRow(conditionTargetLabel_, conditionTargetCombo_);
    for (int at = 2; at < 10; ++at) {
        auto input = byte(QString("routePayload_%1").arg(at));
        auto label = new QLabel;
        payload_ << input;
        payloadLabels_ << label;
        conditionForm->addRow(label, input);
    }
    connect(conditionTargetCombo_, &QComboBox::activated, this, [this] {
        if (!loading_ && conditionTargetCombo_->currentIndex() >= 0)
            payload_[4]->setValue(conditionTargetCombo_->currentData().toInt());
    });
    rawPayloadToggle_ = new QCheckBox("Show preserved raw bytes");
    rawPayloadToggle_->setObjectName("routeConditionRawBytes");
    conditionForm->addRow(rawPayloadToggle_);
    connect(rawPayloadToggle_, &QCheckBox::toggled, this, [this] { conditionLabels(); });
    conditionNote_ =
        new QLabel("Active fields for the selected predicate are shown above; preserved flag/mask bytes stay intact unless edited.");
    conditionNote_->setWordWrap(true);
    conditionForm->addRow(conditionNote_);
    auto conditionApply = new QPushButton("Apply condition");
    conditionApply->setObjectName("routeConditionApply");
    conditionForm->addRow(conditionApply);
    discardCondition_ = new QPushButton("Discard pending condition");
    discardCondition_->setObjectName("routeDiscardCondition");
    conditionForm->addRow(discardCondition_);
    connect(discardCondition_, &QPushButton::clicked, this, [this] {
        drafts_.remove(draftKey("condition", conditionRow_));
        showCondition();
    });
    if (embeddedOnMap_) {
        conditionLayout->addWidget(conditionDetails_);
    } else {
        conditionSplit->addWidget(conditionDetails_);
        conditionSplit->setSizes({300, 620});
    }
    auto conditionActions = new QHBoxLayout;
    auto addCondition = new QPushButton("Add count condition");
    addCondition->setObjectName("routeConditionAdd");
    deleteCondition_ = new QPushButton("Remove condition");
    deleteCondition_->setObjectName("routeConditionRemove");
    conditionActions->addWidget(addCondition);
    conditionActions->addWidget(deleteCondition_);
    conditionActions->addStretch();
    conditionLayout->addLayout(conditionActions);
    tabs->addTab(conditionPage, "Conditions");

    auto groupPage = new QWidget;
    groupDetails_ = groupPage;
    auto groupForm = new QFormLayout(groupPage);
    groupForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    groupSquad_ = box("routeGroupSquad");
    groupSquad_->setIconSize(QSize(24, 24));
    group_ = byte("routeGroup");
    group_->setSpecialValueText("Independent");
    pattern_ = box("routePattern");
    for (const int p : {1, 5, 6, 7, 8})
        pattern_->addItem(QString("Pattern %1").arg(p), p);
    groupForm->addRow("Squad", groupSquad_);
    groupForm->addRow("Group label", group_);
    groupForm->addRow("Movement pattern", pattern_);
    auto help = new QLabel(
        "Consecutive squads with the same nonzero label form one group. "
        "The group can contain five squads; each scenario can have ten groups. "
        "The first squad does not use a preceding group record. Group patterns affect followers after initial placement.");
    help->setWordWrap(true);
    groupForm->addRow(help);
    auto groupApply = new QPushButton("Apply movement group");
    groupApply->setObjectName("routeGroupApply");
    groupForm->addRow(groupApply);
    discardGroup_ = new QPushButton("Discard pending group");
    discardGroup_->setObjectName("routeDiscardGroup");
    groupForm->addRow(discardGroup_);
    connect(discardGroup_, &QPushButton::clicked, this, [this] {
        drafts_.remove(draftKey("group", groupSquad_->currentData().toInt()));
        showGroup();
    });
    tabs->addTab(groupPage, "Squad groups");
    if (embeddedOnMap_) {
        auto syncRouteTabs = [this, tabs] {
            for (int i = 0; i < tabs->count(); ++i) {
                if (auto *p = tabs->widget(i)) {
                    p->setSizePolicy(QSizePolicy::Preferred,
                                     i == tabs->currentIndex() ? QSizePolicy::Minimum
                                                               : QSizePolicy::Ignored);
                    p->updateGeometry();
                }
            }
            tabs->updateGeometry();
            advanced_->updateGeometry();
            updateGeometry();
            for (QWidget *w = parentWidget(); w; w = w->parentWidget())
                if (w->layout())
                    w->layout()->activate();
        };
        connect(tabs, &QTabWidget::currentChanged, this, [syncRouteTabs](int) { syncRouteTabs(); });
        syncRouteTabs();
    }

    notice_ = new QLabel;
    notice_->setObjectName("routeNotice");
    notice_->setWordWrap(true);
    layout->addWidget(notice_);
    layout->addStretch();

    connect(nodes_, &QListWidget::currentRowChanged, this, [this] { showNode(); });
    connect(conditions_, &QListWidget::currentRowChanged, this, [this] { showCondition(); });
    connect(groupSquad_, &QComboBox::currentIndexChanged, this, [this] { showGroup(); });
    for (auto input : {nodeKind_, placement_, gate_})
        connect(input, &QComboBox::currentIndexChanged, this, [this] { nodeControls(); });
    connect(x_, &QSpinBox::valueChanged, this, [this](int val) {
        if (!loading_ && nodePointSite_) {
            const QSignalBlocker b(nodePointSite_);
            const int idx = nodePointSite_->findData(val);
            if (idx >= 0)
                nodePointSite_->setCurrentIndex(idx);
        }
    });
    connect(conditionKind_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_)
            return;
        for (auto input : payload_)
            input->setValue(0);
        const int newKind = conditionKind_->currentData().toInt();
        if (newKind == 9 || newKind == 6 || newKind == 13 || newKind == 15 ||
            SquadRoute::isSiteConditionKind(newKind))
            payload_[4]->setValue(1);
        else if (newKind == 22)
            payload_[4]->setValue(12);
        conditionLabels();
    });
    connect(nodeApply, &QPushButton::clicked, this, [this] { applyNode(); });
    connect(conditionApply, &QPushButton::clicked, this, [this] { applyCondition(); });
    connect(addNode, &QPushButton::clicked, this, [this] {
        change("Add movement node",
               [this](Scenarios &s) { nodeRow_ = s.addNode(key_, 1, project_->classData()); });
    });
    connect(removeNode, &QPushButton::clicked, this, [this] {
        change("Remove movement node",
               [this](Scenarios &s) { s.removeNode(key_, nodeRow_, project_->classData()); });
    });
    connect(addCondition, &QPushButton::clicked, this, [this] {
        change("Add scenario condition", [this](Scenarios &s) {
            conditionRow_ = s.addCondition(key_, 9, project_->classData());
        });
    });
    connect(deleteCondition_, &QPushButton::clicked, this, [this] {
        if (key_ == 13 && conditionRow_ == 3) {
            const auto reply = QMessageBox::question(
                this, "Remove condition",
                "Condition 4 is used by the Highland of Soathon native camera script. Delete anyway?",
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (reply != QMessageBox::Yes)
                return;
        }
        change("Remove scenario condition", [this](Scenarios &s) {
            s.removeCondition(key_, conditionRow_, project_->classData());
        });
    });
    connect(groupApply, &QPushButton::clicked, this, [this] {
        change("Change squad movement group", [this](Scenarios &s) {
            checkDraft("group", groupSquad_->currentData().toInt(),
                       s.scenario(key_).layout.deployments[groupSquad_->currentData().toInt() - 1].right(2));
            s.setRouteGroup(key_, groupSquad_->currentData().toInt(), group_->value(),
                            pattern_->currentData().toInt(), project_->classData());
            drafts_.remove(draftKey("group", groupSquad_->currentData().toInt()));
        });
    });
    for (auto panel : {nodeDetails_, conditionDetails_, groupDetails_}) {
        auto remember = [this, panel] {
            if (loading_ || key_ < 0)
                return;
            const auto &s = project_->scenarios()->scenario(key_);
            if (panel == nodeDetails_ && nodeRow_ >= 0)
                rememberDraft(panel, "node", nodeRow_, s.layout.nodes[nodeRow_], discardNode_);
            if (panel == conditionDetails_ && conditionRow_ >= 0)
                rememberDraft(panel, "condition", conditionRow_, s.layout.conditions[conditionRow_],
                              discardCondition_);
            const int row = groupSquad_->currentData().toInt();
            if (panel == groupDetails_ && row > 0)
                rememberDraft(panel, "group", row, s.layout.deployments[row - 1].right(2),
                              discardGroup_);
        };
        for (auto cb : panel->findChildren<QComboBox *>())
            if (cb != groupSquad_ && cb != nodePointSite_ && cb != conditionTargetCombo_)
                connect(cb, &QComboBox::currentIndexChanged, this, remember);
        for (auto spin : panel->findChildren<QSpinBox *>()) {
            spin->setKeyboardTracking(false);
            connect(spin, &QSpinBox::valueChanged, this, remember);
        }
    }
    pending_ = new PendingEdits(this);
    pending_->entries = [this] {
        QVector<PendingEdit> entries;
        for (auto it = drafts_.cbegin(); it != drafts_.cend(); ++it) {
            const auto parts = it.key().split('/');
            entries.append(
                {QString("Scenario %1 · %2 %3").arg(parts[0], parts[1]).arg(parts[2].toInt() + 1),
                 {"route-draft", parts[0].toInt(), parts[2].toInt(), parts[1]},
                 EditStatusKind::Pending, "Route", "Apply or discard the edited route settings."});
        }
        return entries;
    };
    pending_->validate = [this] {
        draftCandidate();
        return QString{};
    };
    pending_->apply = [this] { return applyDrafts(); };
    pending_->discard = [this] {
        drafts_.clear();
        refresh(key_);
        pending_->notify();
    };
    for (auto discard : {discardNode_, discardCondition_, discardGroup_})
        connect(discard, &QPushButton::clicked, pending_, &PendingEdits::notify);
    setEnabled(false);
}

namespace {
QVariantMap routeFields(QWidget *panel) {
    QVariantMap result;
    for (auto box : panel->findChildren<QComboBox *>())
        if (!box->objectName().isEmpty() && box->objectName() != "routeGroupSquad" &&
            box->objectName() != "routePointTown" &&
            box->objectName() != "routeConditionTargetPicker")
            result[box->objectName()] = box->currentData();
    for (auto spin : panel->findChildren<QSpinBox *>())
        if (!spin->objectName().isEmpty())
            result[spin->objectName()] = spin->value();
    return result;
}
} // namespace

QString ScenarioRouteEditor::draftKey(const QString &kind, int row) const {
    return QString("%1/%2/%3").arg(key_).arg(kind).arg(row);
}
void ScenarioRouteEditor::checkDraft(const QString &kind, int row, const QByteArray &source) const {
    const auto key = draftKey(kind, row);
    if (drafts_.contains(key) && drafts_[key].source != source)
        throw Error(
            "This draft conflicts with a saved change. Discard it or undo the other change before applying.");
}
void ScenarioRouteEditor::rememberDraft(QWidget *panel, const QString &kind, int row,
                                        const QByteArray &source, QPushButton *discard) {
    const auto key = draftKey(kind, row);
    const auto values = routeFields(panel);
    if (values == baselines_.value(key))
        drafts_.remove(key);
    else
        drafts_[key] = {drafts_.contains(key) ? drafts_[key].source : source, values};
    discard->setVisible(drafts_.contains(key));
    if (drafts_.contains(key))
        notice_->setText(
            "Pending advanced changes are retained when switching steps or scenarios. Apply commits this edit; Discard restores the saved values.");
    pending_->notify();
}
void ScenarioRouteEditor::restoreDraft(QWidget *panel, const QString &kind, int row,
                                       const QByteArray &source, QPushButton *discard) {
    const auto key = draftKey(kind, row);
    baselines_[key] = routeFields(panel);
    if (drafts_.contains(key)) {
        const auto values = drafts_[key].values;
        for (auto box : panel->findChildren<QComboBox *>())
            if (values.contains(box->objectName()))
                select(box, values[box->objectName()].toInt());
        for (auto spin : panel->findChildren<QSpinBox *>())
            if (values.contains(spin->objectName()))
                spin->setValue(values[spin->objectName()].toInt());
        notice_->setText(
            drafts_[key].source == source
                ? "Pending advanced changes — Apply or Discard. Switching selection keeps this draft."
                : "This draft conflicts with a saved change. Discard it and edit current values, or undo the other change first.");
    }
    discard->setVisible(drafts_.contains(key));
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
    select(facing_, u8(d, 5));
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
                if (const auto gp = toGrid(map.placement(i + 1, 0)))
                    miniMap_->markers.append({*gp, w.townName(id), QColor("#c9b4eb"), false, false, -1});
            }
        }
        const auto &s = project_->scenarios()->scenario(key_);
        for (int i = 0; i < s.layout.deployments.size(); ++i) {
            const auto &d = s.layout.deployments[i];
            if (const auto gp = toGrid(map.placement(u8(d, 3), u8(d, 4)))) {
                miniMap_->markers.append({*gp,
                                          squadDisplayName(project_, s, i),
                                          u8(d, 0) & 128 ? QColor("#69c9f0") : QColor("#f08780"),
                                          true,
                                          i == squad,
                                          i});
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
    if (key != key_) {
        nodeRow_ = conditionRow_ = 0;
        if (miniMap_)
            miniMap_->resetView();
    }
    key_ = key;
    loading_ = true;
    const auto &s = project_->scenarios()->scenario(key_);
    const auto classes = project_->classData();
    const int squadRow = routeSquad_->currentData().toInt();
    routeSquad_->clear();
    routeStart_->clear();
    for (int row = 0; row < s.squads.size(); ++row) {
        const bool allied = row < s.layout.deployments.size() && (u8(s.layout.deployments[row], 0) & 128);
        routeSquad_->addItem(squadLeaderBadge(project_, classes, u8(s.squads[row], 0), allied),
                             squadDisplayName(project_, s, row), row);
    }
    routeSquad_->setCurrentIndex(std::max(0, routeSquad_->findData(squadRow)));
    routeStart_->addItem("1 · Guard post (hold still)", 1);
    routeStart_->addItem("2 · Defend post & face enemies", 2);
    routeStart_->addItem("3 · Guard post & intercept nearby", 3);
    for (const auto &node : s.layout.nodes)
        routeStart_->addItem(QString("Node %1 · %2").arg(u8(node, 0)).arg(SquadRoute::actionName(node)),
                             u8(node, 0));
    if (routeSquad_->currentIndex() >= 0)
        restoreStart();

    nodePointSite_->clear();
    nodePointSite_->addItem("Select a town…", 0);
    if (project_->world()) {
        const auto &w = *project_->world();
        const auto &sites = w.scenario(key_).sites;
        for (int i = 0; i < w.siteCount(key_); ++i)
            nodePointSite_->addItem(
                QString("%1 · %2").arg(i + 1).arg(w.townName(u16(sites, 1 + i * 4))), i + 1);
    }

    nodes_->clear();
    for (const auto &n : s.layout.nodes)
        nodes_->addItem(QString("Node %1 · %2\nNext: %3 · Condition A: %4")
                            .arg(u8(n, 0))
                            .arg(SquadRoute::actionName(n))
                            .arg(SquadRoute::builtinNodeName(u8(n, 17), &s.layout))
                            .arg(u8(n, 10)));
    conditions_->clear();
    for (const auto &c : s.layout.conditions)
        conditions_->addItem(QString("%1 · %2").arg(u8(c, 0)).arg(kindName(u8(c, 1))));
    for (auto input : {conditionA_, conditionB_}) {
        input->clear();
        input->addItem("None", 0);
        for (const auto &c : s.layout.conditions)
            if (u8(c, 1) != 0)
                input->addItem(QString("%1 · %2").arg(u8(c, 0)).arg(kindName(u8(c, 1))), u8(c, 0));
    }
    for (auto input : {next_, fork_}) {
        input->clear();
        input->addItem("No transition", 0);
        input->addItem("1 · Guard post (hold still)", 1);
        input->addItem("2 · Defend post & face enemies", 2);
        input->addItem("3 · Guard post & intercept nearby", 3);
        input->addItem("255 · Withdraw squad from field", 255);
        for (const auto &n : s.layout.nodes)
            input->addItem(QString("Node %1 · %2").arg(u8(n, 0)).arg(SquadRoute::actionName(n)),
                           u8(n, 0));
    }
    const int groupRow = groupSquad_->currentData().toInt() > 0 ? groupSquad_->currentData().toInt()
                                                                : std::max(1, routeSquad_->currentData().toInt());
    groupSquad_->clear();
    for (int i = 1; i < s.squads.size(); ++i) {
        const bool allied = i < s.layout.deployments.size() && (u8(s.layout.deployments[i], 0) & 128);
        groupSquad_->addItem(squadLeaderBadge(project_, classes, u8(s.squads[i], 0), allied),
                             squadDisplayName(project_, s, i), i);
    }
    groupSquad_->setCurrentIndex(std::max(0, groupSquad_->findData(groupRow)));
    nodes_->setCurrentRow(
        s.layout.nodes.isEmpty() ? -1 : std::clamp(nodeRow_, 0, int(s.layout.nodes.size()) - 1));
    conditions_->setCurrentRow(
        s.layout.conditions.isEmpty()
            ? -1
            : std::clamp(conditionRow_, 0, int(s.layout.conditions.size()) - 1));
    showBehaviorFields();
    loading_ = false;
    notice_->clear();
    showNode();
    showCondition();
    showGroup();
    showSquadRoute();
    showCommand();
    updateMiniMap();
    pending_->notify();
}

void ScenarioRouteEditor::restoreStart() {
    const QSignalBlocker block(routeStart_);
    const int row = routeSquad_->currentData().toInt();
    const auto &deps = project_->scenarios()->scenario(key_).layout.deployments;
    if (row < 0 || row >= deps.size())
        return;
    const auto key = draftKey("start", row);
    select(routeStart_, drafts_.contains(key)
                            ? drafts_[key].values["start"].toInt()
                            : u8(deps[row], 6));
}

void ScenarioRouteEditor::selectDraft(const QString &kind, int row) {
    advancedToggle_->setChecked(true);
    auto tabs = findChild<QTabWidget *>("scenarioRouteTabs");
    if (kind == "node")
        selectNode(row);
    else if (kind == "condition") {
        tabs->setCurrentIndex(1);
        conditions_->setCurrentRow(row);
    } else if (kind == "group") {
        tabs->setCurrentIndex(2);
        select(groupSquad_, row);
    } else if (kind == "start")
        selectSquad(row);
}

Scenarios ScenarioRouteEditor::draftCandidate() {
    auto next = *project_->scenarios();
    for (auto it = drafts_.cbegin(); it != drafts_.cend(); ++it) {
        const auto parts = it.key().split('/');
        const int key = parts[0].toInt(), row = parts[2].toInt();
        const auto &kind = parts[1];
        const auto &v = it->values;
        const auto &s = project_->scenarios()->scenario(key);
        QByteArray source;
        if (kind == "node" && row < s.layout.nodes.size())
            source = s.layout.nodes[row];
        else if (kind == "condition" && row < s.layout.conditions.size())
            source = s.layout.conditions[row];
        else if (kind == "group" && row > 0 && row <= s.layout.deployments.size())
            source = s.layout.deployments[row - 1].right(2);
        else if (kind == "start" && row < s.layout.deployments.size())
            source = s.layout.deployments[row].mid(6, 1);
        if (source != it->source)
            throw Error(
                "A pending route conflicts with another change. Review the draft before applying.");
        auto value = [&](const QString &name) { return v.value(name).toInt(); };
        if (kind == "node") {
            auto n = source;
            const int type = value("routeKind");
            if (type != u8(n, 1))
                n.replace(2, 8, QByteArray(8, 0));
            put8(n, 1, quint8(type));
            if (type == 0 || type == 1) {
                put8(n, 2, quint8(value("routeMove")));
                put8(n, 3, quint8(value("routeWait")));
            }
            if (type == 1) {
                put8(n, 4, quint8(value("routeX")));
                put8(n, 5, quint8(value("routePlacement") ? value("routeZ") : 0));
            }
            const int gate = value("routeGate");
            put8(n, 10, quint8(value("routeConditionA")));
            put8(n, 11, quint8(gate));
            put8(n, 12, quint8(gate ? value("routeConditionB") : 0));
            if (gate == 1 && !u8(n, 13) && !u8(n, 14) && !u8(n, 15))
                put8(n, 16, quint8(value("routeFork")));
            put8(n, 17, quint8(value("routeNext")));
            next.setNode(key, row, n, project_->classData());
        } else if (kind == "condition") {
            auto c = source;
            put8(c, 1, quint8(value("routeConditionKind")));
            for (int i = 0; i < 8; ++i)
                put8(c, i + 2, quint8(value(QString("routePayload_%1").arg(i + 2))));
            next.setCondition(key, row, c, project_->classData());
        } else if (kind == "group")
            next.setRouteGroup(key, row, value("routeGroup"), value("routePattern"),
                               project_->classData());
        else if (kind == "start") {
            auto d = s.layout.deployments[row];
            put8(d, 6, quint8(value("start")));
            next.setDeployment(key, row, d, project_->classData());
        }
    }
    return next;
}

bool ScenarioRouteEditor::applyDrafts() {
    try {
        auto next = draftCandidate();
        const auto pending = drafts_;
        drafts_.clear();
        try {
            commit_(next, "Apply pending route changes");
        } catch (...) {
            drafts_ = pending;
            throw;
        }
        refresh(key_);
        pending_->notify();
        return true;
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
        return false;
    }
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
        const bool hasSteps = !routeSteps_->route().rows.isEmpty();
        replaceOrders_->setVisible(hasSteps);
        if (orders_->hasDraft() && hasSteps && !replaceOrders_->isChecked()) {
            const QSignalBlocker b(replaceOrders_);
            replaceOrders_->setChecked(true);
        }
        orders_->setVisible(!hasSteps || replaceOrders_->isChecked());
    }
    const int startCode =
        validSq >= 0 ? u8(project_->scenarios()->scenario(key_).layout.deployments[validSq], 6) : 0;
    const bool canSeedSteps =
        validSq >= 0 && routeSteps_->route().rows.isEmpty() &&
        (startCode == 1 || startCode == 2 || startCode == 3) &&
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

    const int startCode = routeStart_->currentData().toInt();
    QString html = "<b>" + routeSquad_->currentText().toHtmlEscaped() + "</b>";
    if (sqRow >= 0 && sqRow < s.layout.deployments.size()) {
        const auto &d = s.layout.deployments[sqRow];
        html += " · <span style=\"color:#5c4932;\">" +
                SquadRoute::retreatPolicyName(u8(d, 7)).toHtmlEscaped() + "</span>";
    }
    html += "<br>";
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
        } else if (SquadRoute::extended(n, &s.layout)) {
            transition = "Uses a preserved mission script (inspect in Advanced)";
        } else if (u8(n, 11) == 1) {
            transition = "Changes if " + condText(u8(n, 10)) + " &rarr; " +
                         targetLink(u8(n, 16)) + "; else if " + condText(u8(n, 12)) +
                         " &rarr; " + targetLink(u8(n, 17));
            pending << u8(n, 16);
        } else if (!u8(n, 10) && !u8(n, 11)) {
            transition = "Then immediately &rarr; " + targetLink(u8(n, 17));
        } else {
            QString cond = condText(u8(n, 10));
            if (u8(n, 11) == 2)
                cond += " <b>AND</b> " + condText(u8(n, 12));
            else if (u8(n, 11) == 3)
                cond += " <b>OR</b> " + condText(u8(n, 12));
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
    advancedToggle_->setChecked(true);
    nodes_->setCurrentRow(row);
    findChild<QTabWidget *>("scenarioRouteTabs")->setCurrentIndex(0);
}
void ScenarioRouteEditor::showNode() {
    if (loading_)
        return;
    nodeRow_ = nodes_->currentRow();
    const bool validNode =
        key_ >= 0 && project_->scenarios()->entries().contains(key_) && nodeRow_ >= 0 &&
        nodeRow_ < project_->scenarios()->scenario(key_).layout.nodes.size();
    nodeDetails_->setEnabled(validNode);
    if (!validNode)
        return;
    loading_ = true;
    const auto &n = project_->scenarios()->scenario(key_).layout.nodes[nodeRow_];
    showEditImpact(
        nodeImpact_, "This step is reached by these squads",
        findProjectUses(*project_, "routeStep", key_, QString::number(nodeRow_)),
        "Includes known routes and group followers. Script-controlled transitions may add other uses.");
    select(nodeKind_, u8(n, 1));
    select(move_, u8(n, 2));
    select(wait_, u8(n, 3));
    select(placement_, u8(n, 5) ? 1 : 0);
    x_->setValue(u8(n, 4));
    z_->setValue(std::max(1, int(u8(n, 5))));
    if (nodePointSite_) {
        const int idx = nodePointSite_->findData(u8(n, 5) ? 0 : int(u8(n, 4)));
        nodePointSite_->setCurrentIndex(std::max(0, idx));
    }
    select(conditionA_, u8(n, 10));
    select(gate_, u8(n, 11));
    select(conditionB_, u8(n, 12));
    select(fork_, u8(n, 16));
    select(next_, u8(n, 17));
    const bool extended = u8(n, 13) || u8(n, 14) || u8(n, 15);
    extension_->setText(
        extended
            ? "Extended gate payload is preserved: " + QString::fromLatin1(n.mid(13, 4).toHex(' '))
            : "Click Apply node to save changes to this raw movement node. Additional waypoint destinations and unnamed fields retain their loaded values.");
    restoreDraft(nodeDetails_, "node", nodeRow_, n, discardNode_);
    loading_ = false;
    nodeControls();
}
void ScenarioRouteEditor::nodeControls() {
    if (loading_ || key_ < 0 || nodeRow_ < 0)
        return;
    const int kind = nodeKind_->currentData().toInt();
    const bool pointMode = kind == 1 && placement_->currentData().toInt() == 0;
    move_->setEnabled(kind == 0 || kind == 1);
    wait_->setEnabled(kind == 0 || kind == 1);
    placement_->setEnabled(kind == 1);
    nodePointSiteLabel_->setVisible(pointMode);
    nodePointSite_->setVisible(pointMode);
    x_->setEnabled(kind == 1);
    z_->setEnabled(kind == 1 && placement_->currentData().toInt() == 1);
    const auto &n = project_->scenarios()->scenario(key_).layout.nodes[nodeRow_];
    conditionB_->setEnabled(gate_->currentData().toInt() != 0);
    fork_->setEnabled(gate_->currentData().toInt() == 1 && !u8(n, 13) && !u8(n, 14) && !u8(n, 15));
}
void ScenarioRouteEditor::showCondition() {
    if (loading_)
        return;
    conditionRow_ = conditions_->currentRow();
    if (key_ < 0 || !project_->scenarios()->entries().contains(key_)) {
        conditionDetails_->setEnabled(false);
        deleteCondition_->setEnabled(false);
        return;
    }
    const auto &e = project_->scenarios()->scenario(key_).layout;
    const bool validCond = conditionRow_ >= 0 && conditionRow_ < e.conditions.size();
    conditionDetails_->setEnabled(validCond);
    deleteCondition_->setEnabled(validCond && u8(e.conditions[conditionRow_], 1) != 0);
    if (!validCond)
        return;
    loading_ = true;
    const auto &c = e.conditions[conditionRow_];
    conditionKind_->clear();
    for (const int kind : {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 16, 19, 21, 22, 23, 24, 25, 26, 27})
        conditionKind_->addItem(kindName(kind), kind);
    select(conditionKind_, u8(c, 1));
    for (int i = 0; i < 8; ++i)
        payload_[i]->setValue(u8(c, i + 2));
    restoreDraft(conditionDetails_, "condition", conditionRow_, c, discardCondition_);
    loading_ = false;
    conditionLabels();
}
void ScenarioRouteEditor::conditionLabels() {
    const int kind = conditionKind_->currentData().toInt();
    const bool showRaw = rawPayloadToggle_ && rawPayloadToggle_->isChecked();
    QSet<int> activeIndices;
    for (int i = 0; i < 8; ++i)
        payloadLabels_[i]->setText(QString("Payload byte %1").arg(i + 2));
    if (SquadRoute::isAreaConditionKind(kind)) {
        const QStringList labels{"Minimum X", "Minimum Z", "Maximum X", "Maximum Z"};
        for (int i = 0; i < 4; ++i) {
            payloadLabels_[i]->setText(labels[i]);
            activeIndices.insert(i);
        }
    }
    if (SquadRoute::isSquadConditionKind(kind)) {
        payloadLabels_[4]->setText("Watched squad ID");
        activeIndices.insert(4);
    } else if (SquadRoute::isSiteConditionKind(kind)) {
        payloadLabels_[4]->setText("Scenario site number (1-based)");
        activeIndices.insert(4);
    } else if (kind == 13) {
        payloadLabels_[4]->setText("Site A (1-based)");
        payloadLabels_[5]->setText("Site B (1-based)");
        activeIndices.insert(4);
        activeIndices.insert(5);
    } else if (kind == 15) {
        for (int i = 4; i <= 7; ++i) {
            payloadLabels_[i]->setText(QString("Site %1 (1-based, 0=none)").arg(i - 3));
            activeIndices.insert(i);
        }
    } else if (kind == 6) {
        payloadLabels_[4]->setText("Stage flag selector (1, 6..18, 23)");
        activeIndices.insert(4);
    } else if (kind == 9) {
        payloadLabels_[4]->setText("Active-squad threshold (1..30)");
        activeIndices.insert(4);
    } else if (kind == 22) {
        payloadLabels_[4]->setText("Mission clock hour (0..23)");
        activeIndices.insert(4);
    }
    const bool noArgKind = (kind == 21 || kind == 24 || kind == 25 || kind == 26);
    if (activeIndices.isEmpty() && !noArgKind)
        for (int i = 0; i < 8; ++i)
            activeIndices.insert(i);
    for (int i = 0; i < 8; ++i) {
        const bool vis = showRaw || activeIndices.contains(i);
        payload_[i]->setVisible(vis);
        payloadLabels_[i]->setVisible(vis);
    }
    const bool squadPicker = SquadRoute::isSquadConditionKind(kind);
    const bool sitePicker = SquadRoute::isSiteConditionKind(kind);
    const bool flagPicker = (kind == 6);
    const bool namedPicker = (squadPicker || sitePicker || flagPicker) && key_ > 0;
    conditionTargetLabel_->setVisible(namedPicker);
    conditionTargetCombo_->setVisible(namedPicker);
    if (namedPicker) {
        const QSignalBlocker block(conditionTargetCombo_);
        conditionTargetCombo_->clear();
        if (sitePicker && project_->world()) {
            conditionTargetLabel_->setText("Town / stronghold");
            const auto &w = *project_->world();
            const auto &sites = w.scenario(key_).sites;
            for (int i = 0; i < w.siteCount(key_); ++i)
                conditionTargetCombo_->addItem(
                    QString("%1 · %2").arg(i + 1).arg(w.townName(u16(sites, 1 + i * 4))), i + 1);
        } else if (squadPicker) {
            conditionTargetLabel_->setText("Watched squad");
            const auto &s = project_->scenarios()->scenario(key_);
            for (int i = 0; i < s.squads.size(); ++i)
                conditionTargetCombo_->addItem(squadDisplayName(project_, s, i),
                                               u8(s.layout.deployments[i], 0) & 127);
        } else if (flagPicker) {
            conditionTargetLabel_->setText("Stage event flag");
            for (int f = 0; f <= 14; ++f) {
                const int sel = SquadRoute::selectorForStageFlag(f);
                conditionTargetCombo_->addItem(
                    QString("Stage flag %1 (selector %2)").arg(f).arg(sel), sel);
            }
        }
        const int cur = payload_[4]->value();
        if (conditionTargetCombo_->findData(cur) < 0)
            conditionTargetCombo_->addItem(QString("ID %1").arg(cur), cur);
        conditionTargetCombo_->setCurrentIndex(conditionTargetCombo_->findData(cur));
    }
    if (conditionNote_) {
        QString base = SquadRoute::conditionDescription(kind);
        if (key_ >= 0 && project_->scenarios()->entries().contains(key_) && conditionRow_ >= 0) {
            const auto &e = project_->scenarios()->scenario(key_).layout;
            const int cid = conditionRow_ + 1;
            int refs = 0;
            for (const auto &n : e.nodes) {
                const int c0 = u8(n, 10);
                const bool k14 = c0 >= 1 && c0 <= e.conditions.size() &&
                                 u8(e.conditions[c0 - 1], 1) == 14;
                if (c0 == cid || (u8(n, 11) && u8(n, 12) == cid) ||
                    (!k14 && u8(n, 13) && u8(n, 14) == cid) ||
                    (!k14 && u8(n, 15) && u8(n, 16) == cid))
                    ++refs;
            }
            if (refs > 0)
                base += QString(" Referenced by %1 movement %2.").arg(refs).arg(refs == 1 ? "node" : "nodes");
            if (key_ == 13 && cid == 4)
                base += " Used by Highland of Soathon's native camera script.";
        }
        conditionNote_->setText(base);
    }
}
void ScenarioRouteEditor::showGroup() {
    if (loading_ || key_ < 0 || !project_->scenarios()->entries().contains(key_) || groupSquad_->currentIndex() < 0)
        return;
    const int row = groupSquad_->currentData().toInt();
    const auto &deps = project_->scenarios()->scenario(key_).layout.deployments;
    if (row < 1 || row > deps.size())
        return;
    const auto &d = deps[row - 1];
    loading_ = true;
    group_->setValue(u8(d, 16));
    select(pattern_, u8(d, 17));
    restoreDraft(groupDetails_, "group", row, d.right(2), discardGroup_);
    loading_ = false;
}
void ScenarioRouteEditor::applyNode() {
    if (nodeRow_ < 0)
        return;
    change("Edit movement node", [this](Scenarios &s) {
        auto n = s.scenario(key_).layout.nodes[nodeRow_];
        checkDraft("node", nodeRow_, n);
        const int kind = nodeKind_->currentData().toInt();
        if (kind != u8(n, 1))
            n.replace(2, 8, QByteArray(8, 0));
        put8(n, 1, quint8(kind));
        if (kind == 0 || kind == 1) {
            put8(n, 2, quint8(move_->currentData().toInt()));
            put8(n, 3, quint8(wait_->currentData().toInt()));
        }
        if (kind == 1) {
            put8(n, 4, quint8(x_->value()));
            put8(n, 5, quint8(placement_->currentData().toInt() ? z_->value() : 0));
        }
        const int gate = gate_->currentData().toInt();
        if (!gate && u8(n, 11))
            n[12] = 0;
        put8(n, 10, quint8(conditionA_->currentData().toInt()));
        put8(n, 11, quint8(gate));
        if (gate)
            put8(n, 12, quint8(conditionB_->currentData().toInt()));
        if (fork_->isEnabled())
            put8(n, 16, quint8(fork_->currentData().toInt()));
        put8(n, 17, quint8(next_->currentData().toInt()));
        s.setNode(key_, nodeRow_, n, project_->classData());
        drafts_.remove(draftKey("node", nodeRow_));
    });
}
void ScenarioRouteEditor::applyCondition() {
    if (conditionRow_ < 0)
        return;
    change("Edit scenario condition", [this](Scenarios &s) {
        auto c = s.scenario(key_).layout.conditions[conditionRow_];
        checkDraft("condition", conditionRow_, c);
        put8(c, 1, quint8(conditionKind_->currentData().toInt()));
        for (int i = 0; i < 8; ++i)
            put8(c, i + 2, quint8(payload_[i]->value()));
        s.setCondition(key_, conditionRow_, c, project_->classData());
        drafts_.remove(draftKey("condition", conditionRow_));
    });
}
void ScenarioRouteEditor::change(const QString &label,
                                 const std::function<void(Scenarios &)> &edit) {
    if (key_ < 0)
        return;
    const auto priorDrafts = drafts_;
    try {
        auto next = *project_->scenarios();
        edit(next);
        commit_(next, label);
        notice_->setText("Changes applied.");
        pending_->notify();
    } catch (const Error &error) {
        drafts_ = priorDrafts;
        notice_->setText(QString::fromUtf8(error.what()));
    }
}
} // namespace lordly
