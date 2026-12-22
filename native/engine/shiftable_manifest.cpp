#include "engine/shiftable_manifest.h"
#include "engine/promotion.h"
#include "rebuild/shiftable_linker.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>

namespace lordly {

namespace {
constexpr char kMagic[8] = {'L', 'C', 'B', 'F', '0', '0', '0', '1'};
constexpr quint32 kFlagCompressed = 1U;
} // namespace

bool ShiftableManifest::empty() const {
    return bugfixes.isEmpty() && gameRules.isEmpty() && !experiencePercent.has_value() &&
           !displayLuck.has_value() && !displayAlignment.has_value() && !fatigueTierHud.has_value() &&
           !bgmVolumePercent.has_value() && battleBgm.isEmpty() && portalSpawner.isEmpty() &&
           shiftedScopes.isEmpty();
}

QJsonObject ShiftableManifest::toJson() const {
    QStringList sortedFixes = bugfixes.values();
    sortedFixes.sort();
    QStringList sortedScopes = shiftedScopes;
    sortedScopes.sort();
    QJsonObject obj{{"version", int(formatVersion)}};
    if (!sortedFixes.isEmpty())
        obj["bugfixes"] = QJsonArray::fromStringList(sortedFixes);
    if (!gameRules.isEmpty())
        obj["gameRules"] = gameRules;
    if (experiencePercent.has_value())
        obj["experiencePercent"] = *experiencePercent;
    if (displayLuck.has_value())
        obj["displayLuck"] = *displayLuck;
    if (displayAlignment.has_value())
        obj["displayAlignment"] = *displayAlignment;
    if (fatigueTierHud.has_value())
        obj["fatigueTierHud"] = *fatigueTierHud;
    if (bgmVolumePercent.has_value())
        obj["bgmVolumePercent"] = *bgmVolumePercent;
    if (!battleBgm.isEmpty())
        obj["battleBgm"] = battleBgm;
    if (!portalSpawner.isEmpty())
        obj["portalSpawner"] = portalSpawner;
    if (!sortedScopes.isEmpty())
        obj["shiftedScopes"] = QJsonArray::fromStringList(sortedScopes);
    return obj;
}

ShiftableManifest ShiftableManifest::fromJson(const QJsonObject &json) {
    if (json["version"].toInt() != int(formatVersion))
        throw Error("Unsupported LCBF0001 manifest version");
    ShiftableManifest out;
    for (const auto &v : json["bugfixes"].toArray())
        out.bugfixes.insert(v.toString());
    if (json["gameRules"].isObject())
        out.gameRules = json["gameRules"].toObject();
    if (json.contains("experiencePercent"))
        out.experiencePercent = json["experiencePercent"].toInt();
    if (json.contains("displayLuck"))
        out.displayLuck = json["displayLuck"].toBool();
    if (json.contains("displayAlignment"))
        out.displayAlignment = json["displayAlignment"].toBool();
    if (json.contains("fatigueTierHud"))
        out.fatigueTierHud = json["fatigueTierHud"].toBool();
    if (json.contains("bgmVolumePercent"))
        out.bgmVolumePercent = json["bgmVolumePercent"].toInt();
    if (json["battleBgm"].isObject())
        out.battleBgm = json["battleBgm"].toObject();
    if (json["portalSpawner"].isObject())
        out.portalSpawner = json["portalSpawner"].toObject();
    for (const auto &v : json["shiftedScopes"].toArray())
        out.shiftedScopes.append(v.toString());
    return out;
}

QByteArray ShiftableManifest::structuralLayoutHash(const LinkedLayout &layout) {
    auto json = layout.toJson();
    json.remove("candidateSha256");
    return QByteArray::fromHex(sha256(QJsonDocument(json).toJson(QJsonDocument::Compact)));
}

std::optional<ShiftableManifest> ShiftableManifest::read(const Rom &rom) {
    const auto &b = rom.bytes();
    if (b.size() < qsizetype(descriptorOffset + headerSize) ||
        b.mid(qsizetype(descriptorOffset), 8) != QByteArray(kMagic, 8))
        return std::nullopt;
    const auto h = b.mid(qsizetype(descriptorOffset), qsizetype(headerSize));
    if (u32(h, 8) != formatVersion || crc32(h.first(92)) != u32(h, 92))
        throw Error("LCBF0001 shiftable manifest header checksum failed");
    const quint32 payloadOffset = u32(h, 12);
    const quint32 payloadSize = u32(h, 16);
    const quint32 flags = u32(h, 20);
    const quint32 expectedCrc = u32(h, 24);
    const QByteArray layoutHash = h.mid(28, 32);
    const QByteArray expectedSha = h.mid(60, 32);
    if (!payloadSize || payloadSize > 1024U * 1024U)
        throw Error("Invalid LCBF0001 shiftable manifest payload size");
    const bool isInline = (payloadOffset == descriptorOffset + headerSize);
    if (isInline) {
        if (payloadSize > inlinePayloadCapacity)
            throw Error("Inline LCBF0001 payload exceeds reserved slot");
    } else {
        if ((payloadOffset & 15U) || payloadOffset < 0x2800000U ||
            quint64(payloadOffset) + payloadSize > quint64(b.size()))
            throw Error("Spilled LCBF0001 payload is outside cartridge bounds");
    }
    const QByteArray raw = b.mid(qsizetype(payloadOffset), qsizetype(payloadSize));
    if (crc32(raw) != expectedCrc || QByteArray::fromHex(sha256(raw)) != expectedSha)
        throw Error("LCBF0001 shiftable manifest payload checksum failed");
    const QByteArray jsonBytes = (flags & kFlagCompressed) ? qUncompress(raw) : raw;
    if (jsonBytes.isEmpty())
        throw Error("Failed to decompress LCBF0001 shiftable manifest");
    const auto doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject())
        throw Error("Malformed LCBF0001 shiftable manifest JSON");
    auto manifest = fromJson(doc.object());
    manifest.structuralLayoutSha256 = layoutHash;
    if (!isInline) {
        manifest.payloadRomOffset = payloadOffset;
        manifest.payloadRomSize = (payloadSize + 15U) & ~15U;
    }
    return manifest;
}

void ShiftableManifest::remove(QByteArray &image) {
    if (image.size() < qsizetype(reservedEnd))
        return;
    if (image.mid(qsizetype(descriptorOffset), 8) == QByteArray(kMagic, 8)) {
        const auto h = image.mid(qsizetype(descriptorOffset), qsizetype(headerSize));
        if (crc32(h.first(92)) == u32(h, 92)) {
            const quint32 payloadOffset = u32(h, 12);
            const quint32 payloadSize = u32(h, 16);
            const quint32 padded = (payloadSize + 15U) & ~15U;
            if (payloadOffset >= 0x2800000U && quint64(payloadOffset) + padded <= quint64(image.size()))
                image.replace(qsizetype(payloadOffset), qsizetype(padded), QByteArray(qsizetype(padded), char(-1)));
        }
    }
    image.replace(qsizetype(descriptorOffset), qsizetype(reservedEnd - descriptorOffset),
                  QByteArray(qsizetype(reservedEnd - descriptorOffset), char(-1)));
    while (image.size() > 0x2800000 && quint8(image.back()) == 0xff)
        image.chop(1);
    while (image.size() % 16)
        image.append(char(-1));
}

void ShiftableManifest::write(QByteArray &image, const ShiftableManifest &manifest) {
    if (image.size() < qsizetype(reservedEnd))
        throw Error("ROM image is too small for LCBF0001 manifest slot");
    remove(image);
    if (manifest.empty())
        return;
    const QByteArray jsonBytes = QJsonDocument(manifest.toJson()).toJson(QJsonDocument::Compact);
    const QByteArray compressed = qCompress(jsonBytes, 9);
    const bool useCompressed = !compressed.isEmpty() && compressed.size() < jsonBytes.size();
    const QByteArray payload = useCompressed ? compressed : jsonBytes;
    const quint32 flags = useCompressed ? kFlagCompressed : 0U;
    quint32 payloadOffset = descriptorOffset + headerSize;
    if (quint32(payload.size()) <= inlinePayloadCapacity) {
        image.replace(qsizetype(payloadOffset), payload.size(), payload);
    } else {
        while (image.size() % 16)
            image.append(char(-1));
        payloadOffset = quint32(image.size());
        const quint32 padded = (quint32(payload.size()) + 15U) & ~15U;
        if (quint64(payloadOffset) + padded > 0x04000000ULL)
            throw Error("LCBF0001 manifest payload exceeds 64 MiB cartridge ceiling");
        image.append(payload);
        if (padded > quint32(payload.size()))
            image.append(QByteArray(qsizetype(padded - quint32(payload.size())), char(-1)));
    }
    QByteArray h(qsizetype(headerSize), 0);
    h.replace(0, 8, QByteArray(kMagic, 8));
    put32(h, 8, formatVersion);
    put32(h, 12, payloadOffset);
    put32(h, 16, quint32(payload.size()));
    put32(h, 20, flags);
    put32(h, 24, crc32(payload));
    if (manifest.structuralLayoutSha256.size() == 32)
        h.replace(28, 32, manifest.structuralLayoutSha256);
    h.replace(60, 32, QByteArray::fromHex(sha256(payload)));
    put32(h, 92, crc32(h.first(92)));
    image.replace(qsizetype(descriptorOffset), qsizetype(headerSize), h);
}

} // namespace lordly
