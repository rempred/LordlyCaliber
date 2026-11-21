#pragma once
#include "engine/project.h"

namespace lordly {
// Discovery only. Uses the same rebuild as export to establish which managed
// modules actually exist for this project. It never claims new executable space.
QJsonObject agentExtensionOptions(const Project &project, const QString &tools,
                                  const QJsonObject &request = {});
}
