#pragma once
#include "engine/field_ridge.h"
#include <QPointF>
#include <QVector3D>
#include <QVector>
#include <algorithm>
#include <cmath>
namespace lordly {
// Slope panels run from a contour toward local ridge summits, rather than
// projecting one diagonal stripe across every side of a landform.
class FieldMountain {
    struct Peak {
        QPointF point;
        double radius, height = -1;
        bool spine = false; // Native non-summit ridge waypoint (not an editable peak pin).
    };
    QVector<QVector<Peak>> regions_;
    QVector<QVector<Peak>> spines_;
    struct Ridge {
        QVector<QPointF> points;
        double startHeight, endHeight, length = 0;
        bool startSpine = false, endSpine = false;
    };
    QVector<QVector<Ridge>> ridges_;
    QVector<int> labels_ = QVector<int>(258 * 258, -1);

  public:
    explicit FieldMountain(const QVector<float> &distance, const QVector<QVector3D> &hints = {},
                           const QVector<QVector3D> &ridgeHints = {}) {
        for (int y = 1; y <= 256; ++y)
            for (int x = 1; x <= 256; ++x) {
                const int start = y * 258 + x;
                if (distance[start] <= 0 || labels_[start] >= 0)
                    continue;
                const int region = int(regions_.size());
                QVector<int> cells{start}, candidates;
                int bestCell = start;
                labels_[start] = region;
                for (int n = 0; n < cells.size(); ++n) {
                    const int at = cells[n];
                    if (distance[at] > distance[bestCell])
                        bestCell = at;
                    const int cx = at % 258, cy = at / 258;
                    bool summit = true;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            const int nx = cx + dx, ny = cy + dy;
                            if (nx >= 1 && nx <= 256 && ny >= 1 && ny <= 256)
                                summit &= distance[ny * 258 + nx] <= distance[at];
                        }
                    if (summit)
                        candidates << at;
                    const int dirs[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
                    for (const auto &d : dirs) {
                        const int nx = cx + d[0], ny = cy + d[1];
                        if (nx < 1 || nx > 256 || ny < 1 || ny > 256)
                            continue;
                        const int next = ny * 258 + nx;
                        if (distance[next] > 0 && labels_[next] < 0) {
                            labels_[next] = region;
                            cells << next;
                        }
                    }
                }
                std::sort(candidates.begin(), candidates.end(), [&](int a, int b) {
                    return distance[a] == distance[b] ? a < b : distance[a] > distance[b];
                });
                QVector<Peak> peaks, spinePts;
                // Surviving authored summits take precedence over mask maxima.
                for (const auto &hint : hints) {
                    if (hint.x() >= 0 && hint.x() < 256 && hint.z() >= 0 && hint.z() < 256) {
                        const int hx = int(hint.x()) + 1, hy = int(hint.z()) + 1, at = hy * 258 + hx;
                        if (labels_[at] == region && distance[at] > 1)
                            peaks << Peak{{hint.x(), hint.z()}, distance[at], hint.y(), false};
                    } else {
                        // Off-grid border mountain summit: anchor at the closest
                        // occupied border cell of this region so border ridges stay raised.
                        const double cx = std::clamp(double(hint.x()), 0.5, 255.5);
                        const double cz = std::clamp(double(hint.z()), 0.5, 255.5);
                        if (std::hypot(hint.x() - cx, hint.z() - cz) <= 96.0) {
                            const int hx = int(cx) + 1, hy = int(cz) + 1, at = hy * 258 + hx;
                            if (labels_[at] == region && distance[at] > 0.5)
                                spinePts << Peak{{cx, cz}, distance[at], hint.y(), true};
                        }
                    }
                }
                // Surviving native descending-ridge waypoints preserve spurs and arms
                // (e.g., Key 4 Group 4 NW ridge) without adding extra editable peak handles.
                for (const auto &rh : ridgeHints) {
                    if (rh.x() < 0 || rh.x() >= 256 || rh.z() < 0 || rh.z() >= 256)
                        continue;
                    const int hx = int(rh.x()) + 1, hy = int(rh.z()) + 1, at = hy * 258 + hx;
                    if (labels_[at] != region || distance[at] <= 1.0f)
                        continue;
                    bool nearExisting = false;
                    for (const auto &q : peaks)
                        if (std::hypot(rh.x() - q.point.x(), rh.z() - q.point.y()) < 3.5)
                            nearExisting = true;
                    for (const auto &q : spinePts)
                        if (std::hypot(rh.x() - q.point.x(), rh.z() - q.point.y()) < 3.5)
                            nearExisting = true;
                    if (!nearExisting)
                        spinePts << Peak{{rh.x(), rh.z()}, distance[at], rh.y(), true};
                }
                for (int at : candidates) {
                    // Retain meaningful spurs and peninsulas while avoiding noise
                    // peaks in narrow 1-cell foothills.
                    if (!candidates.isEmpty() &&
                        (distance[at] < 2.0f || distance[at] < distance[candidates[0]] * .28))
                        continue;
                    const Peak p{{double(at % 258) - .5, double(at / 258) - .5}, distance[at]};
                    bool separate = true;
                    for (const auto &q : peaks)
                        separate &=
                            std::hypot(p.point.x() - q.point.x(), p.point.y() - q.point.y()) >
                            std::max(5., q.height >= 0 ? std::max(p.radius, q.radius) * 4.
                                                       : std::min(p.radius, q.radius) * 2.);
                    for (const auto &q : spinePts)
                        separate &=
                            std::hypot(p.point.x() - q.point.x(), p.point.y() - q.point.y()) > 4.5;
                    if (separate)
                        peaks << p;
                }
                if (peaks.isEmpty() && spinePts.isEmpty()) {
                    const int pick = !candidates.isEmpty() ? candidates[0] : bestCell;
                    peaks << Peak{{double(pick % 258) - .5, double(pick / 258) - .5},
                                  std::max(1.0f, distance[pick])};
                }
                regions_ << peaks;
                spines_ << spinePts;
            }
    }
    struct Sample {
        QPointF uv;
        double height = 0;
    };
    QVector<QVector3D> peaks(double cell) const {
        QVector<QVector3D> result;
        for (const auto &region : regions_)
            for (const auto &p : region)
                result << QVector3D(float(p.point.x()),
                                    float(p.height >= 0 ? p.height : std::min(3.2, p.radius * cell * .7)),
                                    float(p.point.y()));
        return result;
    }
    void remove(QPointF position, bool clearRegionSpines = false) {
        for (int r = 0; r < regions_.size(); ++r) {
            const auto before = regions_[r].size();
            regions_[r].removeIf([&](const Peak &p) { return p.point == position; });
            if (regions_[r].size() != before && r < spines_.size()) {
                if (clearRegionSpines) {
                    spines_[r].clear();
                } else {
                    spines_[r].removeIf([&](const Peak &p) {
                        return std::hypot(p.point.x() - position.x(), p.point.y() - position.y()) < 6.0;
                    });
                }
            }
        }
    }
    void add(QPointF position, double height) {
        if (position.x() < 0 || position.x() >= 256 || position.y() < 0 || position.y() >= 256)
            return;
        const int label = labels_[(int(position.y()) + 1) * 258 + int(position.x()) + 1];
        if (label >= 0) {
            regions_[label] << Peak{position, 0, height, false};
            // Explicit user peak (e.g. a lowered saddle) takes precedence over
            // any nearby native ridge spine waypoint.
            spines_[label].removeIf([&](const Peak &p) {
                return std::hypot(p.point.x() - position.x(), p.point.y() - position.y()) < 6.0;
            });
        }
    }
    void connectRidges(const QVector<float> &distance, double cell) {
        ridges_ = QVector<QVector<Ridge>>(regions_.size());
        for (int region = 0; region < regions_.size(); ++region) {
            auto peaks = regions_[region];
            if (region < spines_.size())
                peaks += spines_[region];
            std::sort(peaks.begin(), peaks.end(), [](const Peak &a, const Peak &b) {
                return a.point.x() == b.point.x() ? a.point.y() < b.point.y()
                                                  : a.point.x() < b.point.x();
            });
            struct Edge {
                int a, b;
                double length;
            };
            QVector<Edge> edges;
            QVector<int> parents;
            for (int a = 0; a < peaks.size(); ++a) {
                parents << a;
                for (int b = a + 1; b < peaks.size(); ++b) {
                    const auto d = peaks[b].point - peaks[a].point;
                    edges << Edge{a, b, std::hypot(d.x(), d.y())};
                }
            }
            std::stable_sort(edges.begin(), edges.end(),
                             [](auto a, auto b) { return a.length < b.length; });
            auto root = [&](int a) {
                while (parents[a] != a)
                    a = parents[a];
                return a;
            };
            auto height = [&](const Peak &p) {
                return p.height >= 0 ? p.height : std::min(3.2, p.radius * cell * .7);
            };
            for (const auto &edge : edges) {
                const int a = root(edge.a), b = root(edge.b);
                if (a == b)
                    continue;
                auto path = fieldRidgePath(peaks[edge.a].point, peaks[edge.b].point, distance);
                if (path.size() < 2)
                    continue;
                parents[b] = a;
                Ridge ridge{path, height(peaks[edge.a]), height(peaks[edge.b]), 0,
                            peaks[edge.a].spine, peaks[edge.b].spine};
                for (int i = 1; i < path.size(); ++i)
                    ridge.length +=
                        std::hypot(path[i].x() - path[i - 1].x(), path[i].y() - path[i - 1].y());
                if (ridge.length > 1e-6)
                    ridges_[region] << ridge;
            }
        }
    }
    QVector<QPointF> ridgeVertices() const {
        QVector<QPointF> result;
        for (const auto &region : ridges_)
            for (const auto &ridge : region) {
                for (int i = 1; i < ridge.points.size(); ++i) {
                    const auto a = ridge.points[i - 1], d = ridge.points[i] - a;
                    const int count = std::max(1, int(std::ceil(std::hypot(d.x(), d.y()) / 2)));
                    for (int n = 0; n < count; ++n)
                        result << a + d * (double(n) / count);
                }
                result << ridge.points.back();
            }
        return result;
    }
    // Blend the directions toward adjacent summits before assigning the slope
    // panels, avoiding unrelated angular seams through the middle of a ridge.
    Sample sample(QPointF p, double distance, double cell) const {
        const int x = std::clamp(int(std::floor(p.x())) + 1, 1, 256),
                  y = std::clamp(int(std::floor(p.y())) + 1, 1, 256);
        int label = labels_[y * 258 + x];
        if (label < 0)
            for (int dy = -1; dy <= 1 && label < 0; ++dy)
                for (int dx = -1; dx <= 1 && label < 0; ++dx)
                    label = labels_[(y + dy) * 258 + x + dx];
        const bool hasSpines = label >= 0 && label < spines_.size() && !spines_[label].isEmpty();
        if (label < 0 || (regions_[label].isEmpty() && !hasSpines))
            return {};
        if (label < ridges_.size() && !ridges_[label].isEmpty()) {
            double total = 0, u = 0, profile = 0, height = 0;
            for (const auto &ridge : ridges_[label]) {
                double nearest = 1e99, along = 0, offset = 0, textureAlong = 0;
                for (int i = 1; i < ridge.points.size(); ++i) {
                    const auto a = ridge.points[i - 1], d = ridge.points[i] - a, q = p - a;
                    const double squared = QPointF::dotProduct(d, d), length = std::sqrt(squared),
                                 raw = QPointF::dotProduct(q, d) / squared,
                                 t = std::clamp(raw, 0., 1.);
                    const auto v = q - d * t;
                    const double r = QPointF::dotProduct(v, v);
                    if (r < nearest) {
                        nearest = r;
                        along = offset + length * t;
                        textureAlong = along;
                        // Turn the slope panels around rounded ends. Extending
                        // the straight strip through a cap makes parallel rings.
                        if ((i == 1 && raw < 0) || (i + 1 == ridge.points.size() && raw > 1)) {
                            const double outward = length * (raw < 0 ? -raw : raw - 1),
                                         across = std::abs(q.x() * d.y() - q.y() * d.x()) / length;
                            textureAlong += (raw < 0 ? -1 : 1) * std::atan2(outward, across) * 16 /
                                            3.141592653589793;
                        }
                    }
                    offset += length;
                }
                const double r = std::sqrt(nearest),
                             t = distance <= 0 ? 0 : distance / (distance + r),
                             f = along / ridge.length,
                             linear = ridge.startHeight * (1 - f) + ridge.endHeight * f,
                             sag = (ridge.startSpine || ridge.endSpine ||
                                    ridge.startHeight < .3 || ridge.endHeight < .3)
                                       ? 0.
                                       : .25,
                             crest = linear * (1 - sag * f * (1 - f)),
                             weight = 1 / std::pow(.25 + nearest, 2);
                total += weight;
                u += textureAlong / 4 * weight;
                // Natural ridge crests stay bright (matching retail V = 41..60 / 63.5),
                // while explicitly lowered saddles near ground (<= 0.2) stay dark (< 0.15).
                const double reference = std::max(ridge.startHeight, ridge.endHeight);
                const double knee = std::max(0.55, std::min(reference, .85) - .12);
                const double crestShade =
                    crest <= 1e-6 ? 0. : std::clamp((crest - .12) / knee, 0., 1.);
                profile += crestShade * t * weight;
                height += crest * t * weight;
            }
            return {{u / total, profile / total}, height / total};
        }
        double total = 0, s = 0, c = 0, profile = 0, height = 0;
        const auto &fallbackPeaks = !regions_[label].isEmpty() ? regions_[label] : spines_[label];
        for (const auto &peak : fallbackPeaks) {
            const auto d = p - peak.point;
            const double r = std::hypot(d.x(), d.y());
            const double weight = 1 / std::pow(.25 + r * r, 2);
            const double t = distance <= 0 ? 0 : std::clamp(distance / (distance + r), 0., 1.);
            s += d.y() / std::max(.01, r) * weight;
            c += d.x() / std::max(.01, r) * weight;
            profile += t * weight;
            height += (peak.height >= 0 ? peak.height : std::min(3.2, peak.radius * cell * .7)) *
                      t * weight;
            total += weight;
        }
        return {{std::atan2(s, c) * 4 / 3.141592653589793, profile / total}, height / total};
    }
};
} // namespace lordly
