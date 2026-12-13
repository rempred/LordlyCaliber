#include "engine/scene_chapter_card.h"
#include "engine/image.h"
#include <QPainter>
#include <cstring>
#include "game/images/stride.h"
#include <algorithm>

namespace lordly {
namespace {
// Chapter images use the four-bit stride for every unknown format.
int chapterStride(int format, int width) {
    return int(lordly_image_stride(format > 3 ? 0 : format, unsigned(width)));
}

QByteArray resource(const Rom &rom, quint32 key) {
    const quint64 at = 0x594280ULL + key;
    if (!key || at + 4 > quint64(rom.bytes().size()))
        throw Error("Title image resource lies outside the ROM");
    const auto size = u32(rom.bytes(), at);
    if (size > 0x200000 || at + 4 + size > quint64(rom.bytes().size()))
        throw Error("Title image resource exceeds its allocation");
    return rom.bytes().mid(at + 4, size);
}
QImage nativeImage(const QByteArray &bytes) {
    const auto raster = decodeN64Image(bytes);
    QImage image(reinterpret_cast<const uchar *>(raster.rgba.constData()), raster.width,
                 raster.height, raster.width * 4, QImage::Format_RGBA8888);
    return image.copy();
}
QImage coverageImage(const QByteArray &b, QColor ink) {
    const int w = u16(b, 4), h = u16(b, 6), stride = chapterStride(u8(b, 3), w);
    if (u8(b, 3) != 1 || b.size() < 8 + stride * h)
        throw Error("Title lettering requires an eight-bit coverage texture");
    QImage result(w, h, QImage::Format_RGBA8888);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            ink.setAlpha(u8(b, 8 + y * stride + x));
            result.setPixelColor(x, y, ink);
        }
    return result;
}
} // namespace
SceneChapterCard::SceneChapterCard(const Rom &rom, int selector, int scenario, int sequenceBefore)
    : selector_(selector) {
    const auto directory = resource(rom, 0x1890c90);
    auto load = [&](int child) {
        if (child < 0 || child >= directory.size() / 4)
            throw Error("Mission title has no image for the selected scenario");
        const auto packed = resource(rom, u32(directory, child * 4));
        const auto size = u32(packed, 0);
        if (size < 8 || size > 0x200000)
            throw Error("Title image exceeds the preview budget");
        auto result = decodeLzss(packed.mid(4), size);
        if (result.first(2) != "64")
            throw Error("Invalid title image header");
        const int w = u16(result, 4), h = u16(result, 6);
        const auto stride = chapterStride(u8(result, 3), w);
        if (w < 1 || h < 1 || w > 640 || h > 480 || stride * h + 8 > result.size())
            throw Error("Invalid title texture dimensions");
        return result;
    };
    const int variant = selector - 1073;
    if (variant == 5) {
        const int sequence = quint8(sequenceBefore + 1);
        if (sequence >= 100 || scenario < 0)
            throw Error("Mission title requires a scenario and a two-digit mission number");
        mission_[0] = coverageImage(load(32 + scenario), Qt::white);
        mission_[1] = coverageImage(load(30), Qt::white);
        load(31); // The retail owner also loads this image and releases it with the title.
        if (sequence >= 10)
            mission_[3] = coverageImage(load(20 + sequence / 10), Qt::white);
        mission_[4] = coverageImage(load(20 + sequence % 10), Qt::white);
        companionBase_ = nativeImage(load(19));
        companionPattern_ = nativeImage(load(18));
        companionOverlay_ = coverageImage(load(17), Qt::black);
        if (companionPattern_.size() != QSize(160, 120))
            throw Error("Mission companion requires a 160 by 120 scrolling texture");
        return;
    }
    if (variant < 0 || variant > 4)
        throw Error("Invalid chapter card selector");
    count_ = variant == 4 ? 4 : 3;
    source_[0] = load(0);
    for (int i = 1; i <= count_; ++i) {
        source_[i] = load(variant * 3 + i);
        pixels_[i] = source_[i];
    }
    x_[1] = 160 - u16(source_[1], 4) / 2;
    y_[1] = 120 - u16(source_[1], 6) / 2 - 16 * count_;
    for (int i = 2; i <= count_; ++i) {
        if (u8(source_[i], 3) != 1 || u8(source_[0], 3) != 1 ||
            u16(source_[i], 6) > u16(source_[0], 6))
            throw Error("Chapter reveal needs compatible byte textures and mask rows");
    }
}
void SceneChapterCard::startFade() {
    ticks_[1] = 85;
    alpha_[1] = 0;
    step_[1] = 3;
}
void SceneChapterCard::startReveal() {
    if (selector_ == 1078)
        throw Error("Mission entry has no chapter reveal buffers");
    for (int i = 2; i <= count_; ++i) {
        const int width = u16(source_[i], 4), height = u16(source_[i], 6);
        std::memset(pixels_[i].data() + 8, 0, chapterStride(1, width) * height);
        x_[i] = 160 - width / 2;
        y_[i] = y_[1] + (i - 1) * 32 + 12;
        ticks_[i] = width + u16(source_[0], 4);
    }
    if (selector_ == 1077) {
        x_[2] -= 30;
        x_[4] += 30;
    }
}
bool SceneChapterCard::revealing() const {
    return std::any_of(ticks_.begin() + 2, ticks_.end(), [](quint16 ticks) { return ticks != 0; });
}
void SceneChapterCard::advanceReveal() {
    // ROM 0x289ecc advances just the first unfinished line each frame.
    int slot = 2;
    while (!ticks_[slot]) ++slot;
    const int left = ticks_[slot] = std::max(0, int(ticks_[slot]) - 2);
    if (left == 2) {
        pixels_[slot] = source_[slot];
        return;
    }
    if (!left) return;
    const int width = u16(source_[slot], 4), height = u16(source_[slot], 6);
    const int maskWidth = u16(source_[0], 4), stride = chapterStride(1, width);
    const int band = std::min(maskWidth, width + maskWidth - left);
    const int first = std::max(0, width - left);
    const auto *mask = reinterpret_cast<const uchar *>(source_[0].constData()) + 8;
    const auto *src = reinterpret_cast<const uchar *>(source_[slot].constData()) + 8;
    auto *dst = reinterpret_cast<uchar *>(pixels_[slot].data()) + 8;
    for (int y = 0; y < height; ++y) {
        const int at = y * stride + first;
        dst[at] = src[at];
        if (at) dst[at - 1] = src[at - 1];
        for (int x = 0; x < std::min(band, left); ++x) {
            // Keep the preview random sequence local so seeking is repeatable.
            random_ = 1664525U * random_ + 1013904223U;
            const int chance = (random_ >> 16) % 90;
            const int coverage = mask[(y + 1) * maskWidth - band + x] * (chance * chance % 90) / 50;
            const int value = std::min(255, coverage) * src[at + x] / 255;
            dst[at + x] = std::max(dst[at + x], uchar(value));
        }
    }
}
void SceneChapterCard::advance() {
    if (ticks_[1]) {
        --ticks_[1];
        alpha_[1] += step_[1];
    }
    if (revealing())
        advanceReveal();
    if (selector_ == 1078) {
        scrollA_ = (scrollA_ + 322) % 19200;
        scrollB_ = (scrollB_ + 318) % 19200;
    }
}
QImage SceneChapterCard::render() const {
    QImage frame(320, 240, QImage::Format_RGBA8888);
    frame.fill(Qt::transparent);
    QPainter p(&frame);
    p.setClipRect(0, 0, 319, 239);
    if (selector_ != 1078) {
        p.setOpacity(quint8(alpha_[1]) / 255.);
        for (int i = 1; i <= count_; ++i) {
            if (!x_[i] && !y_[i])
                continue;
            p.drawImage(x_[i], y_[i], coverageImage(pixels_[i], Qt::white));
        }
        return frame;
    }
    p.drawImage(0, 0, companionBase_);
    p.setOpacity(96. / 255);
    for (int offset : {scrollA_, scrollB_}) {
        QImage tile(160, 120, QImage::Format_RGBA8888);
        for (int y = 0; y < 120; ++y) {
            const int first = (offset + 160 * y) % 19200, count = std::min(160, 19200 - first);
            std::memcpy(tile.scanLine(y), companionPattern_.constBits() + 4 * first, 4 * count);
            if (count < 160)
                std::memcpy(tile.scanLine(y) + 4 * count, companionPattern_.constBits(),
                            4 * (160 - count));
        }
        for (int y : {0, 120})
            for (int x : {0, 160})
                p.drawImage(x, y, tile);
    }
    p.setOpacity(1);
    // The final intensity layer uses its texture as coverage.
    p.drawImage(0, 0, companionOverlay_);
    int x = (320 - mission_[1].width() - mission_[3].width() - mission_[4].width()) / 2;
    p.drawImage(x, 60, mission_[1]);
    x += mission_[1].width();
    if (!mission_[3].isNull()) {
        p.drawImage(x, 61, mission_[3]);
        x += mission_[3].width();
    }
    p.drawImage(x, 61, mission_[4]);
    p.drawImage((320 - mission_[0].width()) / 2, 110, mission_[0]);
    return frame;
}
} // namespace lordly
