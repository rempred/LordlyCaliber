#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/class_data.h"
#include "engine/project.h"
#include "engine/save_document.h"
#include "engine/scenario_seeder.h"
#include <optional>

namespace lordly {
namespace {
QJsonValue mission(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &files = ctx.files;
    const auto op = o["op"].toString();
    QJsonArray result;
    if (p.runtimeRom().revision())
        throw Error("Mission seeding requires US Rev 0");
    const ScenarioSeeder seeder(p.runtimeRom());
    if (op == "missions") {
        for (const auto &choice : seeder.choices())
            result.append(QJsonObject{{"choice", result.size()},
                                      {"mission", choice.mission},
                                      {"location", choice.location},
                                      {"event", choice.route.event},
                                      {"node", choice.route.node}});
        return result;
    }
    const auto choice = agentBoundedInt(o["choice"], "choice", 0, int(seeder.choices().size()) - 1);
    std::optional<SaveDocument> donor;
    const bool hasSaveFile =
        o.contains("saveFile") && !o["saveFile"].toString().trimmed().isEmpty();
    const bool hasArmy = o.contains("army") && !o["army"].toString().trimmed().isEmpty();
    if (hasSaveFile && hasArmy)
        throw Error("Specify either saveFile or army, not both");
    if (hasSaveFile || hasArmy) {
        const auto bytes = hasSaveFile
                               ? files.read(o["saveFile"].toString())
                               : QByteArray::fromBase64(agentReqStr(o, "army").toLatin1(),
                                                        QByteArray::AbortOnBase64DecodingErrors);
        donor = SaveDocument::open(seeder.rom(), bytes, p.records(Table::Classes).size());
        if (!donor->battery())
            throw Error("Supply a battery save for a donor army");
        if (o.contains("slot"))
            donor->selectSlot(agentBoundedInt(o["slot"], "slot", 0, 15));
    } else if (o.contains("slot"))
        throw Error("slot requires a donor army");
    const auto projectClasses =
        p.hasClassData() ? std::optional<ClassData>(p.classData()) : std::nullopt;
    const auto seeded =
        seeder.seed(choice, donor ? &*donor : nullptr, projectClasses ? &*projectClasses : nullptr);
    auto out = agentBinaryJson(seeded);
    if (o.contains("outputSave") && !o["outputSave"].toString().trimmed().isEmpty()) {
        out["outputSave"] = files.stage(o["outputSave"].toString(), seeded);
    }
    return out;
}

QJsonValue seedPlaytest(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &project = ctx.project;
    auto &files = ctx.files;
    if (project.runtimeRom().revision() != 0)
        throw Error("playtest.seed requires a US Rev 0 ROM");
    const ScenarioSeeder seeder(project.runtimeRom());
    const auto &choices = seeder.choices();
    if (choices.isEmpty())
        throw Error("No mission seed choices available");
    int choiceIdx = -1;
    if (o.contains("choice")) {
        choiceIdx = agentBoundedInt(o["choice"], "choice", 0, int(choices.size()) - 1);
    } else if (o.contains("mission") && !o["mission"].toString().trimmed().isEmpty()) {
        const QString needle = o["mission"].toString().trimmed();
        for (int i = 0; i < choices.size(); ++i) {
            if (choices[i].mission.contains(needle, Qt::CaseInsensitive) ||
                choices[i].location.contains(needle, Qt::CaseInsensitive)) {
                choiceIdx = i;
                break;
            }
        }
        if (choiceIdx < 0)
            throw Error("No mission seed matched: " + needle);
    } else {
        throw Error("playtest.seed requires choice (index from missions) or mission (name query)");
    }

    std::optional<SaveDocument> donor;
    const bool hasSaveFile =
        o.contains("saveFile") && !o["saveFile"].toString().trimmed().isEmpty();
    const bool hasArmy = o.contains("army") && !o["army"].toString().trimmed().isEmpty();
    if (hasSaveFile && hasArmy)
        throw Error("Specify either saveFile or army, not both");
    if (hasSaveFile || hasArmy) {
        const QByteArray raw =
            hasSaveFile ? files.read(o["saveFile"].toString())
                        : QByteArray::fromBase64(o["army"].toString().toLatin1(),
                                                 QByteArray::AbortOnBase64DecodingErrors);
        donor.emplace(
            SaveDocument::open(seeder.rom(), raw, int(project.records(Table::Classes).size())));
        if (!donor->battery())
            throw Error("playtest.seed donor save must be a battery save (.sra / .SaveRAM)");
        if (o.contains("slot"))
            donor->selectSlot(agentBoundedInt(o["slot"], "slot", 0, 15));
    } else if (o.contains("slot")) {
        throw Error("slot requires saveFile or army");
    }

    const auto projectClasses =
        project.hasClassData() ? std::optional<ClassData>(project.classData()) : std::nullopt;
    const QByteArray seeded = seeder.seed(choiceIdx, donor ? &*donor : nullptr,
                                          projectClasses ? &*projectClasses : nullptr);
    const auto &picked = choices[choiceIdx];
    QJsonObject result{{"choice", choiceIdx},         {"mission", picked.mission},
                       {"location", picked.location}, {"event", picked.route.event},
                       {"node", picked.route.node},   {"save", agentBinaryJson(seeded)}};

    if (o.contains("outputSave") && !o["outputSave"].toString().trimmed().isEmpty()) {
        result["outputSave"] = files.stage(o["outputSave"].toString(), seeded);
    }
    if (o.contains("project64Exe") && !o["project64Exe"].toString().trimmed().isEmpty()) {
        if (ScenarioSeeder::project64Running())
            throw Error("Close Project64 before installing a battery save so emulator exit "
                        "does not overwrite SRAM");
        const QString battery =
            ScenarioSeeder::batteryPath(project.runtimeRom(), o["project64Exe"].toString());
        result["installedBatteryPath"] = battery;
    }
    return result;
}
} // namespace

void registerMissionOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const AgentEffects seedSave{AgentEffects::ReadOnly, "outputSave"};

    const AgentEffects playtest{
        .kind = AgentEffects::WritesSave,
        .outputField = "outputSave",
        .additionalOutput =
            [](const QJsonObject &o) { return !o["project64Exe"].toString().isEmpty(); },
        .batchAction = AgentEffects::InstallBattery};

    registry.add(
        "missions", mission, readOnly, arrayPage,
        "list testable mission choices in the input ROM. Export first to test project edits.", {},
        {}, list(object()), {});
    registry.add(
        "mission.seed", mission, seedSave, noPage,
        "choice from missions, optional army/saveFile and slot, optional outputSave. Returns a "
        "prepared battery save.",
        {{"choice", intOrHex()},
         {"army", text()},
         {"saveFile", text()},
         {"slot", intOrHex()},
         {"outputSave", text()}},
        {"choice"}, binary(), {{"choice", 0}});

    registry.add(
        "playtest.seed", seedPlaytest, playtest, noPage,
        "stage a mission battery save (.sra) with a custom saveFile/army and write outputSave "
        "or install into Project64",
        {{"choice", intOrHex()},
         {"mission", text()},
         {"saveFile", text()},
         {"army", text()},
         {"slot", intOrHex()},
         {"outputSave", text()},
         {"project64Exe", text()},
         {"mergeSlot2", type("boolean")}},
        {}, object(), {{"mission", "Tenne"}, {"outputSave", "playtest.sra"}},
        "Seed a mission battery save with an optional custom donor saveFile/army and write "
        "outputSave or install into Project64.");
}
} // namespace lordly
