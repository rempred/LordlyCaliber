#include "rebuild/day_night_runtime.h"
#include "rebuild/tu_patch_compiler.h"
#include <QFile>
#include <QMap>
#include <QString>

namespace lordly {
namespace {

QByteArray readEmbeddedSource(const char *path) {
    QFile f(QString::fromLatin1(path));
    if (!f.open(QIODevice::ReadOnly))
        throw Error(QString("Missing embedded day/night C source: %1").arg(path));
    return f.readAll();
}

QByteArray stageConfigHeader(const DayNightTransforms &model, bool expandedCapacity) {
    QByteArray out;
    out += "typedef struct DayNightRuleEntry { u8 day_class; u8 night_class; u8 flags; } DayNightRuleEntry;\n";
    out += "#define LC_DAY_NIGHT_COUNT " + QByteArray::number(model.rules().size()) + "\n";
    out += "#define LC_EXPANDED_CAPACITY " + QByteArray::number(expandedCapacity ? 1 : 0) + "\n";
    out += "#define LC_SCENARIO_CHAR_COUNT " + QByteArray::number(expandedCapacity ? 256 : 100) + "\n";
    out += "#define LC_ENEMY_SQUAD_END " + QByteArray::number(expandedCapacity ? 61 : 50) + "\n";
    out += "static const DayNightRuleEntry lc_day_night_rules[] = {\n";
    if (model.rules().isEmpty()) {
        out += "    {0, 0, 0}\n";
    } else {
        for (const auto &r : model.rules()) {
            const int flags = (r.daytimeSleep ? 1 : 0) | (r.swapPortrait ? 2 : 0) |
                              (r.worldMapNightForm ? 4 : 0);
            out += QString("    {%1, %2, %3},\n")
                       .arg(r.dayClass)
                       .arg(r.nightClass)
                       .arg(flags)
                       .toLatin1();
        }
    }
    out += "};\n";
    return out;
}

QByteArray worldConfigHeader(const DayNightTransforms &model) {
    QByteArray out;
    out += "#define LC_WORLD_REVERT_COUNT " + QByteArray::number(model.rules().size()) + "\n";
    out += "static const u8 lc_world_revert_pairs[] = {\n";
    if (model.rules().isEmpty()) {
        out += "    0, 0\n";
    } else {
        for (const auto &r : model.rules()) {
            const int fromCls = r.worldMapNightForm ? r.dayClass : r.nightClass;
            const int toCls = r.worldMapNightForm ? r.nightClass : r.dayClass;
            out += QString("    %1, %2,\n").arg(fromCls).arg(toCls).toLatin1();
        }
    }
    out += "};\n";
    return out;
}

} // namespace

DayNightRuntimeBuild buildDayNightRuntime(const DayNightTransforms &model, quint32 capacityBase,
                                          const Compiler &compiler, const QString &directory) {
    model.validate();
    const bool expanded = capacityBase != 0;
    const quint32 squadBase = expanded ? capacityBase + 0x3800u : 0x801971F0u;
    const quint32 mapUnitPtrs = expanded ? capacityBase + 0x6C00u : 0x801F0CB0u;
    const quint32 scenarioChars = expanded ? capacityBase + 0x0000u : 0x80195560u;

    QMap<QString, quint32> stageSymbols{
        {"clear_unit_route", 0x801B2D2Cu},
        {"stage_squad_get_movement_type", 0x801D4928u},
        {"stage_legion_get_movement_type", 0x801D4A74u},
        {"refresh_unit_form", 0x801F6C48u},
        {"g_legion_records", 0x801969B8u},
        {"g_map_unit_ptrs", mapUnitPtrs},
        {"g_player_character_records", 0x80193BC0u},
        {"g_scenario_character_records", scenarioChars},
        {"g_squad_records", squadBase},
        {"g_stage_clock_hour", 0x80196A2Cu},
    };
    if (expanded)
        stageSymbols["lc_enemy_types"] = capacityBase + 0x3400u;
    auto headers = gameHeaders({"common/types.h", "game/army_records.h", "game/battle_clash.h",
                                "game/map_unit.h", "game/character_record.h"});
    headers.insert("day_night_config.h", stageConfigHeader(model, expanded));
    headers.insert("world_day_night_config.h", worldConfigHeader(model));
    const auto stageCode = compiler.compileModule(
        readEmbeddedSource(":/game/classes/day-night-transforms.c"), directory,
        "day_night_transforms", DayNightTransforms::ownerAddress,
        headers, stageSymbols, true);
    if (stageCode.entries.value("stage_update_day_night_class_forms", stageCode.entries.value("func_0012FE58")) != DayNightTransforms::ownerAddress)
        throw Error("Compiled day/night stage transform entry does not match stage_update_day_night_class_forms");

    const QMap<QString, quint32> worldSymbols{
        {"soldier_rank", 0x8016B0F4u},
        {"character_init_stats_to_level", 0x8016F11Cu},
        {"g_legion_records", 0x801969B8u},
        {"g_player_character_records", 0x80193BC0u},
        {"g_player_soldier_pool", 0x80190F80u},
        {"g_squad_records", squadBase},
        {"inventory_recount_equipped", 0x8016B774u},
    };
    const auto worldCode = compiler.compileModule(
        readEmbeddedSource(":/game/classes/world-day-night-cleanup.c"), directory,
        "world_day_night_cleanup", DayNightTransforms::worldCleanupAddress,
        headers, worldSymbols, true);
    if (worldCode.entries.value("restore_world_roster") != DayNightTransforms::worldCleanupAddress)
        throw Error("Compiled day/night world cleanup entry does not match func_0007e2e4");

    if (stageCode.bytes.size() > int(DayNightTransforms::ownerSize))
        throw Error(QString("Compiled day/night stage transform (%1 bytes) exceeds stage_update_day_night_class_forms (%2 bytes)")
                        .arg(stageCode.bytes.size())
                        .arg(DayNightTransforms::ownerSize));
    if (worldCode.bytes.size() > int(DayNightTransforms::worldCleanupSize))
        throw Error(QString("Compiled day/night world cleanup (%1 bytes) exceeds func_0007e2e4 (%2 bytes)")
                        .arg(worldCode.bytes.size())
                        .arg(DayNightTransforms::worldCleanupSize));

    return {
        stageCode.fitOwner(DayNightTransforms::ownerSize),
        worldCode.fitOwner(DayNightTransforms::worldCleanupSize),
    };
}

} // namespace lordly
