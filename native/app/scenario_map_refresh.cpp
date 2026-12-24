#include "app/scenario_map_editor.h"
#include "app/scenario_map_canvas.h"
#include "app/scenario_route_editor.h"
#include "app/scenario_world_editor.h"
#include "app/squad_order_editor.h"
#include "app/squad_route_steps.h"
#include "app/view_position.h"
#include "engine/battlefield.h"
#include "engine/portal_spawner.h"
#include "engine/route_preview.h"
#include <QCheckBox>
#include <QComboBox>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSet>
#include <QSignalBlocker>
#include <algorithm>
#include <cmath>

namespace lordly {

namespace {

QImage buildTerrainEdge(const QByteArray &fine) {
    QImage edge(256, 256, QImage::Format_ARGB32);
    edge.fill(Qt::transparent);
    if (fine.size() >= 256 * 256) {
        const auto *f = reinterpret_cast<const quint8 *>(fine.constData());
        const QRgb edgeRgb = QColor("#73c5db").rgba();
        for (int y = 0; y < 256; ++y) {
            auto *dst = reinterpret_cast<QRgb *>(edge.scanLine(y));
            const int rowOff = y * 256;
            for (int x = 0; x < 256; ++x) {
                if (!f[rowOff + x])
                    continue;
                if (!x || x == 255 || !y || y == 255 || !f[rowOff + x - 1] || !f[rowOff + x + 1] ||
                    !f[rowOff - 256 + x] || !f[rowOff + 256 + x])
                    dst[x] = edgeRgb;
            }
        }
    }
    return edge;
}

QImage framedCityEmblem(const QImage &thumb, const QColor &rim) {
    if (thumb.isNull())
        return {};
    QImage out(36, 36, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    QPainterPath clip;
    clip.addEllipse(QRectF(2.0, 2.0, 32.0, 32.0));
    p.save();
    p.setClipPath(clip);
    p.fillRect(out.rect(), QColor("#1e1a16"));
    const QImage scaled = thumb.scaled(32, 32, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    p.drawImage((36 - scaled.width()) / 2, (36 - scaled.height()) / 2, scaled);
    p.restore();
    p.setPen(QPen(rim, 1.8));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QRectF(2.0, 2.0, 32.0, 32.0));
    return out;
}

} // namespace

void ScenarioMapEditor::updatePaletteIcons() {
    if (paletteIconsLoaded_)
        return;
    bool loadedAny = false;
    try {
        project_->loadAvatarArtwork();
        if (project_->avatarArtwork()) {
            const auto classes = project_->classData();
            auto words = project_->avatarArtwork()->words(classes, 5, 0); // Knight (blue ally)
            if (words.isEmpty())
                words = project_->avatarArtwork()->words(classes, 5, 1);
            if (words.isEmpty())
                words = project_->avatarArtwork()->words(classes, 2, 0);
            if (!words.isEmpty()) {
                const QImage icon = mapIcon(AvatarArtwork::render(words), true);
                if (!icon.isNull()) {
                    addSquad_->setIcon(QIcon(QPixmap::fromImage(icon)));
                    loadedAny = true;
                }
            }
        }
    } catch (const Error &) {
    }
    try {
        project_->loadIconArtwork();
        if (project_->iconArtwork()) {
            const QStringList preferred{"Cup of Life", "Urn of Chaos", "Crown of Intellect",
                                        "Dowsing Rod", "Power Fruit",  "Heal Leaf"};
            int iconCode = -1;
            for (const auto &want : preferred) {
                for (const auto table : {Table::Consumables, Table::Items}) {
                    for (const auto &r : project_->records(table)) {
                        if (r.name.simplified().compare(want, Qt::CaseInsensitive) == 0) {
                            iconCode = r.id | (table == Table::Consumables ? 0x200 : 0);
                            break;
                        }
                    }
                    if (iconCode >= 0)
                        break;
                }
                if (iconCode >= 0)
                    break;
            }
            if (iconCode < 0)
                iconCode = 1 | 0x200;
            const QImage raw = project_->iconArtwork()->image(quint16(iconCode));
            const QImage icon = mapIcon(raw, false);
            if (!icon.isNull()) {
                addTreasure_->setIcon(QIcon(QPixmap::fromImage(icon)));
                loadedAny = true;
            }
        }
    } catch (const Error &) {
    }
    try {
        project_->loadMapEdits();
        if (project_->mapEdits()) {
            const auto &portalAsset = project_->mapEdits()->cityAsset("danika-portal");
            if (!portalAsset.thumbnail.isNull()) {
                portalIcon_ = framedCityEmblem(portalAsset.thumbnail, QColor("#d94c7a"));
                addPortal_->setIcon(QIcon(QPixmap::fromImage(portalIcon_)));
                loadedAny = true;
            }
            QImage siteThumb;
            try {
                siteThumb = project_->mapEdits()->cityAsset("romulus-house").thumbnail;
            } catch (const Error &) {
            }
            if (siteThumb.isNull()) {
                try {
                    siteThumb = project_->mapEdits()->cityAsset("latium-keep").thumbnail;
                } catch (const Error &) {
                }
            }
            if (!siteThumb.isNull()) {
                addSite_->setIcon(
                    QIcon(QPixmap::fromImage(framedCityEmblem(siteThumb, QColor("#c9b4eb")))));
                loadedAny = true;
            }
        }
    } catch (const Error &) {
    }
    paletteIconsLoaded_ = loadedAny && !addSquad_->icon().isNull() && !addTreasure_->icon().isNull() &&
                          !addPortal_->icon().isNull();
}

void ScenarioMapEditor::refresh(int key) {
    if (key_ != key || key < 1) {
        canvas_->cancelPlacement();
    }
    addSquad_->setEnabled(false);
    addSite_->setEnabled(false);
    addPortal_->setEnabled(false);
    mapEditable_ = false;
    routes_->orderEditor()->cancelPick();
    routes_->stepsEditor()->cancelPick();
    const ViewPosition keepView(this, key_ == key);
    world_->refresh(key);
    if (key < 1) {
        paintTools_->setEnabled(false);
        toolOptionsBar_->setEnabled(false);
        for (auto *btn :
             {modePaint_, modeRoad_, modeErase_, modeCity_, modePeaks_, terrainSubPaint_, restoreMap_})
            if (btn)
                btn->setEnabled(false);
        tool_->setCurrentIndex(0);
        canvas_->cancelDrag();
        mapScope_->setText("Choose a scenario to edit its map.");
        key_ = key;
        {
            const QScopedValueRollback<bool> syncGuard(syncingSquad_, true);
            routes_->refresh(-1);
        }
        objects_->clear();
        canvas_->markers.clear();
        canvas_->labelHits.clear();
        canvas_->edges.clear();
        select(-1);
        return;
    }
    const int previous = key_ == key ? objects_->currentRow() : -1;
    std::optional<MountainPeak> previousPeak;
    if (previous >= 0 && previous < canvas_->markers.size() &&
        canvas_->markers[previous].kind == MapObject::Peak)
        previousPeak = canvas_->markers[previous].peak;
    if (key_ != key) {
        canvas_->resetView();
        addTreasure_->setChecked(false);
        addPeak_->setChecked(false);
    }
    key_ = key;
    canvas_->cancelDrag();
    loading_ = true;
    QSignalBlocker block(objects_);
    objects_->clear();
    canvas_->markers.clear();
    canvas_->labelHits.clear();
    canvas_->edges.clear();
    canvas_->current = -1;
    reference_->clear();
    canvas_->terrain = {};
    canvas_->terrainBounds = {};
    canvas_->boundary = {};
    canvas_->terrainEdge = {};
    canvas_->editBoundary = false;
    terrain_->setEnabled(false);
    paintTools_->setEnabled(false);
    referenceName_->clear();
    notice_->clear();
    try {
        QStringList artworkWarnings;
        try {
            project_->loadAvatarArtwork();
        } catch (const Error &e) {
            artworkWarnings << QString::fromUtf8(e.what());
        }
        try {
            project_->loadIconArtwork();
        } catch (const Error &e) {
            artworkWarnings << QString::fromUtf8(e.what());
        }
        QMap<int, QImage> portraits, itemIcons;
        const auto classes = project_->classData();
        auto artwork = [&](int id, bool portrait, int selector = 0) -> QImage {
            auto &cache = portrait ? portraits : itemIcons;
            const int cacheKey = portrait ? id * 2 + selector : id;
            if (!cache.contains(cacheKey)) {
                QImage image;
                try {
                    if (portrait && project_->avatarArtwork()) {
                        auto words = project_->avatarArtwork()->words(classes, id, selector);
                        if (words.isEmpty())
                            words = project_->avatarArtwork()->words(classes, id, 1 - selector);
                        if (!words.isEmpty())
                            image = AvatarArtwork::render(words);
                    }
                    if (!portrait && project_->iconArtwork())
                        image = project_->iconArtwork()->image(quint16(id));
                } catch (const Error &e) {
                    artworkWarnings << QString::fromUtf8(e.what());
                }
                cache[cacheKey] = mapIcon(image, portrait);
            }
            return cache[cacheKey];
        };
        if (!maps_.contains(key))
            maps_[key] = ScenarioMap::load(project_->rom(), key);
        auto map = maps_[key];
        const bool hasScenario = project_->scenarios()->entries().contains(key);
        const bool hasRoom = hasScenario && project_->scenarios()->scenario(key).squads.size() < 30;
        addSquad_->setEnabled(hasRoom);
        addSquad_->setToolTip(
            !hasScenario
                ? "This scenario uses a custom portal wave spawner rather than ESET squads."
                : hasRoom
                      ? "Click the map to place a squad with one Knight leader and no other members."
                      : "This scenario already has 30 enemy/allied squads.");
        if (!hasRoom)
            addSquad_->setChecked(false);
        bool editable = false;
        try {
            project_->loadMapEdits();
            map.points = project_->mapEdits()->points(key);
            editable = true;
            canvas_->boundary = project_->mapEdits()->boundary(key);
            canvas_->terrainEdge = buildTerrainEdge(project_->mapEdits()->fineTerrain(key));
            canvas_->editBoundary = activeTool() == 0 && key != 39;
            QStringList keys;
            for (int k : project_->mapEdits()->sharedScenarios(key))
                keys << (project_->scenarios()->entries().contains(k)
                             ? project_->scenarios()->scenario(k).name
                             : QString("Scenario %1").arg(k));
            mapScope_->setText((keys.size() > 1 ? "Shared map: " : "This mission's map: ") +
                               keys.join(", ") +
                               ". Export updates the briefing image and minimap.");
            if (key == 39) {
                canvas_->boundary = {};
                mapScope_->setText(mapScope_->text() +
                                   " Fort Romulus has a scripted boundary; its outline and "
                                   "resizing are not supported yet.");
            }
        } catch (const Error &e) {
            mapScope_->setText(QString::fromUtf8(e.what()));
        }
        paintTools_->setEnabled(editable);
        toolOptionsBar_->setEnabled(editable);
        for (auto *btn :
             {modePaint_, modeRoad_, modeErase_, modeCity_, modePeaks_, terrainSubPaint_, restoreMap_})
            if (btn)
                btn->setEnabled(editable);
        cityTools_->setEnabled(editable);
        peakTools_->setEnabled(editable);
        mapEditable_ = editable;
        const bool canResize =
            editable && project_->world() && project_->world()->canResizeSites(key);
        const auto sharedKeys =
            editable ? project_->mapEdits()->sharedScenarios(key) : QVector<int>{key};
        bool hasSiteRoom = canResize;
        if (hasSiteRoom) {
            for (const int sk : sharedKeys)
                if (project_->world()->siteCount(sk) >= ScenarioWorld::siteCapacity)
                    hasSiteRoom = false;
        }
        addSite_->setEnabled(hasSiteRoom);
        addSite_->setToolTip(
            !canResize
                ? "This internal key does not support adding towns or POI sites."
                : hasSiteRoom
                      ? (sharedKeys.size() > 1
                             ? "Click the map to add a marker-only site / POI (up to 20 total sites; also adds a matching row on shared companion scenarios)."
                             : "Click the map to add a marker-only site / POI (up to 20 total sites).")
                      : "This map already uses all 20 site slots.");
        if (!hasSiteRoom)
            addSite_->setChecked(false);
        updatePaletteIcons();
        if (project_->rom().revision() == 0) {
            project_->loadPortalSpawner();
            if (project_->portalSpawner()) {
                const int scCount = project_->portalSpawner()->portalCountForScenario(key);
                const int totalCount = int(project_->portalSpawner()->portals().size());
                addPortal_->setEnabled(true);
                addPortal_->setToolTip(
                    QString("Click the map to place a Portal Spawner (%1 on this map, %2 campaign-wide; streamed per stage from ROM).")
                        .arg(scCount)
                        .arg(totalCount));
            }
        } else {
            addPortal_->setToolTip("Portal spawners require a US Rev 0 ROM.");
        }
        restorePeaks_->setEnabled(editable && !project_->mapEdits()->changes(key).peaks.isEmpty());
        if (!editable)
            tool_->setCurrentIndex(0);
        auto normalize = [&](std::optional<QPointF> point) -> std::optional<QPointF> {
            if (!point)
                return {};
            return QPointF((point->x() - map.bounds.left()) / map.bounds.width() * 256.,
                           (point->y() - map.bounds.top()) / map.bounds.height() * 256.);
        };
        auto add = [&](MapObject kind, int row, QString label, std::optional<QPointF> position,
                       QColor color, QImage icon = {}) {
            const bool locked = kind == MapObject::Site &&
                                (!editable || !project_->mapEdits()->canMoveSite(key, row));
            canvas_->markers << MapMarker{kind,  row,  label, normalize(position),
                                          color, icon, locked};
            auto item =
                new QListWidgetItem(label + (position ? "" : " · unresolved placement"), objects_);
            item->setData(Qt::UserRole, int(kind));
            item->setData(Qt::UserRole + 1, row);
            item->setForeground(kind == MapObject::Peak ? QColor("#65431d") : color.darker(140));
            if (!icon.isNull())
                item->setIcon(QPixmap::fromImage(icon));
            item->setToolTip(item->text());
        };
        if (hasScenario) {
            const auto &s = project_->scenarios()->scenario(key);
            QMap<int, LegionInfo> squadLegion;
            for (const auto &leg : LegionLayout::legions(s.layout))
                for (int r : leg.memberRows)
                    squadLegion.insert(r, leg);
            const int squadMarkerStart = int(canvas_->markers.size());
            for (int i = 0; i < s.layout.deployments.size(); ++i) {
                const auto &d = s.layout.deployments[i];
                const int id = u8(s.squads[i], 0);
                std::optional<QPointF> worldPos = map.placement(u8(d, 3), u8(d, 4));
                QString label =
                    QString("Squad %1 · %2")
                        .arg(u8(d, 0) & 127)
                        .arg(QString(project_->record(Table::Classes, id).name).replace('\n', ' '));
                int lGroup = 0, lSlot = -1, lLeader = -1, lParent = -1;
                if (squadLegion.contains(i)) {
                    const auto &leg = squadLegion[i];
                    if (leg.memberRows.size() > 1) {
                        lGroup = leg.groupId;
                        lSlot = int(leg.memberRows.indexOf(i));
                        lLeader = squadMarkerStart + leg.leaderRow;
                        const int parentSlot = LegionLayout::chainParentSlot(leg.pattern, lSlot);
                        if (parentSlot >= 0 && parentSlot < leg.memberRows.size())
                            lParent = squadMarkerStart + leg.memberRows[parentSlot];
                        if (lSlot == 0) {
                            label += QString(" [L%1 Leader]").arg(lGroup);
                        } else {
                            label += QString(" [L%1 #%2]").arg(lGroup).arg(lSlot + 1);
                            const auto &ld = s.layout.deployments[leg.leaderRow];
                            if (const auto lp = map.placement(u8(ld, 3), u8(ld, 4))) {
                                worldPos = *lp + LegionLayout::worldOffset(leg.pattern, lSlot, u8(ld, 5));
                            }
                        }
                    }
                }
                add(MapObject::Squad, i, label, worldPos,
                    u8(d, 0) & 128 ? QColor("#69c9f0") : QColor("#f08780"),
                    artwork(id, true, u8(d, 0) & 128 ? 0 : 1));
                auto &mk = canvas_->markers.last();
                mk.legionGroupId = lGroup;
                mk.legionSlot = lSlot;
                mk.legionLeaderMarker = lLeader;
                mk.legionParentMarker = lParent;
            }
            QMap<int, int> nodeMarkers;
            for (int i = 0; i < s.layout.nodes.size(); ++i) {
                const auto &n = s.layout.nodes[i];
                if (u8(n, 1) != 1)
                    continue;
                nodeMarkers[u8(n, 0)] = int(canvas_->markers.size());
                add(MapObject::Waypoint, i, QString("Waypoint %1").arg(u8(n, 0)),
                    map.placement(u8(n, 4), u8(n, 5)), QColor("#99dfb0"));
            }
            for (auto it = nodeMarkers.begin(); it != nodeMarkers.end(); ++it) {
                const auto &n = s.layout.nodes[canvas_->markers[it.value()].row];
                for (int at : {16, 17})
                    if (nodeMarkers.contains(u8(n, at)))
                        canvas_->edges << qMakePair(it.value(), nodeMarkers[u8(n, at)]);
            }
            for (int i = 0; i < s.layout.deployments.size(); ++i)
                if (nodeMarkers.contains(u8(s.layout.deployments[i], 6)))
                    canvas_->edges << qMakePair(i, nodeMarkers[u8(s.layout.deployments[i], 6)]);
        }
        QVector<quint16> siteFlags;
        if (editable) {
            const auto &pieces = project_->mapEdits()->changes(key).city;
            for (int i = 0; i < pieces.size(); ++i) {
                // Stronghold buildings bound to added POIs move/edit directly through their Site marker.
                if (pieces[i].siteIndex > 0)
                    continue;
                const auto &asset = project_->mapEdits()->cityAsset(pieces[i].asset);
                add(MapObject::City, i, asset.name, pieces[i].position, QColor("#d7a44a"));
                const double a = pieces[i].rotation * 3.141592653589793 / 180.;
                for (auto p : {asset.bounds.topLeft(), asset.bounds.topRight(),
                               asset.bounds.bottomRight(), asset.bounds.bottomLeft()}) {
                    const QPointF rotated(p.x() * std::cos(a) - p.y() * std::sin(a),
                                          p.x() * std::sin(a) + p.y() * std::cos(a));
                    canvas_->markers.last().footprint << *normalize(pieces[i].position + rotated);
                }
                objects_->item(objects_->count() - 1)->setIcon(QPixmap::fromImage(asset.thumbnail));
            }
        }
        if (project_->world()) {
            const auto &world = *project_->world();
            const auto &scene = world.scenario(key);
            for (int i = 0; i < world.siteCount(key); ++i) {
                const int id = u16(scene.sites, 1 + i * 4);
                const auto town = world.town(id);
                const quint16 combinedFlags = quint16(u16(town, 25) + u16(scene.sites, 3 + i * 4));
                siteFlags << combinedFlags;
                const int side = combinedFlags & 6;
                const QColor siteColor = side == 2   ? QColor("#6eb4ff")
                                         : side == 4 ? QColor("#ff7a7a")
                                                     : QColor("#f0cf70");
                add(MapObject::Site, i, world.townName(id),
                    map.placement(ScenarioMap::sitePointIndex(key, i) + 1, 0), siteColor);
            }
            for (int i = 0; i < ScenarioWorld::treasureCount(scene.treasures); ++i) {
                const auto r = ScenarioWorld::treasureRecord(scene.treasures, i);
                const int itemId = u16(r, 4);
                const bool equipment = u8(r, 3) == 1;
                const auto &records =
                    project_->records(equipment ? Table::Items : Table::Consumables);
                const QString name = itemId < records.size() ? records[itemId].name.simplified()
                                                             : QString("Item %1").arg(itemId);
                add(MapObject::Treasure, i,
                    QString("Treasure %1 · %2 · flag %3").arg(i + 1).arg(name).arg(u8(r, 0)),
                    map.world(u8(r, 1), u8(r, 2)), QColor("#f4cc6c"),
                    artwork(itemId | (equipment ? 0 : 0x200), false));
            }
        }
        if (project_->portalSpawner()) {
            const auto indices = project_->portalSpawner()->portalIndicesForScenario(key);
            for (int local = 0; local < indices.size(); ++local) {
                const int globalIdx = indices[local];
                const auto &p = project_->portalSpawner()->portals()[globalIdx];
                const QString title =
                    p.name.isEmpty() ? QString("Portal %1").arg(local + 1) : p.name;
                add(MapObject::Portal, globalIdx,
                    QString("%1 · %2 wave%3")
                        .arg(title)
                        .arg(p.waves.size())
                        .arg(p.waves.size() == 1 ? "" : "s"),
                    map.world(p.mapX, p.mapZ), QColor("#d94c7a"), portalIcon_);
            }
        }
        if (editable && activeTool() == 6) {
            objects_->clear();
            canvas_->markers.clear();
            canvas_->edges.clear();
            const auto peaks = project_->mapEdits()->mountainPeaks(key);
            for (int i = 0; i < peaks.size(); ++i) {
                const auto &peak = peaks[i];
                const QPointF world(
                    map.bounds.left() + peak.position.x() * map.bounds.width() / 256,
                    map.bounds.top() + peak.position.y() * map.bounds.height() / 256);
                add(MapObject::Peak, i, QString("Peak %1").arg(i + 1), world, QColor("#ffe6a3"));
                canvas_->markers.last().peak = peak;
            }
        }
        if (map.image) {
            const auto &r = *map.image;
            QImage image(reinterpret_cast<const uchar *>(r.rgba.constData()), r.width, r.height,
                         r.width * 4, QImage::Format_RGBA8888);
            reference_->setPixmap(QPixmap::fromImage(image).scaled(260, 170, Qt::KeepAspectRatio,
                                                                   Qt::FastTransformation));
        }
        QString cacheKey = QString::number(key);
        if (editable)
            cacheKey += ':' + QString::number(project_->mapEdits()->revision(key));
        for (auto flag : siteFlags)
            cacheKey += ':' + QString::number(flag);
        try {
            if (!battlefieldImages_.contains(cacheKey)) {
                const auto field =
                    Battlefield::load(project_->rom(), key, siteFlags,
                                      editable ? project_->mapEdits()->model(key) : QByteArray());
                auto image = new QImage(field.render(map.bounds));
                battlefieldNotices_[cacheKey] = field.notices();
                battlefieldImages_.insert(cacheKey, image, int(image->sizeInBytes() / 1024));
            }
            canvas_->terrain = *battlefieldImages_.object(cacheKey);
            canvas_->terrainBounds = QRectF(0, 0, 256, 256);
            terrain_->setEnabled(true);
            if (editable) {
                const int size = int(project_->mapEdits()->model(key).size());
                mapScope_->setText(
                    mapScope_->text() +
                    QString("  Map detail: %1% used.").arg((size * 100 + 524287) / 524288));
            }
            referenceName_->setText("In-scenario battlefield · Terrain, roads and buildings\n"
                                    "Top-down view with approximate daylight lighting. "
                                    "Export refreshes the briefing image and minimap.");
            if (!battlefieldNotices_[cacheKey].isEmpty())
                referenceName_->setText(referenceName_->text() + '\n' +
                                        battlefieldNotices_[cacheKey].join(' '));
        } catch (const Error &e) {
            referenceName_->setText(
                "Battlefield preview unavailable: " + QString::fromUtf8(e.what()) +
                (map.image ? "\nSeparate briefing overview shown below." : ""));
        }
        notice_->setText(activeTool() == 6
                             ? "Drag the base to move a peak inside Highlands. Drag the diamond to "
                               "change height. "
                               "Escape cancels."
                             : "Drag towns, strongholds, squads, waypoints or treasure to set "
                               "positions. Selecting a point-based squad or waypoint "
                               "and moving it changes its placement to map coordinates. " +
                                   map.placementNotice);
        artworkWarnings.removeDuplicates();
        if (!artworkWarnings.isEmpty())
            notice_->setText(notice_->text() + "\nSome marker artwork could not be decoded: " +
                             artworkWarnings.join("; "));
        objects_->setCurrentRow(canvas_->markers.isEmpty()
                                    ? -1
                                    : std::clamp(previous, 0, int(canvas_->markers.size()) - 1));
        if (previousPeak)
            for (int i = 0; i < canvas_->markers.size(); ++i)
                if (canvas_->markers[i].kind == MapObject::Peak &&
                    canvas_->markers[i].peak.sameIdentity(*previousPeak)) {
                    objects_->setCurrentRow(i);
                    break;
                }
    } catch (const Error &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
    loading_ = false;
    {
        const QScopedValueRollback<bool> syncGuard(syncingSquad_, true);
        routes_->refresh(project_->scenarios()->entries().contains(key) ? key : -1);
    }
    filterObjects();
    select(objects_->currentRow());
    updateCityTool();
    canvas_->update();
}

void ScenarioMapEditor::updateRoutePreview(int squad) {
    auto *orders = routes_->orderEditor();
    auto *steps = routes_->stepsEditor();
    canvas_->route.clear();
    canvas_->triggerAreas = squad >= 0 ? steps->triggerAreas() : QVector<QPair<QString, QRectF>>();
    canvas_->stepMarkers.clear();
    canvas_->stepHits.clear();
    canvas_->routeRows.clear();
    canvas_->selectedStep = steps->selectedNode();
    canvas_->routeReached = false;
    canvas_->destination.reset();
    canvas_->draftRoute = false;
    routePreview_->setVisible(squad >= 0);
    routePreview_->clear();
    if (squad >= 0 && key_ >= 0 && project_->scenarios()->entries().contains(key_) &&
        project_->mapEdits() &&
        squad < project_->scenarios()->scenario(key_).layout.deployments.size()) {
        auto scenarios = *project_->scenarios();
        const auto draft = orders->previewCommand();
        try {
            if (draft) {
                scenarios.setSquadCommand(key_, squad, *draft, project_->classData());
                canvas_->draftRoute = true;
            }
            const auto command = draft ? draft : scenarios.squadCommand(key_, squad);
            if (command && isMovingBehavior(command->behavior) &&
                (draft || steps->route().rows.isEmpty())) {
                const auto &map = maps_[key_];
                const auto world = map.placement(command->x, command->z);
                if (world)
                    canvas_->destination =
                        QPointF((world->x() - map.bounds.left()) * 256 / map.bounds.width(),
                                (world->y() - map.bounds.top()) * 256 / map.bounds.height());
            }
            const bool fixDiag =
                project_->tools() &&
                project_->tools()->bugfixes().isEnabled("fix_dijkstra_diagonal_corner_cutting");
            const auto preview = RoutePreview::squad(
                project_->rom(), scenarios, project_->classData(), *project_->mapEdits(), key_,
                squad, &project_->movementTypes(), fixDiag);
            canvas_->route = preview.points;
            canvas_->routeReached = preview.reachable;
            routePreview_->setText((draft ? "Pending order preview (not applied)\n" : "") +
                                   preview.message + "\n" + preview.detail);
            routePreview_->setToolTip(
                "Gold line: planned terrain route. Dashed lines: order connections.");
            const auto &s = project_->scenarios()->scenario(key_);
            const auto &route = steps->route();
            const auto &map = maps_[key_];
            if (route.leader >= 0 && route.leader < s.layout.deployments.size() &&
                !route.rows.isEmpty()) {
                canvas_->routeRows = route.rows;
                auto position = [&](int x, int z) -> std::optional<QPointF> {
                    const auto p = map.placement(x, z);
                    if (!p)
                        return {};
                    return QPointF((p->x() - map.bounds.left()) * 256 / map.bounds.width(),
                                   (p->y() - map.bounds.top()) * 256 / map.bounds.height());
                };
                struct Visit {
                    int id;
                    std::optional<QPointF> at;
                };
                const auto &d = s.layout.deployments[route.leader];
                QList<Visit> pending{{u8(d, 6), position(u8(d, 3), u8(d, 4))}};
                QSet<QString> seen, badges;
                while (!pending.isEmpty()) {
                    const auto visit = pending.takeFirst();
                    const int row = visit.id - 4;
                    if (!route.rows.contains(row) || row < 0 || row >= s.layout.nodes.size())
                        continue;
                    const QString identity = QString("%1:%2:%3")
                                                 .arg(row)
                                                 .arg(visit.at ? visit.at->x() : -1)
                                                 .arg(visit.at ? visit.at->y() : -1);
                    if (seen.contains(identity))
                        continue;
                    seen.insert(identity);
                    const auto &n = s.layout.nodes[row];
                    auto at = visit.at;
                    auto badge = [&](std::optional<QPointF> p, QString number) {
                        if (!p)
                            return;
                        const QString key = number + QString(":%1:%2").arg(p->x()).arg(p->y());
                        if (!badges.contains(key)) {
                            badges.insert(key);
                            canvas_->stepMarkers << MapCanvas::StepMarker{row, number, *p};
                        }
                    };
                    if (u8(n, 1) == 1) {
                        for (int offset : {4, 6, 8}) {
                            if (!u8(n, offset))
                                break;
                            at = position(u8(n, offset), u8(n, offset + 1));
                            const QString suffix =
                                u8(n, 6) ? QString(QChar('a' + (offset - 4) / 2)) : QString();
                            badge(at, QString::number(route.number(visit.id)) + suffix);
                        }
                    } else
                        badge(at, QString::number(route.number(visit.id)));
                    // An extended script can choose destinations not modeled here.
                    if (SquadRoute::extended(n, &s.layout))
                        at.reset();
                    for (int next : SquadRoute::targets(n, &s.layout))
                        pending << Visit{next, at};
                }
            }
        } catch (const Error &e) {
            routePreview_->setText("Order preview unavailable: " + QString::fromUtf8(e.what()));
        }
    } else if (squad >= 0)
        routePreview_->setText("Terrain route preview is unavailable for this map.");
    canvas_->update();
}

} // namespace lordly
