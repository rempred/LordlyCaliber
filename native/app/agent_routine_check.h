#pragma once
#include "engine/rom.h"
#include <QJsonObject>

namespace lordly {
// Compare independently initialized bounded routine calls from a source ROM and
// an actual exported candidate ROM. Never writes either image or a project.
QJsonObject agentRoutineCheck(const Rom &original, const QString &library,
                              const QJsonObject &request, const Rom *builtCandidate = nullptr);
QJsonObject agentRoutineCheckSchema();
} // namespace lordly
