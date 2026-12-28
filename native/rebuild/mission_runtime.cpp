#include "rebuild/mission_runtime.h"
#include "engine/mission_tables.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>

namespace lordly {

MissionObjectiveTables buildMissionObjectiveTables(const Project &project) {
    MissionObjectiveTables out;
    out.rules = QByteArray(MissionTables::keyCount, 0);
    out.briefingObjectives = QByteArray(MissionTables::keyCount, 0);
    QSet<int> keys;
    for (const auto &value : project.scenarioBattlefields()) {
        const auto row = value.toObject();
        const int key = row["key"].toInt();
        const int objective = row["snapshot"].toObject()["units"].toObject()["objective"].toInt();
        const int donor = row["source"].toInt();
        const bool exact = row["mode"].toString() == "exact";
        if (exact && QSet<int>{10, 22, 35, 62}.contains(donor))
            throw Error("An exact battlefield copy needs a retail source with a supported victory rule");
        if (!MissionTables::authoringKey(key) || keys.contains(key) || donor < 1 || donor > 64 ||
            (!exact && (objective < 1 || objective > 20)))
            throw Error("A battlefield without squads needs a valid enemy stronghold objective");
        keys.insert(key);
        put8(out.rules, key, quint8(exact ? (128 | donor) : objective));
        if (objective > 0 && objective <= 255)
            put8(out.briefingObjectives, key, quint8(objective));
    }
    out.hasBattlefields = !keys.isEmpty();
    return out;
}

quint32 installMissionEntryTitlesData(QByteArray &image, quint32 priorKey) {
    // Director 1078 loads title resource 32 + battlefield key. Its original
    // directory ends at key 61, before the authored battlefield range.
    constexpr quint32 resourceBase = 0x594280U, originalKey = 0x01890c90U;
    constexpr int firstTitle = 32, retailChildren = 94;
    constexpr int expandedChildren = firstTitle + MissionTables::keyCount;
    const quint32 original = resourceBase + originalKey;
    if (u32(image, original) != quint32(retailChildren * 4))
        throw Error("Unrecognized retail mission-entry title directory");

    // Use the native CI8 format with a transparent palette and empty artwork.
    const QByteArray card = QByteArray::fromHex("3634020100080016") + QByteArray(8 * 22 + 512, 0);
    const auto compressed = encodeLzss(card);
    QByteArray blank(8, 0);
    put32(blank, 0, quint32(compressed.size()) + 4U);
    put32(blank, 4, quint32(card.size()));
    blank += compressed;
    while (blank.size() % 16)
        blank.append(char(-1));

    auto expandedDirectory = [&](quint32 blankAt) {
        auto directory = image.mid(qsizetype(original), 4 + retailChildren * 4);
        directory.resize(4 + expandedChildren * 4);
        put32(directory, 0, quint32(expandedChildren * 4));
        for (int child = retailChildren; child < expandedChildren; ++child)
            put32(directory, 4 + child * 4, blankAt - resourceBase);
        return directory;
    };

    if (priorKey && priorKey != originalKey) {
        const qint64 directoryAt = qint64(resourceBase) + priorKey;
        const qint64 blankAt = directoryAt - blank.size();
        if (blankAt >= 0x2800000 && (directoryAt % 16) == 0 &&
            directoryAt + 4 + expandedChildren * 4 <= image.size() &&
            image.mid(qsizetype(blankAt), blank.size()) == blank &&
            image.mid(qsizetype(directoryAt), 4 + expandedChildren * 4) ==
                expandedDirectory(quint32(blankAt))) {
            return priorKey;
        }
    }

    const qsizetype blankAt = (qMax<qsizetype>(image.size(), 0x2800000) + 15) & ~qsizetype(15);
    const qsizetype directoryAt = blankAt + blank.size();
    if (blankAt < 0x2800000 || directoryAt + 4 + expandedChildren * 4 > 0x4000000)
        throw Error("Mission-entry titles exceed cartridge space");
    const auto directory = expandedDirectory(quint32(blankAt));
    image += QByteArray(blankAt - image.size(), char(-1));
    image += blank;
    image += directory;
    return quint32(directoryAt - resourceBase);
}

} // namespace lordly
