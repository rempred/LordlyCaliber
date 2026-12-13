#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>

namespace lordly {
class Compiler;
class Project;

void rebuildPromotion(const Project &project, const Compiler &compiler, const QString &directory,
                      QByteArray &image, QStringList &report);
} // namespace lordly
