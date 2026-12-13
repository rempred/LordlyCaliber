#include "rebuild/encounter_owners.h"
#include "engine/creature_rewards.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/tu_patch_compiler.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

namespace lordly {
namespace {
QByteArray read(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) throw Error("Missing encounter source " + path);
    return file.readAll();
}
QByteArray source(const QString &name) {
    static const auto members = QJsonDocument::fromJson(read(":/generated/encounter-patches.json")).object();
    const auto text = members[name].toString().toUtf8();
    if (text.isEmpty()) throw Error("Missing encounter C member " + name);
    return text;
}
}
QByteArray compileDispatcher(const Compiler &compiler, const EncounterRate &rate, quint32 scenarioRom,
                             const QString &directory, const QString &name, const EncounterEntries &entries) {
    TuPatch patch{quint32(EncounterRate::romOffset)};
    constexpr auto at = EncounterRate::policyOffset;
    patch.data["lc_rates"] = EncounterRate::ramAddress + at;
    patch.entries["func_0002de50"] = 0x8009da50;
    auto compiled = compiler.compileTuPatch(read(":/game/encounters/dispatcher.c"), directory, name, patch);
    if (compiled.functionExtent > at || (!entries.isEmpty() && !entries.value("lc_custom_select")))
        throw Error("Encounter policy overlaps code or lacks a custom selector");
    auto code = compiled.bytes;
    put32(code, at, rate.divisor());
    put32(code, at + 4, rate.alternatePassCount());
    put32(code, at + 8, rate.divisor());
    put32(code, at + 12, rate.normalPassCount());
    put32(code, at + 16, scenarioRom);
    put32(code, at + 20, entries.value("lc_custom_select"));
    code.replace(at + 24, 4, "LCR1");
    return code;
}
QByteArray compileRewards(const Compiler &compiler, quint32 rowsRom, const QString &directory,
                          const EncounterEntries &entries) {
    TuPatch patch{quint32(CreatureRewards::ownerOffset)};
    patch.headers["rewards.h"] = read(":/game/encounters/rewards.h");
    patch.romData["lc_reward_rows"] = rowsRom;
    patch.entries["lc_read_rewards"] = entries.isEmpty() ? 0x8009da50 : entries.value("lc_read_rewards");
    patch.entries["lc_roll_reward"] = entries.isEmpty() ? 0x80092a60 : entries.value("lc_roll_reward");
    const auto code = compiler.compileTuPatch(source("rewards"), directory, "creature_reward_owner", patch).bytes;
    constexpr int movement = 0x102db0, length = 0x102e34 - movement;
    if (code.mid(movement - CreatureRewards::ownerOffset, length) != acceptedRomBytes(movement, length))
        throw Error("Reward C changed the shared movement block");
    return code;
}
QByteArray compileBattleCaller(const Compiler &compiler, const QJsonObject &owner, const QString &directory,
                               const EncounterEntries &entries) {
    const auto name = owner["name"].toString();
    const auto at = quint32(owner["start"].toInteger());
    if (entries.isEmpty()) return compiler.compileAcceptedOwner(at, directory, "original_" + name);
    TuPatch patch{at};
    patch.entries = entries;
    patch.relocate = [](quint32 address) { return address; };
    patch.rebuildTables = owner["tables"].toBool();
    const auto compiled = compiler.compileTuPatch(source(name), directory, "custom_caller_" + name, patch);
    for (auto it = compiled.tables.cbegin(); it != compiled.tables.cend(); ++it)
        if (it.value() != acceptedRomBytes(it.key(), it.value().size()))
            throw Error("Custom battle C changed a shared switch table in " + name);
    return compiled.bytes;
}
}
