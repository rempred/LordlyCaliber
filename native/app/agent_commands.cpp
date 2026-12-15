#include "app/agent_commands.h"
#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/agent_activity.h"
#include "engine/project.h"
#include "engine/scenario_seeder.h"
#include <QFileInfo>
#include <QSet>
#include <optional>
#include <utility>

namespace lordly {
QStringList agentCommandInputs(const QJsonObject &command) {
    QStringList paths{command["patch"].toObject()["sourceFile"].toString(),
                      command["candidateRom"].toString(), command["saveFile"].toString()};
    if (command["op"] == "routine.check" && command.contains("candidateRom"))
        paths << command["candidateLayout"].toString(command["candidateRom"].toString() + ".layout.json");
    const auto *spec = AgentRegistry::instance().find(command["op"].toString());
    if (!spec || spec->effects.outputField != "file")
        paths << command["file"].toString();
    for (const auto &army : command["armies"].toArray())
        paths << army.toObject()["saveFile"].toString();
    auto tracks = command["weapons"].toArray();
    tracks.append(command["body"]);
    tracks.append(command);
    for (const auto &track : tracks)
        for (const auto &file : track.toObject()["files"].toArray())
            paths << file.toString();
    paths.removeAll(QString());
    return paths;
}

namespace {
QString commandError(qsizetype index, const QString &op, const std::exception &error) {
    return QString("Command %1 (%2): %3").arg(index + 1).arg(op, QString::fromUtf8(error.what()));
}

[[noreturn]] void unknownOperation(const QString &op) {
    static const QMap<QString, QString> opHints{
        {"source", "read"},
        {"sources", "files"},
        {"disassemble", "assembly"},
        {"disasm", "assembly"},
        {"hex", "bytes (read) or patch.put with language:\"hex\" (write)"},
        {"bytes.put", "patch.put with language:\"hex\""},
        {"rom.write", "patch.put with language:\"hex\""},
        {"world.map", "campaign.map"},
        {"world.map.set", "campaign.map.set"},
        {"newCampaign", "campaign.setup.set"},
        {"campaign", "campaign.map or campaign.setup"}};
    QString hint = ". Use --capabilities or --schema for available operations.";
    if (opHints.contains(op))
        hint = ". Did you mean \"" + opHints.value(op) +
               "\"? Use --capabilities or --schema for available operations.";
    throw Error("Unknown editor operation: " + op + hint);
}

QJsonValue capabilities(AgentExecutionContext &, const QJsonObject &) {
    return agentCapabilityReport();
}

QJsonValue schema(AgentExecutionContext &, const QJsonObject &o) {
    return agentSchema(o["name"].toString());
}
} // namespace

void registerDiscoveryOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add("capabilities", capabilities, readOnly, noPage,
                 "structured command and workspace discovery, identical to --capabilities", {}, {},
                 shape({{"protocol", number()},
                        {"onboarding", text()},
                        {"operations", object()},
                        {"page", text()},
                        {"guide", text()},
                        {"gameSystems", text()},
                        {"sourceWorkspace", text()},
                        {"schema", text()},
                        {"independentReads", text()},
                        {"workspace", text()}},
                       {"protocol", "operations", "page", "guide", "schema", "independentReads",
                        "workspace"}),
                 {});
    registry.add("schema", schema, readOnly, noPage,
                 "optional name; JSON request/response schemas and examples, without a ROM",
                 {{"name", text()}}, {}, object(), {{"name", "records"}});
}

QString agentOnboarding() {
    return QStringLiteral(
        "Read --guide for CLI rules and routing, or --system workflows for step-by-step recipes.\n"
        "Find game rules and domain guides with --systems, then read with --system TOPIC [--toc | --section HEADING].\n"
        "Trace functions and globals with search, symbol, and xrefs, or extract annotated "
        "assembly and matching C with --rom ROM --extract-sources NEW_FOLDER (US Rev 0).\n"
        "Mutations require --save-project, --output, or --build-plan.\n"
        "Tell the user about any CLI or editor issue, even if you find a workaround. "
        "Draft a report with steps and expected and actual results. The user can post it in Discord. "
        "Get their explicit approval before filing it on GitHub.");
}

QJsonObject agentCapabilityReport() {
    return {
        {"protocol", 1},
        {"version", QStringLiteral(LORDLY_VERSION)},
        {"onboarding", agentOnboarding()},
        {"operations", agentCapabilities()},
        {"page", "Pass page with start and limit to page an array result"},
        {"guide", "--guide [--toc | --section HEADING]"},
        {"gameSystems", "--systems or --system TOPIC [--toc | --section HEADING] (no ROM needed)"},
        {"sourceWorkspace",
         "--rom ROM --extract-sources NEW_FOLDER (annotated assembly, callees.tsv, matching C, "
         "ROM and asset indexes)"},
        {"schema", "--schema or --schema-op OPERATION"},
        {"independentReads", "--read-batch --commands FILE"},
        {"workspace",
         "windows, useWindow, pages, openPage, controls, inspect, items, menuItems, cell, "
         "select, edit, activate, set, expand, focus, key, pointer, wheel, drop, transfer, "
         "clipboard, file, reject, image, navigate, save, export"}};
}

QJsonArray runAgentCommands(Project &project, const QJsonArray &commands, const QString &library,
                            const QString &tools, bool &edited, bool independentReads,
                            const QStringList &protectedPaths, bool allowProjectEdits) {
    const auto &registry = AgentRegistry::instance();
    QStringList inputs = protectedPaths;
    inputs << project.rom().sourcePath();
    QSet<QString> produced;
    QList<const AgentOperationSpec *> specs;
    specs.reserve(commands.size());
    bool writesProject = false;
    QList<qsizetype> batteryInstalls;
    // Preflight the entire batch before executing a handler or creating output files.
    for (qsizetype i = 0; i < commands.size(); ++i) {
        const auto command = commands.at(i).toObject();
        const auto op = command["op"].toString();
        const auto *spec = registry.find(op);
        specs.append(spec);
        if (independentReads && spec && !spec->eligibleForReadBatch(command))
            throw Error(
                QString("Independent read batch rejected command %1 (%2). Only read "
                        "operations without file outputs are allowed. No commands were executed.")
                    .arg(i + 1)
                    .arg(op));
        if (!independentReads) {
            try {
                if (!commands.at(i).isObject() || op.isEmpty())
                    throw Error("Each command must be a JSON object with a nonempty op string");
                if (!spec)
                    unknownOperation(op);
                spec->validate(command);
            } catch (const Error &error) {
                throw Error(commandError(i, op, error));
            }
        }
        if (!spec)
            continue;
        if (spec->effects.kind == AgentEffects::WritesProject)
            writesProject = true;
        // Only a new output from an earlier command can be read without protecting it.
        for (const auto &input : agentCommandInputs(command))
            if (!produced.contains(agentPathKey(input)) || QFileInfo::exists(input))
                inputs << input;
        if (!spec->effects.outputField.isEmpty()) {
            const auto path = command[spec->effects.outputField].toString();
            if (!path.isEmpty())
                produced.insert(agentPathKey(path));
        }
    }
    AgentExecutionContext context{project, QDir(library), tools, edited, AgentStagedWrites(inputs)};
    QJsonArray result;
    std::optional<Project> original;
    const bool previouslyEdited = edited;
    if (writesProject)
        original.emplace(project);
    std::optional<Project> before;
    QStringList actions;
    auto flush = [&] {
        if (!before)
            return;
        recordAgentEdits(*before, project, "CLI commands", actions);
        before.reset();
        actions.clear();
    };
    for (qsizetype i = 0; i < commands.size(); ++i) {
        const auto v = commands.at(i);
        const auto *spec = specs.at(i);
        const auto command = v.toObject();
        const auto op = command["op"].toString();
        try {
            if (!v.isObject())
                throw Error("Each command must be a JSON object with an op string");
            if (!spec) {
                QJsonObject errObj{
                    {"code", "unknown_operation"},
                    {"message", "Unknown editor operation: " + op},
                    {"hint", "Use --capabilities or --schema to discover supported operations."}};
                if (!op.isEmpty())
                    errObj["schema"] = op;
                result.append(
                    QJsonObject{{"index", i + 1}, {"op", op}, {"ok", false}, {"error", errObj}});
                continue;
            }
            if (independentReads)
                spec->validate(command);
            if (spec->effects.batchAction == AgentEffects::FlushEdits)
                flush();
            if (spec->effects.kind == AgentEffects::WritesProject) {
                if (!before)
                    before.emplace(project);
                QStringList parts{op};
                const QString subject = command.contains("table") ? command["table"].toString()
                                                                  : command["kind"].toString();
                if (!subject.isEmpty())
                    parts << subject;
                if (!command["name"].toString().isEmpty())
                    parts << command["name"].toString();
                const QString label = parts.join(' ').trimmed();
                if (!actions.contains(label))
                    actions.append(label);
            }
            auto value = spec->handler(context, command);
            if (spec->effects.batchAction == AgentEffects::InstallBattery &&
                value.toObject().contains("installedBatteryPath")) {
                const auto battery = value.toObject()["installedBatteryPath"].toString();
                checkAgentDestination(battery, inputs);
                if (produced.contains(agentPathKey(battery)))
                    throw Error("Choose a separate destination for the installed battery save");
                produced.insert(agentPathKey(battery));
                batteryInstalls.append(i);
            }
            if (command.contains("page"))
                value = spec->pagination.apply(command, value);
            if (independentReads)
                result.append(
                    QJsonObject{{"index", i + 1}, {"op", op}, {"ok", true}, {"result", value}});
            else
                result.append(value);
        } catch (const std::exception &e) {
            if (independentReads) {
                QJsonObject errObj{{"code", "command_error"}, {"message", commandError(i, op, e)}};
                if (spec)
                    errObj["schema"] = op;
                result.append(
                    QJsonObject{{"index", i + 1}, {"op", op}, {"ok", false}, {"error", errObj}});
                continue;
            }
            if (original)
                project = *original;
            edited = previouslyEdited;
            throw Error(commandError(i, op, e));
        }
    }
    try {
        if (edited && !allowProjectEdits)
            throw Error(
                "Provide --save-project, --output, or --build-plan to check the requested edits");
        flush();
        for (const auto i : std::as_const(batteryInstalls)) {
            auto row = result.at(i).toObject();
            const auto seeded =
                QByteArray::fromBase64(row["save"].toObject()["base64"].toString().toLatin1());
            const auto backup = ScenarioSeeder::install(
                project.runtimeRom(), seeded, row["installedBatteryPath"].toString(),
                agentOptBool(commands.at(i).toObject(), "mergeSlot2", true));
            if (!backup.isEmpty())
                row["backupPath"] = backup;
            result[i] = row;
        }
        context.files.commit();
    } catch (...) {
        if (original)
            project = *original;
        edited = previouslyEdited;
        throw;
    }
    return result;
}
} // namespace lordly
