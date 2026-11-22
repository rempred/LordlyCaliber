#include "engine/combat_weapon_layers.h"
#include "engine/sprite_colors.h"
#include "engine/sprite_object.h"
#include <QHash>
#include <QPainter>
#include <algorithm>

namespace lordly {
namespace {
struct Track {
    QPoint anchor;
    QVector<QImage> frames;
    QVector<int> ends;
    explicit Track(const SpriteAsset &source) : anchor(source.anchor) {
        const auto asset = spriteToSrgb(source);
        int tick = 0;
        for (int i = 0; i < asset.frames.size(); ++i) {
            const int duration = asset.frames[i].ticks;
            if (duration < 1 || duration > 65532 - tick)
                throw Error("Invalid layer duration");
            tick += duration;
            frames << asset.composite(i).convertToFormat(QImage::Format_RGBA8888);
            ends << tick;
        }
        if (anchor.x() < -32767 || anchor.x() > 32767 || anchor.y() < -32767 || anchor.y() > 32767)
            throw Error("Layer anchor exceeds signed game coordinates");
        if (frames.isEmpty())
            throw Error("Choose at least one frame in each layer");
    }
    int index(int tick) const {
        if (frames.size() == 1)
            return 0;
        return int(std::upper_bound(ends.begin(), ends.end(), tick) - ends.begin());
    }
};
struct PositionedImage {
    QImage pixels;
    QPoint anchor;
};
QRect opaqueBounds(const QImage &image) {
    int left = image.width(), top = image.height(), right = -1, bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        const auto *row = image.constScanLine(y);
        for (int x = 0; x < image.width(); ++x)
            if (row[4 * x + 3]) {
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = y;
            }
    }
    return right < 0 ? QRect() : QRect(QPoint(left, top), QPoint(right, bottom));
}
// All children of a native weapon sprite share dimensions and the frame's origin.
QByteArray makeLayer(AnimationDescriptor &d, const QVector<PositionedImage> &images,
                     const QVector<int> &children, int kind, QHash<QByteArray, int> &cache) {
    QRect bounds;
    for (const auto &image : images)
        bounds |= opaqueBounds(image.pixels).translated(-image.anchor);
    if (bounds.isEmpty())
        bounds = QRect(0, 0, 1, 1);
    if (bounds.x() < -32768 || bounds.y() < -32768 || bounds.x() > 32767 || bounds.y() > 32767 ||
        bounds.width() > 8192 || bounds.height() > 8192 ||
        qint64(bounds.width() + 8) * bounds.height() * 3 * children.size() > 16 * 1024 * 1024)
        throw Error("Weapon layer bounds exceed the native sprite allocation");
    QVector<QByteArray> encoded;
    for (const auto &image : images) {
        QImage crop(bounds.size(), QImage::Format_RGBA8888);
        crop.fill(Qt::transparent);
        QPainter painter(&crop);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.drawImage(-bounds.topLeft() - image.anchor, image.pixels);
        painter.end();
        encoded << SpriteObject::fromImage(
                       {crop.width(), crop.height(),
                        QByteArray(reinterpret_cast<const char *>(crop.constBits()),
                                   crop.sizeInBytes())})
                       .source();
    }
    QByteArray object = encoded.first().left(8);
    put8(object, 2, quint8(children.size()));
    for (int i = 0; i < children.size(); ++i) {
        auto child = encoded.at(children[i]).mid(8);
        put8(child, 2, quint8(i)); // Each variant stores absolute pixel lanes.
        object += child;
    }
    int index = cache.value(object, -1);
    if (index < 0) {
        index = d.appendSprite(object, kind, d.controls()[3].left(512));
        cache.insert(object, index);
    }
    QByteArray layer(16, 0);
    put16(layer, 0, quint16(index));
    put16(layer, 2, quint16(bounds.x()));
    put16(layer, 4, quint16(bounds.y()));
    put16(layer, 6, quint16(bounds.width()));
    put16(layer, 8, quint16(bounds.height()));
    put16(layer, 12, 1024);
    put16(layer, 14, 1024);
    return layer;
}
} // namespace

// Called after the selected action has acquired its private descriptor and attack route.
QVector<QPair<int, int>> buildWeaponFrames(Project &p, AnimationDescriptor &d, int pose,
                                           const CombatWeaponLayers &input,
                                           bool equipmentChildren) {
    if (input.weapons.isEmpty())
        throw Error("Add at least one weapon track");
    const auto variants = p.animationRoutes()->section(2);
    QVector<Track> tracks;
    QMap<int, int> slotTracks;
    for (const auto &weapon : input.weapons) {
        if (weapon.items.isEmpty())
            throw Error("Choose an equipped item for each weapon track");
        for (int item : weapon.items) {
            if (item <= 0 || item >= variants.size() || item >= p.records(Table::Items).size() ||
                p.contentDeleted("items", item))
                throw Error("Unknown weapon item");
            if (!WeaponTypes::isWeapon(
                    u8(p.record(Table::Items, item).bytes, ItemData::equipmentTypeOffset)))
                throw Error("Choose a weapon item for the artwork");
            const int slot = u8(variants, item);
            if (slot == 255)
                throw Error("This item has no selectable weapon appearance");
            if (slotTracks.contains(slot) && slotTracks[slot] != tracks.size())
                throw Error(QString("Two weapon tracks use appearance slot %1. Items sharing a "
                                    "slot must use the same artwork.")
                                .arg(slot));
            slotTracks[slot] = int(tracks.size());
        }
        tracks << Track(weapon.art);
    }
    QVector<int> children(slotTracks.lastKey() + 1, slotTracks.value(0, -1));
    for (auto it = slotTracks.cbegin(); it != slotTracks.cend(); ++it)
        children[it.key()] = it.value();
    for (int &child : children)
        if (child < 0)
            child = int(tracks.size());
    QHash<QByteArray, int> weaponCache, bodyCache;
    const auto &kinds = d.controls()[2];
    for (auto it = d.artwork().cbegin(); it != d.artwork().cend(); ++it) {
        const int kind = u8(kinds, 32 + it.key());
        if (kind == 0)
            bodyCache.insert(it.value(), it.key());
        else if (kind == 1)
            weaponCache.insert(it.value(), it.key());
    }
    QMap<QByteArray, int> frameCache;
    auto appendFrame = [&](QByteArray row, int tick) {
        QVector<PositionedImage> images;
        for (const auto &track : tracks)
            images << PositionedImage{track.frames.at(track.index(tick)), track.anchor};
        if (!slotTracks.contains(0))
            images << PositionedImage{{}, {}};
        const auto weapon = makeLayer(d, images, children, 1, weaponCache);
        QByteArray layers;
        for (int i = 0; i < u16(row, 0); ++i) {
            const auto layer = row.mid(2 + 16 * i, 16);
            const int kind = u8(kinds, 32 + u16(layer, 0));
            if (kind != 1 && !(equipmentChildren && kind == 2))
                layers += layer;
        }
        if (input.behind)
            layers.prepend(weapon);
        else
            layers += weapon;
        row = QByteArray(2, 0);
        put16(row, 0, quint16(layers.size() / 16));
        row += layers;
        auto found = frameCache.constFind(row);
        if (found != frameCache.cend())
            return found.value();
        const int token = d.appendFrame(row);
        frameCache.insert(row, token);
        return token;
    };
    std::optional<Track> body;
    QVector<PoseRecord> records;
    int total = 0;
    if (input.body) {
        body.emplace(*input.body);
        total = body->ends.last();
    } else {
        records = d.poses().effective(pose).records;
        for (const auto &record : records)
            if (record.opcode == 1 || record.opcode == 21)
                total += u8(record.operands, record.operands.size() - 1);
    }
    if (total < 1)
        throw Error("This pose has no timed body frames. Choose a body track.");
    for (const auto &track : tracks)
        if (track.frames.size() > 1 && track.ends.last() != total)
            throw Error(QString("Weapon track lasts %1 game ticks; the body lasts %2. Use matching "
                                "tracks or one still PNG.")
                            .arg(track.ends.last())
                            .arg(total));
    QVector<QPair<int, int>> frames;
    int tick = 0;
    if (body) {
        while (tick < total) {
            const int at = body->index(tick);
            int next = body->ends[at];
            for (const auto &track : tracks)
                if (track.frames.size() > 1)
                    next = std::min(next, track.ends[track.index(tick)]);
            QByteArray row(2, 0);
            put16(row, 0, 1);
            row += makeLayer(d, {{body->frames[at], body->anchor}}, {0}, 0, bodyCache);
            const int token = appendFrame(row, tick);
            while (tick < next) {
                const int hold = std::min(254, next - tick);
                frames << qMakePair(token, hold);
                tick += hold;
            }
        }
    } else {
        auto bank = d.poses();
        for (int i = 0; i < records.size(); ++i) {
            const auto &r = records[i];
            if (r.opcode != 1 && r.opcode != 21)
                continue;
            const int old = u8(r.operands, 0) + (r.opcode == 21 ? 256 * u8(r.operands, 1) : 0);
            const int hold = u8(r.operands, r.operands.size() - 1),
                      start = std::min(tick, total - 1);
            for (const auto &track : tracks)
                if (track.frames.size() > 1 && track.ends[track.index(start)] < tick + hold)
                    throw Error("A weapon changes between this pose's frame boundaries. Supply the "
                                "matching body track to import both timelines.");
            bank.setFrame(pose, i, appendFrame(d.frame(old), start), hold);
            tick += hold;
        }
        d.setPoses(bank);
    }
    return frames;
}
} // namespace lordly
