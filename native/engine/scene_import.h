#pragma once
#include "engine/director.h"
#include <QJsonObject>

namespace lordly {
void rejectBrowserScenes(const QJsonObject &project);
DirectorProgram wipeSceneProgram(const DirectorProgram &);
} // namespace lordly
