#include "app/cli.h"
#include "app/agent_commands.h"
#include "app/agent_rom_sources.h"
#include "app/agent_schema.h"
#include <QApplication>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QJsonDocument>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <memory>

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
        if (lordly::cli::showGuide(parser, root, libraryVersionWarning))
            return 0;
        return lordly::cli::runProject(*app, parser, workspace, root, libraryVersionWarning,
                                       commandsSource);
    } catch (const std::exception &error) {
        QTextStream(stderr) << error.what() << Qt::endl;
        return 1;
    }
}
