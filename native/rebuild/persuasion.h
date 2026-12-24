#pragma once
#include "engine/persuasion.h"
#include "rebuild/compiler.h"
namespace lordly {
struct PersuasionBuildInfo {
    quint32 offset = 0;
    quint32 size = 0;
    quint32 table2Offset = 0;
    quint32 table2Size = 0;
};
QByteArray rebuildPersuasion(const Rom &, const Persuasion &, const Compiler &, const QString &directory,
                             PersuasionBuildInfo *info = nullptr,
                             const Persuasion *priorOverride = nullptr);
}
