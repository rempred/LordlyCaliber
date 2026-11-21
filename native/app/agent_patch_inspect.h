#pragma once
#include "rebuild/compiler.h"

namespace lordly {
// Inspect a resolved fixed-allocation patch, without installing it or changing
// project history. The caller authenticates the compiler and owns directory.
// Diagnostics are returned as data, including validation and fit failures.
QJsonObject inspectAgentPatch(const QJsonObject &patch, const Compiler &compiler,
                              const QString &directory, const Rom &rom);
} // namespace lordly
