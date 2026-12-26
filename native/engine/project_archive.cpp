#include "engine/project_archive.h"
#include "engine/rom.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QStringList>
#include <QtEndian>
#include <algorithm>
#include <limits>
#include <QtZlib/zlib.h>

namespace lordly {
namespace {

constexpr quint32 kLocalHeaderSig = 0x04034b50u;
constexpr quint32 kCentralHeaderSig = 0x02014b50u;
constexpr quint32 kEocdSig = 0x06054b50u;
constexpr quint16 kZipVersion = 20u;
constexpr quint16 kFlagUtf8 = 0x0800u;
constexpr quint16 kMethodStore = 0u;
constexpr quint16 kMethodDeflate = 8u;
constexpr quint16 kNeutralTime = 0x0000u; // 00:00:00
constexpr quint16 kNeutralDate = 0x0021u; // 1980-01-01
constexpr int kMaxZipEntries = 65535;
constexpr qint64 kMaxJsonBytes = 512LL * 1024 * 1024;

quint16 readLe16(const QByteArray &data, qsizetype offset) {
    return qFromLittleEndian<quint16>(reinterpret_cast<const uchar *>(data.constData() + offset));
}

quint32 readLe32(const QByteArray &data, qsizetype offset) {
    return qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(data.constData() + offset));
}

void appendLe16(QByteArray &out, quint16 value) {
    char buf[2];
    qToLittleEndian(value, reinterpret_cast<uchar *>(buf));
    out.append(buf, 2);
}

void appendLe32(QByteArray &out, quint32 value) {
    char buf[4];
    qToLittleEndian(value, reinterpret_cast<uchar *>(buf));
    out.append(buf, 4);
}

quint32 computeZipCrc32(const QByteArray &data) {
    uLong crc = ::crc32(0L, Z_NULL, 0);
    if (!data.isEmpty()) {
        qsizetype offset = 0;
        while (offset < data.size()) {
            const uInt chunk =
                uInt(std::min<qsizetype>(data.size() - offset, std::numeric_limits<uInt>::max()));
            crc = ::crc32(crc, reinterpret_cast<const Bytef *>(data.constData() + offset), chunk);
            offset += chunk;
        }
    }
    return quint32(crc);
}

void validateEntryPath(const QString &name) {
    if (name.isEmpty() || name.size() > 256)
        throw Error("Invalid archive entry path");
    if (name.startsWith('/') || name.endsWith('/') || name.contains('\\') || name.contains(':'))
        throw Error("Unsafe archive entry path: " + name);
    for (const QChar ch : name) {
        if (ch.unicode() < 0x20u || ch.unicode() == 0x7fu)
            throw Error("Control character in archive entry path");
    }
    const auto parts = name.split('/');
    for (const auto &part : parts) {
        if (part.isEmpty() || part == "." || part == "..")
            throw Error("Unsafe archive entry path: " + name);
    }
}

QByteArray rawDeflate(const QByteArray &input) {
    if (input.isEmpty())
        return {};
    z_stream stream{};
    if (deflateInit2(&stream, 6, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        throw Error("Failed to initialize ZIP compressor");
    QByteArray out(qsizetype(deflateBound(&stream, uLong(input.size()))), Qt::Uninitialized);
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(input.constData()));
    stream.avail_in = uInt(input.size());
    stream.next_out = reinterpret_cast<Bytef *>(out.data());
    stream.avail_out = uInt(out.size());
    const int status = deflate(&stream, Z_FINISH);
    const auto written = qsizetype(stream.total_out);
    deflateEnd(&stream);
    if (status != Z_STREAM_END)
        throw Error("Failed to compress ZIP archive entry");
    out.resize(written);
    return out;
}

QByteArray rawInflate(const QByteArray &input, qsizetype offset, quint32 compressedSize,
                      quint32 uncompressedSize) {
    if (uncompressedSize == 0) {
        if (compressedSize == 0)
            return {};
        // Valid empty raw-deflate stream (e.g. 0x03 0x00) still inflates to 0 bytes.
    }
    z_stream stream{};
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
        throw Error("Failed to initialize ZIP decompressor");
    QByteArray out(qsizetype(uncompressedSize), Qt::Uninitialized);
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(input.constData() + offset));
    stream.avail_in = uInt(compressedSize);
    Bytef dummy = 0;
    stream.next_out = uncompressedSize ? reinterpret_cast<Bytef *>(out.data()) : &dummy;
    stream.avail_out = uInt(uncompressedSize);
    const int status = inflate(&stream, Z_FINISH);
    const auto consumed = stream.total_in;
    const auto produced = stream.total_out;
    inflateEnd(&stream);
    if (status != Z_STREAM_END || produced != uncompressedSize || consumed != compressedSize)
        throw Error("Damaged or oversized ZIP archive entry");
    return out;
}

bool tryExternalizeBase64(QJsonValue &value, const QString &category, const QString &ext,
                          QMap<QString, QByteArray> &media) {
    if (!value.isString())
        return false;
    const QString text = value.toString();
    if (text.isEmpty())
        return false;
    const QByteArray raw = text.toLatin1();
    if (QString::fromLatin1(raw) != text)
        return false;
    const auto decoded = QByteArray::fromBase64Encoding(raw, QByteArray::AbortOnBase64DecodingErrors);
    if (decoded.decodingStatus != QByteArray::Base64DecodingStatus::Ok || decoded.decoded.isEmpty())
        return false;
    if (decoded.decoded.toBase64() != raw)
        return false;
    const QString hash = QString::fromLatin1(sha256(decoded.decoded));
    const QString path = QString("media/%1/%2.%3").arg(category, hash, ext);
    media.insert(path, decoded.decoded);
    value = QJsonObject{{"$media", path}};
    return true;
}

void externalizeObjectField(QJsonObject &obj, const QString &key, const QString &category,
                            const QString &ext, QMap<QString, QByteArray> &media) {
    if (!obj.contains(key))
        return;
    QJsonValue v = obj.value(key);
    if (tryExternalizeBase64(v, category, ext, media))
        obj[key] = v;
}

void externalizeStringMap(QJsonObject &obj, const QString &category, const QString &ext,
                          QMap<QString, QByteArray> &media) {
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        QJsonValue v = it.value();
        if (tryExternalizeBase64(v, category, ext, media))
            it.value() = v;
    }
}

void externalizeNamedKeysRecursive(QJsonValue &value, const QMap<QString, QPair<QString, QString>> &rules,
                                   QMap<QString, QByteArray> &media) {
    if (value.isObject()) {
        QJsonObject obj = value.toObject();
        for (auto it = obj.begin(); it != obj.end(); ++it) {
            const auto rule = rules.find(it.key());
            QJsonValue child = it.value();
            if (rule != rules.end() && child.isString()) {
                tryExternalizeBase64(child, rule->first, rule->second, media);
            } else {
                externalizeNamedKeysRecursive(child, rules, media);
            }
            it.value() = child;
        }
        value = obj;
    } else if (value.isArray()) {
        QJsonArray arr = value.toArray();
        for (int i = 0; i < arr.size(); ++i) {
            QJsonValue item = arr.at(i);
            externalizeNamedKeysRecursive(item, rules, media);
            arr[i] = item;
        }
        value = arr;
    }
}

void externalizeProjectMedia(QJsonObject &manifest, QMap<QString, QByteArray> &media) {
    // 1. spriteLibrary: pngBase64 (.png) and pixelsRgbaBase64 (.bin)
    if (manifest.contains("spriteLibrary")) {
        QJsonValue v = manifest.value("spriteLibrary");
        externalizeNamedKeysRecursive(
            v, {{"pngBase64", {"sprites", "png"}}, {"pixelsRgbaBase64", {"sprites", "bin"}}}, media);
        manifest["spriteLibrary"] = v;
    }

    // 2. categoryIcons: edits[*] strings, custom[*].pixels
    if (manifest.value("categoryIcons").isObject()) {
        auto cat = manifest.value("categoryIcons").toObject();
        if (cat.value("edits").isObject()) {
            auto edits = cat.value("edits").toObject();
            externalizeStringMap(edits, "icons", "bin", media);
            cat["edits"] = edits;
        }
        if (cat.value("custom").isObject()) {
            auto custom = cat.value("custom").toObject();
            for (auto it = custom.begin(); it != custom.end(); ++it) {
                if (it.value().isObject()) {
                    auto item = it.value().toObject();
                    externalizeObjectField(item, "pixels", "icons", "bin", media);
                    it.value() = item;
                }
            }
            cat["custom"] = custom;
        }
        manifest["categoryIcons"] = cat;
    }

    // 3. iconArtwork: edits[*] strings
    if (manifest.value("iconArtwork").isObject()) {
        auto icons = manifest.value("iconArtwork").toObject();
        if (icons.value("edits").isObject()) {
            auto edits = icons.value("edits").toObject();
            externalizeStringMap(edits, "icons", "bin", media);
            icons["edits"] = edits;
        }
        manifest["iconArtwork"] = icons;
    }

    // 4. avatarArtwork: edits[*].pixels (or direct string)
    if (manifest.value("avatarArtwork").isObject()) {
        QJsonValue v = manifest.value("avatarArtwork");
        externalizeNamedKeysRecursive(v, {{"pixels", {"portraits", "bin"}}}, media);
        manifest["avatarArtwork"] = v;
    }

    // 5. armyArtwork: edits[*] strings
    if (manifest.value("armyArtwork").isObject()) {
        auto army = manifest.value("armyArtwork").toObject();
        if (army.value("edits").isObject()) {
            auto edits = army.value("edits").toObject();
            externalizeStringMap(edits, "sprites", "bin", media);
            army["edits"] = edits;
        }
        manifest["armyArtwork"] = army;
    }

    // 6. combatArtwork: edits[*][*].color and .alpha
    if (manifest.value("combatArtwork").isObject()) {
        QJsonValue v = manifest.value("combatArtwork");
        externalizeNamedKeysRecursive(
            v, {{"color", {"animations", "bin"}}, {"alpha", {"animations", "bin"}}}, media);
        manifest["combatArtwork"] = v;
    }

    // 7. animationOverrides: artwork[*], controls.metadata/poses, sprites[*].data/palette
    if (manifest.value("animationOverrides").isObject()) {
        auto anim = manifest.value("animationOverrides").toObject();
        if (anim.value("artwork").isObject()) {
            auto art = anim.value("artwork").toObject();
            externalizeStringMap(art, "animations", "bin", media);
            anim["artwork"] = art;
        }
        if (anim.value("controls").isObject()) {
            auto ctrl = anim.value("controls").toObject();
            externalizeObjectField(ctrl, "metadata", "animations", "bin", media);
            externalizeObjectField(ctrl, "poses", "animations", "bin", media);
            anim["controls"] = ctrl;
        }
        if (anim.value("sprites").isObject()) {
            auto sprites = anim.value("sprites").toObject();
            for (auto it = sprites.begin(); it != sprites.end(); ++it) {
                if (it.value().isObject()) {
                    auto sp = it.value().toObject();
                    externalizeObjectField(sp, "data", "animations", "bin", media);
                    externalizeObjectField(sp, "palette", "animations", "bin", media);
                    it.value() = sp;
                }
            }
            anim["sprites"] = sprites;
        }
        manifest["animationOverrides"] = anim;
    }

    // 8. animationSequences: poseProgramBase64, decodedBase64, paletteRgba5551BeBase64
    if (manifest.value("animationSequences").isObject()) {
        QJsonValue v = manifest.value("animationSequences");
        externalizeNamedKeysRecursive(v,
                                      {{"poseProgramBase64", {"animations", "bin"}},
                                       {"decodedBase64", {"animations", "bin"}},
                                       {"paletteRgba5551BeBase64", {"animations", "bin"}}},
                                      media);
        manifest["animationSequences"] = v;
    }

    // 9. attacks: visuals (rgba), audio (pcm, state, enemyState, sequence, original, enemyOriginal)
    if (manifest.value("attacks").isObject()) {
        QJsonValue v = manifest.value("attacks");
        externalizeNamedKeysRecursive(v,
                                      {{"rgba", {"effects", "bin"}},
                                       {"pcm", {"audio", "pcm"}},
                                       {"state", {"audio", "bin"}},
                                       {"enemyState", {"audio", "bin"}},
                                       {"sequence", {"audio", "bin"}},
                                       {"original", {"audio", "bin"}},
                                       {"enemyOriginal", {"audio", "bin"}}},
                                      media);
        manifest["attacks"] = v;
    }

    // 10. customMusic: tracks[*].payload -> media/audio/<sha256>.lcbgm
    if (manifest.value("customMusic").isObject()) {
        QJsonValue v = manifest.value("customMusic");
        externalizeNamedKeysRecursive(
            v, {{"payload", {"audio", "lcbgm"}}, {"midiSource", {"audio", "mid"}}}, media);
        manifest["customMusic"] = v;
    }

    // 10. consumableEffects: visuals (pixels, palette)
    if (manifest.value("consumableEffects").isObject()) {
        auto cons = manifest.value("consumableEffects").toObject();
        if (cons.contains("visuals")) {
            QJsonValue v = cons.value("visuals");
            externalizeNamedKeysRecursive(
                v, {{"pixels", {"effects", "bin"}}, {"palette", {"effects", "bin"}}}, media);
            cons["visuals"] = v;
        }
        manifest["consumableEffects"] = cons;
    }

    // 11. campaignMap: artwork.background and artwork.icons[*].frames
    if (manifest.value("campaignMap").isObject()) {
        auto cmap = manifest.value("campaignMap").toObject();
        if (cmap.value("artwork").isObject()) {
            QJsonValue v = cmap.value("artwork");
            externalizeNamedKeysRecursive(
                v, {{"background", {"maps", "bin"}}, {"frames", {"maps", "bin"}}}, media);
            cmap["artwork"] = v;
        }
        manifest["campaignMap"] = cmap;
    }

    // 12. mapEdits: scenarios[*].paint
    if (manifest.value("mapEdits").isObject()) {
        QJsonValue v = manifest.value("mapEdits");
        externalizeNamedKeysRecursive(v, {{"paint", {"maps", "bin"}}}, media);
        manifest["mapEdits"] = v;
    }

    // 13. scenarioBattlefields: media, geometry, terrain, briefing, points, bounds
    if (manifest.value("scenarioBattlefields").isObject()) {
        QJsonValue v = manifest.value("scenarioBattlefields");
        externalizeNamedKeysRecursive(v,
                                      {{"media", {"maps", "bin"}},
                                       {"geometry", {"maps", "bin"}},
                                       {"terrain", {"maps", "bin"}},
                                       {"briefing", {"maps", "bin"}},
                                       {"points", {"maps", "bin"}},
                                       {"bounds", {"maps", "bin"}}},
                                      media);
        manifest["scenarioBattlefields"] = v;
    }

    // 14. sceneEvents: newCampaign.save (.sra battery save)
    if (manifest.value("sceneEvents").isObject()) {
        auto events = manifest.value("sceneEvents").toObject();
        if (events.value("newCampaign").isObject()) {
            auto nc = events.value("newCampaign").toObject();
            externalizeObjectField(nc, "save", "saves", "sra", media);
            events["newCampaign"] = nc;
        }
        manifest["sceneEvents"] = events;
    }
}

void rehydrateProjectMedia(QJsonValue &value, const QMap<QString, QByteArray> &entries,
                           qint64 &rehydratedBytes, qint64 maxTotalBytes) {
    if (value.isObject()) {
        QJsonObject obj = value.toObject();
        if (obj.size() == 1 && obj.contains("$media")) {
            const QJsonValue refVal = obj.value("$media");
            if (!refVal.isString())
                throw Error("Invalid project media reference");
            const QString ref = refVal.toString();
            if (!ref.startsWith("media/"))
                throw Error("Invalid project media reference: " + ref);
            validateEntryPath(ref);
            const auto it = entries.constFind(ref);
            if (it == entries.constEnd())
                throw Error("Missing project media entry: " + ref);
            const QByteArray b64 = it.value().toBase64();
            rehydratedBytes += b64.size();
            if (rehydratedBytes > maxTotalBytes)
                throw Error("Project media exceeds decoded size limit");
            value = QString::fromLatin1(b64);
            return;
        }
        for (auto it = obj.begin(); it != obj.end(); ++it) {
            QJsonValue child = it.value();
            rehydrateProjectMedia(child, entries, rehydratedBytes, maxTotalBytes);
            it.value() = child;
        }
        value = obj;
    } else if (value.isArray()) {
        QJsonArray arr = value.toArray();
        for (int i = 0; i < arr.size(); ++i) {
            QJsonValue item = arr.at(i);
            rehydrateProjectMedia(item, entries, rehydratedBytes, maxTotalBytes);
            arr[i] = item;
        }
        value = arr;
    }
}

} // namespace

bool isZipArchiveBytes(const QByteArray &bytes) {
    return bytes.size() >= 4 && bytes[0] == 'P' && bytes[1] == 'K' && bytes[2] == 0x03 &&
           bytes[3] == 0x04;
}

QByteArray writeZipArchive(const QMap<QString, QByteArray> &entries) {
    if (entries.size() > kMaxZipEntries)
        throw Error("Archive exceeds maximum entry count");

    QStringList ordered;
    ordered.reserve(entries.size());
    if (entries.contains("project.json"))
        ordered.append("project.json");
    for (auto it = entries.constBegin(); it != entries.constEnd(); ++it) {
        if (it.key() != "project.json")
            ordered.append(it.key());
    }

    struct Record {
        QByteArray name;
        quint16 method = kMethodStore;
        quint32 crc = 0;
        quint32 compressed = 0;
        quint32 uncompressed = 0;
        quint32 localOffset = 0;
    };

    QVector<Record> records;
    records.reserve(ordered.size());
    QByteArray out;

    for (const QString &entryName : ordered) {
        validateEntryPath(entryName);
        const QByteArray nameBytes = entryName.toUtf8();
        if (nameBytes.size() > 0xffff)
            throw Error("Archive entry path is too long: " + entryName);
        const QByteArray &raw = entries.value(entryName);
        if (quint64(raw.size()) > 0xffffffffULL)
            throw Error("Archive entry exceeds 4 GiB ZIP limit: " + entryName);

        const quint32 crc = computeZipCrc32(raw);
        quint16 method = kMethodStore;
        QByteArray payload = raw;
        if (!raw.isEmpty()) {
            const QByteArray deflated = rawDeflate(raw);
            if (deflated.size() < raw.size()) {
                method = kMethodDeflate;
                payload = deflated;
            }
        }

        if (quint64(out.size()) > 0xffffffffULL)
            throw Error("Archive exceeds 4 GiB ZIP limit");
        const quint32 localOffset = quint32(out.size());

        appendLe32(out, kLocalHeaderSig);
        appendLe16(out, kZipVersion);
        appendLe16(out, kFlagUtf8);
        appendLe16(out, method);
        appendLe16(out, kNeutralTime);
        appendLe16(out, kNeutralDate);
        appendLe32(out, crc);
        appendLe32(out, quint32(payload.size()));
        appendLe32(out, quint32(raw.size()));
        appendLe16(out, quint16(nameBytes.size()));
        appendLe16(out, 0);
        out.append(nameBytes);
        out.append(payload);

        records.append({nameBytes, method, crc, quint32(payload.size()), quint32(raw.size()),
                        localOffset});
    }

    if (quint64(out.size()) > 0xffffffffULL)
        throw Error("Archive exceeds 4 GiB ZIP limit");
    const quint32 cdOffset = quint32(out.size());

    for (const auto &r : records) {
        appendLe32(out, kCentralHeaderSig);
        appendLe16(out, kZipVersion);
        appendLe16(out, kZipVersion);
        appendLe16(out, kFlagUtf8);
        appendLe16(out, r.method);
        appendLe16(out, kNeutralTime);
        appendLe16(out, kNeutralDate);
        appendLe32(out, r.crc);
        appendLe32(out, r.compressed);
        appendLe32(out, r.uncompressed);
        appendLe16(out, quint16(r.name.size()));
        appendLe16(out, 0);
        appendLe16(out, 0);
        appendLe16(out, 0);
        appendLe16(out, 0);
        appendLe32(out, 0);
        appendLe32(out, r.localOffset);
        out.append(r.name);
    }

    const quint32 cdSize = quint32(out.size() - qsizetype(cdOffset));
    appendLe32(out, kEocdSig);
    appendLe16(out, 0);
    appendLe16(out, 0);
    appendLe16(out, quint16(records.size()));
    appendLe16(out, quint16(records.size()));
    appendLe32(out, cdSize);
    appendLe32(out, cdOffset);
    appendLe16(out, 0);

    return out;
}

QMap<QString, QByteArray> readZipArchive(const QByteArray &bytes, qint64 maxTotalUncompressed) {
    if (bytes.size() < 22 || !isZipArchiveBytes(bytes))
        throw Error("Not a valid ZIP project archive");

    const qsizetype minEocd = std::max<qsizetype>(0, bytes.size() - 65557);
    qsizetype eocdPos = -1;
    for (qsizetype pos = bytes.size() - 22; pos >= minEocd; --pos) {
        if (readLe32(bytes, pos) == kEocdSig) {
            const quint16 commentLen = readLe16(bytes, pos + 20);
            if (pos + 22 + qsizetype(commentLen) == bytes.size()) {
                eocdPos = pos;
                break;
            }
        }
    }
    if (eocdPos < 0)
        throw Error("Damaged ZIP project archive (missing end of central directory)");

    const quint16 diskNum = readLe16(bytes, eocdPos + 4);
    const quint16 cdDisk = readLe16(bytes, eocdPos + 6);
    const quint16 diskEntries = readLe16(bytes, eocdPos + 8);
    const quint16 totalEntries = readLe16(bytes, eocdPos + 10);
    const quint32 cdSize = readLe32(bytes, eocdPos + 12);
    const quint32 cdOffset = readLe32(bytes, eocdPos + 16);

    if (diskNum != 0 || cdDisk != 0 || diskEntries != totalEntries || totalEntries == 0xffffu ||
        cdSize == 0xffffffffu || cdOffset == 0xffffffffu)
        throw Error("Unsupported multi-disk or ZIP64 project archive");
    if (qint64(cdOffset) + qint64(cdSize) > eocdPos)
        throw Error("Damaged ZIP central directory bounds");

    QMap<QString, QByteArray> result;
    qint64 totalUncompressed = 0;
    qsizetype pos = qsizetype(cdOffset);
    const qsizetype cdEnd = qsizetype(cdOffset) + qsizetype(cdSize);

    for (quint16 i = 0; i < totalEntries; ++i) {
        if (pos + 46 > cdEnd || readLe32(bytes, pos) != kCentralHeaderSig)
            throw Error("Damaged ZIP central directory entry");
        const quint16 flags = readLe16(bytes, pos + 8);
        const quint16 method = readLe16(bytes, pos + 10);
        const quint32 crc = readLe32(bytes, pos + 16);
        const quint32 compSize = readLe32(bytes, pos + 20);
        const quint32 uncompSize = readLe32(bytes, pos + 24);
        const quint16 nameLen = readLe16(bytes, pos + 28);
        const quint16 extraLen = readLe16(bytes, pos + 30);
        const quint16 commentLen = readLe16(bytes, pos + 32);
        const quint32 localOffset = readLe32(bytes, pos + 42);

        if (flags & 1u)
            throw Error("Encrypted ZIP project archives are not supported");
        if (method != kMethodStore && method != kMethodDeflate)
            throw Error("Unsupported ZIP compression method in project archive");
        if (compSize == 0xffffffffu || uncompSize == 0xffffffffu || localOffset == 0xffffffffu)
            throw Error("ZIP64 project entries are not supported");

        const qsizetype headerEnd = pos + 46 + nameLen + extraLen + commentLen;
        if (headerEnd > cdEnd)
            throw Error("Truncated ZIP central directory entry");

        const QByteArray nameBytes = bytes.mid(pos + 46, nameLen);
        const QString name = QString::fromUtf8(nameBytes);
        if (name.toUtf8() != nameBytes)
            throw Error("Invalid UTF-8 entry name in ZIP archive");
        const bool isDir = name.endsWith('/');
        validateEntryPath(isDir ? name.chopped(1) : name);
        if (!isDir && result.contains(name))
            throw Error("Duplicate entry in ZIP project archive: " + name);

        totalUncompressed += qint64(uncompSize);
        if (totalUncompressed > maxTotalUncompressed)
            throw Error("Project archive exceeds decoded size limit");

        if (qint64(localOffset) + 30 > cdOffset || readLe32(bytes, qsizetype(localOffset)) != kLocalHeaderSig)
            throw Error("Damaged ZIP local file header: " + name);
        const quint16 localFlags = readLe16(bytes, qsizetype(localOffset) + 6);
        const quint16 localMethod = readLe16(bytes, qsizetype(localOffset) + 8);
        const quint32 localCrc = readLe32(bytes, qsizetype(localOffset) + 14);
        const quint32 localComp = readLe32(bytes, qsizetype(localOffset) + 18);
        const quint32 localUncomp = readLe32(bytes, qsizetype(localOffset) + 22);
        const quint16 localNameLen = readLe16(bytes, qsizetype(localOffset) + 26);
        const quint16 localExtraLen = readLe16(bytes, qsizetype(localOffset) + 28);

        if (localMethod != method || localNameLen != nameLen)
            throw Error("Mismatched ZIP local header: " + name);
        if (!(localFlags & 8u) &&
            (localCrc != crc || localComp != compSize || localUncomp != uncompSize))
            throw Error("Mismatched ZIP entry metadata: " + name);

        const qsizetype dataStart = qsizetype(localOffset) + 30 + localNameLen + localExtraLen;
        if (dataStart > cdOffset || bytes.mid(qsizetype(localOffset) + 30, localNameLen) != nameBytes)
            throw Error("Mismatched ZIP entry name: " + name);
        if (qint64(dataStart) + qint64(compSize) > cdOffset)
            throw Error("Truncated ZIP entry payload: " + name);

        QByteArray data;
        if (method == kMethodStore) {
            if (compSize != uncompSize)
                throw Error("Damaged stored ZIP entry: " + name);
            data = bytes.mid(dataStart, qsizetype(uncompSize));
        } else {
            data = rawInflate(bytes, dataStart, compSize, uncompSize);
        }

        if (computeZipCrc32(data) != crc)
            throw Error("Corrupted ZIP entry checksum: " + name);

        if (isDir) {
            if (!data.isEmpty())
                throw Error("Directory entry in ZIP archive has non-empty payload: " + name);
        } else {
            result.insert(name, std::move(data));
        }
        pos = headerEnd;
    }

    if (pos != cdEnd)
        throw Error("Trailing bytes in ZIP central directory");
    return result;
}

QByteArray packProjectArchive(QJsonObject manifest) {
    manifest.remove("sourcePath");
    QMap<QString, QByteArray> media;
    externalizeProjectMedia(manifest, media);

    const QByteArray jsonBytes = QJsonDocument(manifest).toJson(QJsonDocument::Indented);
    if (jsonBytes.size() > kMaxJsonBytes)
        throw Error("Project exceeds the 512 MiB document limit");

    QMap<QString, QByteArray> entries = std::move(media);
    entries.insert("project.json", jsonBytes);
    return writeZipArchive(entries);
}

QJsonObject unpackProjectArchive(const QByteArray &zipBytes, qint64 maxTotalUncompressed) {
    const auto entries = readZipArchive(zipBytes, maxTotalUncompressed);
    if (!entries.contains("project.json"))
        throw Error("Project archive is missing project.json");

    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(entries.value("project.json"), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        throw Error("Invalid project.json in archive: " + error.errorString());

    QJsonValue root = doc.object();
    qint64 rehydratedBytes = entries.value("project.json").size();
    rehydrateProjectMedia(root, entries, rehydratedBytes, maxTotalUncompressed);
    return root.toObject();
}

} // namespace lordly
