#include "engine/archive.h"
#include "engine/battlefield.h"
#include "engine/battlefield_clone.h"
#include "engine/mission_tables.h"
#include "engine/rom.h"
#include "engine/scenario_map.h"
#include "engine/scenario_world.h"
#include <QGuiApplication>
#include <QDir>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QTextStream>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

using namespace lordly;

namespace {

QByteArray rawMapImageBytes(const Rom &rom, int key) {
    const auto &data = rom.bytes();
    const auto row = MissionTables::row(rom, MissionTables::Scenario, key);
    const int imageIndex = qint8(u8(row, 3)) - 4;
    if (imageIndex < 0)
        return {};
    const quint32 root = BattlefieldClone::resourceKey(rom, 0x18bd022) + 0x594280;
    const quint32 imageKey = u32(data, root + 4 + imageIndex * 4);
    if (!imageKey)
        return {};
    const quint32 entry = imageKey + 0x594280;
    const auto member = LhaMember::read(data, entry + 4);
    return member.decode(rom);
}

struct FeatureImage {
    int w = 0, h = 0;
    std::vector<float> lum, grad, r, g, b;
    std::vector<uint8_t> mask;
};

FeatureImage extractFeatures(const QImage &img, bool maskDarkBorder) {
    QImage rgba = img.convertToFormat(QImage::Format_RGBA8888);
    FeatureImage f;
    f.w = rgba.width();
    f.h = rgba.height();
    const int n = f.w * f.h;
    f.lum.resize(n);
    f.grad.resize(n);
    f.r.resize(n);
    f.g.resize(n);
    f.b.resize(n);
    f.mask.assign(n, 1);
    for (int y = 0; y < f.h; ++y) {
        const uchar *line = rgba.constScanLine(y);
        for (int x = 0; x < f.w; ++x) {
            const int i = y * f.w + x;
            const float rr = line[x * 4 + 0] / 255.0f;
            const float gg = line[x * 4 + 1] / 255.0f;
            const float bb = line[x * 4 + 2] / 255.0f;
            const int aa = line[x * 4 + 3];
            f.r[i] = rr;
            f.g[i] = gg;
            f.b[i] = bb;
            f.lum[i] = 0.299f * rr + 0.587f * gg + 0.114f * bb;
            if (aa < 128 || (maskDarkBorder && line[x * 4 + 0] < 4 && line[x * 4 + 1] < 4 &&
                             line[x * 4 + 2] < 4))
                f.mask[i] = 0;
        }
    }
    for (int y = 1; y + 1 < f.h; ++y) {
        for (int x = 1; x + 1 < f.w; ++x) {
            const float gx = -f.lum[(y - 1) * f.w + (x - 1)] + f.lum[(y - 1) * f.w + (x + 1)] -
                             2.0f * f.lum[y * f.w + (x - 1)] + 2.0f * f.lum[y * f.w + (x + 1)] -
                             f.lum[(y + 1) * f.w + (x - 1)] + f.lum[(y + 1) * f.w + (x + 1)];
            const float gy = -f.lum[(y - 1) * f.w + (x - 1)] - 2.0f * f.lum[(y - 1) * f.w + x] -
                             f.lum[(y - 1) * f.w + (x + 1)] + f.lum[(y + 1) * f.w + (x - 1)] +
                             2.0f * f.lum[(y + 1) * f.w + x] + f.lum[(y + 1) * f.w + (x + 1)];
            f.grad[y * f.w + x] = std::sqrt(gx * gx + gy * gy);
        }
    }
    return f;
}

float sampleBilinear(const std::vector<float> &buf, int w, int h, float x, float y) {
    if (x < 0.0f || y < 0.0f || x >= w - 1 || y >= h - 1)
        return 0.0f;
    const int x0 = int(x), y0 = int(y);
    const float fx = x - x0, fy = y - y0;
    const float v00 = buf[y0 * w + x0];
    const float v10 = buf[y0 * w + x0 + 1];
    const float v01 = buf[(y0 + 1) * w + x0];
    const float v11 = buf[(y0 + 1) * w + x0 + 1];
    return (v00 * (1 - fx) + v10 * fx) * (1 - fy) + (v01 * (1 - fx) + v11 * fx) * fy;
}

double scoreAlignment(const FeatureImage &ref, const QRectF &refWorld, const FeatureImage &src,
                      const QRectF &candWorld, int step, int excludeQuad = -1) {
    if (candWorld.width() <= 1.0 || candWorld.height() <= 1.0)
        return -1.0;
    double sumAL = 0, sumBL = 0, sumA2L = 0, sumB2L = 0, sumABL = 0;
    double sumAG = 0, sumBG = 0, sumA2G = 0, sumB2G = 0, sumABG = 0;
    double sumAR = 0, sumBR = 0, sumA2R = 0, sumB2R = 0, sumABR = 0;
    double sumAC = 0, sumBC = 0, sumA2C = 0, sumB2C = 0, sumABC = 0;
    int count = 0;
    const int hx = src.w / 2, hy = src.h / 2;
    for (int y = 2; y < src.h - 2; y += step) {
        const double wz = candWorld.top() + (double(y) + 0.5) / src.h * candWorld.height();
        const float ry = float((wz - refWorld.top()) / refWorld.height() * ref.h);
        if (ry < 1.0f || ry >= ref.h - 2.0f)
            return -1.0;
        for (int x = 2; x < src.w - 2; x += step) {
            if (excludeQuad >= 0) {
                const int q = (y >= hy ? 2 : 0) + (x >= hx ? 1 : 0);
                if (q == excludeQuad)
                    continue;
            }
            const int idx = y * src.w + x;
            if (!src.mask[idx])
                continue;
            const double wx = candWorld.left() + (double(x) + 0.5) / src.w * candWorld.width();
            const float rx = float((wx - refWorld.left()) / refWorld.width() * ref.w);
            if (rx < 1.0f || rx >= ref.w - 2.0f)
                return -1.0;
            const int rIdx = int(ry) * ref.w + int(rx);
            if (!ref.mask[rIdx])
                continue;
            const double aL = src.lum[idx];
            const double bL = sampleBilinear(ref.lum, ref.w, ref.h, rx, ry);
            const double aG = src.grad[idx];
            const double bG = sampleBilinear(ref.grad, ref.w, ref.h, rx, ry);
            const double aR = src.r[idx] - src.b[idx];
            const double bR = sampleBilinear(ref.r, ref.w, ref.h, rx, ry) -
                              sampleBilinear(ref.b, ref.w, ref.h, rx, ry);
            const double aC = src.g[idx] - 0.5 * (src.r[idx] + src.b[idx]);
            const double bC = sampleBilinear(ref.g, ref.w, ref.h, rx, ry) -
                              0.5 * (sampleBilinear(ref.r, ref.w, ref.h, rx, ry) +
                                     sampleBilinear(ref.b, ref.w, ref.h, rx, ry));
            sumAL += aL; sumBL += bL; sumA2L += aL * aL; sumB2L += bL * bL; sumABL += aL * bL;
            sumAG += aG; sumBG += bG; sumA2G += aG * aG; sumB2G += bG * bG; sumABG += aG * bG;
            sumAR += aR; sumBR += bR; sumA2R += aR * aR; sumB2R += bR * bR; sumABR += aR * bR;
            sumAC += aC; sumBC += bC; sumA2C += aC * aC; sumB2C += bC * bC; sumABC += aC * bC;
            ++count;
        }
    }
    if (count < 40)
        return -1.0;
    auto ncc = [count](double sA, double sB, double sA2, double sB2, double sAB) {
        const double num = count * sAB - sA * sB;
        const double dA = count * sA2 - sA * sA;
        const double dB = count * sB2 - sB * sB;
        if (dA <= 1e-9 || dB <= 1e-9)
            return 0.0;
        return num / std::sqrt(dA * dB);
    };
    const double nL = ncc(sumAL, sumBL, sumA2L, sumB2L, sumABL);
    const double nG = ncc(sumAG, sumBG, sumA2G, sumB2G, sumABG);
    const double nR = ncc(sumAR, sumBR, sumA2R, sumB2R, sumABR);
    const double nC = ncc(sumAC, sumBC, sumA2C, sumB2C, sumABC);
    return 0.45 * nL + 0.30 * nG + 0.15 * nR + 0.10 * nC;
}

struct CalResult {
    QRectF worldBounds;
    double fitScore = 0.0;
    double excludedScore = 0.0;
    double maxDrift = 0.0;
};

CalResult calibrateOne(const FeatureImage &ref, const QRectF &refWorld, const FeatureImage &src,
                       const QRectF &playWorld) {
    // Coarse isotropic search around the playable region using native s_map pixel scale (~0.137 u/px).
    QRectF best = playWorld;
    double bestScore = -1e9;
    const double cx0 = playWorld.center().x();
    const double cz0 = playWorld.center().y();
    const double baseW = playWorld.width();
    const double baseH = playWorld.height();

    for (double unitPerPx = 0.10; unitPerPx <= 0.20; unitPerPx += 0.004) {
        const double w = src.w * unitPerPx;
        const double h = src.h * unitPerPx;
        for (double dx = -0.35 * baseW; dx <= 0.35 * baseW; dx += 0.04 * baseW) {
            for (double dz = -0.35 * baseH; dz <= 0.35 * baseH; dz += 0.04 * baseH) {
                QRectF cand(cx0 + dx - w * 0.5, cz0 + dz - h * 0.5, w, h);
                const double sc = scoreAlignment(ref, refWorld, src, cand, 4);
                if (sc > bestScore) {
                    bestScore = sc;
                    best = cand;
                }
            }
        }
    }

    // Refine with coordinate search on (left, top, right, bottom) at progressively finer steps.
    auto refine = [&](QRectF start, int quad) {
        std::array<double, 4> p{start.left(), start.top(), start.right(), start.bottom()};
        auto eval = [&](const std::array<double, 4> &q, int step) {
            return scoreAlignment(ref, refWorld, src, QRectF(QPointF(q[0], q[1]), QPointF(q[2], q[3])),
                                  step, quad);
        };
        double cur = eval(p, 2);
        for (double delta : {0.8, 0.35, 0.15, 0.06, 0.025, 0.01, 0.004}) {
            const int step = delta >= 0.15 ? 2 : 1;
            cur = eval(p, step);
            for (int iter = 0; iter < 8; ++iter) {
                bool improved = false;
                for (int mode = 0; mode < 3; ++mode) {
                    for (double sign : {-1.0, 1.0}) {
                        auto q = p;
                        if (mode == 0) { q[0] += sign * delta; q[2] += sign * delta; }
                        else if (mode == 1) { q[1] += sign * delta; q[3] += sign * delta; }
                        else {
                            const double cx = 0.5 * (q[0] + q[2]), cz = 0.5 * (q[1] + q[3]);
                            const double hw = 0.5 * (q[2] - q[0]) + sign * delta;
                            const double hh = hw * double(src.h) / double(src.w);
                            q = {cx - hw, cz - hh, cx + hw, cz + hh};
                        }
                        const double sc = eval(q, step);
                        if (sc > cur + 1e-6) { p = q; cur = sc; improved = true; }
                    }
                }
                for (int k = 0; k < 4; ++k) {
                    for (double sign : {-1.0, 1.0}) {
                        auto q = p;
                        q[k] += sign * delta * 0.5;
                        const double sc = eval(q, step);
                        if (sc > cur + 1e-6) { p = q; cur = sc; improved = true; }
                    }
                }
                if (!improved)
                    break;
            }
        }
        return std::pair<QRectF, double>{QRectF(QPointF(p[0], p[1]), QPointF(p[2], p[3])),
                                         eval(p, 1)};
    };

    const auto [finalRect, finalScore] = refine(best, -1);
    double minExcl = 1.0;
    double maxDrift = 0.0;
    for (int q = 0; q < 4; ++q) {
        const auto [qRect, qScore] = refine(finalRect, q);
        minExcl = std::min(minExcl, qScore);
        maxDrift = std::max({maxDrift,
                             std::abs(qRect.left() - finalRect.left()) / finalRect.width(),
                             std::abs(qRect.right() - finalRect.right()) / finalRect.width(),
                             std::abs(qRect.top() - finalRect.top()) / finalRect.height(),
                             std::abs(qRect.bottom() - finalRect.bottom()) / finalRect.height()});
    }
    return {finalRect, finalScore, minExcl, maxDrift};
}

} // namespace

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QTextStream out(stdout);
    try {
    const QStringList args = app.arguments();
    const QString romPath = args.size() > 1 ? args[1] : qEnvironmentVariable("LORDLY_TEST_ROM");
    const QString outDir = args.size() > 2 ? args[2] : QString{};
    if (romPath.isEmpty()) {
        out << "Usage: calibrate_map_images <rom.v64> [composite_out_dir]\n";
        return 1;
    }
    const auto rom = Rom::open(romPath);
    if (!outDir.isEmpty())
        QDir().mkpath(outDir);

    // Sanity check scenarios 1 and 19 against existing calibration, then calibrate all 8 excluded.
    const QVector<int> targets{1, 19, 39, 47, 48, 51, 52, 53, 60, 61};
    QMap<QByteArray, CalResult> cacheBySha;
    QJsonArray jsonOut;

    for (int key : targets) {
        const auto map = ScenarioMap::load(rom, key);
        if (!map.image) {
            out << "Key " << key << ": no image\n";
            continue;
        }
        const auto raw = rawMapImageBytes(rom, key);
        const auto sha = QString::fromLatin1(sha256(raw).toUpper());
        const auto field = Battlefield::load(rom, key);
        const double estW = std::max(map.bounds.width(), map.image->width * 0.21);
        const double estH = std::max(map.bounds.height(), map.image->height * 0.21);
        const QPointF center = map.bounds.center();
        const QRectF refWorld(center.x() - estW * 0.90, center.y() - estH * 0.90,
                              estW * 1.80, estH * 1.80);

        CalResult res;
        const QByteArray cacheKey = sha.toLatin1() + ":" + QByteArray::number(field.resourceKey());
        if (cacheBySha.contains(cacheKey)) {
            res = cacheBySha.value(cacheKey);
        } else {
            const QImage rendered = field.render(refWorld, 1024);
            const QImage sMapImg(reinterpret_cast<const uchar *>(map.image->rgba.constData()),
                                 map.image->width, map.image->height, map.image->width * 4,
                                 QImage::Format_RGBA8888);
            const auto refFeat = extractFeatures(rendered, false);
            const auto srcFeat = extractFeatures(sMapImg, true);
            res = calibrateOne(refFeat, refWorld, srcFeat, map.bounds);
            cacheBySha.insert(cacheKey, res);

            if (!outDir.isEmpty()) {
                QImage comp = field.render(res.worldBounds, 512).convertToFormat(QImage::Format_ARGB32);
                QPainter p(&comp);
                p.setOpacity(0.48);
                p.drawImage(comp.rect(), sMapImg);
                p.setOpacity(1.0);
                p.setPen(QPen(QColor("#ffe46b"), 2));
                for (int i = 0; i < map.points.size(); ++i) {
                    const double px = (map.points[i].x() - res.worldBounds.left()) / res.worldBounds.width() * comp.width();
                    const double py = (map.points[i].y() - res.worldBounds.top()) / res.worldBounds.height() * comp.height();
                    p.drawEllipse(QPointF(px, py), 5, 5);
                }
                comp.save(QDir(outDir).filePath(QString("key_%1_%2.png").arg(key).arg(map.imageName)));
            }
        }

        out << QString("Key %1 (%2 %3x%4): bounds=[%5, %6, %7, %8] fit=%9 excl=%10 drift=%11")
                   .arg(key).arg(map.imageName).arg(map.image->width).arg(map.image->height)
                   .arg(res.worldBounds.left(), 0, 'f', 4).arg(res.worldBounds.top(), 0, 'f', 4)
                   .arg(res.worldBounds.right(), 0, 'f', 4).arg(res.worldBounds.bottom(), 0, 'f', 4)
                   .arg(res.fitScore, 0, 'f', 4).arg(res.excludedScore, 0, 'f', 4)
                   .arg(res.maxDrift, 0, 'f', 5);
        if (map.imageBounds) {
            out << QString("  [existing: %1, %2, %3, %4]")
                       .arg(map.imageBounds->left(), 0, 'f', 4).arg(map.imageBounds->top(), 0, 'f', 4)
                       .arg(map.imageBounds->right(), 0, 'f', 4).arg(map.imageBounds->bottom(), 0, 'f', 4);
        }
        out << "\n";

        if (key != 1 && key != 19) {
            jsonOut.append(QJsonObject{
                {"scenario", key},
                {"width", map.image->width},
                {"height", map.image->height},
                {"imageSha256", sha},
                {"worldBounds", QJsonArray{res.worldBounds.left(), res.worldBounds.top(),
                                           res.worldBounds.right(), res.worldBounds.bottom()}},
                {"fitScore", res.fitScore},
                {"excludedRegionScore", res.excludedScore},
                {"maximumParameterDrift", res.maxDrift}});
        }
    }
    out << "\nJSON_START\n" << QJsonDocument(jsonOut).toJson(QJsonDocument::Indented) << "JSON_END\n";
    out.flush();
    return 0;
    } catch (const std::exception &e) {
        out << "ERROR: " << e.what() << "\n";
        out.flush();
        return 2;
    }
}
