#include "engine/encounter_rate.h"
#include "engine/mission_tables.h"
#include "engine/custom_runtime.h"
#include "engine/scenario_rates.h"
#include "engine/shiftable_manifest.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <cmath>
namespace lordly {
QJsonObject EncounterRate::catalog() {
    QFile file(":/game/encounters/dispatcher.json");
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing encounter source catalog");
    return QJsonDocument::fromJson(file.readAll()).object();
}
bool EncounterRate::hasPolicy(const QByteArray &image) {
    return image.mid(romOffset + policyOffset + 24, 4) == "LCR1";
}
void EncounterRate::verifyCode(const QByteArray &code, quint32 scenarioRom) {
    if (code.size() != codeSize || code.right(4) != "LCR1" ||
        u32(code, policyOffset) != u32(code, policyOffset + 8) ||
        u32(code, policyOffset + 16) != scenarioRom || u32(code, policyOffset + 20) ||
        sha256(code.first(policyOffset) + QByteArray(28, 0)) != catalog()["compiledSha256"].toString().toLatin1())
        throw Error("Encounter dispatcher changed outside its C rebuild");
}
static quint32 integer(const QJsonValue &v, double minimum = 0) {
    const auto n = v.toDouble(-1);
    if (!v.isDouble() || !std::isfinite(n) || n != std::floor(n) || n < minimum || n > 4294967295.0)
        throw Error("Encounter rate requires whole numbers within the unsigned 32-bit range");
    return quint32(n);
}
QJsonObject EncounterRate::json() const {
    return {{"divisor", double(divisor_)},
            {"normalPassCount", double(normal_)},
            {"alternatePassCount", double(alternate_)}};
}
double EncounterRate::passingFraction(quint32 divisor, quint32 passCount) {
    if (!divisor || passCount > divisor)
        throw Error("Invalid encounter outcome ratio");
    constexpr quint64 range = quint64(1) << 30;
    const quint64 passing =
        (range / divisor) * passCount + qMin(range % divisor, quint64(passCount));
    return double(passing) / double(range);
}
void EncounterRate::apply(const QJsonObject &object) {
    if (object.size() != 3)
        throw Error("Encounter rate requires a divisor and both pass counts");
    const auto divisor = integer(object["divisor"], 1), normal = integer(object["normalPassCount"]),
               alternate = integer(object["alternatePassCount"]);
    if (normal > divisor || alternate > divisor)
        throw Error("Successful outcomes cannot exceed the encounter divisor");
    divisor_ = divisor;
    normal_ = normal;
    alternate_ = alternate;
}
EncounterRate EncounterRate::load(const Rom &rom) {
    rom.requireSupported();
    if (rom.revision() != 0)
        throw Error("Native encounter rates currently support US Rev0");
    const auto spec = catalog();
    const auto random = spec["random"].toObject();
    if (sha256(rom.bytes().mid(random["start"].toInt(), random["size"].toInt())) !=
        random["sha256"].toString().toLatin1())
        throw Error("Encounter random-number generator differs from the supported implementation");
    if (const auto scenario = ScenarioRates::placement(rom)) {
        EncounterRate result;
        result.apply(scenario->global);
        result.original_ = result.json();
        return result;
    }
    const auto manifest = ShiftableManifest::read(rom);
    if (manifest && !manifest->encounterRate.isEmpty()) {
        EncounterRate result;
        result.apply(manifest->encounterRate);
        result.original_ = result.json();
        return result;
    }
    auto source = MissionTables::canonicalCode(rom,romOffset,codeSize);
    if (const auto custom = CustomPlacement::read(rom))
        source = custom->canonicalReferences(source, romOffset);
    EncounterRate result;
    const bool shiftedOvl07 = manifest && manifest->shiftedScopes.contains("ovl_07");
    if (sha256(source) != spec["retailSha256"].toString().toLatin1()) {
        if (hasPolicy(rom.bytes())) {
            verifyCode(source, 0);
            result.apply({{"divisor", double(u32(source, policyOffset))},
                          {"normalPassCount", double(u32(source, policyOffset + 12))},
                          {"alternatePassCount", double(u32(source, policyOffset + 4))}});
        } else if (!shiftedOvl07) {
            verifyCode(source, 0);
        }
    }
    result.original_ = result.json();
    return result;
}
void EncounterRate::importLegacy(const QJsonObject &object) {
    const QStringList ratioKeys = {"pass_count", "micro_basis_points", "basis_points", "percent",
                                   "multiplier"};
    const QStringList rootKeys =
        ratioKeys + QStringList{"schema", "divisor", "linked", "normal", "alternate"};
    for (auto it = object.begin(); it != object.end(); ++it)
        if (!rootKeys.contains(it.key()))
            throw Error("Unknown imported global encounter-rate field");
    const auto divisor = object.contains("divisor") ? integer(object["divisor"], 1) : divisor_;
    if (object.contains("schema") && object["schema"] != 2)
        throw Error("Unsupported browser encounter-rate schema");
    if (object.contains("linked") && !object["linked"].isBool())
        throw Error("Invalid linked encounter rate");
    auto branch = [&](const QJsonObject &entry, quint32 fallback, int retailPass) -> quint32 {
        for (auto it = entry.begin(); it != entry.end(); ++it)
            if (!(object.contains("normal") || object.contains("alternate") ? ratioKeys : rootKeys)
                     .contains(it.key()))
                throw Error("Unknown imported encounter-rate branch field");
        if (entry.contains("pass_count"))
            return qMin(divisor, integer(entry["pass_count"]));
        for (const auto &key : {"micro_basis_points", "basis_points", "percent", "multiplier"}) {
            if (!entry.contains(key))
                continue;
            const auto value = entry[key].toDouble(-1);
            if (!entry[key].isDouble() || !std::isfinite(value) || value < 0)
                throw Error("Invalid imported encounter ratio");
            double passes = key == QString("multiplier")
                                ? value * retailPass
                                : value * divisor /
                                      (key == QString("micro_basis_points") ? 1000000.0
                                       : key == QString("basis_points")     ? 10000.0
                                                                            : 100.0);
            if (!std::isfinite(passes))
                throw Error("Imported encounter ratio is too large");
            return quint32(qBound(0.0, std::round(passes), double(divisor)));
        }
        if (entry.isEmpty())
            return quint32(
                qBound(0.0, std::round(double(fallback) * divisor / divisor_), double(divisor)));
        throw Error("Imported encounter branch has no supported ratio");
    };
    quint32 normal, alternate;
    if (object.contains("normal") || object.contains("alternate")) {
        for (const auto &key : {"normal", "alternate"})
            if (object.contains(key) && !object[key].isObject())
                throw Error("Invalid imported encounter branch");
        normal = branch(object["normal"].toObject(), normal_, 51);
        alternate = object["linked"].toBool()
                        ? normal
                        : branch(object["alternate"].toObject(), alternate_, 11);
    } else {
        normal = alternate = branch(object, normal_, 51);
    }
    apply({{"divisor", double(divisor)},
           {"normalPassCount", double(normal)},
           {"alternatePassCount", double(alternate)}});
}
} // namespace lordly
