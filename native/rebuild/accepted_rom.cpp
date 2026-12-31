#include "rebuild/accepted_rom.h"
#include "engine/rom.h"
#include <QFile>
#include <QVector>
#include <algorithm>
#include <cstring>
namespace lordly {
namespace {
struct Region {
    quint32 start;
    QByteArray bytes;
    bool code;
};
const QVector<Region> &acceptedRegions() {
    static const auto regions = [] {
        QFile file(":/generated/accepted-rom.bin");
        if (!file.open(QIODevice::ReadOnly)) throw Error("Missing compiled accepted C baseline");
        const auto compiled = file.readAll();
        if (compiled.size() < 44 || !compiled.startsWith("LCCODE01"))
            throw Error("Invalid accepted C baseline header");
        const auto count = u32(compiled, 8);
        if (!count || count > 16384) throw Error("Invalid accepted C baseline count");
        QVector<Region> result;
        result.reserve(count);
        qsizetype at = 44;
        for (quint32 i = 0; i < count; ++i) {
            if (at + 16 > compiled.size()) throw Error("Truncated accepted C baseline directory");
            const auto start = u32(compiled, at), size = u32(compiled, at + 8), code = u32(compiled, at + 12);
            at += 16;
            if (!size || code > 1 || (code && (size & 3)) || quint64(at) + size > quint64(compiled.size()) ||
                (!result.isEmpty() && start < result.last().start))
                throw Error("Invalid accepted C baseline allocation");
            result.append({start, compiled.mid(at, size), code != 0});
            at += size;
        }
        if (at != compiled.size()) throw Error("Unexpected accepted C baseline tail");
        return result;
    }();
    return regions;
}
}
QByteArray acceptedRomBytes(int offset, int size) {
    if (size < 0) throw Error("Accepted C region exceeds owner");
    if (size == 0) return {};
    const auto &regions = acceptedRegions();
    auto it = std::upper_bound(regions.cbegin(), regions.cend(), offset,
                               [](int at, const Region &r) { return qint64(at) < r.start; });
    if (it == regions.cbegin()) throw Error("Missing accepted C region");
    --it;
    QByteArray out;
    out.reserve(size);
    qint64 cursor = offset;
    const qint64 end = qint64(offset) + size;
    while (cursor < end) {
        if (it == regions.cend() || cursor < it->start || cursor >= it->start + it->bytes.size())
            throw Error("Accepted C region exceeds owner");
        const qint64 take = std::min(end, qint64(it->start) + it->bytes.size()) - cursor;
        out.append(it->bytes.mid(qsizetype(cursor - it->start), qsizetype(take)));
        cursor += take;
        ++it;
    }
    return out;
}
void restoreAcceptedRomRange(QByteArray &image, quint32 offset, quint32 size) {
    if (!size)
        return;
    const quint64 rangeEnd = std::min<quint64>(quint64(offset) + size, quint64(image.size()));
    if (offset >= rangeEnd)
        return;
    const auto &regions = acceptedRegions();
    auto it = std::upper_bound(regions.cbegin(), regions.cend(), offset,
                               [](quint32 at, const Region &r) { return at < r.start; });
    if (it != regions.cbegin())
        --it;
    for (; it != regions.cend() && quint64(it->start) < rangeEnd; ++it) {
        const quint64 rStart = it->start;
        const quint64 rEnd = rStart + quint64(it->bytes.size());
        if (rEnd <= offset)
            continue;
        const quint64 lo = std::max<quint64>(offset, rStart);
        const quint64 hi = std::min<quint64>(rangeEnd, rEnd);
        if (hi > lo)
            image.replace(qsizetype(lo), qsizetype(hi - lo),
                          it->bytes.mid(qsizetype(lo - rStart), qsizetype(hi - lo)));
    }
}
void restoreAcceptedRomSlice(QByteArray &slice, quint32 romOffset) {
    if (slice.isEmpty())
        return;
    const quint64 rangeStart = romOffset;
    const quint64 rangeEnd = rangeStart + quint64(slice.size());
    const auto &regions = acceptedRegions();
    auto it = std::upper_bound(regions.cbegin(), regions.cend(), romOffset,
                               [](quint32 at, const Region &r) { return at < r.start; });
    if (it != regions.cbegin())
        --it;
    char *dst = nullptr;
    for (; it != regions.cend() && quint64(it->start) < rangeEnd; ++it) {
        const quint64 rStart = it->start;
        const quint64 rEnd = rStart + quint64(it->bytes.size());
        if (rEnd <= rangeStart)
            continue;
        const quint64 lo = std::max(rangeStart, rStart);
        const quint64 hi = std::min(rangeEnd, rEnd);
        if (hi > lo) {
            if (!dst)
                dst = slice.data();
            std::memcpy(dst + qsizetype(lo - rangeStart),
                        it->bytes.constData() + qsizetype(lo - rStart),
                        size_t(hi - lo));
        }
    }
}
AcceptedRomCoverage applyAcceptedRom(QByteArray &image) {
    AcceptedRomCoverage result;
    for (const auto &r : acceptedRegions()) {
        if (r.start + r.bytes.size() > image.size()) throw Error("Invalid accepted C baseline allocation");
        if (image.mid(r.start, r.bytes.size()) == r.bytes) {
            image.replace(r.start, r.bytes.size(), r.bytes);
            if (r.code) ++result.codeRegions;
            else ++result.dataRegions;
        } else {
            ++result.retainedRegions;
        }
    }
    return result;
}
}
