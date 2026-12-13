#pragma once
#include <QCommandLineParser>
#include <QDir>

class QCoreApplication;

namespace lordly::cli {
bool showGuide(const QCommandLineParser &parser, const QDir &root, const QString &libraryVersionWarning);
int runProject(QCoreApplication &app, const QCommandLineParser &parser, bool workspace,
               const QDir &root, const QString &libraryVersionWarning, const QString &commandsSource);
} // namespace lordly::cli
