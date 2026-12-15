#pragma once
#include "engine/rom.h"
#include <QJsonObject>

namespace lordly {
struct LinkedLayout;
// Compare independently initialized bounded routine calls from a source ROM and
// an actual exported candidate ROM. Never writes either image or a project.
QJsonObject agentRoutineCheck(const Rom &original, const QString &library,
                              const QJsonObject &request, const Rom *builtCandidate = nullptr,
                              const LinkedLayout *builtLayout = nullptr, bool requireLayout = false);
QJsonObject agentRoutineCheckSchema();
} // namespace lordly
