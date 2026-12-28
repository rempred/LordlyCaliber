#include "app/agent_commands.h"
#include "app/agent_common.h"
#include "app/agent_workspace.h"
#include "app/cli.h"
#include "app/project_save_target.h"
#include "engine/director.h"
#include "engine/project.h"
#include "engine/user_extension.h"
#include "rebuild/compiler.h"
#include "rebuild/user_patches.h"
#include <QApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTextStream>
#include <utility>

namespace lordly::cli {
int runProject(QCoreApplication &app, const QCommandLineParser &parser, bool workspace,
               const QDir &root, const QString &libraryVersionWarning,
               const QString &commandsSource) {
    const auto sourcePath = QFileInfo(parser.value("rom")).canonicalFilePath();
    auto samePath = [](const QString &a, const QString &b) {
        return lordly::agentPathKey(a) == lordly::agentPathKey(b);
    };
    if (parser.isSet("report") &&
        (samePath(parser.value("report"), sourcePath) ||
         (parser.isSet("output") && samePath(parser.value("report"), parser.value("output")))))
        throw lordly::Error("Choose a report path separate from the source and exported ROM");
    const auto savePath = parser.value("save-project");
    const lordly::ProjectSaveTarget saveTarget(savePath);
    const auto savedFile = saveTarget.filePath();
    const auto layoutPath = parser.value("output") + ".layout.json";
    QStringList inputs{sourcePath};
    if (parser.isSet("project")) {
        const auto path = parser.value("project");
        inputs << (QFileInfo(path).isDir() ? QDir(path).filePath("project.json") : path);
    }
    const bool hasCommands = !commandsSource.isEmpty();
    if (hasCommands && commandsSource != "-") {
        inputs << commandsSource;
        if (parser.isSet("save-project") && samePath(savedFile, commandsSource))
            throw lordly::Error("Project destination overlaps the command file");
    }
    if (parser.isSet("output")) {
        for (const auto &input : std::as_const(inputs))
            if (samePath(input, layoutPath)) throw lordly::Error("Layout file overlaps an input");
        if ((parser.isSet("save-project") && samePath(savedFile, layoutPath)) ||
            (parser.isSet("report") && samePath(parser.value("report"), layoutPath)))
            throw lordly::Error("Choose separate layout, project and report paths");
        inputs << layoutPath;
    }
    for (const auto &input : inputs)
        for (const auto &flag : {QString("output"), QString("report")})
            if (parser.isSet(flag) && samePath(input, parser.value(flag)))
                throw lordly::Error("Choose an output or report path separate from the inputs");
    if (parser.isSet("save-project") &&
        (savePath.isEmpty() || samePath(savedFile, sourcePath) ||
         (parser.isSet("output") && samePath(savedFile, parser.value("output"))) ||
         (parser.isSet("report") && samePath(savedFile, parser.value("report")))))
        throw lordly::Error("Choose distinct project, report and ROM destinations");
    if (workspace &&
        (parser.isSet("output") || parser.isSet("save-project") || hasCommands ||
         parser.isSet("report") || parser.isSet("build-plan") || parser.isSet("build-dir")))
        throw lordly::Error("Use workspace save and desktop export inside a workspace session");
    QFile catalog(":/catalog.json");
    if (!catalog.open(QIODevice::ReadOnly))
        throw lordly::Error("Missing record catalog");
    const auto catalogObj = QJsonDocument::fromJson(catalog.readAll()).object();
    auto openedRom = lordly::Rom::open(parser.value("rom"));
    const bool vanillaRom = openedRom.isVanillaRetail();
    QStringList cliWarnings;
    if (!libraryVersionWarning.isEmpty())
        cliWarnings << libraryVersionWarning;
    if (!vanillaRom) {
        cliWarnings << "Non-vanilla input ROM detected: opening a clean retail ROM plus a "
                       ".lcproject file is the supported authoring workflow. Pre-existing ROM "
                       "byte edits outside the project file are not tracked by structured GUI "
                       "domains.";
    }
    const bool readOnlyFallbackAllowed = !vanillaRom && !workspace && !parser.isSet("project") &&
                                         !parser.isSet("save-project") && !parser.isSet("output") &&
                                         !parser.isSet("build-plan") && !parser.isSet("build-dir");
    bool rawRomFallback = false;
    lordly::Project project;
    try {
        project = lordly::Project::fromRom(openedRom, catalogObj);
        auto tryLoad = [&](auto fn, const char *domainName) {
            try {
                fn();
            } catch (const lordly::Error &e) {
                if (vanillaRom)
                    throw;
                cliWarnings << QString("Domain loader skipped on non-vanilla ROM (%1): %2")
                                   .arg(QString::fromLatin1(domainName),
                                        QString::fromUtf8(e.what()));
            }
        };
        tryLoad([&] { project.loadTexts(); }, "texts");
        if (project.rom().revision() == 0) {
            tryLoad([&] { project.loadPromotion(); }, "promotion");
            tryLoad([&] { project.loadShops(); }, "shops");
            tryLoad([&] { project.loadConsumableEffects(); }, "consumableEffects");
            tryLoad([&] { project.loadEncounters(); }, "encounters");
        }
    } catch (const lordly::Error &e) {
        if (!readOnlyFallbackAllowed)
            throw;
        project = lordly::Project::fromRawRom(openedRom, catalogObj);
        rawRomFallback = true;
        cliWarnings << QString("Structured project loaders unavailable on non-vanilla ROM (%1); "
                               "running in raw-ROM inspection fallback mode.")
                           .arg(QString::fromUtf8(e.what()));
    }
    if (parser.isSet("project")) {
        const auto manifest = lordly::Project::readProject(parser.value("project"));
        if (manifest["format"].toString() == "LordlyCaliberProject")
            project.applyManifest(manifest);
        else
            project.importLegacy(manifest);
        cliWarnings << project.importWarnings();
    }
    if (workspace) {
        for (const auto &w : cliWarnings)
            QTextStream(stderr) << "Warning: " << w << '\n';
        if (!project.rom().revision()) {
            project.loadScenarios();
            project.loadWorld();
        }
        return lordly::runAgentWorkspace(static_cast<QApplication &>(app), std::move(project),
                                         parser.value("workspace"), parser.value("tools"), inputs);
    }
    const auto toolRoot = lordly::agentToolchainDirectory(parser.value("tools"));
    QJsonArray commandResults;
    if (hasCommands) {
        const auto path = commandsSource;
        const auto trimmed = path.trimmed();
        const bool looksLikeInlineJson = trimmed.startsWith('[') || trimmed.startsWith('{');
        QByteArray rawCommands;
        if (path == "-") {
            QFile input;
            if (!input.open(stdin, QIODevice::ReadOnly))
                throw lordly::Error("Cannot read commands from stdin: " + input.errorString());
            rawCommands = input.readAll();
        } else {
            QFile input(path);
            if (input.open(QIODevice::ReadOnly)) {
                rawCommands = input.readAll();
            } else if (looksLikeInlineJson) {
                rawCommands = trimmed.toUtf8();
            } else {
                throw lordly::Error("Cannot read commands file \"" + path +
                                    "\": " + input.errorString());
            }
        }
        QJsonParseError error;
        if (rawCommands.startsWith(QByteArray::fromHex("efbbbf")))
            rawCommands.remove(0, 3);
        const auto request = QJsonValue::fromJson(rawCommands, &error);
        if (error.error != QJsonParseError::NoError) {
            if (looksLikeInlineJson)
                throw lordly::Error(
                    QString("Invalid inline --commands JSON at byte %1: %2. In PowerShell, "
                            "pass a file path (--commands commands.json) or pipe via stdin "
                            "(--commands -) so shell quoting does not strip quotes.")
                        .arg(error.offset)
                        .arg(error.errorString()));
            throw lordly::Error(
                QString(
                    "Invalid command JSON at byte %1: %2. Expected an array such as [{\"op\":\"domains\"}].")
                    .arg(error.offset)
                    .arg(error.errorString()));
        }
        if (request.isObject())
            throw lordly::Error(
                "Expected a JSON array of commands; received an object. Wrap the operation in [ ].");
        if (!request.isArray())
            throw lordly::Error(
                "Expected a JSON array of command objects; received a scalar value.");
        const auto commands = request.toArray();
        for (const auto &value : commands) {
            const auto commandInputs = lordly::agentCommandInputs(value.toObject());
            for (const auto &inputFile : commandInputs) {
                if (inputFile.isEmpty())
                    continue;
                if ((parser.isSet("output") && (samePath(inputFile, parser.value("output")) ||
                                                samePath(inputFile, layoutPath))) ||
                    (parser.isSet("report") && samePath(inputFile, parser.value("report"))) ||
                    (parser.isSet("save-project") && samePath(inputFile, savedFile)))
                    throw lordly::Error("Choose destinations separate from command input files: " +
                                        inputFile);
            }
        }
        inputs << parser.value("output") << parser.value("report");
        if (parser.isSet("save-project"))
            inputs << savedFile;
        bool edited = false;
        const bool allowProjectEdits = parser.isSet("save-project") || parser.isSet("output") ||
                                       parser.isSet("build-plan") || parser.isSet("build-dir");
        commandResults =
            lordly::runAgentCommands(project, commands, root.absolutePath(), toolRoot, edited,
                                     parser.isSet("read-batch"), inputs, allowProjectEdits);
    }
    QJsonObject report{
        {"version", QStringLiteral(LORDLY_VERSION)},
        {"onboarding", lordly::agentOnboarding()},
        {"title", project.rom().title()},
        {"revision", project.rom().revision()},
        {"vanillaRom", vanillaRom},
        {"classes", rawRomFallback ? 0 : project.records(lordly::Table::Classes).size()},
        {"items", rawRomFallback ? 0 : project.records(lordly::Table::Items).size()},
        {"consumables", rawRomFallback ? 0 : project.records(lordly::Table::Consumables).size()},
        {"consumableEffectModels",
         project.consumableEffects() ? project.consumableEffects()->models().size() : 0},
        {"shops", project.shops() ? project.shops()->size() - 1 : 0},
        {"encounterPools", project.encounters() ? lordly::Encounters::poolCount : 0},
        {"changedEntries", rawRomFallback ? 0 : project.changedRecords()},
        {"pendingImportedSections",
         rawRomFallback ? QJsonArray{}
                        : QJsonArray::fromStringList(project.pendingLegacySections())}};
    if (rawRomFallback)
        report["rawRomFallback"] = true;
    if (!cliWarnings.isEmpty())
        report["warnings"] = QJsonArray::fromStringList(cliWarnings);
    if (parser.isSet("directors") || parser.isSet("scene")) {
        const auto directors = lordly::Directors::load(project.rom());
        QJsonObject classes;
        int commandCount = 0;
        for (const auto &r : directors.entries()) {
            const auto key = QString::number(r.program.resourceClass());
            classes[key] = classes[key].toInt() + 1;
            commandCount += int(r.program.commands.size());
        }
        report["directors"] = QJsonObject{{"selectors", directors.selectors().size()},
                                          {"streams", directors.entries().size()},
                                          {"commands", commandCount},
                                          {"resourceClasses", classes}};
        if (parser.isSet("scene")) {
            bool valid = false;
            const auto offset = parser.value("scene").toUInt(&valid, 16);
            if (!valid || offset < 0x594284)
                throw lordly::Error("Enter a Director z64 payload offset in hexadecimal");
            const auto scene = directors.entries().constFind(offset - 0x594284);
            if (scene == directors.entries().end())
                throw lordly::Error("No Director stream has that z64 payload offset");
            QJsonArray commands, selectors;
            for (int selector : scene->selectors)
                selectors.append(selector);
            for (const auto &command : scene->program.commands) {
                const auto definition = lordly::Directors::grammar().value(command.opcode);
                QJsonArray operands;
                for (int i = 0; i < command.operands.size(); ++i)
                    operands.append(QJsonObject{{"role", definition.operands.value(i)},
                                                {"value", qint64(command.operands[i])}});
                commands.append(QJsonObject{{"word", command.word},
                                            {"opcode", qint64(command.opcode)},
                                            {"name", definition.name},
                                            {"operands", operands}});
            }
            report["scene"] = QJsonObject{{"name", scene->name},
                                          {"z64PayloadOffset", qint64(offset)},
                                          {"resourceKey", qint64(scene->key)},
                                          {"selectors", selectors},
                                          {"resourceClass", scene->program.resourceClass()},
                                          {"commands", commands}};
        }
    }
    if (parser.isSet("output") || parser.isSet("build-plan") || parser.isSet("build-dir")) {
        auto destination = QDir::tempPath();
        if (parser.isSet("build-dir")) {
            destination = QDir(parser.value("build-dir")).absolutePath();
            if (!QDir().mkpath(destination))
                throw lordly::Error("Cannot create build folder");
        }
        QTemporaryDir build(QDir(destination).filePath("lordly-build-XXXXXX"));
        if (!build.isValid())
            throw lordly::Error("Cannot create temporary export directory");
        if (parser.isSet("build-dir")) {
            build.setAutoRemove(false);
            report["buildDirectory"] = build.path();
            QTextStream(stderr) << "Build directory: " << build.path() << Qt::endl;
        }
        QJsonArray modules, steps;
        auto result = lordly::rebuild(project, toolRoot, build.path(), {},
                                      parser.isSet("build-plan") ? &modules : nullptr,
                                      parser.isSet("build-plan") ? &steps : nullptr);
        if (parser.isSet("build-plan")) {
            report["modules"] = modules;
            report["steps"] = steps;
            if (result.linkedLayout) report["shiftedScopes"] = result.shiftedScopes;
            report["requiresExpansionPak"] =
                lordly::UserExtensionPlacement::read(lordly::Rom::fromBytes(result.image))
                    .has_value() ||
                lordly::hasEnabledExpansionPakPatches(project.codePatches());
        }
        if (parser.isSet("output")) {
            lordly::exportRom(project, result, parser.value("output"));
            report["output"] = parser.value("output");
            if (result.linkedLayout) report["layoutFile"] = layoutPath;
        }
        report["buildTelemetry"] = result.telemetry.toJson();
        report["build"] = QJsonArray::fromStringList(result.report);
    }
    if (parser.isSet("save-project")) {
        saveTarget.save(project);
        report["savedProject"] = savePath;
    }
    if (hasCommands)
        report["results"] = commandResults;
    auto output = QJsonDocument(report).toJson();
    if (parser.isSet("report"))
        lordly::atomicWrite(parser.value("report"), output);
    if (!parser.isSet("report-only"))
        QTextStream(stdout) << output;
    return 0;
}
} // namespace lordly::cli
