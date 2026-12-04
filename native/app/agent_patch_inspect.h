#pragma once
#include "engine/project.h"
#include "rebuild/compiler.h"

namespace lordly {
class AgentSymbolIndex;

// Inspect a resolved fixed-allocation or managed-module patch without changing
// project history. The caller authenticates the compiler and owns directory.
// Diagnostics are returned as data, including validation and fit failures.
QJsonObject inspectAgentPatch(const QJsonObject &patch, const Compiler &compiler,
                              const QString &directory, const Rom &rom,
                              const Project *project = nullptr, const QString &tools = {},
                              const AgentSymbolIndex *symbols = nullptr);
} // namespace lordly
