#include "engine/portal_spawner.h"
#include "engine/shiftable_manifest.h"
#include "engine/squad_members.h"
#include <QJsonArray>

namespace lordly {

void PortalSpawner::validateRow(const PortalSpawnRow &row, const ClassData &classes) {
    if (row.squad.size() != 35)
        throw Error("Portal squad template must be 35 bytes");
    const auto members = squadMembers(row.squad);
    if (members.isEmpty())
        throw Error("Each portal wave requires at least one squad member");
    for (const auto &m : members) {
        if (m.classId < 1 || m.classId >= classes.entries().size())
            throw Error("Portal squad member refers to an unavailable class");
    }
    validateSquadFormation(members, classes);
}

void PortalSpawner::validateHours(const std::array<int, waveCount> &hours) {
    for (int h : hours) {
        if (h < 0 || h > 23)
            throw Error("Portal spawn trigger hours must be between 0 and 23");
    }
}

PortalSpawner PortalSpawner::load(const Rom &rom) {
    rom.requireSupported();
    if (rom.revision() != 0)
        throw Error("Key 54 Portal Spawner editing requires US Rev 0");
    PortalSpawner result;
    const auto manifest = ShiftableManifest::read(rom);
    QByteArray cleanBytes;
    const QByteArray *source = &rom.bytes();
    if (manifest && manifest->shiftedScopes.contains("ovl_07")) {
        cleanBytes = rom.bytes();
        ShiftableManifest::restoreShiftedWrites(cleanBytes, *manifest);
        source = &cleanBytes;
    }
    for (int i = 0; i < waveCount; ++i) {
        for (int b = 0; b < 8; ++b)
            result.retailRows_[i].placement[b] = u8(*source, placementRomOffset + i * 8 + b);
        result.retailRows_[i].squad = source->mid(templateRomOffset + i * 35, 35);
    }
    result.originalRows_ = result.retailRows_;
    result.originalHours_ = defaultHours;
    result.rows_ = result.originalRows_;
    result.hours_ = result.originalHours_;
    if (manifest && !manifest->portalSpawner.isEmpty()) {
        const auto classes = ClassData::load(rom);
        result.apply(manifest->portalSpawner, classes);
        result.originalRows_ = result.rows_;
        result.originalHours_ = result.hours_;
    }
    return result;
}

void PortalSpawner::setRow(int index, const PortalSpawnRow &row, const ClassData &classes) {
    if (index < 0 || index >= waveCount)
        throw Error("Choose portal wave 1 through 4");
    validateRow(row, classes);
    rows_[index] = row;
}

void PortalSpawner::setHours(const std::array<int, waveCount> &hours) {
    validateHours(hours);
    hours_ = hours;
}

void PortalSpawner::restore() {
    rows_ = originalRows_;
    hours_ = originalHours_;
}

QJsonObject PortalSpawner::json() const {
    QJsonArray rowArray;
    for (int i = 0; i < waveCount; ++i) {
        QByteArray pl(8, 0);
        for (int b = 0; b < 8; ++b)
            pl[b] = char(rows_[i].placement[b]);
        rowArray.append(QJsonObject{
            {"placement", QString::fromLatin1(pl.toHex())},
            {"squad", QString::fromLatin1(rows_[i].squad.toHex())}});
    }
    QJsonArray hourArray;
    for (int h : hours_)
        hourArray.append(h);
    return {{"version", 1}, {"hours", hourArray}, {"waves", rowArray}};
}

void PortalSpawner::apply(const QJsonObject &value, const ClassData &classes) {
    if (value["version"].toInt() != 1 || !value["hours"].isArray() || !value["waves"].isArray())
        throw Error("Invalid saved portal spawner data");
    const auto hourArr = value["hours"].toArray();
    const auto waveArr = value["waves"].toArray();
    if (hourArr.size() != waveCount || waveArr.size() != waveCount)
        throw Error("Portal spawner requires exactly 4 trigger hours and 4 waves");
    std::array<int, waveCount> nextHours{};
    for (int i = 0; i < waveCount; ++i) {
        const double d = hourArr[i].toDouble(-1);
        if (!hourArr[i].isDouble() || d != std::floor(d))
            throw Error("Invalid portal trigger hour");
        nextHours[i] = int(d);
    }
    validateHours(nextHours);
    std::array<PortalSpawnRow, waveCount> nextRows{};
    for (int i = 0; i < waveCount; ++i) {
        const auto obj = waveArr[i].toObject();
        const auto pHex = obj["placement"].toString().toLatin1();
        const auto sHex = obj["squad"].toString().toLatin1();
        const auto pBytes = QByteArray::fromHex(pHex);
        const auto sBytes = QByteArray::fromHex(sHex);
        if (pBytes.size() != 8 || pBytes.toHex() != pHex.toLower() ||
            sBytes.size() != 35 || sBytes.toHex() != sHex.toLower())
            throw Error("Invalid saved portal wave bytes");
        for (int b = 0; b < 8; ++b)
            nextRows[i].placement[b] = quint8(pBytes[b]);
        nextRows[i].squad = sBytes;
        validateRow(nextRows[i], classes);
    }
    hours_ = nextHours;
    rows_ = nextRows;
}

} // namespace lordly
