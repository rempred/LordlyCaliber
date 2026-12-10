#pragma once
#include "engine/day_night_transforms.h"
#include "rebuild/compiler.h"
#include <QByteArray>

namespace lordly {

struct DayNightRuntimeBuild {
    QByteArray stageOwner;
    QByteArray worldCleanupOwner;
};

DayNightRuntimeBuild buildDayNightRuntime(const DayNightTransforms &model, quint32 capacityBase,
                                          const Compiler &compiler, const QString &directory);

} // namespace lordly
