#include "app/workspace_registry.h"
#include "app/campaign_editor.h"
#include "app/graduation_oath_dialog.h"
#include "app/notice_banner.h"
#include "app/story_edit_command.h"
#include "app/world_arrival_board.h"
#include "engine/scene_events.h"
#include "app/scene_preview.h"
#include "app/campaign_setup_dialog.h"
#include "engine/new_campaign.h"
#include "app/campaign_art_editor.h"
#include "app/text_workspace.h"
#include "app/content_refresh.h"
#include "app/cutscene_editor.h"
#include "app/scenario_editor.h"
#include "app/scenario_event_editor.h"
#include "app/event_flag_links.h"
#include "engine/event_flag_links.h"
#include "engine/event_script.h"
#include "engine/event_authoring.h"
#include "engine/event_lifter.h"
#include "engine/event_templates.h"
#include "engine/battlefield_clone.h"
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QImageWriter>
#include <QJsonObject>
#include <QSaveFile>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QHideEvent>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QScrollArea>
#include <QShowEvent>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTreeWidget>
#include <QTimer>
#include <QUndoCommand>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QElapsedTimer>
#include <algorithm>
#include <cstdio>
#include <exception>
#include <utility>
namespace lordly {
namespace {
class CampaignCommand final : public QUndoCommand {
  public:
    CampaignCommand(Project *p, Project next, const QString &label)
        : QUndoCommand(label), p_(p), before_(*p), after_(std::move(next)) {}
    void undo() override {
        *p_ = before_;
    }
    void redo() override {
        *p_ = after_;
    }

  private:
    Project *p_;
    Project before_, after_;
};
class MapCommand final : public WorldMapUndoCommand {
  public:
    MapCommand(Project *p,const CampaignMap &map,const QString &label)
        :WorldMapUndoCommand(label),p_(p),before_(p->campaignMap()->json()),after_(map.json()){}
    void undo()override{p_->setCampaignMap(before_);}
    void redo()override{p_->setCampaignMap(after_);}
  private:
    Project *p_;
    QJsonObject before_,after_;
};
QPushButton *button(QBoxLayout *layout, const QString &text, const QString &name) {
    auto b = new QPushButton(text);
    b->setObjectName(name);
    layout->addWidget(b);
    return b;
}
QString conditions(const QJsonObject &rule, const SceneEvents *events = nullptr) {
    QStringList text;
    for (const auto &v : rule["conditions"].toArray()) {
        const auto c = v.toObject();
        const int fid = c["flag"].toInt();
        text << (events ? events->flagName(fid, 0) : EventScript::flagName(fid)) +
                    (c["value"].toBool() ? " = ON" : " = OFF");
    }
    const int chaosMin = rule.value("chaosMin").toInt(0);
    const int chaosMax = rule.value("chaosMax").toInt(100);
    if (chaosMin > 0 || chaosMax < 100)
        text << QString("Chaos Frame %1–%2").arg(chaosMin).arg(chaosMax);
    return text.isEmpty() ? QString("Always") : text.join("; ");
}
QString entryIdentity(const EntryConditions &entry) {
    QSet<int> checks;for(const auto &condition:entry.flags)for(int at:condition.comparisonOffsets)checks.insert(at);
    for(const auto &condition:entry.numbers)checks.insert(condition.comparisonOffset);
    auto offsets=checks.values();std::sort(offsets.begin(),offsets.end());QString key=QString::number(entry.eventOffset);
    for(int at:offsets)key+="/"+QString::number(at);return key;
}
struct CachedNodeRoutes {
    QVector<StoryRoute> routes;
    QVector<QVector<int>> chaosValues;
};
const CachedNodeRoutes &cachedRetailNodeRoutes(const StoryRoutes &baseRoutes, const QByteArray &row0Bytes, int node) {
    static QHash<QByteArray, CachedNodeRoutes> cache;
    QByteArray key;
    key.reserve(row0Bytes.size() + 4);
    key.append(char(node & 0xff)).append(char((node >> 8) & 0xff));
    key.append(row0Bytes);
    if (const auto hit = cache.constFind(key); hit != cache.cend())
        return *hit;
    auto native = baseRoutes;
    native.scripts[0] = row0Bytes;
    CachedNodeRoutes out;
    for (int chaos = 0; chaos <= 100; ++chaos) {
        for (const auto &route : native.routes(node, chaos)) {
            int index = out.routes.indexOf(route);
            if (index < 0) {
                index = out.routes.size();
                out.routes << route;
                out.chaosValues.append(QVector<int>{});
            }
            out.chaosValues[index] << chaos;
        }
    }
    if (cache.size() >= 256) cache.clear();
    return *cache.insert(key, std::move(out));
}
} // namespace
class CampaignCanvas final : public QWidget {
  public:
    explicit CampaignCanvas(Project *p) : p_(p) {
        setObjectName("campaignMapCanvas");
        setMinimumSize(480, 300);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_OpaquePaintEvent);
        auto image = [](const RasterImage &r) {
            return QImage(reinterpret_cast<const uchar *>(r.rgba.constData()), r.width, r.height,
                          QImage::Format_RGBA8888)
                .copy();
        };
        background_ = image(p_->campaignMap()->background());
        dot_ = image(p_->campaignMap()->roadArtwork()).copy(0, 0, 6, 6);
        for (int id = 1; id <= 40; ++id)
            {markers_[id] = image(p_->campaignMap()->nodeArtwork(id));markerTypes_[id]=p_->campaignMap()->icon(id);}
        syncMap();
    }
    int selected = 1, selectedRoad = 0;
    std::function<void(int)> picked;
    std::function<void(int, QPoint)> moved;
    std::function<void(int)> roadPicked;
    std::function<void(int,const QVector<QPoint> &)> roadShaped;
    std::function<void(const QString &)> roadMessage;
    std::function<void(int,int)> connectionPicked;
    std::function<void(bool)> connectionModeChanged;
    std::function<void(int,QPoint)> locationPlaced;
    std::function<void(bool)> placementModeChanged;
    bool placingLocation()const{return placementId_>0;}
    void beginPlacement(int id) {
        cancelConnection();placementId_=id;placementCursor_=mapRect().center();
        setCursor(Qt::CrossCursor);setFocus(Qt::OtherFocusReason);
        if(placementModeChanged)placementModeChanged(true);update();
    }
    void cancelPlacement() {
        if(!placingLocation())return;
        placementId_=0;unsetCursor();if(placementModeChanged)placementModeChanged(false);update();
    }
    void syncMap() {
        const auto &map=*p_->campaignMap();
        if(backgroundBytes_!=map.backgroundBytes()) {
            backgroundBytes_=map.backgroundBytes();
            background_=CampaignMap::artworkImage(backgroundBytes_,{512,320},256);cacheSize_={};
        }
        nodePositions_.resize(CampaignMap::nodeCount+1);
        for(int id=1;id<nodePositions_.size();++id) {
            nodePositions_[id]=map.position(id);
            const auto pixels=map.iconFrameBytes(map.icon(id),1,0);
            if(markerTypes_.value(id,-1)==map.icon(id) && markerBytes_.value(id)==pixels)continue;
            markerBytes_[id]=pixels;
            markerTypes_[id]=map.icon(id);
            const auto art=map.nodeArtwork(id);
            const auto image=QImage(reinterpret_cast<const uchar *>(art.rgba.constData()),art.width,art.height,QImage::Format_RGBA8888).copy();
            if(markers_.value(id)!=image){markers_[id]=image;cacheSize_={};}
        }
        roadPoints_.resize(map.totalRoads()+1);
        for(int id=1;id<roadPoints_.size();++id)roadPoints_[id]=map.roadDots(id);
        visibleRoadPoints_=CampaignMap::mergedRoadDots(roadPoints_);
        update();
    }

    bool choosingConnection() const { return connectionSource_ > 0; }
    void beginConnection(int source) {
        cancelPlacement();
        drag_ = dragDot_ = -1;
        connectionSource_ = source;
        connectionCursor_ = screen(p_->campaignMap()->position(source));
        setCursor(Qt::CrossCursor);
        setFocus(Qt::OtherFocusReason);
        if (connectionModeChanged) connectionModeChanged(true);
        update();
    }
    void cancelConnection() {
        if (!choosingConnection()) return;
        connectionSource_ = 0;
        unsetCursor();
        if (connectionModeChanged) connectionModeChanged(false);
        update();
    }

  protected:
    QRectF mapRect() const {
        const double scale = qMin(width() / 512., height() / 320.);
        return {(width() - 512 * scale) / 2, (height() - 320 * scale) / 2, 512 * scale,
                320 * scale};
    }
    QPointF screen(QPoint p) const {
        const auto r = mapRect();
        return r.topLeft() + QPointF(p.x() * r.width() / 512, p.y() * r.height() / 320);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.fillRect(rect(), QColor(32, 29, 24));
        const auto bounds = mapRect();
        const double scale = bounds.width() / 512.;
        const auto ratio=devicePixelRatioF();
        if(cacheSize_!=size() || cacheRatio_!=ratio) {
            auto scaled=[&](const QImage &image,QSizeF size) {
                auto pixmap=QPixmap::fromImage(image.scaled((size*ratio).toSize(),Qt::IgnoreAspectRatio,Qt::FastTransformation));
                pixmap.setDevicePixelRatio(ratio);return pixmap;
            };
            backgroundCache_=scaled(background_,bounds.size());dotCache_=scaled(dot_,QSizeF(dot_.size())*scale);
            for(auto it=markers_.begin();it!=markers_.end();++it)markerCache_[it.key()]=scaled(it.value(),QSizeF(it->size())*scale);
            cacheSize_=size();cacheRatio_=ratio;
        }
        painter.drawPixmap(bounds.topLeft(),backgroundCache_);
        auto draw = [&](QPoint p, const QPixmap &art) {
            painter.drawPixmap(screen(p),art);
        };
        QSet<int> drawn;
        for (int id = 1; id < visibleRoadPoints_.size(); ++id)
            for (const auto point:visibleRoadPoints_[id]) {
                const int key=point.y()*512+point.x();
                if(!drawn.contains(key)){draw(point,dotCache_);drawn.insert(key);}
            }
        if(selectedRoad>0 && selectedRoad<visibleRoadPoints_.size()) {
            painter.setPen(QPen(QColor(255,225,110),1));painter.setBrush(Qt::NoBrush);
            for(const auto point:visibleRoadPoints_[selectedRoad])
                painter.drawEllipse(screen(point+QPoint(3,3)),5*scale,5*scale);
        }
        if (choosingConnection()) {
            painter.save();
            painter.setClipRect(bounds);
            painter.setPen(QPen(QColor(255,225,110), 2, Qt::DashLine));
            painter.drawLine(screen(nodePositions_[connectionSource_]), connectionCursor_);
            painter.restore();
        }
        for (int id = 1; id <= CampaignMap::nodeCount; ++id) {
            const auto point = nodePositions_[id];
            if (!point.x())
                continue;
            draw(point + QPoint(-4, -8), markerCache_[id]);
            if (id == selected) {
                painter.setPen(QPen(QColor(255, 225, 110), 2));
                painter.setBrush(Qt::NoBrush);
                painter.drawEllipse(screen(point + QPoint(3, 0)), 11 * scale, 11 * scale);
            }
        }
        if(placingLocation() && bounds.contains(placementCursor_)) {
            painter.setOpacity(0.7);
            painter.drawPixmap(placementCursor_-QPointF(4*scale,8*scale),markerCache_[placementId_]);
        }
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (e->key() == Qt::Key_Escape && (choosingConnection() || placingLocation())) {
            cancelConnection();cancelPlacement();
            e->accept();
            return;
        }
        QWidget::keyPressEvent(e);
    }
    void hideEvent(QHideEvent *e) override {
        cancelConnection();
        cancelPlacement();
        drag_ = dragDot_ = -1;dragMap_.reset();
        QWidget::hideEvent(e);
    }
    void showEvent(QShowEvent *e) override {
        syncMap();
        QWidget::showEvent(e);
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::RightButton && (choosingConnection() || placingLocation())) {
            cancelConnection();cancelPlacement();
            return;
        }
        if (e->button() != Qt::LeftButton)
            return;
        int hit = -1;
        double distance = qMax(14., mapRect().width() / 512. * 10);
        for (int id = 1; id <= CampaignMap::nodeCount; ++id)
            if (p_->campaignMap()->position(id).x()) {
                const auto d =
                    QLineF(screen(p_->campaignMap()->position(id)), e->position()).length();
                if (d < distance) {
                    hit = id;
                    distance = d;
                }
            }
        if (placingLocation()) {
            const auto r=mapRect();
            if(hit<0 && r.contains(e->position()) && locationPlaced) {
                const auto point=e->position()-r.topLeft();
                locationPlaced(placementId_,{qBound(1,qRound(point.x()*512/r.width()),511),qBound(1,qRound(point.y()*320/r.height()),319)});
            }
            return;
        }
        if (choosingConnection()) {
            if (hit > 0 && connectionPicked) connectionPicked(connectionSource_, hit);
            return;
        }
        if (hit < 0) {
            double closest=qMax(7.,mapRect().width()/512.*5);
            int road=0,dot=-1;QPoint point;
            for(int id=1;id<=p_->campaignMap()->totalRoads();++id) {
                const auto &dots=visibleRoadPoints_[id];
                for(int n=0;n<dots.size();++n) {
                    const auto distance=QLineF(screen(dots[n]+QPoint(3,3)),e->position()).length();
                    if(distance<closest || (road && qAbs(distance-closest)<0.01 && id==selectedRoad)){
                        closest=distance;road=id;dot=n;point=roadPoints_[id][n];
                    }
                }
            }
            if(!road)return;
            selectedRoad=road;dragDot_=dot;preview_=originPoint_=point;origin_=e->position();
            roadDragValid_=true;if(roadMessage)roadMessage({});
            if(roadPicked)roadPicked(road);
            dragMap_=*p_->campaignMap();previewBends_=dragMap_->roadWaypoints(road);
            update();return;
        }
        selected = drag_ = hit;
        preview_ = originPoint_ = p_->campaignMap()->position(hit);
        origin_ = e->position();
        if (picked)
            picked(hit);
        dragMap_=*p_->campaignMap();
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if(placingLocation()){placementCursor_=e->position();update();return;}
        if (choosingConnection()) {
            connectionCursor_ = e->position();
            update();
            return;
        }
        if (drag_ < 0 && dragDot_ < 0) return;
        const auto r=mapRect();const auto delta=e->position()-origin_;
        preview_={qBound(1,originPoint_.x()+qRound(delta.x()*512/r.width()),511),
                  qBound(1,originPoint_.y()+qRound(delta.y()*320/r.height()),319)};
        auto map=*dragMap_;
        if(dragDot_>=0) {
            try {
                previewBends_=dragMap_->pulledRoad(selectedRoad,dragDot_,preview_-originPoint_);
                map.setRoadDots(selectedRoad,previewBends_);roadPoints_[selectedRoad]=map.roadDots(selectedRoad);
                roadDragValid_=true;if(roadMessage)roadMessage({});
            } catch(const Error &error) {
                roadDragValid_=false;roadPoints_[selectedRoad]=dragMap_->roadDots(selectedRoad);
                if(roadMessage)roadMessage(QString::fromUtf8(error.what()));
            }
        } else {
            map.setNode(drag_,preview_,map.label(drag_));nodePositions_[drag_]=preview_;
            for(int id=1;id<roadPoints_.size();++id){const auto ends=map.road(id);if(ends.first==drag_ || ends.second==drag_)roadPoints_[id]=map.roadDots(id);}
        }
        visibleRoadPoints_=CampaignMap::mergedRoadDots(roadPoints_);
        update();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (dragDot_>=0) {
            dragDot_=-1;dragMap_.reset();
            if (roadDragValid_ && preview_!=originPoint_ && roadShaped) roadShaped(selectedRoad,previewBends_);
            syncMap();return;
        }
        if (drag_ < 0) return;
        const int node = drag_;
        drag_ = -1;
        dragMap_.reset();
        if (QLineF(origin_, e->position()).length() > 3 && moved)
            moved(node, preview_);
        syncMap();
    }

  private:
    Project *p_;
    int drag_ = -1, dragDot_ = -1;
    bool roadDragValid_ = true;
    int connectionSource_ = 0;
    int placementId_ = 0;
    QPointF placementCursor_;
    QPointF connectionCursor_;
    std::optional<CampaignMap> dragMap_;
    QVector<QPoint> nodePositions_,previewBends_;
    QVector<QVector<QPoint>> roadPoints_,visibleRoadPoints_;
    QSize cacheSize_;
    qreal cacheRatio_ = 0;
    QPixmap backgroundCache_,dotCache_;
    QMap<int,QPixmap> markerCache_;
    QPoint preview_, originPoint_;
    QPointF origin_;
    QImage background_, dot_;
    QMap<int, QImage> markers_;
    QMap<int,int> markerTypes_;
    QByteArray backgroundBytes_;
    QMap<int,QByteArray> markerBytes_;
};
CampaignEditor::CampaignEditor(Project *p, QUndoStack *undo, std::function<void()> changed,
                               QWidget *parent)
    : QWidget(parent), project_(p), undo_(undo), changed_(std::move(changed)),
      routes_(*p->storyRoutes()) {
    setObjectName("campaignEditor");
    p->loadCampaignMap();
    p->loadTexts();
    p->loadSceneEvents();
    p->loadScenarios();
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    tabs_ = new QTabWidget;
    tabs_->setObjectName("campaignTabs");
    layout->addWidget(tabs_);
    auto setupBar=new QWidget;auto setupLayout=new QHBoxLayout(setupBar);setupLayout->setContentsMargins(0,0,0,0);
    auto graduationOath=new QPushButton("Graduation oath…");
    graduationOath->setObjectName("campaignGraduationOath");
    graduationOath->setToolTip("Edit the graduation ceremony questions, gift equipment, stat bonuses, starting squads, and custom recruitment templates.");
    auto newCampaign=new QPushButton("New campaign…"),setupCampaign=new QPushButton("Campaign setup…");
    newCampaign->setObjectName("campaignNew");setupCampaign->setObjectName("campaignSetup");
    setupLayout->addWidget(graduationOath);setupLayout->addWidget(newCampaign);setupLayout->addWidget(setupCampaign);tabs_->setCornerWidget(setupBar);
    connect(graduationOath,&QPushButton::clicked,this,[this]{
        editGraduationOath(project_,undo_,this,[this]{changed_();},[this]{selectEvent(1);});
    });
    auto configure = [this](bool create) {
        try {
            if (auto next = editCampaignSetup(*project_, preferredNode_, create, this)) {
                const QString label = create ? "Create new campaign" : "Edit campaign setup";
                StoryEditCommand::commit(project_, undo_, *next->sceneEvents(), label, &*next);
                setNotice(notice_, NoticeSeverity::Success, label + " · Applied");
            }
        } catch (const std::exception &e) {
            setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));
        }
    };
    connect(newCampaign,&QPushButton::clicked,this,[configure]{configure(true);});
    connect(setupCampaign,&QPushButton::clicked,this,[configure]{configure(false);});
    auto updateSetup=[this,setupCampaign,graduationOath]{
        const bool hasCustomCampaign = !NewCampaign::settings(*project_->sceneEvents()).isEmpty();
        setupCampaign->setVisible(hasCustomCampaign);
        graduationOath->setVisible(project_->rom().revision()==0 && !hasCustomCampaign);
    };
    watchProjectChanges(undo_, this, Domain::Events, [updateSetup](const ProjectChangeSet &) { updateSetup(); });
    updateSetup();
    auto world = new QWidget;
    auto worldLayout = new QVBoxLayout(world);
    auto actions = new QHBoxLayout;
    auto create = button(actions, "Create map location", "campaignCreateNode");
    auto artwork = button(actions,"Replace map artwork…","campaignReplaceArtwork");
    auto exportArtwork = button(actions,"Export PNG…","campaignExportArtwork");
    connect(exportArtwork,&QPushButton::clicked,this,[this]{
        try {
            const auto path=QFileDialog::getSaveFileName(this,"Export world map artwork","World map.png","PNG (*.png)");
            if(path.isEmpty())return;
            QSaveFile file(path);
            if(!file.open(QIODevice::WriteOnly))throw Error("Could not create the map PNG: "+file.errorString());
            const auto image=CampaignMap::artworkImage(project_->campaignMap()->backgroundBytes(),{512,320},256);
            QImageWriter writer(&file,"png");
            if(!writer.write(image))throw Error("Could not export map artwork: "+writer.errorString());
            if(!file.commit())throw Error("Could not finish the map PNG: "+file.errorString());
            setNotice(notice_, NoticeSeverity::Success, "Map artwork exported.");
        }catch(const std::exception &e){setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));}
    });
    connect(artwork,&QPushButton::clicked,this,[this]{
        try{replaceCampaignBackground(this,project_,undo_);}catch(const std::exception &e){setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));}
    });

    actions->addStretch();
    worldLayout->addLayout(actions);
    auto split = new QSplitter;
    worldLayout->addWidget(split, 1);
    nodes_ = new QListWidget;
    nodes_->setObjectName("campaignNodes");
    nodes_->setAccessibleName("Map locations");
    nodes_->setMinimumWidth(200);
    split->addWidget(nodes_);
    canvas_ = new CampaignCanvas(p);
    split->addWidget(canvas_);
    auto fields = new QWidget;
    auto detail = new QVBoxLayout(fields);
    auto form = new QFormLayout;
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    label_ = new QLineEdit;
    label_->setMaxLength(48);
    label_->setObjectName("campaignNodeName");
    x_ = new QSpinBox;
    y_ = new QSpinBox;
    x_->setRange(1, 511);
    y_->setRange(1, 319);
    x_->setKeyboardTracking(false);
    y_->setKeyboardTracking(false);
    x_->setObjectName("campaignNodeX");
    y_->setObjectName("campaignNodeY");
    form->addRow("Map location name", label_);
    icon_=new QComboBox;icon_->setObjectName("campaignLocationIcon");icon_->setIconSize({32,32});
    auto iconRow=new QHBoxLayout;iconRow->addWidget(icon_,1);
    auto editIcons=button(iconRow,"Edit icons…","campaignEditIcons");
    form->addRow("Location icon",iconRow);
    connect(editIcons,&QPushButton::clicked,this,[this]{
        try{editCampaignIcons(this,project_,undo_,icon_->currentData().toInt());}catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
    });
    form->addRow("X", x_);
    form->addRow("Y", y_);
    detail->addLayout(form);
    auto apply = button(detail, "Apply location", "campaignApplyNode");
    auto mission = button(detail, "Create scenario…", "campaignCreateScenario");
    connect(mission,&QPushButton::clicked,this,[this]{createMission();});
    auto branch = button(detail, "Edit entry rules…", "campaignEditEntryRules");
    auto roadBox = new QGroupBox("Road connections");
    auto roadLayout = new QVBoxLayout(roadBox);
    roads_ = new QListWidget; roads_->setObjectName("campaignRoads");
    roadLayout->addWidget(roads_);
    auto roadActions=new QHBoxLayout;
    auto addRoad=button(roadActions,"Add connection","campaignAddRoad");
    auto removeRoad=button(roadActions,"Remove connection","campaignRemoveRoad");
    roadLayout->addLayout(roadActions);

    detail->addWidget(roadBox);
    description_ = new DescriptionPanel(p, undo, changed_);
    description_->setObjectName("campaignLocationDescription");
    detail->addWidget(description_);
    detail->addStretch();

    auto branches = new QWidget;
    auto branchOuter = new QVBoxLayout(branches);
    auto modeBar = new QHBoxLayout;
    auto branchIntro = new QLabel(
        "Controls when this location reveals, enters a mission, or closes.");
    branchIntro->setWordWrap(true);
    branchIntro->setStyleSheet("color: #6b5b45;");
    modeBar->addWidget(branchIntro, 1);
    advancedRules_ = new QCheckBox("Advanced");
    advancedRules_->setObjectName("storylineAdvancedRules");
    advancedRules_->setToolTip(
        "Show the full branch table, custom arrival branches, and Replace built-in game rules controls.");
    modeBar->addWidget(advancedRules_);
    branchOuter->addLayout(modeBar);
    branchNode_ = new QComboBox;
    branchNode_->setObjectName("storylineNode");
    branchNode_->hide();
    branchOuter->addWidget(branchNode_);

    entryModeStack_ = new QStackedWidget;
    entryModeStack_->setObjectName("storylineEntryModeStack");
    branchOuter->addWidget(entryModeStack_, 1);

    // Page 0: Simple View (default) — edits retail unlocks, entry flags, and close/hide lockouts in-place.
    auto simpleView = new QWidget;
    simpleView->setObjectName("storylineSimpleView");
    auto simpleOuter = new QVBoxLayout(simpleView);
    simpleOuter->setContentsMargins(0, 0, 0, 0);
    simpleScroll_ = new QScrollArea;
    simpleScroll_->setObjectName("storylineSimpleScroll");
    simpleScroll_->setWidgetResizable(true);
    simpleScroll_->setFrameShape(QFrame::NoFrame);
    simpleOuter->addWidget(simpleScroll_, 1);
    auto simpleBottom = new QHBoxLayout;
    simpleUnlockBtn_ = button(simpleBottom, "Add unlock…", "storylineUnlockLocation");
    connect(simpleUnlockBtn_, &QPushButton::clicked, this, &CampaignEditor::editUnlocks);
    simpleBottom->addStretch(1);
    simpleOuter->addLayout(simpleBottom);
    entryModeStack_->addWidget(simpleView);

    // Page 1: Advanced View — full branch table and custom arrival rules.
    auto advancedView = new QWidget;
    advancedView->setObjectName("storylineAdvancedView");
    auto branchLayout = new QVBoxLayout(advancedView);
    branchLayout->setContentsMargins(0, 0, 0, 0);
    auto unlockRow = new QHBoxLayout;
    unlockSummary_ = new QLabel("Unlocked after: Game default");
    unlockSummary_->setObjectName("storylineUnlockSummary");
    unlockSummary_->setTextFormat(Qt::RichText);
    unlockSummary_->setTextInteractionFlags(Qt::TextBrowserInteraction);
    unlockSummary_->setWordWrap(true);
    unlockRow->addWidget(unlockSummary_, 1);
    auto advUnlockLocation = button(unlockRow, "Edit unlocks…", "storylineAdvancedUnlockLocation");
    connect(advUnlockLocation, &QPushButton::clicked, this, &CampaignEditor::editUnlocks);
    branchLayout->addLayout(unlockRow);
    lockoutSummary_ = new QLabel("Hidden / locked out by: None");
    lockoutSummary_->setObjectName("storylineLockoutSummary");
    lockoutSummary_->setTextFormat(Qt::RichText);
    lockoutSummary_->setTextInteractionFlags(Qt::TextBrowserInteraction);
    lockoutSummary_->setWordWrap(true);
    branchLayout->addWidget(lockoutSummary_);
    auto openImpactLink = [this](const QString &href) {
        const auto parts = href.split(':');
        if (parts.isEmpty()) return;
        const int row = parts[0].toInt();
        const int off = parts.size() > 1 ? parts[1].toInt() : -1;
        if (row >= 2) selectEvent(row, off);
    };
    connect(unlockSummary_, &QLabel::linkActivated, this, openImpactLink);
    connect(lockoutSummary_, &QLabel::linkActivated, this, openImpactLink);
    auto replaceRow = new QHBoxLayout;
    replaceBuiltIn_ = new QCheckBox("Replace built-in game rules (do not fall back)");
    replaceBuiltIn_->setObjectName("storylineReplaceBuiltIn");
    replaceBuiltIn_->setToolTip(
        "When checked, only the custom branches listed above run for this location; unmatched arrivals stay on the World Map instead of falling back to the original game rules.");
    replaceRow->addWidget(replaceBuiltIn_, 1);
    copyBuiltIn_ = button(replaceRow, "Copy built-in rules to custom", "storylineCopyBuiltIn");
    copyBuiltIn_->setToolTip(
        "Copies this location's built-in game branches (including Chaos Frame ranges) into editable custom branches and turns off built-in fallback.");
    branchLayout->addLayout(replaceRow);
    connect(replaceBuiltIn_, &QCheckBox::toggled, this, [this](bool checked) {
        const int node = branchNode_->currentData().toInt();
        if (node < 1 || node > 40) return;
        changeBranch([node, checked](SceneEvents &events) { events.setWorldNodeReplace(node, checked); },
                     checked ? "Replace built-in location entry rules"
                             : "Restore built-in location entry fallback");
    });
    connect(copyBuiltIn_, &QPushButton::clicked, this, &CampaignEditor::copyBuiltInRules);
    rules_ = new QTableWidget(0, 3);
    rules_->setObjectName("storylineRules");
    rules_->setHorizontalHeaderLabels({"When", "Enter event", "Source"});
    rules_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    rules_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    rules_->setWordWrap(true);
    rules_->setSelectionBehavior(QAbstractItemView::SelectRows);
    rules_->setSelectionMode(QAbstractItemView::SingleSelection);
    rules_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    rules_->setMinimumHeight(110);
    auto branchSplit = new QSplitter(Qt::Vertical);
    branchSplit->addWidget(rules_);
    branchDetails_ = new QScrollArea;
    branchDetails_->setObjectName("storylineBranchDetails");
    branchDetails_->setWidgetResizable(true);
    branchSplit->addWidget(branchDetails_);
    branchSplit->setStretchFactor(0, 2);
    branchSplit->setStretchFactor(1, 3);
    branchSplit->setSizes({210, 390});
    branchLayout->addWidget(branchSplit, 1);
    auto ruleActionsTop = new QHBoxLayout;
    auto addRule = button(ruleActionsTop, "Add branch…", "storylineAddBranch"),
         editRuleButton = button(ruleActionsTop, "Edit branch…", "storylineEditBranch"),
         removeRule = button(ruleActionsTop, "Remove branch", "storylineRemoveBranch");
    branchLayout->addLayout(ruleActionsTop);
    auto ruleActionsBottom = new QHBoxLayout;
    auto openEvent = button(ruleActionsBottom, "Open destination event", "storylineOpenEvent");
    ruleActionsBottom->addStretch();
    branchLayout->addLayout(ruleActionsBottom);
    routeInfo_ = new QLabel;
    routeInfo_->setObjectName("storylineOriginalRules");
    routeInfo_->setWordWrap(true);
    routeInfo_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    branchLayout->addWidget(routeInfo_);
    entryModeStack_->addWidget(advancedView);

    connect(advancedRules_, &QCheckBox::toggled, this, [this](bool checked) {
        if (!loading_) {
            userAdvancedOverride_ = true;
            userAdvancedValue_ = checked;
        }
        entryModeStack_->setCurrentIndex(checked ? 1 : 0);
    });

    nodeInspector_ = new QTabWidget;
    nodeInspector_->setObjectName("campaignNodeInspector");
    nodeInspector_->setMinimumWidth(380);
    nodeInspector_->addTab(fields, "Location");
    nodeInspector_->addTab(branches, "Entry rules");
    connect(nodeInspector_, &QTabWidget::currentChanged, this, [this](int index) {
        if (index == 1 && branchesDirty_ && !loading_)
            showBranches();
    });
    split->addWidget(nodeInspector_);
    split->setSizes({200, 560, 420});
    const bool prof = qEnvironmentVariable("LORDLY_PROFILE_LOAD") == "1";
    QElapsedTimer profTimer;
    if (prof) profTimer.start();
    auto profMark = [&](const char *label) {
        if (prof)
            std::fprintf(stderr, "[profile] campaign.%s=%lldms\n", label, profTimer.restart());
    };
    tabs_->addTab(world, "World Map");
    profMark("worldTab");
    scenarios_ = new ScenarioEditor(p, undo, changed_);
    tabs_->addTab(scenarios_, "Scenarios");
    profMark("scenarios");
    story_ = new QTabWidget;
    story_->setObjectName("storylineTabs");
    auto flowPage = new QWidget;
    auto flowLayout = new QVBoxLayout(flowPage);
    auto flowHelp = new QLabel(
        "Shows which missions and cutscenes can trigger from each World Map location at the selected Chaos Frame.");
    flowHelp->setWordWrap(true);
    flowHelp->setStyleSheet("color: #6b5b45;");
    flowLayout->addWidget(flowHelp);
    auto flowControls = new QHBoxLayout;
    flowControls->addWidget(new QLabel("Preview entry routes at Chaos Frame"));
    flowChaos_ = new QSpinBox;
    flowChaos_->setRange(0, 100);
    flowChaos_->setValue(50);
    flowChaos_->setObjectName("storylineChaos");
    flowControls->addWidget(flowChaos_);
    flowSearch_ = new QLineEdit;
    flowSearch_->setObjectName("storylineFlowSearch");
    flowSearch_->setPlaceholderText("Filter locations, missions, or cutscenes...");
    flowSearch_->setClearButtonEnabled(true);
    flowControls->addWidget(flowSearch_, 1);
    auto openFlow = button(flowControls, "Open selected…", "storylineOpenConnection");
    flowLayout->addLayout(flowControls);
    flow_ = new QTreeWidget;
    flow_->setObjectName("storylineFlow");
    flow_->setHeaderLabels({"Map location → event row → cutscene", "Condition / trigger"});
    flow_->header()->setSectionResizeMode(0, QHeaderView::Interactive);
    flow_->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    flow_->setColumnWidth(0, 460);
    flow_->setWordWrap(true);
    flowLayout->addWidget(flow_, 1);
    story_->addTab(flowPage, "Flow");
    events_ = new ScenarioEventEditor(p, undo, changed_);
    events_->setCreateScenario([this](int location){createMission(location);});
    events_->showAllRows();
    events_->setObjectName("storylineEvents");
    for (auto child : events_->findChildren<QObject *>())
        if (child->objectName().startsWith("scenarioEvent"))
            child->setObjectName(
                QString(child->objectName()).replace("scenarioEvent", "storylineEvent"));
    story_->addTab(events_, "Event rows");
    profMark("events");
    auto cutscenes = cutscenes_ = new CutsceneEditor(p->rom(), nullptr, p, undo, changed_);
    story_->addTab(cutscenes, "Cutscenes");
    profMark("cutscenes");
    const int storylineTab=tabs_->addTab(story_, "Storyline");
    auto badgeArea = new QWidget;
    auto badgeLayout = new QHBoxLayout(badgeArea);
    // The themed tab's outer margin is part of its rectangle, so keep the
    // badge inset from that edge instead of filling the native button slot.
    badgeLayout->setContentsMargins(0, 0, 12, 0);
    auto badge = new QLabel("W.I.P");
    badge->setObjectName("storylineWipBadge");
    badge->setStyleSheet("color: #b51f1f; background: #f1d99c; font-weight: bold; border-radius: 3px; padding: 2px 5px;");
    badge->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    badge->setAttribute(Qt::WA_TransparentForMouseEvents);
    badgeLayout->addWidget(badge);
    badgeArea->setAttribute(Qt::WA_TransparentForMouseEvents);
    badgeArea->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    badgeArea->adjustSize();
    tabs_->tabBar()->setTabButton(storylineTab,QTabBar::RightSide,badgeArea);
    tabs_->setCurrentWidget(scenarios_);
    events_->editCutscene = [this](int selector,int row,int at) { openCutscene(selector,row,at,false,{}); };
    events_->editCutsceneWithRule = [this](int selector,int row,int at,const QString &authoredId) {
        openCutscene(selector,row,at,false,authoredId);
    };
    events_->openWorldEntryRules = [this](int node) { selectBranch(node); };
    scenarios_->openStoryline = [this](int key) {
        const auto rows = project_->sceneEvents()->scenarioRows(key);
        WorkspaceRegistry::reveal(story_);
        story_->setCurrentIndex(0);
        refreshFlow();
        for (int i = 0; i < flow_->topLevelItemCount(); ++i) {
            auto node = flow_->topLevelItem(i);
            for (int j = 0; j < node->childCount(); ++j)
                if (rows.contains(node->child(j)->data(0, Qt::UserRole + 1).toInt())) {
                    node->setExpanded(true);
                    node->child(j)->setExpanded(true);
                    flow_->setCurrentItem(node->child(j));
                    flow_->scrollToItem(node->child(j));
                    return;
                }
        }
    };
    for (auto child : scenarios_->findChildren<QWidget *>())
        if (auto events = dynamic_cast<ScenarioEventEditor *>(child)) {
            events->editCutscene = [this](int selector,int row,int at) { openCutscene(selector,row,at,true,{}); };
            events->editCutsceneWithRule = [this](int selector,int row,int at,const QString &authoredId) {
                openCutscene(selector,row,at,true,authoredId);
            };
            events->openWorldEntryRules = [this](int node) { selectBranch(node); };
        }
    connect(flowChaos_, &QSpinBox::valueChanged, this, [this] {
        if (!loading_)
            refreshFlow();
    });
    connect(flowSearch_, &QLineEdit::textChanged, this, [this] {
        if (!loading_)
            refreshFlow();
    });
    connect(story_, &QTabWidget::currentChanged, this, [this](int index) {
        if (!loading_ && index == 0)
            refreshFlow();
        else if (!loading_ && story_->widget(index) == events_ && pendingEventNode_ > 0) {
            const int targetNode = pendingEventNode_;
            pendingEventNode_ = -1;
            events_->selectLocation(targetNode);
        }
    });
    connect(tabs_, &QTabWidget::currentChanged, this, [this] {
        if (!loading_ && tabs_->currentWidget() == story_ && story_->currentIndex() == 0)
            refreshFlow();
    });
    auto follow = [this] {
        auto item = flow_->currentItem();
        if (!item)
            return;
        const int id = item->data(0, Qt::UserRole + 1).toInt();
        const auto kind = item->data(0, Qt::UserRole).toString();
        if (kind == "event")
            selectEvent(id);
        else if (kind == "scene")
            openCutscene(id, item->data(0, Qt::UserRole + 2).toInt(),
                         item->data(0, Qt::UserRole + 3).toInt());
        else if (kind == "cutscene-group")
            item->setExpanded(!item->isExpanded());
        else if (kind == "scenario") {
            WorkspaceRegistry::reveal(scenarios_);
            scenarios_->selectScenario(id);
            scenarios_->findChild<QTabBar *>("scenarioNavigation")->setCurrentIndex(0);
        } else if (kind == "node") {
            selectBranch(id);
        }
    };
    connect(openFlow, &QPushButton::clicked, this, follow);
    connect(flow_, &QTreeWidget::itemDoubleClicked, this, [follow] { follow(); });
    notice_ = new QLabel;
    notice_->setObjectName("campaignNotice");
    notice_->setWordWrap(true);
    layout->addWidget(notice_);
    canvas_->roadMessage=[this](const QString &message){notice_->setText(message);};
    connect(nodes_, &QListWidget::currentRowChanged, this, [this] {
        if (!loading_) {
            if(nodes_->currentItem())preferredNode_=nodes_->currentItem()->data(Qt::UserRole).toInt();
            showNode();
        }
    });
    connect(nodes_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        preferredNode_=item->data(Qt::UserRole).toInt();
    });
    connect(branchNode_, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_)
            return;
        const int id = branchNode_->currentData().toInt();
        if (id > 0 && (!nodes_->currentItem() || nodes_->currentItem()->data(Qt::UserRole).toInt() != id)) {
            const QSignalBlocker block(nodes_);
            for (int row = 0; row < nodes_->count(); ++row)
                if (nodes_->item(row)->data(Qt::UserRole).toInt() == id) {
                    preferredNode_ = id;
                    nodes_->setCurrentRow(row);
                    break;
                }
            showNode();
            return;
        }
        showBranches();
    });
    connect(roads_, &QListWidget::currentRowChanged, this, [this,removeRoad] {
        canvas_->selectedRoad=roads_->currentItem()?roads_->currentItem()->data(Qt::UserRole).toInt():0;
        removeRoad->setEnabled(canvas_->selectedRoad>0);canvas_->update();
    });
    connect(create, &QPushButton::clicked, this, &CampaignEditor::createNode);
    canvas_->placementModeChanged=[this,create](bool active) {
        create->setText(active?"Cancel placement":"Create map location");
        notice_->setText(active?"Click the map to place a location. Esc or right-click to cancel.":QString());
    };
    canvas_->locationPlaced=[this](int id,QPoint position) {
        try {
            auto map=*project_->campaignMap();
            if(!map.availableNodes(!NewCampaign::settings(*project_->sceneEvents()).isEmpty()).contains(id))throw Error("This map location slot is already in use");
            const int label=map.label(id)>0?map.label(id):map.labels().firstKey();
            map.setNode(id,position,label);map.setName(id,"New map location");
            canvas_->cancelPlacement();commitMap(map,"Create map location");selectNode(id);
            label_->setFocus();label_->selectAll();
        }catch(const Error &e){setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));}
    };
    auto applyNodeChanges = [this] {
        if (loading_ || !nodes_->currentItem())
            return;
        try {
            auto map = *project_->campaignMap();
            const int id = nodes_->currentItem()->data(Qt::UserRole).toInt();
            map.setNode(id, {x_->value(), y_->value()}, map.label(id));
            map.setName(id, label_->text());
            commitMap(map, "Edit map location");
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    };
    connect(apply, &QPushButton::clicked, this, applyNodeChanges);
    connect(x_, &QSpinBox::valueChanged, this, applyNodeChanges);
    connect(y_, &QSpinBox::valueChanged, this, applyNodeChanges);
    connect(label_, &QLineEdit::editingFinished, this, applyNodeChanges);
    connect(icon_,&QComboBox::activated,this,[this] {
        if(loading_ || !nodes_->currentItem())return;
        try {auto map=*project_->campaignMap();map.setIcon(nodes_->currentItem()->data(Qt::UserRole).toInt(),icon_->currentData().toInt());commitMap(map,"Change location icon");}
        catch(const Error &e){notice_->setText(QString::fromUtf8(e.what()));showNode();}
    });
    canvas_->connectionModeChanged=[this,addRoad](bool active) {
        addRoad->setText(active ? "Cancel connection" : "Add connection");
        notice_->setText(active ? "Click the destination map location. Esc or right-click to cancel." : QString());
    };
    connect(addRoad,&QPushButton::clicked,this,[this] {
        if (canvas_->choosingConnection()) { canvas_->cancelConnection(); return; }
        if (!nodes_->currentItem()) return;
        const int from=nodes_->currentItem()->data(Qt::UserRole).toInt();
        const auto &map=*project_->campaignMap();
        for(int to=1;to<=CampaignMap::nodeCount;++to) {
            if(to==from || !map.position(to).x())continue;
            bool connected=false;
            for(int r=1;r<=map.totalRoads();++r) connected|=map.road(r)==qMakePair(from,to)||map.road(r)==qMakePair(to,from);
            if(!connected){canvas_->beginConnection(from);return;}
        }
        notice_->setText("No unconnected locations remain.");
    });
    canvas_->connectionPicked=[this](int from,int to) {
        try {
            auto map=*project_->campaignMap();const int id=map.addRoad(from,to);
            canvas_->cancelConnection();commitMap(map,"Add world-map connection");
            for(int row=0;row<roads_->count();++row)if(roads_->item(row)->data(Qt::UserRole).toInt()==id)roads_->setCurrentRow(row);
        } catch(const Error &e){setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));}
    };
    connect(removeRoad,&QPushButton::clicked,this,[this] {
        if(!roads_->currentItem())return;
        try {
            auto map=*project_->campaignMap();
            map.removeRoad(roads_->currentItem()->data(Qt::UserRole).toInt());
            commitMap(map,"Remove world-map connection");
        } catch(const Error &e){setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));}
    });
    connect(branch, &QPushButton::clicked, this, [this] {
        if (!nodes_->currentItem())
            return;
        selectBranch(nodes_->currentItem()->data(Qt::UserRole).toInt());
    });
    connect(addRule, &QPushButton::clicked, this, [this] { editRule(-1); });
    connect(editRuleButton, &QPushButton::clicked, this, [this] {
        if (rules_->currentRow() >= 0)
            editRule(rules_->currentRow());
    });
    connect(rules_,&QTableWidget::cellDoubleClicked,this,[this](int row,int){editRule(row);});
    connect(removeRule, &QPushButton::clicked, this, [this] {
        const int row = rules_->currentRow(), node = branchNode_->currentData().toInt();
        if (row < 0 || rules_->item(row,0)->data(Qt::UserRole).toInt()<0)
            return;
        try {
            auto events = *project_->sceneEvents();
            auto a = events.flagEdits()["0"].toObject()[QString::number(node)].toArray();
            a.removeAt(row);
            events.setWorldRules(node, a);
            StoryEditCommand::commit(project_, undo_, events, "Remove story branch");
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(openEvent, &QPushButton::clicked, this, [this] {
        const int row = rules_->currentRow();
        if (row < 0)
            return;
        selectEvent(rules_->item(row, 1)->data(Qt::UserRole).toInt());
    });
    connect(rules_,&QTableWidget::itemSelectionChanged,this,[this,editRuleButton,removeRule,openEvent] {
        const int row=rules_->currentRow();const auto item=row>=0?rules_->item(row,0):nullptr;
        const bool custom=item && item->data(Qt::UserRole).toInt()>=0;
        editRuleButton->setEnabled(custom);
        editRuleButton->setText("Edit branch…");
        editRuleButton->setToolTip(custom ? QString() : "Built-in game conditions can be edited directly below.");
        removeRule->setEnabled(custom);openEvent->setEnabled(item!=nullptr);
        showBranchConditions();
        showSimpleEntryView();
    });
    canvas_->roadPicked=[this](int id) {
        const auto ends=project_->campaignMap()->road(id);
        const int node=nodes_->currentItem()?nodes_->currentItem()->data(Qt::UserRole).toInt():0;
        if (node!=ends.first && node!=ends.second)selectNode(ends.first);
        for(int row=0;row<roads_->count();++row)if(roads_->item(row)->data(Qt::UserRole).toInt()==id)roads_->setCurrentRow(row);
    };
    canvas_->roadShaped=[this](int road,const QVector<QPoint> &points) {
        try {
            auto map=*project_->campaignMap();map.setRoadDots(road,points);
            commitMap(map,"Reshape world-map road");
        } catch(const Error &e){setNotice(notice_, NoticeSeverity::Error, QString::fromUtf8(e.what()));}
    };
    canvas_->picked = [this](int node) { selectNode(node); };
    canvas_->moved = [this](int node, QPoint point) {
        try {
            auto map = *project_->campaignMap();
            map.setNode(node, point, map.label(node));
            commitMap(map, "Move map location");
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    };
    const auto campaignDomains = Domain::WorldMap | Domain::Events | Domain::Scenarios | Domain::Names;
    watchProjectChanges(undo_, this, campaignDomains, [this](const ProjectChangeSet &) {
        refresh();
        changed_();
    });
    // Story pages can be detached from the campaign tabs by MainWindow.
    watchProjectChanges(undo_, branches, campaignDomains, [this](const ProjectChangeSet &) {
        if (!isVisible())
            refresh();
    });
    watchProjectChanges(undo_, flowPage, campaignDomains | Domain::Scenes,
                        [this](const ProjectChangeSet &) { refreshFlow(); });
    refresh();
    profMark("refresh");
}
QString CampaignEditor::eventName(int row) const {
    if(project_->sceneEvents()&&!project_->sceneEvents()->missionName(row).isEmpty())return project_->sceneEvents()->missionName(row);
    QStringList names;
    for (int key : routes_.keys.value(row))
        if (project_->scenarios()->entries().contains(key))
            names << project_->scenarios()->scenario(key).name;
    return QString("Event row %1%2")
        .arg(row)
        .arg(names.isEmpty() ? QString() : " · " + names.join(" / "));
}
QComboBox *CampaignEditor::eventPicker() const {
    auto box = new QComboBox;
    box->setMinimumContentsLength(12);
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    box->setMinimumHeight(24);
    for (int row = 2; row < SceneEvents::rowCapacity; ++row)
        if (routes_.scripts.contains(row)||!project_->sceneEvents()->missionName(row).isEmpty())
            box->addItem(eventName(row), row);
    return box;
}
void CampaignEditor::refresh() {
    loading_ = true;
    const int selected = preferredNode_;
    const int branch = branchNode_->currentData().toInt();
    nodes_->clear();
    branchNode_->clear();

    const auto &map = *project_->campaignMap();
    {const QSignalBlocker block(icon_);icon_->clear();
        for(int id:map.iconIds())icon_->addItem(QIcon(QPixmap::fromImage(map.iconFrame(id,1,0).scaled(32,32))),map.iconName(id),id);
    }
    for (int id = 1; id <= CampaignMap::nodeCount; ++id)
        if (map.position(id).x()) {
            const auto text = QString("%1 · %2").arg(id).arg(map.displayName(id));
            auto item = new QListWidgetItem(text, nodes_);
            item->setData(Qt::UserRole, id);
            if (id == selected)
                nodes_->setCurrentItem(item);
            branchNode_->addItem(text, id);

        }
    if (!nodes_->currentItem() && nodes_->count())
        nodes_->setCurrentRow(0);
    const int activeNode = nodes_->currentItem() ? nodes_->currentItem()->data(Qt::UserRole).toInt() : branch;
    branchNode_->setCurrentIndex(qMax(0, branchNode_->findData(activeNode)));
    auto create = findChild<QPushButton *>("campaignCreateNode");
    create->setEnabled(!map.availableNodes(!NewCampaign::settings(*project_->sceneEvents()).isEmpty()).isEmpty());
    create->setToolTip(map.availableNodes(!NewCampaign::settings(*project_->sceneEvents()).isEmpty()).isEmpty() ? "No unused map location slots remain." : QString());
    loading_ = false;
    canvas_->syncMap();
    showNode();
}
void CampaignEditor::showNode() {
    canvas_->cancelConnection();
    canvas_->cancelPlacement();
    if (!nodes_->currentItem())
        return;
    const int node = nodes_->currentItem()->data(Qt::UserRole).toInt();
    findChild<QPushButton *>("campaignCreateScenario")->setVisible(
        project_->sceneEvents().has_value());
    const auto &map = *project_->campaignMap();
    {
        const QSignalBlocker blocked(roads_);
        const int previous=canvas_->selectedRoad;roads_->clear();
        for(int id=1;id<=map.totalRoads();++id) {
            const auto ends=map.road(id);
            if(ends.first==node || ends.second==node) {
                auto item=new QListWidgetItem(map.displayName(ends.first==node?ends.second:ends.first),roads_);
                item->setData(Qt::UserRole,id);
                if(id==previous)roads_->setCurrentItem(item);
            }
        }
        if(!roads_->currentItem() && roads_->count())roads_->setCurrentRow(0);
        canvas_->selectedRoad=roads_->currentItem()?roads_->currentItem()->data(Qt::UserRole).toInt():0;
        findChild<QPushButton *>("campaignRemoveRoad")->setEnabled(canvas_->selectedRoad>0);
    }
    {
        const QSignalBlocker bx(x_), by(y_), bl(label_);
        x_->setValue(map.position(node).x());
        y_->setValue(map.position(node).y());
        label_->setText(map.name(node));
    }
    description_->selectDescription("locations", node - 1);
    {const QSignalBlocker block(icon_);icon_->setCurrentIndex(icon_->findData(map.icon(node)));}
    canvas_->selected = node;
    canvas_->update();
    {
        const QSignalBlocker b(branchNode_);
        const int idx = branchNode_->findData(node);
        if (idx >= 0)
            branchNode_->setCurrentIndex(idx);
    }
    branchesDirty_ = true;
    if (nodeInspector_ && nodeInspector_->currentIndex() == 1)
        showBranches();
    // Defer syncing the hidden Storyline Event rows tab until it is actually shown.
    pendingEventNode_ = node;
    if (tabs_->currentIndex() == 0 && story_ && story_->isVisible() && story_->currentWidget() == events_) {
        events_->selectLocation(node);
        pendingEventNode_ = -1;
    }
}
QWidget *CampaignEditor::mapPage() const { return canvas_; }
QWidget *CampaignEditor::flowPage() const { return flow_; }
QWidget *CampaignEditor::branchPage() const { return rules_; }

void CampaignEditor::selectBranch(int id) {
    selectNode(id);
    if (nodeInspector_) {
        nodeInspector_->setCurrentIndex(1);
        if (branchesDirty_)
            showBranches();
    }
}

void CampaignEditor::selectNode(int node) {
    for (int row = 0; row < nodes_->count(); ++row)
        if (nodes_->item(row)->data(Qt::UserRole).toInt() == node) {
            preferredNode_=node;
            WorkspaceRegistry::reveal(this);
            tabs_->setCurrentIndex(0);
            {
                const QSignalBlocker block(nodes_);
                nodes_->setCurrentRow(row);
            }
            showNode();
            return;
        }
}
void CampaignEditor::selectEvent(int row, int offset, const QString &authoredId) {
    pendingEventNode_ = -1;
    WorkspaceRegistry::reveal(story_);
    story_->setCurrentWidget(events_);
    if (!authoredId.isEmpty())
        events_->selectEventRule(row, offset, authoredId);
    else
        events_->selectEventRow(row, offset);
}
QTabWidget *CampaignEditor::takeStorylineTabs() {
    if (!story_ || !tabs_) return story_;
    const int idx = tabs_->indexOf(story_);
    if (idx >= 0) {
        tabs_->tabBar()->setTabButton(idx, QTabBar::RightSide, nullptr);
        tabs_->removeTab(idx);
    }
    refreshFlow();
    return story_;
}
void CampaignEditor::addWorkspaceTab(QWidget *page, const QString &title) {
    if (page && tabs_) tabs_->addTab(page, title);
}
void CampaignEditor::openCutscene(int selector, int eventRow, int requestOffset,
                                  bool fromScenarioTab, const QString &authoredId) {
    auto editor = cutscenes_;
    if (!editor)
        return;
    const EditLocation target{"scene", selector};
    if (openWorkspace) {
        if (!openWorkspace(target))
            return;
    } else {
        WorkspaceRegistry::reveal(editor);
        if (!editor->openScene(target))
            return;
    }
    const EditLocation back = eventRow < 0 ? EditLocation{} :
        EditLocation{fromScenarioTab ? "scenario-event-rule" : "story-event",
                     eventRow, requestOffset, authoredId};
    editor->setReturnLocation(back, fromScenarioTab ? "← Back to Scenario Events" : "← Back to Event Row");
    if (eventRow >= 0 && requestOffset >= 0)
        if (auto preview = editor->findChild<ScenePreview *>())
            preview->selectEventLaunch(eventRow, requestOffset);
}
void CampaignEditor::refreshFlow() {
    static const QHash<int, QVector<const SceneEventSite *>> sitesByRow = [] {
        QHash<int, QVector<const SceneEventSite *>> byRow;
        for (const auto &site : SceneEvents::sites())
            byRow[site.row].append(&site);
        return byRow;
    }();
    flow_->setUpdatesEnabled(false);
    flow_->clear();
    auto routes = routes_;
    routes.scripts[0] = project_->sceneEvents()->program(0);
    const auto &map = *project_->campaignMap();
    const auto &scenarios = project_->scenarios()->entries();
    const auto &events = *project_->sceneEvents();
    const auto *programs = project_->scenePrograms() ? &*project_->scenePrograms() : nullptr;
    QHash<int, SceneId> selectorToScene;
    if (programs) {
        for (const auto &id : programs->scenes())
            for (int sel : programs->resource(id).selectors)
                selectorToScene.insert(sel, id);
    }
    auto cutsceneName = [&](int selector) -> QString {
        if (programs) {
            const auto it = selectorToScene.constFind(selector);
            if (it != selectorToScene.cend())
                return programs->displayName(it.value());
        }
        return QString("Cutscene [%1]").arg(selector);
    };
    const QString filter = flowSearch_ ? flowSearch_->text().trimmed() : QString();
    auto matchesFilter = [&](const QString &a, const QString &b) {
        return filter.isEmpty() || a.contains(filter, Qt::CaseInsensitive) ||
               b.contains(filter, Qt::CaseInsensitive);
    };

    for (int node = 1; node <= CampaignMap::nodeCount; ++node) {
        if (!map.position(node).x())
            continue;
        routes.nodes[node] = {map.name(node), map.position(node)};
        const QString nodeLabel = QString("%1 · %2").arg(node).arg(map.displayName(node));
        const bool nodeMatches = matchesFilter(nodeLabel, "World-map entry");
        auto *parent = new QTreeWidgetItem({nodeLabel, "World-map entry"});
        parent->setData(0, Qt::UserRole, "node");
        parent->setData(0, Qt::UserRole + 1, node);
        bool anyChildMatched = false;
        try {
            for (const auto &route : routes.routes(node, flowChaos_->value())) {
                QStringList checks;
                for (auto it = route.requirements.cbegin(); it != route.requirements.cend(); ++it)
                    checks << events.flagName(it.key(), 0) + (it.value() ? " ON" : " OFF");
                const QString evLabel = eventName(route.event);
                const QString evCond =
                    checks.isEmpty() ? QString("Always at this Chaos Frame") : checks.join(", ");
                const bool evMatches = nodeMatches || matchesFilter(evLabel, evCond);
                auto *eventItem = new QTreeWidgetItem({evLabel, evCond});
                eventItem->setData(0, Qt::UserRole, "event");
                eventItem->setData(0, Qt::UserRole + 1, route.event);
                bool evSubMatched = false;

                for (int key : routes_.keys.value(route.event)) {
                    if (!scenarios.contains(key))
                        continue;
                    const QString scenName = project_->scenarios()->scenario(key).name;
                    if (evMatches || matchesFilter(scenName, "Scenario map")) {
                        auto *scenario = new QTreeWidgetItem(eventItem, {scenName, "Scenario map"});
                        scenario->setData(0, Qt::UserRole, "scenario");
                        scenario->setData(0, Qt::UserRole + 1, key);
                        if (!filter.isEmpty() && matchesFilter(scenName, "Scenario map"))
                            evSubMatched = true;
                    }
                }

                struct FlowCutsceneEntry {
                    int selector = -1;
                    int offset = -1;
                    QString name;
                    QString trigger;
                };
                QVector<FlowCutsceneEntry> cutscenes;
                QSet<QPair<int, int>> seenCutscenes;
                for (const SceneEventSite *site : sitesByRow.value(route.event)) {
                    const int selector = events.target(site->id);
                    seenCutscenes.insert({site->offset, selector});
                    QString trig = EventScript::handlerTitle(route.event, site->offset);
                    if (trig.isEmpty())
                        trig = "Event cutscene";
                    cutscenes.append({selector, site->offset, cutsceneName(selector), trig});
                }
                for (const auto &ref : events.sceneReferences(route.event)) {
                    if (seenCutscenes.contains({ref.offset, ref.selector}))
                        continue;
                    seenCutscenes.insert({ref.offset, ref.selector});
                    QString trig = ref.name.trimmed();
                    if (trig.isEmpty())
                        trig = EventScript::handlerTitle(route.event, ref.offset);
                    if (trig.isEmpty())
                        trig = "Event rule";
                    cutscenes.append({ref.selector, ref.offset, cutsceneName(ref.selector), trig});
                }
                if (!cutscenes.isEmpty()) {
                    QVector<FlowCutsceneEntry> visibleCutscenes;
                    for (const auto &cs : cutscenes)
                        if (evMatches || matchesFilter(cs.name, cs.trigger))
                            visibleCutscenes.append(cs);
                    if (!visibleCutscenes.isEmpty()) {
                        auto *group = new QTreeWidgetItem(
                            eventItem,
                            {QString("Cutscenes (%1)").arg(visibleCutscenes.size()),
                             "Expand to view cutscenes"});
                        group->setData(0, Qt::UserRole, "cutscene-group");
                        for (const auto &cs : visibleCutscenes) {
                            auto *scene = new QTreeWidgetItem(group, {cs.name, cs.trigger});
                            scene->setData(0, Qt::UserRole, "scene");
                            scene->setData(0, Qt::UserRole + 1, cs.selector);
                            scene->setData(0, Qt::UserRole + 2, route.event);
                            scene->setData(0, Qt::UserRole + 3, cs.offset);
                            if (!filter.isEmpty() && matchesFilter(cs.name, cs.trigger))
                                evSubMatched = true;
                        }
                        if (!filter.isEmpty() && evSubMatched)
                            group->setExpanded(true);
                    }
                }
                if (filter.isEmpty() || evMatches || evSubMatched) {
                    parent->addChild(eventItem);
                    anyChildMatched = true;
                    if (!filter.isEmpty() && evSubMatched)
                        eventItem->setExpanded(true);
                } else {
                    delete eventItem;
                }
            }
        } catch (const Error &e) {
            new QTreeWidgetItem(parent, {"Route preview unavailable", QString::fromUtf8(e.what())});
            anyChildMatched = true;
        }
        if (filter.isEmpty() || nodeMatches || anyChildMatched) {
            flow_->addTopLevelItem(parent);
            if (!filter.isEmpty() && anyChildMatched)
                parent->setExpanded(true);
        } else {
            delete parent;
        }
    }
    flow_->setUpdatesEnabled(true);
}
void CampaignEditor::syncEntryMode(int node) {
    if (!advancedRules_ || !entryModeStack_ || !project_->sceneEvents()) return;
    const auto customRules =
        project_->sceneEvents()->flagEdits()["0"].toObject()[QString::number(node)].toArray();
    const bool hasCustom = !customRules.isEmpty() || project_->sceneEvents()->worldNodeReplaced(node);
    const bool useAdvanced = userAdvancedOverride_ ? userAdvancedValue_ : hasCustom;
    const QSignalBlocker b(advancedRules_);
    advancedRules_->setChecked(useAdvanced);
    entryModeStack_->setCurrentIndex(useAdvanced ? 1 : 0);
}
void CampaignEditor::showBranches() {
    branchesDirty_ = false;
    const int node = branchNode_->currentData().toInt();
    syncEntryMode(node);
    const bool sameNode=branchDetailsNode_==node;
    const int previous=sameNode?rules_->currentRow():0;branchDetailsNode_=node;
    const auto previousKey=sameNode&&branchEntries_.contains(previous)?entryIdentity(branchEntries_[previous]):QString{};
    const QSignalBlocker block(rules_);branchEntries_.clear();branchEntryErrors_.clear();
    if (unlockSummary_ || lockoutSummary_) {
        QStringList customUnlockLinks, retailUnlockLinks, lockoutLinks;
        const auto allEdits = project_->sceneEvents()->flagEdits();
        const QString locKey = QString::number(node);
        QSet<int> customUnlockRows;
        for (int row = 2; row < SceneEvents::rowCapacity; ++row) {
            if (allEdits[QString::number(row)].toObject()["unlockNodes"].toObject()[locKey].toBool()) {
                customUnlockRows.insert(row);
                customUnlockLinks << QString("<a href=\"%1:-1\">%2</a>").arg(row).arg(eventName(row).toHtmlEscaped());
            }
        }
        if (project_->scenePrograms()) {
            const auto impacts = EventFlagLinks::worldLocationImpacts(
                project_->rom(), *project_->sceneEvents(), *project_->scenePrograms(), node);
            for (const auto &imp : impacts) {
                const QString link = QString("<a href=\"%1:%2\">%3</a>")
                                         .arg(imp.row)
                                         .arg(imp.offset)
                                         .arg(eventName(imp.row).toHtmlEscaped());
                if (imp.opensLocation && !customUnlockRows.contains(imp.row))
                    retailUnlockLinks << link;
                if (imp.hidesLocation || imp.clearsMarker) {
                    const QString kind = imp.hidesLocation && imp.clearsMarker ? "hides & clears marker"
                                         : imp.hidesLocation                   ? "hides"
                                                                               : "clears marker";
                    lockoutLinks << QString("%1 (%2)").arg(link, kind);
                }
            }
        }
        if (unlockSummary_) {
            QStringList allUnlock = customUnlockLinks + retailUnlockLinks;
            unlockSummary_->setText(
                allUnlock.isEmpty()
                    ? "<b>Unlocked after:</b> Game default"
                    : QString("<b>Unlocked after:</b> %1").arg(allUnlock.join(", ")));
        }
        if (lockoutSummary_) {
            lockoutSummary_->setText(
                lockoutLinks.isEmpty()
                    ? "<b>Hidden / locked out by:</b> None"
                    : QString("<b>Hidden / locked out by:</b> %1").arg(lockoutLinks.join(", ")));
        }
    }
    const bool row0Replaced = project_->sceneEvents()->flagEdits()["0"].toObject()["replace"].toBool();
    const bool nodeReplaced = project_->sceneEvents()->worldNodeReplaced(node);
    if (replaceBuiltIn_) {
        const QSignalBlocker blockRep(replaceBuiltIn_);
        replaceBuiltIn_->setChecked(nodeReplaced);
        replaceBuiltIn_->setEnabled(!row0Replaced);
    }
    const auto rules =
        project_->sceneEvents()->flagEdits()["0"].toObject()[QString::number(node)].toArray();
    rules_->setRowCount(rules.size());
    for (int i = 0; i < rules.size(); ++i) {
        const auto rule = rules[i].toObject();
        auto condition=new QTableWidgetItem(conditions(rule, project_->sceneEvents() ? &*project_->sceneEvents() : nullptr));condition->setData(Qt::UserRole,i);
        rules_->setItem(i, 0, condition);
        auto item = new QTableWidgetItem(eventName(rule["event"].toInt()));
        item->setData(Qt::UserRole, rule["event"]);
        rules_->setItem(i, 1, item);
        rules_->setItem(i,2,new QTableWidgetItem("Added"));
    }
    routeInfo_->clear();routeInfo_->hide();
    bool hasRetailRoutes = false;
    try {
        const auto retail=SceneEvents::retailRow(project_->rom(),0);
        const auto row0Patched=EventScript::applyOperands(retail,0,project_->sceneEvents()->flagEdits()["0"].toObject()["operands"].toObject());
        QVector<StoryRoute> original;QVector<QVector<int>> chaosValues;
        if(!row0Replaced) {
            const auto &cached = cachedRetailNodeRoutes(routes_, row0Patched, node);
            original = cached.routes;
            chaosValues = cached.chaosValues;
        }
        hasRetailRoutes = !original.isEmpty();
        if (!nodeReplaced)
        for(int index=0;index<original.size();++index) {
            const auto &route=original[index];
            QStringList checks;
            for (auto it = route.requirements.cbegin(); it != route.requirements.cend(); ++it)
                checks << project_->sceneEvents()->flagName(it.key(), 0) + (it.value() ? " = ON" : " = OFF");
            if(chaosValues[index].size()!=101) {
                QStringList ranges;const auto &values=chaosValues[index];
                for(int i=0;i<values.size();) {
                    const int first=values[i];int last=first;
                    while(++i<values.size() && values[i]==last+1)last=values[i];
                    ranges<< (first==last?QString::number(first):QString("%1–%2").arg(first).arg(last));
                }
                checks<<"Chaos Frame "+ranges.join(", ");
            }
            const int row=rules_->rowCount();rules_->insertRow(row);
            auto when=new QTableWidgetItem(checks.isEmpty()?"Always":checks.join("; "));when->setData(Qt::UserRole,-1);
            auto event=new QTableWidgetItem(eventName(route.event));event->setData(Qt::UserRole,route.event);
            rules_->setItem(row,0,when);rules_->setItem(row,1,event);rules_->setItem(row,2,new QTableWidgetItem(row0Patched==retail?"Game":"Edited game logic"));
            try {branchEntries_[row]=EntryConditions::read(project_->rom(),*project_->sceneEvents(),*project_->scenePrograms(),route,chaosValues[index].first());}
            catch(const Error &e){branchEntryErrors_[row]=QString::fromUtf8(e.what());}
        }
        if (nodeReplaced && !row0Replaced) {
            routeInfo_->setText(
                "Built-in game rules are replaced by the custom branches above (uncheck 'Replace built-in game rules' to restore fallback).");
            routeInfo_->show();
        }
    } catch (const Error &e) {
        routeInfo_->setText(QString::fromUtf8(e.what()));routeInfo_->show();
    }
    if (copyBuiltIn_) copyBuiltIn_->setEnabled(hasRetailRoutes && !row0Replaced);
    int selectedRow=qBound(0,previous,rules_->rowCount()-1);
    if(!previousKey.isEmpty())for(auto entry=branchEntries_.begin();entry!=branchEntries_.end();++entry)if(entryIdentity(entry.value())==previousKey){selectedRow=entry.key();break;}
    if(rules_->rowCount())rules_->setCurrentCell(selectedRow,0);
    else if(routeInfo_->text().isEmpty()){routeInfo_->setText("No entry branches for this location.");routeInfo_->show();}
    const auto selected=rules_->currentRow()>=0?rules_->item(rules_->currentRow(),0):nullptr;
    const bool custom=selected && selected->data(Qt::UserRole).toInt()>=0;
    if (auto *editBtn = findChild<QPushButton *>("storylineEditBranch")) {
        editBtn->setEnabled(custom);
        editBtn->setText("Edit branch…");
        editBtn->setToolTip(custom ? QString() : "Built-in game conditions can be edited directly below.");
    }
    if (auto *removeBtn = findChild<QPushButton *>("storylineRemoveBranch"))
        removeBtn->setEnabled(custom);
    if (auto *openBtn = findChild<QPushButton *>("storylineOpenEvent"))
        openBtn->setEnabled(selected!=nullptr);
    rules_->resizeRowsToContents();
    showBranchConditions();
    showSimpleEntryView();
}
void CampaignEditor::showSimpleEntryView() {
    if (!simpleScroll_) return;
    if (auto *old = simpleScroll_->takeWidget()) {
        old->setParent(nullptr);
        old->hide();
        old->deleteLater();
    }
    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 4, 0);
    layout->setSpacing(8);
    simpleScroll_->setWidget(content);

    const int node = branchNode_->currentData().toInt();
    if (node < 1 || node > 40 || !project_->sceneEvents()) {
        layout->addWidget(new QLabel("Select a World Map location."));
        layout->addStretch(1);
        return;
    }

    const int row = rules_->currentRow();
    const bool hasRow = row >= 0 && rules_->item(row, 0) != nullptr;
    const int customIdx = hasRow ? rules_->item(row, 0)->data(Qt::UserRole).toInt() : -1;
    const int destEventRow = hasRow && rules_->item(row, 1) ? rules_->item(row, 1)->data(Qt::UserRole).toInt() : -1;

    auto styleFlagBox = [](QComboBox *box) {
        if (box->view()) {
            box->view()->setMinimumWidth(560);
            box->view()->setTextElideMode(Qt::ElideNone);
        }
        box->setToolTip(box->currentText());
        QObject::connect(box, &QComboBox::currentTextChanged, box,
                         [box](const QString &t) { box->setToolTip(t); });
    };

    // 1. Destination Mission
    auto *missionBox = new QGroupBox("Mission");
    missionBox->setObjectName("storylineSimpleMissionBox");
    auto *missionForm = new QFormLayout(missionBox);
    missionForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    if (rules_->rowCount() > 1) {
        auto *branchPick = new QComboBox;
        branchPick->setObjectName("storylineSimpleBranch");
        branchPick->setMinimumContentsLength(12);
        branchPick->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        branchPick->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        for (int r = 0; r < rules_->rowCount(); ++r) {
            const QString ev = rules_->item(r, 1) ? rules_->item(r, 1)->text() : QString();
            const QString when = rules_->item(r, 0) ? rules_->item(r, 0)->text() : QString();
            branchPick->addItem(QString("%1. %2  (%3)").arg(r + 1).arg(ev, when), r);
        }
        branchPick->setCurrentIndex(qMax(0, row));
        connect(branchPick, &QComboBox::activated, this, [this](int idx) {
            if (idx >= 0 && idx < rules_->rowCount())
                rules_->setCurrentCell(idx, 0);
        });
        missionForm->addRow("Phase", branchPick);
    }
    if (hasRow) {
        auto *destRow = new QHBoxLayout;
        auto *destBox = eventPicker();
        destBox->setObjectName("storylineSimpleDestination");
        destBox->setCurrentIndex(destBox->findData(destEventRow));
        if (customIdx >= 0) {
            connect(destBox, &QComboBox::activated, this, [this, node, customIdx, destBox](int at) {
                const int ev = destBox->itemData(at).toInt();
                changeBranch([node, customIdx, ev](SceneEvents &events) {
                    auto arr = events.flagEdits()["0"].toObject()[QString::number(node)].toArray();
                    if (customIdx >= arr.size()) return;
                    auto r = arr[customIdx].toObject();
                    r["event"] = ev;
                    arr[customIdx] = r;
                    events.setWorldRules(node, arr);
                }, "Change branch destination");
            });
        } else if (branchEntries_.contains(row)) {
            const auto entry = branchEntries_[row];
            connect(destBox, &QComboBox::activated, this, [this, entry, destBox](int at) {
                const int ev = destBox->itemData(at).toInt();
                changeBranch([this, entry, ev](SceneEvents &events) {
                    EntryConditions::setEvent(events, *project_->scenePrograms(), entry, ev);
                }, "Change branch destination");
            });
        } else {
            destBox->setEnabled(false);
        }
        destRow->addWidget(destBox, 1);
        auto *openBtn = new QPushButton("Open event");
        openBtn->setObjectName("storylineSimpleOpenEvent");
        connect(openBtn, &QPushButton::clicked, this, [this, destEventRow] {
            if (destEventRow >= 0) selectEvent(destEventRow);
        });
        destRow->addWidget(openBtn);
        missionForm->addRow("Starts", destRow);
    } else {
        auto *noneLbl = new QLabel("No mission assigned to this location.");
        noneLbl->setStyleSheet("color: #6b5b45;");
        missionForm->addRow(noneLbl);
    }
    layout->addWidget(missionBox);

    QVector<WorldLocationImpact> impacts;
    if (project_->scenePrograms()) {
        impacts = EventFlagLinks::worldLocationImpacts(
            project_->rom(), *project_->sceneEvents(), *project_->scenePrograms(), node,
            /*includeSkipped=*/true);
    }

    // 2. Unlocks when (reveal missions + inline retail entry flag/Chaos Frame)
    auto *unlockBox = new QGroupBox("Unlocks when");
    unlockBox->setObjectName("storylineSimpleUnlocksBox");
    auto *unlockLayout = new QVBoxLayout(unlockBox);
    unlockLayout->setSpacing(4);
    int unlockItems = 0;
    for (const auto &imp : impacts) {
        if (!imp.opensLocation && !imp.openSkipped) continue;
        ++unlockItems;
        auto *itemRow = new QHBoxLayout;
        QStringList flagLabels;
        for (int fid : imp.completionFlags)
            flagLabels << QString("Flag %1").arg(fid);
        QString label = eventName(imp.row);
        if (!flagLabels.isEmpty())
            label += QString("  (%1)").arg(flagLabels.join(", "));
        else if (imp.isCustomUnlock && !imp.isRetailOpen)
            label += "  (added unlock)";
        auto *cb = new QCheckBox(label);
        cb->setObjectName(QString("storylineSimpleUnlock_%1").arg(imp.row));
        cb->setChecked(!imp.openSkipped);
        const bool canToggleRetail = imp.isRetailOpen && !imp.openSkipTargets.isEmpty() && !imp.openSharedChain;
        const bool canToggleCustom = imp.isCustomUnlock && !imp.isRetailOpen;
        if (!canToggleRetail && !canToggleCustom) {
            cb->setEnabled(false);
            cb->setToolTip(imp.openSharedChain
                               ? "This retail road update also affects another location. Click Open to edit it directly."
                               : "This unlock is controlled by a custom event rule. Click Open to edit it.");
        } else {
            cb->setToolTip(imp.isRetailOpen
                               ? "Uncheck to skip this retail reveal step in-place (no new function written)."
                               : "Uncheck to remove this added mission unlock.");
            const auto targets = imp.openSkipTargets;
            const int srcRow = imp.row;
            const bool isRetail = imp.isRetailOpen;
            const bool isCustom = imp.isCustomUnlock;
            connect(cb, &QCheckBox::toggled, this, [this, node, srcRow, isRetail, isCustom, targets](bool checked) {
                changeBranch([this, node, srcRow, isRetail, isCustom, targets, checked](SceneEvents &events) {
                    if (isRetail && project_->scenePrograms()) {
                        for (const auto &t : targets)
                            events.setRetailSkip(srcRow, t.first, checked ? QVector<int>{} : t.second,
                                                 *project_->scenePrograms());
                    }
                    if (isCustom && (!isRetail || !checked))
                        events.unlockNodeAfter(srcRow, node, checked);
                }, checked ? "Enable location unlock" : "Skip location unlock");
            });
        }
        itemRow->addWidget(cb, 1);
        auto *openLink = new QLabel(QString("<a href=\"%1:%2\">Open</a>").arg(imp.row).arg(imp.offset));
        openLink->setTextFormat(Qt::RichText);
        connect(openLink, &QLabel::linkActivated, this, [this](const QString &href) {
            const auto p = href.split(':');
            if (!p.isEmpty()) selectEvent(p[0].toInt(), p.size() > 1 ? p[1].toInt() : -1);
        });
        itemRow->addWidget(openLink);
        unlockLayout->addLayout(itemRow);
    }
    if (unlockItems == 0) {
        auto *none = new QLabel("Available from game start (or opened by script).");
        none->setStyleSheet("color: #6b5b45;");
        none->setWordWrap(true);
        unlockLayout->addWidget(none);
    }

    // Inline retail entry condition (edits Row 0 operands directly in-place!)
    if (customIdx < 0 && branchEntries_.contains(row)) {
        const auto &entry = branchEntries_[row];
        if (!entry.flags.isEmpty() || !entry.numbers.isEmpty()) {
            auto *condForm = new QFormLayout;
            condForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
            for (const auto &condition : entry.flags) {
                auto *flagBox = new QComboBox;
                flagBox->setObjectName(QString("simpleBranchFlag_%1").arg(condition.flag));
                flagBox->setEditable(true);
                flagBox->setInsertPolicy(QComboBox::NoInsert);
                flagBox->setMinimumContentsLength(12);
                flagBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
                flagBox->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
                flagBox->setMinimumHeight(24);
                for (int fid = condition.minimum; fid <= condition.maximum; ++fid)
                    flagBox->addItem(project_->sceneEvents()->flagName(fid, 0), fid);
                flagBox->setCurrentIndex(flagBox->findData(condition.flag));
                flagBox->completer()->setFilterMode(Qt::MatchContains);
                flagBox->completer()->setCaseSensitivity(Qt::CaseInsensitive);
                flagBox->lineEdit()->setCursorPosition(0);
                styleFlagBox(flagBox);
                flagBox->setEnabled(condition.unavailable.isEmpty() && !condition.flagOffsets.isEmpty());

                auto *stateBox = new QComboBox;
                stateBox->setObjectName(QString("simpleBranchFlagState_%1").arg(condition.flag));
                stateBox->addItem("OFF", 0);
                stateBox->addItem("ON", 1);
                stateBox->setCurrentIndex(stateBox->findData(condition.value));
                stateBox->setEnabled(condition.stateEditable);

                auto *pairRow = new QHBoxLayout;
                pairRow->addWidget(flagBox, 1);
                pairRow->addWidget(stateBox);
                condForm->addRow("Requires", pairRow);

                connect(flagBox, &QComboBox::activated, this, [this, condition, flagBox](int at) {
                    const int val = flagBox->itemData(at).toInt();
                    changeBranch([this, condition, val](SceneEvents &events) {
                        EntryConditions::setFlag(events, *project_->scenePrograms(), condition, val);
                    }, "Change entry flag");
                });
                connect(stateBox, &QComboBox::activated, this, [this, condition, stateBox](int at) {
                    const int val = stateBox->itemData(at).toInt();
                    changeBranch([this, condition, val](SceneEvents &events) {
                        EntryConditions::setState(events, *project_->scenePrograms(), condition, val);
                    }, "Change entry flag state");
                });
            }
            for (const auto &condition : entry.numbers) {
                auto *relBox = new QComboBox;
                relBox->setObjectName(QString("simpleBranchNumberRelation_%1").arg(condition.comparisonOffset));
                for (auto [id, name] : QMap<int, QString>{{10, "Equals"}, {11, "Does not equal"},
                                                          {12, "Greater than"}, {13, "Less than"},
                                                          {14, "At least"}, {15, "At most"}}.asKeyValueRange())
                    relBox->addItem(name, id);
                relBox->setCurrentIndex(relBox->findData(condition.relation));
                auto *valSpin = new QSpinBox;
                valSpin->setObjectName(QString("simpleBranchNumberValue_%1").arg(condition.valueOffset));
                valSpin->setRange(condition.minimum, condition.maximum);
                valSpin->setValue(condition.value);
                valSpin->setKeyboardTracking(false);
                auto *numRow = new QHBoxLayout;
                numRow->addWidget(relBox, 1);
                numRow->addWidget(valSpin);
                condForm->addRow(condition.name, numRow);
                connect(relBox, &QComboBox::activated, this, [this, condition, relBox](int at) {
                    const int sel = relBox->itemData(at).toInt();
                    changeBranch([this, condition, sel](SceneEvents &events) {
                        EntryConditions::setNumberRelation(events, *project_->scenePrograms(), condition, sel);
                    }, "Change entry comparison");
                });
                connect(valSpin, &QSpinBox::valueChanged, this, [this, condition](int sel) {
                    changeBranch([this, condition, sel](SceneEvents &events) {
                        EntryConditions::setNumberValue(events, *project_->scenePrograms(), condition, sel);
                    }, "Change entry value");
                });
            }
            unlockLayout->addLayout(condForm);
        }
    } else if (customIdx >= 0) {
        auto *customNote = new QLabel(
            "This location uses custom entry branches. <a href=\"adv\">Open Advanced view</a> to edit custom conditions.");
        customNote->setTextFormat(Qt::RichText);
        customNote->setWordWrap(true);
        customNote->setStyleSheet("color: #6b5b45;");
        connect(customNote, &QLabel::linkActivated, this, [this] {
            if (advancedRules_) advancedRules_->setChecked(true);
        });
        unlockLayout->addWidget(customNote);
    }
    layout->addWidget(unlockBox);

    // 3. Closes / Hides when (direct checkboxes toggling retail skip in-place!)
    auto *hideBox = new QGroupBox("Closes / Hides when");
    hideBox->setObjectName("storylineSimpleHidesBox");
    auto *hideLayout = new QVBoxLayout(hideBox);
    hideLayout->setSpacing(4);
    int hideItems = 0;
    for (const auto &imp : impacts) {
        if (!imp.hidesLocation && !imp.clearsMarker && !imp.hideSkipped) continue;
        ++hideItems;
        auto *itemRow = new QHBoxLayout;
        const QString kind = imp.hidesLocation && imp.clearsMarker ? "hides & clears marker"
                             : imp.hidesLocation                   ? "hides location"
                                                                   : "clears marker";
        auto *cb = new QCheckBox(QString("%1  (%2)").arg(eventName(imp.row), kind));
        cb->setObjectName(QString("storylineSimpleHide_%1").arg(imp.row));
        cb->setChecked(!imp.hideSkipped);
        const bool canToggle = imp.isRetailHide && !imp.hideSkipTargets.isEmpty() && !imp.hideSharedChain;
        if (!canToggle) {
            cb->setEnabled(false);
            cb->setToolTip(imp.hideSharedChain
                               ? "This retail road update also affects another location. Click Open to edit it directly."
                               : "Click Open to edit this mission's close/hide steps.");
        } else {
            cb->setToolTip("Uncheck to keep this location open when that mission finishes (edits retail bytecode in-place).");
            const auto targets = imp.hideSkipTargets;
            const int srcRow = imp.row;
            connect(cb, &QCheckBox::toggled, this, [this, srcRow, targets](bool checked) {
                changeBranch([this, srcRow, targets, checked](SceneEvents &events) {
                    if (!project_->scenePrograms()) return;
                    for (const auto &t : targets)
                        events.setRetailSkip(srcRow, t.first, checked ? QVector<int>{} : t.second,
                                             *project_->scenePrograms());
                }, checked ? "Restore location lockout" : "Disable location lockout");
            });
        }
        itemRow->addWidget(cb, 1);
        auto *openLink = new QLabel(QString("<a href=\"%1:%2\">Open</a>").arg(imp.row).arg(imp.offset));
        openLink->setTextFormat(Qt::RichText);
        connect(openLink, &QLabel::linkActivated, this, [this](const QString &href) {
            const auto p = href.split(':');
            if (!p.isEmpty()) selectEvent(p[0].toInt(), p.size() > 1 ? p[1].toInt() : -1);
        });
        itemRow->addWidget(openLink);
        hideLayout->addLayout(itemRow);
    }
    if (hideItems == 0) {
        auto *none = new QLabel("Not hidden or locked out by other missions.");
        none->setStyleSheet("color: #6b5b45;");
        none->setWordWrap(true);
        hideLayout->addWidget(none);
    }
    layout->addWidget(hideBox);

    // 4. Compact On completion summary with clickable location links
    if (destEventRow >= 2 && project_->scenePrograms() && project_->campaignMap()) {
        const auto sum = EventFlagLinks::completionSummary(
            project_->rom(), *project_->sceneEvents(), *project_->scenePrograms(), destEventRow, node);
        const auto &map = *project_->campaignMap();
        QStringList parts;
        QStringList compFlags;
        for (const auto &p : sum.flags)
            if (p.second && ((p.first >= 100 && p.first <= 169) || p.first >= SceneEvents::firstCustomFlag))
                compFlags << QString("Flag %1").arg(p.first);
        if (!compFlags.isEmpty())
            parts << QString("<b>Sets:</b> %1").arg(compFlags.join(", "));
        if (!sum.opensLocations.isEmpty()) {
            QStringList links;
            for (int id : sum.opensLocations)
                links << QString("<a href=\"node:%1\">%2</a>").arg(id).arg(map.displayName(id).toHtmlEscaped());
            parts << QString("<b>Opens:</b> %1").arg(links.join(", "));
        }
        QStringList hideLinks;
        for (int id : sum.hidesLocations)
            hideLinks << QString("<a href=\"node:%1\">%2</a>").arg(id).arg(map.displayName(id).toHtmlEscaped());
        for (int id : sum.clearsOtherMarkers)
            if (!sum.hidesLocations.contains(id))
                hideLinks << QString("<a href=\"node:%1\">%2</a>").arg(id).arg(map.displayName(id).toHtmlEscaped());
        if (!hideLinks.isEmpty())
            parts << QString("<b>Hides:</b> %1").arg(hideLinks.join(", "));
        if (!parts.isEmpty()) {
            auto *compLbl = new QLabel(QString("<b>On completion:</b> %1").arg(parts.join(" · ")));
            compLbl->setObjectName("storylineSimpleCompletion");
            compLbl->setTextFormat(Qt::RichText);
            compLbl->setTextInteractionFlags(Qt::TextBrowserInteraction);
            compLbl->setWordWrap(true);
            compLbl->setStyleSheet("color: #5c4a32;");
            connect(compLbl, &QLabel::linkActivated, this, [this](const QString &href) {
                if (href.startsWith("node:"))
                    selectBranch(href.mid(5).toInt());
            });
            layout->addWidget(compLbl);
        }
    }
    layout->addStretch(1);
}
void CampaignEditor::changeBranch(std::function<void(SceneEvents &)> edit,const QString &label) {
    QTimer::singleShot(0,this,[this,edit=std::move(edit),label]{try{
        auto events = *project_->sceneEvents();
        edit(events);
        StoryEditCommand::commit(project_, undo_, events, label);
    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}});
}
void CampaignEditor::showBranchConditions() {
    if(auto old=branchDetails_->takeWidget()){old->setParent(nullptr);old->hide();old->deleteLater();}
    auto content=new QWidget;auto layout=new QVBoxLayout(content);branchDetails_->setWidget(content);
    const int row=rules_->currentRow(),node=branchNode_->currentData().toInt();
    if(row<0||!rules_->item(row,0)){layout->addWidget(new QLabel("Select a branch to edit its conditions."));layout->addStretch();return;}
    auto heading=new QLabel("Entry conditions");auto bold=heading->font();bold.setBold(true);heading->setFont(bold);layout->addWidget(heading);
    const int custom=rules_->item(row,0)->data(Qt::UserRole).toInt();
    auto styleFlagBox = [](QComboBox *box) {
        if (box->view()) {
            box->view()->setMinimumWidth(560);
            box->view()->setTextElideMode(Qt::ElideNone);
        }
        box->setToolTip(box->currentText());
        QObject::connect(box, &QComboBox::currentTextChanged, box,
                         [box](const QString &t) { box->setToolTip(t); });
    };
    auto makeFlag=[&](int id,int minimum,int maximum){auto box=new QComboBox;box->setObjectName(QString("branchFlag_%1").arg(id));box->setEditable(true);box->setInsertPolicy(QComboBox::NoInsert);box->setMinimumContentsLength(12);box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);box->setMinimumHeight(24);
        for(int flag=minimum;flag<=maximum;++flag)box->addItem(project_->sceneEvents()->flagName(flag,0),flag);box->setCurrentIndex(box->findData(id));box->completer()->setFilterMode(Qt::MatchContains);box->completer()->setCaseSensitivity(Qt::CaseInsensitive);box->lineEdit()->setCursorPosition(0);styleFlagBox(box);return box;};
    auto makeState=[&](int flag,int value){auto box=new QComboBox;box->setObjectName(QString("branchFlagState_%1").arg(flag));box->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);box->setMinimumHeight(24);box->addItem("OFF",0);box->addItem("ON",1);box->setCurrentIndex(box->findData(value));return box;};
    auto makeCheck=[&](int number){auto group=new QGroupBox(QString("IF %1").arg(number));auto form=new QFormLayout(group);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);layout->addWidget(group);return form;};
    auto links=[&](QFormLayout *form,int flag){
        if (project_->scenePrograms()) {
            const auto writers = EventFlagLinks::writers(
                project_->rom(), *project_->sceneEvents(), *project_->scenePrograms(), 0, flag, false);
            QStringList setBy;
            for (const auto &w : writers) {
                if (w.state != 1 && w.state >= 0) continue;
                const QString label = w.isCutscene ? w.title : eventName(w.row);
                if (!setBy.contains(label)) setBy << label;
            }
            if (!setBy.isEmpty()) {
                QString summary = setBy.size() <= 2
                                      ? setBy.join(", ")
                                      : QString("%1, %2 (+%3 more)").arg(setBy[0], setBy[1]).arg(setBy.size() - 2);
                auto *hint = new QLabel(QString("Set ON by: %1").arg(summary));
                hint->setObjectName(QString("flagProducerHint_%1").arg(flag));
                hint->setWordWrap(true);
                hint->setStyleSheet("QLabel { color:#6b553b; font-size:11px; }");
                form->addRow(hint);
            }
        }
        form->addRow(eventFlagLinks(project_,0,flag,[this](int r,int at){selectEvent(r,at);}));
    };
    int destEventRow = -1;
    if(custom>=0) {
        const auto all=project_->sceneEvents()->flagEdits()["0"].toObject()[QString::number(node)].toArray();
        if(custom>=all.size())return;const auto rule=all[custom].toObject();const auto conditions=rule["conditions"].toArray();
        destEventRow = rule["event"].toInt(-1);
        for(int i=0;i<conditions.size();++i){const auto c=conditions[i].toObject();const int flag=c["flag"].toInt();auto form=makeCheck(i+1);
            auto flagBox=new QComboBox;flagBox->setObjectName(QString("branchFlag_%1").arg(flag));flagBox->setEditable(true);flagBox->setInsertPolicy(QComboBox::NoInsert);flagBox->setMinimumContentsLength(12);flagBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);flagBox->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);flagBox->setMinimumHeight(24);
            for(auto [fid,label]:project_->sceneEvents()->flagChoices(0).asKeyValueRange())flagBox->addItem(label,fid);
            if(flagBox->findData(flag)<0)flagBox->addItem(project_->sceneEvents()->flagName(flag,0),flag);
            flagBox->setCurrentIndex(flagBox->findData(flag));flagBox->completer()->setFilterMode(Qt::MatchContains);flagBox->completer()->setCaseSensitivity(Qt::CaseInsensitive);flagBox->lineEdit()->setCursorPosition(0);styleFlagBox(flagBox);
            auto state=makeState(flag,c["value"].toBool());form->addRow("Flag",flagBox);form->addRow("State",state);links(form,flag);
            auto update=[=,this](const QString &key,QJsonValue value){changeBranch([=](SceneEvents &events){auto rules=events.flagEdits()["0"].toObject()[QString::number(node)].toArray();auto r=rules[custom].toObject();auto tests=r["conditions"].toArray();auto test=tests[i].toObject();test[key]=value;tests[i]=test;r["conditions"]=tests;rules[custom]=r;events.setWorldRules(node,rules);},"Edit entry condition");};
            connect(flagBox,&QComboBox::activated,this,[=](int at){update("flag",flagBox->itemData(at).toInt());});connect(state,&QComboBox::activated,this,[=](int at){update("value",state->itemData(at).toInt()!=0);});
        }
        const int cMin = rule.value("chaosMin").toInt(0);
        const int cMax = rule.value("chaosMax").toInt(100);
        const bool hasChaos = cMin > 0 || cMax < 100;
        auto *chaosBox = new QGroupBox("Chaos Frame condition");
        auto *chaosLayout = new QHBoxLayout(chaosBox);
        auto *chaosToggle = new QCheckBox("Limit range:");
        chaosToggle->setObjectName("branchChaosEnabled");
        chaosToggle->setChecked(hasChaos);
        auto *minSpin = new QSpinBox;
        minSpin->setObjectName("branchChaosMin");
        minSpin->setRange(0, 100);
        minSpin->setValue(cMin);
        minSpin->setEnabled(hasChaos);
        minSpin->setKeyboardTracking(false);
        auto *maxSpin = new QSpinBox;
        maxSpin->setObjectName("branchChaosMax");
        maxSpin->setRange(0, 100);
        maxSpin->setValue(cMax);
        maxSpin->setEnabled(hasChaos);
        maxSpin->setKeyboardTracking(false);
        chaosLayout->addWidget(chaosToggle);
        chaosLayout->addWidget(new QLabel("Min"));
        chaosLayout->addWidget(minSpin);
        chaosLayout->addWidget(new QLabel("Max"));
        chaosLayout->addWidget(maxSpin);
        chaosLayout->addStretch(1);
        layout->addWidget(chaosBox);
        auto applyChaos = [=, this](bool enabled, int lo, int hi) {
            if (lo > hi) hi = lo;
            changeBranch([=](SceneEvents &events) {
                auto rules = events.flagEdits()["0"].toObject()[QString::number(node)].toArray();
                auto r = rules[custom].toObject();
                if (enabled && (lo > 0 || hi < 100)) {
                    r["chaosMin"] = lo;
                    r["chaosMax"] = hi;
                } else {
                    r.remove("chaosMin");
                    r.remove("chaosMax");
                }
                rules[custom] = r;
                events.setWorldRules(node, rules);
            }, "Edit Chaos Frame entry condition");
        };
        connect(chaosToggle, &QCheckBox::toggled, this, [=](bool on) {
            minSpin->setEnabled(on);
            maxSpin->setEnabled(on);
            if (!on) applyChaos(false, 0, 100);
            else if (minSpin->value() == 0 && maxSpin->value() == 100) {
                maxSpin->setValue(50);
                applyChaos(true, 0, 50);
            } else {
                applyChaos(true, minSpin->value(), maxSpin->value());
            }
        });
        connect(minSpin, &QSpinBox::valueChanged, this, [=](int v) {
            if (chaosToggle->isChecked()) applyChaos(true, v, qMax(v, maxSpin->value()));
        });
        connect(maxSpin, &QSpinBox::valueChanged, this, [=](int v) {
            if (chaosToggle->isChecked()) applyChaos(true, qMin(minSpin->value(), v), v);
        });
        if(conditions.isEmpty() && !hasChaos)layout->addWidget(new QLabel("Always"));
        auto destination=eventPicker();destination->setObjectName("branchDestination");destination->setCurrentIndex(destination->findData(rule["event"].toInt()));layout->addWidget(new QLabel("THEN enter"));layout->addWidget(destination);
        connect(destination,&QComboBox::activated,this,[=,this](int at){const int event=destination->itemData(at).toInt();changeBranch([=](SceneEvents &events){auto rules=events.flagEdits()["0"].toObject()[QString::number(node)].toArray();auto r=rules[custom].toObject();r["event"]=event;rules[custom]=r;events.setWorldRules(node,rules);},"Change branch destination");});
        auto edit=new QPushButton("Add or remove conditions…");layout->addWidget(edit);connect(edit,&QPushButton::clicked,this,[this,row]{editRule(row);});
    }else if(branchEntries_.contains(row)) {
        const auto entry=branchEntries_[row];int number=0;
        destEventRow = entry.event;
        for(const auto &condition:entry.flags){auto form=makeCheck(++number);auto flag=makeFlag(condition.flag,condition.minimum,condition.maximum);auto state=makeState(condition.flag,condition.value);form->addRow("Flag",flag);form->addRow("State",state);links(form,condition.flag);
            flag->setEnabled(condition.unavailable.isEmpty()&&!condition.flagOffsets.isEmpty());state->setEnabled(condition.stateEditable);
            if(!condition.unavailable.isEmpty()){auto info=new QLabel(condition.unavailable);info->setWordWrap(true);form->addRow(info);}
            bool shared=false;for(auto other=branchEntries_.begin();other!=branchEntries_.end();++other)if(other.key()!=row)for(const auto &check:other->flags)for(int at:condition.comparisonOffsets)shared|=check.comparisonOffsets.contains(at);
            if(shared){auto info=new QLabel("Shared check: edits also update the other branches using it.");info->setWordWrap(true);form->addRow(info);}
            connect(flag,&QComboBox::activated,this,[=,this](int at){const int value=flag->itemData(at).toInt();changeBranch([=,this](SceneEvents &events){EntryConditions::setFlag(events,*project_->scenePrograms(),condition,value);},"Change entry flag");});
            connect(state,&QComboBox::activated,this,[=,this](int at){const int value=state->itemData(at).toInt();changeBranch([=,this](SceneEvents &events){EntryConditions::setState(events,*project_->scenePrograms(),condition,value);},"Change entry flag state");});
        }
        for(const auto &condition:entry.numbers){auto form=makeCheck(++number);auto relation=new QComboBox;relation->setObjectName(QString("branchNumberRelation_%1").arg(condition.comparisonOffset));
            for(auto [id,name]:QMap<int,QString>{{10,"Equals"},{11,"Does not equal"},{12,"Greater than"},{13,"Less than"},{14,"At least"},{15,"At most"}}.asKeyValueRange())relation->addItem(name,id);relation->setCurrentIndex(relation->findData(condition.relation));
            auto value=new QSpinBox;value->setObjectName(QString("branchNumberValue_%1").arg(condition.valueOffset));value->setRange(condition.minimum,condition.maximum);value->setValue(condition.value);value->setKeyboardTracking(false);form->addRow(condition.name,relation);form->addRow("Value",value);
            connect(relation,&QComboBox::activated,this,[=,this](int at){const int selected=relation->itemData(at).toInt();changeBranch([=,this](SceneEvents &events){EntryConditions::setNumberRelation(events,*project_->scenePrograms(),condition,selected);},"Change entry comparison");});
            connect(value,&QSpinBox::valueChanged,this,[=,this](int selected){changeBranch([=,this](SceneEvents &events){EntryConditions::setNumberValue(events,*project_->scenePrograms(),condition,selected);},"Change entry value");});
        }
        if(!number)layout->addWidget(new QLabel("Always"));
        auto destination=eventPicker();destination->setObjectName("branchDestination");destination->setCurrentIndex(destination->findData(entry.event));layout->addWidget(new QLabel("THEN enter"));layout->addWidget(destination);
        connect(destination,&QComboBox::activated,this,[=,this](int at){const int value=destination->itemData(at).toInt();changeBranch([=,this](SceneEvents &events){EntryConditions::setEvent(events,*project_->scenePrograms(),entry,value);},"Change branch destination");});
    }else{auto error=new QLabel(branchEntryErrors_.value(row,"This entry has no editable conditions."));error->setWordWrap(true);layout->addWidget(error);}
    if (destEventRow >= 2 && project_->scenePrograms() && project_->campaignMap()) {
        const auto sum = EventFlagLinks::completionSummary(
            project_->rom(), *project_->sceneEvents(), *project_->scenePrograms(), destEventRow, node);
        if (!sum.flags.isEmpty() || !sum.opensLocations.isEmpty() ||
            !sum.hidesLocations.isEmpty() || !sum.clearsOtherMarkers.isEmpty()) {
            auto *outBox = new QGroupBox("On completion of this destination");
            outBox->setObjectName("storylineBranchOutcome");
            auto *outForm = new QFormLayout(outBox);
            outForm->setContentsMargins(6, 4, 6, 4);
            outForm->setVerticalSpacing(3);
            const auto &map = *project_->campaignMap();
            if (!sum.flags.isEmpty()) {
                QStringList fl;
                for (const auto &p : sum.flags)
                    fl << QString("%1 = %2").arg(project_->sceneEvents()->flagName(p.first, destEventRow),
                                                 p.second ? "ON" : "OFF");
                auto *lbl = new QLabel(fl.join("\n"));
                lbl->setWordWrap(true);
                outForm->addRow("Sets flags", lbl);
            }
            if (!sum.opensLocations.isEmpty()) {
                QStringList names;
                for (int id : sum.opensLocations) names << map.displayName(id);
                auto *lbl = new QLabel(names.join(", "));
                lbl->setWordWrap(true);
                outForm->addRow("Opens", lbl);
            }
            if (!sum.hidesLocations.isEmpty() || !sum.clearsOtherMarkers.isEmpty()) {
                QStringList hides;
                for (int id : sum.hidesLocations) hides << map.displayName(id) + " (hides)";
                for (int id : sum.clearsOtherMarkers)
                    if (!sum.hidesLocations.contains(id))
                        hides << map.displayName(id) + " (clears marker)";
                auto *lbl = new QLabel(hides.join(", "));
                lbl->setWordWrap(true);
                outForm->addRow("Hides / locks out", lbl);
            }
            // Warn if sibling branches on this location set different completion flags.
            QSet<int> distinctDestRows;
            for (int r = 0; r < rules_->rowCount(); ++r)
                if (auto *it = rules_->item(r, 1)) distinctDestRows.insert(it->data(Qt::UserRole).toInt());
            if (distinctDestRows.size() > 1) {
                QSet<int> allCompletionFlags;
                for (int dRow : distinctDestRows) {
                    const auto other = EventFlagLinks::completionSummary(
                        project_->rom(), *project_->sceneEvents(), *project_->scenePrograms(), dRow, node);
                    for (const auto &p : other.flags)
                        if (p.second && p.first >= 100 && p.first <= 169) allCompletionFlags.insert(p.first);
                }
                if (allCompletionFlags.size() > 1) {
                    QStringList fIds;
                    auto sorted = allCompletionFlags.values();
                    std::sort(sorted.begin(), sorted.end());
                    for (int fid : sorted) fIds << QString("Flag %1").arg(fid);
                    auto *note = new QLabel(
                        QString("Note: Different branches on this location set separate completion flags (%1).")
                            .arg(fIds.join(" vs ")));
                    note->setWordWrap(true);
                    note->setStyleSheet("QLabel { color:#6b553b; font-size:11px; }");
                    outForm->addRow(note);
                }
            }
            layout->addWidget(outBox);
        }
    }
    auto full=new QPushButton("Show full entry logic");layout->addWidget(full);connect(full,&QPushButton::clicked,this,[this,node]{events_->selectLocation(node);events_->setRawInstructions(false);selectEvent(0,u16(SceneEvents::retailRow(project_->rom(),0),node*2));});
    layout->addStretch();
}
void CampaignEditor::commit(Project after, const QString &label) {
    if (after.manifest() != project_->manifest())
        undo_->push(new CampaignCommand(project_, std::move(after), label));
    notice_->setText(label + " · Applied");
}
void CampaignEditor::commitMap(const CampaignMap &map,const QString &label) {
    if(map.json()!=project_->campaignMap()->json())undo_->push(new MapCommand(project_,map,label));
    notice_->setText(label + " · Applied");
}
void CampaignEditor::editRule(int row) {
    const int node = branchNode_->currentData().toInt();
    if (row >= 0 && row < rules_->rowCount()) {
        row = rules_->item(row, 0)->data(Qt::UserRole).toInt();
        if (row < 0) {
            showBranchConditions();
            branchDetails_->setFocus();
            return;
        }
    }
    if (auto rules = editArrivalRules(this, *project_->sceneEvents(), node, row, eventPicker(),
                                      suggestedFlagsForNode(node))) {
        try {
            auto events = *project_->sceneEvents();
            events.setWorldRules(node, *rules);
            StoryEditCommand::commit(project_, undo_, events, "Edit world entry branch");
        } catch (const Error &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    }
}
void CampaignEditor::copyBuiltInRules() {
    const int node = branchNode_->currentData().toInt();
    if (node < 1 || node > 40 || !project_->sceneEvents()) return;
    try {
        const auto retail = SceneEvents::retailRow(project_->rom(), 0);
        const auto row0Patched = EventScript::applyOperands(
            retail, 0, project_->sceneEvents()->flagEdits()["0"].toObject()["operands"].toObject());
        const auto &cached = cachedRetailNodeRoutes(routes_, row0Patched, node);
        const auto &original = cached.routes;
        const auto &chaosValues = cached.chaosValues;
        if (original.isEmpty()) {
            notice_->setText("No built-in game entry rules exist for this location.");
            return;
        }
        auto events = *project_->sceneEvents();
        auto merged = events.flagEdits()["0"].toObject()[QString::number(node)].toArray();
        QVector<int> order;
        order.reserve(original.size());
        for (int index = 0; index < original.size(); ++index) order << index;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            return original[a].requirements.size() < original[b].requirements.size();
        });
        for (int index : order) {
            const auto &route = original[index];
            QJsonArray conds;
            for (auto it = route.requirements.cbegin(); it != route.requirements.cend(); ++it)
                conds.append(QJsonObject{{"flag", it.key()}, {"value", it.value() != 0}});
            const auto &values = chaosValues[index];
            if (values.size() == 101) {
                merged.append(QJsonObject{{"event", route.event},
                                          {"clearFrom", route.clearFrom},
                                          {"clearTo", route.clearTo},
                                          {"conditions", conds}});
            } else {
                for (int i = 0; i < values.size();) {
                    const int first = values[i];
                    int last = first;
                    while (++i < values.size() && values[i] == last + 1) last = values[i];
                    merged.append(QJsonObject{{"event", route.event},
                                              {"clearFrom", route.clearFrom},
                                              {"clearTo", route.clearTo},
                                              {"conditions", conds},
                                              {"chaosMin", first},
                                              {"chaosMax", last}});
                }
            }
        }
        events.setWorldRules(node, merged);
        events.setWorldNodeReplace(node, true);
        StoryEditCommand::commit(project_, undo_, events, "Copy built-in entry rules to custom");
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}
QVector<int> CampaignEditor::suggestedFlagsForNode(int node) const {
    QVector<int> out;
    auto addFlag = [&](int fid) {
        if (fid >= 0 && !out.contains(fid)) out << fid;
    };
    if (!project_->sceneEvents() || !project_->campaignMap()) return out;
    // Collect flags checked on this node and its connected neighbors, plus flags set by their destination rows.
    QVector<int> nodes{node};
    const auto &map = *project_->campaignMap();
    for (int r = 1; r <= map.totalRoads(); ++r) {
        const auto ends = map.road(r);
        if (ends.first == node && !nodes.contains(ends.second)) nodes << ends.second;
        else if (ends.second == node && !nodes.contains(ends.first)) nodes << ends.first;
    }
    auto curRoutes = routes_;
    curRoutes.scripts[0] = project_->sceneEvents()->program(0);
    QSet<int> relatedRows;
    for (int n : nodes) {
        try {
            for (const auto &rt : curRoutes.routes(n, 50)) {
                for (auto it = rt.requirements.cbegin(); it != rt.requirements.cend(); ++it)
                    addFlag(it.key());
                relatedRows.insert(rt.event);
            }
        } catch (const Error &) {
        }
        for (const auto &rv : project_->sceneEvents()->flagEdits()["0"].toObject()[QString::number(n)].toArray()) {
            const auto ro = rv.toObject();
            relatedRows.insert(ro["event"].toInt());
            for (const auto &cv : ro["conditions"].toArray())
                addFlag(cv.toObject()["flag"].toInt(-1));
        }
    }
    if (project_->scenePrograms()) {
        for (int row : relatedRows) {
            const auto sum = EventFlagLinks::completionSummary(
                project_->rom(), *project_->sceneEvents(), *project_->scenePrograms(), row, node);
            for (const auto &p : sum.flags) addFlag(p.first);
        }
    }
    return out;
}
void CampaignEditor::createNode() {
    if(canvas_->placingLocation()){canvas_->cancelPlacement();return;}
    const auto available=project_->campaignMap()->availableNodes(!NewCampaign::settings(*project_->sceneEvents()).isEmpty());
    if(!available.isEmpty())canvas_->beginPlacement(available.first());
}
void CampaignEditor::createMission(int location) {
    if(location<1){if(!nodes_->currentItem())return;location=nodes_->currentItem()->data(Qt::UserRole).toInt();}
    try {
        const auto slotsAvailable=project_->availableScenarioBattlefields();
        if(slotsAvailable.isEmpty())throw Error("No independent battlefield slots are available in this ROM.");
        int eventSlots=0;
        for(int row=SceneEvents::firstCustomRow;row<SceneEvents::rowCapacity;++row)
            eventSlots+=!project_->sceneEvents()->flagEdits().contains(QString::number(row));
        if(!eventSlots)throw Error("All 64 additional mission slots are in use.");
        QDialog dialog(this);dialog.setWindowTitle("Create scenario");dialog.setMinimumWidth(540);
        auto form=new QFormLayout(&dialog);
        form->addRow(new QLabel(QString("%1 of 64 new scenario slots available").arg(qMin(eventSlots,int(slotsAvailable.size())))));
        auto name=new QLineEdit(project_->campaignMap()->name(location));name->setMaxLength(80);
        name->setObjectName("newMissionName");form->addRow("Scenario name",name);
        auto mode=new QComboBox;mode->setObjectName("newMissionBattlefield");
        mode->addItem("Copy map and squads","exact");mode->addItem("Copy map without squads","mapOnly");mode->addItem("Blank map to paint","blank");
        const auto campaignSettings=NewCampaign::settings(*project_->sceneEvents());
        if(!campaignSettings.isEmpty())mode->setCurrentIndex(campaignSettings["keepScenarioMaps"].toBool(true)?1:2);
        form->addRow("Battlefield",mode);
        auto source=new QComboBox;source->setObjectName("newMissionSource");
        for(const auto &s:project_->scenarios()->entries()){
            if(s.key!=63&&BattlefieldClone::supportsSource(project_->rom(),s.key))source->addItem(s.name,s.key);
        }
        form->addRow("Copy from",source);
        connect(mode,&QComboBox::currentIndexChanged,&dialog,[&]{form->setRowVisible(source,mode->currentData()!="blank");});
        const bool newCampaign=!NewCampaign::settings(*project_->sceneEvents()).isEmpty();
        auto from=new QComboBox;from->setObjectName("newMissionAvailability");form->addRow("Availability",from);
        if(newCampaign)from->addItem("Available from campaign start",0);
        auto unlock=new QComboBox;unlock->setObjectName("newMissionPrerequisite");form->addRow("Available after",unlock);
        EventContexts contexts(project_->rom(),*project_->sceneEvents());
        int neighbor=-1;
        for(int r=1;r<=project_->campaignMap()->totalRoads();++r){
            const auto pair=project_->campaignMap()->road(r);
            if(pair.first==location||pair.second==location){neighbor=pair.first==location?pair.second:pair.first;break;}
        }
        for(int id=1;id<=40;++id)if(project_->campaignMap()->position(id).x()&&
            !contexts.location(id).phases[1].isEmpty())from->addItem(project_->campaignMap()->displayName(id),id);
        const int preferred=from->findData(!contexts.location(location).phases[1].isEmpty()?location:neighbor>0?neighbor:6);if(preferred>=0&&!newCampaign)from->setCurrentIndex(preferred);
        auto fillUnlock=[&]{
            unlock->clear();if(from->currentIndex()<0)return;
            const bool immediate=from->currentData().toInt()==0;form->setRowVisible(unlock,!immediate);
            if(immediate){unlock->addItem("No previous mission",-1);return;}
            const auto origin=contexts.location(from->currentData().toInt());
            for(const auto &p:origin.phases[1]){
                if(!contexts.scenarioKeys(p.row).isEmpty()&&EventAuthoring::supported(p.row))unlock->addItem(p.name,p.row);
            }
        };
        connect(from,&QComboBox::currentIndexChanged,&dialog,fillUnlock);fillUnlock();
        auto eventSource=new QComboBox;eventSource->setObjectName("newMissionEventSource");
        eventSource->addItem("Standard templates","templates");
        eventSource->addItem("Copy event logic from existing scenario","copy");
        form->addRow("Event logic",eventSource);

        auto copyEventsRow=new QComboBox;copyEventsRow->setObjectName("newMissionEventCopySource");
        for(int r=4;r<SceneEvents::rowCapacity;++r){
            if(!EventAuthoring::supported(r)||EventAuthoring::isWorldMapRow(r)||EventAuthoring::isCampaignGlobalRow(r))continue;
            if(EventAuthoring::newMissionSlot(r)&&project_->sceneEvents()->missionName(r).isEmpty())continue;
            copyEventsRow->addItem(QString("Row %1 · %2").arg(r).arg(eventName(r)),r);
        }
        form->addRow("Copy events from",copyEventsRow);
        auto copyLanesWidget=new QWidget;
        auto copyLanesLayout=new QGridLayout(copyLanesWidget);
        copyLanesLayout->setContentsMargins(0,0,0,0);
        const QStringList copyLaneLabels{"0. Entry","1. Liberation","2. Visits","3. Encounters","4. Defeats","5. Victory"};
        QVector<QCheckBox *> copyLaneChecks;
        for(int g=0;g<6;++g){
            auto *cb=new QCheckBox(copyLaneLabels[g],copyLanesWidget);
            cb->setChecked(true);
            copyLanesLayout->addWidget(cb,g/3,g%3);
            copyLaneChecks<<cb;
        }
        form->addRow("Lanes to copy",copyLanesWidget);

        auto opening=new QComboBox;opening->addItems({"Start battle","Play cutscene, then start battle"});form->addRow("Opening template",opening);
        auto victoryTpl=new QComboBox;victoryTpl->setObjectName("newMissionVictoryTemplate");
        victoryTpl->addItem("Standard mission completion (Blue Flag)","victory-standard");
        victoryTpl->addItem("Play cutscene, then complete mission","victory-cutscene");
        victoryTpl->addItem("Multi-stage follow-up on same location","victory-followup");
        victoryTpl->addItem("Chaos Frame branching victory","victory-chaos-branch");
        form->addRow("Victory template",victoryTpl);
        auto scenePicker=[&](bool optional){
            auto box=new QComboBox;box->setEditable(true);box->setInsertPolicy(QComboBox::NoInsert);
            box->setMinimumContentsLength(25);box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            if(optional)box->addItem("None",-1);
            for(const auto &id:project_->scenePrograms()->scenes())for(int selector:project_->scenePrograms()->resource(id).selectors)
                box->addItem(project_->scenePrograms()->displayName(id)+QString(" [%1]").arg(selector),selector);
            box->completer()->setFilterMode(Qt::MatchContains);box->completer()->setCaseSensitivity(Qt::CaseInsensitive);return box;
        };
        auto intro=scenePicker(false),outro=scenePicker(true),altOutro=scenePicker(false);
        form->addRow("Opening cutscene",intro);
        form->addRow("Victory cutscene",outro);
        form->addRow("Low-Chaos victory cutscene",altOutro);
        auto syncEventUi=[&]{
            const bool copyMode=eventSource->currentData()=="copy";
            const QString vt=victoryTpl->currentData().toString();
            form->setRowVisible(copyEventsRow,copyMode);
            form->setRowVisible(copyLanesWidget,copyMode);
            form->setRowVisible(opening,!copyMode);
            form->setRowVisible(victoryTpl,!copyMode);
            form->setRowVisible(intro,!copyMode&&opening->currentIndex()==1);
            form->setRowVisible(outro,!copyMode&&vt!="victory-standard");
            form->setRowVisible(altOutro,!copyMode&&vt=="victory-chaos-branch");
        };
        connect(eventSource,&QComboBox::currentIndexChanged,&dialog,syncEventUi);
        connect(opening,&QComboBox::currentIndexChanged,&dialog,syncEventUi);
        connect(victoryTpl,&QComboBox::currentIndexChanged,&dialog,syncEventUi);
        syncEventUi();
        auto error=new QLabel;error->setWordWrap(true);form->addRow(error);
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);form->addRow(buttons);
        buttons->button(QDialogButtonBox::Ok)->setText("Create scenario");
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        int row=-1;
        connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
            try{
                if(unlock->currentIndex()<0)throw Error("Choose a mission to complete first.");
                if(name->text().trimmed().isEmpty())throw Error("Enter a scenario name.");
                auto next=*project_;const int key=slotsAvailable.first();
                int sourceKey=mode->currentData()=="blank"?1:source->currentData().toInt();
                next.createScenarioBattlefield(key,sourceKey,mode->currentData().toString(),name->text().trimmed());
                auto map=*next.campaignMap();const bool immediate=from->currentData().toInt()==0;
                const int origin=immediate?NewCampaign::settings(*next.sceneEvents())["location"].toInt():from->currentData().toInt();
                bool linked=false;for(int r=1;r<=map.totalRoads();++r){auto [a,b]=map.road(r);linked|=(a==origin&&b==location)||(b==origin&&a==location);}
                if(!linked&&origin!=location){map.addRoad(origin,location);next.setCampaignMap(map.json());}
                auto events=*next.sceneEvents();
                const int predecessor=unlock->currentData().toInt();
                auto priorTrees=events.flagEdits()[QString::number(predecessor)].toObject()["trees"].toArray();
                int ready=-1;
                if(!immediate){
                for(int i=0;i<priorTrees.size();++i){auto tree=priorTrees[i].toObject();
                    if(tree["id"]!="mission-victory")continue;
                    auto nodes=tree["nodes"].toArray();
                    for(int n=0;n<nodes.size();++n){auto action=nodes[n].toObject();
                        if(action["type"]=="flag"&&action["value"].toInt()==1&&ready<0)ready=action["flag"].toInt();
                        if(action["type"]=="completeMission"&&action["location"].toInt()==location){action["nextMission"]=true;nodes[n]=action;}
                    }
                    tree["nodes"]=nodes;priorTrees[i]=tree;
                }
                if(ready<0){
                    for(const auto &value:priorTrees){const auto tree=value.toObject();
                        if(!tree["id"].toString().startsWith("unlock-mission-"))continue;
                        const auto nodes=tree["nodes"].toArray();
                        if(nodes.size()==1&&nodes.first().toObject()["type"]=="flag"&&nodes.first().toObject()["value"].toInt()==1){ready=nodes.first().toObject()["flag"].toInt();break;}
                    }
                }
                if(ready<0){
                    ready=events.createFlag(eventName(predecessor)+" completed");
                    priorTrees.prepend(QJsonObject{{"id",QString("unlock-mission-%1").arg(ready)},
                        {"name","Record mission completion"},{"group",5},
                        {"nodes",QJsonArray{QJsonObject{{"type","flag"},{"flag",ready},{"value",1}}}}});
                }
                events.setTrees(predecessor,priorTrees,*next.scenePrograms());
                }
                const bool copyEventMode=eventSource->currentData()=="copy";
                const QString vt=victoryTpl->currentData().toString();
                const int openScene=(!copyEventMode&&opening->currentIndex()==1)?intro->currentData().toInt():-1;
                const int victScene=(!copyEventMode&&vt!="victory-standard")?outro->currentData().toInt():-1;
                row=events.createMission(location,key,name->text(),openScene,victScene,*next.scenePrograms(),ready);
                auto createdTrees=events.flagEdits()[QString::number(row)].toObject()["trees"].toArray();
                const int newCompFlag=findCompletionFlagInTrees(createdTrees);
                if(!copyEventMode&&(vt=="victory-followup"||vt=="victory-chaos-branch")){
                    EventTemplateParams p;
                    p.battlefield=key;
                    p.location=location;
                    p.completionFlag=newCompFlag>=0?newCompFlag:200;
                    p.sceneId=victScene>=0?victScene:1078;
                    p.altSceneId=altOutro->currentData().isValid()?altOutro->currentData().toInt():1078;
                    QJsonObject replacement=instantiateEventTemplate(vt,p);
                    replacement["id"]="mission-victory";
                    for(int i=0;i<createdTrees.size();++i)
                        if(createdTrees[i].toObject()["id"]=="mission-victory")createdTrees[i]=replacement;
                    events.setTrees(row,createdTrees,*next.scenePrograms());
                } else if(copyEventMode&&copyEventsRow->currentIndex()>=0){
                    const int srcEventRow=copyEventsRow->currentData().toInt();
                    const auto srcProg=events.program(srcEventRow);
                    const auto srcTrees=events.flagEdits()[QString::number(srcEventRow)].toObject()["trees"].toArray();
                    QMap<QString,QJsonObject> srcTreeById;
                    for(const auto &v:srcTrees)srcTreeById[v.toObject()["id"].toString()]=v.toObject();
                    const int srcCompFlag=findCompletionFlagInTrees(srcTrees);
                    QJsonArray merged;
                    QSet<QString> usedIds;
                    bool hasOpening=false,hasVictory=false;
                    const auto srcEvents=EventFlow::read(next.rom(),events,*next.scenePrograms(),srcEventRow,
                        next.runtimeRom().isVanillaRetail(),false,&*next.campaignMap(),&*next.dialogues());
                    for(const auto &e:srcEvents){
                        if(e.group<0||e.group>5||e.disabled||!copyLaneChecks[e.group]->isChecked())continue;
                        QJsonObject tree;
                        if(!e.authoredId.isEmpty()&&srcTreeById.contains(e.authoredId))
                            tree=srcTreeById.value(e.authoredId);
                        else if(e.authoredId.isEmpty()){
                            const auto lifted=EventLifter::lift(srcProg,srcEventRow,e.group,e.entry,e.title);
                            if(!lifted.ok)continue;
                            tree=lifted.tree;
                        } else continue;
                        QJsonObject remapped=remapCopiedRule(tree,key,location,newCompFlag,srcCompFlag,usedIds,true);
                        usedIds.insert(remapped["id"].toString());
                        if(e.group==0)hasOpening=true;
                        if(e.group==5)hasVictory=true;
                        merged.append(remapped);
                    }
                    for(const auto &v:createdTrees){
                        const auto t=v.toObject();
                        if((t["id"]=="mission-opening"&&!hasOpening)||(t["id"]=="mission-victory"&&!hasVictory)){
                            QJsonObject keep=t;
                            keep["id"]=uniqueEventRuleId(keep["id"].toString(),usedIds);
                            usedIds.insert(keep["id"].toString());
                            merged.append(keep);
                        }
                    }
                    events.setTrees(row,merged,*next.scenePrograms());
                }
                if(!immediate)events.unlockNodeAfter(predecessor,location,true);
                next.setSceneEvents(events.json());
                if(immediate){auto config=NewCampaign::settings(events);auto visible=config["locations"].toArray();if(!visible.contains(location))visible.append(location);config["locations"]=visible;NewCampaign::configure(next,config);}
                commit(std::move(next),"Create scenario");dialog.accept();
            }catch(const std::exception &e){error->setText(QString::fromUtf8(e.what()));}
        });
        if(dialog.exec()==QDialog::Accepted){refresh();events_->selectLocation(location);selectEvent(row);}
    }catch(const std::exception &e){notice_->setText(QString::fromUtf8(e.what()));}
}
void CampaignEditor::editUnlocks() {
    const int location=branchNode_->currentData().toInt();if(location<1)return;
    QDialog dialog(this);dialog.setWindowTitle("Unlock map location");
    auto layout=new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel("Unlock after completing any selected mission:"));
    auto search=new QLineEdit;search->setPlaceholderText("Find a mission…");layout->addWidget(search);
    auto missions=new QListWidget;missions->setObjectName("mapLocationUnlockMissions");layout->addWidget(missions);
    const auto edits=project_->sceneEvents()->flagEdits();
    for(int row=2;row<SceneEvents::rowCapacity;++row)if(routes_.scripts.contains(row)||!project_->sceneEvents()->missionName(row).isEmpty()) {
        auto item=new QListWidgetItem(eventName(row),missions);item->setData(Qt::UserRole,row);
        item->setCheckState(edits[QString::number(row)].toObject()["unlockNodes"].toObject()[QString::number(location)].toBool()?Qt::Checked:Qt::Unchecked);
    }
    connect(search,&QLineEdit::textChanged,&dialog,[=](const QString &text){for(int i=0;i<missions->count();++i)missions->item(i)->setHidden(!missions->item(i)->text().contains(text,Qt::CaseInsensitive));});
    auto error=new QLabel;error->setWordWrap(true);layout->addWidget(error);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        try {
            auto next=*project_;auto events=*next.sceneEvents();
            for(int i=0;i<missions->count();++i) {
                const auto item=missions->item(i);const int row=item->data(Qt::UserRole).toInt();
                const bool enabled=item->checkState()==Qt::Checked;
                if(enabled!=edits[QString::number(row)].toObject()["unlockNodes"].toObject()[QString::number(location)].toBool())events.unlockNodeAfter(row,location,enabled);
            }
            next.setSceneEvents(events.json());commit(std::move(next),"Edit map location unlocks");dialog.accept();
        }catch(const Error &e){error->setText(QString::fromUtf8(e.what()));}
    });
    dialog.resize(540,500);dialog.exec();
}

} // namespace lordly
