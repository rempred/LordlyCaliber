#include "app/main_window.h"
#include "app/theme.h"
#include "app/diagnostics.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QSettings>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("LordlyCaliber");
    app.setApplicationVersion(LORDLY_VERSION);
    app.setOrganizationName("LordlyCaliber");
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption(QCommandLineOption(
        "settings-dir", "Store user settings, recovery, and crash logs in this folder.", "folder"));
    parser.addPositionalArgument("rom", "ROM to open");
    parser.process(app);
    if (parser.isSet("settings-dir")) {
        const QString absSettings = QFileInfo(parser.value("settings-dir")).absoluteFilePath();
        QDir().mkpath(absSettings);
        qputenv("LORDLY_SETTINGS_DIR", absSettings.toUtf8());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, absSettings);
    }
    lordly::Diagnostics diagnostics;
    lordly::applyEditorTheme(app);
    QIcon appIcon(":/app/assets/lordly_caliber.ico");
    if (appIcon.isNull())
        appIcon.addFile(":/app/assets/lordly_caliber_256.png");
    app.setWindowIcon(appIcon);
    lordly::MainWindow window;
    window.show();
    if (!parser.positionalArguments().isEmpty())
        window.loadRom(parser.positionalArguments().front());
    return app.exec();
}
