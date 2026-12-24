#include "engine/field_borders.h"
#include "engine/field_brush.h"
#include "engine/field_span.h"
#include "engine/map_edits.h"
#include "engine/field_model_storage.h"
#include <QSet>
#include <algorithm>
#include <bit>
#include <cmath>
#include <tuple>
namespace lordly {
namespace {
double real(const QByteArray &b, int at) {
    const double v = std::bit_cast<float>(u32(b, at));
    if (!std::isfinite(v))
        throw Error("Invalid map coordinate");
    return v;
}
void putReal(QByteArray &b, int at, double v) {
    put32(b, at, std::bit_cast<quint32>(float(v)));
}
void word(QByteArray &b, quint32 n) {
    const int at = int(b.size());
    b.resize(at + 4);
    put32(b, at, n);
}
void command(QByteArray &b, quint32 a, quint32 c) {
    word(b, a);
    word(b, c);
}
double fixed(const QByteArray &b, int i) {
    return qint16(u16(b, i * 2)) + u16(b, 32 + i * 2) / 65536.;
}
void putFixed(QByteArray &b, int i, double n) {
    if (!std::isfinite(n) || std::abs(n) > 32767)
        throw Error("Moved building exceeds matrix range");
    const auto q = qint32(std::round(n * 65536));
    put16(b, i * 2, quint16(quint32(q) >> 16));
    put16(b, 32 + i * 2, quint16(q));
}
// Original RLE sample reader: z64 F3704..F37D4 (RAM 801A69A4).
// Row offsets are halfwords from +28. FFnn repeats the following height nn times.
quint16 heightSample(const QByteArray &b, int x, int y) {
    const int width = u16(b, 0), height = u16(b, 2);
    if (x < 0 || y < 0 || x >= width || y >= height)
        return 0;
    int at = 28 + u16(b, 28 + y * 2) * 2, cell = 0;
    while (cell < width) {
        const int value = u16(b, at);
        at += 2;
        const int run = value >> 8 == 255 ? value & 255 : 1;
        if (!run || cell + run > width)
            throw Error("Invalid field height run");
        const int h = value >> 8 == 255 ? u16(b, at) : value;
        if (value >> 8 == 255)
            at += 2;
        if (x < cell + run)
            return quint16(h);
        cell += run;
    }
    throw Error("Missing field height sample");
}
double heightAt(const FieldMapSource &source, QPointF p) {
    if (source.geometry.size() < 2)
        return 0;
    const auto &b = source.geometry[1].data;
    const double x = (p.x() - real(b, 4)) / (real(b, 8) - real(b, 4)) * (u16(b, 0) - 1),
                 z = (p.y() - real(b, 20)) / (real(b, 24) - real(b, 20)) * (u16(b, 2) - 1);
    const int ix = int(std::floor(x)), iz = int(std::floor(z));
    const double fx = x - ix, fz = z - iz;
    const double a = heightSample(b, ix, iz), d = heightSample(b, ix + 1, iz + 1);
    const double h = fz >= fx ? a * (1 - fz) + heightSample(b, ix, iz + 1) * (fz - fx) + d * fx
                              : a * (1 - fx) + heightSample(b, ix + 1, iz) * (fx - fz) + d * fz;
    // Native height interpolation at z64 F33C8 uses 0x477EFF00 = 65279.
    return real(b, 12) + (real(b, 16) - real(b, 12)) * h / 65279.;
}
using Append = FieldModelStorage;
class TerrainClone {
    const QByteArray &original_;
    Append &out_;
    const QSet<int> &removed_;
    QSet<quint32> active_;
    int face_ = 0, commands_ = 0;

  public:
    TerrainClone(const QByteArray &original, Append &out, const QSet<int> &removed)
        : original_(original), out_(out), removed_(removed) {}
    quint32 clone(quint32 address, int depth = 0) {
        if (depth > 24 || active_.contains(address) || address >> 24 != 2)
            throw Error("Unsupported terrain drawing-list reference");
        active_.insert(address);
        QByteArray code;
        bool changed = false;
        for (quint32 p = address & 0xffffff;; p += 8) {
            if (++commands_ > 100000)
                throw Error("Terrain drawing-list budget exceeded");
            const int at = out_.geometry + int(p);
            const auto a = u32(original_, at), b = u32(original_, at + 4), op = a >> 24;
            if (op == 5 || op == 6 || op == 7) {
                const bool first = !removed_.contains(face_++);
                const bool second = op != 5 && !removed_.contains(face_++);
                if (first && (second || op == 5))
                    command(code, a, b);
                else {
                    changed = true;
                    if (first)
                        command(code, 0x05000000u | (a & 0xffffff), 0);
                    if (second)
                        command(code, 0x05000000u | (b & 0xffffff), 0);
                }
            } else {
                const auto next = op == 0xde ? clone(b, depth + 1) : b;
                changed |= next != b;
                command(code, a, next);
            }
            if (op == 0xdf || (op == 0xde && (a & 0x10000)))
                break;
        }
        active_.remove(address);
        return changed ? out_.list(code) : address;
    }
};
class BuildingClone {
    const QByteArray &original_;
    Append &out_;
    QVector3D delta_;
    QMap<quint32, quint32> lists_, matrices_;
    QSet<quint32> active_;
    int commands_ = 0;

  public:
    BuildingClone(const QByteArray &b, Append &out, QVector3D delta)
        : original_(b), out_(out), delta_(delta) {}
    quint32 clone(quint32 address, int depth = 0) {
        if (lists_.contains(address))
            return lists_[address];
        if (depth > 24 || active_.contains(address) || address >> 24 != 2)
            throw Error("Building uses an unsupported shared drawing list");
        active_.insert(address);
        QByteArray code;
        for (quint32 p = address & 0xffffff;; p += 8) {
            if (++commands_ > 50000)
                throw Error("Building drawing list exceeds budget");
            const auto at = out_.geometry + p;
            const quint32 a = u32(original_, at), b = u32(original_, at + 4);
            quint32 next = b;
            const auto op = a >> 24;
            if (op == 0xda) {
                if (!(a & 2) || b >> 24 != 2)
                    throw Error("Building uses a relative or dynamic transform that cannot move "
                                "independently yet");
                if (!matrices_.contains(b)) {
                    auto m = original_.mid(out_.geometry + (b & 0xffffff), 64);
                    if (m.size() != 64)
                        throw Error("Truncated building matrix");
                    for (int axis = 0; axis < 3; ++axis)
                        putFixed(m, 12 + axis, fixed(m, 12 + axis) + delta_[axis]);
                    matrices_[b] = out_.add(m, 16);
                }
                next = matrices_[b];
            } else if (op == 0xde)
                next = clone(b, depth + 1);
            command(code, a, next);
            if (op == 0xdf || (op == 0xde && (a & 0x10000)))
                break;
        }
        active_.remove(address);
        const auto result = out_.list(code);
        lists_[address] = result;
        return result;
    }
};
// Drawing lists also carry material setup inherited by later building lists.
// Keep that setup in a blank map while removing every original triangle.
class StateOnlyClone {
    const QByteArray &original_;
    Append &out_;
    QMap<quint32,quint32> lists_;
    QSet<quint32> active_;
    int commands_=0;
  public:
    StateOnlyClone(const QByteArray &original,Append &out):original_(original),out_(out){}
    quint32 clone(quint32 address,int depth=0){
        if(lists_.contains(address))return lists_[address];
        if(depth>24||active_.contains(address)||address>>24!=2)throw Error("Unsupported blank map material list");
        active_.insert(address);QByteArray code;
        for(quint32 p=address&0xffffff;;p+=8){
            if(++commands_>100000)throw Error("Blank map material list exceeds budget");
            const int at=out_.geometry+int(p);const auto a=u32(original_,at),b=u32(original_,at+4),op=a>>24;
            if(op!=5&&op!=6&&op!=7)command(code,a,op==0xde?clone(b,depth+1):b);
            if(op==0xdf||(op==0xde&&(a&0x10000)))break;
        }
        active_.remove(address);return lists_[address]=out_.list(code);
    }
};
struct BrushPoint {
    QPointF grid;
    double distance, influence;
};
using BrushPolygon = QVector<BrushPoint>;
BrushPolygon clip(BrushPolygon points, double boundary, bool above, bool influence = false) {
    BrushPolygon out;
    if (points.isEmpty())
        return out;
    auto coordinate = [&](const BrushPoint &p) { return influence ? p.influence : p.distance; };
    auto prior = points.last();
    bool was = above ? coordinate(prior) >= boundary : coordinate(prior) <= boundary;
    for (const auto &p : points) {
        const bool inside = above ? coordinate(p) >= boundary : coordinate(p) <= boundary;
        if (inside != was) {
            const double f = (boundary - coordinate(prior)) / (coordinate(p) - coordinate(prior));
            out << BrushPoint{prior.grid + (p.grid - prior.grid) * f,
                              prior.distance + (p.distance - prior.distance) * f,
                              prior.influence + (p.influence - prior.influence) * f};
        }
        if (inside)
            out << p;
        prior = p;
        was = inside;
    }
    return out;
}
// Use the original rendered land surface, including its authored slopes. A
// coarse spatial index avoids testing every map triangle for every brush vertex.
class Surface {
    QVector<FieldTriangle> triangles_;
    QVector<QVector<int>> bins_ = QVector<QVector<int>>(1024);
    QRectF bounds_;
    const FieldMapSource &source_;
    int cell(double p, double start, double size) const {
        return std::clamp(int((p - start) / size * 32), 0, 31);
    }

  public:
    Surface(const FieldMapSource &s, const FieldBorders *borders = nullptr)
        : triangles_(s.field.surface()), bounds_(s.map.bounds), source_(s) {
        if (borders)
            triangles_.removeIf([&](const FieldTriangle &t) { return borders->removes(t); });
        for (int i = 0; i < triangles_.size(); ++i) {
            const auto &t = triangles_[i].points;
            const int x0 = cell(std::min({t[0].x(), t[1].x(), t[2].x()}), bounds_.left(),
                                bounds_.width()),
                      x1 = cell(std::max({t[0].x(), t[1].x(), t[2].x()}), bounds_.left(),
                                bounds_.width()),
                      z0 = cell(std::min({t[0].z(), t[1].z(), t[2].z()}), bounds_.top(),
                                bounds_.height()),
                      z1 = cell(std::max({t[0].z(), t[1].z(), t[2].z()}), bounds_.top(),
                                bounds_.height());
            for (int z = z0; z <= z1; ++z)
                for (int x = x0; x <= x1; ++x)
                    bins_[z * 32 + x] << i;
        }
    }
    double height(QPointF p) const {
        double result = -1e9;
        const int x = cell(p.x(), bounds_.left(), bounds_.width()),
                  z = cell(p.y(), bounds_.top(), bounds_.height());
        for (int i : bins_[z * 32 + x]) {
            const auto &t = triangles_[i].points;
            const double ax = t[1].x() - t[0].x(), az = t[1].z() - t[0].z(),
                         bx = t[2].x() - t[0].x(), bz = t[2].z() - t[0].z(), px = p.x() - t[0].x(),
                         pz = p.y() - t[0].z(), det = ax * bz - bx * az;
            if (std::abs(det) < 1e-9)
                continue;
            const double a = (px * bz - bx * pz) / det, b = (ax * pz - px * az) / det;
            if (a >= -1e-5 && b >= -1e-5 && a + b <= 1.00001)
                result = std::max(result,
                                  t[0].y() + a * (t[1].y() - t[0].y()) + b * (t[2].y() - t[0].y()));
        }
        return result == -1e9 ? heightAt(source_, p) : result;
    }
};
QVector<QVector3D> mountainSummits(const FieldMapSource &source, const Surface &ground, int type) {
    if (type != 7 && type != 14)
        return {};
    struct Vertex {
        QVector3D point;
        bool higher = false, lower = false;
    };
    QMap<std::tuple<float, float, float>, Vertex> vertices;
    for (const auto &t : source.terrainFaces) {
        if (t.terrain != type)
            continue;
        for (const auto &p : t.points) {
            auto &v = vertices[{p.x(), p.y(), p.z()}];
            v.point = p;
            for (const auto &q : t.points) {
                v.higher |= q.y() > p.y() + .0001f;
                v.lower |= q.y() < p.y() - .05f;
            }
        }
    }
    QVector<QVector3D> result;
    const auto b = source.map.bounds;
    for (const auto &v : vertices) {
        if (v.higher || !v.lower)
            continue;
        const auto p = v.point;
        const double height = p.y() - ground.height({p.x(), p.z()});
        if (height > .1)
            result << QVector3D(float((p.x() - b.left()) * 256 / b.width()), float(height),
                                float((p.z() - b.top()) * 256 / b.height()));
    }
    return result;
}
QVector<QVector3D> mountainRidgeHints(const FieldMapSource &source, const Surface &ground,
                                      int type) {
    if (type != 7 && type != 14)
        return {};
    struct Node {
        QVector3D point;
        QVector<QVector3D> neighbors;
    };
    QMap<std::tuple<int, int, int>, Node> nodes;
    auto key = [](QVector3D p) {
        return std::tuple<int, int, int>{int(std::lround(p.x() * 64.)),
                                         int(std::lround(p.y() * 64.)),
                                         int(std::lround(p.z() * 64.))};
    };
    for (const auto &t : source.terrainFaces) {
        if (t.terrain != type)
            continue;
        for (int i = 0; i < 3; ++i) {
            auto &n = nodes[key(t.points[i])];
            n.point = t.points[i];
            for (int j = 0; j < 3; ++j)
                if (i != j)
                    n.neighbors << t.points[j];
        }
    }
    const auto b = source.map.bounds;
    QVector<QVector3D> result;
    for (const auto &n : nodes) {
        const auto p = n.point;
        const double h = p.y() - ground.height({p.x(), p.z()});
        if (h <= .25)
            continue;
        bool hasHigher = false;
        QVector<QPointF> lowerDirs;
        for (const auto &q : n.neighbors) {
            if (q.y() > p.y() + .02f)
                hasHigher = true;
            if (q.y() < p.y() - .10f) {
                const double dx = q.x() - p.x(), dz = q.z() - p.z(), len = std::hypot(dx, dz);
                if (len > 1e-4)
                    lowerDirs << QPointF(dx / len, dz / len);
            }
        }
        // Only non-summit crest vertices that fall off steeply on two opposing
        // sides belong to a descending ridge spine (strict summits are handled
        // separately by mountainSummits).
        if (!hasHigher || lowerDirs.size() < 2)
            continue;
        bool opposing = false;
        for (int i = 0; i < lowerDirs.size() && !opposing; ++i)
            for (int j = i + 1; j < lowerDirs.size(); ++j)
                if (QPointF::dotProduct(lowerDirs[i], lowerDirs[j]) < -0.35) {
                    opposing = true;
                    break;
                }
        if (opposing)
            result << QVector3D(float((p.x() - b.left()) * 256 / b.width()), float(h),
                                float((p.z() - b.top()) * 256 / b.height()));
    }
    // Highest ridge vertices take priority during FieldMountain's proximity deduplication.
    std::sort(result.begin(), result.end(),
              [](const QVector3D &a, const QVector3D &b) { return a.y() > b.y(); });
    return result;
}
QByteArray textureBytes(const QImage &image) {
    const int w = image.width(), h = image.height();
    if (w < 1 || h < 1 || (w & (w - 1)) || w * h > 2048)
        throw Error("Invalid map brush texture dimensions");
    QByteArray out(w * h * 2, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const auto c = image.pixelColor(x, y);
            // Decode/re-encode an RGBA16 texel without losing a level to truncation.
            put16(out, (y * w + x) * 2,
                  quint16(((c.red() * 31 + 127) / 255 << 11) | ((c.green() * 31 + 127) / 255 << 6) |
                          ((c.blue() * 31 + 127) / 255 << 1) | (c.alpha() >= 128)));
        }
    return out;
}
struct PaintVertex {
    QVector3D p, normal;
    QPointF uv;
    quint8 alpha;
};
using PaintTriangle = std::array<PaintVertex, 3>;
struct BridgeSpan {
    FieldSpan span;
    double deck;
    QVector<int> cells;
};
QVector<BridgeSpan> bridgeSpans(const FieldMapSource &source, const FieldChanges &change,
                                const Surface &surface, int type) {
    QVector<BridgeSpan> result;
    QByteArray visited(65536, 0);
    const QSizeF cell(source.map.bounds.width() / 256, source.map.bounds.height() / 256);
    for (int start = 0; start < 65536; ++start) {
        if (visited[start] || u8(change.paint, start) != type)
            continue;
        QVector<int> cells{start};
        QVector<QPointF> points;
        bool changed = false;
        double deck = -1e9;
        visited[start] = 1;
        for (int i = 0; i < cells.size(); ++i) {
            const int at = cells[i];
            const auto p = source.map.bounds.topLeft() +
                           QPointF((at % 256 + .5) * cell.width(), (at / 256 + .5) * cell.height());
            points << p;
            deck = std::max(deck, surface.height(p));
            changed |= u8(source.visualTerrain, at) != type;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int x = at % 256 + dx, y = at / 256 + dy;
                    if (x < 0 || x >= 256 || y < 0 || y >= 256)
                        continue;
                    const int next = y * 256 + x;
                    if (!visited[next] && u8(change.paint, next) == type) {
                        visited[next] = 1;
                        cells << next;
                    }
                }
        }
        if (changed)
            result << BridgeSpan{FieldSpan(points, cell), deck + .03125, cells};
    }
    return result;
}
QVector<PaintTriangle> bridgeMesh(const QVector<BridgeSpan> &spans, const FieldBrush &brush) {
    QVector<PaintTriangle> result;
    for (const auto &span : spans)
        for (const auto &face : brush.bridge) {
            PaintTriangle out;
            for (int n = 0; n < 3; ++n) {
                const auto &v = face[n];
                const auto p = span.span.world({v.point.x(), v.point.z()});
                out[n] = {
                    {float(p.x()), float(span.deck + v.point.y() * span.span.width), float(p.y())},
                    {},
                    v.uv,
                    255};
            }
            const auto normal =
                QVector3D::crossProduct(out[1].p - out[0].p, out[2].p - out[0].p).normalized();
            for (auto &v : out)
                v.normal = normal;
            result << out;
        }
    return result;
}
QVector<PaintTriangle> mesh(const FieldBrushShape &shape, const FieldBrush &brush,
                            const Surface &surface, bool border,
                            const QVector<QPointF> &peakPositions) {
    QVector<PaintTriangle> result;
    if (shape.cells.isEmpty())
        return result;
    const int step = shape.road() ? 1 : 2;
    const bool hasBorder = !brush.border.isNull() && shape.forest();
    const auto &texture = border ? brush.border : brush.texture;
    auto vertex = [&](const BrushPoint &p) {
        const auto world = shape.world(p.grid);
        const double lift = shape.rise(p.grid);
        auto height = [&](QPointF xy) { return surface.height(xy) + shape.rise(shape.grid(xy)); };
        constexpr double offset = .12;
        QVector3D normal(
            float(height(world - QPointF(offset, 0)) - height(world + QPointF(offset, 0))),
            float(2 * offset),
            float(height(world - QPointF(0, offset)) - height(world + QPointF(0, offset))));
        normal.normalize();
        QPointF uv(world.x() * brush.densityS, world.y() * brush.densityT);
        if (shape.mountain()) {
            const auto rock = shape.mountainUv(p.grid);
            uv = {-.5 + texture.width() * rock.x(),
                  -.5 + texture.height() * (p.distance < 1e-7 ? 0 : rock.y())};
        } else if (border)
            uv = {(world.x() + world.y()) * 48,
                  -.5 + texture.height() * std::clamp(p.distance / shape.edgeWidth(), 0., 1.)};
        else if (shape.road()) {
            const auto road = shape.roadUv(p.grid);
            uv = {-.5 + texture.width() * road.x(), road.y() * brush.densityT};
        }
        return PaintVertex{
            {float(world.x()), float(surface.height(world) + lift + .03125), float(world.y())},
            normal,
            uv,
            // Raised regions are rebuilt through their complete outline. Both
            // coverage and edge feathering must be bypassed: interpolated rim
            // vertices can fall just outside the coverage mask, which would
            // erase the dark native foot and leave translucent triangle teeth.
            quint8(shape.mountain() || shape.forest()
                       ? 255
                       : std::round(shape.opacity(p.grid) * shape.edgeOpacity(p.grid) * 255))};
    };
    auto polygon = [&](BrushPolygon poly) {
        poly = clip(poly, 0, true, true);
        poly = clip(poly, 0, true);
        if (hasBorder)
            poly = clip(poly, shape.edgeWidth(), !border);
        QVector<BrushPolygon> triangles;
        for (int n = 1; n + 1 < poly.size(); ++n)
            triangles << BrushPolygon{poly[0], poly[n], poly[n + 1]};
        QRectF envelope;
        if (!poly.isEmpty()) {
            double x0 = poly[0].grid.x(), x1 = x0, z0 = poly[0].grid.y(), z1 = z0;
            for (const auto &p : poly) {
                x0 = std::min(x0, p.grid.x());
                x1 = std::max(x1, p.grid.x());
                z0 = std::min(z0, p.grid.y());
                z1 = std::max(z1, p.grid.y());
            }
            envelope = QRectF(QPointF(x0, z0), QPointF(x1, z1)).adjusted(-1e-7, -1e-7, 1e-7, 1e-7);
        }
        // A summit/ridge must be real vertices, not heights sampled only
        // at neighbouring grid corners. Split both sides when it lies on an edge.
        for (auto p : peakPositions) {
            if (!envelope.contains(p))
                continue;
            QVector<BrushPolygon> split;
            for (const auto &t : triangles) {
                const auto a = t[1].grid - t[0].grid, b = t[2].grid - t[0].grid, q = p - t[0].grid;
                const double det = a.x() * b.y() - a.y() * b.x();
                if (std::abs(det) < 1e-7)
                    continue;
                const double u = (q.x() * b.y() - q.y() * b.x()) / det,
                             v = (a.x() * q.y() - a.y() * q.x()) / det;
                const bool atVertex =
                    std::any_of(t.begin(), t.end(), [&](const BrushPoint &vertex) {
                        return std::hypot(vertex.grid.x() - p.x(), vertex.grid.y() - p.y()) < 1e-6;
                    });
                if (atVertex || u < -1e-7 || v < -1e-7 || u + v > 1.0000001) {
                    split << t;
                    continue;
                }
                const BrushPoint peak{p, shape.distance(p), shape.influence(p)};
                for (int i = 0; i < 3; ++i)
                    split << BrushPolygon{t[i], t[(i + 1) % 3], peak};
            }
            triangles = std::move(split);
        }
        for (const auto &triangle : triangles) {
            const auto a = triangle[1].grid - triangle[0].grid,
                       b = triangle[2].grid - triangle[0].grid;
            if (std::abs(a.x() * b.y() - a.y() * b.x()) < 1e-7)
                continue;
            PaintTriangle t{vertex(triangle[0]), vertex(triangle[1]), vertex(triangle[2])};
            if (shape.mountain())
                for (int i = 1; i < 3; ++i) {
                    const double period = texture.width() * 2.;
                    t[i].uv.rx() += std::round((t[0].uv.x() - t[i].uv.x()) / period) * period;
                }
            if (t[0].alpha || t[1].alpha || t[2].alpha)
                result << t;
        }
    };
    auto patch = [&](int x, int z, int width) {
        const QPointF a(x, z), b(x, z + width), c(x + width, z + width), d(x + width, z);
        const BrushPoint pa{a, shape.distance(a), shape.influence(a)},
            pb{b, shape.distance(b), shape.influence(b)},
            pc{c, shape.distance(c), shape.influence(c)},
            pd{d, shape.distance(d), shape.influence(d)};
        polygon({pa, pb, pc});
        polygon({pa, pc, pd});
    };
    // Small spatial blocks keep neighbouring rows in the 32-vertex RSP cache.
    // This retains the full contour resolution without storing each shared
    // vertex again on every scanline of a rebuilt native region.
    const int block = step * 4;
    for (int bz = std::max(0, shape.cells.top() / step * step);
         bz <= std::min(255, shape.cells.bottom() + 1); bz += block)
        for (int bx = std::max(0, shape.cells.left() / step * step);
             bx <= std::min(255, shape.cells.right() + 1); bx += block)
            for (int z = bz; z < bz + block && z <= std::min(255, shape.cells.bottom() + 1);
                 z += step)
                for (int x = bx; x < bx + block && x <= std::min(255, shape.cells.right() + 1);
                     x += step) {
                    // Retain tiny islands and cuts even when the coarse corners
                    // all lie on the other side of their outline.
                    const bool middle = shape.distance({double(x + 1), double(z + 1)}) > 0;
                    if (step == 2 && (shape.distance({double(x), double(z)}) > 0) != middle &&
                        (shape.distance({double(x + 2), double(z)}) > 0) != middle &&
                        (shape.distance({double(x), double(z + 2)}) > 0) != middle &&
                        (shape.distance({double(x + 2), double(z + 2)}) > 0) != middle) {
                        patch(x, z, 1);
                        patch(x + 1, z, 1);
                        patch(x, z + 1, 1);
                        patch(x + 1, z + 1, 1);
                    } else
                        patch(x, z, step);
                }
    if (shape.mountain() && !result.isEmpty()) {
        // Compute crisp ridge-aware vertex normals from area-weighted mountain
        // faces while ignoring degenerate sliver triangles along ridge splits.
        auto vkey = [](QVector3D p) -> quint64 {
            const quint64 x = quint64(quint32(int(std::lround(p.x() * 64.))) & 0x1FFFFFU);
            const quint64 y = quint64(quint32(int(std::lround(p.y() * 64.))) & 0x1FFFFFU);
            const quint64 z = quint64(quint32(int(std::lround(p.z() * 64.))) & 0x1FFFFFU);
            return (x << 42) | (y << 21) | z;
        };
        QHash<quint64, QVector<QVector3D>> faceNormals;
        QHash<quint64, QVector3D> smoothNormals;
        QVector<QVector3D> triNormals(result.size());
        QVector<float> triAreas(result.size());
        for (int i = 0; i < result.size(); ++i) {
            const auto &t = result[i];
            QVector3D n = QVector3D::crossProduct(t[1].p - t[0].p, t[2].p - t[0].p);
            if (n.y() < 0)
                n = -n;
            const float len = n.length();
            triAreas[i] = len;
            triNormals[i] = len > 1e-6f ? n / len : QVector3D(0, 1, 0);
            if (len < 1e-3f)
                continue;
            const QVector3D weighted = triNormals[i] * len;
            for (int k = 0; k < 3; ++k) {
                const quint64 key = vkey(t[k].p);
                faceNormals[key] << weighted;
                smoothNormals[key] += weighted;
            }
        }
        for (int i = 0; i < result.size(); ++i) {
            const auto &fn = triNormals[i];
            const bool sliver = triAreas[i] < 2e-3f;
            for (int k = 0; k < 3; ++k) {
                const quint64 key = vkey(result[i][k].p);
                const QVector3D smooth = smoothNormals.value(key, QVector3D(0, 1, 0));
                if (sliver) {
                    result[i][k].normal = smooth.length() > 1e-6f ? smooth.normalized() : QVector3D(0, 1, 0);
                    continue;
                }
                QVector3D sum(0, 0, 0);
                for (const auto &other : faceNormals.value(key)) {
                    const float olen = other.length();
                    if (olen > 1e-7f && QVector3D::dotProduct(other / olen, fn) > 0.25f)
                        sum += other;
                }
                QVector3D n = sum.length() > 1e-6f ? sum.normalized()
                                                   : (smooth.length() > 1e-6f ? smooth.normalized() : fn);
                if (n.y() < 0.35f) {
                    n.setY(0.35f);
                    n.normalize();
                }
                result[i][k].normal = n;
            }
        }
    }
    return result;
}
// Polygonal retail forest builder: extracts clean iso-contours at the canopy
// rim, builds a continuous perimeter arc-length quad-strip skirt down to ground
// level, and triangulates the interior canopy sharing exact rim vertices.
struct ForestContour {
    QVector<QPointF> rim;  // Grid coordinates of simplified rim loop.
    QVector<QPointF> foot; // Matching outward-projected ground foot vertices.
    bool hole = false;     // True when surrounding an interior cutout (mountain/clearing).
};
double loopSignedArea(const QVector<QPointF> &pts) {
    double a = 0;
    for (int i = 0; i < pts.size(); ++i) {
        const auto &p = pts[i], &q = pts[(i + 1) % pts.size()];
        a += p.x() * q.y() - q.x() * p.y();
    }
    return a * 0.5;
}
bool pointInLoop(QPointF pt, const QVector<QPointF> &loop) {
    bool inside = false;
    for (int i = 0, j = int(loop.size()) - 1; i < loop.size(); j = i++) {
        const auto &a = loop[i], &b = loop[j];
        if (((a.y() > pt.y()) != (b.y() > pt.y())) &&
            (pt.x() < (b.x() - a.x()) * (pt.y() - a.y()) / (b.y() - a.y()) + a.x()))
            inside = !inside;
    }
    return inside;
}
QVector<QVector<QPointF>> extractIsoLoops(const FieldBrushShape &shape, double iso) {
    if (shape.cells.isEmpty())
        return {};
    const int gx0 = std::max(0, shape.cells.left() - 2) - 1;
    const int gz0 = std::max(0, shape.cells.top() - 2) - 1;
    const int gx1 = std::min(256, shape.cells.right() + 3) + 1;
    const int gz1 = std::min(256, shape.cells.bottom() + 3) + 1;
    if (gx1 <= gx0 || gz1 <= gz0)
        return {};
    const int w = gx1 - gx0 + 1, h = gz1 - gz0 + 1;
    const double cell = std::max(0.01, shape.cellSize());
    QVector<double> dist(w * h, -1e6);
    QVector<double> distToWide(w * h, 1e6);
    for (int z = 0; z < h; ++z) {
        const int gz = gz0 + z;
        for (int x = 0; x < w; ++x) {
            const int gx = gx0 + x;
            if (gx >= 0 && gx <= 256 && gz >= 0 && gz <= 256) {
                const double d = shape.distance({double(gx), double(gz)});
                dist[z * w + x] = d;
                if (d >= iso)
                    distToWide[z * w + x] = 0.0;
            }
        }
    }
    // Measure distance to the standard wide-forest canopy so narrow groves,
    // thin native arms, and protruding brush lobes get a proportional skirt
    // instead of vanishing when narrower than the map's retail skirt width.
    constexpr double diag = 1.41421356;
    for (int z = 1; z < h - 1; ++z)
        for (int x = 1; x < w - 1; ++x) {
            const int i = z * w + x;
            distToWide[i] = std::min({distToWide[i], distToWide[i - 1] + 1.0,
                                      distToWide[i - w] + 1.0, distToWide[i - w - 1] + diag,
                                      distToWide[i - w + 1] + diag});
        }
    for (int z = h - 2; z > 0; --z)
        for (int x = w - 2; x > 0; --x) {
            const int i = z * w + x;
            distToWide[i] = std::min({distToWide[i], distToWide[i + 1] + 1.0,
                                      distToWide[i + w] + 1.0, distToWide[i + w - 1] + diag,
                                      distToWide[i + w + 1] + diag});
        }
    QVector<quint8> narrow(w * h, 0);
    for (int i = 0; i < w * h; ++i)
        if (dist[i] > 0.0 && dist[i] < iso && distToWide[i] * cell + 1.42 * dist[i] > 1.45 * iso)
            narrow[i] = 1;
    // Measure local thickness within each narrow feature so thin arms, groves,
    // and protruding brush lobes get a proportional skirt without being pulled
    // upward by thicker regions elsewhere in the same forest.
    const int rad = std::clamp(int(std::ceil(iso / cell * 0.5)), 2, 5);
    QVector<double> horizMax(w * h, 0.0), localMax(w * h, 0.0);
    for (int z = 0; z < h; ++z)
        for (int x = 0; x < w; ++x) {
            double best = 0.0;
            const int x0 = std::max(0, x - rad), x1 = std::min(w - 1, x + rad);
            for (int kx = x0; kx <= x1; ++kx) {
                const int ki = z * w + kx;
                if (narrow[ki])
                    best = std::max(best, dist[ki]);
            }
            horizMax[z * w + x] = best;
        }
    for (int z = 0; z < h; ++z)
        for (int x = 0; x < w; ++x) {
            double best = 0.0;
            const int z0 = std::max(0, z - rad), z1 = std::min(h - 1, z + rad);
            for (int kz = z0; kz <= z1; ++kz)
                best = std::max(best, horizMax[kz * w + x]);
            localMax[z * w + x] = best;
        }
    QVector<double> cellEw(w * h, iso);
    for (int i = 0; i < w * h; ++i)
        if (narrow[i] && localMax[i] > 0.0)
            cellEw[i] = std::min(iso, localMax[i] * 0.50);
    // Smoothly taper skirt width across the neck where a narrow lobe meets a wide forest.
    for (int pass = 0; pass < 2; ++pass) {
        const auto prev = cellEw;
        for (int z = 1; z < h - 1; ++z)
            for (int x = 1; x < w - 1; ++x) {
                const int i = z * w + x;
                if (dist[i] <= 0.0)
                    continue;
                double sum = prev[i] * 2.0, weight = 2.0;
                for (int off : {-1, 1, -w, w}) {
                    if (dist[i + off] > 0.0) {
                        sum += prev[i + off];
                        weight += 1.0;
                    }
                }
                cellEw[i] = std::min(iso, sum / weight);
            }
    }
    QVector<double> field(w * h);
    for (int z = 0; z < h; ++z) {
        const int gz = gz0 + z;
        for (int x = 0; x < w; ++x) {
            const int gx = gx0 + x;
            // Pad outside [0, 256] with a strong negative sentinel so open-border
            // forests touching any map edge or corner close cleanly along the grid rim.
            if (gx < 0 || gx > 256 || gz < 0 || gz > 256)
                field[z * w + x] = -1e6;
            else
                field[z * w + x] = dist[z * w + x] - cellEw[z * w + x];
        }
    }
    auto edgePt = [&](int ex, int ez, double va, double vb, int dx, int dz) {
        const double denom = vb - va;
        const double t = std::abs(denom) > 1e-9 ? std::clamp(-va / denom, 0.01, 0.99) : 0.5;
        return QPointF(std::clamp(gx0 + ex + dx * t, 0.0, 256.0),
                       std::clamp(gz0 + ez + dz * t, 0.0, 256.0));
    };
    auto pkey = [](QPointF p) {
        return std::pair<int, int>{int(std::lround(p.x() * 1024.)),
                                   int(std::lround(p.y() * 1024.))};
    };
    struct Seg {
        QPointF a, b;
    };
    QVector<Seg> segs;
    // Marching squares keeping interior (field > 0) on the left in (x, +z) coords.
    for (int z = 0; z < h - 1; ++z)
        for (int x = 0; x < w - 1; ++x) {
            const double v0 = field[z * w + x];         // TL (0,0)
            const double v1 = field[z * w + x + 1];     // TR (1,0)
            const double v2 = field[(z + 1) * w + x + 1]; // BR (1,1)
            const double v3 = field[(z + 1) * w + x];   // BL (0,1)
            const int mask = (v0 > 0 ? 1 : 0) | (v1 > 0 ? 2 : 0) | (v2 > 0 ? 4 : 0) |
                             (v3 > 0 ? 8 : 0);
            if (mask == 0 || mask == 15)
                continue;
            const QPointF top = edgePt(x, z, v0, v1, 1, 0);
            const QPointF right = edgePt(x + 1, z, v1, v2, 0, 1);
            const QPointF bottom = edgePt(x, z + 1, v3, v2, 1, 0);
            const QPointF left = edgePt(x, z, v0, v3, 0, 1);
            const double center = (v0 + v1 + v2 + v3) * 0.25;
            auto add = [&](QPointF a, QPointF b) {
                if (pkey(a) != pkey(b))
                    segs << Seg{a, b};
            };
            switch (mask) {
            case 1: add(left, top); break;
            case 2: add(top, right); break;
            case 3: add(left, right); break;
            case 4: add(right, bottom); break;
            case 5:
                if (center > 0) { add(left, bottom); add(right, top); }
                else { add(left, top); add(right, bottom); }
                break;
            case 6: add(top, bottom); break;
            case 7: add(left, bottom); break;
            case 8: add(bottom, left); break;
            case 9: add(bottom, top); break;
            case 10:
                if (center > 0) { add(top, left); add(bottom, right); }
                else { add(top, right); add(bottom, left); }
                break;
            case 11: add(bottom, right); break;
            case 12: add(right, left); break;
            case 13: add(right, top); break;
            case 14: add(top, left); break;
            }
        }
    QMap<std::pair<int, int>, QVector<int>> outgoing;
    for (int i = 0; i < segs.size(); ++i)
        outgoing[pkey(segs[i].a)] << i;
    QVector<bool> used(segs.size(), false);
    QVector<QVector<QPointF>> loops;
    for (int start = 0; start < segs.size(); ++start) {
        if (used[start])
            continue;
        QVector<QPointF> loop;
        int cur = start;
        const auto startKey = pkey(segs[start].a);
        while (cur >= 0 && !used[cur]) {
            used[cur] = true;
            loop << segs[cur].a;
            const auto nextKey = pkey(segs[cur].b);
            if (nextKey == startKey)
                break;
            int next = -1;
            for (int cand : outgoing.value(nextKey))
                if (!used[cand]) {
                    next = cand;
                    break;
                }
            cur = next;
        }
        if (loop.size() >= 3 && std::abs(loopSignedArea(loop)) > 0.25)
            loops << loop;
    }
    return loops;
}
QVector<QPointF> simplifyClosedLoop(const QVector<QPointF> &loop, double tolerance,
                                    double maxStepGrid) {
    if (loop.size() <= 4)
        return loop;
    // Split closed loop into two halves between farthest points, run Douglas-Peucker,
    // and cap maximum edge length so terrain curvature stays faithful.
    int pivot = 0;
    double farDist = -1;
    for (int i = 1; i < loop.size(); ++i) {
        const auto d = loop[i] - loop[0];
        const double dist = d.x() * d.x() + d.y() * d.y();
        if (dist > farDist) {
            farDist = dist;
            pivot = i;
        }
    }
    auto dp = [&](auto &self, const QVector<QPointF> &pts, int a, int b, QVector<QPointF> &out) -> void {
        const auto p0 = pts[a], p1 = pts[b], d = p1 - p0;
        const double len = std::hypot(d.x(), d.y());
        int bestIdx = -1;
        double bestDist = tolerance;
        for (int i = a + 1; i < b; ++i) {
            const auto q = pts[i] - p0;
            const double dist = len > 1e-9 ? std::abs(q.x() * d.y() - q.y() * d.x()) / len
                                           : std::hypot(q.x(), q.y());
            if (dist > bestDist) {
                bestDist = dist;
                bestIdx = i;
            }
        }
        if (bestIdx >= 0) {
            self(self, pts, a, bestIdx, out);
            self(self, pts, bestIdx, b, out);
        } else if (len > maxStepGrid && b - a > 1) {
            const int mid = (a + b) / 2;
            self(self, pts, a, mid, out);
            self(self, pts, mid, b, out);
        } else {
            out << pts[a];
        }
    };
    QVector<QPointF> firstHalf, secondHalf, out;
    for (int i = 0; i <= pivot; ++i)
        firstHalf << loop[i];
    for (int i = pivot; i < loop.size(); ++i)
        secondHalf << loop[i];
    secondHalf << loop[0];
    dp(dp, firstHalf, 0, int(firstHalf.size()) - 1, out);
    dp(dp, secondHalf, 0, int(secondHalf.size()) - 1, out);
    return out.size() >= 3 ? out : loop;
}
QVector<std::array<QPointF, 3>> triangulatePolygonWithHoles(
    QVector<QPointF> outer, QVector<QVector<QPointF>> holes) {
    // Ensure outer is CCW (positive area in (x, +z)) and holes are CW (negative area).
    if (loopSignedArea(outer) < 0)
        std::reverse(outer.begin(), outer.end());
    for (auto &h : holes)
        if (loopSignedArea(h) > 0)
            std::reverse(h.begin(), h.end());
    // Bridge each hole into outer by rightmost hole vertex (standard Eberly ear-clipping bridge).
    std::sort(holes.begin(), holes.end(), [](const QVector<QPointF> &a, const QVector<QPointF> &b) {
        auto maxX = [](const QVector<QPointF> &v) {
            double m = -1e9;
            for (const auto &p : v) m = std::max(m, p.x());
            return m;
        };
        return maxX(a) > maxX(b);
    });
    auto cross2 = [](QPointF a, QPointF b, QPointF c) {
        return (b.x() - a.x()) * (c.y() - a.y()) - (b.y() - a.y()) * (c.x() - a.x());
    };
    auto inTri = [&](QPointF p, QPointF a, QPointF b, QPointF c) {
        const double c1 = cross2(a, b, p), c2 = cross2(b, c, p), c3 = cross2(c, a, p);
        return c1 >= -1e-9 && c2 >= -1e-9 && c3 >= -1e-9;
    };
    for (const auto &hole : holes) {
        int hi = 0;
        for (int i = 1; i < hole.size(); ++i)
            if (hole[i].x() > hole[hi].x())
                hi = i;
        const QPointF M = hole[hi];
        double bestX = 1e18;
        int bestEdge = -1;
        QPointF I;
        for (int i = 0; i < outer.size(); ++i) {
            const auto a = outer[i], b = outer[(i + 1) % outer.size()];
            if ((a.y() > M.y()) == (b.y() > M.y()))
                continue;
            const double ix = a.x() + (M.y() - a.y()) * (b.x() - a.x()) / (b.y() - a.y());
            if (ix >= M.x() - 1e-9 && ix < bestX) {
                bestX = ix;
                bestEdge = i;
                I = {ix, M.y()};
            }
        }
        int bridge = 0;
        if (bestEdge >= 0) {
            const int i0 = bestEdge, i1 = (bestEdge + 1) % outer.size();
            bridge = outer[i0].x() >= outer[i1].x() ? i0 : i1;
            const QPointF P = outer[bridge];
            double bestAngle = 1e18;
            for (int i = 0; i < outer.size(); ++i) {
                if (i == bridge)
                    continue;
                const auto r = outer[i];
                const auto prev = outer[(i + outer.size() - 1) % outer.size()];
                const auto next = outer[(i + 1) % outer.size()];
                if (cross2(prev, r, next) >= 0)
                    continue; // only reflex vertices can block visibility
                if ((cross2(M, I, P) >= 0 && inTri(r, M, I, P)) ||
                    (cross2(M, P, I) >= 0 && inTri(r, M, P, I))) {
                    const double ang = std::abs(std::atan2(r.y() - M.y(), r.x() - M.x()));
                    if (ang < bestAngle) {
                        bestAngle = ang;
                        bridge = i;
                    }
                }
            }
        }
        QVector<QPointF> merged;
        merged.reserve(outer.size() + hole.size() + 2);
        for (int i = 0; i <= bridge; ++i)
            merged << outer[i];
        for (int i = 0; i < hole.size(); ++i)
            merged << hole[(hi + i) % hole.size()];
        merged << hole[hi] << outer[bridge];
        for (int i = bridge + 1; i < outer.size(); ++i)
            merged << outer[i];
        outer = std::move(merged);
    }
    // Ear clipping
    QVector<std::array<QPointF, 3>> tris;
    QVector<QPointF> poly = outer;
    int guard = int(poly.size()) * 6 + 64;
    while (poly.size() > 3 && --guard > 0) {
        bool clipped = false;
        const int n = int(poly.size());
        for (int i = 0; i < n; ++i) {
            const auto a = poly[(i + n - 1) % n], b = poly[i], c = poly[(i + 1) % n];
            if (cross2(a, b, c) <= 1e-9)
                continue;
            bool contains = false;
            for (int k = 0; k < n; ++k) {
                if (k == i || k == (i + n - 1) % n || k == (i + 1) % n)
                    continue;
                const auto &p = poly[k];
                if ((p - a).manhattanLength() < 1e-7 || (p - b).manhattanLength() < 1e-7 ||
                    (p - c).manhattanLength() < 1e-7)
                    continue;
                if (inTri(p, a, b, c)) {
                    contains = true;
                    break;
                }
            }
            if (!contains) {
                tris << std::array<QPointF, 3>{a, b, c};
                poly.removeAt(i);
                clipped = true;
                break;
            }
        }
        if (!clipped) {
            // Relax collinear/near-degenerate ear if numerical tie occurred.
            int best = -1;
            double bestArea = -1e18;
            for (int i = 0; i < n; ++i) {
                const double ar = cross2(poly[(i + n - 1) % n], poly[i], poly[(i + 1) % n]);
                if (ar > bestArea) {
                    bestArea = ar;
                    best = i;
                }
            }
            if (best < 0)
                break;
            if (bestArea > 1e-9)
                tris << std::array<QPointF, 3>{poly[(best + n - 1) % n], poly[best],
                                               poly[(best + 1) % n]};
            poly.removeAt(best);
        }
    }
    if (poly.size() == 3 && std::abs(cross2(poly[0], poly[1], poly[2])) > 1e-9)
        tris << std::array<QPointF, 3>{poly[0], poly[1], poly[2]};
    return tris;
}
QVector<ForestContour> buildForestContours(const FieldBrushShape &shape, const FieldBrush &) {
    const FieldBrushShape &active = shape.activeShape();
    const double ew = shape.edgeWidth();
    auto rawLoops = extractIsoLoops(active, ew);
    if (rawLoops.isEmpty())
        return {};
    const double cell = std::max(0.01, active.cellSize());
    const double maxSegGrid = std::clamp(1.6 / cell, 6.0, 20.0);
    auto projectFoot = [&](QPointF rim) {
        QPointF p = rim;
        const double rimD = std::max(active.distance(rim), cell * 0.5);
        const double maxMove = std::min(ew, rimD) * 1.25 / cell;
        for (int step = 0; step < 5; ++step) {
            const double d = active.distance(p);
            if (d <= 1e-4)
                break;
            const double eps = 0.35;
            const double gx = (active.distance({p.x() + eps, p.y()}) -
                               active.distance({p.x() - eps, p.y()})) /
                              (2. * eps);
            const double gz = (active.distance({p.x(), p.y() + eps}) -
                               active.distance({p.x(), p.y() - eps})) /
                              (2. * eps);
            const double gLen = std::hypot(gx, gz);
            if (gLen < 1e-6)
                break;
            const double stepDist = std::min(d / gLen, maxMove * 0.6);
            QPointF next(p.x() - (gx / gLen) * stepDist, p.y() - (gz / gLen) * stepDist);
            const auto delta = next - rim;
            const double dist = std::hypot(delta.x(), delta.y());
            if (dist > maxMove)
                next = rim + delta * (maxMove / dist);
            p = {std::clamp(next.x(), 0., 256.), std::clamp(next.y(), 0., 256.)};
        }
        return p;
    };
    QVector<ForestContour> contours;
    for (const auto &raw : rawLoops) {
        auto simp = simplifyClosedLoop(raw, 0.28, maxSegGrid);
        if (simp.size() < 3)
            continue;
        const double area = loopSignedArea(simp);
        if (std::abs(area) < 0.25)
            continue;
        // In (x, +z) grid coordinates, marching squares traces outer loops with
        // negative signed area and holes with positive signed area.
        ForestContour fc;
        fc.hole = area > 0;
        fc.rim = simp;
        fc.foot.reserve(simp.size());
        for (const auto &r : simp)
            fc.foot << projectFoot(r);
        // Prevent adjacent foot vertices from tangling on tight concave coves.
        for (int pass = 0; pass < 2; ++pass) {
            const auto prevFoot = fc.foot;
            const int n = int(fc.foot.size());
            for (int i = 0; i < n; ++i) {
                const auto a = fc.rim[i], b = fc.rim[(i + 1) % n];
                const auto fa = prevFoot[i], fb = prevFoot[(i + 1) % n];
                const double dot = QPointF::dotProduct(b - a, fb - fa);
                if (dot < 0) {
                    const QPointF mid = (fa + fb) * 0.5;
                    fc.foot[i] = (fa + mid) * 0.5;
                    fc.foot[(i + 1) % n] = (fb + mid) * 0.5;
                }
            }
        }
        contours << std::move(fc);
    }
    return contours;
}
QVector<PaintTriangle> forestMesh(const FieldBrushShape &shape, const FieldBrush &brush,
                                  const Surface &surface, bool border) {
    const FieldBrushShape &active = shape.activeShape();
    const auto contours = buildForestContours(shape, brush);
    if (contours.isEmpty())
        return mesh(shape, brush, surface, border, {});
    const double rimH = brush.forestRimHeight;
    auto groundY = [&](QPointF gridPt) {
        return surface.height(active.world(gridPt));
    };
    auto orientUp = [](PaintTriangle t) {
        if (QVector3D::crossProduct(t[1].p - t[0].p, t[2].p - t[0].p).y() < 0)
            std::swap(t[1], t[2]);
        return t;
    };
    QVector<PaintTriangle> result;
    if (border) {
        const double footV = brush.forestSkirtVFlipped ? brush.border.height() - 0.5 : 0.5;
        const double rimV = brush.forestSkirtVFlipped ? 0.5 : brush.border.height() - 0.5;
        const double uDensity = brush.forestSkirtUDensity;
        for (const auto &c : contours) {
            const int n = int(c.rim.size());
            QVector<QVector3D> rimPos(n), footPos(n), edgeNormals(n);
            QVector<double> arcU(n + 1, 0.);
            for (int i = 0; i < n; ++i) {
                const auto rw = shape.world(c.rim[i]), fw = shape.world(c.foot[i]);
                const double gyRim = groundY(c.rim[i]), gyFoot = groundY(c.foot[i]);
                rimPos[i] = {float(rw.x()), float(gyRim + rimH + .03125), float(rw.y())};
                footPos[i] = {float(fw.x()), float(gyFoot + .03125), float(fw.y())};
            }
            for (int i = 0; i < n; ++i) {
                const int j = (i + 1) % n;
                const double len = std::hypot(rimPos[j].x() - rimPos[i].x(),
                                              rimPos[j].z() - rimPos[i].z());
                arcU[i + 1] = arcU[i] + len * uDensity;
                QVector3D nrm = QVector3D::crossProduct(rimPos[j] - rimPos[i], footPos[i] - rimPos[i]);
                if (nrm.y() < 0)
                    nrm = -nrm;
                if (nrm.length() < 1e-6f)
                    nrm = QVector3D(0, 1, 0);
                else
                    nrm.normalize();
                // Retail forest skirts carry crisp outward-tilted directional normals.
                edgeNormals[i] = (nrm + QVector3D(0, 0.35f, 0)).normalized();
            }
            auto onSameMapBorder = [](QPointF a, QPointF b) {
                return (a.x() <= 0.02 && b.x() <= 0.02) ||
                       (a.x() >= 255.98 && b.x() >= 255.98) ||
                       (a.y() <= 0.02 && b.y() <= 0.02) ||
                       (a.y() >= 255.98 && b.y() >= 255.98);
            };
            for (int i = 0; i < n; ++i) {
                const int prev = (i + n - 1) % n, next = (i + 1) % n, next2 = (i + 2) % n;
                if (onSameMapBorder(c.rim[i], c.rim[next]))
                    continue;
                const auto ni = onSameMapBorder(c.rim[prev], c.rim[i])
                                    ? edgeNormals[i]
                                    : (edgeNormals[prev] + edgeNormals[i]).normalized();
                const auto nj = onSameMapBorder(c.rim[next], c.rim[next2])
                                    ? edgeNormals[i]
                                    : (edgeNormals[i] + edgeNormals[next]).normalized();
                const PaintVertex r0{rimPos[i], ni, {arcU[i], rimV}, 255};
                const PaintVertex r1{rimPos[next], nj, {arcU[i + 1], rimV}, 255};
                const PaintVertex f0{footPos[i], ni, {arcU[i], footV}, 255};
                const PaintVertex f1{footPos[next], nj, {arcU[i + 1], footV}, 255};
                result << orientUp({f0, r0, r1});
                result << orientUp({f0, r1, f1});
            }
        }
        return result;
    }
    // Canopy pass: group holes with their smallest enclosing outer loop, ear-clip
    // using exact shared rim vertices, and gently subdivide large interior spans
    // so the canopy domes smoothly up to forestPeakHeight.
    QVector<int> outers, holeIdx;
    for (int i = 0; i < contours.size(); ++i)
        (contours[i].hole ? holeIdx : outers) << i;
    QMap<int, QVector<QVector<QPointF>>> ownedHoles;
    for (int hi : holeIdx) {
        const QPointF sample = contours[hi].rim.first();
        int owner = -1;
        double smallestArea = 1e18;
        for (int oi : outers) {
            if (pointInLoop(sample, contours[oi].rim)) {
                const double a = std::abs(loopSignedArea(contours[oi].rim));
                if (a < smallestArea) {
                    smallestArea = a;
                    owner = oi;
                }
            }
        }
        if (owner >= 0)
            ownedHoles[owner] << contours[hi].rim;
    }
    auto rimKey = [](QPointF p) {
        return std::pair<int, int>{int(std::lround(p.x() * 1024.)),
                                   int(std::lround(p.y() * 1024.))};
    };
    QSet<std::pair<int, int>> rimSet;
    for (const auto &c : contours)
        for (const auto &r : c.rim)
            rimSet.insert(rimKey(r));
    auto canopyVertex = [&](QPointF gp) {
        const auto w = active.world(gp);
        const bool onRim = rimSet.contains(rimKey(gp));
        const double lift = onRim ? rimH : std::max(rimH, active.profile(gp));
        auto heightAtPt = [&](QPointF xy) {
            const auto g = active.grid(xy);
            return surface.height(xy) + std::max(rimH, active.profile(g));
        };
        constexpr double off = 0.25;
        QVector3D nrm(float(heightAtPt(w - QPointF(off, 0)) - heightAtPt(w + QPointF(off, 0))),
                      float(2 * off),
                      float(heightAtPt(w - QPointF(0, off)) - heightAtPt(w + QPointF(0, off))));
        nrm.normalize();
        return PaintVertex{{float(w.x()), float(surface.height(w) + lift + .03125), float(w.y())},
                           nrm,
                           {w.x() * brush.densityS, w.y() * brush.densityT},
                           255};
    };
    const double cell = std::max(0.01, active.cellSize());
    const double maxEdgeGrid = std::clamp(2.2 / cell, 8.0, 28.0);
    for (int oi : outers) {
        auto tris = triangulatePolygonWithHoles(contours[oi].rim, ownedHoles.value(oi));
        // Subdivide large interior spans for canopy doming, and also subdivide
        // spans crossing ground elevation steps so the canopy never clips below hills.
        QVector<std::array<QPointF, 3>> refined;
        refined.reserve(tris.size() * 2);
        for (const auto &tri : tris) {
            QVector<std::array<QPointF, 3>> stack{tri};
            for (int iter = 0; iter < 4 && !stack.isEmpty(); ++iter) {
                QVector<std::array<QPointF, 3>> next;
                bool splitAny = false;
                for (const auto &t : stack) {
                    const double e0 = std::hypot(t[1].x() - t[0].x(), t[1].y() - t[0].y());
                    const double e1 = std::hypot(t[2].x() - t[1].x(), t[2].y() - t[1].y());
                    const double e2 = std::hypot(t[0].x() - t[2].x(), t[0].y() - t[2].y());
                    const double maxE = std::max({e0, e1, e2});
                    const QPointF mid = (t[0] + t[1] + t[2]) / 3.0;
                    const double planeY =
                        (groundY(t[0]) + groundY(t[1]) + groundY(t[2])) / 3.0;
                    const double terrainGap = std::abs(groundY(mid) - planeY);
                    const bool needDome = maxE > maxEdgeGrid && active.distance(mid) > 0.0;
                    const bool needSlope =
                        maxE > 2.5 && terrainGap > 0.08 && active.distance(mid) > 0.0;
                    if (needDome || needSlope) {
                        next << std::array<QPointF, 3>{t[0], t[1], mid};
                        next << std::array<QPointF, 3>{t[1], t[2], mid};
                        next << std::array<QPointF, 3>{t[2], t[0], mid};
                        splitAny = true;
                        continue;
                    }
                    next << t;
                }
                stack = std::move(next);
                if (!splitAny)
                    break;
            }
            refined += stack;
        }
        for (const auto &t : refined)
            result << orientUp({canopyVertex(t[0]), canopyVertex(t[1]), canopyVertex(t[2])});
    }
    return result;
}
} // namespace
QVector<MountainPeak> fieldMountainPeaks(const FieldMapSource &source, const FieldChanges &change) {
    auto region = source.visualTerrain;
    for (int i = 0; i < region.size(); ++i)
        if (u8(change.paint, i) != 255)
            region[i] = change.paint[i];
    FieldBorders borders(source, change);
    for (const auto &t : source.terrainFaces)
        if (t.terrain == 7 || t.terrain == 14)
            borders.removed[t.owner].insert(t.face);
    const Surface ground(source, &borders);
    QVector<MountainPeak> result;
    for (int type : {7, 14}) {
        const FieldBrushShape shape(region, type, source.map.bounds, {},
                                    mountainSummits(source, ground, type), {}, {},
                                    mountainRidgeHints(source, ground, type));
        for (const auto &p : shape.peaks()) {
            MountainPeak peak{{p.x(), p.z()}, type, p.y(), p.y(), {p.x(), p.z()}};
            for (const auto &edit : change.peaks)
                if (edit.sameIdentity(peak)) {
                    peak.position = edit.position;
                    peak.height = edit.height;
                    peak.removed = edit.removed;
                }
            if (!peak.removed)
                result << peak;
        }
    }
    for (const auto &edit : change.peaks)
        if (edit.addedId && !edit.removed) {
            auto peak = edit;
            peak.defaultHeight = 1.6;
            result << peak;
        }
    return result;
}
QByteArray editFieldHeight(const FieldMapSource &source, const FieldChanges &change,
                           int memberIndex) {
    if (memberIndex < 1 || memberIndex >= source.geometry.size())
        return {};
    const auto &original = source.geometry[memberIndex].data;
    const FieldBorders borders(source, change);
    const Surface surface(source, &borders);
    QMap<int, std::shared_ptr<FieldBrushShape>> shapes;
    for (int type : {5, 7, 13, 14})
        if (borders.change.paint.contains(char(type))) {
            ForestProfile fp;
            if (type == 5 || type == 13) {
                const auto fb =
                    source.field.terrainBrush(type, source.terrain[0].data, source.map.bounds);
                if (!fb.border.isNull())
                    fp = {fb.forestSkirtWidth, fb.forestRimHeight, fb.forestPeakHeight};
            }
            shapes[type] = std::make_shared<FieldBrushShape>(
                borders.change.paint, type, source.map.bounds, borders.native,
                mountainSummits(source, surface, type), change.peaks, fp,
                mountainRidgeHints(source, surface, type));
        }
    const bool bridges = change.paint.contains(char(2)) || change.paint.contains(char(10));
    if (shapes.isEmpty() && borders.removed.isEmpty() && !bridges)
        return original;
    const int w = u16(original, 0), h = u16(original, 2);
    if (w < 2 || h < 2 || w > 256 || h > 256 || original.size() < 28 + h * 2)
        throw Error("Unsupported field height grid");
    QVector<BridgeSpan> spans;
    if (bridges)
        for (int type : {2, 10})
            spans += bridgeSpans(source, change, surface, type);
    const double stepX = (real(original, 8) - real(original, 4)) / (w - 1),
                 stepZ = (real(original, 24) - real(original, 20)) / (h - 1);
    const double minY = real(original, 12), oldMax = real(original, 16);
    if (oldMax < minY || real(original, 8) <= real(original, 4) ||
        real(original, 24) <= real(original, 20))
        throw Error("Invalid field height bounds");
    double maxY = oldMax;
    QVector<double> values(w * h);
    bool changed = false;
    for (int z = 0; z < h; ++z)
        for (int x = 0; x < w; ++x) {
            const QPointF p(
                real(original, 4) + x * (real(original, 8) - real(original, 4)) / (w - 1),
                real(original, 20) + z * (real(original, 24) - real(original, 20)) / (h - 1));
            double base = minY + (oldMax - minY) * heightSample(original, x, z) / 65279.;
            const int gx =
                          int((p.x() - source.map.bounds.left()) * 256 / source.map.bounds.width()),
                      gz =
                          int((p.y() - source.map.bounds.top()) * 256 / source.map.bounds.height());
            if (gx >= 0 && gx < 256 && gz >= 0 && gz < 256 && borders.replaced[gz * 256 + gx]) {
                base = surface.height(p);
                changed = true;
            }
            double value = base;
            // Narrow bridges may fall entirely between movement-height samples.
            // Include their surrounding interpolation corners, not just sample
            // centres that happen to land in a painted gameplay cell.
            for (const auto &bridge : spans) {
                const auto &span = bridge.span;
                const double a = std::abs(FieldSpan::dot(p - span.center, span.along)),
                             b = std::abs(FieldSpan::dot(p - span.center, span.across));
                if (a <= span.length / 2 + std::abs(span.along.x()) * stepX +
                             std::abs(span.along.y()) * stepZ &&
                    b <= span.width / 2 + std::abs(span.across.x()) * stepX +
                             std::abs(span.across.y()) * stepZ) {
                    value = std::max(value, bridge.deck);
                    changed = true;
                }
            }
            for (const auto &shape : shapes) {
                // Native foliage is above its walk surface; its movement grid
                // follows roughly half of the canopy rise. Rock uses the visible
                // surface, including when it is painted over existing foliage.
                const double rise = shape->rise(shape->grid(p));
                if (rise > 0) {
                    value =
                        std::max(value, shape->forest() ? base + rise * .5
                                                        : std::max(base, surface.height(p)) + rise);
                    changed = true;
                }
            }
            values[z * w + x] = value;
            maxY = std::max(maxY, value);
        }
    if (!changed)
        return original;
    // Keep the existing scale whenever possible, preserving untouched samples
    // exactly. When a new summit exceeds it, the complete grid is requantized.
    QByteArray out = original.left(28);
    putReal(out, 16, maxY);
    maxY = real(out, 16);
    out.resize(28 + h * 2);
    for (int z = 0; z < h; ++z) {
        const int offset = (int(out.size()) - 28) / 2;
        if (offset > 65535)
            throw Error("Edited height grid exceeds row offset range");
        put16(out, 28 + z * 2, quint16(offset));
        QVector<quint16> row;
        for (int x = 0; x < w; ++x)
            row << quint16(std::clamp(
                std::round((values[z * w + x] - minY) / (maxY - minY) * 65279.), 0., 65279.));
        for (int x = 0; x < w;) {
            int n = 1;
            while (x + n < w && n < 255 && row[x + n] == row[x])
                ++n;
            auto half = [&](quint16 v) {
                const int at = int(out.size());
                out.resize(at + 2);
                put16(out, at, v);
            };
            if (n >= 3) {
                half(quint16(0xff00 | n));
                half(row[x]);
            } else
                for (int i = 0; i < n; ++i)
                    half(row[x]);
            x += n;
        }
    }
    return out;
}
QByteArray blankFieldHeight(const FieldMapSource &source) {
    auto out=source.geometry[1].data.first(28);
    const int width=u16(out,0),height=u16(out,2);
    if(width<2||width>256||height<2||height>256)throw Error("Unsupported blank map height grid");
    putReal(out,12,0);putReal(out,16,1);
    out+=QByteArray(height*2,0);
    for(int y=0;y<height;++y){put16(out,28+y*2,quint16((out.size()-28)/2));
        for(int x=0;x<width;){const int count=std::min(255,width-x),at=out.size();
            out+=QByteArray(4,0);put16(out,at,0xff00|count);x+=count;}}
    return out;
}
QByteArray blankFieldModel(const FieldMapSource &source,const FieldBrush &brush,const QVector<int> &sites) {
    if(brush.texture.isNull()||brush.texture.width()>64||brush.texture.height()>64||brush.texture.width()*brush.texture.height()>2048)
        throw Error("The plain terrain texture is unavailable for a blank map");
    const auto &original=source.geometry[0].data;
    Append out{original,int((u32(original,48)+15)&~15u)};
    const auto texture=brush.texture.convertToFormat(QImage::Format_RGBA8888);
    const int width=texture.width(),height=texture.height(),line=(width*2+7)/8;
    if((width&(width-1))||(height&(height-1)))throw Error("The plain terrain texture must have power-of-two dimensions");
    const int maskS=int(std::log2(width)),maskT=int(std::log2(height));
    QByteArray texels(width*height*2,0);
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){const auto c=texture.pixelColor(x,y);
        put16(texels,(y*width+x)*2,quint16((c.red()>>3)<<11|(c.green()>>3)<<6|(c.blue()>>3)<<1|1));}
    QByteArray matrix(64,0);for(int n=0;n<3;++n)putFixed(matrix,n*5,1./64);putFixed(matrix,15,1);
    QByteArray dl;command(dl,0xe7000000,0);command(dl,0xda380003,out.add(matrix,16));
    command(dl,0xe3000a01,0);command(dl,0xe3001001,0);command(dl,0xfc127e24,0xfffff9fc);
    command(dl,0xfa000000,0xffffffff);command(dl,0xe200001c,0x00552078);
    command(dl,0xd9000000,0x00020405);command(dl,0xd7000002,0xffffffff);
    command(dl,0xe3001201,brush.filtered?0x2000:0);command(dl,0xfd100000,out.add(texels,8));
    command(dl,0xf5100000,0x07000000);command(dl,0xe6000000,0);
    command(dl,0xf3000000,0x07000000|(quint32(width*height-1)<<12)|quint32((2048+line-1)/line));
    command(dl,0xe7000000,0);command(dl,0xf5100000|(quint32(line)<<9),(quint32(maskT)<<14)|(quint32(maskS)<<4));
    command(dl,0xf2000000,quint32((width-1)*4)<<12|quint32((height-1)*4));
    const auto bounds=source.map.bounds;QByteArray vertices(64,0);
    const std::array<QPointF,4> corners{bounds.topLeft(),bounds.topRight(),bounds.bottomLeft(),bounds.bottomRight()};
    for(int i=0;i<4;++i){put16(vertices,i*16,quint16(qint16(std::round(corners[i].x()*64))));
        put16(vertices,i*16+4,quint16(qint16(std::round(corners[i].y()*64))));
        put16(vertices,i*16+8,i%2?width*32*8:0);put16(vertices,i*16+10,i/2?height*32*8:0);
        put8(vertices,i*16+13,127);put8(vertices,i*16+15,255);}
    command(dl,0x01004008,out.add(vertices,16));command(dl,0x06000402,0x00020406);command(dl,0xdf000000,0);
    QByteArray program;
    const auto groups=source.field.siteGroups();const auto transforms=source.field.drawTransforms();
    QMap<int,int> selected;for(int i=0;i<sites.size();++i){
        if(!groups.contains(sites[i]+1))throw Error("A starting base has no separate building artwork in this map");
        selected[groups[sites[i]+1]]=i;
    }
    constexpr int widths[]{0,1,1,1,1,1,1,1,0,0,3,3,1,1,0,1,1,1,2,2,3,1,2,2,3,2};
    QSet<int> moved;
    StateOnlyClone stateOnly(original,out);
    for(quint32 at=u32(original,0);;){
        const int instructionAt=int(at);const int op=int(u32(original,at));at+=4;if(!op)break;
        if(op>25)throw Error("Unsupported starting base drawing program");
        std::array<quint32,3> args{};for(int i=0;i<widths[op];++i){args[i]=u32(original,at);at+=4;}
        if(op==25){
            if(args[0]!=0)continue;
            const int index=sites.indexOf(int(args[1])-1);if(index<0)continue;args[1]=index+1;
        }
        if(op==1||op==19||op==23)args[0]=stateOnly.clone(args[0]);
        if(op==18||op==20||op==22||op==24){
            const int group=int(args[1]);if(!selected.contains(group)){
                args[0]=stateOnly.clone(args[0]);
                word(program,op);for(int i=0;i<widths[op];++i)word(program,args[i]);continue;
            }
            const int site=sites[selected[group]];const auto point=source.map.points[site];
            const QVector3D shift(0,float(-heightAt(source,point)),0);
            BuildingClone clone(original,out,shift);auto list=clone.clone(args[0]);
            const auto state=transforms.value(instructionAt);if(state.size()!=128)throw Error("Missing starting base transform");
            auto siteMatrix=state.left(64);putFixed(siteMatrix,13,fixed(siteMatrix,13)+shift.y());
            QByteArray wrapper;auto transform=out.add(siteMatrix,16);out.unwrap(transform,list);
            command(wrapper,0xda380003,transform);command(wrapper,0xde000000,list);
            command(wrapper,0xda380003,out.add(state.mid(64),16));command(wrapper,0xdf000000,0);
            args[0]=out.list(wrapper);
            if(!moved.contains(group)){
                const int box=int(u32(original,8))+group*96;
                for(int vertex=0;vertex<8;++vertex)putReal(out.bytes,box+vertex*12+4,real(original,box+vertex*12+4)+shift.y());
                moved.insert(group);
            }
        }
        word(program,op);for(int i=0;i<widths[op];++i)word(program,args[i]);
    }
    word(program,1);word(program,out.list(dl));word(program,0);
    return out.finish(out.add(program,4,2));
}
QByteArray editFieldModel(const FieldMapSource &source, const FieldChanges &change,
                          const QMap<int, FieldBrush> &tiles, const QVector<CityAsset> &city) {
    const auto &original = source.geometry[0].data;
    const FieldBorders borders(source, change);
    Append out{original, int((u32(original, 48) + 15) & ~15u)};
    const auto groups = source.field.siteGroups();
    QMap<int, QVector3D> movement;
    auto elevated = source;
    elevated.geometry[1].data = editFieldHeight(source, change);
    // A building on newly raised ground must rise too, even if its X/Z marker
    // was not dragged during this stroke.
    for (auto it = groups.begin(); it != groups.end(); ++it) {
        const int row = it.key() - 1;
        if (row < 0 || row >= source.map.points.size())
            continue;
        const auto from = source.map.points[row], to = change.sites.value(row, from);
        const auto delta = to - from;
        const QVector3D shift(float(delta.x()),
                              float(heightAt(elevated, to) - heightAt(source, from)),
                              float(delta.y()));
        if (shift.length() > .00001)
            movement[it.value()] = shift;
    }
    for (auto it = change.sites.begin(); it != change.sites.end(); ++it)
        if (!groups.contains(it.key() + 1))
            throw Error("Town has no verified drawing group");
    constexpr int widths[] = {0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 3, 3, 1,
                              1, 0, 1, 1, 1, 2, 2, 3, 1, 2, 2, 3, 2};
    QByteArray program;
    QMap<int, std::shared_ptr<BuildingClone>> clones;
    const auto transforms = source.field.drawTransforms();
    for (quint32 at = u32(original, 0);;) {
        const int instructionAt = int(at);
        const auto op = u32(original, at);
        at += 4;
        if (!op)
            break;
        if (op > 25)
            throw Error("Unsupported field program");
        word(program, op);
        std::array<quint32, 3> args{};
        for (int n = 0; n < widths[op]; ++n) {
            args[n] = u32(original, at);
            at += 4;
        }
        if (borders.removed.contains(instructionAt)) {
            TerrainClone clone(original, out, *borders.removed.constFind(instructionAt));
            args[0] = clone.clone(args[0]);
        }
        if (op == 18 || op == 20 || op == 22 || op == 24) {
            const int group = int(args[1]);
            if (movement.contains(group)) {
                if (!clones.contains(group))
                    clones[group] = std::make_shared<BuildingClone>(original, out, movement[group]);
                auto list = clones[group]->clone(args[0]);
                // Flags and some roofs inherit the transform from an earlier material
                // list. Seed each moved draw with its original incoming transform.
                const auto state = transforms.value(instructionAt);
                auto matrix = state.left(64);
                if (state.size() != 128)
                    throw Error("Missing building transform");
                for (int axis = 0; axis < 3; ++axis)
                    putFixed(matrix, 12 + axis, fixed(matrix, 12 + axis) + movement[group][axis]);
                QByteArray wrapper;
                auto matrixAddress = out.add(matrix, 16);
                out.unwrap(matrixAddress, list);
                command(wrapper, 0xda380003, matrixAddress);
                command(wrapper, 0xde000000, list);
                // Do not leak the translated matrix into the following unmoved draw.
                command(wrapper, 0xda380003, out.add(state.mid(64), 16));
                command(wrapper, 0xdf000000, 0);
                args[0] = out.list(wrapper);
            }
        }
        for (int n = 0; n < widths[op]; ++n)
            word(program, args[n]);
    }
    for (auto i = movement.begin(); i != movement.end(); ++i) {
        if (!clones.contains(i.key()))
            throw Error("Town drawing group is unavailable");
        const int at = int(u32(original, 8)) + i.key() * 96;
        for (int p = 0; p < 8; ++p)
            for (int axis = 0; axis < 3; ++axis)
                putReal(out.bytes, at + p * 12 + axis * 4,
                        real(original, at + p * 12 + axis * 4) + i.value()[axis]);
    }
    if (!tiles.isEmpty()) {
        const Surface surface(source, &borders);
        const bool fog = source.field.terrainFog();
        QByteArray matrix(64, 0);
        for (int n = 0; n < 3; ++n)
            putFixed(matrix, n * 5, 1. / 64);
        putFixed(matrix, 15, 1);
        const quint32 paintMatrixAddr = out.add(matrix, 16);
        QByteArray dl;
        bool hasStaticTerrain = false;
        auto initStaticDl = [&] {
            if (hasStaticTerrain)
                return;
            hasStaticTerrain = true;
            command(dl, 0xe7000000, 0);
            command(dl, 0xda380003, paintMatrixAddr);
            // Native land uses lighting and vertex normals. Full-white vertex
            // colours bypassed that lighting and washed out the forest in game.
            command(dl, 0xd9000000, fog ? 0x00230405 : 0x00220405);
            command(dl, 0xe3000a01, fog ? 0x00100000 : 0);
            command(dl, 0xe3001001, 0);
            command(dl, 0xe3001201, 0x00002000); // Retail G_TF_BILERP filtering.
            // Fog consumes SHADE alpha. Keep brush coverage in primitive alpha;
            // cycle 1 modulates texel RGB by lighting, cycle 2 passes it through.
            command(dl, fog ? 0xfc1217ff : 0xfc127e24, fog ? 0xfffffe38 : 0xfffff9fc);
            command(dl, 0xd7000002, 0xffffffff);
        };
        struct WaterPass {
            int preset = -1;
            QByteArray dl;
        };
        QVector<WaterPass> waterPasses;
        for (auto type = tiles.begin(); type != tiles.end(); ++type) {
            const ForestProfile fp =
                (type.key() == 5 || type.key() == 13) && !type->border.isNull()
                    ? ForestProfile{type->forestSkirtWidth, type->forestRimHeight,
                                    type->forestPeakHeight}
                    : ForestProfile{};
            const FieldBrushShape shape(borders.change.paint, type.key(), source.map.bounds,
                                        borders.native,
                                        mountainSummits(source, surface, type.key()), change.peaks,
                                        fp, mountainRidgeHints(source, surface, type.key()));
            QVector<QPointF> peakPositions = shape.ridgeVertices();
            for (const auto &peak : change.peaks)
                if (peak.terrain == type.key() && !peak.removed)
                    peakPositions << peak.position;
            // Animated retail water (River = 8) uses wordcode op=2 (preset1/preset2)
            // + 2-cycle combiner 0xFC151604:0x2F1125FF so ovl_03 scrolls both textures live.
            if (type.key() == 8 && (type->waterPreset == 1 || type->waterPreset == 2)) {
                const auto painted = mesh(shape, type.value(), surface, false, {});
                if (painted.isEmpty())
                    continue;
                QByteArray wdl;
                command(wdl, 0xe7000000, 0);
                command(wdl, 0xda380003, paintMatrixAddr);
                command(wdl, 0xd9000000, fog ? 0x00230405 : 0x00220405);
                command(wdl, 0xe3000a01, 0x00100000); // G_CYC_2CYCLE
                command(wdl, 0xe3001001, 0);
                command(wdl, 0xe3001201, 0x00002000); // G_TF_BILERP
                const quint32 ch = type->waterCombineHigh ? type->waterCombineHigh : 0xfc151604u;
                const quint32 cl = type->waterCombineLow ? type->waterCombineLow : 0x2f1125ffu;
                command(wdl, ch, cl);
                command(wdl, 0xd7000002, 0xffffffff);
                const double uvScaleS = std::ldexp(1.0, type->waterShiftS <= 10 ? type->waterShiftS
                                                                                : type->waterShiftS - 16);
                const double uvScaleT = std::ldexp(1.0, type->waterShiftT <= 10 ? type->waterShiftT
                                                                                : type->waterShiftT - 16);
                auto emitWaterPass = [&](bool translucent) {
                    command(wdl, 0xe7000000, 0);
                    command(wdl, 0xe200001c,
                            fog ? 0xc8112048u : (translucent ? 0x0c1849d8u : 0x0c192048u));
                    QByteArray vertices;
                    QMap<QByteArray, int> cache;
                    QVector<std::array<int, 3>> faces;
                    auto indices = [](const std::array<int, 3> &f) {
                        return (quint32(f[0] * 2) << 16) | (quint32(f[1] * 2) << 8) |
                               quint32(f[2] * 2);
                    };
                    auto flush = [&] {
                        if (faces.isEmpty())
                            return;
                        const auto n = quint32(vertices.size() / 16);
                        command(wdl, 0x01000000 | (n << 12) | (n << 1), out.add(vertices, 16));
                        for (int i = 0; i < faces.size(); i += 2) {
                            if (i + 1 < faces.size())
                                command(wdl, 0x06000000 | indices(faces[i]), indices(faces[i + 1]));
                            else
                                command(wdl, 0x05000000 | indices(faces[i]), 0);
                        }
                        vertices.clear();
                        faces.clear();
                        cache.clear();
                    };
                    for (const auto &points : painted) {
                        const bool blend =
                            points[0].alpha < 255 || points[1].alpha < 255 || points[2].alpha < 255;
                        if (!fog && blend != translucent)
                            continue;
                        const auto mid = (points[0].uv + points[1].uv + points[2].uv) / 3;
                        const double os = std::floor(mid.x() * uvScaleS / 256.) * 256.,
                                     ot = std::floor(mid.y() * uvScaleT / 256.) * 256.;
                        std::array<QByteArray, 3> packed;
                        int missing = 0;
                        for (int v = 0; v < 3; ++v) {
                            auto &data = packed[v];
                            data = QByteArray(16, 0);
                            for (int axis = 0; axis < 3; ++axis) {
                                const double p = points[v].p[axis] * 64;
                                if (!std::isfinite(p) || std::abs(p) > 32767)
                                    throw Error("Paint geometry exceeds vertex range");
                                put16(data, axis * 2, quint16(qint16(std::round(p))));
                                put8(data, 12 + axis,
                                     quint8(qint8(std::round(points[v].normal[axis] * 127))));
                            }
                            put16(data, 8,
                                  quint16(qint16(std::round((points[v].uv.x() * uvScaleS - os) * 32))));
                            put16(data, 10,
                                  quint16(qint16(std::round((points[v].uv.y() * uvScaleT - ot) * 32))));
                            put8(data, 15, fog ? 255 : points[v].alpha);
                            missing += !cache.contains(data);
                        }
                        if (cache.size() + missing > 32)
                            flush();
                        std::array<int, 3> face;
                        for (int v = 0; v < 3; ++v) {
                            if (!cache.contains(packed[v])) {
                                cache[packed[v]] = int(vertices.size() / 16);
                                vertices += packed[v];
                            }
                            face[v] = cache[packed[v]];
                        }
                        faces << face;
                    }
                    flush();
                };
                if (fog)
                    emitWaterPass(false);
                else {
                    emitWaterPass(false);
                    emitWaterPass(true);
                }
                command(wdl, 0xdf000000, 0);
                waterPasses << WaterPass{type->waterPreset, std::move(wdl)};
                continue;
            }
            initStaticDl();
            for (int pass = 0; pass < (type->border.isNull() ? 1 : 2); ++pass) {
                const bool border = pass == 1;
                const auto &image = border ? type->border : type->texture;
                const bool bridge = type.key() == 2 || type.key() == 10;
                // Real N64 hardware draws all battlefield terrain with G_TF_BILERP
                // (D_801869C8); do not drop mountains/bridges to POINT filtering.
                command(dl, 0xe3001201, 0x00002000);
                const auto painted =
                    bridge
                        ? bridgeMesh(bridgeSpans(source, change, surface, type.key()), type.value())
                        : (shape.forest() && !type->border.isNull())
                              ? forestMesh(shape, type.value(), surface, border)
                              : mesh(shape, type.value(), surface, border, peakPositions);
                const int w = image.width(), h = image.height(), line = (w * 2 + 7) / 8,
                          ms = int(std::log2(w)), mt = int(std::log2(h));
                const bool highway = roadPaint(type.key());
                // Mirroring the continuous road body makes both ends of every
                // repeat meet at the same texels, including filtered samples.
                const quint32 cs = shape.road()       ? 2
                                   : shape.mountain() ? 1
                                                      : 0,
                              ct = shape.mountain() || border || bridge ? 2
                                   : highway                            ? 1
                                                                        : 0;
                const auto tex = out.add(textureBytes(image), 8);
                command(dl, 0xe7000000, 0);
                command(dl, 0xfd100000, tex);
                command(dl, 0xf5100000, 0x07000000);
                command(dl, 0xe6000000, 0);
                const int dxt = (2048 + line - 1) / line;
                command(dl, 0xf3000000, 0x07000000 | (quint32(w * h - 1) << 12) | quint32(dxt));
                command(dl, 0xe7000000, 0);
                command(dl, 0xf5100000 | (quint32(line) << 9),
                        (ct << 18) | (quint32(mt) << 14) | (cs << 8) | (quint32(ms) << 4));
                command(dl, 0xf2000000, (quint32((w - 1) * 4) << 12) | quint32((h - 1) * 4));
                // Reuse vertices within the RSP's 32-entry cache, and emit
                // two triangles per command. Storage, not stroke count, is the limit.
                for (bool translucent : {false, true}) {
                    command(dl, 0xe7000000, 0);
                    // Fog maps retain their original FOG_SHADE_A first blender;
                    // ordinary maps use AA_ZB_XLU_SURF / OPA_SURF in both cycles.
                    command(dl, 0xe200001c,
                            fog ? (translucent ? 0xc81049d8 : 0xc8112078)
                                : (translucent ? 0x005049d8 : 0x00552078));
                    QByteArray vertices;
                    QMap<QByteArray, int> cache;
                    QVector<std::array<int, 3>> faces;
                    auto indices = [](const std::array<int, 3> &f) {
                        return (quint32(f[0] * 2) << 16) | (quint32(f[1] * 2) << 8) |
                               quint32(f[2] * 2);
                    };
                    auto flush = [&] {
                        if (faces.isEmpty())
                            return;
                        const auto n = quint32(vertices.size() / 16);
                        command(dl, 0x01000000 | (n << 12) | (n << 1), out.add(vertices, 16));
                        for (int i = 0; i < faces.size(); i += 2) {
                            if (i + 1 < faces.size())
                                command(dl, 0x06000000 | indices(faces[i]), indices(faces[i + 1]));
                            else
                                command(dl, 0x05000000 | indices(faces[i]), 0);
                        }
                        vertices.clear();
                        faces.clear();
                        cache.clear();
                    };
                    int priorAlpha = -1;
                    for (const auto &points : painted) {
                        const bool blend =
                            points[0].alpha < 255 || points[1].alpha < 255 || points[2].alpha < 255;
                        if (blend != translucent)
                            continue;
                        if (fog) {
                            // Quantized per-face coverage keeps narrow feathered
                            // joins while allowing the RSP to write per-vertex fog.
                            const int alpha = std::clamp(
                                int(std::round(
                                    (points[0].alpha + points[1].alpha + points[2].alpha) / 51.)) *
                                    17,
                                0, 255);
                            if (alpha != priorAlpha) {
                                flush();
                                command(dl, 0xe7000000, 0);
                                command(dl, 0xfa000000, 0xffffff00u | quint32(alpha));
                                priorAlpha = alpha;
                            }
                        }
                        const auto mid = (points[0].uv + points[1].uv + points[2].uv) / 3;
                        const double os = cs & 2 ? 0 : std::floor(mid.x() / (w * 8)) * (w * 8),
                                     ot = ct & 2 ? 0 : std::floor(mid.y() / (h * 8)) * (h * 8);
                        std::array<QByteArray, 3> packed;
                        int missing = 0;
                        for (int v = 0; v < 3; ++v) {
                            auto &data = packed[v];
                            data = QByteArray(16, 0);
                            for (int axis = 0; axis < 3; ++axis) {
                                const double p = points[v].p[axis] * 64;
                                if (!std::isfinite(p) || std::abs(p) > 32767)
                                    throw Error("Paint geometry exceeds vertex range");
                                put16(data, axis * 2, quint16(qint16(std::round(p))));
                                put8(data, 12 + axis,
                                     quint8(qint8(std::round(points[v].normal[axis] * 127))));
                            }
                            put16(data, 8,
                                  quint16(qint16(std::round((points[v].uv.x() - os) * 32))));
                            put16(data, 10,
                                  quint16(qint16(std::round((points[v].uv.y() - ot) * 32))));
                            put8(data, 15, points[v].alpha);
                            missing += !cache.contains(data);
                        }
                        if (cache.size() + missing > 32)
                            flush();
                        std::array<int, 3> face;
                        for (int v = 0; v < 3; ++v) {
                            if (!cache.contains(packed[v])) {
                                cache[packed[v]] = int(vertices.size() / 16);
                                vertices += packed[v];
                            }
                            face[v] = cache[packed[v]];
                        }
                        faces << face;
                    }
                    flush();
                }
            }
        }
        if (hasStaticTerrain) {
            command(dl, 0xdf000000, 0);
            word(program, 1);
            word(program, out.list(dl));
        }
        for (const auto &wp : waterPasses) {
            word(program, 2);
            word(program, quint32(wp.preset));
            word(program, 1);
            word(program, out.list(wp.dl));
        }
    }
    QMap<QByteArray, quint32> cityTextures;
    for (const auto &placement : change.city) {
        const auto asset = std::find_if(
            city.begin(), city.end(), [&](const CityAsset &a) { return a.id == placement.asset; });
        if (asset == city.end())
            throw Error("Missing city-piece source model");
        const double angle = placement.rotation * 3.141592653589793 / 180.;
        auto rotate = [&](QVector3D p) {
            return QVector3D(float(p.x() * std::cos(angle) - p.z() * std::sin(angle)), p.y(),
                             float(p.x() * std::sin(angle) + p.z() * std::cos(angle)));
        };
        const QVector3D offset(float(placement.position.x()),
                               float(heightAt(elevated, placement.position)),
                               float(placement.position.y()));
        const bool fog = source.field.terrainFog();
        QByteArray matrix(64, 0);
        for (int n = 0; n < 3; ++n)
            putFixed(matrix, n * 5, 1. / 64);
        putFixed(matrix, 15, 1);
        const quint32 matrixAddr = out.add(matrix, 16);

        auto emitFaces = [&](QByteArray &targetDl, int mi, const CityMaterial &m) {
            const quint32 cullBit = m.twoSided ? 0u : 0x400u;
            command(targetDl, 0xe7000000, 0);
            command(targetDl, 0xe200001c,
                    m.cutout ? (fog ? 0xc8113078 : 0x00553078) : (fog ? 0xc8112078 : 0x00552078));
            command(targetDl, 0xd9000000,
                    0x00200005 | cullBit | (m.lit ? 0x20000 : 0) | (fog ? 0x10000 : 0));
            command(targetDl, 0xe3001201, m.filtered ? 0x2000 : 0);
            QByteArray vertices;
            auto flush = [&] {
                const auto n = quint32(vertices.size() / 16);
                if (!n)
                    return;
                command(targetDl, 0x01000000 | (n << 12) | (n << 1), out.add(vertices, 16));
                for (quint32 v = 0; v < n; v += 3)
                    command(targetDl,
                            0x05000000 | (v * 2 << 16) | ((v + 1) * 2 << 8) | ((v + 2) * 2), 0);
                vertices.clear();
            };
            for (const auto &face : asset->faces) {
                if (face.material != mi)
                    continue;
                for (const auto &v : face.vertices) {
                    QByteArray bytes(16, 0);
                    const auto point = rotate(v.point) + offset, normal = rotate(v.normal);
                    for (int axis = 0; axis < 3; ++axis) {
                        const double value = point[axis] * 64;
                        if (!std::isfinite(value) || std::abs(value) > 32767)
                            throw Error("City piece exceeds native vertex coordinates");
                        put16(bytes, axis * 2, quint16(qint16(std::round(value))));
                        const int colors[] = {v.color.red(), v.color.green(), v.color.blue()};
                        put8(bytes, 12 + axis,
                             m.lit ? quint8(qint8(std::round(normal[axis] * 127)))
                                   : quint8(colors[axis]));
                    }
                    if (std::abs(v.uv.x() * 32) > 32767 || std::abs(v.uv.y() * 32) > 32767)
                        throw Error("City piece exceeds native texture coordinates");
                    put16(bytes, 8, quint16(qint16(std::round(v.uv.x() * 32))));
                    put16(bytes, 10, quint16(qint16(std::round(v.uv.y() * 32))));
                    put8(bytes, 15, quint8(v.color.alpha()));
                    vertices += bytes;
                }
                if (vertices.size() == 30 * 16)
                    flush();
            }
            flush();
        };

        bool hasStatic = false, hasAllegiance = false;
        for (int mi = 0; mi < asset->materials.size(); ++mi) {
            if (asset->materials[mi].allegianceRoof && placement.siteIndex > 0)
                hasAllegiance = true;
            else
                hasStatic = true;
        }
        if (hasStatic) {
            QByteArray dl;
            command(dl, 0xe7000000, 0);
            command(dl, 0xda380003, matrixAddr);
            command(dl, 0xe3000a01, fog ? 0x00100000 : 0);
            command(dl, 0xe3001001, 0);
            command(dl, fog ? 0xfc1217ff : 0xfc127e24, fog ? 0xfffffe38 : 0xfffff9fc);
            command(dl, 0xfa000000, 0xffffffff);
            command(dl, 0xd7000002, 0xffffffff);
            for (int mi = 0; mi < asset->materials.size(); ++mi) {
                const auto &m = asset->materials[mi];
                if (m.allegianceRoof && placement.siteIndex > 0)
                    continue;
                const int w = m.texture.width(), h = m.texture.height(), line = (w * 2 + 7) / 8;
                const auto texels = textureBytes(m.texture);
                if (!cityTextures.contains(texels))
                    cityTextures[texels] = out.add(texels, 8);
                command(dl, 0xe7000000, 0);
                command(dl, 0xfd100000, cityTextures[texels]);
                command(dl, 0xf5100000, 0x07000000);
                command(dl, 0xe6000000, 0);
                command(dl, 0xf3000000,
                        0x07000000 | (quint32(w * h - 1) << 12) | quint32((2048 + line - 1) / line));
                command(dl, 0xe7000000, 0);
                command(dl, 0xf5100000 | (quint32(line) << 9),
                        (quint32(m.ct) << 18) | (quint32(m.mt) << 14) | (quint32(m.cs) << 8) |
                            (quint32(m.ms) << 4));
                command(dl, 0xf2000000, (quint32((w - 1) * 4) << 12) | quint32((h - 1) * 4));
                emitFaces(dl, mi, m);
            }
            command(dl, 0xdf000000, 0);
            word(program, 1);
            word(program, out.list(dl));
        }
        if (hasAllegiance) {
            // Invoke retail town-allegiance texture helper (0x801A8E64) for live Blue/Red/Tan roofs & flags.
            word(program, 25);
            word(program, 0);
            word(program, quint32(placement.siteIndex));
            QByteArray dlFlag;
            command(dlFlag, 0xe7000000, 0);
            command(dlFlag, 0xda380003, matrixAddr);
            command(dlFlag, 0xe3000a01, fog ? 0x00100000 : 0);
            // Keep G_TT_RGBA16 (0xe3001001 = 0x8000) and Tile 0 loaded by op 25 callback 0!
            command(dlFlag, fog ? 0xfc1217ff : 0xfc127e24, fog ? 0xfffffe38 : 0xfffff9fc);
            command(dlFlag, 0xfa000000, 0xffffffff);
            command(dlFlag, 0xd7000002, 0xffffffff);
            for (int mi = 0; mi < asset->materials.size(); ++mi) {
                const auto &m = asset->materials[mi];
                if (!m.allegianceRoof)
                    continue;
                emitFaces(dlFlag, mi, m);
            }
            command(dlFlag, 0xe7000000, 0);
            command(dlFlag, 0xe3001001, 0); // Restore G_TT_NONE before subsequent geometry.
            command(dlFlag, 0xdf000000, 0);
            word(program, 1);
            word(program, out.list(dlFlag));
        }
    }
    word(program, 0);
    const auto programAddress = out.add(program, 4, 2);
    return out.finish(programAddress);
}
} // namespace lordly
