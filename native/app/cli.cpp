#include "app/agent_commands.h"
#include "app/agent_rom_sources.h"
#include "app/agent_workspace.h"
#include "app/project_save_target.h"
#include "engine/director.h"
#include "engine/project.h"
#include "engine/user_extension.h"
#include "rebuild/compiler.h"
#include "rebuild/user_patches.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextStream>
#include <QVector>

namespace {
struct MarkdownSection {
    int level = 0;
    QString title;
    int startLine = 0; // 1-based inclusive
    int endLine = 0;   // 1-based inclusive
};

struct ParsedMarkdown {
    QString docTitle;
    QStringList lines;
    QVector<MarkdownSection> sections;
};

ParsedMarkdown parseMarkdownDoc(const QString &text) {
    ParsedMarkdown out;
    QString normalized = text;
    normalized.replace("\r\n", "\n");
    normalized.replace('\r', '\n');
    out.lines = normalized.split('\n');
    if (!out.lines.isEmpty() && out.lines.last().isEmpty())
        out.lines.removeLast();

    struct RawHeading {
        int level = 0;
        QString title;
        int line = 0; // 1-based
    };
    QVector<RawHeading> allHeadings;
    bool inFence = false;
    QChar fenceChar;
    int fenceLen = 0;

    for (int i = 0; i < out.lines.size(); ++i) {
        const QString &line = out.lines[i];
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith("```") || trimmed.startsWith("~~~")) {
            const QChar ch = trimmed[0];
            int count = 0;
            while (count < trimmed.size() && trimmed[count] == ch)
                ++count;
            if (!inFence) {
                inFence = true;
                fenceChar = ch;
                fenceLen = count;
            } else if (ch == fenceChar && count >= fenceLen) {
                inFence = false;
            }
            continue;
        }
        if (inFence)
            continue;
        int level = 0;
        while (level < line.size() && level < 4 && line[level] == '#')
            ++level;
        if (level >= 1 && level <= 3 && level < line.size() && line[level] == ' ') {
            const QString title = line.mid(level + 1).trimmed();
            if (level == 1 && out.docTitle.isEmpty())
                out.docTitle = title;
            allHeadings.push_back({level, title, i + 1});
        }
    }

    const int totalLines = out.lines.size();
    for (int i = 0; i < allHeadings.size(); ++i) {
        const auto &h = allHeadings[i];
        if (h.level < 2)
            continue;
        int endLine = totalLines;
        for (int j = i + 1; j < allHeadings.size(); ++j) {
            if (allHeadings[j].level <= h.level) {
                endLine = allHeadings[j].line - 1;
                break;
            }
        }
        while (endLine > h.line && out.lines[endLine - 1].trimmed().isEmpty())
            --endLine;
        out.sections.push_back({h.level, h.title, h.line, endLine});
    }
    return out;
}

QString formatMarkdownToc(const QString &fallbackTitle, const QString &text) {
    const auto doc = parseMarkdownDoc(text);
    const QString title = doc.docTitle.isEmpty() ? fallbackTitle : doc.docTitle;
    QString out;
    out += QString("# %1 (%2 lines)\n").arg(title).arg(doc.lines.size());
    if (doc.sections.isEmpty()) {
        out += "No ## or ### sections found.\n";
        return out;
    }
    out += "Use --section \"<heading>\" to print a matching section.\n\n";
    for (const auto &sec : doc.sections) {
        const QString indent = sec.level == 3 ? "  " : "";
        out += QString("%1- [L%2-L%3] %4\n")
                   .arg(indent)
                   .arg(sec.startLine)
                   .arg(sec.endLine)
                   .arg(sec.title);
    }
    return out;
}

QString extractMarkdownSection(const QString &text, const QString &query) {
    const QString needle = query.trimmed();
    if (needle.isEmpty())
        throw lordly::Error("--section requires a non-empty heading query.");
    const auto doc = parseMarkdownDoc(text);
    QVector<MarkdownSection> matched;
    for (const auto &sec : doc.sections) {
        if (!sec.title.contains(needle, Qt::CaseInsensitive))
            continue;
        bool coveredByParent = false;
        for (const auto &prev : matched) {
            if (sec.startLine >= prev.startLine && sec.endLine <= prev.endLine) {
                coveredByParent = true;
                break;
            }
        }
        if (!coveredByParent)
            matched.push_back(sec);
    }
    if (matched.isEmpty()) {
        QStringList headings;
        for (const auto &sec : doc.sections)
            headings << sec.title;
        throw lordly::Error(
            QString("No section heading matches \"%1\". Available sections: %2")
                .arg(needle, headings.isEmpty() ? QString("(none)") : headings.join("; ")));
    }
    QStringList blocks;
    for (const auto &sec : matched) {
        QStringList slice;
        for (int line = sec.startLine; line <= sec.endLine; ++line)
            slice << doc.lines[line - 1];
        blocks << slice.join('\n');
    }
    return blocks.join("\n\n") + '\n';
}
} // namespace

int main(int argc, char **argv) {
    bool workspace = false;
    for (int i = 1; i < argc; ++i)
        workspace |=
            QByteArray(argv[i]) == "--workspace" || QByteArray(argv[i]).startsWith("--workspace=");
    std::unique_ptr<QCoreApplication> app;
    if (workspace) {
        if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
            qputenv("QT_QPA_PLATFORM", "offscreen");
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        app = std::make_unique<QApplication>(argc, argv);
        if (QGuiApplication::platformName() == "offscreen") {
            // The offscreen plugin does not load the Windows system font database.
            const QDir fonts(QStandardPaths::writableLocation(QStandardPaths::FontsLocation));
            for (const auto name : {"segoeui.ttf", "segoeuib.ttf", "segoeuii.ttf", "georgia.ttf",
                                    "georgiab.ttf", "pala.ttf", "palab.ttf", "consola.ttf"})
                QFontDatabase::addApplicationFont(fonts.filePath(name));
        }
    } else
        app = std::make_unique<QCoreApplication>(argc, argv);
    app->setApplicationName("LordlyCaliber-cli");
    app->setApplicationVersion(LORDLY_VERSION);
    app->setOrganizationName("LordlyCaliber");
    QCommandLineParser parser;
    parser.setApplicationDescription(
        "Inspect or rebuild an Ogre Battle 64 project without the desktop UI.\n\n" +
        lordly::agentOnboarding());
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOptions(
        {{{"r", "rom"}, "Source ROM (read-only).", "path"},
         {{"p", "project"}, "Project manifest, folder or archive to apply.", "path"},
         {{"o", "output"}, "Export destination. Omit to inspect only.", "path"},
         {"report", "Write inspection/build results as JSON.", "path"},
         {"report-only", "Write successful results only to --report. Errors still go to stderr."},
         {"schema", "Print all structured operation contracts as JSON (no ROM required)."},
         {"schema-op", "Print one structured operation contract (no ROM required).", "operation"},
         {"read-batch", "With --commands, run independent read operations and report each result or error."},
         {"capabilities", "List structured editor operations and desktop workspace access."},
         {"guide", "Read the packaged CLI guide without a ROM."},
         {"systems", "List game mechanics, domain, and workflow guides without a ROM."},
         {"system", "Read a packaged guide or chapter. Use --systems for topic IDs.", "topic"},
         {"toc", "With --guide, --systems, or --system, list section headings and line ranges."},
         {"section", "With --guide, --systems, or --system, print only matching section(s).", "query"},
         {"settings-dir", "Store user INI preferences in this folder for this invocation.", "folder"},
         {"commands", "Execute an ordered JSON array of editor operations (use - for stdin).",
          "path"},
         {"save-project", "Save the project as a .json file, folder, or .lcproject archive.",
          "path"},
         {"library", "Directory containing packaged game and reference folders.", "path"},
         {"extract-sources", "Create a searchable assembly and matching C workspace from --rom (US Rev 0).", "new-folder"},
         {"build-plan", "Run the export checks and report active source modules, addresses, "
                        "bindings and source."},
         {"build-dir",
          "Keep compiler inputs, listings, objects, linker scripts and linked code in a new "
          "directory inside this folder.",
          "folder"},
         {"workspace",
          "Open an independent headless desktop session. JSON Lines file or - for interactive "
          "stdin.",
          "path"},
         {"directors", "Inspect the ROM's Director resource directory."},
         {"scene", "Inspect commands at a Director z64 payload offset (hex).", "offset"},
         {"tools", "N64 compiler directory. Defaults to the portable bundle.", "path"}});
    // Qt's automatic help/error exit may open a Windows dialog when the
    // executable is run with redirected handles. This entry point is a CLI.
    if (!parser.parse(app->arguments())) {
        QTextStream(stderr) << parser.errorText() << '\n';
        return 2;
    }
    if (app->arguments().size() == 1) {
        QTextStream(stdout) << lordly::agentOnboarding() << "\nRun --help for all options.\n";
        return 0;
    }
    const bool help = parser.isSet("help") || parser.isSet("help-all");
    if (!help && !parser.isSet("version") && parser.isSet("extract-sources")) {
        // Source extraction reads the supplied image, including an already exported ROM.
        const QStringList allowed{"r", "rom", "library", "extract-sources"};
        for (const auto &option : parser.optionNames())
            if (!allowed.contains(option)) {
                QTextStream(stderr) << "Use --extract-sources separately from --" << option
                                    << ". Its report is written to source-workspace.json.\n";
                return 2;
            }
    }
    if (help || (!parser.isSet("rom") && !parser.isSet("version") &&
                 !parser.isSet("capabilities") && !parser.isSet("guide") &&
                 !parser.isSet("schema") && !parser.isSet("schema-op") &&
                 !parser.isSet("systems") && !parser.isSet("system"))) {
        QTextStream(stdout) << parser.helpText();
        return help ? 0 : 2;
    }
    if (parser.isSet("version")) {
        QTextStream(stdout) << app->applicationName() << ' ' << app->applicationVersion() << '\n';
        return 0;
    }
    if (parser.isSet("capabilities")) {
        QTextStream(stdout) << QJsonDocument(lordly::agentCapabilityReport()).toJson();
        return 0;
    }
    try {
        if (parser.isSet("schema") || parser.isSet("schema-op")) {
            QTextStream(stdout) << QJsonDocument(lordly::agentSchema(parser.value("schema-op"))).toJson();
            return 0;
        }
        if (parser.isSet("report-only") && !parser.isSet("report"))
            throw lordly::Error("--report-only requires --report PATH");
        QString commandsSource = parser.value("commands");
        if (parser.isSet("read-batch") && !parser.isSet("commands")) {
            const auto pos = parser.positionalArguments();
            if (pos.size() == 1)
                commandsSource = pos.first();
            else
                throw lordly::Error("--read-batch requires --commands FILE or --commands -");
        } else if (!parser.positionalArguments().isEmpty()) {
            throw lordly::Error("Unexpected positional argument: " +
                                parser.positionalArguments().first() +
                                " (pass --commands FILE for command files)");
        }
        if (parser.isSet("settings-dir")) {
            const auto path = parser.value("settings-dir");
            if (path.isEmpty() || !QDir().mkpath(path))
                throw lordly::Error("Cannot create settings folder: " + path);
            const QString absSettings = QFileInfo(path).absoluteFilePath();
            qputenv("LORDLY_SETTINGS_DIR", absSettings.toUtf8());
            QSettings::setDefaultFormat(QSettings::IniFormat);
            QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, absSettings);
        }
        const QDir root = [&] {
            if (!parser.value("library").isEmpty())
                return QDir(QFileInfo(parser.value("library")).absoluteFilePath());
            const QDir appDir(QCoreApplication::applicationDirPath());
            if (QFileInfo::exists(appDir.filePath("game")))
                return appDir;
            for (const char *rel : {"..", "../.."}) {
                const QString cand = appDir.filePath(QString::fromLatin1(rel));
                if (QFileInfo::exists(QDir(cand).filePath("game/accepted/rom-owners.json")))
                    return QDir(QFileInfo(cand).absoluteFilePath());
            }
            return appDir;
        }();
        const QString libraryVersionWarning = [&]() -> QString {
            QFile buildInfo(root.filePath("build-info.json"));
            if (!buildInfo.open(QIODevice::ReadOnly))
                return {};
            const auto doc = QJsonDocument::fromJson(buildInfo.readAll());
            const QString libVersion = doc.object().value("version").toString().trimmed();
            if (libVersion.isEmpty() || libVersion == QStringLiteral(LORDLY_VERSION))
                return {};
            return QString("Library folder version (%1) does not match LordlyCaliber-cli (%2). "
                           "Run the CLI from the matching release folder.")
                .arg(libVersion, QStringLiteral(LORDLY_VERSION));
        }();
        if (parser.isSet("extract-sources")) {
            if (!libraryVersionWarning.isEmpty())
                QTextStream(stderr) << "Warning: " << libraryVersionWarning << '\n';
            const auto result = lordly::extractRomSources(lordly::Rom::open(parser.value("rom")),
                                                         root, parser.value("extract-sources"));
            QTextStream(stdout) << QJsonDocument(result).toJson();
            return 0;
        }
        if (parser.isSet("toc") && parser.isSet("section"))
            throw lordly::Error("Use --toc or --section, not both.");
        if ((parser.isSet("toc") || parser.isSet("section")) &&
            !parser.isSet("guide") && !parser.isSet("systems") && !parser.isSet("system"))
            throw lordly::Error("--toc and --section require --guide, --systems, or --system TOPIC.");
        if (parser.isSet("guide") || parser.isSet("systems") || parser.isSet("system")) {
            if (!libraryVersionWarning.isEmpty())
                QTextStream(stderr) << "Warning: " << libraryVersionWarning << '\n';
            const QString refDir =
                QFileInfo::exists(root.filePath("reference")) ? "reference" : "docs";
            QString filename = parser.isSet("systems") ? "game-systems.md" : "agent-cli.md";
            if (parser.isSet("system")) {
                const auto topic = parser.value("system");
                static const QRegularExpression topicId("\\A[a-z0-9]+(?:-[a-z0-9]+)*\\z");
                if (!topicId.match(topic).hasMatch())
                    throw lordly::Error("Use a topic ID from --systems, for example status-effects or workflows.");
                const QStringList candidates{
                    topic + ".md",
                    "mechanics-" + topic + ".md",
                    "agent-" + topic + ".md",
                };
                filename.clear();
                for (const auto &cand : candidates) {
                    if (QFileInfo::exists(root.filePath(refDir + "/" + cand))) {
                        filename = cand;
                        break;
                    }
                }
                if (filename.isEmpty())
                    throw lordly::Error("No packaged guide for " + topic + ". See --systems for topic IDs.");
            }
            QFile guide(root.filePath(refDir + "/" + filename));
            if (!guide.open(QIODevice::ReadOnly))
                throw lordly::Error("Cannot read packaged reference/" + filename);
            const QString content = QString::fromUtf8(guide.readAll());
            if (parser.isSet("toc"))
                QTextStream(stdout) << formatMarkdownToc(filename, content);
            else if (parser.isSet("section"))
                QTextStream(stdout) << extractMarkdownSection(content, parser.value("section"));
            else
                QTextStream(stdout) << content;
            return 0;
        }
        const auto sourcePath = QFileInfo(parser.value("rom")).canonicalFilePath();
        auto samePath = [](const QString &a, const QString &b) {
            QFileInfo first(a), second(b);
            return first.absoluteFilePath().compare(second.absoluteFilePath(),
                                                    Qt::CaseInsensitive) == 0 ||
                   (!first.canonicalFilePath().isEmpty() &&
                    first.canonicalFilePath() == second.canonicalFilePath());
        };
        if (parser.isSet("report") &&
            (samePath(parser.value("report"), sourcePath) ||
             (parser.isSet("output") && samePath(parser.value("report"), parser.value("output")))))
            throw lordly::Error("Choose a report path separate from the source and exported ROM");
        const auto savePath = parser.value("save-project");
        const lordly::ProjectSaveTarget saveTarget(savePath);
        const auto savedFile = saveTarget.filePath();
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
        const bool readOnlyFallbackAllowed =
            !vanillaRom && !workspace && !parser.isSet("project") &&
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
            return lordly::runAgentWorkspace(*static_cast<QApplication *>(app.get()),
                                             std::move(project), parser.value("workspace"),
                                             parser.value("tools"));
        }
        auto toolRoot = parser.value("tools");
        if (toolRoot.isEmpty()) {
            const auto bundled =
                QDir(QCoreApplication::applicationDirPath()).filePath("n64-toolchain");
            if (QFileInfo::exists(bundled))
                toolRoot = bundled;
            else if (!qEnvironmentVariableIsEmpty("LORDLY_N64_TOOLCHAIN"))
                toolRoot = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            else {
                const QDir appDir(QCoreApplication::applicationDirPath());
                for (const char *rel : {"../.local/n64-toolchain", "../../.local/n64-toolchain"}) {
                    const auto candidate = appDir.filePath(rel);
                    if (QFileInfo::exists(candidate)) {
                        toolRoot = QFileInfo(candidate).absoluteFilePath();
                        break;
                    }
                }
                if (toolRoot.isEmpty())
                    toolRoot = bundled;
            }
        }
        QJsonArray commandResults;
        if (hasCommands) {
            const auto path = commandsSource;
            const auto trimmed = path.trimmed();
            const bool looksLikeInlineJson =
                trimmed.startsWith('[') || trimmed.startsWith('{');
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
                    throw lordly::Error("Cannot read commands file \"" + path + "\": " +
                                        input.errorString());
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
                throw lordly::Error(QString("Invalid command JSON at byte %1: %2. Expected an array such as [{\"op\":\"domains\"}].")
                                        .arg(error.offset).arg(error.errorString()));
            }
            if (request.isObject())
                throw lordly::Error("Expected a JSON array of commands; received an object. Wrap the operation in [ ].");
            if (!request.isArray())
                throw lordly::Error("Expected a JSON array of command objects; received a scalar value.");
            const auto commands = request.toArray();
            for (const auto &value : commands) {
                const auto operation = value.toObject();
                const auto sourceFile = operation["patch"].toObject()["sourceFile"].toString();
                const auto candidateRom = operation["candidateRom"].toString();
                QStringList commandInputs{sourceFile, candidateRom, operation["file"].toString(),
                                          operation["saveFile"].toString()};
                for (const auto &f : operation["files"].toArray())
                    if (f.isString())
                        commandInputs << f.toString();
                if (operation["op"] == "combat.weaponLayers") {
                    auto tracks = operation["weapons"].toArray();
                    tracks.append(operation["body"]);
                    for (const auto &track : tracks)
                        for (const auto &file : track.toObject()["files"].toArray())
                            commandInputs << file.toString();
                }
                for (const auto &inputFile : commandInputs) {
                    if (inputFile.isEmpty())
                        continue;
                    if ((parser.isSet("output") && samePath(inputFile, parser.value("output"))) ||
                        (parser.isSet("report") && samePath(inputFile, parser.value("report"))) ||
                        (parser.isSet("save-project") && samePath(inputFile, savedFile)))
                        throw lordly::Error("Choose destinations separate from command input files: " + inputFile);
                }
            }
            bool edited = false;
            commandResults =
                lordly::runAgentCommands(project, commands, root.absolutePath(), toolRoot, edited,
                                         parser.isSet("read-batch"));
            if (edited && !parser.isSet("save-project") && !parser.isSet("output") &&
                !parser.isSet("build-plan") && !parser.isSet("build-dir"))
                throw lordly::Error("Provide --save-project, --output, or --build-plan to check "
                                    "the requested edits");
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
                report["requiresExpansionPak"] =
                    lordly::UserExtensionPlacement::read(lordly::Rom::fromBytes(result.image))
                        .has_value() ||
                    lordly::hasEnabledExpansionPakPatches(project.codePatches());
            }
            if (parser.isSet("output")) {
                lordly::exportRom(project, result, parser.value("output"));
                report["output"] = parser.value("output");
            }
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
    } catch (const std::exception &error) {
        QTextStream(stderr) << error.what() << Qt::endl;
        return 1;
    }
}
