#include "rebuild/accepted_rom.h"
#include "engine/attack_data.h"
#include "engine/class_data.h"
#include "engine/animation_override_image.h"
#include "engine/shiftable_manifest.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <tuple>
namespace lordly {
namespace {
bool digestMatches(const QByteArray &bytes, const QJsonObject &object, const QString &field) {
    return sha256(bytes) == object[field].toString().toLatin1();
}
bool filled(const QByteArray &bytes, int size, char value) {
    return bytes == QByteArray(size, value);
}
auto sortKey(const AnimationOverrideImage::Row &r) {
    return std::tuple(r[0], r[1], r[2], r[3] ? 0 : 1, r[7], r[4]);
}
} // namespace
QByteArray AnimationOverrideImage::source(const QString &name) {
    QFile file(":/game/art/" + name);
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing animation override source: " + name);
    return file.readAll();
}
QJsonObject AnimationOverrideImage::definition() {
    static const auto value = QJsonDocument::fromJson(source("animation-overrides.json")).object();
    if (value["version"] != 3 || value["sites"].toArray().size() != 5)
        throw Error("Invalid animation override source catalog");
    return value;
}
AnimationOverrideImage AnimationOverrideImage::inspect(const Rom &rom) {
    AnimationOverrideImage result;
    try {
        rom.requireSupported();
        if (rom.revision())
            throw Error("Animation overrides require US revision zero");
        const auto d = definition(), layout = d["layout"].toObject();
        const int bootAt = layout["bootstrapZ64"].toInt(),
                  bootSize = layout["bootstrapSize"].toInt();
        const int moduleAt = layout["moduleZ64"].toInt(), moduleSize = layout["moduleSize"].toInt();
        auto retain = [&](int at, int size) {
            if (at < 0 || size < 1 || qint64(at) + size > rom.bytes().size())
                throw Error("Animation override region exceeds the cartridge");
            auto bytes = rom.bytes().mid(at, size);
            result.regions_[at] = bytes;
            return bytes;
        };
        const auto boot = retain(bootAt, bootSize), module = retain(moduleAt, moduleSize);
        const auto attacks = AttackPlacement::read(rom);
        const auto classes = ClassPlacement::read(rom);
        const auto manifest = ShiftableManifest::read(rom);
        if (manifest && !manifest->animationOverridesTable.isEmpty()) {
            const auto &table = manifest->animationOverridesTable;
            if ((table.size() % 8) != 0 || table.size() > 128 * 8)
                throw Error("Malformed shiftable animation override table");
            const int count = int(table.size() / 8);
            QSet<QByteArray> identities;
            for (int i = 0; i < count; ++i) {
                Row row{};
                for (int j = 0; j < 8; ++j)
                    row[j] = u8(table, i * 8 + j);
                if (row[3] > 3 || (!(row[3] & 1) && row[4]) || row[7] > 3 ||
                    (!(row[3] & 2) && row[7]))
                    throw Error("Malformed animation override record");
                QByteArray identity;
                for (int field : {0, 1, 2, 3, 4, 7})
                    identity += char(row[field]);
                if (identities.contains(identity))
                    throw Error("Duplicate animation override record");
                identities.insert(identity);
                if (!result.rows_.isEmpty() && sortKey(row) < sortKey(result.rows_.last()))
                    throw Error("Animation override records have ambiguous ordering");
                result.rows_ << row;
            }
            result.regions_[-1] = table;
            result.version_ = 3;
            return result;
        }
        const bool installed = module.startsWith("OBSO");
        for (const auto &value : d["sites"].toArray()) {
            const auto site = value.toObject();
            const int at = site["offset"].toInt();
            auto bytes = retain(at, site["size"].toInt());
            if (manifest &&
                ((at == 0x21cbc4 && manifest->shiftedScopes.contains("slab:resource-loader-00213b10")) ||
                 (at == 0x201798 && manifest->shiftedScopes.contains("ovl_10")) ||
                 ((at == 0x22b1f4 || at == 0x22c78c || at == 0x230a9c) &&
                  manifest->shiftedScopes.contains("slab:resource-loader-0022a280")))) {
                if (at == 0x21cbc4 && manifest->highAttack.value_or(false) &&
                    digestMatches(bytes, site, "activeSha256"))
                    throw Error("Animation override owner at 0x21cbc4 does not match Zero-SMC High Attack");
                continue;
            }
            if (attacks) bytes = attacks->canonicalOwner(rom, bytes, at);
            if (at == 0x201798 && classes) bytes = classes->canonicalReferences(bytes, at);
            if (at == 0x22b1f4 && attacks) {
                // This attack record reference is independently rebound after carrier compilation.
                const auto retail = retailOwner(at, bytes.size());
                const auto address = attacks->records + 6;
                if (u32(bytes, 76) == ((u32(retail, 76) & 0xffff0000U) | ((address + 0x8000) >> 16)) &&
                    u32(bytes, 84) == ((u32(retail, 84) & 0xffff0000U) | (address & 65535))) {
                    bytes.replace(76, 4, retail.mid(76, 4));
                    bytes.replace(84, 4, retail.mid(84, 4));
                }
            }
            const bool high = at == 0x21cbc4 && rom.bytes().mid(0x27a0000, 4) == "OBHS";
            const auto field = high ? (installed ? "combinedSha256" : "highSha256")
                                    : (installed ? "activeSha256" : "retailSha256");
            if (!digestMatches(bytes, site, field))
                throw Error("Unrecognized animation override owner: " + site["name"].toString());
        }
        if (!installed && filled(boot, bootSize, 0) && filled(module, moduleSize, char(-1)))
            return result;
        const int version = u16(module, 4), count = u16(module, 12);
        if (!installed || version != 3 || count > 128 || !digestMatches(boot, d, "bootstrapSha256"))
            throw Error("Animation override loader or module is unrecognized");
        auto immutable = module;
        put16(immutable, 12, 0);
        immutable.replace(0x20, 32, QByteArray(32, 0));
        immutable.replace(0x400, 1024, QByteArray(1024, 0));
        if (!digestMatches(immutable, d, "moduleTemplateSha256"))
            throw Error("Animation override module differs from its declared source");
        const auto table = module.mid(0x400, 1024);
        if (QByteArray::fromHex(sha256(table)) != module.mid(0x20, 32))
            throw Error("Animation override table checksum is invalid");
        if (!filled(table.mid(count * 8), 1024 - count * 8, 0))
            throw Error("Animation override table has undeclared records");
        QSet<QByteArray> identities;
        for (int i = 0; i < count; ++i) {
            Row row{};
            for (int j = 0; j < 8; ++j)
                row[j] = u8(table, i * 8 + j);
            if (row[3] > 3 || (!(row[3] & 1) && row[4]) || row[7] > 3 ||
                (!(row[3] & 2) && row[7]))
                throw Error("Malformed animation override record");
            QByteArray identity;
            for (int field : {0, 1, 2, 3, 4, 7})
                identity += char(row[field]);
            if (identities.contains(identity))
                throw Error("Duplicate animation override record");
            identities.insert(identity);
            if (!result.rows_.isEmpty() && sortKey(row) < sortKey(result.rows_.last()))
                throw Error("Animation override records have ambiguous ordering");
            result.rows_ << row;
        }
        result.version_ = version;
    } catch (const Error &e) {
        result.reason_ = QString::fromUtf8(e.what());
        result.rows_.clear();
    }
    return result;
}
QByteArray AnimationOverrideImage::identity() const {
    QByteArray bytes;
    for (auto it = regions_.cbegin(); it != regions_.cend(); ++it) {
        QByteArray header(8, 0);
        put32(header, 0, quint32(it.key()));
        put32(header, 4, quint32(it->size()));
        bytes += header;
        bytes += *it;
    }
    return sha256(bytes);
}
void AnimationOverrideImage::requireUnchanged(const Rom &rom) const {
    if (!recognized())
        throw Error(reason_);
    for (auto it = regions_.cbegin(); it != regions_.cend(); ++it)
        if (it.key() >= 0 && rom.bytes().mid(it.key(), it->size()) != *it)
            throw Error("Another export owner changed an animation override region");
}
QByteArray AnimationOverrideImage::retailOwner(int at, int size) {
    // The support attack crosses an authenticated producer boundary.
    if (at == 0x230a9c)
        return acceptedRomBytes(at, 0x231000 - at) + acceptedRomBytes(0x231000, at + size - 0x231000);
    return acceptedRomBytes(at, size);
}
QByteArray AnimationOverrideImage::canonicalOwner(QByteArray bytes, qsizetype start) {
    for (const auto &value : definition()["sites"].toArray()) {
        const auto site = value.toObject();
        const int at = site["offset"].toInt(), size = site["size"].toInt();
        if (at < start || at + size > start + bytes.size())
            continue;
        const auto current = bytes.mid(at - start, size);
        if (digestMatches(current, site, "retailSha256"))
            continue;
        if (!digestMatches(current, site, "activeSha256") &&
            !digestMatches(current, site, "combinedSha256") &&
            !digestMatches(current, site, "highSha256"))
            throw Error("Unrecognized animation override owner");
        const auto original = retailOwner(at, size);
        bytes.replace(at - start, size, original);
    }
    return bytes;
}
void AnimationOverrideImage::validateOwner(const Rom &rom, qsizetype start, qsizetype size) {
    if (rom.revision())
        return;
    for (const auto &value : definition()["sites"].toArray()) {
        const auto site = value.toObject();
        const int at = site["offset"].toInt(), length = site["size"].toInt();
        if (at < start || at + length > start + size ||
            digestMatches(rom.bytes().mid(at, length), site, "retailSha256"))
            continue;
        const auto result = inspect(rom);
        if (!result.recognized())
            throw Error(result.reason());
        return;
    }
}
} // namespace lordly
