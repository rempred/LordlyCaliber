#include "engine/scene_import.h"
#include "engine/rom.h"
#include <QByteArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QVector>

namespace lordly {
void rejectBrowserScenes(const QJsonObject &project) {
    const auto scenes = project["patches"].toObject().value("cutscenes");
    if (project["format"] == "ob64-cutscene-project" || (!scenes.isUndefined() && !scenes.isNull()))
        throw Error("Unconverted browser scenes are unsupported. Open the clean source ROM "
                    "and a saved native .lcproject instead.");
}
DirectorProgram wipeSceneProgram(const DirectorProgram &source) {
    const auto &nodes = source.commands;
    if (source.resourceClass() < 0 || nodes.size() < 2)
        throw Error("This scene has no complete terminal class");
    int exit = nodes.size() - 2;
    while (exit >= 0 && (nodes[exit].opcode == 0x80000002 || nodes[exit].opcode == 0x80000000))
        --exit;
    bool handoff = false, found = false;
    if (exit >= 0 && nodes[exit].opcode == 0x7d)
        found = true;
    if (exit >= 0 && nodes[exit].opcode == 0x39 && nodes[exit].operands == QVector<quint32>{0}) {
        found = true;
        handoff = true;
        for (int i = exit + 1; i < nodes.size() - 1; ++i)
            found &=
                nodes[i].opcode == 0x80000000 || (i == exit + 1 && nodes[i].opcode == 0x80000002);
    }
    if (!found) {
        const QVector<QVector<quint32>> suffixes{
            {0x7d, 0, 0x80000002, 0x80000000, 0x80000001},
            {0x39, 0x80000000, 2, 0x80000000, 0x80000001},
            {0x39, 0x80000002, 0x80000000, 2, 0x80000000, 0x80000001}};
        for (const auto &suffix : suffixes) {
            const auto start = nodes.size() - suffix.size();
            if (start < 0)
                continue;
            bool matches = true;
            for (int i = 0; i < suffix.size(); ++i)
                matches &= nodes[start + i].opcode == suffix[i];
            if (suffix.first() == 0x39)
                matches &= nodes[start].operands == QVector<quint32>{0};
            if (matches) {
                exit = start;
                found = true;
                handoff = suffix.first() == 0x39;
                break;
            }
        }
    }
    if (!found)
        throw Error("This scene has no supported release or presentation handoff for wiping");
    if ((exit > 0 && nodes[exit - 1].opcode == 0xbb) ||
        (exit > 1 && nodes[exit - 1].opcode == 0x80000000 && nodes[exit - 2].opcode == 0xbb))
        throw Error("This scene relaunches its parent event; its empty handoff is unresolved");
    int lead = 0;
    while (lead < exit && (nodes[lead].opcode == 0x80000006 || nodes[lead].opcode == 0x80000007))
        ++lead;
    if ((source.resourceClass() == 4 || source.resourceClass() == 5) && lead + 1 < exit &&
        ((nodes[lead].opcode == 0x36 && nodes[lead + 1].opcode == 0x35) ||
         (nodes[lead].opcode == 0x35 && nodes[lead + 1].opcode == 0x36)))
        lead += 2;
    QByteArray bytes;
    auto append = [&](const DirectorCommand &node) {
        const auto at = node.word * 4;
        bytes += source.source.mid(at, (node.operands.size() + 1) * 4);
    };
    for (int i = 0; i < lead; ++i)
        append(nodes[i]);
    for (int i = exit; i < nodes.size(); ++i) {
        append(nodes[i]);
        if (i == exit && handoff && nodes[i + 1].opcode != 0x80000002)
            bytes += QByteArray::fromHex("80000002");
    }
    return DirectorProgram::decode(bytes);
}
} // namespace lordly
