#include "rebuild/movement_runtime.h"
#include "rebuild/tu_patch_compiler.h"
#include <QJsonObject>
#include <QMap>
#include <QVector>
#include "engine/capacity_placement.h"
#include "engine/class_data.h"
#include "engine/game_rules.h"
#include "engine/mission_tables.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <bit>
namespace lordly {
namespace {
QByteArray read(const QString &p) {
    QFile f(":/" + p);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Missing movement source: " + p);
    return f.readAll();
}
void align(QByteArray &b) {
    while (b.size() % 16)
        b.append(char(0));
}
} // namespace
MovementDataRuntime buildMovementDataRuntime(const MovementInput &input, quint32 address, quint32 offset,
                                             const Compiler &compiler, const QString &dir,
                                             const std::function<quint32(quint32)> &relocate,
                                             quint32 nativeServicesRam) {
    if (!nativeServicesRam)
        throw Error("Movement runtime requires the LC05CLAS native service table");
    MovementDataRuntime r;
    r.address = address;
    r.offset = offset;
    auto &b = r.data;
    b = QByteArray(64, 0);
    b.replace(0, 8, "LCMOVD02");
    const int rows = input.types.entries().lastKey() + 1;
    const int count = int(input.types.entries().size());
    r.rows = rows;
    r.count = count;
    const auto initial = quint32(b.size());
    b += QByteArray(rows * 64, char(-1));
    b.replace(initial, 64, input.source.bytes().mid(0x13fa58, 64));
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i)
        for (int t = 0; t < 32; ++t)
            put16(b, initial + i.key() * 64 + t * 2, quint16(i->costs[t]));
    const auto working = quint32(b.size());
    b += b.mid(initial, rows * 64);
    const auto kinds = quint32(b.size());
    b += QByteArray(256, char(7));
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i)
        put8(b, kinds + i.key(), quint8(i->behavior));
    const auto speeds = quint32(b.size());
    b += QByteArray(1024, 0);
    for (int i = 0; i < 256; i++)
        put32(b, speeds + i * 4, std::bit_cast<quint32>(35.f));
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i)
        put32(b, speeds + i.key() * 4, std::bit_cast<quint32>(float(i->baseSpeed)));
    const auto priority = quint32(b.size());
    b += input.types.priorityBytes();
    align(b);
    const auto rules = quint32(b.size());
    b += QByteArray(256 * 16, 0);
    for (int id = 0; id < 256; ++id) {
        put8(b, rules + id * 16 + 6, 2);
        put8(b, rules + id * 16 + 7, 2);
        put8(b, rules + id * 16 + 8, 1);
        put8(b, rules + id * 16 + 9, 3);
        put8(b, rules + id * 16 + 10, 2);
    }
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i) {
        const auto &mr = i->rules;
        int n = 0;
        for (int v : {int(mr.canMove), int(mr.mapFlight), int(mr.crossRegions), int(mr.airborne),
                      int(mr.forcedPlain), mr.flightProfile, mr.fatigue, mr.groupFatigue,
                      mr.nightFatigue, mr.recovery, mr.nightRecovery})
            put8(b, rules + i.key() * 16 + n++, quint8(v));
    }
    const auto curve = quint32(b.size());
    for (float v : input.types.curve()) {
        auto at = b.size();
        b += QByteArray(4, 0);
        put32(b, at, std::bit_cast<quint32>(v));
    }
    align(b);
    put32(b, 16, rules);
    put32(b, 24, initial);
    put32(b, 28, working);
    put32(b, 32, speeds);
    put32(b, 36, kinds);
    put32(b, 40, priority);
    put32(b, 44, rows);
    put32(b, 48, count);
    put32(b, 52, curve);
    r.initialAddr = address + initial;
    r.workingAddr = address + working;
    r.speedsAddr = address + speeds;
    r.kindsAddr = address + kinds;
    r.priorityAddr = address + priority;
    r.rulesAddr = address + rules;
    r.curveAddr = address + curve;

    const QByteArray config =
        QByteArray("#define LC_MOVE_COUNT ") + QByteArray::number(count) +
        "\n#define LC_MOVE_ROWS " + QByteArray::number(rows) + "\n#define LC_MOVE_CLASSES " +
        QByteArray::number(input.classCount) + "\n";
    auto policyHeaders = gameHeaders({"common/types.h", "game/army_records.h", "game/character_record.h",
                                      "game/class_entry.h", "game/class_field_lookups.h"});
    policyHeaders["movement_config.h"] = config;
    policyHeaders["save-cache.h"] = read("game/movement/save-cache.h");
    const QByteArray rawHelper =
        "\n#include \"game/class_field_lookups.h\"\n"
        "extern unsigned char lc_movement_class_records[];\n"
        "u8 lc_movement_raw(int primary_class_id, int secondary_class_id)\n"
        "{\n"
        "    CharacterClassRecord *classes = (CharacterClassRecord *)lc_movement_class_records;\n"
        "    int primary_class = primary_class_id & 0xFF;\n"
        "    int alternate_class = secondary_class_id & 0xFF;\n"
        "    if (classes[primary_class].related_class_id == alternate_class)\n"
        "        return classes[primary_class].movement_type;\n"
        "    return classes[alternate_class].movement_type;\n"
        "}\n";
    const auto policy = compiler.compileModule(
        read("game/movement/policy.c") + "\n" + read("game/movement/save-cache.c") + rawHelper, dir,
        "movement_policy_wave_a", address + quint32(b.size()), policyHeaders,
        {{"lc_movement_kinds", r.kindsAddr},
         {"lc_movement_rules", r.rulesAddr},
         {"lc_movement_speeds", r.speedsAddr},
         {"lc_movement_priority", r.priorityAddr},
         {"g_squad_records", relocate(0x801971f0)},
         {"g_legion_records", relocate(0x801969b8)},
         {"g_player_character_records", relocate(0x80193bc0)},
         {"g_class_records", relocate(0x80187c14)},
         {"lc_movement_class_records", relocate(0x80187c14)}},
        true);
    r.kindEntry = policy.entries.value("lc_movement_kind");
    r.ruleEntry = policy.entries.value("lc_movement_rule");
    r.factorEntry = policy.entries.value("lc_movement_factor");
    r.profileSelectorEntry = policy.entries.value("lc_movement_profile_selector");
    r.refreshSavedEntry = policy.entries.value("lc_movement_refresh_saved");
    r.rawEntry = policy.entries.value("lc_movement_raw");
    for (quint32 entry : {r.kindEntry, r.ruleEntry, r.factorEntry, r.profileSelectorEntry,
                          r.refreshSavedEntry, r.rawEntry}) {
        if (entry < policy.address || entry >= policy.address + quint32(policy.bytes.size()))
            throw Error("Missing Wave A movement policy entry");
    }
    b += policy.bytes;
    align(b);

    const auto setup = compiler.compileModule(
        read("game/movement/setup.c"), dir, "movement_setup_wave_a", address + quint32(b.size()),
        {{"movement_config.h", config},
         {"native-services.h", read("game/classes/native-services.h")}},
        {{"lc_movement_initial", r.initialAddr},
         {"lc_movement_working", r.workingAddr},
         {"lc_movement_copy", 0x80093060},
         {"lc_native_services", nativeServicesRam}});
    r.setupEntry = setup.entries.value("lc_movement_setup");
    if (r.setupEntry < setup.address || r.setupEntry >= setup.address + quint32(setup.bytes.size()))
        throw Error("Missing Wave A movement setup entry");
    put32(b, 56, r.setupEntry);
    b += setup.bytes;
    align(b);

    r.size = quint32(b.size());
    if (quint64(address) + r.size > 0x80800000U || r.size > 0x80000U)
        throw Error("Movement data runtime exceeds permanent game storage");
    return r;
}
} // namespace lordly
