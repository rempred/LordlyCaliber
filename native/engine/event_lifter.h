#pragma once
#include "engine/rom.h"
#include <QJsonObject>
#include <QString>
#include <QVector>
namespace lordly {

struct EventLiftResult {
    bool ok = false;
    QJsonObject tree;
    QVector<int> unsupportedOffsets;
    QString reason;
};

// Lifts recognized retail event handlers into equivalent EventAuthoring JSON
// trees so modders can convert retail rules into editable blocks without
// modifying untouched retail bytecode.
class EventLifter {
  public:
    static EventLiftResult lift(const QByteArray &program, int row, int group, int entry,
                                const QString &name = {}, const QString &id = {});
};

} // namespace lordly
