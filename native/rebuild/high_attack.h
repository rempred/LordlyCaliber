#pragma once
#include "rebuild/compiler.h"
namespace lordly {
void rebuildHighAttack(const Project &, const Compiler &, const QString &, BuildResult &,
                       quint32 capacityBase, bool remove);
}
